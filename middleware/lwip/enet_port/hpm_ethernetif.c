/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include "hpm_ethernetif.h"
#include "hpm_enet_ll_drv.h"
#include "hpm_interrupt.h"
#include "hpm_l1c_drv.h"
#include "hpm_soc.h"
#include <stdio.h>
#include <string.h>
#include <lwip/sys.h>
#include <lwip/pbuf.h>
#include <lwip/mem.h>
#include <lwip/timeouts.h>
#include <lwip/etharp.h>

#define HPM_DESC_BUF_MAX_SIZE  8128

/* Event thread (NO_SYS=0): stack size and priority. */
#define HPM_LWIP_ENET_THREAD_STACKSIZE  2048
#define HPM_LWIP_ENET_THREAD_PRIO       TCPIP_THREAD_PRIO

#if ((MEM_ALIGNMENT) != (HPM_L1C_CACHELINE_SIZE))
#error "MEM_ALIGNMENT must same to HPM_L1C_CACHELINE_SIZE"
#endif

#if PBUF_POOL_BUFSIZE > 2 * HPM_DESC_BUF_MAX_SIZE
#error "PBUF_POOL_BUFSIZE exceeds one RX descriptor (b1+b2) size"
#endif
#if CONFIG_HPM_TXDESC_BUF_MAX_SIZE > HPM_DESC_BUF_MAX_SIZE
#error "CONFIG_HPM_TXDESC_BUF_MAX_SIZE exceeds the 13-bit buffer size field"
#endif
#if !LWIP_CHECKSUM_CTRL_PER_NETIF
#error "enable LWIP_CHECKSUM_CTRL_PER_NETIF in lwipopts.h"
#endif
#if !LWIP_NETIF_EXT_STATUS_CALLBACK
#error "enable LWIP_NETIF_EXT_STATUS_CALLBACK in lwipopts.h"
#endif
#if (CHECKSUM_GEN_IP & CHECKSUM_GEN_UDP & \
     CHECKSUM_GEN_TCP & CHECKSUM_GEN_ICMP) != 1
#error "all CHECKSUM_GEN_* must be enabled (=1) so per-netif control can switch them"
#endif
#if !NO_SYS

#if !LWIP_TCPIP_CORE_LOCKING
#error "enable LWIP_TCPIP_CORE_LOCKING in lwipopts.h (LWIP_TCPIP_CORE_LOCKING_INPUT needs it)"
#endif
#if !LWIP_TCPIP_CORE_LOCKING_INPUT
#error "enable LWIP_TCPIP_CORE_LOCKING_INPUT in lwipopts.h"
#endif
#if TCPIP_MBOX_SIZE < 10
#error "define TCPIP_MBOX_SIZE >= 10 in lwipopts.h"
#endif
#if TCPIP_THREAD_STACKSIZE < 2048
#error "define TCPIP_THREAD_STACKSIZE >= 2048 in lwipopts.h"
#endif
#endif

/* st_flag bits, set by the ISR and consumed by the event loop. */
#define HPM_LWIP_ENET_IRQ_TX      (1U << 0)   /**< TX completion (TI) */
#define HPM_LWIP_ENET_IRQ_RX      (1U << 1)   /**< RX completion (RI) */
#define HPM_LWIP_ENET_IRQ_RX_RBU  (1U << 2)   /**< RX buffer unavailable (RU) */
#define HPM_LWIP_ENET_IRQ_ERR     (1U << 3)   /**< other errors */

/* RX error (ES) status log, shared by the outer and the in-frame error paths
 * in scan_rxdesc(). Compiled out entirely by CONFIG_HPM_LWIP_RX_ES_LOG = 0
 * (a macro, not a function, so the disabled call site leaves no code behind). */
#if CONFIG_HPM_LWIP_RX_ES_LOG
#define HPM_LWIP_ENET_LOG_RX_ERR(desc_idx, desc) \
    do { \
        enet_ll_enh_desc_rx_status_t rx_st; \
        enet_ll_enh_desc_rx_get_all_status((desc), &rx_st); \
        HPM_LWIP_ENET_WLOG("rx err desc=%u de=%u le=%u oe=%u re=%u" \
                            "rwt=%u dbe=%u ce=%u lc=%u giant/ipchk=%u fl=%u\n", \
                           (desc_idx), rx_st.de, rx_st.le, rx_st.oe, rx_st.re, \
                           rx_st.rwt, rx_st.dbe, rx_st.ce, rx_st.lc, \
                           rx_st.ts_ip_gf, rx_st.fl); \
        if (rx_st.de) { \
            HPM_LWIP_ENET_WLOG("rx DE desc=%u: increase [bd_info.rxdesc_num] to reduce dropped frames\n", \
                               (desc_idx)); \
        } \
    } while (0)
#else
#define HPM_LWIP_ENET_LOG_RX_ERR(desc_idx, desc) do { (void)(desc_idx); (void)(desc); } while (0)
#endif

/* DMA interrupts enabled at hw_start and disabled at hw_stop, kept symmetric.
 * AIE gates the abnormal interrupt summary (AIS); RU (receive buffer
 * unavailable) lives in AIS, so it is required for the RBU event to reach the
 * CPU. Only RUE is individually enabled among the abnormal events, so no other
 * abnormal interrupt is introduced. */
#define HPM_LWIP_ENET_DMA_IRQ_MASK \
    (ENET_DMA_INTR_EN_TIE_MASK | ENET_DMA_INTR_EN_RIE_MASK | \
     ENET_DMA_INTR_EN_RUE_MASK | ENET_DMA_INTR_EN_NIE_MASK | \
     ENET_DMA_INTR_EN_AIE_MASK)

/**
 * @brief Disable global interrupts; LOCK/UNLOCK pair around the guarded block.
 *
 * LOCK returns the interrupt-enable state before it was disabled and UNLOCK
 * restores it, so the macros nest: an inner LOCK saves the inner state and an
 * inner UNLOCK restores it, leaving the outer state untouched - as long as
 * LOCK/UNLOCK always come in pairs. Guards the shared global context
 * (desc_pool_used, netif list, phy_polled, inited) and the st_flag ISR
 * synchronization; the ISR uses it too, and disabling interrupts is what
 * makes those accesses atomic. Not conditional on NO_SYS.
 */
#define HPM_LWIP_ENET_LOCK()      disable_global_irq(CSR_MSTATUS_MIE_MASK)
#define HPM_LWIP_ENET_UNLOCK(v)   restore_global_irq(v)

/**
 * @brief Atomic read-modify-write macros, returning the old value.
 *
 * Implemented as GNU statement expressions ({ }). Used on st_flag: the ISR
 * sets bits, the event loop takes and clears them via
 * HPM_LWIP_ENET_ATOMIC_SET(st_flag, 0). Disabling interrupts keeps the
 * read-modify-write atomic so a bit set by the ISR between read and clear is
 * not lost. The old value is returned as plain uint32_t (st_flag is the only
 * use).
 */
#define HPM_LWIP_ENET_ATOMIC_SET(u, v) \
    ({ uint32_t _s = HPM_LWIP_ENET_LOCK(); \
       uint32_t _old = (u); (u) = (v); \
       HPM_LWIP_ENET_UNLOCK(_s); _old; })

#define HPM_LWIP_ENET_ATOMIC_SET_BIT(u, mask) \
    ({ uint32_t _s = HPM_LWIP_ENET_LOCK(); \
       uint32_t _old = (u); (u) |= (mask); \
       HPM_LWIP_ENET_UNLOCK(_s); _old; })

#define HPM_LWIP_ENET_ATOMIC_CLR_BIT(u, mask) \
    ({ uint32_t _s = HPM_LWIP_ENET_LOCK(); \
       uint32_t _old = (u); (u) &= ~(mask); \
       HPM_LWIP_ENET_UNLOCK(_s); _old; })

/*---------------------------------------------------------------------
 * Locking
 *
 * The interrupt-disabling HPM_LWIP_ENET_LOCK (above) guards the shared global
 * state (desc_pool_used, netif list, phy_polled, inited) and the st_flag ISR
 * synchronization; it nests, so ctx accesses never deadlock. The NETIF lock
 * below guards a single netif's TX queue pointers (tx_cur/tx_dirty), shared
 * between the protocol-stack thread and the event thread; one sys_mutex per
 * netif, it must not nest. With NO_SYS=1 there is a single thread, so the
 * NETIF lock is empty.
 *---------------------------------------------------------------------*/
#if NO_SYS
#define HPM_LWIP_ENET_NETIF_LOCK(enet_netif)    do { (void)(enet_netif); } while (0)
#define HPM_LWIP_ENET_NETIF_UNLOCK(enet_netif)  do { (void)(enet_netif); } while (0)
#else
#define HPM_LWIP_ENET_NETIF_LOCK(enet_netif)    sys_mutex_lock(&(enet_netif)->lock)
#define HPM_LWIP_ENET_NETIF_UNLOCK(enet_netif)  sys_mutex_unlock(&(enet_netif)->lock)
#endif

/*---------------------------------------------------------------------
 * Private types
 *---------------------------------------------------------------------*/

typedef struct hpm_lwip_enet_netif hpm_lwip_enet_netif_t;
typedef struct hpm_lwip_netif_ctx hpm_lwip_netif_ctx_t;
typedef struct hpm_rxdesc_priv_data hpm_rxdesc_priv_data_t;
typedef struct hpm_txdesc_priv_data hpm_txdesc_priv_data_t;

/**
 * @brief Per-RX-descriptor private data.
 *
 * One descriptor owns one POOL pbuf; when a frame spans several descriptors
 * their pbufs are chained with pbuf_cat() before being passed to the stack.
 */
struct hpm_rxdesc_priv_data {
    struct pbuf *pbuf;  /**< pbuf the DMA writes a frame into; PTP to be extended */
};

/**
 * @brief Per-TX-descriptor private data.
 *
 * Only the LS/single-segment descriptor holds the frame's pbuf (it owns the
 * pbuf reference); intermediate descriptors are NULL.
 */
struct hpm_txdesc_priv_data {
    struct pbuf *pbuf;  /**< frame pbuf held by the LS/single segment, else NULL */
    void *unalign_buf;  /**< dedicated MEM_ALIGNMENT-sized alignment-copy buffer,
                             permanently owned by this descriptor (arena slice) */
};

/**
 * @brief Private per-netif adapter state, pointed to by netif->state.
 */
struct hpm_lwip_enet_netif {
    hpm_lwip_enet_netif_t *next;          /**< next netif in the global list */
    hpm_lwip_netif_ctx_t *netif_ctx;      /**< shared global context */
    struct netif *netif;                  /**< lwIP netif we serve */
    hpm_lwip_bd_info_t bd_info;           /**< copy of the board description */
    volatile uint32_t st_flag;            /**< ISR sets, event loop takes/clears */
    bool hw_started;                      /**< true while the ENET engines run (guards double start/stop) */
    hpm_lwip_enet_irq_cnt_t irq_cnt;      /**< IRQ/event debug counters */

