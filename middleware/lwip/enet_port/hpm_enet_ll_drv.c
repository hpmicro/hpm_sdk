/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include "hpm_enet_ll_drv.h"

#ifndef ENET_LL_DMA_INIT_RETRY
#define ENET_LL_DMA_INIT_RETRY (10000000UL)  /**< retry count for SWR completion / Tx FIFO flush */
#endif

#ifndef ENET_LL_PTP_CLK_MIN_HZ
#define ENET_LL_PTP_CLK_MIN_HZ (5000000UL)   /**< reject clk_ptp_ref below this; the increment field
                                                  is what floors the helpers at 2e9/256 Hz */
#endif

#ifndef ENET_LL_PTP_CMD_RETRY
#define ENET_LL_PTP_CMD_RETRY (10000000UL)   /**< retry count for a timestamp command bit to clear */
#endif

/*---------------------------------------------------------------------
 * Internal helpers (definitions at the end of the file)
 *---------------------------------------------------------------------
 */

static hpm_stat_t enet_ll_dma_wait_axi_idle(ENET_Type *ptr);
static uint32_t enet_ll_crc32_le(const uint8_t *data, uint32_t len);
static uint32_t enet_ll_bitrev32(uint32_t val);
static hpm_stat_t enet_ll_ptp_wait_idle(ENET_Type *ptr, uint32_t mask);

/*---------------------------------------------------------------------
 * DMA API
 *---------------------------------------------------------------------
 */

hpm_stat_t enet_ll_dma_get_defconfig(ENET_Type *ptr, enet_ll_dma_config_t *cfg)
{
    (void) ptr;

    if (cfg == NULL) {
        return status_invalid_argument;
    }

    /* PBLx8 must stay off: the TX checksum offload engine can only insert
     * checksums for frames smaller than TXFIFO_SIZE - ((PBL+3)*DATAWIDTH/8).
     * With PBLx8 the effective burst is PBL*8 beats (~1KB at PBL=16), which
     * pins that limit near 1020 bytes and breaks the checksum for 1500-byte
     * frames. PBL=32 without PBLx8 keeps the burst at 256 bytes and lifts the
     * limit to 1768 (2048 - 280), well past 1518. */
    cfg->pblx8                = false;
    cfg->txpbl                = ENET_LL_DMA_PBL_32;
    cfg->rxpbl                = ENET_LL_DMA_PBL_SAME_AS_TX;
    cfg->fixed_burst          = false;                         /* undefined-length INCR bursts */
    cfg->aal                  = true;                          /* address-aligned beats */
    cfg->rx_mode              = ENET_LL_DMA_RX_MODE_SF;
    cfg->tx_mode              = ENET_LL_DMA_TX_MODE_SF;
    cfg->tx_osf               = true;                          /* with store-and-forward, OSF lets the DMA process the
                                                                  second frame before the first frame's status is read,
                                                                  improving Tx throughput */
    cfg->forward_error_frames = false;                         /* error frames are dropped in the MAC/FIFO */
    cfg->rx_riwt               = 0;                             /* RX interrupt watchdog disabled */

    return status_success;
}

hpm_stat_t enet_ll_dma_init(ENET_Type *ptr, const enet_ll_dma_config_t *cfg)
{
    uint32_t retry_cnt = ENET_LL_DMA_INIT_RETRY;
    uint32_t bus_mode;
    uint32_t op_mode;
    enet_ll_dma_pbl_t txpbl;
    enet_ll_dma_pbl_t rxpbl;

    if ((ptr == NULL) || (cfg == NULL)) {
        return status_invalid_argument;
    }

    /* Software reset: assert DMA_BUS_MODE[SWR], wait until it self-clears.
     * No register may be reprogrammed until SWR reads back zero. */
    ptr->DMA_BUS_MODE |= ENET_DMA_BUS_MODE_SWR_MASK;
    while (ENET_DMA_BUS_MODE_SWR_GET(ptr->DMA_BUS_MODE)) {
        if (--retry_cnt == 0U) {
            return status_timeout;
        }
    }

    /* txpbl must be a real burst length; SAME_AS_TX is only valid for rxpbl. */
    if (cfg->txpbl == ENET_LL_DMA_PBL_SAME_AS_TX) {
        return status_invalid_argument;
    }

    /* With PBLx8 enabled the effective burst length (PBL * 8) must stay within
     * the supported range; clamp 32 down to 16. */
    txpbl = cfg->txpbl;
    rxpbl = cfg->rxpbl;
    if (cfg->pblx8) {
        if (txpbl > ENET_LL_DMA_PBL_16) {
            txpbl = ENET_LL_DMA_PBL_16;
        }
        if ((rxpbl != ENET_LL_DMA_PBL_SAME_AS_TX) && (rxpbl > ENET_LL_DMA_PBL_16)) {
            rxpbl = ENET_LL_DMA_PBL_16;
        }
    }

    /* DMA_BUS_MODE: clear every managed field, then apply the configuration. */
    bus_mode = ptr->DMA_BUS_MODE;
    bus_mode &= ~(ENET_DMA_BUS_MODE_PBLX8_MASK | ENET_DMA_BUS_MODE_PBL_MASK |
                  ENET_DMA_BUS_MODE_USP_MASK   | ENET_DMA_BUS_MODE_RPBL_MASK |
                  ENET_DMA_BUS_MODE_FB_MASK    | ENET_DMA_BUS_MODE_AAL_MASK  |
                  ENET_DMA_BUS_MODE_ATDS_MASK);
    bus_mode |= ENET_DMA_BUS_MODE_PBL_SET(txpbl);
    if (rxpbl != ENET_LL_DMA_PBL_SAME_AS_TX) {
        /* USP set: PBL[13:8] is the Tx PBL, RPBL[22:17] is the Rx PBL. */
        bus_mode |= ENET_DMA_BUS_MODE_USP_MASK | ENET_DMA_BUS_MODE_RPBL_SET(rxpbl);
    }
    if (cfg->pblx8) {
        bus_mode |= ENET_DMA_BUS_MODE_PBLX8_MASK;
    }
    if (cfg->fixed_burst) {
        bus_mode |= ENET_DMA_BUS_MODE_FB_MASK;
    }
    if (cfg->aal) {
        bus_mode |= ENET_DMA_BUS_MODE_AAL_MASK;
    }

    /* Enhanced 32-byte descriptor: required by the advanced timestamp and IPC
     * full checksum offload features. */
    bus_mode |= ENET_DMA_BUS_MODE_ATDS_MASK;

    ptr->DMA_BUS_MODE = bus_mode;

    /* DMA_AXI_MODE: allow 4/8/16-beat bursts. With FB reset (undefined-length
     * bursts) the DMA may use any burst up to the maximum allowed; with FB set
     * the enabled lengths are the fixed bursts it is allowed to issue. */
    ptr->DMA_AXI_MODE |= ENET_DMA_AXI_MODE_BLEN4_MASK |
                         ENET_DMA_AXI_MODE_BLEN8_MASK |
                         ENET_DMA_AXI_MODE_BLEN16_MASK;

    /* Disable all DMA interrupts; re-enable the wanted ones with
     * enet_ll_dma_irq_enable(). (SWR already resets them, this is explicit.) */
    ptr->DMA_INTR_EN = 0U;

    /* DMA_OP_MODE: store-and-forward or cut-through threshold. The flow-control
     * bits (EFC/RFA/RFD) are left at their reset value. */
    op_mode = ptr->DMA_OP_MODE;
    op_mode &= ~(ENET_DMA_OP_MODE_RSF_MASK | ENET_DMA_OP_MODE_RTC_MASK |
                 ENET_DMA_OP_MODE_TSF_MASK | ENET_DMA_OP_MODE_TTC_MASK |
                 ENET_DMA_OP_MODE_OSF_MASK | ENET_DMA_OP_MODE_FEF_MASK);
    if (cfg->rx_mode == ENET_LL_DMA_RX_MODE_SF) {
        op_mode |= ENET_DMA_OP_MODE_RSF_MASK;
    } else {
        /* RTC threshold code: 00=64, 01=32, 10=96, 11=128. */
        if (cfg->rx_mode <= ENET_LL_DMA_RX_MODE_32) {
            op_mode |= ENET_DMA_OP_MODE_RTC_SET(1U);
        } else if (cfg->rx_mode <= ENET_LL_DMA_RX_MODE_64) {
            op_mode |= ENET_DMA_OP_MODE_RTC_SET(0U);
        } else if (cfg->rx_mode <= ENET_LL_DMA_RX_MODE_96) {
            op_mode |= ENET_DMA_OP_MODE_RTC_SET(2U);
        } else {
            op_mode |= ENET_DMA_OP_MODE_RTC_SET(3U);
        }
    }
    if (cfg->tx_mode == ENET_LL_DMA_TX_MODE_SF) {
        op_mode |= ENET_DMA_OP_MODE_TSF_MASK;
    } else {
        /* TTC threshold code: 000=64, 001=128, 010=192, 011=256, 101=32. */
        if (cfg->tx_mode <= ENET_LL_DMA_TX_MODE_32) {
            op_mode |= ENET_DMA_OP_MODE_TTC_SET(5U);
        } else if (cfg->tx_mode <= ENET_LL_DMA_TX_MODE_64) {
            op_mode |= ENET_DMA_OP_MODE_TTC_SET(0U);
        } else if (cfg->tx_mode <= ENET_LL_DMA_TX_MODE_128) {
            op_mode |= ENET_DMA_OP_MODE_TTC_SET(1U);
        } else if (cfg->tx_mode <= ENET_LL_DMA_TX_MODE_192) {
            op_mode |= ENET_DMA_OP_MODE_TTC_SET(2U);
        } else {
            op_mode |= ENET_DMA_OP_MODE_TTC_SET(3U);
        }
    }
    if (cfg->tx_osf) {
        op_mode |= ENET_DMA_OP_MODE_OSF_MASK;
    }
    if (cfg->forward_error_frames) {
        /* FEF: forward frames with error status to the software. */
        op_mode |= ENET_DMA_OP_MODE_FEF_MASK;
    }
    ptr->DMA_OP_MODE = op_mode;

    /* DMA Register 9 (RX Interrupt Watchdog): must follow the software reset
     * at the top of this function. A non-zero rx_riwt forces RI after
     * rx_riwt x 256 CSR clocks when received frames are gated by the
     * descriptor DIC bit; 0 leaves the watchdog disabled. */
    ptr->DMA_RX_INTR_WDOG = ENET_DMA_RX_INTR_WDOG_RIWT_SET(cfg->rx_riwt);

    return status_success;
}

