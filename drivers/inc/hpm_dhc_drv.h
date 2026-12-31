/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#ifndef HPM_DHC_DRV_H
#define HPM_DHC_DRV_H

#include "hpm_common.h"
#include "hpm_soc_feature.h"
#include "hpm_dhc_regs.h"

/**
 * @file hpm_dhc_drv.h
 * @brief DHC driver APIs
 *
 * The DHC is a flexible serial data transfer peripheral.
 * It supports configurable data line count, clock polarity and phase, chip select
 * control, DMA transfers, and burst transactions with programmable burst length or continuous mode.
 *
 * @defgroup dhc_interface DHC driver APIs
 * @ingroup dhc_interfaces
 * @{
 */

/**
 * @brief DHC encoding mode
 *
 */
typedef enum {
    dhc_level_encoding_mode = 0,       /**< Level encoding */
    dhc_pulse_width_encoding_mode = 1, /**< Pulse width encoding */
} dhc_encoding_mode_t;    /**< dhc_encoding_mode_t */

/**
 * @brief DHC data format select
 *
 * Defines the data width per transfer unit on the data lines.
 * @note Value 2 is reserved and must not be used.
 */
typedef enum {
    dhc_data_1_byte = 0, /**< 1-byte (8-bit) data format */
    dhc_data_2_byte = 1, /**< 2-byte (16-bit) data format */
    dhc_data_4_byte = 3, /**< 4-byte (32-bit) data format */
} dhc_data_format_t;    /**< dhc_data_format_t */

/**
 * @brief DHC interrupt mask
 *
 * Selects which interrupt sources to enable or check.
 */
typedef enum {
    dhc_irq_wakeup = DHC_IRQ_EN_WAKEUP_EN_MASK,   /**< CS wakeup detection interrupt */
    dhc_irq_trans_end = DHC_IRQ_EN_TRANS_END_EN_MASK, /**< Transfer end interrupt */
} dhc_irq_mask_t;

/**
 * @brief DHC data line configuration structure
 *
 * The hardware defaults to big endian (MSB first per byte) for both TX and RX.
 * Set tx_msb_first / rx_msb_first to false for little endian (bit 0 first per byte).
 */
typedef struct {
    uint32_t data_line_en;      /**< Data line enable mask: bit0 for line0, bit1 for line1, etc. */
    uint32_t data_dir_output;   /**< Data direction mask: bit0 for line0, bit1 for line1, etc. 1 = output, 0 = input */
    uint32_t data_invert;       /**< Data polarity invert mask: bit0 for line0, bit1 for line1, etc. */
    bool tx_msb_first;          /**< TX data bit order per byte: true = MSB first (big endian, hardware default), false = LSB first */
    bool rx_msb_first;          /**< RX data bit order per byte: true = MSB first (big endian, hardware default), false = LSB first */
} dhc_data_config_t;

/**
 * @brief DHC DMA configuration structure
 *
 */
typedef struct {
    bool tx_dma_en;                 /**< Enable TX DMA transfer */
    bool rx_dma_en;                 /**< Enable RX DMA transfer */
    dhc_data_format_t tx_data_format; /**< TX data width per transfer unit */
    dhc_data_format_t rx_data_format; /**< RX data width per transfer unit */
} dhc_dma_config_t;

/**
 * @brief DHC internal reference clock edge before CLK pad inversion
 */
typedef enum {
    dhc_clock_edge_falling = 0,
    dhc_clock_edge_rising = 1,
} dhc_clock_edge_t;

