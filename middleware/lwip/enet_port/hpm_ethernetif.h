/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef HPM_ETHERNETIF_H
#define HPM_ETHERNETIF_H

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <lwip/netif.h>
#include "hpm_enet_ll_drv.h"

/*---------------------------------------------------------------------
 * Logging
 *
 * Level-conditional macros, one per severity, following the hpm_enet_phy
 * style. The active level is HPM_LWIP_ENET_LOG_LEVEL; messages below it are
 * compiled out. DLOG is the debug probe for driver bring-up.
 *---------------------------------------------------------------------*/

#define HPM_LWIP_ENET_LOG_LEVEL_DEBUG 4   /**< debug probe, disabled by default */
#define HPM_LWIP_ENET_LOG_LEVEL_INFO  3   /**< normal flow info */
#define HPM_LWIP_ENET_LOG_LEVEL_WARN  2   /**< recoverable anomaly */
#define HPM_LWIP_ENET_LOG_LEVEL_ERR   1   /**< unrecoverable error */

#ifndef HPM_LWIP_ENET_LOG_LEVEL
#define HPM_LWIP_ENET_LOG_LEVEL HPM_LWIP_ENET_LOG_LEVEL_INFO
#endif

#define HPM_LWIP_ENET_PRINTF(fmt, ...) printf(fmt, ##__VA_ARGS__)

/**
 * @brief Assert a fatal condition; on failure print and halt forever.
 *
 * lwIP has no reliable rollback for a failed init, so a broken assumption
 * must stop execution rather than continue in a corrupt state.
 */
#define HPM_LWIP_ENET_ASSERT(cond, fmt, ...) do { \
        if (!(cond)) { \
            HPM_LWIP_ENET_PRINTF("[lwip_enet] assert: " fmt "\n", ##__VA_ARGS__); \
            while (1) { } \
        } \
    } while (0)

#if HPM_LWIP_ENET_LOG_LEVEL >= HPM_LWIP_ENET_LOG_LEVEL_DEBUG
#define HPM_LWIP_ENET_DLOG(fmt, ...) ({\
    printf("[lwip_enet] [D: %s:%u]: ", __func__, __LINE__);\
    printf(fmt, ##__VA_ARGS__);\
})
#else
#define HPM_LWIP_ENET_DLOG(fmt, ...)
#endif

#if HPM_LWIP_ENET_LOG_LEVEL >= HPM_LWIP_ENET_LOG_LEVEL_INFO
#define HPM_LWIP_ENET_ILOG(fmt, ...) ({\
    printf("[lwip_enet] [I: %s:%u]: ", __func__, __LINE__);\
    printf(fmt, ##__VA_ARGS__);\
})
#else
#define HPM_LWIP_ENET_ILOG(fmt, ...)
#endif

#if HPM_LWIP_ENET_LOG_LEVEL >= HPM_LWIP_ENET_LOG_LEVEL_WARN
#define HPM_LWIP_ENET_WLOG(fmt, ...) ({\
    printf("[lwip_enet] [W: %s:%u]: ", __func__, __LINE__);\
    printf(fmt, ##__VA_ARGS__);\
})
#else
#define HPM_LWIP_ENET_WLOG(fmt, ...)
#endif

#if HPM_LWIP_ENET_LOG_LEVEL >= HPM_LWIP_ENET_LOG_LEVEL_ERR
#define HPM_LWIP_ENET_ELOG(fmt, ...) ({\
    printf("[lwip_enet] [E: %s:%u]: ", __func__, __LINE__);\
    printf(fmt, ##__VA_ARGS__);\
})
#else
#define HPM_LWIP_ENET_ELOG(fmt, ...)
#endif

/**
 * @brief Total descriptor pool size shared by all netifs.
 *
 * Each netif slices bd_info.rxdesc_num + txdesc_num descriptors out of this
 * pool; both the RX and the TX range stay contiguous so the DMA rings work.
 */
#ifndef CONFIG_HPM_ENET_LWIP_DESC_POOL_NUM
#define CONFIG_HPM_ENET_LWIP_DESC_POOL_NUM  128
#endif

