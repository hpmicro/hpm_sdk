/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#ifndef HPM_ENET_LL_DRV_H
#define HPM_ENET_LL_DRV_H

/*---------------------------------------------------------------------
 * Includes
 *---------------------------------------------------------------------
 */
#include "hpm_common.h"
#include "hpm_enet_regs.h"
#include "hpm_soc_feature.h"
#include "hpm_enet_soc_drv.h"

/**
 * @brief Low-level ENET driver APIs
 * @defgroup enet_ll_interface Low-level ENET driver APIs
 * @ingroup communication_interfaces
 * @{
 */

/*---------------------------------------------------------------------
 *  Type Definitions
 *---------------------------------------------------------------------
 */

/** @brief Programmable burst length selections */
typedef enum {
    ENET_LL_DMA_PBL_SAME_AS_TX = 0,   /**< Rx uses the same PBL as the Tx engine; valid for rxpbl only */
    ENET_LL_DMA_PBL_1 = 1,            /**< 1-beat burst */
    ENET_LL_DMA_PBL_2 = 2,            /**< 2-beat burst */
    ENET_LL_DMA_PBL_4 = 4,            /**< 4-beat burst */
    ENET_LL_DMA_PBL_8 = 8,            /**< 8-beat burst */
    ENET_LL_DMA_PBL_16 = 16,          /**< 16-beat burst */
    ENET_LL_DMA_PBL_32 = 32           /**< 32-beat burst */
} enet_ll_dma_pbl_t;

/** @brief Rx DMA operation mode: store-and-forward or cut-through threshold */
typedef enum {
    ENET_LL_DMA_RX_MODE_SF = 0,       /**< Store-and-forward mode */
    ENET_LL_DMA_RX_MODE_32 = 32,      /**< Cut-through mode, 32-byte threshold */
    ENET_LL_DMA_RX_MODE_64 = 64,      /**< Cut-through mode, 64-byte threshold */
    ENET_LL_DMA_RX_MODE_96 = 96,      /**< Cut-through mode, 96-byte threshold */
    ENET_LL_DMA_RX_MODE_128 = 128     /**< Cut-through mode, 128-byte threshold */
} enet_ll_dma_rx_mode_t;

/** @brief Tx DMA operation mode: store-and-forward or cut-through threshold */
typedef enum {
    ENET_LL_DMA_TX_MODE_SF = 0,       /**< Store-and-forward mode */
    ENET_LL_DMA_TX_MODE_32 = 32,      /**< Cut-through mode, 32-byte threshold */
    ENET_LL_DMA_TX_MODE_64 = 64,      /**< Cut-through mode, 64-byte threshold */
    ENET_LL_DMA_TX_MODE_128 = 128,    /**< Cut-through mode, 128-byte threshold */
    ENET_LL_DMA_TX_MODE_192 = 192,    /**< Cut-through mode, 192-byte threshold */
    ENET_LL_DMA_TX_MODE_256 = 256     /**< Cut-through mode, 256-byte threshold */
} enet_ll_dma_tx_mode_t;

/** @brief DMA configuration */
typedef struct {
    bool pblx8;                       /**< PBLx8 mode; multiplies PBL by 8.
                                           When enabled, txpbl/rxpbl are clamped to 16 */
    enet_ll_dma_pbl_t txpbl;          /**< Tx programmable burst length; must not be ENET_LL_DMA_PBL_SAME_AS_TX */
    enet_ll_dma_pbl_t rxpbl;          /**< Rx programmable burst length;
                                           ENET_LL_DMA_PBL_SAME_AS_TX makes the Rx engine
                                           use the same PBL as the Tx engine */
    bool fixed_burst;                 /**< Fixed burst; set to use fixed INCR4/8/16 and SINGLE
                                           transfers, reset to use undefined-length INCR bursts */
    bool aal;                         /**< Address-aligned beats */
    enet_ll_dma_rx_mode_t rx_mode;    /**< Rx operation mode; store-and-forward or cut-through threshold */
    enet_ll_dma_tx_mode_t tx_mode;    /**< Tx operation mode; store-and-forward or cut-through threshold */
    bool tx_osf;                      /**< Operate on second frame; improves Tx throughput
                                           especially in store-and-forward mode */
    bool forward_error_frames;        /**< Forward error frames (CRC error, collision, oversize,
                                           watchdog timeout) to the software; when false,
                                           error frames are dropped in the MAC/FIFO */
    uint8_t rx_riwt;                  /**< Receive Interrupt Watchdog Timer count (DMA Register 9, RIWT).
                                           Non-zero: forces RI after rx_riwt x 256 CSR clocks when received
                                           frames are DIC-gated (see the descriptor DIC bit), coalescing RX
                                           interrupts; 0 disables the watchdog. Cleared by a DMA soft reset. */
} enet_ll_dma_config_t;

/** @brief Line interface selections */
typedef enum {
    ENET_LL_MAC_IF_MII = 0,           /**< MII interface */
    ENET_LL_MAC_IF_RGMII = 1,         /**< RGMII interface */
    ENET_LL_MAC_IF_RMII = 4           /**< RMII interface */
} enet_ll_mac_interface_t;

/** @brief Line speed selections */
typedef enum {
    ENET_LL_MAC_SPEED_1000M = 0,      /**< 1000 Mbps */
    ENET_LL_MAC_SPEED_10M = 2,        /**< 10 Mbps */
    ENET_LL_MAC_SPEED_100M = 3        /**< 100 Mbps */
} enet_ll_mac_speed_t;

/** @brief Inter-frame gap selections */
typedef enum {
    ENET_LL_MAC_IFG_96 = 0,           /**< 96 bit times */
    ENET_LL_MAC_IFG_88 = 1,           /**< 88 bit times */
    ENET_LL_MAC_IFG_80 = 2,           /**< 80 bit times */
    ENET_LL_MAC_IFG_40 = 7            /**< 40 bit times */
} enet_ll_mac_ifg_t;

/** @brief Maximum supported frame size */
typedef enum {
    ENET_LL_MAC_MAX_FRAME_NORMAL = 0, /**< Normal frames, 1518 bytes (1522 with VLAN tag) */
    ENET_LL_MAC_MAX_FRAME_2K = 1,     /**< Frames up to 2000 bytes */
    ENET_LL_MAC_MAX_FRAME_JUMBO = 2   /**< Jumbo frames, 9018 bytes */
} enet_ll_mac_max_frame_t;

/** @brief Source address insertion/replacement control for transmitted frames */
typedef enum {
    ENET_LL_MAC_SARC_DISABLE = 0,     /**< No source address insertion/replacement */
    ENET_LL_MAC_SARC_INSERT_MAC0 = 2, /**< Insert the MAC address 0 in the SA field */
    ENET_LL_MAC_SARC_REPLACE_MAC0 = 3,/**< Replace the SA field with the MAC address 0 */
    ENET_LL_MAC_SARC_INSERT_MAC1 = 6, /**< Insert the MAC address 1 in the SA field */
    ENET_LL_MAC_SARC_REPLACE_MAC1 = 7 /**< Replace the SA field with the MAC address 1 */
} enet_ll_mac_sarc_t;

/** @brief MAC address byte mask, one bit per byte (for enet_ll_mac_addr_config) */
typedef enum {
    ENET_LL_MAC_MASK_ADDR0 = 0x01,    /**< Mask addr[0] (first octet sent on the wire) */
    ENET_LL_MAC_MASK_ADDR1 = 0x02,    /**< Mask addr[1] */
    ENET_LL_MAC_MASK_ADDR2 = 0x04,    /**< Mask addr[2] */
    ENET_LL_MAC_MASK_ADDR3 = 0x08,    /**< Mask addr[3] */
    ENET_LL_MAC_MASK_ADDR4 = 0x10,    /**< Mask addr[4] */
    ENET_LL_MAC_MASK_ADDR5 = 0x20     /**< Mask addr[5] (last octet sent on the wire) */
} enet_ll_mac_mask_byte_t;

/** @brief MAC configuration
 *
 * Only the receive-side FCS handling (FCS stripping) is configured here. The
 * transmit-side FCS (disable CRC / CRC replacement) is controlled per frame in
 * the transmit descriptor.
 */
typedef struct {
    enet_ll_mac_interface_t interface;    /**< Line interface (RGMII/RMII/MII); applied via the interface
                                               selection control */
    enet_ll_mac_ifg_t ifg;                /**< Inter-frame gap */
    enet_ll_mac_max_frame_t max_frame;    /**< Maximum frame size: normal (1518), 2K (2000), or jumbo (9018) */
    enet_ll_mac_sarc_t sarc;              /**< SA insertion/replacement for all transmitted frames.
                                             For per-frame control use the descriptor saic field and
                                             set this to DISABLE — do not enable both mechanisms */
    bool crc_strip_type;                  /**< CST: strip the FCS from received Type frames (length/type >= 1536).
                                               When reset, RDES0.FL includes the 4 FCS bytes and the driver must
                                               subtract 4 to get the frame length; when set, FL excludes the FCS */
    bool pad_crc_strip;                   /**< ACS: strip the pad and FCS from received frames shorter than 1536
                                               bytes. Same effect on RDES0.FL as crc_strip_type for those frames */
    bool fc_tx;                           /**< TFE: transmit PAUSE frames (half duplex: backpressure) */
    bool fc_rx;                           /**< RFE: decode the received PAUSE frame and stop the transmitter */
    uint16_t fc_pause_time;               /**< Pause time in quanta sent in PAUSE frames (0xFFFF = pause indefinitely) */
} enet_ll_mac_config_t;

/** @brief Pass control frames selection */
typedef enum {
    ENET_LL_MAC_PASS_CTRL_NONE = 0,       /**< Filter all control frames */
    ENET_LL_MAC_PASS_CTRL_NO_PAUSE = 1,   /**< Forward all control frames except Pause frames */
    ENET_LL_MAC_PASS_CTRL_ALL = 2,        /**< Forward all control frames */
    ENET_LL_MAC_PASS_CTRL_FILTERED = 3    /**< Forward control frames that pass the address filter */
} enet_ll_mac_pass_ctrl_t;

/** @brief Receive frame filter configuration */
typedef struct {
    bool promiscuous;                        /**< Bypass the address filter and pass all frames
                                                  regardless of the destination/source address; the
                                                  SA/DA filter-fail status bits of the receive status
                                                  word are always cleared, so the filter result is
                                                  not visible to software */
    bool hash_unicast;                       /**< Filter unicast frames by the hash table instead
                                                  of the perfect address comparison */
    bool hash_multicast;                     /**< Filter multicast frames by the hash table instead
                                                  of the perfect address comparison */
    bool da_inverse;                         /**< Inverse destination address filtering: frames that
                                                  match the programmed addresses are marked as
                                                  failing the filter */
    bool pass_all_multicast;                 /**< Pass all multicast frames regardless of the hash
                                                  table */
    bool disable_broadcast;                  /**< Drop broadcast frames; overrides all other filter
                                                  settings */
    enet_ll_mac_pass_ctrl_t pass_control;    /**< Pass control frames selection (see enet_ll_mac_pass_ctrl_t) */
    bool sa_inverse;                         /**< Inverse source address filtering: frames whose SA
                                                  matches the programmed addresses are marked as
                                                  failing the filter */
    bool source_addr_filter;                 /**< Enable source address filtering: frames with a
                                                  non-matching source address are dropped */
    bool hash_or_perfect;                    /**< Pass a frame matching either the hash table or the
                                                  perfect address comparison (reset: hash match only) */
    bool l3_l4_filter_enable;                /**< Enable the Layer 3/Layer 4 filter and drop frames
                                                  that do not match */
    bool drop_non_tcp_udp_ip;                /**< Drop non-TCP/UDP over IP frames (L3/L4 filter) */
    bool receive_all;                        /**< Deliver all frames regardless of the address filter
                                                  result; unlike promiscuous mode, the address filter
                                                  still evaluates each frame and reports the SA/DA
                                                  pass/fail status in the receive status word */
} enet_ll_mac_frame_filter_t;

/** @brief VLAN receive match mode */
typedef enum {
    ENET_LL_MAC_VLAN_MATCH_PERFECT = 0,   /**< Perfect match against the programmed VLAN ID */
    ENET_LL_MAC_VLAN_MATCH_HASH = 1       /**< Hash match via the VLAN hash table */
} enet_ll_mac_vlan_match_t;

/** @brief VLAN receive filter configuration */
typedef struct {
    bool enable;                       /**< Enable VLAN filtering; drop VLAN frames that do not match */
    enet_ll_mac_vlan_match_t match;    /**< Perfect match on vid, or hash match via the VLAN hash table */
    uint16_t vid;                      /**< VLAN ID to match (perfect match mode) */
    bool match_12bit;                  /**< Compare only the 12-bit VID instead of the full 16-bit tag */
    bool inverse_match;                /**< Inverse matching: mark frames that do NOT match */
    bool enable_svlan;                 /**< Also treat S-VLAN (0x88A8) tagged frames as VLAN frames */
} enet_ll_mac_vlan_filter_t;

/** @brief VLAN tag operation on transmitted frames */
typedef enum {
    ENET_LL_MAC_VLAN_TX_NONE = 0,     /**< No VLAN tag operation */
    ENET_LL_MAC_VLAN_TX_DELETE = 1,   /**< Delete the VLAN tag */
    ENET_LL_MAC_VLAN_TX_INSERT = 2,   /**< Insert the VLAN tag */
    ENET_LL_MAC_VLAN_TX_REPLACE = 3   /**< Replace the VLAN tag */
} enet_ll_mac_vlan_tx_ctrl_t;

/** @brief VLAN transmit insertion configuration */
typedef struct {
    enet_ll_mac_vlan_tx_ctrl_t ctrl;    /**< VLAN tag operation on transmitted frames */
    uint16_t vid;                       /**< VLAN ID to insert or replace */
    uint8_t priority;                   /**< VLAN priority (PCP), 0-7 */
    bool svlan;                         /**< Insert an S-VLAN (0x88A8) tag instead of C-VLAN (0x8100) */
} enet_ll_mac_vlan_insert_t;

/*---------------------------------------------------------------------
 *  DMA API
 *---------------------------------------------------------------------
 */

/**
 * @brief Get default DMA configuration
 *
 * @param[in]  ptr An Ethernet peripheral base address (unused, kept for symmetry)
 * @param[out] cfg Pointer to the DMA configuration to be filled
 * @return status_success always
 */
hpm_stat_t enet_ll_dma_get_defconfig(ENET_Type *ptr, enet_ll_dma_config_t *cfg);

/**
 * @brief Initialize the DMA controller
 *
 * Performs a software reset, programs the bus mode and AXI bus mode, disables
 * all DMA interrupts and applies the operation-mode settings. The Tx/Rx
 * descriptor list addresses must be programmed with
 * enet_ll_dma_set_tx_desc_list_addr()/enet_ll_dma_set_rx_desc_list_addr() and
 * the engines started with enet_ll_dma_tx_enable()/enet_ll_dma_rx_enable()
 * afterwards.
 *
 * @param[in] ptr An Ethernet peripheral base address
 * @param[in] cfg Pointer to the DMA configuration
 * @return status_success on success, status_invalid_argument or status_timeout otherwise
 */
