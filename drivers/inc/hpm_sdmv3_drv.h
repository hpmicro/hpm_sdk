/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#ifndef HPM_SDMV3_DRV_H
#define HPM_SDMV3_DRV_H

#include "hpm_common.h"
#include "hpm_soc_feature.h"
#include "hpm_sdmv3_regs.h"

/**
 * @brief SDMV3 APIs
 * @defgroup sdmv3_interface SDMv3 driver APIs
 * @ingroup sdmv3_interfaces
 * @{
 */

#define SUBSYS_COUNT (2U)
#define CHANNEL_COUNT_PER_SUBSYS (3U)
#define OUTPUT_CLOCK_COUNT (4U)
#define SDMV3_CHANNEL_COUNT (SUBSYS_COUNT * CHANNEL_COUNT_PER_SUBSYS)

/*
 * Channel related helper macros.
 * SDMv3 has 6 channels organized as 2 subsystems x 3 channels, the driver APIs
 * use the global channel index (0 - 5) directly, the subsystem index and the
 * channel index inside the subsystem are derived inside the driver.
 * The subsystem level registers (CTRL/INT_EN/STATUS) are shared by the 3 channels
 * inside the same subsystem, bit (ch % 3U) of the bitfield belongs to the channel
 */
#define SAMPLING_MODE_MASK (0x7U)
#define CHN_SAMPLING_MODE_SHIFT(ch) (((ch) % 3U) * 3U + SDMV3_SUBSYS_CTRL_CHMD_SHIFT)
#define CHN_SAMPLING_MODE_MASK(ch) (SAMPLING_MODE_MASK << CHN_SAMPLING_MODE_SHIFT(ch))

/* output clock source selection of the channel: CHn_CLK_SEL[3:0] in CTRL_MISC, n = ch % 3 */
#define CHN_CLK_SEL_SHIFT(ch) (((ch) % 3U) * 4U)
#define CHN_CLK_SEL_MASK(ch) (SDMV3_SUBSYS_CTRL_MISC_CH0_CLK_SEL_MASK << CHN_CLK_SEL_SHIFT(ch))

/* clock output enable of the channel: CLK_OUTPUT_EN[n] in CTRL, n = ch % 3 */
#define CHN_CLK_OUT_EN_SHIFT(ch) (((ch) % 3U) + SDMV3_SUBSYS_CTRL_CLK_OUTPUT_EN_SHIFT)
#define CHN_CLK_OUT_EN_MASK(ch) (0x1U << CHN_CLK_OUT_EN_SHIFT(ch))

#define CHN_ERR_MASK(ch) (0x1U << (SDMV3_SUBSYS_INT_EN_CHERR_SHIFT + ((ch) % 3U)))
#define CHN_DRY_MASK(ch) (0x1U << (SDMV3_SUBSYS_INT_EN_CHDRY_SHIFT + ((ch) % 3U)))
/* mask (gate) busy status of the channel: CHMSKBUSY[n] in the subsystem STATUS */
#define CHN_MSK_MASK(ch) (0x1U << (SDMV3_SUBSYS_STATUS_CHMSKBUSY_SHIFT + ((ch) % 3U)))

/* global channel index (0 - 5) to subsystem index / channel index inside the subsystem */
#define SDMV3_CH_TO_SUBSYS_IDX(ch) ((uint8_t) ((ch) / 3U))
#define SDMV3_CH_TO_IDX_IN_SUBSYS(ch) ((uint8_t) ((ch) % 3U))

typedef enum {
   sdmv3_sampling_rising_clk_edge = 0,
   sdmv3_sampling_every_clk_edge = 1,
   sdmv3_sampling_manchester_mode = 2,
   sdmv3_sampling_falling_clk_edge = 3,
   sdmv3_sampling_rising_two_clk_edge = 4,
   sdmv3_sampling_falling_two_clk_edge = 5
} sdmv3_sampling_mode_t;

typedef enum {
    sdmv3_filter_sinc1 = 0,
    sdmv3_filter_sinc2 = 1,
    sdmv3_filter_sinc3 = 2,
    sdmv3_filter_fast_sinc2 = 3
} sdmv3_filter_type_t;

typedef struct {
    uint8_t sampling_mode;            /**< sdmv3_sampling_mode_t */
    uint8_t clock_source;             /**< output clock index (0 - 3) used by the channel */
    bool enable_err_interrupt;        /**< channel error interrupt enable */
    bool enable_data_ready_interrupt; /**< channel data ready interrupt enable */
    bool enable_clock_output;         /**< true: output the selected clock source on the MCLK pin */
} sdmv3_channel_common_config_t;