    /**
     * TX ring queue: one spare descriptor is kept so a full ring is told
     * apart from an empty one. tx_dirty points to the oldest descriptor
     * handed to the DMA - either still in use, or completed by the DMA but
     * not yet released by the CPU (its pbuf freed); "dirty" means the CPU
     * has not processed the DMA-done state. tx_cur points to the first free
     * descriptor the CPU may fill.
     * Empty: cur == dirty.  Full: (cur + 1) % qlen == dirty.
     * Max avail: qlen - 1.  used = (cur + qlen - dirty) % qlen, avail = qlen - 1 - used.
     */
    uint32_t txdesc_num;                  /**< TX descriptors in this ring */
    enet_ll_enh_desc_t *tx_desc;          /**< contiguous TX ring from the pool */
    hpm_txdesc_priv_data_t *tx_desc_priv_data; /**< dynamic array, txdesc_num entries */
    uint8_t *tx_unalign_buf_block;        /**< mem_malloc'd block backing all unalign_buf slices */
    uint16_t tx_cur;                      /**< first free descriptor, the CPU may fill */
    uint16_t tx_dirty;                    /**< oldest descriptor handed to the DMA, not yet released */

    /**
     * RX ring queue: the CPU hands descriptors to the DMA (OWN=1); the DMA
     * writes a received frame into them and clears OWN. Data is ready when
     * OWN==0 and its pbuf is not NULL; a descriptor without a pbuf keeps
     * OWN=0 until refill.
     *
     * rx_cur: next descriptor to scan, advancing one frame at a time; a
     * complete frame (FS..LS) is reassembled and skipped at its LS, an
     * incomplete one stops the scan.
     *
     * rx_refill: next descriptor to refill; scan sets used pbufs to NULL,
     * refill allocates new ones and hands the descriptors back (OWN=1).
     *   refill == rx_cur && pbuf == NULL  -> rx_cur is a hole; refill fills it
     *   refill == rx_cur && pbuf != NULL  -> everything is refilled
     *   refill != rx_cur                  -> some wait for refill, rest usable
     */
    uint32_t rxdesc_num;                  /**< RX descriptors in this ring */
    enet_ll_enh_desc_t *rx_desc;          /**< contiguous RX ring from the pool */
    hpm_rxdesc_priv_data_t *rx_desc_priv_data; /**< dynamic array, rxdesc_num entries */
    uint16_t rx_cur;                      /**< next descriptor to scan (frame-by-frame) */
    uint16_t rx_refill;                   /**< next descriptor to refill */

#if defined(CONFIG_HPM_ENET_PHY) && CONFIG_HPM_ENET_PHY
    hpm_enet_phy_dev_t *phydev;           /**< bound PHY device */
#endif
    /* One registration node per netif: netif_add_ext_callback() links this
     * node into lwIP's callback list, so it must not be shared between
     * instances (a single static node would be overwritten on a second netif). */
    netif_ext_callback_t ext_cb;          /**< per-netif status callback node */
#if !NO_SYS
    sys_mutex_t lock;                     /**< Mutex guarding this netif's TX queue pointers (tx_cur/tx_dirty) */
#endif
};

/**
 * @brief Global context shared by all netifs.
 */
struct hpm_lwip_netif_ctx {
    uint16_t desc_pool_used;              /**< descriptors sliced from the pool */
    hpm_lwip_enet_netif_t *enet_netif;    /**< netif list head */
    bool inited;
#if !NO_SYS
    sys_mbox_t mbox;                      /**< size-1 notification box */
#endif
#if defined(CONFIG_HPM_ENET_PHY) && CONFIG_HPM_ENET_PHY
    bool phy_polled;                      /**< PHY poll already scheduled */
    uint32_t phy_poll_period_ms;          /**< PHY poll period; re-armed with this */
#endif
};

/*---------------------------------------------------------------------
 * TX descriptor fill state
 *---------------------------------------------------------------------*/

typedef struct hpm_lwip_enet_txdesc_set {
    struct pbuf *p;
    uint32_t cur_first;
    uint32_t cur;
    uint32_t filled;
} hpm_lwip_enet_txdesc_set_t;

static hpm_lwip_netif_ctx_t g_netif_ctx = {
    .desc_pool_used = 0,
    .inited = false,
};

/* Descriptor pool in FAST_RAM: no cache-coherency issue and the fastest
 * access. All netifs slice rx_desc/tx_desc ranges out of it; each range is
 * contiguous so the DMA ring wraps correctly. */
ATTR_PLACE_AT_FAST_RAM_NON_INIT_WITH_ALIGNMENT(ENET_SOC_DESC_ADDR_ALIGNMENT)
static enet_ll_enh_desc_t g_enet_desc_pool[CONFIG_HPM_ENET_LWIP_DESC_POOL_NUM];

#if !NO_SYS
static void hpm_lwip_enet_event_handle_thread(void *arg);
#endif

/**
 * @brief Create the shared global resources once, on the first netif init.
 *
 * inited is checked/set atomically (interrupt lock); the resources are
 * created outside the atomic block because the RTOS calls may block. Their
 * creation is fatal - lwIP cannot roll a half-created context back.
 *
 * @param ctx Global context.
 */
static void hpm_lwip_enet_ctx_init(hpm_lwip_netif_ctx_t *ctx)
{
    if (HPM_LWIP_ENET_ATOMIC_SET(ctx->inited, true)) {
        return;   /* already initialized */
    }

#if !NO_SYS
    HPM_LWIP_ENET_ASSERT(sys_mbox_new(&ctx->mbox, 1) == ERR_OK,
                         "ctx mbox create failed");
    /* The arch layer asserts internally when the thread cannot be created,
     * so there is nothing to check here (and sys_thread_t differs per RTOS). */
    sys_thread_new("enet", hpm_lwip_enet_event_handle_thread,
                   ctx, HPM_LWIP_ENET_THREAD_STACKSIZE,
                   HPM_LWIP_ENET_THREAD_PRIO);
#endif
}

/*---------------------------------------------------------------------
 * Descriptor pool
 *---------------------------------------------------------------------*/

/**
 * @brief Slice descriptors out of the shared pool.
 *
 * @param num Number of descriptors requested.
 * @return Contiguous descriptor array, or NULL if the pool is exhausted.
 */
static enet_ll_enh_desc_t *hpm_lwip_enet_alloc_desc(uint16_t num)
{
    hpm_lwip_netif_ctx_t *ctx = &g_netif_ctx;
    enet_ll_enh_desc_t *desc;
    uint16_t remain;
    uint32_t lock_state;

    lock_state = HPM_LWIP_ENET_LOCK();

    remain = CONFIG_HPM_ENET_LWIP_DESC_POOL_NUM - ctx->desc_pool_used;
    if (num > remain) {
        HPM_LWIP_ENET_ELOG("desc pool exhausted: need %u remain %u; "
                           "increase [CONFIG_HPM_ENET_LWIP_DESC_POOL_NUM] to fit more netifs\n",
                           num, remain);
        desc = NULL;
        goto done;
    }
    desc = &g_enet_desc_pool[ctx->desc_pool_used];
    ctx->desc_pool_used += num;

done:
    HPM_LWIP_ENET_UNLOCK(lock_state);

    return desc;
}

uint16_t hpm_lwip_enet_get_remain_desc_num(void)
{
    uint16_t remain;
    uint32_t lock_state;

    lock_state = HPM_LWIP_ENET_LOCK();
    remain = CONFIG_HPM_ENET_LWIP_DESC_POOL_NUM - g_netif_ctx.desc_pool_used;
    HPM_LWIP_ENET_UNLOCK(lock_state);

    return remain;
}

hpm_lwip_enet_irq_cnt_t *hpm_lwip_enet_get_irq_cnt(struct netif *netif)
{
    hpm_lwip_enet_netif_t *enet_netif = (hpm_lwip_enet_netif_t *)netif->state;
    return &enet_netif->irq_cnt;
}

void hpm_lwip_enet_irq_cnt_reset(struct netif *netif)
{
    hpm_lwip_enet_netif_t *enet_netif = (hpm_lwip_enet_netif_t *)netif->state;
    memset(&enet_netif->irq_cnt, 0, sizeof(enet_netif->irq_cnt));
}

const hpm_lwip_bd_info_t *hpm_lwip_bd_info(struct netif *netif)
{
    hpm_lwip_enet_netif_t *enet_netif = (hpm_lwip_enet_netif_t *)netif->state;
    return &enet_netif->bd_info;
}

/*---------------------------------------------------------------------
 * TX queue
 *---------------------------------------------------------------------*/

/**
 * @brief Count the descriptors a pbuf (possibly a chain) needs.
 *
 * A descriptor holds up to 2 x CONFIG_HPM_TXDESC_BUF_MAX_SIZE bytes (b1+b2);
 * both buffers are used only when a single pbuf is longer than
 * CONFIG_HPM_TXDESC_BUF_MAX_SIZE. Empty segments (len == 0) occupy no
 * descriptor, so an all-empty pbuf needs 0 and is dropped by
 * low_level_output(). This result must match the fill in low_level_output()
 * exactly.
 *
 * @param p Transmit pbuf chain.
 * @return Number of TX descriptors required (0 for an all-empty pbuf).
 */
ATTR_RAMFUNC static uint32_t hpm_lwip_enet_calc_txdesc_num(const struct pbuf *p)
{
    const uint32_t per_desc = 2 * CONFIG_HPM_TXDESC_BUF_MAX_SIZE;
    const struct pbuf *seg;
    uint32_t need = 0;

    for (seg = p; seg != NULL; seg = seg->next) {
        if (seg->len == 0) {
            continue;
        }
        need += (seg->len + per_desc - 1) / per_desc;

        uint32_t seg_start = (uint32_t)seg->payload;
        uint32_t seg_end = (uint32_t)seg->payload + seg->len;
        if (!(seg->type_internal & PBUF_TYPE_FLAG_STRUCT_DATA_CONTIGUOUS)) {
            if (seg_start & (MEM_ALIGNMENT - 1)) {
                need++;
            }
            if (seg_end & (MEM_ALIGNMENT - 1)) {
                need++;
            }
        }
    }
    return need;
}

/**
 * @brief Get the number of avail TX descriptors.
 *
 * @param enet_netif Private adapter state.
 * @return Avail descriptors (max qlen - 1; one spare descriptor is kept).
 */
ATTR_RAMFUNC static uint32_t hpm_lwip_enet_get_avail_txdesc(hpm_lwip_enet_netif_t *enet_netif)
{
    uint32_t qlen, cur, dirty;
    uint32_t used, avail;

    HPM_LWIP_ENET_NETIF_LOCK(enet_netif);
    qlen = enet_netif->txdesc_num;
    cur = enet_netif->tx_cur;
    dirty = enet_netif->tx_dirty;
    used = (cur + qlen - dirty) % qlen;  /* handed to the DMA, not yet released */
    avail = qlen - 1 - used;             /* max avail (qlen - 1) minus used */
    HPM_LWIP_ENET_NETIF_UNLOCK(enet_netif);

    return avail;
}