/**
 * @brief PTP timestamp support switch (off by default).
 *
 * Define CONFIG_HPM_ENET_LWIP_PTP_ENABLE as 1 to compile the PTP timestamp support in
 * (it costs a few bytes per pbuf and a little code, so it is opt-in). Once compiled in,
 * enable it per netif through the bd_info fields:
 *
 *      hpm_lwip_bd_info_t bd;
 *      ...
 *      bd.ptp_enable       = true;                     // timestamp this netif
 *      bd.ptp_clk_freq_hz  = clock_get_frequency(...); // PTP reference clock
 *
 * Compile-time hard requirement: with the feature enabled, lwipopts.h must define
 * LWIP_PBUF_CUSTOM_DATA (three volatile uint32_t fields) and LWIP_PBUF_CUSTOM_DATA_INIT(p),
 * because the integration layer stores the timestamp in struct pbuf itself:
 *
 *      #define LWIP_PBUF_CUSTOM_DATA       \
 *          volatile uint32_t ts_sec;       \
 *          volatile uint32_t ts_nsec;      \
 *          volatile uint32_t ts_flags;
 *      #define LWIP_PBUF_CUSTOM_DATA_INIT(p)  do {                \
 *          (p)->ts_sec = 0; (p)->ts_nsec = 0; (p)->ts_flags = 0; } while (0)
 *
 * The INIT macro must clear the fields on every pbuf_alloc (it is hooked into
 * pbuf_init_alloced_pbuf, covering every allocation path). Keep the definitions in
 * lwipopts.h so struct pbuf is laid out identically in every translation unit.
 * Note: lwip's opt.h defines empty defaults for both macros, so omitting the
 * definitions does not stop the build here - the failure shows up later as
 * "no member named ts_sec/ts_nsec/ts_flags" when this file uses them.
 */
#ifndef CONFIG_HPM_ENET_LWIP_PTP_ENABLE
#define CONFIG_HPM_ENET_LWIP_PTP_ENABLE  0
#endif

/**
 * @brief Initial PTP system time in seconds, programmed at netif init.
 *
 * Non-zero so the timestamps are directly checkable on a console (sec ~1.6e9,
 * nsec < 1e9); set to 0 to keep the engine at zero until integration code
 * programs it via enet_ll_ptp_set_systime().
 */
#ifndef CONFIG_HPM_ENET_LWIP_PTP_INIT_TIME_SEC
#define CONFIG_HPM_ENET_LWIP_PTP_INIT_TIME_SEC  1651074120U
#endif

/**
 * @brief Core ID used to convert local (FAST_RAM/DLM) addresses to the
 *        system addresses the DMA sees.
 */
#ifndef CONFIG_HPM_LWIP_ENET_CORE_ID
#define CONFIG_HPM_LWIP_ENET_CORE_ID   HPM_CORE0
#endif

/**
 * @brief Max size of one TX buffer.
 *
 * The GMAC enhanced-descriptor buffer size field is 13 bits (max 8191);
 * hpm_ethernetif.c enforces <= 8191 at compile time.
 */
#ifndef CONFIG_HPM_TXDESC_BUF_MAX_SIZE
#define CONFIG_HPM_TXDESC_BUF_MAX_SIZE 4096
#endif

/**
 * @brief Max TX descriptor-shortage waits before a frame is dropped.
 *
 * lwIP applies no backpressure, so low_level_output() polls until the DMA
 * releases descriptors. This bounds that wait: after this many iterations the
 * frame is dropped and an error is returned, so a stalled DMA (e.g. link down)
 * cannot hang the stack forever.
 *
 * Timing reference for sizing the budget: a maximum-size frame keeps its TX
 * descriptor busy for roughly its wire time, about 123 us at 100M and 13 us
 * at 1G Ethernet, while one CPU cycle costs about 1.66 ns (~600 MHz). 100000
 * iterations therefore far exceeds the time to drain the whole ring on a live
 * link, so the bound only trips when the DMA is genuinely stuck.
 */
#ifndef CONFIG_HPM_LWIP_ENET_TX_RETRY
#define CONFIG_HPM_LWIP_ENET_TX_RETRY  100000
#endif

/**
 * @brief Poll the DMA status registers in the event loop when NO_SYS=1.
 *
 * NO_SYS=1 skips the ENET interrupts in hw_start(), so no ISR ever sets
 * st_flag and the event loop cannot see the peripheral state. With this
 * enabled, the event loop reads the DMA status (TI/RI/RU), mirrors the bits
 * into st_flag and logs them, so bring-up can locate the peripheral state
 * (TX done, RX done, RX buffer unavailable). For debugging only; 0 by default.
 */