/* amplitude detect config */
typedef struct {
    uint16_t high_threshold;             /**< high threshold */
    uint16_t zero_cross_threshold;       /**< zero threshold */
    uint16_t low_threshold;              /**< low threshold */
    uint16_t short_circuit_high_time_threshold; /**< max continuous high level count on the MDAT pin, only valid in clock master mode */
    uint16_t short_circuit_low_time_threshold;  /**< max continuous low level count on the MDAT pin, only valid in clock master mode */

    bool en_zero_cross_threshold;    /**< zero cross enable, not generate interrupt!! */
    bool en_link_detection_int;          /**< link detection interrupt enable */
    bool en_high_threshold_int;          /**< high threshold interrupt enable */
    bool en_low_threshold_int;           /**< low threshold interrupt enable */
    uint8_t filter_type;                 /**< sdmv3_filter_type_t */
    uint8_t oversampling_rate;           /**< 1 - 32 */
    uint8_t ignore_invalid_samples;      /**< invalid data according to filter type */
    bool enable;                         /**< comparator function enable */
} sdmv3_comparator_config_t;

/* sample data config */
typedef struct {
    uint8_t fifo_threshold;           /**< when the number of data in fifo > fifo_threshold will generate data ready signal, range 0 - 16 */
    uint8_t manchester_threshold  :7; /**< Manchester decode threshold, range 0 - 127 */
    uint8_t wdg_threshold         :8; /**< wdog to detect MCLK stop error */
    uint8_t sync_source                 :6; /**< sync signal source */
    uint8_t sync_signal_double_sync     :1; /**< true: double sync the sync signal before use (PWMSYNC) */
    uint8_t en_data_overflow_int        :1; /**< data overflow interrupt */
    uint8_t en_cic_data_saturation_int  :1; /**< data cic Calculate saturation interrupt */
    uint8_t en_data_ready_int           :1; /**< data ready interrupt enable */
    uint8_t fifo_clean_on_sync          :1; /**< fifo clean by hardware when fifo interrupt occurred */
    uint8_t wtsynaclr                   :1; /**< after sync event and data ready interrupt occurred, hardware clear sync event flag and stop receive data */
    uint8_t wtsynmclr                   :1; /**< software clear sync event flag and stop receive data */
    uint8_t wtsyncen                    :1; /**< after sync enevt, fill data into register/fifo */
    uint8_t output_32bit                :1; /**< output 32bit */
    uint8_t data_ready_flag_by_fifo     :1; /**< enable fifo */
    uint8_t enable                      :1; /**< data function enable */

    uint8_t filter_type;                 /**< sdmv3_filter_type_t */
    uint8_t output_offset;               /**< 16bit output mode need configure this */
    uint16_t oversampling_rate;          /**< 1-256, the register field value 0 means div-by-256 */
    uint8_t ignore_invalid_samples;      /**< invalid data according to filter type */
} sdmv3_filter_config_t;

typedef enum {
    sdmv3_gate_trig_type_level_high = 0,
    sdmv3_gate_trig_type_level_low,
    sdmv3_gate_trig_type_edge_rising,
    sdmv3_gate_trig_type_edge_falling,
} sdmv3_gate_trig_type_t;

/**
 * @brief channel gate (mask) config, shared by the hardware gate and the software gate
 * @note the hardware gate and the software gate are controlled independently and can
 *       be enabled at the same time, the final gating is the logical OR of the two;
 *       the hardware gate is triggered by the signal routed from trgmmux, the software
 *       gate is triggered by the software command (sdmv3_enable_channel_software_mask() /
 *       sdmv3_enable_channel_software_mask_by_mask()) and only supports
 *       sdmv3_gate_trig_type_level_high and sdmv3_gate_trig_type_edge_rising;
 *       SDFIFOCTRL[GATE_LV1PUL0] (level or edge trigger) is shared by the two gates,
 *       see the conflict checking rule in sdmv3_config_channel_hardware_gate() /
 *       sdmv3_config_channel_software_gate()
 */
typedef struct {
    sdmv3_gate_trig_type_t trig_type;   /* trigger type of the gate (GATE_LV1PUL0 + CIC_GATE_POL) */
    uint32_t gate_count;                /* gate sample count, range 4 - 65539 */
    uint16_t hardware_gate_source;      /* hardware gate only: gate signal source from trgmmux */
    bool stop_sample_by_gate_count;     /* true: gate cycle decided by gate_count; false: decided by the CIC decimation counter, keep aligned with normal PCM sampling */
    bool delete_tailing_samples;        /* true: delete the tailing samples specified by gate_count when the level gate exits, only effective for level trigger */
    bool enable;                        /* enable the selected gate function */
} sdmv3_gate_config_t;

typedef struct {
    bool enable_fifo_output_timestamp;     /* enable SDATA register output timestamp */
    bool enable_register_output_timestamp; /*  enable SDFIFO output timestamp */
    bool timestamp_output_subtract_delay;  /* false: calculation results output time; true: calculation results output time - the delay of filter time */
} sdmv3_filter_timestamp_config_t;