/**
 * @brief Release TX descriptors the DMA has completed.
 *
 * Scans from tx_dirty until OWN==1 or tx_cur, freeing the pbuf of every
 * completed descriptor (only LS/single segments hold one). The whole scan
 * holds the lock: the low_level_output() wait loop and the event-thread TI
 * path can both run this, and without it two callers would read the same
 * dirty snapshot and free the same pbuf twice.
 *
 * @param enet_netif Private adapter state.
 */
ATTR_RAMFUNC static void hpm_lwip_enet_release_txdesc(hpm_lwip_enet_netif_t *enet_netif)
{
    uint32_t qlen, cur, dirty;

    HPM_LWIP_ENET_NETIF_LOCK(enet_netif);
    qlen = enet_netif->txdesc_num;
    cur = enet_netif->tx_cur;
    dirty = enet_netif->tx_dirty;

    while (dirty != cur) {
        if (enet_ll_enh_desc_tx_get_owner(&enet_netif->tx_desc[dirty])) {
            break;   /* DMA still owns it */
        }
        if (enet_netif->tx_desc_priv_data[dirty].pbuf != NULL) {
#if CONFIG_HPM_ENET_LWIP_PTP_ENABLE
            if (enet_netif->bd_info.ptp_enable) {
                /* This descriptor holds a pbuf only when it is the frame's last
                 * segment, and TTSS/TDES6/TDES7 are only written there - read
                 * straight away. The pbuf must get its result before the driver
                 * drops its reference, so the upper-layer owner (if any) sees the
                 * final state. */
                struct pbuf *p = enet_netif->tx_desc_priv_data[dirty].pbuf;

                if (enet_ll_enh_desc_tx_get_timestamp_status(&enet_netif->tx_desc[dirty])) {
                    enet_ll_ptp_time_t ts;

                    enet_ll_enh_desc_tx_get_timestamp(&enet_netif->tx_desc[dirty], &ts);
                    p->ts_sec = ts.sec;                   /* value first */
                    p->ts_nsec = ts.nsec;
                    p->ts_flags = HPM_LWIP_TS_TX_VALID;   /* state last */
                } else {
                    /* Should not happen while the engine is up: every TTSE
                     * frame gets a timestamp. Report every occurrence. */
                    p->ts_flags = HPM_LWIP_TS_INVALID;
                    HPM_LWIP_ENET_WLOG("tx ts missing: desc=%u\n", dirty);
                }
            }
#endif
            HPM_LWIP_ENET_DLOG("release dirty: %u, cur: %u, qlen: %u\n", dirty, cur, qlen);
            pbuf_free(enet_netif->tx_desc_priv_data[dirty].pbuf);
            enet_netif->tx_desc_priv_data[dirty].pbuf = NULL;
        }
        dirty = (dirty + 1) % qlen;
    }
    enet_netif->tx_dirty = dirty;
    HPM_LWIP_ENET_NETIF_UNLOCK(enet_netif);
}

/**
 * @brief Finalize one TX descriptor: FS/LS, OWN, and the frame's private data.
 *
 * Sets FS/LS and OWN on non-first descriptors. On the LS descriptor it stores
 * the frame pbuf, then hands the frame's first descriptor to the DMA last
 * (GMAC OWN-ordering rule). Advances set->cur.
 */
ATTR_RAMFUNC static void hpm_lwip_enet_txdesc_prepare(struct netif *netif,  hpm_lwip_enet_txdesc_set_t *set)
{
    hpm_lwip_enet_netif_t *enet_netif = (hpm_lwip_enet_netif_t *)netif->state;
    const uint32_t qlen = enet_netif->txdesc_num;
    enet_ll_enh_desc_t *desc = &enet_netif->tx_desc[set->cur];
    enet_ll_enh_desc_t *desc_first;
    bool fs, ls;

    fs = (set->cur == set->cur_first);          /* first chunk of the frame */
    ls = (set->filled == set->p->tot_len);      /* last chunk of the frame */

    enet_ll_enh_desc_tx_set_first_segment(desc, fs);
    enet_ll_enh_desc_tx_set_last_segment(desc, ls);
    enet_ll_enh_desc_tx_set_owner(desc, !fs);

    if (fs) {
        HPM_LWIP_ENET_DLOG("tx fs: cur=%u\n", set->cur);
        /* TTSE is armed once per descriptor at init (dcfg.ttse in
         * hpm_lwip_enet_hw_init); nothing per-frame is needed here. */
    }

    if (ls) {
        HPM_LWIP_ENET_DLOG("tx ls: cur=%u\n", set->cur);
        enet_netif->tx_desc_priv_data[set->cur].pbuf = set->p;

        /* The ownership bit of the frame's first descriptor must be set after all
        * subsequent descriptors belonging to the same frame have been set. This
        * avoids a possible race condition between fetching a descriptor and the
        * driver setting an ownership bit. */
        desc_first = &enet_netif->tx_desc[set->cur_first];
        enet_ll_enh_desc_tx_set_owner(desc_first, true);
    }

    set->cur = (set->cur + 1) % qlen;
}

/**
 * @brief lwIP linkoutput: fill a frame into the TX ring and start the DMA.
 *
 * @param netif The sending netif.
 * @param p     Frame to send (pbuf, possibly chained).
 * @return ERR_OK on success, ERR_MEM when the frame cannot fit the ring.
 */
ATTR_RAMFUNC static err_t low_level_output(struct netif *netif, struct pbuf *p)
{
    uint32_t retry = CONFIG_HPM_LWIP_ENET_TX_RETRY;
    hpm_lwip_enet_netif_t *enet_netif = (hpm_lwip_enet_netif_t *)netif->state;
    ENET_Type *enet = (ENET_Type *)enet_netif->bd_info.reg_base;
    const uint32_t qlen = enet_netif->txdesc_num;
    const uint32_t buf_max = CONFIG_HPM_TXDESC_BUF_MAX_SIZE;
    const struct pbuf *seg;
    uint8_t *copy_dst;                    /* this descriptor's own alignment-copy buffer */
    uint32_t pre_start, pre_len, pre_end;
    uint32_t post_start, post_len, post_end;
    uint32_t seg_start, seg_len, seg_end;
    hpm_lwip_enet_txdesc_set_t set = { 0 };
    enet_ll_enh_desc_t *desc;
    uint32_t buf1, buf2;
    uint32_t need;

    hpm_lwip_enet_release_txdesc(enet_netif);

    need = hpm_lwip_enet_calc_txdesc_num(p);
    if (need == 0) {
        HPM_LWIP_ENET_WLOG("tx frame is empty (0 desc needed); dropped\n");
        return ERR_MEM;
    } else if (need >= qlen) {
        HPM_LWIP_ENET_WLOG("tx frame needs %u desc >= ring %u; increase [bd_info.txdesc_num]\n", need, qlen);
        return ERR_MEM;
    }

    HPM_LWIP_ENET_DLOG("tx in: tot_len=%u desc_need=%u desc_avail=%u\n",
                       p->tot_len, need, hpm_lwip_enet_get_avail_txdesc(enet_netif));

    /* Wait until enough space, bounded: lwIP has no backpressure so the only
     * option is waiting for the DMA to release descriptors. release_txdesc()
     * releases proactively; sys_msleep(0) yields the thread on NO_SYS=0 (letting
     * the event thread run) and is a busy-wait no-op on NO_SYS=1 (the DMA clears
     * OWN by itself, no interrupt path is involved). After the retry limit the
     * frame is dropped so a stalled DMA cannot hang the stack. */
    while (hpm_lwip_enet_get_avail_txdesc(enet_netif) < need) {
        hpm_lwip_enet_release_txdesc(enet_netif);
        sys_msleep(0);
        if (--retry == 0U) {
            HPM_LWIP_ENET_WLOG("tx desc shortage: dropped after %u waits; "
                               "increase [bd_info.txdesc_num] to reduce blocking\n",
                               CONFIG_HPM_LWIP_ENET_TX_RETRY);
            return ERR_MEM;
        }
    }

    if (retry < CONFIG_HPM_LWIP_ENET_TX_RETRY / 2) {
        HPM_LWIP_ENET_WLOG("tx desc shortage: waited; increase [bd_info.txdesc_num] to reduce blocking\n");
    }

    /* The whole fill runs under the NETIF lock: the event thread's
     * release_txdesc() waits until tx_cur is handed over, so the fill and
     * the pointer forward move are atomic to the other TX consumer. */
    HPM_LWIP_ENET_NETIF_LOCK(enet_netif);
    set.cur = enet_netif->tx_cur;
    set.cur_first = set.cur;
    set.p = p;

    /* Fill per segment; a segment occupies ceil(len / 2B) descriptors and a
     * descriptor holds at most two buffers. FS/LS are tracked by the filled
     * byte count (LS == filled reached tot_len), so a chain whose tail is an
     * empty segment needs no special handling. */
    for (seg = p; seg != NULL; seg = seg->next) {
        pre_start = 0;
        pre_len = 0;
        pre_end = 0;
        post_start = 0;
        post_len = 0;
        post_end = 0;
        seg_start = (uint32_t)seg->payload;
        seg_end = (uint32_t)seg->payload + seg->len;
        seg_len = seg->len;

        if (seg_len == 0) {
            continue;
        }

        if ((!(seg->type_internal & PBUF_TYPE_FLAG_STRUCT_DATA_CONTIGUOUS)) &&
            ((seg_start & (MEM_ALIGNMENT - 1)) || (seg_end & (MEM_ALIGNMENT - 1)))) {
            if (seg->len <= MEM_ALIGNMENT) {
                /* Segment in one cache line: split would overlap, copy whole */
                pre_start = seg_start;
                pre_end   = seg_end;
                pre_len   = seg->len;
                post_len  = 0;
                seg_len   = 0;
            } else {
                pre_start = seg_start;
                pre_end = HPM_L1C_CACHELINE_ALIGN_UP(seg_start);
                pre_len = pre_end - pre_start;

                post_start = HPM_L1C_CACHELINE_ALIGN_DOWN(seg_end);
                post_end = seg_end;
                post_len = post_end - post_start;

                seg_start = pre_end;
                seg_end = post_start;
                seg_len = seg_end - seg_start;
            }

            /* No allocation: the head/tail copies are staged into the owning
             * descriptor's own aligned buffer when that descriptor is filled. */
            if (seg_len > 0) {
                l1c_dc_writeback(seg_start, seg_len);
            }
        } else {
            uint32_t wb_start = HPM_L1C_CACHELINE_ALIGN_DOWN((uint32_t)seg->payload);
            uint32_t wb_end   = HPM_L1C_CACHELINE_ALIGN_UP((uint32_t)seg->payload + seg->len);
            uint32_t wb_len   = wb_end - wb_start;
            l1c_dc_writeback(wb_start, wb_len);
        }

        if (pre_len) {
            desc = &enet_netif->tx_desc[set.cur];
            copy_dst = enet_netif->tx_desc_priv_data[set.cur].unalign_buf;
            memcpy(copy_dst, (void *)pre_start, pre_len);
            l1c_dc_writeback((uint32_t)copy_dst, MEM_ALIGNMENT);
            buf1 = core_local_mem_to_sys_address(CONFIG_HPM_LWIP_ENET_CORE_ID, (uint32_t)copy_dst);
            enet_ll_enh_desc_tx_set_buffer1(desc, buf1, pre_len);
            enet_ll_enh_desc_tx_set_buffer2(desc, 0, 0);
            set.filled += pre_len;
            hpm_lwip_enet_txdesc_prepare(netif, &set);
        }

        uint32_t off = 0;
        uint32_t chunk = 0;
        while (seg_len > 0) {
            desc = &enet_netif->tx_desc[set.cur];
            chunk = (seg_len > 2 * buf_max) ? 2 * buf_max : seg_len;

            if (chunk > buf_max) {
                buf1 = core_local_mem_to_sys_address(CONFIG_HPM_LWIP_ENET_CORE_ID, (uint32_t)seg_start + off);
                buf2 = core_local_mem_to_sys_address(CONFIG_HPM_LWIP_ENET_CORE_ID, (uint32_t)seg_start + off + buf_max);
                enet_ll_enh_desc_tx_set_buffer1(desc, buf1, buf_max);
                enet_ll_enh_desc_tx_set_buffer2(desc, buf2, chunk - buf_max);
            } else {
                buf1 = core_local_mem_to_sys_address(CONFIG_HPM_LWIP_ENET_CORE_ID, (uint32_t)seg_start + off);
                enet_ll_enh_desc_tx_set_buffer1(desc, buf1, chunk);
                enet_ll_enh_desc_tx_set_buffer2(desc, 0, 0);
            }

            off += chunk;
            seg_len -= chunk;

            set.filled += chunk;
            hpm_lwip_enet_txdesc_prepare(netif, &set);
        }

        if (post_len > 0) {
            desc = &enet_netif->tx_desc[set.cur];
            copy_dst = enet_netif->tx_desc_priv_data[set.cur].unalign_buf;
            memcpy(copy_dst, (void *)post_start, post_len);
            l1c_dc_writeback((uint32_t)copy_dst, MEM_ALIGNMENT);
            buf1 = core_local_mem_to_sys_address(CONFIG_HPM_LWIP_ENET_CORE_ID, (uint32_t)copy_dst);
            enet_ll_enh_desc_tx_set_buffer1(desc, buf1, post_len);
            enet_ll_enh_desc_tx_set_buffer2(desc, 0, 0);

            set.filled += post_len;
            hpm_lwip_enet_txdesc_prepare(netif, &set);
        }
    }

    /* Take ownership: the stack keeps working on its own copy, the DMA uses
     * this reference; release_txdesc() frees it once transmission completes. */
    pbuf_ref(p);
    /* set.cur is past the last descriptor: first free slot */
    enet_netif->tx_cur = set.cur;
    HPM_LWIP_ENET_NETIF_UNLOCK(enet_netif);

    enet_ll_dma_tx_poll(enet);
    HPM_LWIP_ENET_DLOG("tx out: cur_range=[%u..%u) tot_len=%u\n", set.cur_first, set.cur, p->tot_len);
    return ERR_OK;
}