#ifndef CONFIG_HPM_LWIP_DMA_STATUS_LOG
#define CONFIG_HPM_LWIP_DMA_STATUS_LOG 0
#endif

/**
 * @brief Enable the RX error (ES) detailed status log in scan_rxdesc().
 *
 * On an RX error the scan prints the full RDES0 status (DE/LE/OE/RE/RWT/DBE/
 * CE/LC/giant/IPC-check/FL) and, when DE (descriptor error) is set, a hint to
 * enlarge the RX descriptor count. Set to 0 to compile both out when error
 * frames are expected and the noise is not wanted. 1 by default, so the log
 * is on.
 */
#ifndef CONFIG_HPM_LWIP_RX_ES_LOG
#define CONFIG_HPM_LWIP_RX_ES_LOG 1
#endif

/**
 * @brief RX interrupt coalescing: Receive Interrupt Watchdog Timer count.
 *
 * Non-zero: the DMA RX descriptors are programmed with DIC=1 (no per-frame RI)
 * and the watchdog forces one RI after rx_riwt x 256 ENET CSR clocks, so RX
 * interrupts drop from one-per-frame to roughly one per coalescing window.
 * The window is bounded, so a lone frame is still delivered after at most one
 * window. 0 keeps the legacy per-frame interrupt behavior.
 *
 * Window = rx_riwt x 256 / f_csr. RIWT is 8-bit (max 255); at a 200 MHz CSR
 * clock rx_riwt=32 gives ~41 us and rx_riwt=128 ~164 us. Size the window so a
 * full-speed burst cannot overrun the RX ring before the event loop drains.
 */
#ifndef CONFIG_HPM_LWIP_ENET_RX_RIWT
#define CONFIG_HPM_LWIP_ENET_RX_RIWT 200
#endif

/**
 * @brief Maximum number of frames hpm_lwip_enet_scan_rxdesc() handles per call.
 *
 * Limits how many frames the RX scan handles in one call. If the MAC produces
 * frames faster than the CPU reads them, a scan without this limit would keep
 * reading frames and never return to the event loop, so the rest of the system
 * (the shell, the iperf poll, the RTOS tcpip thread) would not run. With this
 * limit the scan returns after at most this many frames. The frames it did not
 * handle stay in the ring marked OWN==0, so the next scan reads them and no
 * frame is lost. Default 64, which is at least one full RX ring on the current
 * boards.
 */
#ifndef CONFIG_HPM_LWIP_ENET_RX_FRAMES_PER_SCAN
#define CONFIG_HPM_LWIP_ENET_RX_FRAMES_PER_SCAN 64
#endif

/**
 * @brief Board-level ENET description.
 *
 * The caller builds one and points netif->state at it before calling
 * hpm_lwip_ethernetif_init(); the adapter slices the descriptor pool
 * according to rxdesc_num/txdesc_num.
 */
typedef struct hpm_lwip_enet_bd_info hpm_lwip_bd_info_t;

struct hpm_lwip_enet_bd_info {
    char name[2];                  /**< netif name hint */
    uint8_t mac[6];                /**< MAC address */
    uint16_t mtu;                  /**< MTU; selects the frame mode */
    enet_ll_mac_interface_t if_type; /**< Line interface (RGMII/RMII/MII) */
    void *reg_base;                /**< ENET peripheral base address */
    uint16_t irq_num;              /**< ENET IRQ number */
    /**
     * RX ring size. One descriptor owns one pbuf, so the ring buffers about
     * rxdesc_num x PBUF_POOL_BUFSIZE bytes. Keep it above 1.2 x TCP_WND so
     * the DMA can always fill the receive window; a smaller ring stalls TCP
     * when the stack cannot drain it in time. UDP has no window, so a bigger
     * ring only raises throughput.
     *   Minimum: rxdesc_num > 1.2 x TCP_WND / PBUF_POOL_BUFSIZE
     *   Example: TCP_WND = 20 x MSS = 29200 B
     *            PBUF_POOL_BUFSIZE 1536 -> 23 RX descriptors
     *            PBUF_POOL_BUFSIZE 768  -> 46 RX descriptors
     */
    uint16_t rxdesc_num;           /**< RX descriptors sliced from the pool */
    uint16_t txdesc_num;           /**< TX descriptors sliced from the pool */
    void (*hw_init)(hpm_lwip_bd_info_t *bd_info); /**< board clock/pin init */
#if CONFIG_HPM_ENET_LWIP_PTP_ENABLE
    volatile bool ptp_enable;      /**< timestamp this netif; requires a non-zero ptp_clk_freq_hz */
    uint32_t ptp_clk_freq_hz;      /**< PTP reference clock in Hz, used to compute ssinc/addend */
#endif
};