typedef enum {
    sdmv3_comparator_no_event = 0,
    sdmv3_comparator_event_out_high_threshold = SDMV3_SUBSYS_CH_SCST_CMPH_MASK,
    sdmv3_comparator_event_out_low_threshold = SDMV3_SUBSYS_CH_SCST_CMPL_MASK,
    sdmv3_comparator_event_hz = SDMV3_SUBSYS_CH_SCST_HZ_MASK,
    sdmv3_comparator_event_invalid_clk = SDMV3_SUBSYS_CH_SCST_MF_MASK,
    sdmv3_comparator_event_short_circuit = SDMV3_SUBSYS_CH_SCST_SC_MASK /**< input short circuit detected */
} sdmv3_comparator_event_t;

/*
 * The channel interrupt enable mask is a virtual global layout of the two per-subsystem
 * INT_EN registers: the mask is organized as two 8-bit windows, bits [7:0] are for
 * SUBSYS[0] (chn0 - chn2) and bits [15:8] are for SUBSYS[1] (chn3 - chn5); inside each
 * window, bits [3:0] are the error interrupt enables (CHERR, the lower 3 bits are used)
 * and bits [7:4] are the data ready interrupt enables (CHDRY, the lower 3 bits are used).
 * The driver splits the mask and writes it into the INT_EN register of the two subsystems.
 */
#define SUBSYS_INT_EN_WINDOW_SHIFT (8U)

/**
 * @brief channel interrupt enable mask, supports bitwise or operation
 * @note bit layout of the mask: bits [2:0] chn0 - chn2 error, bits [6:4] chn0 - chn2
 *       data ready, bits [10:8] chn3 - chn5 error, bits [14:12] chn3 - chn5 data ready
 */
typedef enum {
    sdmv3_chn0_error_mask = 0x1U << (SDMV3_SUBSYS_INT_EN_CHERR_SHIFT + 0U),
    sdmv3_chn1_error_mask = 0x1U << (SDMV3_SUBSYS_INT_EN_CHERR_SHIFT + 1U),
    sdmv3_chn2_error_mask = 0x1U << (SDMV3_SUBSYS_INT_EN_CHERR_SHIFT + 2U),
    sdmv3_chn3_error_mask = 0x1U << (SUBSYS_INT_EN_WINDOW_SHIFT + SDMV3_SUBSYS_INT_EN_CHERR_SHIFT + 0U),
    sdmv3_chn4_error_mask = 0x1U << (SUBSYS_INT_EN_WINDOW_SHIFT + SDMV3_SUBSYS_INT_EN_CHERR_SHIFT + 1U),
    sdmv3_chn5_error_mask = 0x1U << (SUBSYS_INT_EN_WINDOW_SHIFT + SDMV3_SUBSYS_INT_EN_CHERR_SHIFT + 2U),
    sdmv3_chn0_data_ready_mask = 0x1U << (SDMV3_SUBSYS_INT_EN_CHDRY_SHIFT + 0U),
    sdmv3_chn1_data_ready_mask = 0x1U << (SDMV3_SUBSYS_INT_EN_CHDRY_SHIFT + 1U),
    sdmv3_chn2_data_ready_mask = 0x1U << (SDMV3_SUBSYS_INT_EN_CHDRY_SHIFT + 2U),
    sdmv3_chn3_data_ready_mask = 0x1U << (SUBSYS_INT_EN_WINDOW_SHIFT + SDMV3_SUBSYS_INT_EN_CHDRY_SHIFT + 0U),
    sdmv3_chn4_data_ready_mask = 0x1U << (SUBSYS_INT_EN_WINDOW_SHIFT + SDMV3_SUBSYS_INT_EN_CHDRY_SHIFT + 1U),
    sdmv3_chn5_data_ready_mask = 0x1U << (SUBSYS_INT_EN_WINDOW_SHIFT + SDMV3_SUBSYS_INT_EN_CHDRY_SHIFT + 2U)
} sdmv3_channel_int_status_mask_t;

/**
 * @brief channel enable mask, supports bitwise or operation
 * @note bit n of the mask corresponds to the global channel n (0 - 5), the mask
 *       is written into the top level EN_SYNC[ChEn] by the driver
 */
typedef enum {
    sdmv3_chn0_mask = 1U << 0,
    sdmv3_chn1_mask = 1U << 1,
    sdmv3_chn2_mask = 1U << 2,
    sdmv3_chn3_mask = 1U << 3,
    sdmv3_chn4_mask = 1U << 4,
    sdmv3_chn5_mask = 1U << 5
} sdmv3_channel_mask_t;

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief sdmv3 enable global interrupt of all subsystems
 *
 * @param ptr SDMV3 base address
 * @param enable true for enable, false for disable
 */
static inline void sdmv3_enable_global_interrupt(SDMV3_Type *ptr, bool enable)
{
    for (uint8_t subsys = 0; subsys < SUBSYS_COUNT; subsys++) {
        if (enable) {
            ptr->SUBSYS[subsys].CTRL |= SDMV3_SUBSYS_CTRL_IE_MASK;
        } else {
            ptr->SUBSYS[subsys].CTRL &= ~SDMV3_SUBSYS_CTRL_IE_MASK;
        }
    }
}