/*---------------------------------------------------------------------
 * RX queue
 *---------------------------------------------------------------------*/

/**
 * @brief Split one POOL pbuf payload across the two buffers of one RX
 *        descriptor: b1 takes up to HPM_DESC_BUF_MAX_SIZE, the rest goes to b2.
 *
 * @param[out] buf1_size   Bytes b1 carries (>= 1).
 * @param[out] buf2_size   Bytes b2 carries (0 when not needed).
 */
ATTR_RAMFUNC static void hpm_lwip_enet_rx_split_pbuf(uint32_t *buf1_size, uint32_t *buf2_size)
{
    if (PBUF_POOL_BUFSIZE > HPM_DESC_BUF_MAX_SIZE) {
        *buf1_size = HPM_DESC_BUF_MAX_SIZE;
        *buf2_size = PBUF_POOL_BUFSIZE - HPM_DESC_BUF_MAX_SIZE;
    } else {
        *buf1_size = PBUF_POOL_BUFSIZE;
        *buf2_size = 0;
    }
}

/**
 * @brief Invalidate the dcache for a received pbuf so the CPU reads the
 *        DMA-written data.
 *
 * @param p The RX pbuf.
 */
ATTR_RAMFUNC static void hpm_lwip_enet_rx_buf_invalidate(const struct pbuf *p)
{
    uint32_t start = HPM_L1C_CACHELINE_ALIGN_DOWN((uint32_t)p->payload);
    uint32_t end   = HPM_L1C_CACHELINE_ALIGN_UP((uint32_t)p->payload + p->len);
    l1c_dc_invalidate(start, end - start);
}

/**
 * @brief Refill RX descriptors that the scan has consumed (pbuf == NULL).
 *
 * A descriptor whose pbuf is NULL has been consumed by the scan and is safe to
 * refill; one with a pbuf is owned by the DMA (mid-write) or awaiting the scan,
 * so it is never touched. Refill while pbuf == NULL and let the loop wrap, so
 * a whole ring consumed in one scan pass is refilled in one go - stopping at
 * rx_cur instead would leave every descriptor after it a hole and the DMA would
 * truncate (DE) any frame spanning two descriptors. rx_cur is not advanced -
 * the DMA resumes and the next scan picks up the new frame.
 *
 * @param enet_netif Private adapter state.
 */
ATTR_RAMFUNC static void hpm_lwip_enet_refill_rxdesc(hpm_lwip_enet_netif_t *enet_netif)
{
    const uint32_t qlen = enet_netif->rxdesc_num;
    uint32_t refill = enet_netif->rx_refill;

    while (enet_netif->rx_desc_priv_data[refill].pbuf == NULL) {
        struct pbuf *p;
        uint32_t buf1_size, buf2_size, buf1, buf2;

        p = pbuf_alloc(PBUF_RAW, PBUF_POOL_BUFSIZE, PBUF_POOL);
        if (p == NULL) {
            /* pbuf shortage: rx_refill stays, retry on the next event. */
            HPM_LWIP_ENET_WLOG("rx refill pbuf alloc failed; increase [PBUF_POOL_SIZE] to improve performance\n");
            break;
        }
        enet_netif->rx_desc_priv_data[refill].pbuf = p;

        hpm_lwip_enet_rx_buf_invalidate(p);

        /* Runtime refill only touches the frame-varying fields (RER etc. were
         * programmed once at init). b1/b2 are set explicitly so a stale
         * buffer2 from a previous fill cannot make the DMA write elsewhere. */
        hpm_lwip_enet_rx_split_pbuf(&buf1_size, &buf2_size);
        buf1 = core_local_mem_to_sys_address(CONFIG_HPM_LWIP_ENET_CORE_ID, (uint32_t)p->payload);
        enet_ll_enh_desc_rx_set_buffer1(&enet_netif->rx_desc[refill], buf1, (uint16_t)buf1_size);
        if (buf2_size) {
            buf2 = core_local_mem_to_sys_address(CONFIG_HPM_LWIP_ENET_CORE_ID, (uint32_t)p->payload + buf1_size);
            enet_ll_enh_desc_rx_set_buffer2(&enet_netif->rx_desc[refill], buf2, (uint16_t)buf2_size);
        } else {
            enet_ll_enh_desc_rx_set_buffer2(&enet_netif->rx_desc[refill], 0, 0);
        }
        enet_ll_enh_desc_rx_set_owner(&enet_netif->rx_desc[refill], true);

        HPM_LWIP_ENET_DLOG("rx refilled desc=%u\n", refill);
        refill = (refill + 1) % qlen;
    }

    enet_netif->rx_refill = refill;
}

/**
 * @brief Drop (free) the pbufs of descriptors in [from, to] on the ring.
 *
 * @param enet_netif Private adapter state.
 * @param from       First descriptor to drop.
 * @param to         Last descriptor to drop.
 */
ATTR_RAMFUNC static void hpm_lwip_enet_rx_drop_segs(hpm_lwip_enet_netif_t *enet_netif,
                                       uint32_t from, uint32_t to)
{
    uint32_t qlen = enet_netif->rxdesc_num;
    uint32_t i = from;

    while (1) {
        if (enet_netif->rx_desc_priv_data[i].pbuf != NULL) {
            pbuf_free(enet_netif->rx_desc_priv_data[i].pbuf);
            enet_netif->rx_desc_priv_data[i].pbuf = NULL;
        }
        if (i == to) {
            break;
        }
        i = (i + 1) % qlen;
    }

    /* Refill the freed slots at once: if the DMA later reaches a descriptor that
     * is still unfilled, it raises RU/DE error interrupts and drops the frame. */
    hpm_lwip_enet_refill_rxdesc(enet_netif);
}

/**
 * @brief Chain the frame segments in [fs(FS), ls(LS)] and hand them to the stack.
 *
 * The DMA fills each segment buffer with the received frame plus its 4-byte
 * FCS (CST=0 keeps the FCS), so the segments are chained as-is and the whole
 * chain is trimmed to the frame length with a single pbuf_realloc(). The frame
 * length is always below the chained total (one descriptor per buffer, rounded
 * up), so the realloc always shrinks, drops the FCS - even when it straddles a
 * descriptor boundary - and frees the tail segment pbufs.
 *
 * @param enet_netif Private adapter state.
 * @param fs         First descriptor (FS).
 * @param ls         Last descriptor (LS).
 */