hpm_stat_t enet_ll_dma_init(ENET_Type *ptr, const enet_ll_dma_config_t *cfg);

/**
 * @brief Set the Tx descriptor list address
 *
 * @note Must be programmed before the first enet_ll_dma_tx_enable() call,
 *       otherwise the DMA behavior is unpredictable.
 *
 * @param[in] ptr An Ethernet peripheral base address
 * @param[in] addr Base address of the Tx descriptor list (word aligned)
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_dma_set_tx_desc_list_addr(ENET_Type *ptr, uint32_t addr);

/**
 * @brief Set the Rx descriptor list address
 *
 * @note Must be programmed before the first enet_ll_dma_rx_enable() call,
 *       otherwise the DMA behavior is unpredictable.
 *
 * @param[in] ptr An Ethernet peripheral base address
 * @param[in] addr Base address of the Rx descriptor list (word aligned)
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_dma_set_rx_desc_list_addr(ENET_Type *ptr, uint32_t addr);

/**
 * @brief Start or stop the Tx DMA engine
 *
 * Start is effective only while the engine is stopped; stop completes after the
 * current frame. Poll demand is used to resume after Transmit Buffer Unavailable.
 *
 * @param[in] ptr An Ethernet peripheral base address
 * @param[in] enable true to start, false to stop
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_dma_tx_enable(ENET_Type *ptr, bool enable);

/**
 * @brief Start or stop the Rx DMA engine
 *
 * Start is effective only while the engine is stopped; stop completes after the
 * current frame. Poll demand is used to resume after Receive Buffer Unavailable.
 *
 * @param[in] ptr An Ethernet peripheral base address
 * @param[in] enable true to start, false to stop
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_dma_rx_enable(ENET_Type *ptr, bool enable);

/**
 * @brief Issue a Tx poll demand
 *
 * Wakes up the Tx DMA when it is suspended, e.g. after a Transmit Buffer
 * Unavailable event; the register always reads back zero. The fence orders the
 * descriptor/buffer writes (including OWN) before the device is notified.
 *
 * @note Lightweight accessor; the pointer must be valid.
 *
 * @param[in] ptr An Ethernet peripheral base address
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_dma_tx_poll(ENET_Type *ptr)
{
    __asm volatile("fence w, o" ::: "memory");
    ptr->DMA_TX_POLL_DEMAND = ENET_DMA_TX_POLL_DEMAND_TPD_SET(1U);
}

/**
 * @brief Issue an Rx poll demand
 *
 * Wakes up the Rx DMA when it is suspended, e.g. after a Receive Buffer
 * Unavailable event; the register always reads back zero. Same fence as the
 * Tx poll demand: order the descriptor writes before notifying the device.
 *
 * @note Lightweight accessor; the pointer must be valid.
 *
 * @param[in] ptr An Ethernet peripheral base address
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_dma_rx_poll(ENET_Type *ptr)
{
    __asm volatile("fence w, o" ::: "memory");
    ptr->DMA_RX_POLL_DEMAND = ENET_DMA_RX_POLL_DEMAND_RPD_SET(1U);
}

/**
 * @brief Flush the Tx FIFO
 *
 * Resets the Tx FIFO controller logic and discards all pending Tx data. The
 * function returns once the flush has completed.
 *
 * @param[in] ptr An Ethernet peripheral base address
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_dma_tx_flush(ENET_Type *ptr);

/**
 * @brief Enable DMA interrupts
 *
 * @note The normal/abnormal interrupt summary enables must be set together
 *       with the individual event enables, otherwise no interrupt is asserted.
 *
 * @note Lightweight accessor; the pointer must be valid.
 *
 * @param[in] ptr  An Ethernet peripheral base address
 * @param[in] mask OR combination of the interrupt enable bit masks to enable
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_dma_irq_enable(ENET_Type *ptr, uint32_t mask)
{
    ptr->DMA_INTR_EN |= mask;
}

/**
 * @brief Disable DMA interrupts
 *
 * @note Lightweight accessor; the pointer must be valid.
 *
 * @param[in] ptr  An Ethernet peripheral base address
 * @param[in] mask OR combination of the interrupt enable bit masks to disable
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_dma_irq_disable(ENET_Type *ptr, uint32_t mask)
{
    ptr->DMA_INTR_EN &= ~mask;
}

/**
 * @brief Get the DMA interrupt status
 *
 * Returns the raw interrupt status value, including the MAC-reflected bits
 * which are not gated by the interrupt enable register. The caller filters the
 * returned value with the interrupt status bit masks.
 *
 * @note Lightweight accessor intended for interrupt service routines; the
 *       pointer must be valid.
 *
 * @param[in] ptr An Ethernet peripheral base address
 * @return The DMA interrupt status value
 */
ATTR_ALWAYS_INLINE
static inline uint32_t enet_ll_dma_irq_get_status(ENET_Type *ptr)
{
    return ptr->DMA_STATUS;
}

/**
 * @brief Clear DMA interrupt status bits (write-1-to-clear)
 *
 * @note The normal/abnormal interrupt summary bits are sticky and must be
 *       cleared together with the associated event bits.
 *
 * @note Lightweight accessor intended for interrupt service routines; the
 *       pointer must be valid.
 *
 * @param[in] ptr  An Ethernet peripheral base address
 * @param[in] mask OR combination of the interrupt status bit masks to clear
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_dma_irq_clr_status(ENET_Type *ptr, uint32_t mask)
{
    ptr->DMA_STATUS = mask;
}

/**
 * @brief Set the Receive Interrupt Watchdog Timer count (Register 9, RIWT)
 *
 * A non-zero count enables the RX interrupt watchdog: it asserts RI after
 * count x 256 CSR clocks once received frames are gated by the descriptor
 * DIC bit (RDES1[31], see enet_ll_enh_desc_rx_set_disable_interrupt()).
 * 0 disables the watchdog, in which case every DIC-clear frame raises RI
 * directly.
 *
 * @note Cleared by a DMA soft reset, so program it after enet_ll_dma_init().
 *
 * @param[in] ptr   An Ethernet peripheral base address
 * @param[in] count RIWT count, 8-bit
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_dma_set_rx_intr_watchdog(ENET_Type *ptr, uint8_t count)
{
    ptr->DMA_RX_INTR_WDOG = ENET_DMA_RX_INTR_WDOG_RIWT_SET(count);
}

/**
 * @brief Get the Receive Interrupt Watchdog Timer count (Register 9, RIWT)
 *
 * @param[in] ptr An Ethernet peripheral base address
 * @return The current RIWT count
 */
ATTR_ALWAYS_INLINE
static inline uint8_t enet_ll_dma_get_rx_intr_watchdog(ENET_Type *ptr)
{
    return (uint8_t)ENET_DMA_RX_INTR_WDOG_RIWT_GET(ptr->DMA_RX_INTR_WDOG);
}

/*---------------------------------------------------------------------
 *  MAC API
 *---------------------------------------------------------------------
 */

/**
 * @brief Get default MAC configuration
 *
 * @param[in]  ptr An Ethernet peripheral base address (unused, kept for symmetry)
 * @param[out] cfg Pointer to the MAC configuration to be filled
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_mac_get_defconfig(ENET_Type *ptr, enet_ll_mac_config_t *cfg);

/**
 * @brief Initialize the MAC
 *
 * Selects the line interface, disables all MAC and MMC interrupts, and applies
 * the configuration (inter-frame gap, maximum frame size, source address
 * control). Speed and duplex are left at their reset defaults and must be set
 * with enet_ll_mac_set_link_mode() after the PHY link is established. The
 * transmitter and receiver are NOT enabled here; use
 * enet_ll_mac_tx_enable()/enet_ll_mac_rx_enable().
 *
 * @param[in] ptr An Ethernet peripheral base address
 * @param[in] cfg Pointer to the MAC configuration
 * @return status_success on success, status_invalid_argument otherwise
 */
hpm_stat_t enet_ll_mac_init(ENET_Type *ptr, const enet_ll_mac_config_t *cfg);

/**
 * @brief Set the line speed and duplex mode
 *
 * Called after the PHY link negotiation completes. Speed and duplex take
 * effect from the start of the next frame.
 *
 * @param[in] ptr An Ethernet peripheral base address
 * @param[in] speed Line speed
 * @param[in] full_duplex true for full-duplex, false for half-duplex
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_mac_set_link_mode(ENET_Type *ptr, enet_ll_mac_speed_t speed, bool full_duplex);

/**
 * @brief Enable or disable the receive checksum offload (IPC)
 *
 * @note Only the receive path has a MAC-level checksum control. Transmit
 *       checksum insertion is programmed per frame in the transmit descriptor.
 *
 * @param[in] ptr An Ethernet peripheral base address
 * @param[in] enable true to enable, false to disable
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_mac_rx_ipc_enable(ENET_Type *ptr, bool enable);

/**
 * @brief Enable or disable the internal loopback mode
 *
 * @param[in] ptr An Ethernet peripheral base address
 * @param[in] enable true to enable, false to disable
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_mac_loopback_enable(ENET_Type *ptr, bool enable);

/**
 * @brief Enable or disable the MAC transmitter
 *
 * @note Stop/start sequencing: to pause traffic, first stop the Tx DMA
 *       (enet_ll_dma_tx_enable(false)), wait for in-flight frames to complete,
 *       then clear the MAC transmitter. To restart, start the Tx DMA first,
 *       then enable the MAC transmitter. When the link is down and the
 *       transmit clock is stopped, the disable has no effect until the clock
 *       runs again.
 *
 * @param[in] ptr An Ethernet peripheral base address
 * @param[in] enable true to enable, false to disable
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_mac_tx_enable(ENET_Type *ptr, bool enable);

/**
 * @brief Enable or disable the MAC receiver
 *
 * @note Stop/start sequencing: to pause traffic, first disable the Rx DMA
 *       after the Rx FIFO is drained, then clear the MAC receiver. To restart,
 *       start the Rx DMA first, then enable the MAC receiver.
 *
 * @param[in] ptr An Ethernet peripheral base address
 * @param[in] enable true to enable, false to disable
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_mac_rx_enable(ENET_Type *ptr, bool enable);

/**
 * @brief Set a MAC address
 *
 * @param[in] ptr  An Ethernet peripheral base address
 * @param[in] idx  MAC address register index; 0 is the primary address
 * @param[in] addr Pointer to the 6-byte MAC address
 * @return status_success or status_invalid_argument
 *
 * @note The address is a 6-byte array in transmission order. For example,
 *       "11:22:33:33:55:66" maps to:
 *         addr[0]=0x11, addr[1]=0x22, addr[2]=0x33, addr[3]=0x33, addr[4]=0x55, addr[5]=0x66
 *       addr[0] is the first octet sent on the wire (leftmost of the
 *       notation), addr[5] is the last octet sent. Special bits sit in
 *       addr[0]: bit0 = I/G (0 unicast / 1 multicast), bit1 = U/L (0
 *       universal / 1 local).
 */
hpm_stat_t enet_ll_mac_addr_set(ENET_Type *ptr, uint8_t idx, const uint8_t *addr);

/**
 * @brief Get a MAC address
 *
 * @param[in]  ptr  An Ethernet peripheral base address
 * @param[in]  idx  MAC address register index; 0 is the primary address
 * @param[out] addr Pointer to a 6-byte buffer receiving the address
 * @return status_success or status_invalid_argument
 *
 * @note The reverse mapping of enet_ll_mac_addr_set(): for "11:22:33:33:55:66",
 *       addr[0]=0x11 and addr[5]=0x66.
 */
hpm_stat_t enet_ll_mac_addr_get(ENET_Type *ptr, uint8_t idx, uint8_t *addr);

/**
 * @brief Configure a secondary MAC address register
 *
 * Sets the address enable (AE), source address (SA) usage and byte masking for
 * the MAC address registers 1 and above. The address bytes themselves are
 * programmed with enet_ll_mac_addr_set().
 *
 * @param[in] ptr    An Ethernet peripheral base address
 * @param[in] idx    MAC address register index (1 and above)
 * @param[in] enable true to enable the address in filtering
 * @param[in] is_sa  true to use the register for source address filtering
 * @param[in] mask   OR combination of enet_ll_mac_mask_byte_t bits; masked
 *                   bytes are ignored in the address comparison
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_mac_addr_config(ENET_Type *ptr, uint8_t idx, bool enable, bool is_sa,
                                   enet_ll_mac_mask_byte_t mask);

/**
 * @brief Get default receive frame filter configuration
 *
 * Receive-all is enabled by default; every other filter bit keeps its reset
 * (disabled) value.
 *
 * @param[in]  ptr    An Ethernet peripheral base address (unused, kept for symmetry)
 * @param[out] filter Pointer to the frame filter configuration to be filled
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_mac_frame_filter_get_defconfig(ENET_Type *ptr, enet_ll_mac_frame_filter_t *filter);

/**
 * @brief Apply the receive frame filter configuration
 *
 * Programs the MAC frame filter (promiscuous, hash/perfect address matching,
 * control frames, broadcast, etc.).
 *
 * @param[in] ptr    An Ethernet peripheral base address
 * @param[in] filter Pointer to the frame filter configuration
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_mac_frame_filter_set(ENET_Type *ptr, const enet_ll_mac_frame_filter_t *filter);

/**
 * @brief Compute the multicast hash table index for a MAC address
 *
 * Pure software helper: IEEE 802.3 CRC-32 of the address, bit-reversed, upper
 * 6 bits. Returns 0-63, used with enet_ll_mac_addr_hash_enable().
 *
 * @param[in] ptr  An Ethernet peripheral base address (unused, kept for symmetry)
 * @param[in] addr Pointer to the 6-byte MAC address
 * @return The hash table index (0-63)
 */
uint8_t enet_ll_mac_addr_hash_index(ENET_Type *ptr, const uint8_t *addr);

/**
 * @brief Set or clear a bit in the multicast hash table
 *
 * @param[in] ptr    An Ethernet peripheral base address
 * @param[in] idx    Hash table index (0-63)
 * @param[in] enable true to set the bit, false to clear it
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_mac_addr_hash_enable(ENET_Type *ptr, uint8_t idx, bool enable);

/**
 * @brief Unmask (enable) MAC interrupts
 *
 * Clears the corresponding bits of the MAC interrupt mask register so the
 * interrupt is asserted. Valid mask bits (from the HPM register header):
 *   - ENET_INTR_MASK_RGSMIIIM_MASK   RGMII/SMII link change
 *   - ENET_INTR_MASK_PCSLCHGIM_MASK  PCS link change
 *   - ENET_INTR_MASK_PCSANCIM_MASK   PCS auto-negotiation complete
 *   - ENET_INTR_MASK_PMTIM_MASK      power management (wake-up)
 *   - ENET_INTR_MASK_TSIM_MASK       timestamp trigger
 *   - ENET_INTR_MASK_LPIIM_MASK      LPI (energy-efficient Ethernet)
 * MMC (RMON counter) interrupts are not part of this mask and are
 * controlled separately with enet_ll_mac_mmc_irq_set_mask().
 *
 * @param[in] ptr  An Ethernet peripheral base address
 * @param[in] mask OR combination of the MAC interrupt masks to unmask (enable)
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_mac_irq_unmask(ENET_Type *ptr, uint32_t mask);

/**
 * @brief Mask (disable) MAC interrupts
 *
 * Sets the corresponding bits of the MAC interrupt mask register so the
 * interrupt is suppressed.
 *
 * @param[in] ptr  An Ethernet peripheral base address
 * @param[in] mask OR combination of the MAC interrupt masks to mask (disable)
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_mac_irq_mask(ENET_Type *ptr, uint32_t mask);

/**
 * @brief Get the MAC interrupt status
 *
 * The MAC interrupts are level type: a status bit stays asserted until the
 * corresponding source register is read (e.g. the PMT or LPI status register).
 * The interrupt status register itself is read-only.
 *
 * @note Lightweight accessor intended for interrupt service routines; the
 *       pointer must be valid.
 *
 * @param[in] ptr An Ethernet peripheral base address
 * @return The MAC interrupt status value
 */