/**
 * @brief sdmv3 enable channel
 *
 * @param ptr SDMV3 base address
 * @param ch_index channel index (0 - 5)
 * @param enable true for enable, false for disable
 */
static inline void sdmv3_enable_channel(SDMV3_Type *ptr, uint8_t ch_index, bool enable)
{
    if (enable) {
        ptr->EN_SYNC |= SDMV3_EN_SYNC_CHEN_SET(1U << ch_index);
    } else {
        ptr->EN_SYNC &= ~SDMV3_EN_SYNC_CHEN_SET(1U << ch_index);
    }
}

/**
 * @brief enable channels by the top level global enable (EN_SYNC)
 * @note the actual channel enable is the AND result of EN_SYNC[ChEn] and the
 *       subsystem level CTRL[CH_EN], the latter is all turned on by sdmv3_init()
 *       by default, so this API is the only runtime control of the channel enable;
 *       after reset EN_SYNC defaults to 0, user must enable the corresponding bits
 *       before any channel works
 *
 * @param ptr SDMV3 base address
 * @param ch_mask global channel mask, bit n for channel n, supports bitwise or operation
 * @param enable true for enable, false for disable
 */
static inline void sdmv3_enable_channel_by_mask(SDMV3_Type *ptr, uint32_t ch_mask, bool enable)
{
    if (enable) {
        ptr->EN_SYNC |= SDMV3_EN_SYNC_CHEN_SET(ch_mask);
    } else {
        ptr->EN_SYNC &= ~SDMV3_EN_SYNC_CHEN_SET(ch_mask);
    }
}

/**
 * @brief enable or disable the software mask (gate) of one channel
 * @note write 1 to trigger the software gate of the channel (SOFTMSK_SYNC)
 *
 * @param ptr SDMV3 base address
 * @param ch_index channel index (0 - 5)
 * @param enable true for enable the software mask, false for disable
 */
static inline void sdmv3_enable_channel_software_mask(SDMV3_Type *ptr, uint8_t ch_index, bool enable)
{
    if (enable) {
        ptr->SOFTMSK_SYNC |= SDMV3_SOFTMSK_SYNC_CHEN_SET(1U << ch_index);
    } else {
        ptr->SOFTMSK_SYNC &= ~SDMV3_SOFTMSK_SYNC_CHEN_SET(1U << ch_index);
    }
}

/**
 * @brief enable or disable the software mask (gate) of channels by mask
 * @note write 1 to trigger the software gate of the channels, useful to start or stop
 *       sampling on multiple channels at exactly the same time
 *
 * @param ptr SDMV3 base address
 * @param ch_mask global channel mask, bit n for channel n, supports bitwise or operation
 * @param enable true for enable the software mask, false for disable
 */
static inline void sdmv3_enable_channel_software_mask_by_mask(SDMV3_Type *ptr, uint32_t ch_mask, bool enable)
{
    if (enable) {
        ptr->SOFTMSK_SYNC |= SDMV3_SOFTMSK_SYNC_CHEN_SET(ch_mask);
    } else {
        ptr->SOFTMSK_SYNC &= ~SDMV3_SOFTMSK_SYNC_CHEN_SET(ch_mask);
    }
}



/**
 * @brief sdmv3 set channel sampling mode
 *
 * @param ptr SDMV3 base address
 * @param ch_index channel index (0 - 5)
 * @param mode sdmv3_sampling_mode_t
 */
static inline void sdmv3_set_channel_sampling_mode(SDMV3_Type *ptr, uint8_t ch_index, sdmv3_sampling_mode_t mode)
{
    ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch_index)].CTRL &= ~CHN_SAMPLING_MODE_MASK(ch_index);
    ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch_index)].CTRL |= mode << CHN_SAMPLING_MODE_SHIFT(ch_index);
}

/**
 * @brief sdmv3 enable channel interrupt
 *
 * @param ptr SDMV3 base address
 * @param mask sdmv3_channel_int_status_mask_t, support bitwise or operation
 */
static inline void sdmv3_enable_channel_interrupt(SDMV3_Type *ptr, uint32_t mask)
{
    uint32_t window_mask = SDMV3_SUBSYS_INT_EN_CHERR_MASK | SDMV3_SUBSYS_INT_EN_CHDRY_MASK;
    ptr->SUBSYS[0].INT_EN |= (mask & window_mask);
    ptr->SUBSYS[1].INT_EN |= ((mask >> SUBSYS_INT_EN_WINDOW_SHIFT) & window_mask);
}

/**
 * @brief get channel data ready status
 *
 * @param ptr SDMV3 base address
 * @param ch channel index (0 - 5)
 * @return true data ready
 * @return false not ready
 */
static inline bool sdmv3_get_channel_data_ready_status(SDMV3_Type *ptr, uint8_t ch)
{
    return (((ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch)].STATUS) & CHN_DRY_MASK(ch)) == CHN_DRY_MASK(ch));
}