ATTR_RAMFUNC static void hpm_lwip_enet_rx_frame_input(hpm_lwip_enet_netif_t *enet_netif,
                                      uint32_t fs, uint32_t ls)
{
    const uint32_t qlen = enet_netif->rxdesc_num;
    struct netif *netif = enet_netif->netif;
    struct pbuf *frame;
    uint32_t fl;

    /* Frame length from the LS descriptor (RDES0.FL). CST=0 keeps the FCS, so
     * FL includes the 4 FCS bytes and the frame handed to lwIP must be fl - 4.
     * FL below the FCS size is a runt and subtracting would underflow; drop the
     * frame. */
    fl = (uint32_t)enet_ll_enh_desc_rx_get_frame_len(&enet_netif->rx_desc[ls]);
    if (fl < 4) {
        HPM_LWIP_ENET_WLOG("rx runt frame len=%u, dropped\n", fl);
        hpm_lwip_enet_rx_drop_segs(enet_netif, fs, ls);
        return;
    }

    HPM_LWIP_ENET_DLOG("rx frame: fs=%u, ls=%u, fl=%u\n", fs, ls, fl);

    frame = enet_netif->rx_desc_priv_data[fs].pbuf;
    enet_netif->rx_desc_priv_data[fs].pbuf = NULL;

#if CONFIG_HPM_ENET_LWIP_PTP_ENABLE
    if (enet_netif->bd_info.ptp_enable) {
        /* The timestamp sits on the LS descriptor; write it into the head pbuf
         * (netRecv reads the chain head, and pbuf_realloc below only trims the
         * tail). Must happen before refill_rxdesc(): afterwards the descriptor
         * belongs to the DMA and RDES6/7 get overwritten by the next frame. */
        if (enet_ll_enh_desc_rx_get_timestamp_status(&enet_netif->rx_desc[ls])) {
            enet_ll_enh_desc_rx_exstatus_t ex;

            enet_ll_enh_desc_rx_get_exstatus(&enet_netif->rx_desc[ls], &ex);
            if (!ex.ts_dp) {
                enet_ll_ptp_time_t ts;

                enet_ll_enh_desc_rx_get_timestamp(&enet_netif->rx_desc[ls], &ts);
                frame->ts_sec = ts.sec;               /* value first */
                frame->ts_nsec = ts.nsec;
                frame->ts_flags = HPM_LWIP_TS_RX_VALID;   /* state last */
            } else {
                /* The snapshot competed with data traffic for the MTL snapshot
                 * resource and was dropped (possible under TSENALL bursts). */
                frame->ts_flags = HPM_LWIP_TS_INVALID;
                HPM_LWIP_ENET_DLOG("rx ts dropped by MTL (ts_dp): desc=%u\n", ls);
            }
        } else {
            /* TSENALL stamps every received frame; a missing status bit is an
             * anomaly. RDES6/7 may hold stale data - INVALID marks it unusable. */
            frame->ts_flags = HPM_LWIP_TS_INVALID;
            HPM_LWIP_ENET_DLOG("rx ts not available (RDES0[7]==0): desc=%u\n", ls);
        }
    }
#endif
    for (int i = fs; i != ls;) {
        pbuf_cat(frame, enet_netif->rx_desc_priv_data[(i + 1) % qlen].pbuf);
        enet_netif->rx_desc_priv_data[(i + 1) % qlen].pbuf = NULL;
        i = (i + 1) % qlen;
    }

    /* Trim the chain to the frame length, dropping the FCS and freeing the
     * tail pbufs. fl is always below the chained total, so this always
     * shrinks. */
    pbuf_realloc(frame, (u16_t)fl - 4);

    /* Refill before the stack call: tcp_input may take a long time, and during
     * that time the DMA can run into a descriptor that is not refilled yet,
     * which raises RU/DE error interrupts and drops the incoming frame. */
    hpm_lwip_enet_refill_rxdesc(enet_netif);

    /* Hand the frame to the protocol stack. A non-ERR_OK return (e.g.
     * tcpip_input with a full tcpip mbox) means the frame was not consumed
     * and the pbuf is still owned by us. */
    if (netif->input(frame, netif) != ERR_OK) {
        HPM_LWIP_ENET_ELOG("input() error\n");
        pbuf_free(frame);
    }
}

/**
 * @brief Scan the RX ring, frame by frame.
 *
 * Data is ready when OWN==0 and its pbuf is not NULL. Error frames and orphan
 * segments are dropped. A frame starts at an FS and ends at its LS, walked
 * from the FS itself so a single-descriptor frame (FS == LS) is caught on the
 * first probe. A repeated FS drops the frame in front and becomes the new
 * start; an error inside the frame drops the frame so far; a missing LS
 * (OWN==1, no pbuf, or a whole ring of intermediate segments) leaves rx_cur
 * on the FS and stops the scan.
 *
 * At most CONFIG_HPM_LWIP_ENET_RX_FRAMES_PER_SCAN frames are handled per call,
 * so a MAC faster than the CPU cannot keep the scan running without end; the
 * frames that are left stay in the ring and the next scan reads them.
 *
 * @param enet_netif Private adapter state.
 */
ATTR_RAMFUNC static void hpm_lwip_enet_scan_rxdesc(hpm_lwip_enet_netif_t *enet_netif)
{
    const uint32_t qlen = enet_netif->rxdesc_num;
    uint32_t rx_cur = enet_netif->rx_cur;
    enet_ll_enh_desc_t *desc;

    /* Handle at most CONFIG_HPM_LWIP_ENET_RX_FRAMES_PER_SCAN frames per call.
     * A MAC that stays ahead of the CPU would otherwise keep this loop (and
     * the event loop that calls it) running without end, so the code after
     * them (the shell, the iperf poll) would not run; any descriptor left
     * behind is still OWN==0 and the next scan reads it, so nothing is lost. */
    for (uint32_t scanned = 0; scanned < CONFIG_HPM_LWIP_ENET_RX_FRAMES_PER_SCAN; scanned++) {
        desc = &enet_netif->rx_desc[rx_cur];

        if (enet_ll_enh_desc_rx_get_owner(desc)) {
            break;
        }
        if (enet_netif->rx_desc_priv_data[rx_cur].pbuf == NULL) {
            break;
        }
        if (enet_ll_enh_desc_rx_get_error_summary(desc)) {
            HPM_LWIP_ENET_LOG_RX_ERR(rx_cur, desc);
            hpm_lwip_enet_rx_drop_segs(enet_netif, rx_cur, rx_cur);
            rx_cur = (rx_cur + 1) % qlen;
            continue;
        }
        if (!enet_ll_enh_desc_rx_get_first(desc)) {
            HPM_LWIP_ENET_WLOG("rx orphan seg desc=%u\n", rx_cur);
            hpm_lwip_enet_rx_drop_segs(enet_netif, rx_cur, rx_cur);
            rx_cur = (rx_cur + 1) % qlen;
            continue;
        }

        /* Frame starts at fs; walk to its LS starting from fs itself, so a
         * single-descriptor frame (FS == LS) is caught on the first probe. */
        for (uint32_t fs = rx_cur, i = rx_cur; ;) {
            desc = &enet_netif->rx_desc[i];

            if (enet_ll_enh_desc_rx_get_owner(desc)) {
                goto done;      /* incomplete frame, stay on fs */
            }
            if (enet_netif->rx_desc_priv_data[i].pbuf == NULL) {
                goto done;      /* pbuf shortage, refill first */
            }
            if (enet_ll_enh_desc_rx_get_error_summary(desc)) {
                HPM_LWIP_ENET_WLOG("rx frame err desc=%u..%u\n", fs, i);
                HPM_LWIP_ENET_LOG_RX_ERR(i, desc);
                hpm_lwip_enet_rx_drop_segs(enet_netif, fs, i);
                rx_cur = (i + 1) % qlen;
                break;          /* restart scanning at the updated rx_cur */
            }
            if (enet_ll_enh_desc_rx_get_first(desc) && i != fs) {
                HPM_LWIP_ENET_WLOG("rx repeated FS at %u, previous frame dropped\n", i);
                hpm_lwip_enet_rx_drop_segs(enet_netif, fs, (i + qlen - 1) % qlen);
                fs = i;         /* new frame start, keep walking */
            }
            if (enet_ll_enh_desc_rx_get_last(desc)) {
                hpm_lwip_enet_rx_frame_input(enet_netif, fs, i);
                rx_cur = (i + 1) % qlen;
                break;          /* restart scanning at the updated rx_cur */
            }
            i = (i + 1) % qlen;
            /* Incomplete frame (no LS within a full ring traversal).
                * A jumbo frame whose length exceeds the aggregate RX ring
                * capacity (PBUF_POOL_BUFSIZE * qlen) can never be received
                * whole. If jumbo reception fails, size the ring so that
                * PBUF_POOL_BUFSIZE * qlen exceeds the configured maximum
                * frame length. */
            if (i == fs) {
                goto done;      /* whole ring walked, no LS: incomplete */
            }
        }
    }

done:
    enet_netif->rx_cur = rx_cur;
}

/*---------------------------------------------------------------------
 * Event loop (the ISR only sets st_flag; this consumes it)
 *---------------------------------------------------------------------*/

/**
 * @brief Process the deferred events of one netif.
 *
 * @param enet_netif Private adapter state.
 */
ATTR_RAMFUNC static void hpm_lwip_enet_event_handle(hpm_lwip_enet_netif_t *enet_netif)
{
    uint32_t flags= 0;

#if NO_SYS && CONFIG_HPM_LWIP_DMA_STATUS_LOG
    ENET_Type *enet = (ENET_Type *)enet_netif->bd_info.reg_base;
    uint32_t dma_status = enet_ll_dma_irq_get_status(enet);
    enet_ll_dma_irq_clr_status(enet, dma_status);

    if (dma_status & ENET_DMA_STATUS_TI_MASK) {
        HPM_LWIP_ENET_ATOMIC_SET_BIT(enet_netif->st_flag, HPM_LWIP_ENET_IRQ_TX);
    }
    if (dma_status & ENET_DMA_STATUS_RI_MASK) {
        HPM_LWIP_ENET_ATOMIC_SET_BIT(enet_netif->st_flag, HPM_LWIP_ENET_IRQ_RX);
    }
    if (dma_status & ENET_DMA_STATUS_RU_MASK) {
        HPM_LWIP_ENET_ATOMIC_SET_BIT(enet_netif->st_flag, HPM_LWIP_ENET_IRQ_RX_RBU);
    }
#endif

    /* Processing RX/TX can take long enough that the ISR sets st_flag again;
     * keep draining until no bits are left so a wake-up is never missed. */
    do {
        if ((flags = HPM_LWIP_ENET_ATOMIC_SET(enet_netif->st_flag, 0U)) != 0) {
            if (flags & HPM_LWIP_ENET_IRQ_TX) {
                HPM_LWIP_ENET_DLOG("IRQ_TX\n");
                enet_netif->irq_cnt.tx_pass++;
            }
            if (flags & HPM_LWIP_ENET_IRQ_RX) {
                HPM_LWIP_ENET_DLOG("IRQ_RX\n");
                enet_netif->irq_cnt.rx_pass++;
            }
            if (flags & HPM_LWIP_ENET_IRQ_RX_RBU) {
#if CONFIG_HPM_LWIP_DMA_STATUS_LOG
                HPM_LWIP_ENET_WLOG("IRQ_RBU: rx desc shortage"
                                "increase [bd_info.rxdesc_num] to reduce error\n");
#endif
            }
            if (flags & HPM_LWIP_ENET_IRQ_ERR) {
                HPM_LWIP_ENET_ELOG("IRQ_ERR\n");
            }
        }
        enet_netif->irq_cnt.pass_total++;

        hpm_lwip_enet_release_txdesc(enet_netif);
        hpm_lwip_enet_scan_rxdesc(enet_netif);
        hpm_lwip_enet_refill_rxdesc(enet_netif);
#if !NO_SYS
        enet_ll_dma_irq_enable(enet_netif->bd_info.reg_base, ENET_DMA_INTR_EN_TIE_MASK);
#endif
    } while (flags);
}