ATTR_ALWAYS_INLINE
static inline uint32_t enet_ll_mac_irq_get_status(ENET_Type *ptr)
{
    return ptr->INTR_STATUS;
}

/**
 * @brief Set the MMC (RMON counter) interrupt masks
 *
 * The MMC interrupts are not part of the MAC interrupt mask; they are masked
 * per direction with three independent mask registers. Write-1-to-disable
 * polarity, like the MAC interrupt mask. The mask bits come from the HPM
 * register header:
 *   - rx_mask:     ENET_MMC_INTR_MASK_RX_* bits (e.g.
 *                  ENET_MMC_INTR_MASK_RX_RXCRCERFIM_MASK for the CRC-error
 *                  counter interrupt)
 *   - tx_mask:     ENET_MMC_INTR_MASK_TX_* bits
 *   - ipc_rx_mask: ENET_MMC_IPC_INTR_MASK_RX_* bits
 * To disable all MMC interrupts pass 0x03FFFFFF for both rx_mask and tx_mask
 * and 0x00000001 for ipc_rx_mask (as done during initialization).
 *
 * @param[in] ptr         An Ethernet peripheral base address
 * @param[in] rx_mask     Receive MMC interrupt mask (ENET_MMC_INTR_MASK_RX_*)
 * @param[in] tx_mask     Transmit MMC interrupt mask (ENET_MMC_INTR_MASK_TX_*)
 * @param[in] ipc_rx_mask Receive IPC MMC interrupt mask (ENET_MMC_IPC_INTR_MASK_RX_*)
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_mac_mmc_irq_set_mask(ENET_Type *ptr, uint32_t rx_mask, uint32_t tx_mask, uint32_t ipc_rx_mask);

/**
 * @brief Configure the VLAN receive filter
 *
 * Programs the VLAN tag to match and enables/disables VLAN filtering.
 * With perfect match, frames whose VLAN ID does not match are dropped when
 * filtering is enabled. A programmed VID of 0 disables the tag comparison and
 * treats all 0x8100/0x88A8 tagged frames as VLAN frames.
 *
 * @param[in] ptr An Ethernet peripheral base address
 * @param[in] cfg Pointer to the VLAN receive filter configuration
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_mac_vlan_filter_set(ENET_Type *ptr, const enet_ll_mac_vlan_filter_t *cfg);

/**
 * @brief Compute the VLAN hash table index for a VLAN tag
 *
 * Pure software helper: IEEE 802.3 CRC-32 of the tag (big-endian, i.e. the
 * high byte first, as on the wire), bit-reversed, upper 4 bits. Returns 0-15,
 * used with enet_ll_mac_vlan_hash_enable().
 *
 * @param[in] ptr          An Ethernet peripheral base address (unused, kept for symmetry)
 * @param[in] vlan_tag     The 16-bit VLAN tag (PCP/DEI in bits 15:12, VID in bits 11:0)
 * @param[in] match_12bit  true to hash only the 12-bit VID, false to hash the full 16-bit tag
 * @return The VLAN hash table index (0-15)
 */
uint8_t enet_ll_mac_vlan_hash_index(ENET_Type *ptr, uint16_t vlan_tag, bool match_12bit);

/**
 * @brief Set or clear a bit in the VLAN hash table
 *
 * @param[in] ptr    An Ethernet peripheral base address
 * @param[in] idx    VLAN hash table index (0-15)
 * @param[in] enable true to set the bit, false to clear it
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_mac_vlan_hash_enable(ENET_Type *ptr, uint8_t idx, bool enable);

/**
 * @brief Configure the VLAN tag operation on transmitted frames
 *
 * Inserts, deletes, replaces, or leaves unchanged the VLAN tag of all
 * transmitted frames. The tag value must be changed only while the transmit
 * path is inactive.
 *
 * @param[in] ptr An Ethernet peripheral base address
 * @param[in] cfg Pointer to the VLAN transmit configuration
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_mac_vlan_insert_set(ENET_Type *ptr, const enet_ll_mac_vlan_insert_t *cfg);


/*---------------------------------------------------------------------
 *  IEEE 1588 (PTP) API
 *---------------------------------------------------------------------
 */

/** @brief PTP time value: seconds and nanoseconds
 *
 * Used for the system time, for the update offsets and target times, and for the auxiliary
 * snapshots. Matches the descriptor timestamp layout (seconds in TDES7/RDES7, nanoseconds
 * in TDES6/RDES6), so values move between layers without conversion.
 */
typedef struct {
    uint32_t sec;                     /**< Seconds (lower 32 bits of the system time) */
    uint32_t nsec;                    /**< Nanoseconds; in DIGITAL rollover mode the valid
                                           range is 0 .. 999999999, in BINARY rollover mode
                                           the sub-second counter has ~0.466 ns units */
} enet_ll_ptp_time_t;

/** @brief PPS output index */
typedef enum {
    ENET_LL_PTP_PPS_0 = 0,            /**< PPS0; uses the global target time */
    ENET_LL_PTP_PPS_1 = 1,            /**< PPS1; has its own target time */
    ENET_LL_PTP_PPS_2 = 2,            /**< PPS2; has its own target time */
    ENET_LL_PTP_PPS_3 = 3             /**< PPS3; has its own target time */
} enet_ll_ptp_pps_idx_t;

/** @brief System time update method (TSCFUPDT) */
typedef enum {
    ENET_LL_PTP_UPDATE_COARSE = 0,    /**< Coarse: the system time is incremented by SSINC on
                                           every clk_ptp_ref edge */
    ENET_LL_PTP_UPDATE_FINE = 1       /**< Fine: the Addend is accumulated every clk_ptp_ref edge
                                           and the system time is incremented by SSINC on every
                                           accumulator overflow */
} enet_ll_ptp_update_t;

/** @brief Sub-second counter rollover mode (TSCTRLSSR) */
typedef enum {
    ENET_LL_PTP_ROLLOVER_BINARY = 0,  /**< Binary: the sub-second counter rolls over at 0x7FFFFFFF,
                                           one unit is ~0.466 ns. SSINC must then be
                                           (1e9 / f_ptp) x 1000 / 465 */
    ENET_LL_PTP_ROLLOVER_DIGITAL = 1  /**< Digital: 1 ns per unit, rolls over at 0x3B9AC9FF
                                           (999999999) into the seconds register */
} enet_ll_ptp_rollover_t;

/** @brief PTP message version the receiver parses (TSVER2ENA) */
typedef enum {
    ENET_LL_PTP_VERSION_1 = 0,        /**< IEEE 1588-2002 format; the message type is derived from
                                           the control field, no Pdelay/Announce/Signaling */
    ENET_LL_PTP_VERSION_2 = 1         /**< IEEE 1588-2008 format; message type in the first nibble.
                                           Required for Pdelay and for the RDES4 message type /
                                           version fields to be decoded with v2 semantics */
} enet_ll_ptp_version_t;

/** @brief PTP encapsulation the receiver processes (TSIPENA/TSIPV4ENA/TSIPV6ENA) */
typedef enum {
    ENET_LL_PTP_FRAME_ETH      = 0x1, /**< PTP over Ethernet (EtherType 0x88F7) */
    ENET_LL_PTP_FRAME_IPV4_UDP = 0x2, /**< PTP over UDP/IPv4 */
    ENET_LL_PTP_FRAME_IPV6_UDP = 0x4  /**< PTP over UDP/IPv6 */
} enet_ll_ptp_frame_t;

/** @brief Set of received PTP messages that get an RX timestamp
 *
 * The value is the (SNAPTYPSEL, TSMSTRENA, TSEVNTENA) bit pattern of the snapshot selection
 * table that matches the node role, sitting next to each other in the register, so it is
 * written as it is. Ignored when all_frames is set.
 */
typedef enum {
    ENET_LL_PTP_SNAPSHOT_OC_EVENT   = 0x0, /**< 00/X/0: SYNC, Follow_Up, Delay_Req, Delay_Resp */
    ENET_LL_PTP_SNAPSHOT_OC_SLAVE   = 0x1, /**< 00/0/1: SYNC only */
    ENET_LL_PTP_SNAPSHOT_OC_MASTER  = 0x3, /**< 00/1/1: Delay_Req only */
    ENET_LL_PTP_SNAPSHOT_P2P_EVENT  = 0x4, /**< 01/X/0: SYNC, Follow_Up, Delay_Req, Delay_Resp,
                                                Pdelay_Req, Pdelay_Resp, Pdelay_Resp_Follow_Up */
    ENET_LL_PTP_SNAPSHOT_P2P_SLAVE  = 0x5, /**< 01/0/1: SYNC, Pdelay_Req, Pdelay_Resp */
    ENET_LL_PTP_SNAPSHOT_P2P_MASTER = 0x7, /**< 01/1/1: Delay_Req, Pdelay_Req, Pdelay_Resp */
    ENET_LL_PTP_SNAPSHOT_E2E_TC     = 0x8, /**< 10/X/X: SYNC, Delay_Req (E2E transparent clock) */
    ENET_LL_PTP_SNAPSHOT_P2P_TC     = 0xC  /**< 11/X/X: Pdelay_Req, Pdelay_Resp (P2P transparent
                                                clock) */
} enet_ll_ptp_snapshot_t;

/** @brief Auxiliary snapshot trigger input (ATSEN0..ATSEN3) */
typedef enum {
    ENET_LL_PTP_AUX_TRIGGER_0 = 0x1,  /**< Auxiliary trigger 0 */
    ENET_LL_PTP_AUX_TRIGGER_1 = 0x2,  /**< Auxiliary trigger 1 */
    ENET_LL_PTP_AUX_TRIGGER_2 = 0x4,  /**< Auxiliary trigger 2 */
    ENET_LL_PTP_AUX_TRIGGER_3 = 0x8   /**< Auxiliary trigger 3 */
} enet_ll_ptp_aux_trigger_t;

/** @brief Timestamp engine configuration
 *
 * Programs how the system time is updated and which received messages are timestamped, on an
 * engine already enabled by enet_ll_ptp_enable(). The initial system time is programmed separately
 * (enet_ll_ptp_set_systime()).
 *
 * @note ssinc must be non-zero in either mode. Under ENET_LL_PTP_UPDATE_FINE the addend must be
 *       non-zero as well, or the hardware behaves abnormally.
 */
typedef struct {
    enet_ll_ptp_update_t update;          /**< Coarse or fine update method */
    enet_ll_ptp_rollover_t rollover;      /**< Sub-second rollover mode; DIGITAL gives 1 ns units */
    enet_ll_ptp_version_t version;        /**< PTP version the receiver parses */
    uint8_t frame_mask;                   /**< OR of enet_ll_ptp_frame_t; encapsulation the
                                               receiver processes. TSIPV4ENA is set at reset */
    enet_ll_ptp_snapshot_t snapshot;      /**< Which PTP messages are snapshotted; ignored when
                                               all_frames is true */
    bool all_frames;                      /**< TSENALL: timestamp every received frame.
                                               Simplest and immune to message classification, but
                                               the per-frame snapshots compete with data traffic for
                                               the MTL snapshot resource, so PTP timestamps can be
                                               dropped (RDES4 timestamp-dropped) under bursts */
    uint8_t aux_trigger_mask;             /**< OR of enet_ll_ptp_aux_trigger_t; 0 to leave the
                                               auxiliary snapshot inputs disabled */
    uint8_t ssinc;                        /**< Sub-second increment, sub-second units per step;
                                               enet_ll_ptp_calc_ssinc_addend() computes it */
    uint32_t addend;                      /**< Addend, fine update only; 0x80000000 is the centered
                                               nominal for the increment above */
} enet_ll_ptp_config_t;

/** @brief Timestamp status (TS_STATUS)
 *
 * Field access to the status register, with the raw value kept for masking and logging. The bit
 * field layout follows the register, least significant bit first.
 */
typedef union {
    uint32_t value;                          /**< Raw register value */
    struct {
        uint32_t sec_overflow: 1;            /**< TSSOVF: the seconds value wrapped around */
        uint32_t target_reached: 1;          /**< TSTARGT: system time passed the target time */
        uint32_t aux_trigger: 1;             /**< AUXTSTRIG: an auxiliary snapshot was written */
        uint32_t target_error: 1;            /**< TSTRGTERR: the programmed target time was already
                                                  elapsed when it was armed */
        uint32_t pps1_target_reached: 1;     /**< TSTARGT1: the PPS1 target time was reached */
        uint32_t pps1_target_error: 1;       /**< TSTRGTERR1: the PPS1 target time was already elapsed */
        uint32_t pps2_target_reached: 1;     /**< TSTARGT2: the PPS2 target time was reached */
        uint32_t pps2_target_error: 1;       /**< TSTRGTERR2: the PPS2 target time was already elapsed */
        uint32_t pps3_target_reached: 1;     /**< TSTARGT3: the PPS3 target time was reached */
        uint32_t pps3_target_error: 1;       /**< TSTRGTERR3: the PPS3 target time was already elapsed */
        uint32_t : 6;                        /**< Reserved */
        uint32_t aux_trigger_id: 4;          /**< ATSSTN: bit mask of the trigger inputs that produced
                                                  the snapshot; several bits are set when the inputs
                                                  were sampled on the same clock */
        uint32_t : 4;                        /**< Reserved */
        uint32_t aux_trigger_missed: 1;      /**< ATSSTM: a trigger arrived while the FIFO was full,
                                                  so the newest snapshot was not stored */
        uint32_t aux_fifo_count: 5;          /**< ATSNS: number of snapshots held in the FIFO; equal
                                                  to the FIFO depth means the FIFO is full */
        uint32_t : 2;                        /**< Reserved */
    };
} enet_ll_ptp_status_t;