/**
 * @brief get channel error status
 *
 * @param ptr SDMV3 base address
 * @param ch channel index (0 - 5)
 * @return true error occur
 * @return false no error
 */
static inline bool sdmv3_get_channel_data_error_status(SDMV3_Type *ptr, uint8_t ch)
{
    return (((ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch)].STATUS) & CHN_ERR_MASK(ch)) == CHN_ERR_MASK(ch));
}

/**
 * @brief get channel mask (gate) busy status
 *
 * @param ptr SDMV3 base address
 * @param ch channel index (0 - 5)
 * @return true the channel is in mask status (sampling is gated)
 * @return false not in mask status
 */
static inline bool sdmv3_get_channel_mask_busy_status(SDMV3_Type *ptr, uint8_t ch)
{
    return (((ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch)].STATUS) & CHN_MSK_MASK(ch)) == CHN_MSK_MASK(ch));
}

/**
 * @brief sdmv3 enable channel sample data function
 *
 * @param ptr SDMV3 base address
 * @param ch_index channel index (0 - 5)
 * @param enable true for enable, false for disable
 */
static inline void sdmv3_enable_channel_filter(SDMV3_Type *ptr, uint8_t ch_index, bool enable)
{
    if (enable) {
        ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch_index)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch_index)].SDCTRLP |= SDMV3_SUBSYS_CH_SDCTRLP_EN_MASK;
    } else {
        ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch_index)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch_index)].SDCTRLP &= ~SDMV3_SUBSYS_CH_SDCTRLP_EN_MASK;
    }
}

/**
 * @brief sdmv3 enable channel amplitude detect function
 *
 * @param ptr SDMV3 base address
 * @param ch_index channel index (0 - 5)
 * @param enable true for enable, false for disable
 */
static inline void sdmv3_enable_channel_comparator(SDMV3_Type *ptr, uint8_t ch_index, bool enable)
{
    if (enable) {
        ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch_index)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch_index)].SCCTRL |= SDMV3_SUBSYS_CH_SCCTRL_EN_MASK;
    } else {
        ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch_index)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch_index)].SCCTRL &= ~SDMV3_SUBSYS_CH_SCCTRL_EN_MASK;
    }
}

/**
 * @brief sdmv3 set channel's fifo threshold
 *
 * @param ptr SDMV3 base address
 * @param ch channel index (0 - 5)
 * @param threshold threshold value
 */
static inline void sdmv3_set_ch_fifo_threshold(SDMV3_Type *ptr, uint8_t ch, uint8_t threshold)
{
    ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch)].SDFIFOCTRL =
        (ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch)].SDFIFOCTRL & ~SDMV3_SUBSYS_CH_SDFIFOCTRL_THRSH_MASK)
        | SDMV3_SUBSYS_CH_SDFIFOCTRL_THRSH_SET(threshold);
}

/**
 * @brief sdmv3 get channel fifo threshold
 *
 * @param ptr SDMV3 base address
 * @param ch channel index (0 - 5)
 * @return uint8_t fifo threshold value
 */
static inline uint8_t sdmv3_get_ch_fifo_threshold(SDMV3_Type *ptr, uint8_t ch)
{
    return (uint8_t)(SDMV3_SUBSYS_CH_SDFIFOCTRL_THRSH_GET(ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch)].SDFIFOCTRL));
}

/**
 * @brief sdmv3 get channel filter status
 *
 * @param ptr SDMV3 base address
 * @param ch channel index (0 - 5)
 * @return uint32_t channel filter status register value
 */
static inline uint32_t sdmv3_get_channel_filter_status(SDMV3_Type *ptr, uint8_t ch)
{
    return ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch)].SDST;
}

/**
 * @brief sdmv3 channel check the first value in fifo is sample data
 *
 * @note this function is used when the channel filter output timestamp is enabled
 *
 * @param ptr SDMV3 base address
 * @param ch channel index (0 - 5)
 * @return bool true: the first value in FIFO is sample data; false: the first value in FIFO is timestamp
 */
static inline bool sdmv3_channel_filter_fifo_is_data(SDMV3_Type *ptr, uint8_t ch)
{
    return (bool)(SDMV3_SUBSYS_CH_SDST_SDFIFO_D0_T1_GET(ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch)].SDST));
}

/**
 * @brief sdmv3 channel check the value in SDATA register is sample data
 *
 * @note this function is used when the channel filter output timestamp is enabled
 *
 * @param ptr SDMV3 base address
 * @param ch channel index (0 - 5)
 * @return bool true: the value in SDATA register is sample data; false: the value in SDATA register is timestamp
 */
static inline bool sdmv3_channel_filter_register_is_data(SDMV3_Type *ptr, uint8_t ch)
{
    return (bool)(SDMV3_SUBSYS_CH_SDST_SDATA_D0_T1_GET(ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch)].SDST));
}