/** @brief IRQ/event debug counters, per netif. */
typedef struct hpm_lwip_enet_irq_cnt {
    volatile uint32_t tx_pass;     /**< event loop: TX flag seen */
    volatile uint32_t tx_irq;      /**< ISR: TI seen */
    volatile uint32_t rx_pass;     /**< event loop: RX flag seen */
    volatile uint32_t rx_irq;      /**< ISR: RI seen */
    volatile uint32_t pass_total;  /**< event loop: total scans */
    volatile uint32_t irq_total;   /**< ISR: total entries */
} hpm_lwip_enet_irq_cnt_t;

/**
 * @brief Get the number of descriptors still avail in the shared pool.
 *
 * @return Remaining descriptor count.
 */
uint16_t hpm_lwip_enet_get_remain_desc_num(void);

/**
 * @brief Get this netif's IRQ/event debug counters.
 *
 * @param netif The netif owning the ENET instance.
 * @return Pointer to the counter struct.
 */
hpm_lwip_enet_irq_cnt_t *hpm_lwip_enet_get_irq_cnt(struct netif *netif);

/**
 * @brief Reset this netif's IRQ/event debug counters to zero.
 *
 * @param netif The netif owning the ENET instance.
 */
void hpm_lwip_enet_irq_cnt_reset(struct netif *netif);

/**
 * @brief Initialize the lwIP netif.
 *
 * netif->state must hold a hpm_lwip_bd_info_t on entry; on return it is
 * replaced by the private adapter structure. Typical bare-metal usage:
 *
 *      static struct netif gnetif;
 *      hpm_lwip_bd_info_t bd = {
 *          .reg_base = HPM_ENET0, .irq_num = IRQn_ENET0,
 *          .mac = {...}, .mtu = 1500,
 *          .if_type = ENET_LL_MAC_IF_RGMII,
 *          .rxdesc_num = 50, .txdesc_num = 20,
 *          .ptp_enable = true,                    // PTP: optional
 *          .ptp_clk_freq_hz = clock_get_frequency(...),
 *      };
 *      lwip_init();
 *      netif_add(&gnetif, &ip, &mask, &gw, &bd, hpm_lwip_ethernetif_init,
 *                ethernet_input);
 *
 * The bd structure is copied out during init; the caller may free/reuse it
 * afterwards. When bd.ptp_enable is set, the PTP timestamp engine is brought up
 * here (enable -> init -> set_systime) and every frame gets an RX/TX timestamp
 * written into its head pbuf (see hpm_lwip_pbuf_timestamp_info).
 *
 * @param netif lwIP netif to initialize.
 * @return ERR_OK on success (netif_init_fn signature).
 */
err_t hpm_lwip_ethernetif_init(struct netif *netif);

/**
 * @brief Get the bd_info this netif was initialized with.
 *
 * @param netif The netif owning the ENET instance.
 * @return Pointer to the copied bd_info, NULL if the netif is not an ENET one.
 */
const hpm_lwip_bd_info_t *hpm_lwip_bd_info(struct netif *netif);

#if CONFIG_HPM_ENET_LWIP_PTP_ENABLE
/**
 * @brief Get the PTP reference clock frequency this netif was configured with.
 *
 * @param netif The netif owning the ENET instance.
 * @return PTP clock frequency in Hz (bd_info.ptp_clk_freq_hz).
 */
uint32_t hpm_lwip_enet_get_ptp_clk_freq_hz(struct netif *netif);

/**
 * @brief Get the ENET register base of this netif.
 *
 * Lets upper-layer protocol code drive the enet_ll_ptp_* APIs directly.
 *
 * @param netif The netif owning the ENET instance.
 * @return Register base address (bd_info.reg_base); cast it to ENET_Type *.
 */
void *hpm_lwip_enet_get_ptp_base(struct netif *netif);

/**
 * @brief ts_flags bits stored in the pbuf custom data (see LWIP_PBUF_CUSTOM_DATA).
 *
 * One pbuf travels one direction only, and each field has a single writer
 * (TX: descriptor reclaim; RX: frame input), so TX_VALID and RX_VALID are mutually
 * exclusive. INVALID carries no direction - the failing direction is told apart by
 * the warning text. 0 means "no result yet" (TX still in flight / feature disabled).
 */