hpm_stat_t enet_ll_dma_set_tx_desc_list_addr(ENET_Type *ptr, uint32_t addr)
{
    if (ptr == NULL) {
        return status_invalid_argument;
    }

    ptr->DMA_TX_DESC_LIST_ADDR = addr;
    return status_success;
}

hpm_stat_t enet_ll_dma_set_rx_desc_list_addr(ENET_Type *ptr, uint32_t addr)
{
    if (ptr == NULL) {
        return status_invalid_argument;
    }

    ptr->DMA_RX_DESC_LIST_ADDR = addr;
    return status_success;
}

hpm_stat_t enet_ll_dma_tx_enable(ENET_Type *ptr, bool enable)
{
    hpm_stat_t stat;

    if (ptr == NULL) {
        return status_invalid_argument;
    }

    if (enable) {
        /* If the engine is already running, the 0->1 transition of ST is a
         * no-op (it is effective only while the engine is stopped); return
         * immediately instead of waiting for the AXI bus, which stays busy
         * during traffic. */
        if (ENET_DMA_OP_MODE_ST_GET(ptr->DMA_OP_MODE)) {
            return status_success;
        }
        /* Starting from the stopped state: make sure no AXI transaction is
         * still pending before starting the engine. */
        stat = enet_ll_dma_wait_axi_idle(ptr);
        if (stat != status_success) {
            return stat;
        }
        ptr->DMA_OP_MODE |= ENET_DMA_OP_MODE_ST_MASK;
    } else {
        ptr->DMA_OP_MODE &= ~ENET_DMA_OP_MODE_ST_MASK;
    }

    return status_success;
}

hpm_stat_t enet_ll_dma_rx_enable(ENET_Type *ptr, bool enable)
{
    hpm_stat_t stat;

    if (ptr == NULL) {
        return status_invalid_argument;
    }

    if (enable) {
        /* Same as the Tx engine: a start on an already-running engine is a
         * no-op, so skip the AXI idle wait in that case. */
        if (ENET_DMA_OP_MODE_SR_GET(ptr->DMA_OP_MODE)) {
            return status_success;
        }
        stat = enet_ll_dma_wait_axi_idle(ptr);
        if (stat != status_success) {
            return stat;
        }
        ptr->DMA_OP_MODE |= ENET_DMA_OP_MODE_SR_MASK;
    } else {
        ptr->DMA_OP_MODE &= ~ENET_DMA_OP_MODE_SR_MASK;
    }

    return status_success;
}

hpm_stat_t enet_ll_dma_tx_flush(ENET_Type *ptr)
{
    uint32_t retry_cnt = ENET_LL_DMA_INIT_RETRY;

    if (ptr == NULL) {
        return status_invalid_argument;
    }

    /* Assert DMA_OP_MODE[FTF] to reset the Tx FIFO controller and discard all
     * pending Tx data. Precautions from the ENET manual:
     *  - The Operation Mode register must not be written until FTF self-clears
     *    (enforced by the polling loop below).
     *  - Data already accepted by the MAC transmitter is not flushed; it is
     *    still transmitted, resulting in an underflow and a runt frame. Flush
     *    only when no frame is being handed from the MTL to the MAC.
     *  - The flush completes only after the Tx FIFO is emptied and all pending
     *    transmit status words are accepted by the host.
     *  - The PHY transmit clock (clk_tx_i) must be active to complete the
     *    flush; without it the flush never finishes and this function times out. */
    ptr->DMA_OP_MODE |= ENET_DMA_OP_MODE_FTF_MASK;
    while (ENET_DMA_OP_MODE_FTF_GET(ptr->DMA_OP_MODE)) {
        if (--retry_cnt == 0U) {
            return status_timeout;
        }
    }

    return status_success;
}

/*---------------------------------------------------------------------
 * MAC API
 *---------------------------------------------------------------------
 */

hpm_stat_t enet_ll_mac_get_defconfig(ENET_Type *ptr, enet_ll_mac_config_t *cfg)
{
    (void) ptr;

    if (cfg == NULL) {
        return status_invalid_argument;
    }

    cfg->interface      = ENET_LL_MAC_IF_RGMII;
    cfg->ifg            = ENET_LL_MAC_IFG_96;
    cfg->max_frame      = ENET_LL_MAC_MAX_FRAME_NORMAL;
    cfg->sarc           = ENET_LL_MAC_SARC_REPLACE_MAC0;
    cfg->crc_strip_type = false;                            /* reset: MAC keeps the received FCS */
    cfg->pad_crc_strip  = false;                            /* reset: MAC keeps pad and FCS */
    cfg->fc_tx          = false;                            /* flow control off by default */
    cfg->fc_rx          = false;
    cfg->fc_pause_time  = 0;

    return status_success;
}