/**
 * @brief DHC clock configuration structure
 *
 * Each internal CLK period starts with the low phase, followed by the high phase.
 * tx_edge, rx_edge, clk_low_cycle, and clk_high_cycle all refer to this internal CLK
 * before output inversion. clk_invert controls the polarity at the CLK pad.
 * With clk_invert enabled, the pad high phase corresponds to the internal low phase,
 * and the pad low phase corresponds to the internal high phase.
 *
 * Durations and divider values use natural units. The driver handles the hardware
 * offset-by-one encoding, where 0 represents 1 cycle, 1 represents 2 cycles, etc.
 *
 * - clk_div: predivided clock frequency = bus_clk / clk_div. 1 selects the bus clock.
 * - clk_low_cycle / clk_high_cycle: internal low/high durations in predivided clock cycles.
 * - Internal CLK frequency = bus_clk / (clk_div * (clk_low_cycle + clk_high_cycle)).
 */
typedef struct {
    dhc_encoding_mode_t encoding_mode; /**< Level or pulse width encoding */
    dhc_clock_edge_t tx_edge; /**< Internal CLK reference edge for TX in level encoding. Ignored in pulse width encoding. */
    dhc_clock_edge_t rx_edge; /**< Internal CLK reference edge for RX in level encoding. Ignored in pulse width encoding. */
    bool clk_output_en;       /**< Enable CLK pad output */
    bool clk_invert;          /**< Invert the internal CLK at the output pad */
    uint8_t clk_div;          /**< Predivider (>= 1). Predivided clock = bus_clk / clk_div. 0 is invalid. */
    uint8_t clk_low_cycle;    /**< Internal CLK low duration before pad inversion, in predivided clock cycles (>= 1). 0 is invalid. */
    uint8_t clk_high_cycle;   /**< Internal CLK high duration before pad inversion, in predivided clock cycles (>= 1). 0 is invalid. */
} dhc_clk_config_t;

/**
 * @brief DHC chip select configuration structure
 *
 */
typedef struct {
    bool cs_output_enable;          /**< Enable CS pad output */
    uint8_t cs_output_disable_point; /**< CS output is initially enabled and disabled after this many output clock cycles.
                                         CS output is re-enabled after cs_recover_link_num*8 output clock cycles. */
    uint8_t cs_recover_link_num;    /**< Number of devices per data line.
                                       CS output is re-enabled after cs_recover_link_num*8 output clock cycles. */
    uint8_t cs_wakeup_len;          /**< CS wakeup detection length in output clock cycles. Non-zero enables wakeup detect on the CS pin; a CS low longer than this value triggers a wakeup interrupt. */
    uint32_t cs_sel_dataline;       /**< CS line selection from d00-d31 by bit mask: bit0 for line0, bit1 for line1, etc. */
} dhc_cs_config_t;


#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief DHC reset transfer state
 *
 * Clears DMA requests, internal FIFOs, and counters. Bit auto-clears after reset completes.
 *
 * @param[in] dhc DHC base address
 */
static inline void dhc_trans_reset(DHC_Type *dhc)
{
    dhc->GLB_CFG0 |= DHC_GLB_CFG0_TRANS_RESET_MASK;
}

/**
 * @brief DHC set encoding mode
 *
 * @param[in] dhc DHC base address
 * @param[in] mode Encoding mode, @ref dhc_encoding_mode_t
 */
static inline void dhc_set_encoding_mode(DHC_Type *dhc, dhc_encoding_mode_t mode)
{
    dhc->GLB_CFG0 = (dhc->GLB_CFG0 & ~DHC_GLB_CFG0_MODE_CFG_MASK) | DHC_GLB_CFG0_MODE_CFG_SET(mode);
}

/**
 * @brief DHC software-triggered transfer start
 *
 * @param[in] dhc DHC base address
 * @param[in] clk_cnt Burst configuration: 0xFFFFFF for continuous transfer, otherwise the total bit count to transfer
 *            before the transfer ends automatically. The bit count must be a multiple of 8.
 */
static inline void dhc_trans_sw_start(DHC_Type *dhc, uint32_t clk_cnt)
{
    assert(clk_cnt == 0xFFFFFF || (clk_cnt & 0x7) == 0);
    dhc->TRANS_CFG = (dhc->TRANS_CFG & ~DHC_TRANS_CFG_BURST_CFG_MASK) | DHC_TRANS_CFG_BURST_CFG_SET(clk_cnt)
                    | DHC_TRANS_CFG_SW_START_MASK;
}