/** @brief Flexible PPS command (PPSCMDx; PPSEN0 = 1) */
typedef enum {
    ENET_LL_PTP_PPS_CMD_NONE        = 0,      /**< No command */
    ENET_LL_PTP_PPS_CMD_START_SINGLE = 1,     /**< Start a single pulse at the target time */
    ENET_LL_PTP_PPS_CMD_START_TRAIN  = 2,     /**< Start a pulse train at the target time; the train
                                                   free-runs until stopped */
    ENET_LL_PTP_PPS_CMD_CANCEL_START = 3,     /**< Cancel a start command issued before the target time */
    ENET_LL_PTP_PPS_CMD_STOP_AT_TIME = 4,     /**< Stop the pulse train at the target time */
    ENET_LL_PTP_PPS_CMD_STOP_NOW     = 5,     /**< Stop the pulse train immediately */
    ENET_LL_PTP_PPS_CMD_CANCEL_STOP  = 6      /**< Cancel a stop-at-time command */
} enet_ll_ptp_pps_flexible_cmd_t;

/** @brief Role of the target time registers for a PPS output (TRGTMODSELx) */
typedef enum {
    ENET_LL_PTP_PPS_TARGET_INT_ONLY      = 0, /**< 00: interrupt only */
    ENET_LL_PTP_PPS_TARGET_INT_AND_START = 2, /**< 10: interrupt and start/stop the PPS output */
    ENET_LL_PTP_PPS_TARGET_START_ONLY    = 3  /**< 11: start/stop only, no interrupt */
} enet_ll_ptp_pps_flexible_target_mode_t;

/** @brief PPS0 fixed output frequency
 *
 * The value is the code programmed into the PPS0 frequency field: in digital rollover the code
 * generates 2^(value-1) Hz, in binary rollover twice of it, 2^value Hz, and code 0 is one pulse
 * per second in either mode. The names are the frequency the code produces in digital rollover.
 *
 * 1 Hz is produced as one narrow pulse per second, which is the closest match to an external 1PPS
 * reference; the other rates are generated clocks, averaged over a second in digital rollover.
 */
typedef enum {
    ENET_LL_PTP_PPS_FIXED_1HZ_SINGLE_PULSE = 0, /**< One pulse per second, width clk_ptp_i */
    ENET_LL_PTP_PPS_FIXED_1HZ_DIGITAL_ONLY = 1, /**< 1 Hz clock, digital rollover only */
    ENET_LL_PTP_PPS_FIXED_2HZ     = 2,
    ENET_LL_PTP_PPS_FIXED_4HZ     = 3,
    ENET_LL_PTP_PPS_FIXED_8HZ     = 4,
    ENET_LL_PTP_PPS_FIXED_16HZ    = 5,
    ENET_LL_PTP_PPS_FIXED_32HZ    = 6,
    ENET_LL_PTP_PPS_FIXED_64HZ    = 7,
    ENET_LL_PTP_PPS_FIXED_128HZ   = 8,
    ENET_LL_PTP_PPS_FIXED_256HZ   = 9,
    ENET_LL_PTP_PPS_FIXED_512HZ   = 10,
    ENET_LL_PTP_PPS_FIXED_1024HZ  = 11,
    ENET_LL_PTP_PPS_FIXED_2048HZ  = 12,
    ENET_LL_PTP_PPS_FIXED_4096HZ  = 13,
    ENET_LL_PTP_PPS_FIXED_8192HZ  = 14,
    ENET_LL_PTP_PPS_FIXED_16384HZ = 15,     /**< Highest rate in digital rollover */
    ENET_LL_PTP_PPS_FIXED_32768HZ = 16      /**< Binary rollover only */
} enet_ll_ptp_pps_fixed_freq_t;

/**
 * @brief Enable or disable the PTP timestamp engine
 *
 * Master switch of the timestamp generator; no timestamp is taken for transmitted or received
 * frames while it is off.
 *
 * Must be called before any other PTP configuration: a suspended generator takes none.
 *
 * Clearing the switch suspends the generator, and the manual requires every one of those steps to
 * be repeated to restart it: enabling it again does not resume the system time where it stopped.
 *
 * @param[in] ptr    An Ethernet peripheral base address
 * @param[in] enable true to enable timestamping, false to disable
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_ptp_enable(ENET_Type *ptr, bool enable);

/**
 * @brief Get the default PTP timestamp engine configuration
 *
 * Fine update, digital rollover, PTP v2, all three encapsulations, every received frame
 * timestamped, no auxiliary trigger.
 *
 * @param[in]  ptr An Ethernet peripheral base address (unused, kept for symmetry)
 * @param[out] cfg Pointer to the configuration to be filled
 * @return status_success on success, status_invalid_argument on a null pointer
 */
hpm_stat_t enet_ll_ptp_get_defconfig(ENET_Type *ptr, enet_ll_ptp_config_t *cfg);

/**
 * @brief Initialize the PTP timestamp engine mode bits
 *
 * @note The engine must be enabled first with enet_ll_ptp_enable(true); a suspended generator
 *       takes no configuration.
 *
 * Programs the increment and the Addend from the configuration, then the mode bits. The initial
 * system time follows, with enet_ll_ptp_set_systime().
 *
 * @param[in] ptr An Ethernet peripheral base address
 * @param[in] cfg Pointer to the configuration
 * @return status_success on success, status_invalid_argument on a null pointer or a configuration
 *         the fine method cannot use, status_fail if the engine is not enabled, status_timeout if
 *         the Addend load does not complete
 */
hpm_stat_t enet_ll_ptp_init(ENET_Type *ptr, const enet_ll_ptp_config_t *cfg);

/**
 * @brief Read the current system time
 *
 * @param[in]  ptr  An Ethernet peripheral base address
 * @param[out] time Pointer to the time value to be filled
 * @return status_success on success, status_invalid_argument otherwise
 */
hpm_stat_t enet_ll_ptp_get_systime(ENET_Type *ptr, enet_ll_ptp_time_t *time);

/**
 * @brief Overwrite the system time (TSINIT)
 *
 * Writes the update registers, issues TSINIT and waits for the command bit to self-clear.
 *
 * @param[in] ptr  An Ethernet peripheral base address
 * @param[in] time Pointer to the new system time
 * @return status_success on success, status_invalid_argument or status_timeout otherwise
 */
hpm_stat_t enet_ll_ptp_set_systime(ENET_Type *ptr, const enet_ll_ptp_time_t *time);

/**
 * @brief Add to or subtract from the system time (TSUPDT)
 *
 * Writes the seconds/nanoseconds offset into the update registers, sets the subtract bit
 * (SYST_NSEC_UPD bit 31) when requested, issues TSUPDT and waits for the command bit to
 * self-clear. This is the coarse phase correction: it shifts the time once and is unrelated
 * to the frequency correction done by enet_ll_ptp_adjust_freq().
 *
 * @param[in] ptr      An Ethernet peripheral base address
 * @param[in] offset   Offset to add or subtract
 * @param[in] subtract true to subtract, false to add
 * @return status_success on success, status_invalid_argument or status_timeout otherwise
 */
hpm_stat_t enet_ll_ptp_adjust_systime(ENET_Type *ptr, const enet_ll_ptp_time_t *offset,
                                      bool subtract);

/**
 * @brief Compute the sub-second increment and the Addend for fine update
 *
 * Pure software helper. The Addend is accumulated every clk_ptp_ref cycle and the system time is
 * incremented by ssinc on every accumulator overflow, so one second of real time requires
 *
 *     ssinc * f_ptp * addend / 2^32 = 1e9
 *
 * and the Addend follows from it:
 *
 *     addend = 1e9 * 2^32 / (ssinc * f_ptp)
 *            = 2^32 * (1e9 / f_ptp) / ssinc
 *
 * 1e9 / f_ptp is one clock period in nanoseconds, so the Addend is inversely proportional to ssinc
 * and equals 2^32 when ssinc is one clock period:
 *
 *     0.5 * addend = 2^32 * (1e9 / f_ptp) / (ssinc * 2)
 *     addend_half = 2^32 * (1e9 / f_ptp) / (ssinc_2)
 *
 * The two rows below are that formula read at one and at two clock periods per increment, so they
 * compare addend with addend_half directly: ssinc_2 is ssinc doubled, therefore addend_half is
 * addend halved, 2^32 becoming 2^31.
 *
 *     ssinc = 1e9 / f_ptp      ->  addend = 2^32   (0xFFFFFFFF is the register max)
 *     ssinc_2 = 2 * 1e9 / f_ptp  ->  addend_half = 2^31   (0x80000000, half of it)
 *
 * ssinc_2 is an integer number of nanoseconds, so it is computed first and addend_half follows from
 * it; twice the clock period is programmed because 2^32 does not fit the register and leaves no
 * room to speed the clock up, whereas 0x80000000 leaves equal margin in both directions. That
 * costs resolution: the system time, and with it every timestamp, steps by two clk_ptp_ref periods
 * instead of one, so the 20 ns the manual quotes for a 50 MHz clock needs 100 MHz here.
 *
 * The chain is evaluated on the unrounded 64-bit product, so the result is the exact quotient
 * truncated once, below one LSB (about 0.25 ppb).
 *
 * @note Digital rollover only: the formula reads 1e9 because a sub-second unit is one nanosecond
 *       there. Binary rollover counts units of about 0.466 ns, so the same one-second rate needs a
 *       larger increment and a different Addend, and this helper does not produce that pair.
 *
 * @param[in]  ptp_clk_hz  clk_ptp_ref frequency in Hz; sources below 5 MHz are rejected
 * @param[out] ssinc_out   Computed increment, 1..255 nanoseconds per overflow
 * @param[out] addend_out  Computed Addend, below 2^32 and around 0x80000000
 * @return status_success on success, status_invalid_argument on a null pointer, a clock below
 *         5 MHz, or a clock whose increment cannot be expressed, which is the case at or below
 *         2e9/256 Hz (about 7.81 MHz) because twice the clock period then exceeds the 8-bit field
 */
hpm_stat_t enet_ll_ptp_calc_ssinc_addend(uint32_t ptp_clk_hz,
                                         uint8_t *ssinc_out, uint32_t *addend_out);

/**
 * @brief Set the sub-second increment value
 *
 * In coarse update mode the value is added to the system time on every clk_ptp_ref edge; in fine
 * update mode it is added on every accumulator overflow. It takes effect immediately, unlike the
 * Addend which needs the TSADDREG handshake.
 *
 * @note The increment counts sub-second units, not nanoseconds: those are the same only in digital
 *       rollover. Binary rollover counts units of about 0.466 ns, so the same one-second rate
 *       needs a larger value (the manual's own example is 20 against 43 at 50 MHz). In digital
 *       rollover, enet_ll_ptp_calc_ssinc_addend() computes the value from clk_ptp_ref.
 *
 * @param[in] ptr   An Ethernet peripheral base address
 * @param[in] ssinc Sub-second increment, 8 bits
 * @return status_success on success, status_invalid_argument otherwise
 */
hpm_stat_t enet_ll_ptp_set_ssinc(ENET_Type *ptr, uint8_t ssinc);

/**
 * @brief Set the Addend and load it into the PTP block (TSADDREG)
 *
 * Writes the Addend register, issues TSADDREG and waits for the command bit to self-clear.
 * Used only in fine update mode.
 *
 * @note 0x80000000 is the centered nominal value for the increment
 *       enet_ll_ptp_calc_ssinc_addend() returns, and therefore for digital rollover. A different
 *       increment centers on a different Addend.
 *
 * @param[in] ptr    An Ethernet peripheral base address
 * @param[in] addend Addend value, below 2^32
 * @return status_success on success, status_invalid_argument or status_timeout otherwise
 */
hpm_stat_t enet_ll_ptp_set_addend(ENET_Type *ptr, uint32_t addend);

/**
 * @brief Adjust the clock frequency by a parts-per-billion amount
 *
 * Programs the sub-second increment (SSINC) and the Addend, the two registers that set how fast
 * the system time runs:
 *
 *     addend = nominal + nominal * ppb / 1e9
 *
 * The nominal Addend and the SSINC it assumes both come from enet_ll_ptp_calc_ssinc_addend();
 * SSINC is rewritten whenever it holds a different value. The clock frequency has no readable
 * register, so it is supplied by the caller.
 *
 * Positive ppb speeds the clock up. The Addend is meaningful in fine update mode only.
 *
 * @note Digital rollover only, since the pair it starts from is the one
 *       enet_ll_ptp_calc_ssinc_addend() produces. Against a binary rollover engine the SSINC
 *       comparison fails and the register is rewritten with the digital value, which throws the
 *       system time rate off by the ratio between the two units.
 *
 * @param[in] ptr         An Ethernet peripheral base address
 * @param[in] ptp_clk_hz  clk_ptp_ref frequency in Hz
 * @param[in] ppb         Frequency change in parts per billion; positive speeds the clock up
 * @return status_success on success, status_invalid_argument (null pointer, unusable clock
 *         frequency, or an unrepresentable Addend) or status_timeout otherwise
 */
hpm_stat_t enet_ll_ptp_adjust_freq(ENET_Type *ptr, uint32_t ptp_clk_hz, int32_t ppb);

/**
 * @brief Select the PPS0 fixed output frequency (PPSEN0 = 0)
 *
 * Programs PPS0 as a fixed-frequency output. The frequency is selected from
 * enet_ll_ptp_pps_fixed_freq_t and the register encoding follows from the rollover mode given by
 * the caller: the fixed generator runs at twice the rate in binary rollover, so the same code
 * produces a different frequency in the two modes.
 *
 * The mode is neither read back from the timestamp engine nor checked against it. This API only
 * provides the mechanism, so passing a mode that does not match the one the engine is programmed
 * with produces the wrong output frequency, and that is the caller's responsibility.
 *
 * ENET_LL_PTP_PPS_FIXED_32768HZ has no encoding in digital rollover, which tops out at 16384 Hz,
 * and is therefore rejected for that mode, as ENET_LL_PTP_PPS_FIXED_1HZ_DIGITAL_ONLY has no binary
 * encoding.
 *
 * ENET_LL_PTP_PPS_FIXED_1HZ_SINGLE_PULSE is programmed as the reset encoding, one pulse per
 * second, the cleanest reference for calibrating against a GPS 1PPS. The other rates produce an
 * average frequency, realigned once per second, so in digital rollover the duty cycle is not
 * 50 percent. Use the flexible mode when an exact interval or duty cycle is required.
 *
 * Only PPS0 has a fixed-frequency generator; PPS1..PPS3 are flexible-only.
 *
 * @param[in] ptr      An Ethernet peripheral base address
 * @param[in] rollover Rollover mode the timestamp engine is programmed with
 * @param[in] freq     Requested output frequency
 * @return status_success on success, status_invalid_argument on a frequency the given mode cannot
 *         produce, or on a null pointer
 */
hpm_stat_t enet_ll_ptp_pps0_fixed_set(ENET_Type *ptr, enet_ll_ptp_rollover_t rollover,
                                      enet_ll_ptp_pps_fixed_freq_t freq);

/**
 * @brief Issue a flexible PPS command (PPSEN0 = 1)
 *
 * Writes the PPSCMD field of the given output. The field self-clears once the command has been
 * synchronized to the PTP clock domain; the function waits for that before returning, so two
 * commands cannot be pipelined into the same output.
 *
 * The output is driven only when the whole setup is in place, in this order:
 *
 *   1. enet_ll_ptp_pps_flexible_target_mode_set() with a mode other than INT_ONLY. The reset mode
 *      hands the target time to the interrupt alone, so a command issued before this one produces
 *      no waveform and no error.
 *   2. enet_ll_ptp_pps_flexible_target_time_set() for the start time.
 *   3. enet_ll_ptp_pps_flexible_interval_width_set() for the waveform.
 *   4. this function.
 *
 * @param[in] ptr An Ethernet peripheral base address
 * @param[in] idx PPS output index
 * @param[in] cmd Flexible PPS command
 * @return status_success on success, status_invalid_argument or status_timeout otherwise
 */