hpm_stat_t enet_ll_mac_init(ENET_Type *ptr, const enet_ll_mac_config_t *cfg)
{
    hpm_stat_t stat;
    uint32_t mac_cfg;
    uint32_t flow_ctrl;

    if ((ptr == NULL) || (cfg == NULL)) {
        return status_invalid_argument;
    }

    /* Select the line interface (HPM-specific control). */
    stat = enet_intf_selection(ptr, (uint8_t)cfg->interface);
    if (stat != status_success) {
        return stat;
    }

    /* Disable all MAC interrupts (the interrupt mask is write-1-to-disable). */
    ptr->INTR_MASK = 0xFFFFFFFFUL;

    /* Gate off the LPI interrupt at the SoC level: the MAC detects EEE LPI
     * patterns from the link partner unconditionally, and the resulting LPIIS
     * asserts the ENET IRQ on this SoC even with INTR_MASK set. */
    (void)enet_disable_lpi_interrupt(ptr);

    /* Disable all MMC (RMON counter) interrupts, preserving the reserved
     * (reset-value) bits of the mask registers. */
    ptr->MMC_INTR_MASK_RX |= 0x03FFFFFFUL;
    ptr->MMC_INTR_MASK_TX |= 0x03FFFFFFUL;
    ptr->MMC_IPC_INTR_MASK_RX |= 0x00000001UL;

    /* MACCFG: speed and duplex are left at the reset defaults; they are set
     * later by enet_ll_mac_set_link_mode() once the PHY link is known. */
    mac_cfg = ptr->MACCFG;
    mac_cfg &= ~(ENET_MACCFG_IFG_MASK | ENET_MACCFG_TWOKPE_MASK | ENET_MACCFG_JE_MASK |
                 ENET_MACCFG_SARC_MASK | ENET_MACCFG_CST_MASK | ENET_MACCFG_ACS_MASK);
    mac_cfg |= ENET_MACCFG_IFG_SET(cfg->ifg);
    if (cfg->max_frame == ENET_LL_MAC_MAX_FRAME_2K) {
        mac_cfg |= ENET_MACCFG_TWOKPE_MASK;
    } else if (cfg->max_frame == ENET_LL_MAC_MAX_FRAME_JUMBO) {
        mac_cfg |= ENET_MACCFG_JE_MASK;
    }
    mac_cfg |= ENET_MACCFG_SARC_SET(cfg->sarc);
    if (cfg->crc_strip_type) {
        /* CST: strip the FCS from received Type frames. */
        mac_cfg |= ENET_MACCFG_CST_MASK;
    }
    if (cfg->pad_crc_strip) {
        /* ACS: strip the pad and FCS from received frames < 1536 bytes. */
        mac_cfg |= ENET_MACCFG_ACS_MASK;
    }
    ptr->MACCFG = mac_cfg;

    /* MAC PAUSE frame flow control. */
    flow_ctrl = ptr->FLOWCTRL;
    flow_ctrl &= ~(ENET_FLOWCTRL_TFE_MASK | ENET_FLOWCTRL_RFE_MASK | ENET_FLOWCTRL_PT_MASK);
    if (cfg->fc_tx) {
        /* TFE: allow the MAC to transmit PAUSE frames. */
        flow_ctrl |= ENET_FLOWCTRL_TFE_MASK;
    }
    if (cfg->fc_rx) {
        /* RFE: decode the received PAUSE frame and stop the transmitter. */
        flow_ctrl |= ENET_FLOWCTRL_RFE_MASK;
    }
    flow_ctrl |= ENET_FLOWCTRL_PT_SET(cfg->fc_pause_time);
    ptr->FLOWCTRL = flow_ctrl;

    /* Frame filter: enable receive-all by default, preserving the other
     * (reset-value) filter bits; the application narrows it with
     * enet_ll_mac_frame_filter_set(). */
    ptr->MACFF |= ENET_MACFF_RA_MASK;

    /* The MAC transmitter and receiver stay disabled here; enable them with
     * enet_ll_mac_tx_enable()/enet_ll_mac_rx_enable() once the descriptors and
     * the DMA are ready. */

    return status_success;
}

hpm_stat_t enet_ll_mac_set_link_mode(ENET_Type *ptr, enet_ll_mac_speed_t speed, bool full_duplex)
{
    uint32_t mac_cfg;

    if (ptr == NULL) {
        return status_invalid_argument;
    }

    /* The speed value encodes the PS/FES bits: 1000M = 00, 10M = 10, 100M = 11. */
    mac_cfg = ptr->MACCFG;
    mac_cfg &= ~(ENET_MACCFG_PS_MASK | ENET_MACCFG_FES_MASK | ENET_MACCFG_DM_MASK);
    mac_cfg |= ((uint32_t)speed << ENET_MACCFG_FES_SHIFT);
    if (full_duplex) {
        mac_cfg |= ENET_MACCFG_DM_MASK;
    }
    ptr->MACCFG = mac_cfg;

    return status_success;
}

hpm_stat_t enet_ll_mac_rx_ipc_enable(ENET_Type *ptr, bool enable)
{
    if (ptr == NULL) {
        return status_invalid_argument;
    }

    /* Receive checksum offload. Transmit checksum is per-frame in the
     * descriptor, not a MAC register. */
    if (enable) {
        ptr->MACCFG |= ENET_MACCFG_IPC_MASK;
    } else {
        ptr->MACCFG &= ~ENET_MACCFG_IPC_MASK;
    }

    return status_success;
}

hpm_stat_t enet_ll_mac_loopback_enable(ENET_Type *ptr, bool enable)
{
    if (ptr == NULL) {
        return status_invalid_argument;
    }

    if (enable) {
        ptr->MACCFG |= ENET_MACCFG_LM_MASK;
    } else {
        ptr->MACCFG &= ~ENET_MACCFG_LM_MASK;
    }

    return status_success;
}

hpm_stat_t enet_ll_mac_tx_enable(ENET_Type *ptr, bool enable)
{
    if (ptr == NULL) {
        return status_invalid_argument;
    }

    /* Stop/start sequencing (from the ENET manual):
     * Stop:  disable the Tx DMA first, wait for in-flight frames to complete,
     *        then clear the MAC transmitter.
     * Start: start the Tx DMA first, then set the MAC transmitter.
     * When the link is down and the transmit clock is stopped, disabling the
     * transmitter has no effect until the clock runs again. */
    if (enable) {
        ptr->MACCFG |= ENET_MACCFG_TE_MASK;
    } else {
        ptr->MACCFG &= ~ENET_MACCFG_TE_MASK;
    }

    return status_success;
}

hpm_stat_t enet_ll_mac_rx_enable(ENET_Type *ptr, bool enable)
{
    if (ptr == NULL) {
        return status_invalid_argument;
    }

    /* Stop: disable the Rx DMA after the Rx FIFO has been drained, then clear
     * the MAC receiver. Start: start the Rx DMA first, then set the receiver. */
    if (enable) {
        ptr->MACCFG |= ENET_MACCFG_RE_MASK;
    } else {
        ptr->MACCFG &= ~ENET_MACCFG_RE_MASK;
    }

    return status_success;
}

hpm_stat_t enet_ll_mac_addr_set(ENET_Type *ptr, uint8_t idx, const uint8_t *addr)
{
    uint32_t low;
    uint32_t high;

    if ((ptr == NULL) || (addr == NULL)) {
        return status_invalid_argument;
    }
    if (idx >= ENET_SOC_ADDR_MAX_COUNT) {
        return status_invalid_argument;
    }

    /* The 6 address bytes are stored little-endian: addr[0] in the lowest
     * byte position (it is the first octet sent on the wire). */
    low  = (uint32_t)addr[0] | ((uint32_t)addr[1] << 8) |
           ((uint32_t)addr[2] << 16) | ((uint32_t)addr[3] << 24);
    high = (uint32_t)addr[4] | ((uint32_t)addr[5] << 8);

    /* Only the address fields are modified; the AE/SA/mask-byte control bits
     * of the high register are preserved. The high register is written before
     * the low register: when the address registers are clock-domain
     * synchronized, the write to the low register's most significant byte
     * triggers the synchronization, so the low register must be written last
     * to latch the complete address. */
    if (idx == 0) {
        ptr->MAC_ADDR_0_HIGH &= ~ENET_MAC_ADDR_0_HIGH_ADDRHI_MASK;
        ptr->MAC_ADDR_0_HIGH |= ENET_MAC_ADDR_0_HIGH_ADDRHI_SET(high);
        ptr->MAC_ADDR_0_LOW &= ~ENET_MAC_ADDR_0_LOW_ADDRLO_MASK;
        ptr->MAC_ADDR_0_LOW |= ENET_MAC_ADDR_0_LOW_ADDRLO_SET(low);
    } else {
        ptr->MAC_ADDR[idx - 1].HIGH &= ~ENET_MAC_ADDR_HIGH_ADDRHI_MASK;
        ptr->MAC_ADDR[idx - 1].HIGH |= ENET_MAC_ADDR_HIGH_ADDRHI_SET(high);
        ptr->MAC_ADDR[idx - 1].LOW &= ~ENET_MAC_ADDR_LOW_ADDRLO_MASK;
        ptr->MAC_ADDR[idx - 1].LOW |= ENET_MAC_ADDR_LOW_ADDRLO_SET(low);
    }

    return status_success;
}

hpm_stat_t enet_ll_mac_addr_get(ENET_Type *ptr, uint8_t idx, uint8_t *addr)
{
    uint32_t low;
    uint32_t high;

    if ((ptr == NULL) || (addr == NULL)) {
        return status_invalid_argument;
    }
    if (idx >= ENET_SOC_ADDR_MAX_COUNT) {
        return status_invalid_argument;
    }

    if (idx == 0) {
        low = ptr->MAC_ADDR_0_LOW;
        high = ptr->MAC_ADDR_0_HIGH;
    } else {
        low = ptr->MAC_ADDR[idx - 1].LOW;
        high = ptr->MAC_ADDR[idx - 1].HIGH;
    }

    addr[0] = (uint8_t)(low & 0xFF);
    addr[1] = (uint8_t)((low >> 8) & 0xFF);
    addr[2] = (uint8_t)((low >> 16) & 0xFF);
    addr[3] = (uint8_t)((low >> 24) & 0xFF);
    addr[4] = (uint8_t)(high & 0xFF);
    addr[5] = (uint8_t)((high >> 8) & 0xFF);

    return status_success;
}