/**
 * @brief DHC enable or disable transfer trigger
 *
 * @param[in] dhc DHC base address
 * @param[in] enable true - enable trigger; false - disable trigger
 */
static inline void dhc_set_trans_trig_en(DHC_Type *dhc, bool enable)
{
    dhc->TRANS_CFG = (dhc->TRANS_CFG & ~DHC_TRANS_CFG_TRIGGER_ENABLE_MASK) | DHC_TRANS_CFG_TRIGGER_ENABLE_SET(enable);
}

/**
 * @brief DHC set transfer burst count
 *
 * Configures the burst length without triggering a transfer. Call @ref dhc_trans_sw_start to begin.
 *
 * @param[in] dhc DHC base address
 * @param[in] clk_cnt Burst configuration: 0xFFFFFF for continuous transfer, otherwise the total bit count to transfer
 *            before the transfer ends automatically. The bit count must be a multiple of 8.
 */
static inline void dhc_set_trans_burst(DHC_Type *dhc, uint32_t clk_cnt)
{
    assert(clk_cnt == 0xFFFFFF || (clk_cnt & 0x7) == 0);
    dhc->TRANS_CFG = (dhc->TRANS_CFG & ~DHC_TRANS_CFG_BURST_CFG_MASK) | DHC_TRANS_CFG_BURST_CFG_SET(clk_cnt);
}

/**
 * @brief DHC force clock output to a specific level
 *
 * Bypasses normal clock generation to manually drive the clock line.
 *
 * @param[in] dhc DHC base address
 * @param[in] force_en true - force clock output; false - normal clock operation
 * @param[in] clk_value true - force high level; false - force low level
 */
static inline void dhc_force_clk_output(DHC_Type *dhc, bool force_en, bool clk_value)
{
    dhc->CLK_CFG = (dhc->CLK_CFG & ~(DHC_CLK_CFG_FORCE_CLK_MASK | DHC_CLK_CFG_CLK_VALUE_MASK)) |
                   DHC_CLK_CFG_FORCE_CLK_SET(force_en) | DHC_CLK_CFG_CLK_VALUE_SET(clk_value);
}

/**
 * @brief DHC set CLK pad output polarity
 *
 * The internal CLK reference has a low phase followed by a high phase.
 * This API selects its polarity at the CLK output pad.
 *
 * @param[in] dhc DHC base address
 * @param[in] revert true - invert internal CLK at the pad; false - output internal CLK directly
 */
static inline void dhc_set_clk_revert(DHC_Type *dhc, bool revert)
{
    dhc->CLK_CFG = (dhc->CLK_CFG & ~(DHC_CLK_CFG_CLKO_POL_MASK)) | DHC_CLK_CFG_CLKO_POL_SET(revert);
}

/**
 * @brief DHC set CS-to-clock timing
 *
 * Values use the raw TIME_CFG field encoding and predivided clock cycles.
 * Clock edges refer to the internal CLK before output inversion.
 *
 * @param[in] dhc DHC base address
 * @param[in] cs2ck Initial clock counter value. The CS falling to clock rising delay is
 *                 (255 - cs2ck + clk_low) cycles. A non-zero value must exceed
 *                 clk_low + clk_high. 0 selects the default clk_low delay.
 *                 clk_low and clk_high are the encoded CLK_CFG field values.
 * @param[in] ck2cs Interval between CS rising and the end of the last clock falling edge
 */
static inline void dhc_set_cs_clk_timing(DHC_Type *dhc, uint8_t cs2ck, uint8_t ck2cs)
{
    dhc->TIME_CFG = (dhc->TIME_CFG & ~(DHC_TIME_CFG_CS2CK_MASK | DHC_TIME_CFG_CK2CS_MASK))
                   | DHC_TIME_CFG_CS2CK_SET(cs2ck) | DHC_TIME_CFG_CK2CS_SET(ck2cs);
}