/**
 * @brief Process deferred events of every netif in the list.
 *
 * @param ctx Global context.
 */
ATTR_RAMFUNC static void hpm_lwip_enet_netif_ctx_handle(hpm_lwip_netif_ctx_t *ctx)
{
    hpm_lwip_enet_netif_t *enet_netif = ctx->enet_netif;

    while (enet_netif != NULL) {
        hpm_lwip_enet_event_handle(enet_netif);
        enet_netif = enet_netif->next;
    }
}

#if NO_SYS
ATTR_RAMFUNC void hpm_lwip_enet_event_handle_loop(void)
{
    hpm_lwip_enet_netif_ctx_handle(&g_netif_ctx);
    sys_check_timeouts();
}
#else
/**
 * @brief Dedicated event thread: blocked on the size-1 notification mbox,
 *        wakes on each ISR post and processes all netifs.
 *
 * @param arg Global context.
 */
ATTR_RAMFUNC static void hpm_lwip_enet_event_handle_thread(void *arg)
{
    hpm_lwip_netif_ctx_t *ctx = (hpm_lwip_netif_ctx_t *)arg;
    void *msg;

    for (;;) {
        sys_arch_mbox_fetch(&ctx->mbox, &msg, 100);
        hpm_lwip_enet_netif_ctx_handle(ctx);
    }
}
#endif

/*---------------------------------------------------------------------
 * ISR
 *---------------------------------------------------------------------*/

/**
 * @brief ENET IRQ handler.
 *
 * Clears the hardware pending bits and records events in st_flag; it never
 * touches queue pointers (only the event loop does).
 *
 * @param netif Netif owning this ENET instance.
 */
#if !NO_SYS
ATTR_RAMFUNC void hpm_lwip_enet_irq_handle(struct netif *netif)
{
    hpm_lwip_enet_netif_t *enet_netif = (hpm_lwip_enet_netif_t *)netif->state;
    ENET_Type *enet = (ENET_Type *)enet_netif->bd_info.reg_base;
    uint32_t dma_status = enet_ll_dma_irq_get_status(enet);
    uint32_t mac_status = enet_ll_mac_irq_get_status(enet);

    /* Clear the DMA status and the MAC-side RGSMIIIS/LPIIS bits. On HPM those
     * two MAC bits still assert the ENET IRQ even with INTR_MASK=0xFFFFFFFF,
     * so they must be cleared by reading their source registers XMII_CSR /
     * LPI_CSR (the LL layer has no API for them), otherwise the level
     * interrupt re-enters forever. */
    enet_ll_dma_irq_disable(enet, ENET_DMA_INTR_EN_TIE_MASK);
    enet_ll_dma_irq_clr_status(enet, dma_status);
    enet_netif->irq_cnt.irq_total++;
    if (ENET_INTR_STATUS_RGSMIIIS_GET(mac_status)) {
        (void)enet->XMII_CSR;
    }
    if (ENET_INTR_STATUS_LPIIS_GET(mac_status)) {
        (void)enet->LPI_CSR;
    }
    if (dma_status & ENET_DMA_STATUS_TI_MASK) {
        HPM_LWIP_ENET_ATOMIC_SET_BIT(enet_netif->st_flag, HPM_LWIP_ENET_IRQ_TX);
        enet_netif->irq_cnt.tx_irq++;
    }
    if (dma_status & ENET_DMA_STATUS_RI_MASK) {
        HPM_LWIP_ENET_ATOMIC_SET_BIT(enet_netif->st_flag, HPM_LWIP_ENET_IRQ_RX);
        enet_netif->irq_cnt.rx_irq++;
    }
    if (dma_status & ENET_DMA_STATUS_RU_MASK) {
        HPM_LWIP_ENET_ATOMIC_SET_BIT(enet_netif->st_flag, HPM_LWIP_ENET_IRQ_RX_RBU);
    }
    
    /* Wake the event thread. The box has room for one message; a post that
     * fails because it is already full is fine - the thread re-scans every
     * netif's st_flag on wake. */
    sys_mbox_trypost_fromisr(&enet_netif->netif_ctx->mbox, NULL);
}
#endif
/*---------------------------------------------------------------------
 * Hardware start / stop
 *---------------------------------------------------------------------*/

/**
 * @brief Start the ENET engines and enable interrupts.
 *
 * Idempotent; the DMA engines are started first and the MAC second (ENET
 * manual ordering).
 *
 * @param enet_netif Private adapter state.
 */
static void hpm_lwip_enet_hw_start(hpm_lwip_enet_netif_t *enet_netif)
{
    ENET_Type *enet = (ENET_Type *)enet_netif->bd_info.reg_base;

    if (enet_netif->hw_started) {
        return;
    }
    enet_ll_dma_tx_enable(enet, true);
    enet_ll_dma_rx_enable(enet, true);
    enet_ll_mac_tx_enable(enet, true);
    enet_ll_mac_rx_enable(enet, true);
#if !NO_SYS
    enet_ll_dma_irq_enable(enet, HPM_LWIP_ENET_DMA_IRQ_MASK);
    intc_m_enable_irq(enet_netif->bd_info.irq_num);
#endif
    enet_netif->hw_started = true;
}

/**
 * @brief Stop the ENET engines and disable interrupts.
 *
 * @param enet_netif Private adapter state.
 */
static void hpm_lwip_enet_hw_stop(hpm_lwip_enet_netif_t *enet_netif)
{
    ENET_Type *enet = (ENET_Type *)enet_netif->bd_info.reg_base;

    if (!enet_netif->hw_started) {
        return;
    }
#if !NO_SYS
    intc_m_disable_irq(enet_netif->bd_info.irq_num);
    enet_ll_dma_irq_disable(enet, HPM_LWIP_ENET_DMA_IRQ_MASK);
#endif
    enet_ll_dma_tx_enable(enet, false);
    enet_ll_dma_rx_enable(enet, false);
    enet_ll_mac_tx_enable(enet, false);
    enet_ll_mac_rx_enable(enet, false);
    enet_netif->hw_started = false;
}

/**
 * @brief Start/stop the ENET hardware on netif_set_up()/netif_set_down().
 */
static void hpm_lwip_enet_ext_cb(struct netif *netif, netif_nsc_reason_t reason,
                                 const netif_ext_callback_args_t *args)
{
    /* After hpm_lwip_ethernetif_init(), netif->state points at the private
     * adapter structure (it held the bd_info only until init). */
    hpm_lwip_enet_netif_t *enet_netif = (hpm_lwip_enet_netif_t *)netif->state;

    if (reason == LWIP_NSC_STATUS_CHANGED) {
        if (args->status_changed.state) {
            hpm_lwip_enet_hw_start(enet_netif);
        } else {
            hpm_lwip_enet_hw_stop(enet_netif);
        }
    }
}

/*---------------------------------------------------------------------
 * Initialization
 *---------------------------------------------------------------------*/

/**
 * @brief Map an MTU to the MAC max-frame class.
 *
 * @param mtu MTU in bytes.
 * @return Max-frame class for enet_ll_mac_init().
 */
static enet_ll_mac_max_frame_t hpm_lwip_enet_mtu_to_max_frame(uint16_t mtu)
{
    if (mtu <= 1500) {
        return ENET_LL_MAC_MAX_FRAME_NORMAL;
    }
    if (mtu <= 2048) {
        return ENET_LL_MAC_MAX_FRAME_2K;
    }
    return ENET_LL_MAC_MAX_FRAME_JUMBO;
}

#if CONFIG_HPM_ENET_LWIP_PTP_ENABLE
uint32_t hpm_lwip_enet_get_ptp_clk_freq_hz(struct netif *netif)
{
    hpm_lwip_enet_netif_t *enet_netif = (hpm_lwip_enet_netif_t *)netif->state;
    return enet_netif->bd_info.ptp_clk_freq_hz;
}

void *hpm_lwip_enet_get_ptp_base(struct netif *netif)
{
    hpm_lwip_enet_netif_t *enet_netif = (hpm_lwip_enet_netif_t *)netif->state;
    return enet_netif->bd_info.reg_base;
}

void hpm_lwip_pbuf_timestamp_info(struct pbuf *pbuf, uint32_t *flag, enet_ll_ptp_time_t *ts)
{
    if (pbuf == NULL) {
        return;
    }

    if (flag != NULL) {
        *flag = pbuf->ts_flags;
    }

    if (ts != NULL) {
        ts->sec = pbuf->ts_sec;
        ts->nsec = pbuf->ts_nsec;
    }
}

/**
 * @brief Bring up the PTP timestamp engine for this netif.
 *
 * The order is fixed: the engine must be enabled first (enet_ll_ptp_init() refuses a
 * suspended generator and drops the configuration), then the mode bits with the
 * ssinc/addend computed from the real PTP reference clock, then the initial system
 * time. RX timestamps are taken on every received frame (TSENALL); TX timestamps are
 * enabled per descriptor at init (TTSE on every TX descriptor, see
 * hpm_lwip_enet_hw_init).
 *
 * @param enet_netif Private adapter state.
 * @return status_success on success, an error code otherwise.
 */
static hpm_stat_t hpm_lwip_enet_ptp_hw_init(hpm_lwip_enet_netif_t *enet_netif)
{
    ENET_Type *enet = (ENET_Type *)enet_netif->bd_info.reg_base;
    enet_ll_ptp_config_t cfg;
    enet_ll_ptp_time_t init_time;
    hpm_stat_t stat;

    /* TSENA first: enet_ll_ptp_init() drops the configuration on a suspended engine. */
    stat = enet_ll_ptp_enable(enet, true);
    if (stat != status_success) {
        return stat;
    }

    stat = enet_ll_ptp_get_defconfig(enet, &cfg);
    if (stat != status_success) {
        return stat;
    }

    /* ssinc/addend must match the real PTP reference clock; the defconfig value is
     * only a placeholder. */
    stat = enet_ll_ptp_calc_ssinc_addend(enet_netif->bd_info.ptp_clk_freq_hz,
                                         &cfg.ssinc, &cfg.addend);
    if (stat != status_success) {
        return stat;
    }

    /* RX: timestamp every received frame (TSENALL). all_frames is already the
     * defconfig default; set it explicitly together with the snapshot fallback, so
     * P2P event messages keep getting RX timestamps even if someone later turns
     * all_frames off trusting the snapshot classification alone. */
    cfg.all_frames = true;
    cfg.snapshot = ENET_LL_PTP_SNAPSHOT_P2P_EVENT;

    stat = enet_ll_ptp_init(enet, &cfg);
    if (stat != status_success) {
        return stat;
    }

    /* A non-zero initial seconds value keeps the timestamps directly checkable
     * (sec ~1.6e9, nsec < 1e9); the time synchronization layer reprograms it later. */
    if (CONFIG_HPM_ENET_LWIP_PTP_INIT_TIME_SEC != 0U) {
        init_time.sec = CONFIG_HPM_ENET_LWIP_PTP_INIT_TIME_SEC;
        init_time.nsec = 0;
        stat = enet_ll_ptp_set_systime(enet, &init_time);
        if (stat != status_success) {
            return stat;
        }
    }

    return status_success;
}
#endif