hpm_stat_t enet_ll_ptp_pps_flexible_cmd(ENET_Type *ptr, enet_ll_ptp_pps_idx_t idx,
                                        enet_ll_ptp_pps_flexible_cmd_t cmd);

/**
 * @brief Convert a duration into the units the interval and width registers count
 *
 * The size of one unit follows from the update method the timestamp engine runs with:
 *
 *   - Fine update: the system time advances by the sub-second increment on every accumulator
 *     overflow, so one unit lasts one increment. The increment is obtained the same way
 *     enet_ll_ptp_calc_ssinc_addend() produces it from the PTP clock, so no register is read and
 *     the caller only supplies the clock frequency.
 *   - Coarse update: the system time advances on every clk_ptp_ref cycle, so one unit lasts one
 *     cycle and only the PTP clock frequency is needed.
 *
 * A duration that does not divide evenly is rounded to the nearest unit, which can round down to
 * zero for a duration shorter than half a unit.
 *
 * @note The fine update branch is digital rollover only, because it takes the increment from
 *       enet_ll_ptp_calc_ssinc_addend(). The coarse branch is mode-independent: one unit is one
 *       clk_ptp_ref cycle either way. In digital rollover the whole conversion is available; in
 *       binary rollover only the coarse branch is.
 *
 * @param[in]  update      Update method the timestamp engine is programmed with
 * @param[in]  ptp_clk_hz  clk_ptp_ref frequency in Hz
 * @param[in]  duration_ns Duration to convert
 * @param[out] ticks_out   Pointer to the number of units the duration covers
 * @return status_success on success, status_invalid_argument on a null pointer, a zero clock, a
 *         clock for which no increment can be computed, or a duration covering more units than the
 *         32-bit interval and width registers can hold
 */
hpm_stat_t enet_ll_ptp_pps_flexible_calc_ticks(enet_ll_ptp_update_t update, uint32_t ptp_clk_hz,
                                               uint32_t duration_ns, uint32_t *ticks_out);

/**
 * @brief Program the interval and width of a PPS output
 *
 * Defines the flexible PPS waveform: the interval between the rising edges and the width between
 * the rising and the falling edge, both in the units the registers count, one unit being the
 * sub-second increment in fine update and one clk_ptp_ref cycle in coarse update (see
 * enet_ll_ptp_pps_flexible_calc_ticks() to convert a duration into those units). The register
 * holds one less than the number of units, which the driver applies.
 *
 * A single pulse or a pulse train is started with enet_ll_ptp_pps_flexible_cmd(); the interval
 * applies to the train, the width to every pulse of it. The width has to stay smaller than the
 * interval, as the hardware requires, so a width that reaches the interval is rejected.
 *
 * PPS0 has its own interval and width registers, and so have PPS1..PPS3.
 *
 * @note The registers count sub-second increments and are indifferent to the rollover mode; only
 *       the duration-to-units conversion enet_ll_ptp_pps_flexible_calc_ticks() offers is limited
 *       to digital rollover in fine update.
 *
 * @param[in] ptr           An Ethernet peripheral base address
 * @param[in] idx           PPS output index
 * @param[in] interval_ticks Interval between the rising edges, in register units
 * @param[in] width_ticks    Width between the rising and the corresponding falling edge, in
 *                           register units
 * @return status_success on success, status_invalid_argument on a null pointer, an out-of-range
 *         index, a count of zero, which the registers cannot express, or a width that is not
 *         below the interval
 */
hpm_stat_t enet_ll_ptp_pps_flexible_interval_width_set(ENET_Type *ptr, enet_ll_ptp_pps_idx_t idx,
                                                       uint32_t interval_ticks, uint32_t width_ticks);

/**
 * @brief Select the role of a PPS target time (TRGTMODSELx)
 *
 * @param[in] ptr  An Ethernet peripheral base address
 * @param[in] idx  PPS output index
 * @param[in] mode Target time mode (interrupt only, interrupt and start/stop, start/stop only)
 * @return status_success on success, status_invalid_argument otherwise
 */
hpm_stat_t enet_ll_ptp_pps_flexible_target_mode_set(ENET_Type *ptr, enet_ll_ptp_pps_idx_t idx,
                                                    enet_ll_ptp_pps_flexible_target_mode_t mode);

/**
 * @brief Program the target time of a PPS output
 *
 * The target time is the system time value the output is compared against, and its register pair
 * differs per output:
 *
 *   - ENET_LL_PTP_PPS_1..3 each have their own target time registers.
 *   - ENET_LL_PTP_PPS_0 has none of its own and uses the global target time registers, which are
 *     the same ones the timestamp interrupt trigger compares against. Programming a target time
 *     for PPS0 therefore also defines the moment the trigger fires (see
 *     enet_ll_ptp_int_trigger_enable()), and a single value serves both: a PPS0 start/stop point and
 *     an interrupt at a different time cannot be programmed at the same time.
 *
 * The busy bit (TRGTBUSY, bit 31 of the nanoseconds register) is polled before writing so a
 * previous target time that is still being synchronized to the PTP clock domain is not corrupted.
 *
 * @param[in] ptr  An Ethernet peripheral base address
 * @param[in] idx  PPS output index
 * @param[in] time Target time to compare against the system time
 * @return status_success on success, status_invalid_argument or status_timeout otherwise
 */
hpm_stat_t enet_ll_ptp_pps_flexible_target_time_set(ENET_Type *ptr, enet_ll_ptp_pps_idx_t idx,
                                                    const enet_ll_ptp_time_t *time);

/**
 * @brief Enable the timestamp interrupt trigger (TSTRIG)
 *
 * Arms a one-shot comparison: when the system time reaches the target time programmed with
 * enet_ll_ptp_pps_flexible_target_time_set(ptr, ENET_LL_PTP_PPS_0, ...), the MAC raises the timestamp
 * trigger interrupt and clears this bit. The comparison needs the timestamp engine running
 * (system time initialized) and the interrupt let through: unmask TSIM with
 * enet_ll_mac_irq_unmask(ptr, ENET_INTR_MASK_TSIM_MASK) and enable the MAC interrupt at the
 * interrupt controller. Programming a target time that has already elapsed does not fire the
 * interrupt; it sets the target time error status flag instead.
 *
 * Typical use is to apply a frequency correction at a known, agreed moment: program the future
 * time, arm the trigger, and write the new Addend from the interrupt handler.
 *
 * @param[in] ptr    An Ethernet peripheral base address
 * @param[in] enable true to arm the trigger, false to clear it
 * @return status_success on success, status_invalid_argument otherwise
 */
hpm_stat_t enet_ll_ptp_int_trigger_enable(ENET_Type *ptr, bool enable);

/**
 * @brief Get the timestamp status
 *
 * @note The event flags are read-to-clear and reading is the only way to clear them, so a second
 *       read reports only the auxiliary FIFO count, which no read clears. The caller must keep the
 *       value if it needs the flags again.
 * @note Lightweight accessor; the pointer must be valid.
 *
 * @param[in] ptr An Ethernet peripheral base address
 * @return The status value, decoded into fields and also available raw
 */
ATTR_ALWAYS_INLINE
static inline enet_ll_ptp_status_t enet_ll_ptp_get_status(ENET_Type *ptr)
{
    enet_ll_ptp_status_t status;

    status.value = ptr->TS_STATUS;

    return status;
}

/**
 * @brief Enable auxiliary snapshot trigger inputs (ATSEN0..ATSEN3)
 *
 * A rising edge on an enabled trigger input captures the system time into the shared 4-deep
 * auxiliary snapshot FIFO. Read the entries with enet_ll_ptp_aux_read().
 *
 * @param[in] ptr  An Ethernet peripheral base address
 * @param[in] mask OR combination of enet_ll_ptp_aux_trigger_t to enable
 * @return status_success on success, status_invalid_argument otherwise
 */
hpm_stat_t enet_ll_ptp_aux_trigger_enable(ENET_Type *ptr, uint8_t mask);

/**
 * @brief Disable auxiliary snapshot trigger inputs (ATSEN0..ATSEN3)
 *
 * @param[in] ptr  An Ethernet peripheral base address
 * @param[in] mask OR combination of enet_ll_ptp_aux_trigger_t to disable
 * @return status_success on success, status_invalid_argument otherwise
 */
hpm_stat_t enet_ll_ptp_aux_trigger_disable(ENET_Type *ptr, uint8_t mask);

/**
 * @brief Flush the auxiliary snapshot FIFO (ATSFC)
 *
 * @param[in] ptr An Ethernet peripheral base address
 * @return status_success on success, status_invalid_argument or status_timeout otherwise
 */
hpm_stat_t enet_ll_ptp_aux_flush(ENET_Type *ptr);

/**
 * @brief Read one auxiliary snapshot entry
 *
 * The two registers form the read port of the shared 4-deep FIFO; reading the nanoseconds and
 * then the seconds register pops the oldest entry. The trigger identification and the missed flag
 * are not returned here: they stay in the status register, which the caller reads with
 * enet_ll_ptp_get_status() before this call, because the identification describes the entry at
 * the top of the FIFO, which is the one this call pops.
 *
 * @param[in]  ptr  An Ethernet peripheral base address
 * @param[out] time Pointer to the captured system time
 * @return status_success on success, status_invalid_argument otherwise
 */
hpm_stat_t enet_ll_ptp_aux_read(ENET_Type *ptr, enet_ll_ptp_time_t *time);

/*---------------------------------------------------------------------
 *  Descriptor API
 *---------------------------------------------------------------------
 */

/** @brief Enhanced descriptor: 32 bytes (8 DWORDs), used for both TX and RX */
typedef struct {
    volatile uint32_t desc0;
    volatile uint32_t desc1;
    volatile uint32_t desc2;
    volatile uint32_t desc3;
    volatile uint32_t desc4;
    volatile uint32_t desc5;
    volatile uint32_t desc6;
    volatile uint32_t desc7;
} enet_ll_enh_desc_t;

/* Transmit descriptor word 0 (TDES0) bit masks */
#define ENET_LL_ENH_DESC_TX_OWN    (1UL << 31)  /**< Own bit */
#define ENET_LL_ENH_DESC_TX_IC     (1UL << 30)  /**< Interrupt on Completion */
#define ENET_LL_ENH_DESC_TX_LS     (1UL << 29)  /**< Last Segment */
#define ENET_LL_ENH_DESC_TX_FS     (1UL << 28)  /**< First Segment */
#define ENET_LL_ENH_DESC_TX_DC     (1UL << 27)  /**< Disable CRC (FCS provided by software) */
#define ENET_LL_ENH_DESC_TX_DP     (1UL << 26)  /**< Disable Pad */
#define ENET_LL_ENH_DESC_TX_TTSE   (1UL << 25)  /**< Transmit Timestamp Enable */
#define ENET_LL_ENH_DESC_TX_CRCR   (1UL << 24)  /**< CRC Replacement Control */
#define ENET_LL_ENH_DESC_TX_CIC    (3UL << 22)  /**< Checksum Insertion Control [23:22] */
#define ENET_LL_ENH_DESC_TX_TER    (1UL << 21)  /**< Transmit End of Ring */
#define ENET_LL_ENH_DESC_TX_TCH    (1UL << 20)  /**< Second Address Chained (chain mode) */
#define ENET_LL_ENH_DESC_TX_VLIC   (3UL << 18)  /**< VLAN Insertion Control [19:18] */
/* TDES0 status bits (written back by the DMA after transmission) */
#define ENET_LL_ENH_DESC_TX_TTSS   (1UL << 17)  /**< Transmit Timestamp Status */
#define ENET_LL_ENH_DESC_TX_IHE    (1UL << 16)  /**< IP Header Error */
#define ENET_LL_ENH_DESC_TX_ES     (1UL << 15)  /**< Error Summary */
#define ENET_LL_ENH_DESC_TX_JT     (1UL << 14)  /**< Jabber Timeout */
#define ENET_LL_ENH_DESC_TX_FF     (1UL << 13)  /**< Frame Flushed */
#define ENET_LL_ENH_DESC_TX_IPE    (1UL << 12)  /**< IP Payload Error */
#define ENET_LL_ENH_DESC_TX_LOC    (1UL << 11)  /**< Loss of Carrier */
#define ENET_LL_ENH_DESC_TX_NC     (1UL << 10)  /**< No Carrier */
#define ENET_LL_ENH_DESC_TX_LC     (1UL << 9)   /**< Late Collision */
#define ENET_LL_ENH_DESC_TX_EC     (1UL << 8)   /**< Excessive Collision */
#define ENET_LL_ENH_DESC_TX_VF     (1UL << 7)   /**< VLAN Frame */
#define ENET_LL_ENH_DESC_TX_CC     (15UL << 3)  /**< Collision Count [6:3] */
#define ENET_LL_ENH_DESC_TX_ED     (1UL << 2)   /**< Excessive Deferral */
#define ENET_LL_ENH_DESC_TX_UF     (1UL << 1)   /**< Underflow Error */
#define ENET_LL_ENH_DESC_TX_DB     (1UL << 0)   /**< Deferred Bit */

/* Transmit descriptor word 1 (TDES1) bit masks */
#define ENET_LL_ENH_DESC_TX_SAIC   (7UL << 29)      /**< SA Insertion Control [31:29] */
#define ENET_LL_ENH_DESC_TX_TBS2   (0x1FFFuL << 16) /**< Transmit Buffer 2 Size [28:16] */
#define ENET_LL_ENH_DESC_TX_TBS1   (0x1FFFuL << 0)  /**< Transmit Buffer 1 Size [12:0] */

/* Receive descriptor word 0 (RDES0) bit masks */
#define ENET_LL_ENH_DESC_RX_OWN       (1UL << 31)      /**< Own bit */
#define ENET_LL_ENH_DESC_RX_AFM       (1UL << 30)      /**< Destination Address Filter Fail */
#define ENET_LL_ENH_DESC_RX_FL        (0x3FFFuL << 16) /**< Frame Length [29:16] */
#define ENET_LL_ENH_DESC_RX_ES        (1UL << 15)      /**< Error Summary */
#define ENET_LL_ENH_DESC_RX_DE        (1UL << 14)      /**< Descriptor Error */
#define ENET_LL_ENH_DESC_RX_SAF       (1UL << 13)      /**< Source Address Filter Fail */
#define ENET_LL_ENH_DESC_RX_LE        (1UL << 12)      /**< Length Error */
#define ENET_LL_ENH_DESC_RX_OE        (1UL << 11)      /**< Overflow Error */
#define ENET_LL_ENH_DESC_RX_VLAN      (1UL << 10)      /**< VLAN Tag */
#define ENET_LL_ENH_DESC_RX_FS        (1UL << 9)       /**< First Descriptor */
#define ENET_LL_ENH_DESC_RX_LS        (1UL << 8)       /**< Last Descriptor */
#define ENET_LL_ENH_DESC_RX_TS_IP_GF  (1UL << 7)       /**< Timestamp Available / IP Checksum Err / Giant Frame */
#define ENET_LL_ENH_DESC_RX_LC        (1UL << 6)       /**< Late Collision */
#define ENET_LL_ENH_DESC_RX_FT        (1UL << 5)       /**< Frame Type */
#define ENET_LL_ENH_DESC_RX_RWT       (1UL << 4)       /**< Receive Watchdog Timeout */
#define ENET_LL_ENH_DESC_RX_RE        (1UL << 3)       /**< Receive Error */
#define ENET_LL_ENH_DESC_RX_DBE       (1UL << 2)       /**< Dribble Bit Error */
#define ENET_LL_ENH_DESC_RX_CE        (1UL << 1)       /**< CRC Error */
#define ENET_LL_ENH_DESC_RX_EX_STA    (1UL << 0)       /**< Extended Status Available */