hpm_stat_t enet_ll_mac_addr_config(ENET_Type *ptr, uint8_t idx, bool enable, bool is_sa,
                                   enet_ll_mac_mask_byte_t mask)
{
    uint32_t high;

    if (ptr == NULL) {
        return status_invalid_argument;
    }
    /* Only the secondary address registers carry the AE/SA/mask-byte fields;
     * the primary address (idx 0) has no such control. */
    if ((idx == 0) || (idx >= ENET_SOC_ADDR_MAX_COUNT)) {
        return status_invalid_argument;
    }

    high = ptr->MAC_ADDR[idx - 1].HIGH;
    high &= ~(ENET_MAC_ADDR_HIGH_AE_MASK | ENET_MAC_ADDR_HIGH_SA_MASK | ENET_MAC_ADDR_HIGH_MBC_MASK);
    if (enable) {
        high |= ENET_MAC_ADDR_HIGH_AE_MASK;
    }
    if (is_sa) {
        high |= ENET_MAC_ADDR_HIGH_SA_MASK;
    }
    high |= ENET_MAC_ADDR_HIGH_MBC_SET((uint32_t)mask);
    ptr->MAC_ADDR[idx - 1].HIGH = high;

    return status_success;
}

hpm_stat_t enet_ll_mac_frame_filter_get_defconfig(ENET_Type *ptr, enet_ll_mac_frame_filter_t *filter)
{
    (void) ptr;

    if (filter == NULL) {
        return status_invalid_argument;
    }

    /* Receive-all is on by default; every other filter bit keeps its reset
     * (disabled) value. */
    filter->promiscuous         = false;
    filter->hash_unicast        = false;
    filter->hash_multicast      = false;
    filter->da_inverse          = false;
    filter->pass_all_multicast  = false;
    filter->disable_broadcast   = false;
    filter->pass_control        = ENET_LL_MAC_PASS_CTRL_NONE;
    filter->sa_inverse          = false;
    filter->source_addr_filter  = false;
    filter->hash_or_perfect     = false;
    filter->l3_l4_filter_enable = false;
    filter->drop_non_tcp_udp_ip = false;
    filter->receive_all         = true;

    return status_success;
}

hpm_stat_t enet_ll_mac_frame_filter_set(ENET_Type *ptr, const enet_ll_mac_frame_filter_t *filter)
{
    uint32_t macff;

    if ((ptr == NULL) || (filter == NULL)) {
        return status_invalid_argument;
    }

    macff = ptr->MACFF;
    macff &= ~(ENET_MACFF_PR_MASK | ENET_MACFF_HUC_MASK | ENET_MACFF_HMC_MASK |
               ENET_MACFF_DAIF_MASK | ENET_MACFF_PM_MASK | ENET_MACFF_DBF_MASK |
               ENET_MACFF_PCF_MASK | ENET_MACFF_SAIF_MASK | ENET_MACFF_SAF_MASK |
               ENET_MACFF_HPF_MASK | ENET_MACFF_IPFE_MASK | ENET_MACFF_DNTU_MASK |
               ENET_MACFF_RA_MASK);
    if (filter->promiscuous) {
        macff |= ENET_MACFF_PR_MASK;
    }
    if (filter->hash_unicast) {
        macff |= ENET_MACFF_HUC_MASK;
    }
    if (filter->hash_multicast) {
        macff |= ENET_MACFF_HMC_MASK;
    }
    if (filter->da_inverse) {
        macff |= ENET_MACFF_DAIF_MASK;
    }
    if (filter->pass_all_multicast) {
        macff |= ENET_MACFF_PM_MASK;
    }
    if (filter->disable_broadcast) {
        macff |= ENET_MACFF_DBF_MASK;
    }
    macff |= ENET_MACFF_PCF_SET((uint32_t)filter->pass_control);
    if (filter->sa_inverse) {
        macff |= ENET_MACFF_SAIF_MASK;
    }
    if (filter->source_addr_filter) {
        macff |= ENET_MACFF_SAF_MASK;
    }
    if (filter->hash_or_perfect) {
        macff |= ENET_MACFF_HPF_MASK;
    }
    if (filter->l3_l4_filter_enable) {
        macff |= ENET_MACFF_IPFE_MASK;
    }
    if (filter->drop_non_tcp_udp_ip) {
        macff |= ENET_MACFF_DNTU_MASK;
    }
    if (filter->receive_all) {
        macff |= ENET_MACFF_RA_MASK;
    }
    ptr->MACFF = macff;

    return status_success;
}

uint8_t enet_ll_mac_addr_hash_index(ENET_Type *ptr, const uint8_t *addr)
{
    (void) ptr;

    /* IEEE 802.3 CRC-32 of the 6 address bytes (transmission order),
     * bit-reversed, upper 6 bits index the 64-entry multicast hash table. */
    return (uint8_t)(enet_ll_bitrev32(~enet_ll_crc32_le(addr, 6)) >> 26);
}

hpm_stat_t enet_ll_mac_addr_hash_enable(ENET_Type *ptr, uint8_t idx, bool enable)
{
    if (ptr == NULL) {
        return status_invalid_argument;
    }
    if (idx > 63) {
        return status_invalid_argument;
    }

    /* Indexes 0-31 live in the low hash register, 32-63 in the high one. */
    if (idx < 32) {
        if (enable) {
            ptr->HASH_L |= (1U << idx);
        } else {
            ptr->HASH_L &= ~(1U << idx);
        }
    } else {
        if (enable) {
            ptr->HASH_H |= (1U << (idx - 32));
        } else {
            ptr->HASH_H &= ~(1U << (idx - 32));
        }
    }

    return status_success;
}

hpm_stat_t enet_ll_mac_irq_unmask(ENET_Type *ptr, uint32_t mask)
{
    if (ptr == NULL) {
        return status_invalid_argument;
    }

    /* The MAC interrupt mask register is write-1-to-mask; clear the bits so
     * the corresponding interrupts are unmasked (enabled). */
    ptr->INTR_MASK &= ~mask;
    return status_success;
}

hpm_stat_t enet_ll_mac_irq_mask(ENET_Type *ptr, uint32_t mask)
{
    if (ptr == NULL) {
        return status_invalid_argument;
    }

    /* Set the mask bits to suppress the corresponding interrupts. */
    ptr->INTR_MASK |= mask;
    return status_success;
}

hpm_stat_t enet_ll_mac_mmc_irq_set_mask(ENET_Type *ptr, uint32_t rx_mask, uint32_t tx_mask, uint32_t ipc_rx_mask)
{
    if (ptr == NULL) {
        return status_invalid_argument;
    }

    ptr->MMC_INTR_MASK_RX = rx_mask;
    ptr->MMC_INTR_MASK_TX = tx_mask;
    ptr->MMC_IPC_INTR_MASK_RX = ipc_rx_mask;

    return status_success;
}

hpm_stat_t enet_ll_mac_vlan_filter_set(ENET_Type *ptr, const enet_ll_mac_vlan_filter_t *cfg)
{
    uint32_t vlan_tag;
    uint32_t macff;

    if ((ptr == NULL) || (cfg == NULL)) {
        return status_invalid_argument;
    }

    /* VLAN tag register: VID to match plus the comparison controls. With
     * perfect match, a VID of 0 disables the tag comparison and declares all
     * 0x8100/0x88A8 frames as VLAN frames. */
    vlan_tag = ptr->VLAN_TAG;
    vlan_tag &= ~(ENET_VLAN_TAG_VL_MASK | ENET_VLAN_TAG_ETV_MASK | ENET_VLAN_TAG_VTIM_MASK |
                  ENET_VLAN_TAG_ESVL_MASK | ENET_VLAN_TAG_VTHM_MASK);
    vlan_tag |= ENET_VLAN_TAG_VL_SET(cfg->vid);
    if (cfg->match_12bit) {
        vlan_tag |= ENET_VLAN_TAG_ETV_MASK;
    }
    if (cfg->inverse_match) {
        vlan_tag |= ENET_VLAN_TAG_VTIM_MASK;
    }
    if (cfg->enable_svlan) {
        vlan_tag |= ENET_VLAN_TAG_ESVL_MASK;
    }
    if (cfg->match == ENET_LL_MAC_VLAN_MATCH_HASH) {
        vlan_tag |= ENET_VLAN_TAG_VTHM_MASK;
    }
    ptr->VLAN_TAG = vlan_tag;

    /* VLAN tag filter enable: drop VLAN frames that do not match. */
    macff = ptr->MACFF;
    if (cfg->enable) {
        macff |= ENET_MACFF_VTFE_MASK;
    } else {
        macff &= ~ENET_MACFF_VTFE_MASK;
    }
    ptr->MACFF = macff;

    return status_success;
}