/**
 * @brief sdmv3 clean channel sample data status
 *
 * @param ptr SDMV3 base address
 * @param ch channel index (0 - 5)
 * @param mask status mask value
 */
static inline void sdmv3_clean_channel_filter_status(SDMV3_Type *ptr, uint8_t ch, uint32_t mask)
{
    ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch)].SDST = mask;
}

/**
 * @brief sdmv3 get channel data count in fifo
 *
 * @param ptr SDMV3 base address
 * @param ch channel index (0 - 5)
 * @return uint8_t data count
 */
static inline uint8_t sdmv3_get_channel_fifo_data_count(SDMV3_Type *ptr, uint8_t ch)
{
    return (uint8_t)(SDMV3_SUBSYS_CH_SDST_FILL_GET(ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch)].SDST));
}

/**
 * @brief sdmv3 get channel filter output 32bit data in fifo
 *
 * @param ptr SDMV3 base address
 * @param ch channel index (0 - 5)
 * @return int32_t data
 */
static inline int32_t sdmv3_get_channel_fifo_data(SDMV3_Type *ptr, uint8_t ch)
{
    return ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch)].SDFIFO;
}

/**
 * @brief sdmv3 get channel filter output 16bit data in fifo
 *
 * @note if outputting 16bit data, the data is located at the high bit of the register
 *
 * @param ptr SDMV3 base address
 * @param ch channel index (0 - 5)
 * @return int16_t data
 */
static inline int16_t sdmv3_get_channel_fifo_16bit_data(SDMV3_Type *ptr, uint8_t ch)
{
    return (int16_t)((ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch)].SDFIFO) >> 16);
}

/**
 * @brief sdmv3 get channel filter output data type
 *
 * @param ptr SDMV3 base address
 * @param ch channel index (0 - 5)
 * @return bool true: 32bit data; false: 16bit data
 */
static inline bool sdmv3_output_is_32bit_data(SDMV3_Type *ptr, uint8_t ch)
{
    return SDMV3_SUBSYS_CH_SDCTRLP_D32_GET(ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch)].SDCTRLP);
}

/**
 * @brief sdmv3 get channel input clock cycle count
 *
 * @param ptr SDMV3 base address
 * @param ch channel index (0 - 5)
 * @return uint8_t clock cycle count
 */
static inline uint8_t sdmv3_get_channel_clock_cycle_count(SDMV3_Type *ptr, uint8_t ch)
{
    return (uint8_t)(SDMV3_SUBSYS_CH_SDST_PERIOD_MCLK_GET(ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch)].SDST));
}

/**
 * @brief sdmv3 get channel comparator data
 *
 * @param ptr SDMV3 base address
 * @param ch channel index (0 - 5)
 * @return uint16_t comparator data
 */
static inline uint16_t sdmv3_get_channel_comparator_data(SDMV3_Type *ptr, uint8_t ch)
{
    return (uint16_t)(ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch)].SCAMP);
}

/**
 * @brief sdmv3 set channel comparator high threshold
 *
 * @param ptr SDMV3 base address
 * @param ch channel index (0 - 5)
 * @param value high threshold value
 */
static inline void sdmv3_set_channel_comparator_high_threshold(SDMV3_Type *ptr, uint8_t ch, uint16_t value)
{
    ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch)].SCHTL = value;
}

/**
 * @brief sdmv3 set channel comparator zero crossing threshold
 *
 * @param ptr SDMV3 base address
 * @param ch channel index (0 - 5)
 * @param value zero crossing threshold value
 */
static inline void sdmv3_set_channel_comparator_zero_crossing_threshold(SDMV3_Type *ptr, uint8_t ch, uint16_t value)
{
    ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch)].SCHTLZ = value;
}

/**
 * @brief sdmv3 set channel comparator low threshold
 *
 * @param ptr SDMV3 base address
 * @param ch channel index (0 - 5)
 * @param value low threshold value
 */
static inline void sdmv3_set_channel_comparator_low_threshold(SDMV3_Type *ptr, uint8_t ch, uint16_t value)
{
    ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch)].SCLLT = value;
}

/**
 * @brief sdmv3 get channel comparator status register value
 *
 * @param ptr SDMV3 base address
 * @param ch channel index (0 - 5)
 * @return uint32_t channel comparator status register value
 */
static inline uint32_t sdmv3_get_channel_comparator_status(SDMV3_Type *ptr, uint8_t ch)
{
    return ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch)].SCST;
}

/**
 * @brief sdmv3 clean channel amplitude detect status
 *
 * @param ptr SDMV3 base address
 * @param ch channel index (0 - 5)
 * @param mask status mask value
 */
static inline void sdmv3_clean_channel_comparator_status(SDMV3_Type *ptr, uint8_t ch, uint32_t mask)
{
    ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch)].SCST = mask;
}