#ifndef HPM_LWIP_TS_TX_VALID
#define HPM_LWIP_TS_TX_VALID  0x01u   /**< TX timestamp valid (frame exit time) */
#endif
#ifndef HPM_LWIP_TS_RX_VALID
#define HPM_LWIP_TS_RX_VALID  0x02u   /**< RX timestamp valid (frame entry time) */
#endif
#ifndef HPM_LWIP_TS_INVALID
#define HPM_LWIP_TS_INVALID   0x04u   /**< should have one, but lost / dropped */
#endif

/**
 * @brief Read the per-pbuf RX/TX timestamp written by the integration layer.
 *
 * Non-blocking: the answer reflects the pbuf's ts_flags at call time. 0 means "no
 * result yet" - for TX the frame is still in flight (the timestamp appears when the
 * descriptor is reclaimed), for RX it means the feature is off or the frame carried
 * no status.
 *
 * @param[in]  pbuf Head pbuf of the frame (the one handed to/from the stack).
 * @param[out] flag Raw ts_flags: bit0 TX_VALID, bit1 RX_VALID, bit2 INVALID; may be NULL.
 * @param[out] ts   Timestamp; valid only when a VALID bit is set in *flag; may be NULL.
 */
void hpm_lwip_pbuf_timestamp_info(struct pbuf *pbuf, uint32_t *flag, enet_ll_ptp_time_t *ts);
#endif

/**
 * @brief Deferred event processing for NO_SYS=1.
 *
 * Call periodically from the main loop to process RX/TX events and timeouts.
 */
#if NO_SYS
void hpm_lwip_enet_event_handle_loop(void);
#else
/**
 * @brief ENET IRQ handler.
 *
 * Only clears hardware pending bits and records events in st_flag; descriptor
 * processing happens in the event loop.
 *
 * @param netif The netif owning this ENET instance.
 */
void hpm_lwip_enet_irq_handle(struct netif *netif);
#endif

#if defined(CONFIG_HPM_ENET_PHY) && CONFIG_HPM_ENET_PHY

/* hpm_enet_phy.h is only needed when the PHY integration is compiled in;
 * keep it inside the guard so non-PHY lwIP builds can compile this file. */
#include "hpm_enet_phy.h"

/**
 * @brief Bind a PHY device to the netif and register the link callback.
 *
 * @param netif  The netif owning the ENET instance.
 * @param phydev PHY device created by hpm_enet_phy_create().
 * @return ERR_OK on success, ERR_ARG if @p netif is NULL or has not been
 *         initialized by hpm_lwip_ethernetif_init() yet.
 */
err_t hpm_lwip_enet_bind_phy(struct netif *netif, hpm_enet_phy_dev_t *phydev);

/**
 * @brief Get the PHY device bound to the netif.
 *
 * @param netif The netif owning the ENET instance.
 * @return The PHY device bound via hpm_lwip_enet_bind_phy(), or NULL if
 *         @p netif is invalid or no PHY has been bound.
 */
hpm_enet_phy_dev_t *hpm_lwip_enet_get_phy(struct netif *netif);

/**
 * @brief Start periodic PHY polling at a fixed 1 Hz period.
 *
 * Starts a sys_timeout() that keeps repeating once per second and calls
 * hpm_enet_phy_dev_poll_per_sec() to drive the PHY link state machine.
 * Whenever the link changes, the registered adjust_link callback updates the
 * netif link state and programs the MAC speed/duplex via
 * enet_ll_mac_set_link_mode().
 *
 * Idempotent: only the first call starts the timer; later calls do nothing
 * because the poll restarts the timer by itself.
 *
 * Optional. hpm_enet_phy_create() only resets and configures the PHY
 * (register-level setup); it does not touch the netif link state or the MAC.
 * Polling is what translates PHY link changes into netif/MAC updates, so call
 * this when runtime link-change detection is needed (cable unplug/replug,
 * speed or duplex renegotiation). If this function is not called, no link
 * event is ever reported and the application must manage the link itself: set
 * the netif link flag (netif_set_link_up() / netif_set_link_down()) and
 * enable the MAC by calling enet_ll_mac_set_link_mode().
 */
void hpm_lwip_enet_phy_poll_start(void);

#endif /* CONFIG_HPM_ENET_PHY */

#endif /* HPM_ETHERNETIF_H */