/**
 * @brief Program the ENET hardware: DMA/MAC init, descriptor rings, RX pbufs.
 *
 * @param enet_netif Private adapter state.
 * @return status_success on success, an error code otherwise.
 */
static hpm_stat_t hpm_lwip_enet_hw_init(hpm_lwip_enet_netif_t *enet_netif)
{
    hpm_lwip_bd_info_t *bd_info = &enet_netif->bd_info;
    ENET_Type *enet = (ENET_Type *)bd_info->reg_base;
    enet_ll_dma_config_t dma_cfg;
    enet_ll_mac_config_t mac_cfg;
    uint32_t tx_desc_addr;
    uint32_t rx_desc_addr;
    hpm_stat_t stat;
    uint32_t i;

    if (bd_info->hw_init) {
        bd_info->hw_init(bd_info);
    }

    enet_ll_dma_get_defconfig(enet, &dma_cfg);
    /* RX interrupt coalescing window (see CONFIG_HPM_LWIP_ENET_RX_RIWT).
     * Non-zero arms the watchdog, which forces one RI per window when the RX
     * descriptors are DIC-gated below. 0 keeps the per-frame RI behavior. */
    dma_cfg.rx_riwt = (uint8_t)CONFIG_HPM_LWIP_ENET_RX_RIWT;
    if (enet_netif->bd_info.mtu > 1500) {
        /* RX cut-through: in store-and-forward mode the MTL drops any frame
         * longer than the 2KB RX FIFO (verified on jumbo). TX store-and-forward
         * handles large frames, keep the default. */
        dma_cfg.rx_mode = ENET_LL_DMA_RX_MODE_128;
    }
    stat = enet_ll_dma_init(enet, &dma_cfg);
    if (stat != status_success) {
        return stat;
    }

    tx_desc_addr = core_local_mem_to_sys_address(CONFIG_HPM_LWIP_ENET_CORE_ID, (uint32_t)enet_netif->tx_desc);
    rx_desc_addr = core_local_mem_to_sys_address(CONFIG_HPM_LWIP_ENET_CORE_ID, (uint32_t)enet_netif->rx_desc);
    enet_ll_dma_set_tx_desc_list_addr(enet, tx_desc_addr);
    enet_ll_dma_set_rx_desc_list_addr(enet, rx_desc_addr);

    /* MAC: max_frame follows the MTU class. CST stays 0 (default): FCS
     * stripping is unreliable here - CST applies only to Ether-type frames
     * (L/T >= 1536), not 802.3 Length frames, and it is invalid while the RX
     * checksum engine (IPC) below is enabled (GMAC databook). So the MAC
     * keeps the FCS and RDES0.FL includes it; rx_frame_input() subtracts the
     * 4 FCS bytes before handing the frame to the stack. */
    enet_ll_mac_get_defconfig(enet, &mac_cfg);
    mac_cfg.interface = bd_info->if_type;
    mac_cfg.max_frame = hpm_lwip_enet_mtu_to_max_frame(enet_netif->bd_info.mtu);
    mac_cfg.crc_strip_type = false;
    stat = enet_ll_mac_init(enet, &mac_cfg);
    if (stat != status_success) {
        return stat;
    }
    enet_ll_mac_addr_set(enet, 0, enet_netif->bd_info.mac);
    /* RX checksum offload (IPC): on by default, dropped only when lwIP is
     * configured to check every RX checksum in software. */
#if (CHECKSUM_CHECK_IP & CHECKSUM_CHECK_UDP & \
     CHECKSUM_CHECK_TCP & CHECKSUM_CHECK_ICMP) == 1
    enet_ll_mac_rx_ipc_enable(enet, false);
#else
    enet_ll_mac_rx_ipc_enable(enet, true);
#endif

    /* TX ring: the frame-invariant fields are programmed once here; the
     * frame-varying ones (buffers, FS/LS, OWN) are set per-frame in
     * low_level_output(). IC stays enabled on every descriptor - each
     * completed descriptor raises TI and release_txdesc() reaps them in bulk.
     * CIC follows the MTU class: normal frames use the hardware checksum,
     * 2K/jumbo disable it so lwIP generates the checksum in software. */
    enet_ll_enh_desc_tx_cfg_t dcfg;

    enet_ll_enh_desc_tx_get_defconfig(&dcfg);
    if (enet_netif->bd_info.mtu > 1500) {
        dcfg.cic = ENET_LL_ENH_DESC_TX_CIC_DISABLE;
    } else {
        dcfg.cic = ENET_LL_ENH_DESC_TX_CIC_IP_PSEUDOHEADER;
    }
#if CONFIG_HPM_ENET_LWIP_PTP_ENABLE
    if (enet_netif->bd_info.ptp_enable) {
        /* TTSE on every descriptor once and for all: the field is valid on the
         * first segment, so "all set" equals "every frame stamped", and the DMA
         * writes the control bits back, so it survives the ring reuse. */
        dcfg.ttse = true;
    }
#endif

    for (i = 0; i < enet_netif->txdesc_num; i++) {
        dcfg.ter = (i == enet_netif->txdesc_num - 1);
        enet_ll_enh_desc_tx_prepare(&enet_netif->tx_desc[i], &dcfg);
    }

    /* RX ring: prefetch pbufs and hand them to the DMA. Out of pbufs here is
     * a configuration error (pool too small); report it and let the caller
     * clean up. */
    for (i = 0; i < enet_netif->rxdesc_num; i++) {
        struct pbuf *p = pbuf_alloc(PBUF_RAW, PBUF_POOL_BUFSIZE, PBUF_POOL);
        enet_ll_enh_desc_rx_cfg_t rcfg;
        uint32_t buf1_size, buf2_size;

        if (p == NULL) {
            HPM_LWIP_ENET_ELOG("rx pbuf alloc failed at init; increase [PBUF_POOL_SIZE]\n");
            return status_fail;
        }
        enet_netif->rx_desc_priv_data[i].pbuf = p;
        hpm_lwip_enet_rx_buf_invalidate(p);
        hpm_lwip_enet_rx_split_pbuf(&buf1_size, &buf2_size);
        enet_ll_enh_desc_rx_get_defconfig(&rcfg);
#if (CONFIG_HPM_LWIP_ENET_RX_RIWT != 0)
        /* Coalesce: suppress the per-frame RI (RDES1[31] DIC); the RX
         * interrupt watchdog programmed in the DMA config above raises one RI
         * per coalescing window instead. Only together - DIC without the
         * watchdog would stall RX on sparse traffic. */
        rcfg.dic = true;
#endif

        rcfg.buffer1 = core_local_mem_to_sys_address(CONFIG_HPM_LWIP_ENET_CORE_ID, (uint32_t)p->payload);
        rcfg.rbs1 = (uint16_t)buf1_size;
        if (buf2_size != 0) {
            rcfg.buffer2 = core_local_mem_to_sys_address(CONFIG_HPM_LWIP_ENET_CORE_ID, (uint32_t)p->payload + buf1_size);
            rcfg.rbs2 = (uint16_t)buf2_size;
        }
        rcfg.rer = (i == enet_netif->rxdesc_num - 1);
        enet_ll_enh_desc_rx_prepare(&enet_netif->rx_desc[i], &rcfg);
        enet_ll_enh_desc_rx_set_owner(&enet_netif->rx_desc[i], true);
    }

    return status_success;
}

/**
 * @brief Bind every TX descriptor to its own alignment-copy buffer.
 *
 * One mem_malloc'd block is sliced into MEM_ALIGNMENT-byte buffers, one
 * permanently assigned to each tx_desc_priv_data[].unalign_buf, so the TX
 * hot path never allocates/frees: the descriptor OWN bit serializes CPU
 * writes against DMA reads, and release/ERROR never touch the buffers. The
 * block start is rounded up to MEM_ALIGNMENT manually, keeping the scheme
 * independent of the allocator's alignment guarantee.
 *
 * @param enet_netif Private adapter with tx_desc_priv_data allocated.
 */
static void hpm_lwip_enet_tx_unalign_buf_bind(hpm_lwip_enet_netif_t *enet_netif)
{
    uint32_t desc_cnt;
    uint32_t block_bytes;
    uint32_t desc_idx;
    uint8_t *buf_block;     /* mem_malloc result, alignment not assumed */
    uint8_t *buf_base;      /* first buffer: buf_block rounded up */

    desc_cnt = enet_netif->txdesc_num;
    block_bytes = desc_cnt * MEM_ALIGNMENT + (MEM_ALIGNMENT - 1);

    buf_block = (uint8_t *)mem_malloc(block_bytes);
    HPM_LWIP_ENET_ASSERT(buf_block != NULL,
        "no memory for TX unaligned copy buffers (%u B); increase [MEM_SIZE]",
        block_bytes);
    enet_netif->tx_unalign_buf_block = buf_block;

    buf_base = (uint8_t *)(((uint32_t)buf_block + (MEM_ALIGNMENT - 1))
                           & ~(uint32_t)(MEM_ALIGNMENT - 1));

    for (desc_idx = 0; desc_idx < desc_cnt; desc_idx++) {
        enet_netif->tx_desc_priv_data[desc_idx].unalign_buf =
            buf_base + desc_idx * MEM_ALIGNMENT;
    }
}

static const char *hpm_lwip_enet_if_type_str(enet_ll_mac_interface_t if_type)
{
    switch (if_type) {
    case ENET_LL_MAC_IF_MII:
        return "mii";
    case ENET_LL_MAC_IF_RGMII:
        return "rgmii";
    case ENET_LL_MAC_IF_RMII:
        return "rmii";
    default:
        return "unknown";
    }
}