/**
 * @brief sdmv3 init module
 * @note all the channels and the software masks are disabled, the top level common
 *       part and both subsystems are software reset, the MCLK/MDAT input pins of
 *       all the channels are double synced by default, and the subsystem level
 *       channel enables (CTRL[CH_EN]) are all turned on so that the channels are
 *       only controlled by the top level EN_SYNC at runtime
 *
 * @param ptr SDMV3 base address
 */
void sdmv3_init(SDMV3_Type *ptr);

/**
 * @brief sdmv3 get channel common setting
 *
 * @param ptr SDMV3 base address
 * @param config sdmv3_channel_common_config_t
 */
void sdmv3_get_channel_common_setting(SDMV3_Type *ptr, sdmv3_channel_common_config_t *config);

/**
 * @brief sdmv3 config channel's common setting (sampling mode, serial clock, interrupts)
 * @note when enable_clock_output is true, the channel works in clock master mode and
 *       outputs the clock selected by clock_source on its MCLK pin, and the
 *       sampling mode is limited to sdmv3_sampling_rising_clk_edge /
 *       sdmv3_sampling_falling_clk_edge; configure the output clock generator by
 *       sdmv3_config_output_clock() first
 *
 * @param ptr SDMV3 base address
 * @param ch_index channel index (0 - 5)
 * @param config sdmv3_channel_common_config_t
 * @retval hpm_stat_t status_success only if it succeeds
 */
hpm_stat_t sdmv3_config_channel_common_setting(SDMV3_Type *ptr, uint8_t ch_index, sdmv3_channel_common_config_t *config);

/**
 * @brief sdmv3 get channel default filter config
 *
 * @param ptr SDMV3 base address
 * @param filter_config sdmv3_filter_config_t
 */
void sdmv3_get_channel_default_filter_config(SDMV3_Type *ptr, sdmv3_filter_config_t *filter_config);

/**
 * @brief sdmv3 config channel filter
 *
 * @param ptr SDMV3 base address
 * @param ch_index channel index (0 - 5)
 * @param filter_config sdmv3_filter_config_t
 *
 * @retval hpm_stat_t status_success if the filter is configured; status_invalid_argument if the ch_index
 *         is out of range or the oversampling_rate is not in the range of 1 - 256
 */
hpm_stat_t sdmv3_config_channel_filter(SDMV3_Type *ptr, uint8_t ch_index, sdmv3_filter_config_t *filter_config);

/**
 * @brief sdmv3 get channel default comparator config
 *
 * @param ptr SDMV3 base address
 * @param cmp_config sdmv3_comparator_config_t
 */
void sdmv3_get_channel_default_comparator_config(SDMV3_Type *ptr, sdmv3_comparator_config_t *cmp_config);

/**
 * @brief sdmv3 config channel comparator
 *
 * @param ptr SDMV3 base address
 * @param ch_index channel index (0 - 5)
 * @param cmp_config sdmv3_comparator_config_t
 *
 * @retval hpm_stat_t status_success if the comparator is configured; status_invalid_argument if the ch_index
 *         is out of range or the oversampling_rate is not in the range of 1 - 32
 */
hpm_stat_t sdmv3_config_channel_comparator(SDMV3_Type *ptr, uint8_t ch_index, sdmv3_comparator_config_t *cmp_config);

/**
 * @brief sdmv3 receive one filter data
 *
 * @note the data is read form 32bit register. if set data_len_in_bytes = 2;
 * it will return higher 2 bytes data from register.
 *
 * @param ptr SDMV3 base address
 * @param ch_index channel index (0 - 5)
 * @param using_fifo true for getting data from fifo, false for getting data from register
 * @param data data buff
 * @param data_len_in_bytes output data len in bytes, support 4 bytes or 2 bytes
 * @retval hpm_stat_t status_success only if it succeeds
 */
hpm_stat_t sdmv3_receive_one_filter_data(SDMV3_Type *ptr, uint8_t ch_index, bool using_fifo, int8_t *data, uint8_t data_len_in_bytes);

/**
 * @brief sdmv3 receive filter data
 *
 * @note the data is read form 32bit register. if set data_len_in_bytes = 2;
 * it will return higher 2 bytes data from register.
 *
 * @param ptr SDMV3 base address
 * @param ch_index channel index (0 - 5)
 * @param using_fifo true for getting data from fifo, false for getting data from register
 * @param data data buff
 * @param count data count
 * @param data_len_in_bytes output data len in bytes, support 4 bytes or 2 bytes
 * @retval hpm_stat_t status_success only if it succeeds
 */
hpm_stat_t sdmv3_receive_filter_data(SDMV3_Type *ptr, uint8_t ch_index, bool using_fifo, int8_t *data, uint32_t count, uint8_t data_len_in_bytes);