uint8_t enet_ll_mac_vlan_hash_index(ENET_Type *ptr, uint16_t vlan_tag, bool match_12bit)
{
    uint8_t buf[2];
    uint16_t val;

    (void) ptr;

    /* Hash the 16-bit VLAN tag (or only the 12-bit VID), big-endian byte order
     * (high byte first, matching the wire), IEEE 802.3 CRC-32, bit-reversed,
     * upper 4 bits index the 16-entry VLAN hash table. */
    val = match_12bit ? (vlan_tag & 0x0FFFU) : vlan_tag;
    buf[0] = (uint8_t)(val >> 8);
    buf[1] = (uint8_t)(val & 0xFF);

    return (uint8_t)(enet_ll_bitrev32(~enet_ll_crc32_le(buf, 2)) >> 28);
}

hpm_stat_t enet_ll_mac_vlan_hash_enable(ENET_Type *ptr, uint8_t idx, bool enable)
{
    if (ptr == NULL) {
        return status_invalid_argument;
    }
    if (idx > 15) {
        return status_invalid_argument;
    }

    if (enable) {
        ptr->VLAN_HASH |= (1U << idx);
    } else {
        ptr->VLAN_HASH &= ~(1U << idx);
    }

    return status_success;
}

hpm_stat_t enet_ll_mac_vlan_insert_set(ENET_Type *ptr, const enet_ll_mac_vlan_insert_t *cfg)
{
    uint32_t inc_rpl;

    if ((ptr == NULL) || (cfg == NULL)) {
        return status_invalid_argument;
    }

    /* The tag value (VLT) must be changed only while the transmit path is
     * inactive or during initialization. */
    inc_rpl = ptr->VLAN_TAG_INC_RPL;
    inc_rpl &= ~(ENET_VLAN_TAG_INC_RPL_VLT_MASK | ENET_VLAN_TAG_INC_RPL_VLC_MASK |
                 ENET_VLAN_TAG_INC_RPL_VLP_MASK | ENET_VLAN_TAG_INC_RPL_CSVL_MASK);
    /* VLP must be set for the register VLC control to take effect (there is no
     * per-frame control input in the AXI configuration). */
    inc_rpl |= ENET_VLAN_TAG_INC_RPL_VLP_MASK;
    inc_rpl |= ENET_VLAN_TAG_INC_RPL_VLT_SET((uint32_t)cfg->vid | ((uint32_t)cfg->priority << 13));
    inc_rpl |= ENET_VLAN_TAG_INC_RPL_VLC_SET((uint32_t)cfg->ctrl);
    if (cfg->svlan) {
        inc_rpl |= ENET_VLAN_TAG_INC_RPL_CSVL_MASK;
    }
    ptr->VLAN_TAG_INC_RPL = inc_rpl;

    return status_success;
}

/*---------------------------------------------------------------------
 *  IEEE 1588 (PTP) API
 *---------------------------------------------------------------------
 */

hpm_stat_t enet_ll_ptp_enable(ENET_Type *ptr, bool enable)
{
    if (ptr == NULL) {
        return status_invalid_argument;
    }

    if (enable) {
        ptr->TS_CTRL |= ENET_TS_CTRL_TSENA_MASK;
    } else {
        ptr->TS_CTRL &= ~ENET_TS_CTRL_TSENA_MASK;
    }

    return status_success;
}

hpm_stat_t enet_ll_ptp_get_defconfig(ENET_Type *ptr, enet_ll_ptp_config_t *cfg)
{
    (void) ptr;

    if (cfg == NULL) {
        return status_invalid_argument;
    }

    cfg->update = ENET_LL_PTP_UPDATE_FINE;
    cfg->rollover = ENET_LL_PTP_ROLLOVER_DIGITAL;
    cfg->version = ENET_LL_PTP_VERSION_2;
    cfg->frame_mask = (uint8_t)(ENET_LL_PTP_FRAME_ETH | ENET_LL_PTP_FRAME_IPV4_UDP |
                                ENET_LL_PTP_FRAME_IPV6_UDP);
    cfg->snapshot = ENET_LL_PTP_SNAPSHOT_OC_EVENT;      /* inert while all_frames is set */
    cfg->all_frames = true;
    cfg->aux_trigger_mask = 0U;
    cfg->ssinc = 20U;
    cfg->addend = 0x80000000UL;

    return status_success;
}

hpm_stat_t enet_ll_ptp_init(ENET_Type *ptr, const enet_ll_ptp_config_t *cfg)
{
    hpm_stat_t status;
    uint32_t ts_ctrl;

    if ((ptr == NULL) || (cfg == NULL)) {
        return status_invalid_argument;
    }

    if ((cfg->ssinc == 0U) || ((cfg->update == ENET_LL_PTP_UPDATE_FINE) && (cfg->addend == 0U))) {
        return status_invalid_argument;
    }

    /* A suspended generator takes no configuration: without the enable the writes below are
     * dropped, and the Addend handshake would report that as a timeout instead. */
    if (ENET_TS_CTRL_TSENA_GET(ptr->TS_CTRL) == 0U) {
        return status_fail;
    }

    ptr->SUB_SEC_INCR = ENET_SUB_SEC_INCR_SSINC_SET(cfg->ssinc);
    if (cfg->update == ENET_LL_PTP_UPDATE_FINE) {
        status = enet_ll_ptp_set_addend(ptr, cfg->addend);
        if (status != status_success) {
            return status;
        }
    }

    /* Rewrite the mode fields, leaving TSENA, the command bits and MAC filtering untouched. */
    ts_ctrl = ptr->TS_CTRL;
    ts_ctrl &= ~(ENET_TS_CTRL_TSCFUPDT_MASK | ENET_TS_CTRL_TSCTRLSSR_MASK |
                 ENET_TS_CTRL_TSVER2ENA_MASK | ENET_TS_CTRL_TSIPENA_MASK |
                 ENET_TS_CTRL_TSIPV4ENA_MASK | ENET_TS_CTRL_TSIPV6ENA_MASK |
                 ENET_TS_CTRL_SNAPTYPSEL_MASK | ENET_TS_CTRL_TSMSTRENA_MASK |
                 ENET_TS_CTRL_TSEVNTENA_MASK | ENET_TS_CTRL_TSENALL_MASK |
                 ENET_TS_CTRL_ATSEN0_MASK | ENET_TS_CTRL_ATSEN1_MASK |
                 ENET_TS_CTRL_ATSEN2_MASK | ENET_TS_CTRL_ATSEN3_MASK);

    /* This bit must not be set while ssinc is zero, or the hardware behaves abnormally; the entry
     * check rejects that configuration. */
    if (cfg->update == ENET_LL_PTP_UPDATE_FINE) {
        ts_ctrl |= ENET_TS_CTRL_TSCFUPDT_MASK;
    }
    if (cfg->rollover == ENET_LL_PTP_ROLLOVER_DIGITAL) {
        ts_ctrl |= ENET_TS_CTRL_TSCTRLSSR_MASK;
    }
    if (cfg->version == ENET_LL_PTP_VERSION_2) {
        ts_ctrl |= ENET_TS_CTRL_TSVER2ENA_MASK;
    }

    /* One bit per encapsulation; PTP over IPv4 is enabled at reset. */
    if ((cfg->frame_mask & ENET_LL_PTP_FRAME_ETH) != 0U) {
        ts_ctrl |= ENET_TS_CTRL_TSIPENA_MASK;
    }
    if ((cfg->frame_mask & ENET_LL_PTP_FRAME_IPV4_UDP) != 0U) {
        ts_ctrl |= ENET_TS_CTRL_TSIPV4ENA_MASK;
    }
    if ((cfg->frame_mask & ENET_LL_PTP_FRAME_IPV6_UDP) != 0U) {
        ts_ctrl |= ENET_TS_CTRL_TSIPV6ENA_MASK;
    }

    /* Written as configured; TSENALL is what overrides the selection. */
    ts_ctrl |= ((uint32_t) cfg->snapshot & 0xFU) << ENET_TS_CTRL_TSEVNTENA_SHIFT;
    if (cfg->all_frames) {
        ts_ctrl |= ENET_TS_CTRL_TSENALL_MASK;
    }

    /* ATSEN0..ATSEN3 are contiguous and the enum is their bit mask. */
    ts_ctrl |= ((uint32_t) cfg->aux_trigger_mask & 0xFU) << ENET_TS_CTRL_ATSEN0_SHIFT;

    ptr->TS_CTRL = ts_ctrl;

    return status_success;
}