/* Receive descriptor word 1 (RDES1) bit masks */
#define ENET_LL_ENH_DESC_RX_DIC   (1UL << 31)      /**< Disable Interrupt on Completion */
#define ENET_LL_ENH_DESC_RX_RBS2  (0x1FFFuL << 16) /**< Receive Buffer 2 Size [28:16] */
#define ENET_LL_ENH_DESC_RX_RER   (1UL << 15)      /**< Receive End of Ring */
#define ENET_LL_ENH_DESC_RX_RCH   (1UL << 14)      /**< Second Address Chained (chain mode) */
#define ENET_LL_ENH_DESC_RX_RBS1  (0x1FFFuL << 0)  /**< Receive Buffer 1 Size [12:0] */

/* Receive descriptor word 4 (RDES4) extended status bit masks */
#define ENET_LL_ENH_DESC_RX_L3L4_FNL  (3UL << 26)  /**< L3/L4 Filter Number Matched [27:26] */
#define ENET_LL_ENH_DESC_RX_L4_FM     (1UL << 25)  /**< Layer 4 Filter Match */
#define ENET_LL_ENH_DESC_RX_L3_FM     (1UL << 24)  /**< Layer 3 Filter Match */
#define ENET_LL_ENH_DESC_RX_TS_DP     (1UL << 14)  /**< Timestamp Dropped */
#define ENET_LL_ENH_DESC_RX_PTP_VER   (1UL << 13)  /**< PTP Version */
#define ENET_LL_ENH_DESC_RX_PTP_FT    (1UL << 12)  /**< PTP Frame Type */
#define ENET_LL_ENH_DESC_RX_MSG_TYPE  (0xFUL << 8) /**< Message Type [11:8] */
#define ENET_LL_ENH_DESC_RX_IPV6      (1UL << 7)   /**< IPv6 Packet Received */
#define ENET_LL_ENH_DESC_RX_IPV4      (1UL << 6)   /**< IPv4 Packet Received */
#define ENET_LL_ENH_DESC_RX_IP_CKS_BP (1UL << 5)   /**< IP Checksum Bypassed */
#define ENET_LL_ENH_DESC_RX_IP_PLD_ERR (1UL << 4)  /**< IP Payload Error */
#define ENET_LL_ENH_DESC_RX_IP_HDR_ERR (1UL << 3)  /**< IP Header Error */
#define ENET_LL_ENH_DESC_RX_IP_PLD_TYPE (7UL << 0) /**< IP Payload Type [2:0] */

/** @brief TX checksum insertion control (CIC) */
typedef enum {
    ENET_LL_ENH_DESC_TX_CIC_DISABLE = 0,            /**< Checksum insertion disabled */
    ENET_LL_ENH_DESC_TX_CIC_IP = 1,                 /**< Insert IPv4 header checksum only */
    ENET_LL_ENH_DESC_TX_CIC_IP_NO_PSEUDOHEADER = 2, /**< IP header + payload checksum, no pseudo-header */
    ENET_LL_ENH_DESC_TX_CIC_IP_PSEUDOHEADER = 3     /**< IP header + payload checksum with pseudo-header */
} enet_ll_enh_desc_tx_cic_t;

/** @brief TX VLAN insertion control (VLIC) */
typedef enum {
    ENET_LL_ENH_DESC_TX_VLIC_NONE = 0,              /**< Do not add a VLAN tag */
    ENET_LL_ENH_DESC_TX_VLIC_DELETE = 1,            /**< Remove the VLAN tag before transmission */
    ENET_LL_ENH_DESC_TX_VLIC_INSERT = 2,            /**< Insert the VLAN tag programmed in the MAC */
    ENET_LL_ENH_DESC_TX_VLIC_REPLACE = 3            /**< Replace the VLAN tag in the frame */
} enet_ll_enh_desc_tx_vlic_t;

/** @brief TX source address insertion/replacement control (SAIC) */
typedef enum {
    ENET_LL_ENH_DESC_TX_SAIC_DISABLE = 0,           /**< Do not modify the source address */
    ENET_LL_ENH_DESC_TX_SAIC_INSERT_MAC0 = 1,       /**< Insert the MAC address 0 in the SA field */
    ENET_LL_ENH_DESC_TX_SAIC_REPLACE_MAC0 = 2,      /**< Replace the SA field with the MAC address 0 */
    ENET_LL_ENH_DESC_TX_SAIC_INSERT_MAC1 = 5,       /**< Insert the MAC address 1 in the SA field */
    ENET_LL_ENH_DESC_TX_SAIC_REPLACE_MAC1 = 6       /**< Replace the SA field with the MAC address 1 */
} enet_ll_enh_desc_tx_saic_t;

/** @brief TX descriptor configuration
 *
 * The dc, crcr, ttse, cic, vlic and saic fields are valid only on the first
 * segment (fs) descriptor; the integration layer must set them only there.
 */
typedef struct {
    uint32_t buffer1;                   /**< Buffer 1 address */
    uint16_t tbs1;                      /**< Buffer 1 size (13 bits, max 8191 bytes). The FCS is
                                             NOT counted when the MAC appends it (DC=0, the
                                             default); it IS counted when DC=1 (software FCS) */
    uint32_t buffer2;                   /**< Buffer 2 address (ring mode; TDES3 = buffer 2) */
    uint16_t tbs2;                      /**< Buffer 2 size (13 bits, max 8191 bytes); same FCS
                                             inclusion rule as tbs1 */
    uint32_t next_desc;                 /**< Next descriptor address (chain mode; TDES3 = next descriptor) */
    bool tch;                           /**< Second Address Chained: true = chain mode, false = ring mode */
    bool ter;                           /**< Transmit End of Ring: marks the last descriptor of a ring */
    bool fs;                            /**< First Segment */
    bool ls;                            /**< Last Segment */
    bool ic;                            /**< Interrupt on Completion */
    bool dc;                            /**< Disable CRC: the FCS is provided by software */
    bool crcr;                          /**< CRC Replacement Control: the MAC replaces the software
                                             FCS only when dc is set; with dc=0 the MAC appends its
                                             own CRC and this field is ignored */
    bool ttse;                          /**< Transmit Timestamp Enable */
    enet_ll_enh_desc_tx_cic_t cic;      /**< Checksum insertion control: applied only to IPv4/IPv6
                                             TCP/UDP/ICMP frames (non-IP frames are bypassed by the
                                             checksum engine). When non-zero the frame's checksum
                                             fields must be 0 — the MAC computes and overwrites them;
                                             the ICMP-over-IPv4 checksum must be 0 (no pseudo-header).
                                             Do not enable for jumbo frames beyond the checksum engine
                                             size constraint */
    enet_ll_enh_desc_tx_vlic_t vlic;    /**< VLAN insertion control */
    enet_ll_enh_desc_tx_saic_t saic;    /**< Per-frame SA insertion/replacement control. Use either
                                             this or the MAC-level sarc (enet_ll_mac_config_t), not
                                             both: when sarc is active the descriptor saic is
                                             redundant and its effect is undefined */
} enet_ll_enh_desc_tx_cfg_t;

/** @brief TX descriptor status (decoded from TDES0 after transmission) */
typedef struct {
    bool ttss;                            /**< Transmit Timestamp Status */
    bool ihe;                             /**< IP Header Error */
    bool es;                              /**< Error Summary */
    bool jt;                              /**< Jabber Timeout */
    bool ff;                              /**< Frame Flushed */
    bool ipe;                             /**< IP Payload Error */
    bool loc;                             /**< Loss of Carrier */
    bool nc;                              /**< No Carrier */
    bool lc;                              /**< Late Collision */
    bool ec;                              /**< Excessive Collision */
    bool vf;                              /**< VLAN Frame */
    uint8_t cc;                           /**< Collision Count */
    bool ed;                              /**< Excessive Deferral */
    bool uf;                              /**< Underflow Error */
    bool db;                              /**< Deferred Bit */
} enet_ll_enh_desc_tx_status_t;

/** @brief RX descriptor configuration */
typedef struct {
    uint32_t buffer1;      /**< Buffer 1 address */
    uint16_t rbs1;         /**< Buffer 1 capacity (13 bits, max 8191 bytes): the
                                maximum the DMA writes into the buffer. Size it for
                                the frame plus the FCS: RDES0.FL includes the FCS
                                when ACS/CST are reset (the default) */
    uint32_t buffer2;      /**< Buffer 2 address (ring mode; RDES3 = buffer 2) */
    uint16_t rbs2;         /**< Buffer 2 capacity (13 bits, max 8191 bytes); same
                                rule as rbs1 */
    uint32_t next_desc;    /**< Next descriptor address (chain mode; RDES3 = next descriptor) */
    bool rch;              /**< Second Address Chained: true = chain mode, false = ring mode */
    bool rer;              /**< Receive End of Ring: marks the last descriptor of a ring */
    bool dic;              /**< Disable Interrupt on Completion */
} enet_ll_enh_desc_rx_cfg_t;

/** @brief RX descriptor status (decoded from RDES0) */
typedef struct {
    bool own;                             /**< Own bit (false = owned by the host) */
    bool afm;                             /**< Destination Address Filter Fail */
    uint16_t fl;                          /**< Frame Length (see note in enet_ll_enh_desc_rx_get_fl) */
    bool es;                              /**< Error Summary */
    bool de;                              /**< Descriptor Error */
    bool saf;                             /**< Source Address Filter Fail */
    bool le;                              /**< Length Error */
    bool oe;                              /**< Overflow Error */
    bool vlan;                            /**< VLAN Tag */
    bool fs;                              /**< First Descriptor */
    bool ls;                              /**< Last Descriptor */
    bool ts_ip_gf;                        /**< Timestamp Available / IP Checksum Err / Giant Frame */
    bool lc;                              /**< Late Collision */
    bool ft;                              /**< Frame Type */
    bool rwt;                             /**< Receive Watchdog Timeout */
    bool re;                              /**< Receive Error */
    bool dbe;                             /**< Dribble Bit Error */
    bool ce;                              /**< CRC Error */
    bool ex_sta_rx_addr;                  /**< Extended Status Available */
} enet_ll_enh_desc_rx_status_t;

/** @brief RX IP payload type (RDES4[2:0]) */
typedef enum {
    ENET_LL_ENH_DESC_RX_IP_PAYLOAD_UNKNOWN = 0,   /**< Unknown, or the payload was not processed */
    ENET_LL_ENH_DESC_RX_IP_PAYLOAD_UDP = 1,       /**< UDP */
    ENET_LL_ENH_DESC_RX_IP_PAYLOAD_TCP = 2,       /**< TCP */
    ENET_LL_ENH_DESC_RX_IP_PAYLOAD_ICMP = 3       /**< ICMP */
} enet_ll_enh_desc_rx_ip_payload_type_t;

/** @brief RX PTP message type (RDES4[11:8]) */
typedef enum {
    ENET_LL_ENH_DESC_RX_MSG_NONE = 0,             /**< No PTP message received */
    ENET_LL_ENH_DESC_RX_MSG_SYNC = 1,             /**< SYNC (all clock types) */
    ENET_LL_ENH_DESC_RX_MSG_FOLLOW_UP = 2,        /**< Follow_Up (all clock types) */
    ENET_LL_ENH_DESC_RX_MSG_DELAY_REQ = 3,        /**< Delay_Req (all clock types) */
    ENET_LL_ENH_DESC_RX_MSG_DELAY_RESP = 4,       /**< Delay_Resp (all clock types) */
    ENET_LL_ENH_DESC_RX_MSG_PDELAY_REQ = 5,       /**< Pdelay_Req (peer-to-peer transparent clock) */
    ENET_LL_ENH_DESC_RX_MSG_PDELAY_RESP = 6,      /**< Pdelay_Resp (peer-to-peer transparent clock) */
    ENET_LL_ENH_DESC_RX_MSG_PDELAY_RESP_FOLLOW_UP = 7, /**< Pdelay_Resp_Follow_Up (peer-to-peer transparent clock) */
    ENET_LL_ENH_DESC_RX_MSG_ANNOUNCE = 8,         /**< Announce */
    ENET_LL_ENH_DESC_RX_MSG_MANAGEMENT = 9,       /**< Management */
    ENET_LL_ENH_DESC_RX_MSG_SIGNALING = 10,       /**< Signaling */
    ENET_LL_ENH_DESC_RX_MSG_RESERVED = 15         /**< PTP packet with reserved message type */
} enet_ll_enh_desc_rx_msg_type_t;

/** @brief RX descriptor extended status (decoded from RDES4, IPC/PTP) */
typedef struct {
    enet_ll_enh_desc_rx_ip_payload_type_t ip_payload_type; /**< IP payload type [2:0] */
    bool ip_header_err;                   /**< IP header checksum/version error */
    bool ip_payload_err;                  /**< IP payload (TCP/UDP/ICMP) checksum error */
    bool ip_chksum_bypassed;              /**< Checksum engine bypassed */
    bool ipv4_pkt_received;               /**< IPv4 packet received */
    bool ipv6_pkt_received;               /**< IPv6 packet received */
    enet_ll_enh_desc_rx_msg_type_t msg_type; /**< PTP message type [11:8] */
    bool ptp_frame_type;                  /**< PTP frame type */
    bool ptp_version;                     /**< PTP version */
    bool ts_dp;                           /**< Timestamp Dropped */
    bool l3_fm;                           /**< Layer 3 filter match */
    bool l4_fm;                           /**< Layer 4 filter match */
    uint8_t l3_l4_fnl;                    /**< L3/L4 filter number matched [27:26] */
} enet_ll_enh_desc_rx_exstatus_t;
/**
 * @brief Get default TX descriptor configuration
 *
 * @param[out] cfg Pointer to the TX descriptor configuration to be filled
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_enh_desc_tx_get_defconfig(enet_ll_enh_desc_tx_cfg_t *cfg);

/**
 * @brief Fill a TX descriptor from the configuration
 *
 * Programs the control bits, buffer addresses and buffer sizes. OWN is NOT set
 * here; it must be set with enet_ll_enh_desc_tx_set_owner() after the transmit
 * buffer data is written, then the DMA is kicked with enet_ll_dma_tx_poll().
 *
 * @param[in] desc Pointer to the descriptor
 * @param[in] cfg  Pointer to the TX descriptor configuration
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_enh_desc_tx_prepare(enet_ll_enh_desc_t *desc, const enet_ll_enh_desc_tx_cfg_t *cfg);


/**
 * @brief Set the TX descriptor OWN bit
 *
 * @param[in] desc  Pointer to the descriptor
 * @param[in] owner true to hand the descriptor to the DMA
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_enh_desc_tx_set_owner(enet_ll_enh_desc_t *desc, bool owner)
{
    if (owner) {
        __asm volatile("fence w, w" ::: "memory");
        desc->desc0 |= ENET_LL_ENH_DESC_TX_OWN;
    } else {
        desc->desc0 &= ~ENET_LL_ENH_DESC_TX_OWN;
    }
}


/**
 * @brief Get the TX descriptor OWN bit
 *
 * @param[in] desc Pointer to the descriptor
 * @return true if the DMA owns the descriptor
 */