err_t hpm_lwip_ethernetif_init(struct netif *netif)
{
    /* On entry netif->state still holds the caller-built bd_info; it is
     * replaced by the private adapter structure below. */
    hpm_lwip_bd_info_t *bd = (hpm_lwip_bd_info_t *)netif->state;
    hpm_lwip_enet_netif_t *enet_netif;
    hpm_stat_t stat;
    uint32_t lock_state;

    /* Create the shared global resources (mbox, event thread) on the first
     * init only, outside the lock below: the RTOS calls may block. */
    hpm_lwip_enet_ctx_init(&g_netif_ctx);

    /* Init is single-threaded; one interrupt lock around the whole body keeps
     * every shared pool/list access atomic instead of splitting them. */
    lock_state = HPM_LWIP_ENET_LOCK();

    enet_netif = (hpm_lwip_enet_netif_t *)mem_malloc(sizeof(*enet_netif));
    HPM_LWIP_ENET_ASSERT(enet_netif != NULL,
                         "no memory for netif private data; increase [MEM_SIZE]");
    memset(enet_netif, 0, sizeof(*enet_netif));
#if !NO_SYS
    HPM_LWIP_ENET_ASSERT(sys_mutex_new(&enet_netif->lock) == ERR_OK,
                         "netif lock create failed");
#endif
    enet_netif->netif = netif;
    enet_netif->bd_info = *bd;
    enet_netif->rxdesc_num = bd->rxdesc_num;
    enet_netif->txdesc_num = bd->txdesc_num;
    enet_netif->netif_ctx = &g_netif_ctx;

    HPM_LWIP_ENET_ILOG("%c%c%u: mac=%02x:%02x:%02x:%02x:%02x:%02x mtu=%u if_type=%s\n",
                       bd->name[0], bd->name[1], (uint32_t)netif->num,
                       bd->mac[0], bd->mac[1], bd->mac[2],
                       bd->mac[3], bd->mac[4], bd->mac[5],
                       bd->mtu, hpm_lwip_enet_if_type_str(bd->if_type));
    HPM_LWIP_ENET_ILOG("%c%c%u: reg_base=0x%08x irq_num=%u rxdesc_num=%u txdesc_num=%u\n",
                       bd->name[0], bd->name[1], (uint32_t)netif->num,
                       (uint32_t)bd->reg_base, bd->irq_num,
                       bd->rxdesc_num, bd->txdesc_num);
#if CONFIG_HPM_ENET_LWIP_PTP_ENABLE
    HPM_LWIP_ENET_ILOG("%c%c%u: ptp_enable=%u ptp_clk_freq_hz=%u\n",
                       bd->name[0], bd->name[1], (uint32_t)netif->num,
                       (uint32_t)bd->ptp_enable, bd->ptp_clk_freq_hz);
#endif

    /* Slice contiguous RX and TX ranges out of the descriptor pool. */
    enet_netif->rx_desc = hpm_lwip_enet_alloc_desc(bd->rxdesc_num);
    enet_netif->tx_desc = hpm_lwip_enet_alloc_desc(bd->txdesc_num);
    HPM_LWIP_ENET_ASSERT(enet_netif->rx_desc != NULL && enet_netif->tx_desc != NULL,
                         "descriptor pool allocation failed; increase [CONFIG_HPM_ENET_LWIP_DESC_POOL_NUM]");

    enet_netif->rx_desc_priv_data = (hpm_rxdesc_priv_data_t *)mem_malloc(
        bd->rxdesc_num * sizeof(hpm_rxdesc_priv_data_t));
    enet_netif->tx_desc_priv_data = (hpm_txdesc_priv_data_t *)mem_malloc(
        bd->txdesc_num * sizeof(hpm_txdesc_priv_data_t));
    HPM_LWIP_ENET_ASSERT(enet_netif->rx_desc_priv_data != NULL && enet_netif->tx_desc_priv_data != NULL,
                         "no memory for descriptor private data; increase [MEM_SIZE]");
    memset(enet_netif->rx_desc_priv_data, 0, bd->rxdesc_num * sizeof(hpm_rxdesc_priv_data_t));
    memset(enet_netif->tx_desc_priv_data, 0, bd->txdesc_num * sizeof(hpm_txdesc_priv_data_t));
    hpm_lwip_enet_tx_unalign_buf_bind(enet_netif);

    stat = hpm_lwip_enet_hw_init(enet_netif);
    HPM_LWIP_ENET_ASSERT(stat == status_success, "enet hw init failed: %d", (int)stat);
#if CONFIG_HPM_ENET_LWIP_PTP_ENABLE
    if (bd->ptp_enable) {
        HPM_LWIP_ENET_ASSERT(bd->ptp_clk_freq_hz != 0,
                             "ptp_enable requires a non-zero [bd_info.ptp_clk_freq_hz]");
        stat = hpm_lwip_enet_ptp_hw_init(enet_netif);
        HPM_LWIP_ENET_ASSERT(stat == status_success, "enet ptp hw init failed: %d", (int)stat);
    }
#endif

    /* Every fallible step above is asserted, so by now all resources exist;
     * only now link into the global netif list and hand it over to lwIP. */
    enet_netif->next = g_netif_ctx.enet_netif;
    g_netif_ctx.enet_netif = enet_netif;

    /* From here on netif->state permanently points at the private adapter,
     * so every other entry (low_level_output, ISR, callbacks) recovers it by
     * casting netif->state to hpm_lwip_enet_netif_t. */
    netif->state = enet_netif;
    /* 2-char netif name hint from the board (e.g. {'e','0'}). */
    netif->name[0] = bd->name[0];
    netif->name[1] = bd->name[1];
    netif->mtu = bd->mtu;
    netif->hwaddr_len = 6;
    memcpy(netif->hwaddr, bd->mac, 6);
    netif->linkoutput = low_level_output;
    netif->output = etharp_output;
    netif->flags |= NETIF_FLAG_BROADCAST | NETIF_FLAG_ETHARP |
                    NETIF_FLAG_IGMP;

    if (bd->mtu <= 1500) {
        /* Normal frame: TX checksums are computed by the hardware (CIC=3), so
         * tell lwIP not to generate them in software; RX stays on the lwIP
         * software check as a safety net. */
        NETIF_SET_CHECKSUM_CTRL(netif,
            NETIF_CHECKSUM_ENABLE_ALL &
            ~(NETIF_CHECKSUM_GEN_IP | NETIF_CHECKSUM_GEN_UDP |
              NETIF_CHECKSUM_GEN_TCP | NETIF_CHECKSUM_GEN_ICMP));
    } else {
        /* 2K/jumbo: TX checksums are generated by lwIP (CIC=0 in the driver). */
        NETIF_SET_CHECKSUM_CTRL(netif, NETIF_CHECKSUM_ENABLE_ALL);
    }

    /* netif_add_ext_callback() fills callback_fn itself. */
    netif_add_ext_callback(&enet_netif->ext_cb, hpm_lwip_enet_ext_cb);

    hpm_lwip_enet_hw_start(enet_netif);
    HPM_LWIP_ENET_UNLOCK(lock_state);

    return ERR_OK;
}

/*---------------------------------------------------------------------
 * PHY integration
 *---------------------------------------------------------------------*/
#if defined(CONFIG_HPM_ENET_PHY) && CONFIG_HPM_ENET_PHY

/**
 * @brief Convert a PHY speed enum to the LL MAC speed enum.
 *
 * @param speed PHY speed.
 * @return LL MAC speed.
 */
static enet_ll_mac_speed_t hpm_lwip_enet_phy_speed_conv(hpm_enet_phy_speed_t speed)
{
    switch (speed) {
    case HPM_ENET_PHY_SPEED_10M:
        return ENET_LL_MAC_SPEED_10M;
    case HPM_ENET_PHY_SPEED_100M:
        return ENET_LL_MAC_SPEED_100M;
    case HPM_ENET_PHY_SPEED_1000M:
        return ENET_LL_MAC_SPEED_1000M;
    default:
        return ENET_LL_MAC_SPEED_1000M;
    }
}

/**
 * @brief Periodic PHY poll, restarted with sys_timeout().
 *
 * @param arg Global context.
 */
static void hpm_lwip_enet_phy_poll(void *arg)
{
    hpm_lwip_netif_ctx_t *ctx = (hpm_lwip_netif_ctx_t *)arg;

    /* Restart the timer with the configured period so the first run and
     * every later run use the same interval. */
    sys_timeout(ctx->phy_poll_period_ms, hpm_lwip_enet_phy_poll, ctx);
    hpm_enet_phy_dev_poll_per_sec();
}

void hpm_lwip_enet_phy_poll_start(void)
{
    hpm_lwip_netif_ctx_t *ctx = &g_netif_ctx;
    uint32_t lock_state;
    bool started;

    lock_state = HPM_LWIP_ENET_LOCK();
    started = ctx->phy_polled;
    ctx->phy_polled = true;
    /* Fixed 1 Hz poll period. */
    ctx->phy_poll_period_ms = 1000;
    HPM_LWIP_ENET_UNLOCK(lock_state);

    if (started) {
        return;
    }
    sys_timeout(ctx->phy_poll_period_ms, hpm_lwip_enet_phy_poll, ctx);
}

/**
 * @brief Link change callback: notify lwIP and push the negotiated speed
 *        down to the MAC.
 */
static void hpm_lwip_enet_phy_adjust_link(hpm_enet_phy_dev_t *phydev, void *priv,
                                          hpm_enet_phy_link_event_t event,
                                          hpm_enet_phy_speed_t speed,
                                          hpm_enet_phy_duplex_t duplex)
{
    struct netif *netif = (struct netif *)priv;
    /* After hpm_lwip_ethernetif_init(), netif->state points at the private
     * adapter structure (it held the bd_info only until init). */
    hpm_lwip_enet_netif_t *enet_netif = (hpm_lwip_enet_netif_t *)netif->state;
    const char *phy_name = hpm_enet_phy_get_name(phydev);

    if (event == HPM_ENET_PHY_LINK_DOWN) {
        netif_set_link_down(netif);
        HPM_LWIP_ENET_ILOG("%c%c%d(%s@%d): link down\n",
                           netif->name[0], netif->name[1], netif->num,
                           phy_name, phydev->bd_info.phy_addr);
    } else {
        enet_ll_mac_set_link_mode((ENET_Type *)enet_netif->bd_info.reg_base,
                                  hpm_lwip_enet_phy_speed_conv(speed),
                                  (duplex == HPM_ENET_PHY_DUPLEX_FULL));
        netif_set_link_up(netif);
        HPM_LWIP_ENET_ILOG("%c%c%d(%s@%d): link up speed=%s duplex=%s\n",
                           netif->name[0], netif->name[1], netif->num,
                           phy_name, phydev->bd_info.phy_addr,
                           hpm_enet_phy_speed_str(speed), hpm_enet_phy_duplex_str(duplex));
    }
}

err_t hpm_lwip_enet_bind_phy(struct netif *netif, hpm_enet_phy_dev_t *phydev)
{
    /* After hpm_lwip_ethernetif_init(), netif->state points at the private
     * adapter structure (it held the bd_info only until init). */
    if (!netif || !netif->state) {
        return ERR_ARG;
    }

    hpm_lwip_enet_netif_t *enet_netif = (hpm_lwip_enet_netif_t *)netif->state;

    enet_netif->phydev = phydev;
    hpm_enet_phy_register_adjust_link(phydev, hpm_lwip_enet_phy_adjust_link, netif);

    return ERR_OK;
}

hpm_enet_phy_dev_t *hpm_lwip_enet_get_phy(struct netif *netif)
{
    if (!netif || !netif->state) {
        return NULL;
    }

    hpm_lwip_enet_netif_t *enet_netif = (hpm_lwip_enet_netif_t *)netif->state;

    return enet_netif->phydev;
}
#endif /* CONFIG_HPM_ENET_PHY */