hpm_stat_t enet_ll_ptp_get_systime(ENET_Type *ptr, enet_ll_ptp_time_t *time)
{
    uint32_t sec;
    uint32_t sec_again;
    uint32_t nsec;

    if ((ptr == NULL) || (time == NULL)) {
        return status_invalid_argument;
    }

    do {
        sec = ptr->SYST_SEC;
        nsec = ptr->SYST_NSEC;
        sec_again = ptr->SYST_SEC;
    } while (sec != sec_again);

    time->sec = sec;
    time->nsec = ENET_SYST_NSEC_TSSS_GET(nsec);

    return status_success;
}

hpm_stat_t enet_ll_ptp_set_systime(ENET_Type *ptr, const enet_ll_ptp_time_t *time)
{
    if ((ptr == NULL) || (time == NULL)) {
        return status_invalid_argument;
    }
    if (enet_ll_ptp_wait_idle(ptr, ENET_TS_CTRL_TSINIT_MASK) != status_success) {
        return status_timeout;
    }

    ptr->SYST_SEC_UPD = ENET_SYST_SEC_UPD_TSS_SET(time->sec);
    ptr->SYST_NSEC_UPD = ENET_SYST_NSEC_UPD_TSSS_SET(time->nsec);

    ptr->TS_CTRL |= ENET_TS_CTRL_TSINIT_MASK;

    return enet_ll_ptp_wait_idle(ptr, ENET_TS_CTRL_TSINIT_MASK);
}

hpm_stat_t enet_ll_ptp_adjust_systime(ENET_Type *ptr, const enet_ll_ptp_time_t *offset,
                                      bool subtract)
{
    if ((ptr == NULL) || (offset == NULL)) {
        return status_invalid_argument;
    }
    if (enet_ll_ptp_wait_idle(ptr, ENET_TS_CTRL_TSUPDT_MASK) != status_success) {
        return status_timeout;
    }

    ptr->SYST_SEC_UPD = ENET_SYST_SEC_UPD_TSS_SET(offset->sec);
    ptr->SYST_NSEC_UPD = ENET_SYST_NSEC_UPD_ADDSUB_SET(subtract) |
                         ENET_SYST_NSEC_UPD_TSSS_SET(offset->nsec);

    ptr->TS_CTRL |= ENET_TS_CTRL_TSUPDT_MASK;

    return enet_ll_ptp_wait_idle(ptr, ENET_TS_CTRL_TSUPDT_MASK);
}

hpm_stat_t enet_ll_ptp_calc_ssinc_addend(uint32_t ptp_clk_hz,
                                         uint8_t *ssinc_out, uint32_t *addend_out)
{
    uint32_t ssinc_2;
    uint64_t addend_half;

    if ((ptp_clk_hz < ENET_LL_PTP_CLK_MIN_HZ) || (ssinc_out == NULL) || (addend_out == NULL)) {
        return status_invalid_argument;
    }

    /* The Addend is accumulated every clk_ptp_ref cycle and the system time is
     * incremented by ssinc on every accumulator overflow, so one second of real time
     * requires
     *
     *     ssinc * f_ptp * addend / 2^32 = 1e9
     *
     * and the Addend follows from it:
     *
     *     addend = 1e9 * 2^32 / (ssinc * f_ptp)
     *            = 2^32 * (1e9 / f_ptp) / ssinc
     *
     * 1e9 / f_ptp is one clock period in nanoseconds, so the Addend is inversely
     * proportional to ssinc and equals 2^32 when ssinc is one clock period:
     *
     *     0.5 * addend = 2^32 * (1e9 / f_ptp) / (ssinc * 2)
     *     addend_half = 2^32 * (1e9 / f_ptp) / (ssinc_2)
     *
     * The two rows below are that formula read at one and at two clock periods per
     * increment, so they compare addend with addend_half directly: ssinc_2 is ssinc
     * doubled, therefore addend_half is addend halved, 2^32 becoming 2^31.
     *
     *     ssinc = 1e9 / f_ptp      ->  addend = 2^32   (0xFFFFFFFF is the register max)
     *     ssinc_2 = 2 * 1e9 / f_ptp  ->  addend_half = 2^31   (0x80000000, half of it)
     *
     * ssinc_2 is an integer, so it is computed first and addend_half follows. Twice the
     * clock period is programmed because 2^32 does not fit the register and leaves no
     * room to speed the clock up, while 0x80000000 leaves equal margin in both
     * directions. That costs resolution: the system time, and with it every timestamp,
     * steps by two clk_ptp_ref periods instead of one, so the 20 ns the manual quotes
     * for a 50 MHz clock needs 100 MHz here. */
    ssinc_2 = 2 * 1000000000U / ptp_clk_hz;
    if ((ssinc_2 == 0U) || (ssinc_2 > 255U)) {
        return status_invalid_argument;
    }

    addend_half = ((uint64_t) 1000000000U << 32) / ptp_clk_hz / ssinc_2;
    if (addend_half > 0xFFFFFFFFULL) {
        return status_invalid_argument;
    }

    *ssinc_out = (uint8_t) ssinc_2;
    *addend_out = (uint32_t) addend_half;

    return status_success;
}

hpm_stat_t enet_ll_ptp_set_ssinc(ENET_Type *ptr, uint8_t ssinc)
{
    if (ptr == NULL) {
        return status_invalid_argument;
    }

    /* The increment is the only field of the register, so it can be written as a whole. */
    ptr->SUB_SEC_INCR = ENET_SUB_SEC_INCR_SSINC_SET(ssinc);

    return status_success;
}

hpm_stat_t enet_ll_ptp_set_addend(ENET_Type *ptr, uint32_t addend)
{
    if (ptr == NULL) {
        return status_invalid_argument;
    }
    if (enet_ll_ptp_wait_idle(ptr, ENET_TS_CTRL_TSADDREG_MASK) != status_success) {
        return status_timeout;
    }

    ptr->TS_ADDEND = ENET_TS_ADDEND_TSAR_SET(addend);

    ptr->TS_CTRL |= ENET_TS_CTRL_TSADDREG_MASK;

    return enet_ll_ptp_wait_idle(ptr, ENET_TS_CTRL_TSADDREG_MASK);
}

hpm_stat_t enet_ll_ptp_adjust_freq(ENET_Type *ptr, uint32_t ptp_clk_hz, int32_t ppb)
{
    uint8_t ssinc;
    uint32_t nominal;
    int64_t addend;
    hpm_stat_t status;

    if (ptr == NULL) {
        return status_invalid_argument;
    }

    /* The nominal Addend holds only for the SSINC this clock implies, so it is also what the
     * register has to hold. */
    if (enet_ll_ptp_calc_ssinc_addend(ptp_clk_hz, &ssinc, &nominal) != status_success) {
        return status_invalid_argument;
    }
    if (ENET_SUB_SEC_INCR_SSINC_GET(ptr->SUB_SEC_INCR) != ssinc) {
        status = enet_ll_ptp_set_ssinc(ptr, ssinc);
        if (status != status_success) {
            return status;
        }
    }

    addend = (int64_t) nominal + (int64_t) nominal * ppb / 1000000000;
    if ((addend < 0) || (addend > 0xFFFFFFFFLL)) {
        return status_invalid_argument;
    }

    return enet_ll_ptp_set_addend(ptr, (uint32_t) addend);
}