/**
 * @brief DHC set data-to-clock timing
 *
 * Values use the raw TIME_CFG field encoding and predivided clock cycles.
 * Reference edges and their following half-periods refer to the internal CLK
 * before output inversion, with a low phase followed by a high phase.
 * Each delay must be less than the half clock cycle following its reference edge.
 * Call after dhc_config_clk_line to override reference edges and automatically calculated delays.
 *
 * @param[in] dhc DHC base address
 * @param[in] tx_d0_edge Internal CLK reference edge for TX in level encoding or data 0 in pulse width encoding
 * @param[in] ck2d0 Reference edge to TX output in level encoding or data 0 falling edge
 *                 in pulse width encoding. Range 0 to 127.
 * @param[in] rx_d1_edge Internal CLK reference edge for RX in level encoding or data 1 in pulse width encoding
 * @param[in] ck2d1 Reference edge to RX latch in level encoding or data 1 falling edge
 *                 in pulse width encoding. Range 0 to 127.
 */
static inline void dhc_set_data_clk_timing(DHC_Type *dhc, dhc_clock_edge_t tx_d0_edge, uint8_t ck2d0,
                                           dhc_clock_edge_t rx_d1_edge, uint8_t ck2d1)
{
    assert(ck2d0 <= DHC_TIME_CFG_CK2D0_GET(DHC_TIME_CFG_CK2D0_MASK));
    assert(ck2d1 <= DHC_TIME_CFG_CK2D1_GET(DHC_TIME_CFG_CK2D1_MASK));

    dhc->TIME_CFG = (dhc->TIME_CFG & ~(DHC_TIME_CFG_D0EDGE_MASK | DHC_TIME_CFG_CK2D0_MASK
                                     | DHC_TIME_CFG_D1EDGE_MASK | DHC_TIME_CFG_CK2D1_MASK))
                   | DHC_TIME_CFG_D0EDGE_SET(tx_d0_edge) | DHC_TIME_CFG_CK2D0_SET(ck2d0)
                   | DHC_TIME_CFG_D1EDGE_SET(rx_d1_edge) | DHC_TIME_CFG_CK2D1_SET(ck2d1);
}

/**
 * @brief DHC set data line polarity
 *
 * @param[in] dhc DHC base address
 * @param[in] bitmask data line selection by bit mask
 * @param[in] revert true - invert data polarity; false - normal polarity
 */
static inline void dhc_set_data_revert(DHC_Type *dhc, uint32_t bitmask, bool revert)
{
    dhc->DATA_POL = revert ? (dhc->DATA_POL | bitmask) : (dhc->DATA_POL & ~bitmask);
}

/**
 * @brief DHC set data line enable
 *
 * @param[in] dhc DHC base address
 * @param[in] bitmask data line selection by bit mask
 * @param[in] enable true - enable data line; false - disable data line
 */
static inline void dhc_set_data_enable(DHC_Type *dhc, uint32_t bitmask, bool enable)
{
    dhc->DATA_EN = enable ? (dhc->DATA_EN | bitmask) : (dhc->DATA_EN & ~bitmask);
}

/**
 * @brief DHC set data line direction
 *
 * @param[in] dhc DHC base address
 * @param[in] bitmask data line selection by bit mask
 * @param[in] output true - output; false - input
 */
static inline void dhc_set_data_dir(DHC_Type *dhc, uint32_t bitmask, bool output)
{
    dhc->DATA_OE = output ? (dhc->DATA_OE | bitmask) : (dhc->DATA_OE & ~bitmask);
}

/**
 * @brief DHC select CS signal source from data lines d00-d31
 *
 * Set non-zero bits to use the corresponding data line as the CS signal source.
 *
 * @note To receive data on CS, configure the selected data line with data_en high
 *       and data_oe low, and enable the CS pin loopback in the pad controller.
 *
 * @param[in] dhc DHC base address
 * @param[in] bitmask CS line selection from d00-d31 by bit mask
 */