ATTR_ALWAYS_INLINE
static inline bool enet_ll_enh_desc_tx_get_owner(enet_ll_enh_desc_t *desc)
{
    return (desc->desc0 & ENET_LL_ENH_DESC_TX_OWN) != 0;
}


/**
 * @brief Set TX buffer 1 address and size
 *
 * @param[in] desc Pointer to the descriptor
 * @param[in] addr Buffer 1 address
 * @param[in] size Buffer 1 size (13 bits, max 8191 bytes); excludes the FCS when
 *                 the MAC appends it (DC=0, the default)
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_enh_desc_tx_set_buffer1(enet_ll_enh_desc_t *desc, uint32_t addr, uint16_t size)
{
    desc->desc2 = addr;
    desc->desc1 = (desc->desc1 & ~ENET_LL_ENH_DESC_TX_TBS1) | ((uint32_t)size & ENET_LL_ENH_DESC_TX_TBS1);
}


/**
 * @brief Set TX buffer 2 address and size (ring mode)
 *
 * @param[in] desc Pointer to the descriptor
 * @param[in] addr Buffer 2 address
 * @param[in] size Buffer 2 size (13 bits, max 8191 bytes); excludes the FCS when
 *                 the MAC appends it (DC=0, the default)
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_enh_desc_tx_set_buffer2(enet_ll_enh_desc_t *desc, uint32_t addr, uint16_t size)
{
    desc->desc3 = addr;
    desc->desc1 = (desc->desc1 & ~ENET_LL_ENH_DESC_TX_TBS2) | (((uint32_t)size << 16) & ENET_LL_ENH_DESC_TX_TBS2);
}


/**
 * @brief Get TX buffer 1 address
 *
 * @param[in] desc Pointer to the descriptor
 * @return Buffer 1 address
 */
ATTR_ALWAYS_INLINE
static inline uint32_t enet_ll_enh_desc_tx_get_buffer1_addr(enet_ll_enh_desc_t *desc)
{
    return desc->desc2;
}


/**
 * @brief Get TX buffer 1 size
 *
 * @param[in] desc Pointer to the descriptor
 * @return Buffer 1 size
 */
ATTR_ALWAYS_INLINE
static inline uint16_t enet_ll_enh_desc_tx_get_buffer1_size(enet_ll_enh_desc_t *desc)
{
    return (uint16_t)(desc->desc1 & ENET_LL_ENH_DESC_TX_TBS1);
}


/**
 * @brief Get TX buffer 2 address
 *
 * @param[in] desc Pointer to the descriptor
 * @return Buffer 2 address
 */
ATTR_ALWAYS_INLINE
static inline uint32_t enet_ll_enh_desc_tx_get_buffer2_addr(enet_ll_enh_desc_t *desc)
{
    return desc->desc3;
}


/**
 * @brief Get TX buffer 2 size
 *
 * @param[in] desc Pointer to the descriptor
 * @return Buffer 2 size
 */
ATTR_ALWAYS_INLINE
static inline uint16_t enet_ll_enh_desc_tx_get_buffer2_size(enet_ll_enh_desc_t *desc)
{
    return (uint16_t)((desc->desc1 & ENET_LL_ENH_DESC_TX_TBS2) >> 16);
}


/**
 * @brief Set the TX first-segment bit
 *
 * @param[in] desc   Pointer to the descriptor
 * @param[in] enable true if this descriptor holds the first buffer of the frame
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_enh_desc_tx_set_first_segment(enet_ll_enh_desc_t *desc, bool enable)
{
    if (enable) {
        desc->desc0 |= ENET_LL_ENH_DESC_TX_FS;
    } else {
        desc->desc0 &= ~ENET_LL_ENH_DESC_TX_FS;
    }
}


/**
 * @brief Get the TX first-segment bit
 *
 * @param[in] desc Pointer to the descriptor
 * @return true if this descriptor holds the first buffer of the frame
 */
ATTR_ALWAYS_INLINE
static inline bool enet_ll_enh_desc_tx_get_first_segment(enet_ll_enh_desc_t *desc)
{
    return (desc->desc0 & ENET_LL_ENH_DESC_TX_FS) != 0;
}


/**
 * @brief Set the TX last-segment bit
 *
 * @param[in] desc   Pointer to the descriptor
 * @param[in] enable true if this descriptor holds the last buffer of the frame
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_enh_desc_tx_set_last_segment(enet_ll_enh_desc_t *desc, bool enable)
{
    if (enable) {
        desc->desc0 |= ENET_LL_ENH_DESC_TX_LS;
    } else {
        desc->desc0 &= ~ENET_LL_ENH_DESC_TX_LS;
    }
}


/**
 * @brief Get the TX last-segment bit
 *
 * @param[in] desc Pointer to the descriptor
 * @return true if this descriptor holds the last buffer of the frame
 */
ATTR_ALWAYS_INLINE
static inline bool enet_ll_enh_desc_tx_get_last_segment(enet_ll_enh_desc_t *desc)
{
    return (desc->desc0 & ENET_LL_ENH_DESC_TX_LS) != 0;
}


/**
 * @brief Set the TX interrupt-on-completion bit
 *
 * @param[in] desc   Pointer to the descriptor
 * @param[in] enable true to assert the transmit interrupt when this frame completes
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_enh_desc_tx_set_interrupt_on_completion(enet_ll_enh_desc_t *desc, bool enable)
{
    if (enable) {
        desc->desc0 |= ENET_LL_ENH_DESC_TX_IC;
    } else {
        desc->desc0 &= ~ENET_LL_ENH_DESC_TX_IC;
    }
}


/**
 * @brief Get the TX interrupt-on-completion bit
 *
 * @param[in] desc Pointer to the descriptor
 * @return true if the transmit interrupt is asserted on completion
 */
ATTR_ALWAYS_INLINE
static inline bool enet_ll_enh_desc_tx_get_interrupt_on_completion(enet_ll_enh_desc_t *desc)
{
    return (desc->desc0 & ENET_LL_ENH_DESC_TX_IC) != 0;
}


/**
 * @brief Set the TX checksum insertion control
 *
 * @param[in] desc Pointer to the descriptor
 * @param[in] cic  Checksum insertion control value
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_enh_desc_tx_set_checksum_insertion(enet_ll_enh_desc_t *desc, enet_ll_enh_desc_tx_cic_t cic)
{
    desc->desc0 = (desc->desc0 & ~ENET_LL_ENH_DESC_TX_CIC) | ((uint32_t)cic << 22);
}


/**
 * @brief Set the TX VLAN insertion control
 *
 * @param[in] desc Pointer to the descriptor
 * @param[in] vlic VLAN insertion control value
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_enh_desc_tx_set_vlan_insertion(enet_ll_enh_desc_t *desc, enet_ll_enh_desc_tx_vlic_t vlic)
{
    desc->desc0 = (desc->desc0 & ~ENET_LL_ENH_DESC_TX_VLIC) | ((uint32_t)vlic << 18);
}


/**
 * @brief Set the TX source address insertion/replacement control
 *
 * @param[in] desc Pointer to the descriptor
 * @param[in] saic Source address insertion/replacement control value
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_enh_desc_tx_set_sa_insertion(enet_ll_enh_desc_t *desc, enet_ll_enh_desc_tx_saic_t saic)
{
    desc->desc1 = (desc->desc1 & ~ENET_LL_ENH_DESC_TX_SAIC) | ((uint32_t)saic << 29);
}


/**
 * @brief Set the TX disable-CRC bit
 *
 * @param[in] desc   Pointer to the descriptor
 * @param[in] enable true if the software provides the FCS
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_enh_desc_tx_set_disable_crc(enet_ll_enh_desc_t *desc, bool enable)
{
    if (enable) {
        desc->desc0 |= ENET_LL_ENH_DESC_TX_DC;
    } else {
        desc->desc0 &= ~ENET_LL_ENH_DESC_TX_DC;
    }
}

/**
 * @brief Get the TX disable-CRC bit
 *
 * @param[in] desc Pointer to the descriptor
 * @return true if the software provides the FCS
 */
ATTR_ALWAYS_INLINE
static inline bool enet_ll_enh_desc_tx_get_disable_crc(enet_ll_enh_desc_t *desc)
{
    return (desc->desc0 & ENET_LL_ENH_DESC_TX_DC) != 0;
}

/**
 * @brief Set the TX CRC-replacement bit
 *
 * @note CRC replacement takes effect only when the disable-CRC bit is also set
 *       (enet_ll_enh_desc_tx_set_disable_crc()). The FCS bytes must be present
 *       in the transmit buffer.
 *
 * @param[in] desc   Pointer to the descriptor
 * @param[in] enable true to replace the frame FCS with the MAC-computed CRC
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_enh_desc_tx_set_crc_replacement(enet_ll_enh_desc_t *desc, bool enable)
{
    if (enable) {
        desc->desc0 |= ENET_LL_ENH_DESC_TX_CRCR;
    } else {
        desc->desc0 &= ~ENET_LL_ENH_DESC_TX_CRCR;
    }
}

/**
 * @brief Get the TX CRC-replacement bit
 *
 * @param[in] desc Pointer to the descriptor
 * @return true if the frame FCS is replaced with the MAC-computed CRC
 */
ATTR_ALWAYS_INLINE
static inline bool enet_ll_enh_desc_tx_get_crc_replacement(enet_ll_enh_desc_t *desc)
{
    return (desc->desc0 & ENET_LL_ENH_DESC_TX_CRCR) != 0;
}

/**
 * @brief Enable or disable the per-frame TX timestamp (TTSE)
 *
 * @note The MAC timestamping must be enabled first with
 *       enet_ll_ptp_enable(), otherwise no timestamp is captured.
 *
 * @param[in] desc   Pointer to the descriptor
 * @param[in] enable true to capture the timestamp for this frame
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_enh_desc_tx_set_timestamp_enable(enet_ll_enh_desc_t *desc, bool enable)
{
    if (enable) {
        desc->desc0 |= ENET_LL_ENH_DESC_TX_TTSE;
    } else {
        desc->desc0 &= ~ENET_LL_ENH_DESC_TX_TTSE;
    }
}


/**
 * @brief Get the per-frame TX timestamp enable bit (TTSE)
 *
 * @param[in] desc Pointer to the descriptor
 * @return true if a timestamp will be captured for this frame
 */
ATTR_ALWAYS_INLINE
static inline bool enet_ll_enh_desc_tx_get_timestamp_enable(enet_ll_enh_desc_t *desc)
{
    return (desc->desc0 & ENET_LL_ENH_DESC_TX_TTSE) != 0;
}


/**
 * @brief Get the transmit timestamp (TDES6/TDES7)
 *
 * Maps the descriptor words into a @ref enet_ll_ptp_time_t so callers never deal with the
 * raw word order: sec comes from TDES7 (ttsh), nsec from TDES6 (ttsl).
 *
 * @note The value is only meaningful when the timestamp status bit (TTSS, TDES0 bit 17) is
 *       set, and TTSS/TDES6/TDES7 are only written on the last segment (LS) descriptor.
 *       Gate the read with enet_ll_enh_desc_tx_get_timestamp_status().
 *
 * @param[in]  desc Pointer to the descriptor
 * @param[out] ts   Pointer to the timestamp; sec = TDES7, nsec = TDES6
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_enh_desc_tx_get_timestamp(enet_ll_enh_desc_t *desc, enet_ll_ptp_time_t *ts)
{
    ts->nsec = desc->desc6;
    ts->sec = desc->desc7;
}


/**
 * @brief Get the transmit timestamp status (TTSS, TDES0 bit 17)
 *
 * The DMA sets TTSS when the frame has been transmitted and the timestamp has been written
 * to TDES6/TDES7, so this is the "timestamp ready" test for a transmit descriptor that has
 * been handed back by the DMA. The DMA writes back the descriptor status word as a whole on
 * every frame, so TTSS always reflects the frame this descriptor currently carries - no
 * software clearing is needed before the descriptor is reused.
 *
 * @note TTSS is only written on the last segment (LS) descriptor. In the integration layer
 *       only LS descriptors hold a pbuf, so the read is naturally gated to LS.
 *
 * @param[in] desc Pointer to the descriptor
 * @return true if the timestamp was captured for this frame
 */
ATTR_ALWAYS_INLINE
static inline bool enet_ll_enh_desc_tx_get_timestamp_status(enet_ll_enh_desc_t *desc)
{
    return (desc->desc0 & ENET_LL_ENH_DESC_TX_TTSS) != 0;
}


/**
 * @brief Get the TX error summary bit
 *
 * @param[in] desc Pointer to the descriptor
 * @return true if any transmission error occurred
 */
ATTR_ALWAYS_INLINE
static inline bool enet_ll_enh_desc_tx_get_error_summary(enet_ll_enh_desc_t *desc)
{
    return (desc->desc0 & ENET_LL_ENH_DESC_TX_ES) != 0;
}


/**
 * @brief Get the TX VLAN frame bit
 *
 * @param[in] desc Pointer to the descriptor
 * @return true if the transmitted frame was VLAN-tagged
 */
ATTR_ALWAYS_INLINE
static inline bool enet_ll_enh_desc_tx_get_vlan_frame(enet_ll_enh_desc_t *desc)
{
    return (desc->desc0 & ENET_LL_ENH_DESC_TX_VF) != 0;
}