/**
 * @brief sdmv3 config the hardware gate (mask) of the channel, triggered by the trgmmux signal
 * @note SDFIFOCTRL[GATE_LV1PUL0] (level or edge trigger) is shared by the hardware gate
 *       and the software gate: if this call would flip its current value while the
 *       software gate is enabled, status_invalid_argument is returned; disable the
 *       software gate first (sdmv3_enable_channel_software_gate(ptr, ch, false)) or
 *       use the same trigger family (level or edge) to reconfigure
 *
 * @param ptr SDMV3 base address
 * @param ch_index channel index (0 - 5)
 * @param gate_config sdmv3_gate_config_t
 * @retval hpm_stat_t status_success only if it succeeds
 */
hpm_stat_t sdmv3_config_channel_hardware_gate(SDMV3_Type *ptr, uint8_t ch_index, sdmv3_gate_config_t *gate_config);

/**
 * @brief sdmv3 config the software gate (mask) of the channel, triggered by the software command
 * @note the software gate only supports sdmv3_gate_trig_type_level_high and
 *       sdmv3_gate_trig_type_edge_rising trigger types (the polarity is fixed by hardware);
 *       SDFIFOCTRL[GATE_LV1PUL0] (level or edge trigger) is shared by the hardware gate
 *       and the software gate: if this call would flip its current value while the
 *       hardware gate is enabled, status_invalid_argument is returned; disable the
 *       hardware gate first (sdmv3_enable_channel_hardware_gate(ptr, ch, false)) or
 *       use the same trigger family (level or edge) to reconfigure
 *
 * @param ptr SDMV3 base address
 * @param ch_index channel index (0 - 5)
 * @param gate_config sdmv3_gate_config_t
 * @retval hpm_stat_t status_success only if it succeeds
 */
hpm_stat_t sdmv3_config_channel_software_gate(SDMV3_Type *ptr, uint8_t ch_index, sdmv3_gate_config_t *gate_config);

/**
 * @brief sdmv3 enable channel hardware gate (mask) function (SDCTRLE[CIC_GATE_EN])
 * @note disabling the hardware gate here is the precondition to reconfigure the shared
 *       SDFIFOCTRL[GATE_LV1PUL0] bit with a different trigger family when the software
 *       gate is being configured
 *
 * @param ptr SDMV3 base address
 * @param ch_index channel index (0 - 5)
 * @param enable true for enable, false for disable
 */
static inline void sdmv3_enable_channel_hardware_gate(SDMV3_Type *ptr, uint8_t ch_index, bool enable)
{
    if (enable) {
        ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch_index)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch_index)].SDCTRLE |= SDMV3_SUBSYS_CH_SDCTRLE_CIC_GATE_EN_MASK;
    } else {
        ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch_index)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch_index)].SDCTRLE &= ~SDMV3_SUBSYS_CH_SDCTRLE_CIC_GATE_EN_MASK;
    }
}

/**
 * @brief sdmv3 enable channel software gate (mask) function (SDCTRLE[CIC_SGATE_EN])
 * @note disabling the software gate here is the precondition to reconfigure the shared
 *       SDFIFOCTRL[GATE_LV1PUL0] bit with a different trigger family when the hardware
 *       gate is being configured
 *
 * @param ptr SDMV3 base address
 * @param ch_index channel index (0 - 5)
 * @param enable true for enable, false for disable
 */
static inline void sdmv3_enable_channel_software_gate(SDMV3_Type *ptr, uint8_t ch_index, bool enable)
{
    if (enable) {
        ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch_index)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch_index)].SDCTRLE |= SDMV3_SUBSYS_CH_SDCTRLE_CIC_SGATE_EN_MASK;
    } else {
        ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch_index)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch_index)].SDCTRLE &= ~SDMV3_SUBSYS_CH_SDCTRLE_CIC_SGATE_EN_MASK;
    }
}

/**
 * @brief sdmv3 config channel sample timestamp function
 *
 * @param ptr SDMV3 base address
 * @param ch_index channel index (0 - 5)
 * @param timestamp_config sdmv3_filter_timestamp_config_t
 */
void sdmv3_config_channel_filter_timestamp(SDMV3_Type *ptr, uint8_t ch_index, sdmv3_filter_timestamp_config_t *timestamp_config);

/**
 * @brief config one output clock generator by the target frequency
 * @note the output clock is generated from the SDMV3 core clock:
 *       out_clk = core_clk / (2 * (DIV_RATIO + 1)), this API derives the
 *       division ratio from src_freq / out_freq and returns status_invalid_argument
 *       if the target frequency cannot be reached exactly
 *
 * @param ptr SDMV3 base address
 * @param clk_index output clock index, 0 - 3
 * @param src_freq SDMV3 core clock frequency in Hz
 * @param out_freq target output clock frequency in Hz
 * @param enable true to enable the clock generator
 * @retval hpm_stat_t status_success only if it succeeds
 */
hpm_stat_t sdmv3_config_output_clock(SDMV3_Type *ptr, uint8_t clk_index, uint32_t src_freq, uint32_t out_freq, bool enable);

/**
 * @}
 */

#ifdef __cplusplus
}
#endif

#endif /* HPM_SDMV3_DRV_H */