static inline void dhc_select_cs_line(DHC_Type *dhc, uint32_t bitmask)
{
    dhc->CS_SEL = bitmask;
}

/**
 * @brief DHC set CS wakeup detection length
 *
 * When set to a non-zero value, the DHC monitors the CS pin and triggers a wakeup interrupt
 * if CS stays low for more than the configured number of output clock cycles.
 * Set to 0 to disable wakeup detection.
 *
 * @param[in] dhc DHC base address
 * @param[in] wakeup_len Wakeup detection threshold in output clock cycles. 0 disables wakeup detection.
 * @note To detect wakeup on CS, disable CS output (pad_oe_cs = 0) and enable the CS pull-up.
 */
static inline void dhc_set_cs_wakeup_len(DHC_Type *dhc, uint8_t wakeup_len)
{
    dhc->CS_CFG = (dhc->CS_CFG & ~DHC_CS_CFG_WAKEUP_LEN_MASK)
                  | DHC_CS_CFG_WAKEUP_LEN_SET(wakeup_len);
}

/**
 * @brief DHC set CS output enable or disable
 *
 * @param[in] dhc DHC base address
 * @param[in] enable true - drive CS pin as output; false - disable CS pin output
 */
static inline void dhc_set_cs_output_enable(DHC_Type *dhc, bool enable)
{
    dhc->CS_CFG = (dhc->CS_CFG & ~DHC_CS_CFG_PAD_OE_CS_MASK)
                  | DHC_CS_CFG_PAD_OE_CS_SET(enable);
}

/**
 * @brief DHC set CS output disable point and recovery device count
 *
 * CS output is initially enabled and is disabled after disable_point output clock cycles.
 * CS output is automatically re-enabled after recover_link_num * 8 output clock cycles.
 * To receive data on CS, enable the CS pin loopback in the pad controller.
 *
 * @param[in] dhc DHC base address
 * @param[in] disable_point CS output disable point in output clock cycles
 * @param[in] recover_link_num Number of devices per data line. CS output is re-enabled after recover_link_num * 8 output clock cycles
 */
static inline void dhc_set_cs_output_disable_recover_point(DHC_Type *dhc, uint8_t disable_point, uint8_t recover_link_num)
{
    dhc->CS_CFG = (dhc->CS_CFG & ~(DHC_CS_CFG_OE_DIS_POINT_MASK | DHC_CS_CFG_LINK_NUM_MASK))
                  | DHC_CS_CFG_OE_DIS_POINT_SET(disable_point)
                  | DHC_CS_CFG_LINK_NUM_SET(recover_link_num);
}

/**
 * @brief DHC enable interrupts
 *
 * @param[in] dhc DHC base address
 * @param[in] mask IRQ mask (OR of @ref dhc_irq_mask_t values)
 */
static inline void dhc_set_irq_enable(DHC_Type *dhc, uint32_t mask)
{
    dhc->IRQ_EN |= mask;
}

/**
 * @brief DHC disable interrupts
 *
 * @param[in] dhc DHC base address
 * @param[in] mask IRQ mask (OR of @ref dhc_irq_mask_t values)
 */
static inline void dhc_set_irq_disable(DHC_Type *dhc, uint32_t mask)
{
    dhc->IRQ_EN &= ~mask;
}

/**
 * @brief DHC get interrupt enable status
 *
 * @param[in] dhc DHC base address
 * @retval Interrupt enable mask (bits as @ref dhc_irq_mask_t)
 */
static inline uint32_t dhc_get_irq_enable_status(DHC_Type *dhc)
{
    return dhc->IRQ_EN;
}

/**
 * @brief DHC get interrupt status flags
 *
 * @param[in] dhc DHC base address
 * @retval Interrupt status flags (bits as @ref dhc_irq_mask_t)
 */