hpm_stat_t enet_ll_ptp_pps0_fixed_set(ENET_Type *ptr, enet_ll_ptp_rollover_t rollover,
                                      enet_ll_ptp_pps_fixed_freq_t freq)
{
    uint32_t ppsctrl = (uint32_t) freq;

    if (ptr == NULL) {
        return status_invalid_argument;
    }

    if (rollover == ENET_LL_PTP_ROLLOVER_BINARY) {
        if (freq == ENET_LL_PTP_PPS_FIXED_1HZ_DIGITAL_ONLY) {
            return status_invalid_argument;
        }

        if (freq != ENET_LL_PTP_PPS_FIXED_1HZ_SINGLE_PULSE) {
            ppsctrl--;
        }
    } else {
        if (freq == ENET_LL_PTP_PPS_FIXED_32768HZ) {
            return status_invalid_argument;
        }
    }

    /* The register is shared with the flexible commands and the target time modes, so only the two
     * fields of the fixed generator are written. Bits 3:0 carry a command rather than a frequency
     * while PPSEN0 is set, so the whole field is cleared and written at once, PPSEN0 with it. */
    ptr->PPS_CTRL = (ptr->PPS_CTRL &
                     ~(ENET_PPS_CTRL_PPSEN0_MASK | ENET_PPS_CTRL_PPSCTRLCMD0_MASK)) |
                    ENET_PPS_CTRL_PPSCTRLCMD0_SET(ppsctrl);

    return status_success;
}

hpm_stat_t enet_ll_ptp_pps_flexible_cmd(ENET_Type *ptr, enet_ll_ptp_pps_idx_t idx,
                                        enet_ll_ptp_pps_flexible_cmd_t cmd)
{
    uint32_t retry_cnt = ENET_LL_PTP_CMD_RETRY;
    uint32_t shift = 8U * (uint32_t) idx;
    uint32_t field;

    if ((ptr == NULL) || (idx > ENET_LL_PTP_PPS_3)) {
        return status_invalid_argument;
    }

    /* PPSCMD0 shares its field with the fixed frequency control, so the flexible mode has to be
     * selected along with the command; PPSCMD1..3 have a field of their own, one byte apart
     * starting at bit 8. */
    if (idx == ENET_LL_PTP_PPS_0) {
        field = ENET_PPS_CTRL_PPSCTRLCMD0_MASK;
        ptr->PPS_CTRL = (ptr->PPS_CTRL & ~field) | ENET_PPS_CTRL_PPSEN0_MASK |
                        ((uint32_t) cmd & ENET_PPS_CTRL_PPSCTRLCMD0_MASK);
    } else {
        field = 0x7U << shift;
        ptr->PPS_CTRL = (ptr->PPS_CTRL & ~field) | (((uint32_t) cmd & 0x7U) << shift);
    }

    /* The field reads back as the command until it reaches the PTP clock domain, so a zero means
     * the output has taken it. */
    while ((ptr->PPS_CTRL & field) != 0U) {
        if (--retry_cnt == 0U) {
            return status_timeout;
        }
    }

    return status_success;
}

hpm_stat_t enet_ll_ptp_pps_flexible_calc_ticks(enet_ll_ptp_update_t update, uint32_t ptp_clk_hz,
                                               uint32_t duration_ns, uint32_t *ticks_out)
{
    uint8_t ssinc;
    uint32_t addend;
    uint64_t ticks;

    if (ticks_out == NULL) {
        return status_invalid_argument;
    }

    if (update == ENET_LL_PTP_UPDATE_FINE) {
        /* One unit is one accumulator overflow, which the system time advances by the increment. */
        if (enet_ll_ptp_calc_ssinc_addend(ptp_clk_hz, &ssinc, &addend) != status_success) {
            return status_invalid_argument;
        }
        ticks = ((uint64_t) duration_ns + (ssinc / 2U)) / ssinc;
    } else {
        /* One unit is one clk_ptp_ref cycle, which lasts 1e9 / ptp_clk_hz nanoseconds; the
         * duration is scaled by the clock instead of dividing by that period to keep the
         * fractional part. */
        if (ptp_clk_hz == 0U) {
            return status_invalid_argument;
        }
        ticks = (((uint64_t) duration_ns * ptp_clk_hz) + 500000000ULL) / 1000000000ULL;
    }

    if (ticks > 0xFFFFFFFFULL) {
        return status_invalid_argument;
    }

    *ticks_out = (uint32_t) ticks;

    return status_success;
}

hpm_stat_t enet_ll_ptp_pps_flexible_interval_width_set(ENET_Type *ptr, enet_ll_ptp_pps_idx_t idx,
                                                       uint32_t interval_ticks, uint32_t width_ticks)
{
    if ((ptr == NULL) || (idx > ENET_LL_PTP_PPS_3)) {
        return status_invalid_argument;
    }

    /* Both registers hold one less than the number of units, so zero units has no representation
     * and would wrap the subtraction below. A width that reaches the interval is out of range as
     * well: the hardware requires the width register to stay below the interval register. */
    if ((interval_ticks == 0U) || (width_ticks == 0U) || (width_ticks >= interval_ticks)) {
        return status_invalid_argument;
    }

    if (idx == ENET_LL_PTP_PPS_0) {
        ptr->PPS0_INTERVAL = ENET_PPS0_INTERVAL_PPSINT_SET(interval_ticks - 1U);
        ptr->PPS0_WIDTH = ENET_PPS0_WIDTH_PPSWIDTH_SET(width_ticks - 1U);
    } else {
        ptr->PPS[(uint32_t) idx - 1U].INTERVAL = ENET_PPS_INTERVAL_PPSINT_SET(interval_ticks - 1U);
        ptr->PPS[(uint32_t) idx - 1U].WIDTH = ENET_PPS_WIDTH_PPSWIDTH_SET(width_ticks - 1U);
    }

    return status_success;
}

hpm_stat_t enet_ll_ptp_pps_flexible_target_mode_set(ENET_Type *ptr, enet_ll_ptp_pps_idx_t idx,
                                                    enet_ll_ptp_pps_flexible_target_mode_t mode)
{
    uint32_t shift;

    if ((ptr == NULL) || (idx > ENET_LL_PTP_PPS_3)) {
        return status_invalid_argument;
    }

    shift = 5U + (8U * (uint32_t) idx);

    /* TRGTMODSEL0..3 are two bits each, one byte apart starting at bit 5, and the enum carries the
     * field encoding. */
    ptr->PPS_CTRL = (ptr->PPS_CTRL & ~(0x3U << shift)) | (((uint32_t) mode & 0x3U) << shift);

    return status_success;
}

hpm_stat_t enet_ll_ptp_pps_flexible_target_time_set(ENET_Type *ptr, enet_ll_ptp_pps_idx_t idx,
                                                    const enet_ll_ptp_time_t *time)
{
    uint32_t retry_cnt = ENET_LL_PTP_CMD_RETRY;
    volatile uint32_t *sec_reg;
    volatile uint32_t *nsec_reg;

    if ((ptr == NULL) || (time == NULL) || (idx > ENET_LL_PTP_PPS_3)) {
        return status_invalid_argument;
    }

    /* PPS1..3 have a target time register pair of their own; PPS0 has none and uses the global
     * pair the timestamp trigger also compares against. */
    if (idx == ENET_LL_PTP_PPS_0) {
        sec_reg = &ptr->TGTTM_SEC;
        nsec_reg = &ptr->TGTTM_NSEC;
    } else {
        sec_reg = &ptr->PPS[(uint32_t) idx - 1U].TGTTM_SEC;
        nsec_reg = &ptr->PPS[(uint32_t) idx - 1U].TGTTM_NSEC;
    }

    /* Bit 31 of the nanoseconds register is the busy bit in either block, and it is set while an
     * earlier target time is still being synchronized to the PTP clock domain; writing during that
     * window would corrupt it. */
    while ((*nsec_reg & ENET_TGTTM_NSEC_TRGTBUSY_MASK) != 0U) {
        if (--retry_cnt == 0U) {
            return status_timeout;
        }
    }

    /* The nanoseconds field (TTSLO in the global block, TTSL1 in the PPS1..3 block) leaves the
     * busy bit out, so the value cannot set it by accident. */
    *sec_reg = time->sec;
    *nsec_reg = ENET_TGTTM_NSEC_TTSLO_SET(time->nsec);

    return status_success;
}

hpm_stat_t enet_ll_ptp_int_trigger_enable(ENET_Type *ptr, bool enable)
{
    if (ptr == NULL) {
        return status_invalid_argument;
    }

    /* Unlike the other command bits, this one stays set until the target time is reached, so
     * there is nothing to wait for after writing it. */
    if (enable) {
        ptr->TS_CTRL |= ENET_TS_CTRL_TSTRIG_MASK;
    } else {
        ptr->TS_CTRL &= ~ENET_TS_CTRL_TSTRIG_MASK;
    }

    return status_success;
}

hpm_stat_t enet_ll_ptp_aux_trigger_enable(ENET_Type *ptr, uint8_t mask)
{
    if (ptr == NULL) {
        return status_invalid_argument;
    }

    /* ATSEN0..ATSEN3 are contiguous starting at the ATSEN0 position and the enum is exactly their
     * bit mask. */
    ptr->TS_CTRL |= ((uint32_t) mask & 0xFU) << ENET_TS_CTRL_ATSEN0_SHIFT;

    return status_success;
}