/**
 * @brief Decode all TX status bits into a status structure
 *
 * @param[in]  desc   Pointer to the descriptor
 * @param[out] status Pointer to the status structure to be filled
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_enh_desc_tx_get_all_status(enet_ll_enh_desc_t *desc, enet_ll_enh_desc_tx_status_t *status)
{
    uint32_t w0 = desc->desc0;

    status->ttss = (w0 & ENET_LL_ENH_DESC_TX_TTSS) != 0;
    status->ihe  = (w0 & ENET_LL_ENH_DESC_TX_IHE) != 0;
    status->es   = (w0 & ENET_LL_ENH_DESC_TX_ES) != 0;
    status->jt   = (w0 & ENET_LL_ENH_DESC_TX_JT) != 0;
    status->ff   = (w0 & ENET_LL_ENH_DESC_TX_FF) != 0;
    status->ipe  = (w0 & ENET_LL_ENH_DESC_TX_IPE) != 0;
    status->loc  = (w0 & ENET_LL_ENH_DESC_TX_LOC) != 0;
    status->nc   = (w0 & ENET_LL_ENH_DESC_TX_NC) != 0;
    status->lc   = (w0 & ENET_LL_ENH_DESC_TX_LC) != 0;
    status->ec   = (w0 & ENET_LL_ENH_DESC_TX_EC) != 0;
    status->vf   = (w0 & ENET_LL_ENH_DESC_TX_VF) != 0;
    status->cc   = (uint8_t)((w0 & ENET_LL_ENH_DESC_TX_CC) >> 3);
    status->ed   = (w0 & ENET_LL_ENH_DESC_TX_ED) != 0;
    status->uf   = (w0 & ENET_LL_ENH_DESC_TX_UF) != 0;
    status->db   = (w0 & ENET_LL_ENH_DESC_TX_DB) != 0;
}


/**
 * @brief Get default RX descriptor configuration
 *
 * @param[out] cfg Pointer to the RX descriptor configuration to be filled
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_enh_desc_rx_get_defconfig(enet_ll_enh_desc_rx_cfg_t *cfg);

/**
 * @brief Fill an RX descriptor from the configuration
 *
 * Programs the buffer addresses and buffer capacities. OWN is NOT set here;
 * it must be set with enet_ll_enh_desc_rx_set_owner() to give the descriptor
 * to the DMA.
 *
 * @param[in] desc Pointer to the descriptor
 * @param[in] cfg  Pointer to the RX descriptor configuration
 * @return status_success or status_invalid_argument
 */
hpm_stat_t enet_ll_enh_desc_rx_prepare(enet_ll_enh_desc_t *desc, const enet_ll_enh_desc_rx_cfg_t *cfg);


/**
 * @brief Set the RX descriptor OWN bit
 *
 * @param[in] desc  Pointer to the descriptor
 * @param[in] owner true to hand the descriptor to the DMA
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_enh_desc_rx_set_owner(enet_ll_enh_desc_t *desc, bool owner)
{
    if (owner) {
        __asm volatile("fence w, w" ::: "memory");
        desc->desc0 |= ENET_LL_ENH_DESC_RX_OWN;
    } else {
        desc->desc0 &= ~ENET_LL_ENH_DESC_RX_OWN;
    }
}


/**
 * @brief Get the RX descriptor OWN bit
 *
 * @param[in] desc Pointer to the descriptor
 * @return true if the DMA owns the descriptor
 */
ATTR_ALWAYS_INLINE
static inline bool enet_ll_enh_desc_rx_get_owner(enet_ll_enh_desc_t *desc)
{
    return (desc->desc0 & ENET_LL_ENH_DESC_RX_OWN) != 0;
}


/**
 * @brief Set RX buffer 1 address and capacity
 *
 * @param[in] desc Pointer to the descriptor
 * @param[in] addr Buffer 1 address
 * @param[in] size Buffer 1 capacity (13 bits, max 8191 bytes); size it for the
 *                 frame plus the FCS (FL includes the FCS when ACS/CST are reset)
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_enh_desc_rx_set_buffer1(enet_ll_enh_desc_t *desc, uint32_t addr, uint16_t size)
{
    desc->desc2 = addr;
    desc->desc1 = (desc->desc1 & ~ENET_LL_ENH_DESC_RX_RBS1) | ((uint32_t)size & ENET_LL_ENH_DESC_RX_RBS1);
}


/**
 * @brief Set RX buffer 2 address and capacity (ring mode)
 *
 * @param[in] desc Pointer to the descriptor
 * @param[in] addr Buffer 2 address
 * @param[in] size Buffer 2 capacity (13 bits, max 8191 bytes); size it for the
 *                 frame plus the FCS (FL includes the FCS when ACS/CST are reset)
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_enh_desc_rx_set_buffer2(enet_ll_enh_desc_t *desc, uint32_t addr, uint16_t size)
{
    desc->desc3 = addr;
    desc->desc1 = (desc->desc1 & ~ENET_LL_ENH_DESC_RX_RBS2) | (((uint32_t)size << 16) & ENET_LL_ENH_DESC_RX_RBS2);
}


/**
 * @brief Get RX buffer 1 address
 *
 * @param[in] desc Pointer to the descriptor
 * @return Buffer 1 address
 */
ATTR_ALWAYS_INLINE
static inline uint32_t enet_ll_enh_desc_rx_get_buffer1_addr(enet_ll_enh_desc_t *desc)
{
    return desc->desc2;
}


/**
 * @brief Get RX buffer 1 capacity
 *
 * @param[in] desc Pointer to the descriptor
 * @return Buffer 1 capacity
 */
ATTR_ALWAYS_INLINE
static inline uint16_t enet_ll_enh_desc_rx_get_buffer1_size(enet_ll_enh_desc_t *desc)
{
    return (uint16_t)(desc->desc1 & ENET_LL_ENH_DESC_RX_RBS1);
}


/**
 * @brief Get RX buffer 2 address
 *
 * @param[in] desc Pointer to the descriptor
 * @return Buffer 2 address
 */
ATTR_ALWAYS_INLINE
static inline uint32_t enet_ll_enh_desc_rx_get_buffer2_addr(enet_ll_enh_desc_t *desc)
{
    return desc->desc3;
}


/**
 * @brief Get RX buffer 2 capacity
 *
 * @param[in] desc Pointer to the descriptor
 * @return Buffer 2 capacity
 */
ATTR_ALWAYS_INLINE
static inline uint16_t enet_ll_enh_desc_rx_get_buffer2_size(enet_ll_enh_desc_t *desc)
{
    return (uint16_t)((desc->desc1 & ENET_LL_ENH_DESC_RX_RBS2) >> 16);
}


/**
 * @brief Set the RX disable-interrupt-on-completion bit
 *
 * @param[in] desc    Pointer to the descriptor
 * @param[in] disable true to suppress the receive interrupt for this frame
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_enh_desc_rx_set_disable_interrupt(enet_ll_enh_desc_t *desc, bool disable)
{
    if (disable) {
        desc->desc1 |= ENET_LL_ENH_DESC_RX_DIC;
    } else {
        desc->desc1 &= ~ENET_LL_ENH_DESC_RX_DIC;
    }
}


/**
 * @brief Get the RX disable-interrupt-on-completion bit
 *
 * @param[in] desc Pointer to the descriptor
 * @return true if the receive interrupt is suppressed for this frame
 */
ATTR_ALWAYS_INLINE
static inline bool enet_ll_enh_desc_rx_get_disable_interrupt(enet_ll_enh_desc_t *desc)
{
    return (desc->desc1 & ENET_LL_ENH_DESC_RX_DIC) != 0;
}



/**
 * @brief Get the receive timestamp (RDES6/RDES7)
 *
 * Maps the descriptor words into a @ref enet_ll_ptp_time_t so callers never deal with the
 * raw word order: sec comes from RDES7 (rtsh), nsec from RDES6 (rtsl).
 *
 * @note The value is only meaningful when the timestamp status bit (RDES0 bit 7) is set on
 *       the last segment (LS) descriptor and the timestamp was not dropped (RDES4 ts_dp).
 *       Gate the read with enet_ll_enh_desc_rx_get_timestamp_status() and the RDES4
 *       exstatus ts_dp check.
 *
 * @param[in]  desc Pointer to the descriptor
 * @param[out] ts   Pointer to the timestamp; sec = RDES7, nsec = RDES6
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_enh_desc_rx_get_timestamp(enet_ll_enh_desc_t *desc, enet_ll_ptp_time_t *ts)
{
    ts->nsec = desc->desc6;
    ts->sec = desc->desc7;
}

/**
 * @brief Get the receive timestamp status (RDES0 bit 7)
 *
 * With the advanced timestamp feature the bit always means "Timestamp Available", and it is valid
 * on a last-segment descriptor only (RDES0 bit 8). The other two meanings the manual gives it, IP
 * checksum error and giant frame, belong to cores configured without that feature. Check it before
 * reading RDES6/RDES7: when the timestamp was captured but dropped (RDES4 timestamp dropped) the
 * descriptor carries no valid time.
 *
 * @param[in] desc Pointer to the descriptor
 * @return true if the receive timestamp is valid for this frame
 */
ATTR_ALWAYS_INLINE
static inline bool enet_ll_enh_desc_rx_get_timestamp_status(enet_ll_enh_desc_t *desc)
{
    return (desc->desc0 & ENET_LL_ENH_DESC_RX_TS_IP_GF) != 0;
}


/**
 * @brief Get the RX error summary bit
 *
 * @param[in] desc Pointer to the descriptor
 * @return true if any reception error occurred
 */
ATTR_ALWAYS_INLINE
static inline bool enet_ll_enh_desc_rx_get_error_summary(enet_ll_enh_desc_t *desc)
{
    return (desc->desc0 & ENET_LL_ENH_DESC_RX_ES) != 0;
}


/**
 * @brief Get the RX last-descriptor bit
 *
 * @param[in] desc Pointer to the descriptor
 * @return true if this descriptor holds the last buffer of the frame
 */
ATTR_ALWAYS_INLINE
static inline bool enet_ll_enh_desc_rx_get_last(enet_ll_enh_desc_t *desc)
{
    return (desc->desc0 & ENET_LL_ENH_DESC_RX_LS) != 0;
}


/**
 * @brief Get the RX first-descriptor bit
 *
 * @param[in] desc Pointer to the descriptor
 * @return true if this descriptor holds the first buffer of the frame
 */
ATTR_ALWAYS_INLINE
static inline bool enet_ll_enh_desc_rx_get_first(enet_ll_enh_desc_t *desc)
{
    return (desc->desc0 & ENET_LL_ENH_DESC_RX_FS) != 0;
}


/**
 * @brief Get the received frame length (RDES0.FL)
 *
 * @note Whether FL includes the FCS depends on the MAC FCS stripping settings
 *       (ACS/CST): with both reset (the default), FL includes the 4 FCS bytes
 *       and the caller must subtract 4 to get the frame length.
 *
 * @param[in] desc Pointer to the descriptor
 * @return The frame length reported by the DMA
 */
ATTR_ALWAYS_INLINE
static inline uint16_t enet_ll_enh_desc_rx_get_frame_len(enet_ll_enh_desc_t *desc)
{
    return (uint16_t)((desc->desc0 & ENET_LL_ENH_DESC_RX_FL) >> 16);
}


/**
 * @brief Decode all RX status bits into a status structure
 *
 * @param[in]  desc   Pointer to the descriptor
 * @param[out] status Pointer to the status structure to be filled
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_enh_desc_rx_get_all_status(enet_ll_enh_desc_t *desc, enet_ll_enh_desc_rx_status_t *status)
{
    uint32_t w0 = desc->desc0;

    status->own            = (w0 & ENET_LL_ENH_DESC_RX_OWN) != 0;
    status->afm            = (w0 & ENET_LL_ENH_DESC_RX_AFM) != 0;
    status->fl             = (uint16_t)((w0 & ENET_LL_ENH_DESC_RX_FL) >> 16);
    status->es             = (w0 & ENET_LL_ENH_DESC_RX_ES) != 0;
    status->de             = (w0 & ENET_LL_ENH_DESC_RX_DE) != 0;
    status->saf            = (w0 & ENET_LL_ENH_DESC_RX_SAF) != 0;
    status->le             = (w0 & ENET_LL_ENH_DESC_RX_LE) != 0;
    status->oe             = (w0 & ENET_LL_ENH_DESC_RX_OE) != 0;
    status->vlan           = (w0 & ENET_LL_ENH_DESC_RX_VLAN) != 0;
    status->fs             = (w0 & ENET_LL_ENH_DESC_RX_FS) != 0;
    status->ls             = (w0 & ENET_LL_ENH_DESC_RX_LS) != 0;
    status->ts_ip_gf       = (w0 & ENET_LL_ENH_DESC_RX_TS_IP_GF) != 0;
    status->lc             = (w0 & ENET_LL_ENH_DESC_RX_LC) != 0;
    status->ft             = (w0 & ENET_LL_ENH_DESC_RX_FT) != 0;
    status->rwt            = (w0 & ENET_LL_ENH_DESC_RX_RWT) != 0;
    status->re             = (w0 & ENET_LL_ENH_DESC_RX_RE) != 0;
    status->dbe            = (w0 & ENET_LL_ENH_DESC_RX_DBE) != 0;
    status->ce             = (w0 & ENET_LL_ENH_DESC_RX_CE) != 0;
    status->ex_sta_rx_addr = (w0 & ENET_LL_ENH_DESC_RX_EX_STA) != 0;
}


/**
 * @brief Decode the RX extended status (RDES4) into a structure
 *
 * Only valid when the extended status available bit (RDES0 bit 0) is set and
 * the last-descriptor bit (RDES0 bit 8) is set.
 *
 * @param[in]  desc     Pointer to the descriptor
 * @param[out] exstatus Pointer to the extended status structure to be filled
 */
ATTR_ALWAYS_INLINE
static inline void enet_ll_enh_desc_rx_get_exstatus(enet_ll_enh_desc_t *desc, enet_ll_enh_desc_rx_exstatus_t *exstatus)
{
    uint32_t w4 = desc->desc4;

    exstatus->ip_payload_type    = (enet_ll_enh_desc_rx_ip_payload_type_t)(w4 & ENET_LL_ENH_DESC_RX_IP_PLD_TYPE);
    exstatus->ip_header_err      = (w4 & ENET_LL_ENH_DESC_RX_IP_HDR_ERR) != 0;
    exstatus->ip_payload_err     = (w4 & ENET_LL_ENH_DESC_RX_IP_PLD_ERR) != 0;
    exstatus->ip_chksum_bypassed = (w4 & ENET_LL_ENH_DESC_RX_IP_CKS_BP) != 0;
    exstatus->ipv4_pkt_received  = (w4 & ENET_LL_ENH_DESC_RX_IPV4) != 0;
    exstatus->ipv6_pkt_received  = (w4 & ENET_LL_ENH_DESC_RX_IPV6) != 0;
    exstatus->msg_type           = (enet_ll_enh_desc_rx_msg_type_t)((w4 & ENET_LL_ENH_DESC_RX_MSG_TYPE) >> 8);
    exstatus->ptp_frame_type     = (w4 & ENET_LL_ENH_DESC_RX_PTP_FT) != 0;
    exstatus->ptp_version        = (w4 & ENET_LL_ENH_DESC_RX_PTP_VER) != 0;
    exstatus->ts_dp              = (w4 & ENET_LL_ENH_DESC_RX_TS_DP) != 0;
    exstatus->l3_fm              = (w4 & ENET_LL_ENH_DESC_RX_L3_FM) != 0;
    exstatus->l4_fm              = (w4 & ENET_LL_ENH_DESC_RX_L4_FM) != 0;
    exstatus->l3_l4_fnl          = (uint8_t)((w4 & ENET_LL_ENH_DESC_RX_L3L4_FNL) >> 26);
}



/** @} */

#endif /* HPM_ENET_LL_DRV_H */