static inline uint32_t dhc_get_irq_status(DHC_Type *dhc)
{
    return dhc->IRQ_STS;
}

/**
 * @brief DHC clear interrupt flags
 *
 * Write 1 to clear the corresponding interrupt flag.
 *
 * @param[in] dhc DHC base address
 * @param[in] mask IRQ mask (OR of @ref dhc_irq_mask_t values)
 */
static inline void dhc_clear_irq_flag(DHC_Type *dhc, uint32_t mask)
{
    dhc->IRQ_STS = mask;
}

/**
 * @brief DHC write TX data register
 *
 * @param[in] dhc DHC base address
 * @param[in] txdata Data word to transmit
 */
static inline void dhc_set_txdata(DHC_Type *dhc, uint32_t txdata)
{
    dhc->TXDATA = txdata;
}

/**
 * @brief DHC read RX data register
 *
 * @param[in] dhc DHC base address
 * @return Received data word
 */
static inline uint32_t dhc_get_rxdata(DHC_Type *dhc)
{
    return dhc->RXDATA;
}

/**
 * @brief DHC get TX data register address (for DMA use)
 *
 * @param[in] dhc DHC base address
 * @return Address of the TX data register
 */
static inline uint32_t dhc_get_txdata_addr(DHC_Type *dhc)
{
    return (uint32_t)&dhc->TXDATA;
}

/**
 * @brief DHC get RX data register address (for DMA use)
 *
 * @param[in] dhc DHC base address
 * @return Address of the RX data register
 */
static inline uint32_t dhc_get_rxdata_addr(DHC_Type *dhc)
{
    return (uint32_t)&dhc->RXDATA;
}

/**
 * @brief DHC configure data lines
 *
 * Configures data line enable, direction, polarity, and bit order for all data lines.
 *
 * @param[in] dhc DHC base address
 * @param[in] config Pointer to data line configuration structure, @ref dhc_data_config_t
 */
void dhc_config_data_lines(DHC_Type *dhc, dhc_data_config_t *config);

/**
 * @brief DHC configure clock line
 *
 * Configures internal CLK low/high durations, divider, output enable, and pad polarity.
 * The internal CLK starts low, then goes high. Reference edges and durations are
 * specified before the CLK pad inversion selected by clk_invert.
 * Configures the encoding mode. Level encoding uses tx_edge and rx_edge.
 * Pulse width encoding fixes D0EDGE to falling and D1EDGE to rising.
 * In pulse width encoding, CK2D0 = 2 * floor(period / 6) - 1 and
 * CK2D1 = floor(period / 6) - 1, where period = clk_low_cycle + clk_high_cycle.
 * Pulse width encoding requires the low and high durations to differ by at most one cycle and period >= 6.
 * Both delays are 0 when level encoding is selected.
 * Call dhc_set_data_clk_timing afterwards to customize reference edges and data delays.
 *
 * @param[in] dhc DHC base address
 * @param[in] config Pointer to clock configuration structure, @ref dhc_clk_config_t
 */
void dhc_config_clk_line(DHC_Type *dhc, dhc_clk_config_t *config);

/**
 * @brief DHC configure chip select line
 *
 * Configures CS output enable, disable point, recover link number, wakeup length, and data line selection.
 *
 * @param[in] dhc DHC base address
 * @param[in] config Pointer to CS configuration structure, @ref dhc_cs_config_t
 */
void dhc_config_cs_line(DHC_Type *dhc, dhc_cs_config_t *config);

/**
 * @brief DHC configure DMA
 *
 * Configures TX/RX DMA enable and data format for DMA transfers.
 *
 * @param[in] dhc DHC base address
 * @param[in] config Pointer to DMA configuration structure, @ref dhc_dma_config_t
 */
void dhc_config_dma(DHC_Type *dhc, dhc_dma_config_t *config);


#ifdef __cplusplus
}
#endif
/**
 * @}
 */
#endif /* HPM_DHC_DRV_H */