hpm_stat_t enet_ll_ptp_aux_trigger_disable(ENET_Type *ptr, uint8_t mask)
{
    if (ptr == NULL) {
        return status_invalid_argument;
    }

    ptr->TS_CTRL &= ~(((uint32_t) mask & 0xFU) << ENET_TS_CTRL_ATSEN0_SHIFT);

    return status_success;
}

hpm_stat_t enet_ll_ptp_aux_flush(ENET_Type *ptr)
{
    if (ptr == NULL) {
        return status_invalid_argument;
    }
    if (enet_ll_ptp_wait_idle(ptr, ENET_TS_CTRL_ATSFC_MASK) != status_success) {
        return status_timeout;
    }

    /* The bit resets the FIFO pointers and stays set until the FIFO is empty. */
    ptr->TS_CTRL |= ENET_TS_CTRL_ATSFC_MASK;

    return enet_ll_ptp_wait_idle(ptr, ENET_TS_CTRL_ATSFC_MASK);
}

hpm_stat_t enet_ll_ptp_aux_read(ENET_Type *ptr, enet_ll_ptp_time_t *time)
{
    if ((ptr == NULL) || (time == NULL)) {
        return status_invalid_argument;
    }

    /* Reading the seconds register removes the entry from the FIFO, so the nanoseconds have to be
     * taken first; the fence holds that order on the bus, the volatile registers only hold it
     * against the compiler. */
    time->nsec = ENET_AUX_TS_NSEC_AUXTSLO_GET(ptr->AUX_TS_NSEC);
    __asm volatile("fence i, i" ::: "memory");
    time->sec = ENET_AUX_TS_SEC_AUXTSHI_GET(ptr->AUX_TS_SEC);

    return status_success;
}

/*---------------------------------------------------------------------
 *  Descriptor API
 *---------------------------------------------------------------------
 */

hpm_stat_t enet_ll_enh_desc_tx_get_defconfig(enet_ll_enh_desc_tx_cfg_t *cfg)
{
    if (cfg == NULL) {
        return status_invalid_argument;
    }

    cfg->buffer1   = 0;
    cfg->tbs1      = 0;
    cfg->buffer2   = 0;
    cfg->tbs2      = 0;
    cfg->next_desc = 0;
    cfg->tch       = false;
    cfg->ter       = false;
    cfg->fs        = false;
    cfg->ls        = false;
    cfg->ic        = true;
    cfg->dc        = false;
    cfg->crcr      = false;
    cfg->ttse      = false;
    cfg->cic       = ENET_LL_ENH_DESC_TX_CIC_IP_PSEUDOHEADER;
    cfg->vlic      = ENET_LL_ENH_DESC_TX_VLIC_NONE;
    cfg->saic      = ENET_LL_ENH_DESC_TX_SAIC_DISABLE;

    return status_success;
}

hpm_stat_t enet_ll_enh_desc_rx_get_defconfig(enet_ll_enh_desc_rx_cfg_t *cfg)
{
    if (cfg == NULL) {
        return status_invalid_argument;
    }

    cfg->buffer1   = 0;
    cfg->rbs1      = 0;
    cfg->buffer2   = 0;
    cfg->rbs2      = 0;
    cfg->next_desc = 0;
    cfg->rch       = false;
    cfg->rer       = false;
    cfg->dic       = false;

    return status_success;
}

hpm_stat_t enet_ll_enh_desc_tx_prepare(enet_ll_enh_desc_t *desc, const enet_ll_enh_desc_tx_cfg_t *cfg)
{
    uint32_t w0;
    uint32_t w1;

    if ((desc == NULL) || (cfg == NULL)) {
        return status_invalid_argument;
    }

    w0 = 0;
    if (cfg->ic)    w0 |= ENET_LL_ENH_DESC_TX_IC;
    if (cfg->ls)    w0 |= ENET_LL_ENH_DESC_TX_LS;
    if (cfg->fs)    w0 |= ENET_LL_ENH_DESC_TX_FS;
    if (cfg->dc)    w0 |= ENET_LL_ENH_DESC_TX_DC;
    if (cfg->crcr)  w0 |= ENET_LL_ENH_DESC_TX_CRCR;
    if (cfg->ttse)  w0 |= ENET_LL_ENH_DESC_TX_TTSE;
    if (cfg->ter)   w0 |= ENET_LL_ENH_DESC_TX_TER;
    if (cfg->tch)   w0 |= ENET_LL_ENH_DESC_TX_TCH;
    w0 |= ((uint32_t)cfg->cic << 22) | ((uint32_t)cfg->vlic << 18);
    desc->desc0 = w0;

    w1 = ((uint32_t)cfg->saic << 29)
       | (((uint32_t)cfg->tbs2 << 16) & ENET_LL_ENH_DESC_TX_TBS2)
       | ((uint32_t)cfg->tbs1 & ENET_LL_ENH_DESC_TX_TBS1);
    desc->desc1 = w1;

    desc->desc2 = cfg->buffer1;
    desc->desc3 = cfg->tch ? cfg->next_desc : cfg->buffer2;

    return status_success;
}

hpm_stat_t enet_ll_enh_desc_rx_prepare(enet_ll_enh_desc_t *desc, const enet_ll_enh_desc_rx_cfg_t *cfg)
{
    uint32_t w1;

    if ((desc == NULL) || (cfg == NULL)) {
        return status_invalid_argument;
    }

    desc->desc0 = 0;
    w1 = (((uint32_t)cfg->rbs2 << 16) & ENET_LL_ENH_DESC_RX_RBS2)
       | ((uint32_t)cfg->rbs1 & ENET_LL_ENH_DESC_RX_RBS1);
    if (cfg->rer) w1 |= ENET_LL_ENH_DESC_RX_RER;
    if (cfg->rch) w1 |= ENET_LL_ENH_DESC_RX_RCH;
    if (cfg->dic) w1 |= ENET_LL_ENH_DESC_RX_DIC;
    desc->desc1 = w1;
    desc->desc2 = cfg->buffer1;
    desc->desc3 = cfg->rch ? cfg->next_desc : cfg->buffer2;

    return status_success;
}

/*---------------------------------------------------------------------
 * Internal helpers
 *---------------------------------------------------------------------
 */

/* IEEE 802.3 CRC-32 (reflected, poly 0xEDB88320). Same algorithm used by the
 * address and VLAN hash filtering; the seed is the all-ones register value. */
static uint32_t enet_ll_crc32_le(const uint8_t *data, uint32_t len)
{
    uint32_t crc = 0xFFFFFFFFUL;
    uint32_t i;
    uint8_t bit;

    for (i = 0; i < len; i++) {
        crc ^= data[i];
        for (bit = 0; bit < 8; bit++) {
            if (crc & 1U) {
                crc = (crc >> 1) ^ 0xEDB88320UL;
            } else {
                crc >>= 1;
            }
        }
    }
    return crc;
}

static uint32_t enet_ll_bitrev32(uint32_t val)
{
    uint32_t rev = 0;
    uint8_t i;

    for (i = 0; i < 32; i++) {
        rev = (rev << 1) | (val & 1U);
        val >>= 1;
    }
    return rev;
}

static hpm_stat_t enet_ll_dma_wait_axi_idle(ENET_Type *ptr)
{
    uint32_t retry_cnt = ENET_LL_DMA_INIT_RETRY;

    /* DMA_BUS_STATUS[AXIRDSTS/AXWHSTS] report the active read/write channels of
     * the AXI master interface. */
    while (ENET_DMA_BUS_STATUS_AXIRDSTS_GET(ptr->DMA_BUS_STATUS) ||
           ENET_DMA_BUS_STATUS_AXWHSTS_GET(ptr->DMA_BUS_STATUS)) {
        if (--retry_cnt == 0U) {
            return status_timeout;
        }
    }

    return status_success;
}

static hpm_stat_t enet_ll_ptp_wait_idle(ENET_Type *ptr, uint32_t mask)
{
    uint32_t retry_cnt = ENET_LL_PTP_CMD_RETRY;

    /* The command bits self-clear when the operation completes, and the manual requires each of
     * them to read zero before it is set again, so this waits both before and after a command. */
    while ((ptr->TS_CTRL & mask) != 0U) {
        if (--retry_cnt == 0U) {
            return status_timeout;
        }
    }

    return status_success;
}
