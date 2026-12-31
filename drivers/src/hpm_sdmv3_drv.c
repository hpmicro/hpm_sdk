/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include "hpm_sdmv3_drv.h"

#ifndef HPM_SDMV3_DRV_RETRY_COUNT
#define HPM_SDMV3_DRV_RETRY_COUNT (5000U)
#endif

void sdmv3_init(SDMV3_Type *ptr)
{
    ptr->EN_SYNC &= ~SDMV3_EN_SYNC_CHEN_MASK;
    ptr->SOFTMSK_SYNC &= ~SDMV3_SOFTMSK_SYNC_CHEN_MASK;

    ptr->CTRL_SYNC |= SDMV3_CTRL_SYNC_SFTRST_MASK; /* software reset the common part */
    ptr->CTRL_SYNC &= ~SDMV3_CTRL_SYNC_SFTRST_MASK;

    for (uint8_t subsys = 0; subsys < SUBSYS_COUNT; subsys++) {
        /* double sync the MCLK/MDAT input pins of all the channels inside the subsystem by default
         * the subsystem level channel enables are all turned on, the channels are controlled by
         * the top level EN_SYNC at runtime (the actual enable is the AND result of both levels)
         */

        ptr->SUBSYS[subsys].CTRL = 0;
        ptr->SUBSYS[subsys].INT_EN = 0;
        ptr->SUBSYS[subsys].CTRL_MISC = 0;
        ptr->SUBSYS[subsys].SOFTMSK_SYNC = 0;


        ptr->SUBSYS[subsys].CTRL |= SDMV3_SUBSYS_CTRL_SFTRST_MASK;
        ptr->SUBSYS[subsys].CTRL &= ~SDMV3_SUBSYS_CTRL_SFTRST_MASK;


        ptr->SUBSYS[subsys].CTRL =  SDMV3_SUBSYS_CTRL_CH_EN_MASK
                                  | SDMV3_SUBSYS_CTRL_SYNC_MCLK_MASK
                                  | SDMV3_SUBSYS_CTRL_SYNC_MDAT_MASK;
    }
}

hpm_stat_t sdmv3_config_output_clock(SDMV3_Type *ptr, uint8_t clk_index, uint32_t src_freq, uint32_t out_freq, bool enable)
{
    if ((clk_index >= OUTPUT_CLOCK_COUNT) || (out_freq == 0U) || (src_freq < (2U * out_freq))) {
        return status_invalid_argument;
    }

    uint32_t denominator = 2U * out_freq;
    uint32_t div_ratio = src_freq / denominator - 1U;

    if (((src_freq % denominator) != 0U)
        || (div_ratio > (SDMV3_MSTCLK_CTRL_DIV_RATIO_MASK >> SDMV3_MSTCLK_CTRL_DIV_RATIO_SHIFT))) {
        return status_invalid_argument;
    }

    ptr->MSTCLK_CTRL[clk_index] = SDMV3_MSTCLK_CTRL_CLKEN_SET(enable)
                                | SDMV3_MSTCLK_CTRL_DIV_RATIO_SET(div_ratio);

    return status_success;
}

void sdmv3_get_channel_common_setting(SDMV3_Type *ptr, sdmv3_channel_common_config_t *config)
{
    (void) ptr;
    config->sampling_mode = sdmv3_sampling_rising_clk_edge;
    config->enable_err_interrupt = false;
    config->enable_data_ready_interrupt = false;
    config->enable_clock_output = false;
    config->clock_source = 0;
}

hpm_stat_t sdmv3_config_channel_common_setting(SDMV3_Type *ptr, uint8_t ch_index, sdmv3_channel_common_config_t *config)
{
    uint8_t subsys = SDMV3_CH_TO_SUBSYS_IDX(ch_index);

    if (ch_index >= SDMV3_CHANNEL_COUNT) {
        return status_invalid_argument;
    }


    if (config->clock_source >= OUTPUT_CLOCK_COUNT) {
        return status_invalid_argument;
    }

    /* hardware limitation: only the single edge sampling modes are supported when the clock is output */
    if (config->enable_clock_output
        && (config->sampling_mode != sdmv3_sampling_rising_clk_edge)
        && (config->sampling_mode != sdmv3_sampling_falling_clk_edge)) {
        return status_invalid_argument;
    }

    if (config->enable_err_interrupt) {
        ptr->SUBSYS[subsys].INT_EN |= CHN_ERR_MASK(ch_index);
    } else {
        ptr->SUBSYS[subsys].INT_EN &= ~CHN_ERR_MASK(ch_index);
    }

    if (config->enable_data_ready_interrupt) {
        ptr->SUBSYS[subsys].INT_EN |= CHN_DRY_MASK(ch_index);
    } else {
        ptr->SUBSYS[subsys].INT_EN &= ~CHN_DRY_MASK(ch_index);
    }

    /* select the output clock source used by the channel (CHn_CLK_SEL) */
    ptr->SUBSYS[subsys].CTRL_MISC = (ptr->SUBSYS[subsys].CTRL_MISC & ~CHN_CLK_SEL_MASK(ch_index))
                                  | ((uint32_t) config->clock_source << CHN_CLK_SEL_SHIFT(ch_index));

    /* sampling mode (CHMD) and clock output enable (CLK_OUTPUT_EN) */
    ptr->SUBSYS[subsys].CTRL = (ptr->SUBSYS[subsys].CTRL
                                & ~(CHN_SAMPLING_MODE_MASK(ch_index) | CHN_CLK_OUT_EN_MASK(ch_index)))
                             | ((uint32_t) config->sampling_mode << CHN_SAMPLING_MODE_SHIFT(ch_index))
                             | ((uint32_t) config->enable_clock_output << CHN_CLK_OUT_EN_SHIFT(ch_index));

    return status_success;
}

void sdmv3_get_channel_default_filter_config(SDMV3_Type *ptr, sdmv3_filter_config_t *filter_config)
{
    (void) ptr;
    filter_config->fifo_threshold = 7;  /* the number of data in fifo > fifo_threshold generate data ready signal */
    filter_config->manchester_threshold = 0;
    filter_config->wdg_threshold = 255;
    filter_config->en_data_overflow_int = 1;
    filter_config->en_cic_data_saturation_int = 1;
    filter_config->en_data_ready_int = 1;
    filter_config->sync_source = 0;
    filter_config->fifo_clean_on_sync = 0;
    filter_config->wtsynaclr = 0;
    filter_config->wtsynmclr = 0;
    filter_config->wtsyncen = 0;
    filter_config->output_32bit = 1;
    filter_config->data_ready_flag_by_fifo = 1;
    filter_config->enable = 1;

    filter_config->filter_type = sdmv3_filter_sinc1;
    filter_config->sync_signal_double_sync = false;
    filter_config->output_offset = 0;
    filter_config->oversampling_rate = 32; /**< 1-256, the register field value 0 means div-by-256 */
    filter_config->ignore_invalid_samples = 0;
}

void sdmv3_get_channel_default_comparator_config(SDMV3_Type *ptr, sdmv3_comparator_config_t *cmp_config)
{
    (void) ptr;
    cmp_config->high_threshold = 0xffff;
    cmp_config->zero_cross_threshold = 0xffff;
    cmp_config->low_threshold = 0x0;
    cmp_config->short_circuit_high_time_threshold = 0xffff;
    cmp_config->short_circuit_low_time_threshold = 0xffff;

    cmp_config->en_zero_cross_threshold = false;
    cmp_config->en_link_detection_int = false;
    cmp_config->en_high_threshold_int = false;
    cmp_config->en_low_threshold_int = false;
    cmp_config->filter_type = sdmv3_filter_sinc1;
    cmp_config->oversampling_rate = 32; /**< 1-32 */
    cmp_config->ignore_invalid_samples = 0;
    cmp_config->enable = true;
}

hpm_stat_t sdmv3_config_channel_filter(SDMV3_Type *ptr, uint8_t ch_index, sdmv3_filter_config_t *filter_config)
{
    if ((ch_index >= SDMV3_CHANNEL_COUNT)
        || (filter_config->oversampling_rate == 0U) || (filter_config->oversampling_rate > 256U)) {
        return status_invalid_argument;
    }

    uint8_t subsys = SDMV3_CH_TO_SUBSYS_IDX(ch_index);
    uint8_t ch = SDMV3_CH_TO_IDX_IN_SUBSYS(ch_index);

    /* fifo setting */
    ptr->SUBSYS[subsys].CH[ch].SDFIFOCTRL = (ptr->SUBSYS[subsys].CH[ch].SDFIFOCTRL & ~SDMV3_SUBSYS_CH_SDFIFOCTRL_THRSH_MASK)
                                            | SDMV3_SUBSYS_CH_SDFIFOCTRL_THRSH_SET(filter_config->fifo_threshold);

    ptr->SUBSYS[subsys].CH[ch].SDCTRLE &= ~(SDMV3_SUBSYS_CH_SDCTRLE_SGD_ORDR_MASK
                                            | SDMV3_SUBSYS_CH_SDCTRLE_PWMSYNC_MASK
                                            | SDMV3_SUBSYS_CH_SDCTRLE_CIC_SCL_MASK
                                            | SDMV3_SUBSYS_CH_SDCTRLE_CIC_DEC_RATIO_MASK
                                            | SDMV3_SUBSYS_CH_SDCTRLE_IGN_INI_SAMPLES_MASK);

    ptr->SUBSYS[subsys].CH[ch].SDCTRLE |= SDMV3_SUBSYS_CH_SDCTRLE_SGD_ORDR_SET(filter_config->filter_type)
                                            | SDMV3_SUBSYS_CH_SDCTRLE_PWMSYNC_SET(filter_config->sync_signal_double_sync)
                                            | SDMV3_SUBSYS_CH_SDCTRLE_CIC_SCL_SET(filter_config->output_offset)
                                            | SDMV3_SUBSYS_CH_SDCTRLE_CIC_DEC_RATIO_SET(filter_config->oversampling_rate)
                                            | SDMV3_SUBSYS_CH_SDCTRLE_IGN_INI_SAMPLES_SET(filter_config->ignore_invalid_samples);

    ptr->SUBSYS[subsys].CH[ch].SDCTRLP = SDMV3_SUBSYS_CH_SDCTRLP_MANCH_THR_SET(filter_config->manchester_threshold)
                                            | SDMV3_SUBSYS_CH_SDCTRLP_WDOG_THR_SET(filter_config->wdg_threshold)
                                            | SDMV3_SUBSYS_CH_SDCTRLP_DFFOVIE_SET(filter_config->en_data_overflow_int)
                                            | SDMV3_SUBSYS_CH_SDCTRLP_DSATIE_SET(filter_config->en_cic_data_saturation_int)
                                            | SDMV3_SUBSYS_CH_SDCTRLP_DRIE_SET(filter_config->en_data_ready_int)
                                            | SDMV3_SUBSYS_CH_SDCTRLP_SYNCSEL_SET(filter_config->sync_source)
                                            | SDMV3_SUBSYS_CH_SDCTRLP_FFSYNCCLREN_SET(filter_config->fifo_clean_on_sync)
                                            | SDMV3_SUBSYS_CH_SDCTRLP_WTSYNACLR_SET(filter_config->wtsynaclr)
                                            | SDMV3_SUBSYS_CH_SDCTRLP_WTSYNMCLR_SET(filter_config->wtsynmclr)
                                            | SDMV3_SUBSYS_CH_SDCTRLP_WTSYNCEN_SET(filter_config->wtsyncen)
                                            | SDMV3_SUBSYS_CH_SDCTRLP_D32_SET(filter_config->output_32bit)
                                            | SDMV3_SUBSYS_CH_SDCTRLP_DR_OPT_SET(filter_config->data_ready_flag_by_fifo);

    ptr->SUBSYS[subsys].CH[ch].SDCTRLP |= SDMV3_SUBSYS_CH_SDCTRLP_EN_SET(filter_config->enable);

    return status_success;
}

hpm_stat_t sdmv3_config_channel_comparator(SDMV3_Type *ptr, uint8_t ch_index, sdmv3_comparator_config_t *cmp_config)
{
    if ((ch_index >= SDMV3_CHANNEL_COUNT)
        || (cmp_config->oversampling_rate == 0U) || (cmp_config->oversampling_rate > 32U)) {
        return status_invalid_argument;
    }

    uint8_t subsys = SDMV3_CH_TO_SUBSYS_IDX(ch_index);
    uint8_t ch = SDMV3_CH_TO_IDX_IN_SUBSYS(ch_index);

    ptr->SUBSYS[subsys].CH[ch].SCHTL = cmp_config->high_threshold;
    ptr->SUBSYS[subsys].CH[ch].SCLLT = cmp_config->low_threshold;
    ptr->SUBSYS[subsys].CH[ch].SCHTLZ = cmp_config->zero_cross_threshold;

    /* short circuit detection: only valid in clock master mode, reported by the SCST.SC
     * status bit (sdmv3_comparator_event_short_circuit) */
    ptr->SUBSYS[subsys].CH[ch].SDCTRL = SDMV3_SUBSYS_CH_SDCTRL_SCNTL_SET(cmp_config->short_circuit_low_time_threshold)
                                            | SDMV3_SUBSYS_CH_SDCTRL_SCNTH_SET(cmp_config->short_circuit_high_time_threshold);

    ptr->SUBSYS[subsys].CH[ch].SCCTRL = SDMV3_SUBSYS_CH_SCCTRL_HZ_EN_SET(cmp_config->en_zero_cross_threshold)
                                            | SDMV3_SUBSYS_CH_SCCTRL_LD_IE_SET(cmp_config->en_link_detection_int)
                                            | SDMV3_SUBSYS_CH_SCCTRL_HL_IE_SET(cmp_config->en_high_threshold_int)
                                            | SDMV3_SUBSYS_CH_SCCTRL_LL_IE_SET(cmp_config->en_low_threshold_int)
                                            | SDMV3_SUBSYS_CH_SCCTRL_SGD_ORDR_SET(cmp_config->filter_type)
                                            | SDMV3_SUBSYS_CH_SCCTRL_CIC_DEC_RATIO_SET(cmp_config->oversampling_rate)
                                            | SDMV3_SUBSYS_CH_SCCTRL_IGN_INI_SAMPLES_SET(cmp_config->ignore_invalid_samples);

    ptr->SUBSYS[subsys].CH[ch].SCCTRL |= SDMV3_SUBSYS_CH_SCCTRL_EN_SET(cmp_config->enable);

    return status_success;
}

hpm_stat_t sdmv3_receive_one_filter_data(SDMV3_Type *ptr, uint8_t ch_index, bool using_fifo, int8_t *data, uint8_t data_len_in_bytes)
{
    uint32_t retry = 0;
    int32_t output;

    if (ch_index >= SDMV3_CHANNEL_COUNT) {
        return status_invalid_argument;
    }


    /* support output 16bit or 32bit data */
    assert(data_len_in_bytes == 2 || data_len_in_bytes == 4);

    while (!sdmv3_get_channel_data_ready_status(ptr, ch_index)) {
        if (retry > HPM_SDMV3_DRV_RETRY_COUNT) {
            break;
        }
        retry++;
    }

    if (retry > HPM_SDMV3_DRV_RETRY_COUNT) {
        return status_timeout;
    }

    if (using_fifo) {
        output = ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch_index)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch_index)].SDFIFO;
    } else {
        output = ptr->SUBSYS[SDMV3_CH_TO_SUBSYS_IDX(ch_index)].CH[SDMV3_CH_TO_IDX_IN_SUBSYS(ch_index)].SDATA;
    }

    if  (data_len_in_bytes == 4) {
        *((int32_t *)data) = output;
    } else if (data_len_in_bytes == 2) {
        /* When outputting 16 bit data, the data is located at the high bit of the register */
        *((int16_t *)data) = (int16_t)(output >> 16); /* get valid data bits */
    }

    return status_success;
}

hpm_stat_t sdmv3_receive_filter_data(SDMV3_Type *ptr, uint8_t ch_index, bool using_fifo, int8_t *data, uint32_t count, uint8_t data_len_in_bytes)
{
    for (uint32_t i = 0; i < count; i++) {
        if (status_success != sdmv3_receive_one_filter_data(ptr, ch_index, using_fifo, data, data_len_in_bytes)) {
            return status_fail;
        }

        for (uint8_t j = 0; j < data_len_in_bytes; j++) {
            data++;
        }
    }
    return status_success;
}

/*
 * GATE_LV1PUL0 (level or edge trigger) is one physical bit shared by the hardware gate
 * and the software gate, flipping it changes the trigger interpretation of both paths:
 * the flip is only allowed while the other gate path is disabled, otherwise the enabled
 * gate would be broken silently
 */
static hpm_stat_t sdmv3_gate_check_lv1pul0_conflict(SDMV3_Type *ptr, uint8_t subsys, uint8_t ch,
                                                    bool is_level_trigger, bool config_for_hardware)
{
    uint32_t other_gate_en_mask = config_for_hardware ? SDMV3_SUBSYS_CH_SDCTRLE_CIC_SGATE_EN_MASK
                                                      : SDMV3_SUBSYS_CH_SDCTRLE_CIC_GATE_EN_MASK;
    bool other_gate_enabled = ((ptr->SUBSYS[subsys].CH[ch].SDCTRLE & other_gate_en_mask) != 0U);
    bool current_level_trigger = ((ptr->SUBSYS[subsys].CH[ch].SDFIFOCTRL
                                   & SDMV3_SUBSYS_CH_SDFIFOCTRL_GATE_LV1PUL0_MASK) != 0U);

    if (other_gate_enabled && (current_level_trigger != is_level_trigger)) {
        return status_invalid_argument;
    }

    return status_success;
}

static void sdmv3_gate_write_lv1pul0(SDMV3_Type *ptr, uint8_t subsys, uint8_t ch, bool is_level_trigger)
{
    ptr->SUBSYS[subsys].CH[ch].SDFIFOCTRL = (ptr->SUBSYS[subsys].CH[ch].SDFIFOCTRL & ~SDMV3_SUBSYS_CH_SDFIFOCTRL_GATE_LV1PUL0_MASK)
                                            | SDMV3_SUBSYS_CH_SDFIFOCTRL_GATE_LV1PUL0_SET(is_level_trigger);
}

hpm_stat_t sdmv3_config_channel_hardware_gate(SDMV3_Type *ptr, uint8_t ch_index, sdmv3_gate_config_t *gate_config)
{
    uint8_t subsys = SDMV3_CH_TO_SUBSYS_IDX(ch_index);
    uint8_t ch = SDMV3_CH_TO_IDX_IN_SUBSYS(ch_index);
    bool is_level_trigger = ((gate_config->trig_type == sdmv3_gate_trig_type_level_high)
                          || (gate_config->trig_type == sdmv3_gate_trig_type_level_low));

    if (ch_index >= SDMV3_CHANNEL_COUNT) {
        return status_invalid_argument;
    }

    if ((gate_config->gate_count > (0x10000U + 3U)) || (gate_config->gate_count < 4U)) {
        return status_invalid_argument;
    }

    hpm_stat_t stat = sdmv3_gate_check_lv1pul0_conflict(ptr, subsys, ch, is_level_trigger, true);
    if (stat != status_success) {
        return stat;
    }
    sdmv3_gate_write_lv1pul0(ptr, subsys, ch, is_level_trigger);

    /* CIC_GATE_POL: 1 for level high or rising edge, 0 for level low or falling edge */
    bool is_active_high_or_rising = ((gate_config->trig_type == sdmv3_gate_trig_type_level_high)
                                 || (gate_config->trig_type == sdmv3_gate_trig_type_edge_rising));

    ptr->SUBSYS[subsys].CH[ch].SDFIFOCTRL &= ~(SDMV3_SUBSYS_CH_SDFIFOCTRL_GATE_SAMPLES_MASK
                                                | SDMV3_SUBSYS_CH_SDFIFOCTRL_GATE_TAIL1NO0_MASK);

    ptr->SUBSYS[subsys].CH[ch].SDFIFOCTRL |= SDMV3_SUBSYS_CH_SDFIFOCTRL_GATE_SAMPLES_SET(gate_config->gate_count - 4)
                                                | SDMV3_SUBSYS_CH_SDFIFOCTRL_GATE_TAIL1NO0_SET(gate_config->delete_tailing_samples);

    ptr->SUBSYS[subsys].CH[ch].SDCTRLE &= ~(SDMV3_SUBSYS_CH_SDCTRLE_CIC_GATE_TYPE_MASK
                                            | SDMV3_SUBSYS_CH_SDCTRLE_CIC_GATE_POL_MASK
                                            | SDMV3_SUBSYS_CH_SDCTRLE_CIC_GATE_SEL_MASK
                                            | SDMV3_SUBSYS_CH_SDCTRLE_CIC_GATE_EN_MASK);

    ptr->SUBSYS[subsys].CH[ch].SDCTRLE |= SDMV3_SUBSYS_CH_SDCTRLE_CIC_GATE_TYPE_SET(gate_config->stop_sample_by_gate_count)
                                            | SDMV3_SUBSYS_CH_SDCTRLE_CIC_GATE_POL_SET(is_active_high_or_rising)
                                            | SDMV3_SUBSYS_CH_SDCTRLE_CIC_GATE_SEL_SET(gate_config->hardware_gate_source)
                                            | SDMV3_SUBSYS_CH_SDCTRLE_CIC_GATE_EN_SET(gate_config->enable);

    return status_success;
}

hpm_stat_t sdmv3_config_channel_software_gate(SDMV3_Type *ptr, uint8_t ch_index, sdmv3_gate_config_t *gate_config)
{
    uint8_t subsys = SDMV3_CH_TO_SUBSYS_IDX(ch_index);
    uint8_t ch = SDMV3_CH_TO_IDX_IN_SUBSYS(ch_index);

    if (ch_index >= SDMV3_CHANNEL_COUNT) {
        return status_invalid_argument;
    }

    if ((gate_config->gate_count > (0x10000U + 3U)) || (gate_config->gate_count < 4U)) {
        return status_invalid_argument;
    }

    /* the software gate is always active high (level) or rising edge (POL not applicable) */
    if ((gate_config->trig_type == sdmv3_gate_trig_type_level_low)
        || (gate_config->trig_type == sdmv3_gate_trig_type_edge_falling)) {
        return status_invalid_argument;
    }

    bool is_level_trigger = (gate_config->trig_type == sdmv3_gate_trig_type_level_high);

    hpm_stat_t stat = sdmv3_gate_check_lv1pul0_conflict(ptr, subsys, ch, is_level_trigger, false);
    if (stat != status_success) {
        return stat;
    }
    sdmv3_gate_write_lv1pul0(ptr, subsys, ch, is_level_trigger);

    ptr->SUBSYS[subsys].CH[ch].MISC_CTRL &= ~(SDMV3_SUBSYS_CH_MISC_CTRL_SGATE_SAMPLES_MASK
                                                | SDMV3_SUBSYS_CH_MISC_CTRL_SGATE_TAIL1NO0_MASK);

    ptr->SUBSYS[subsys].CH[ch].MISC_CTRL |= SDMV3_SUBSYS_CH_MISC_CTRL_SGATE_SAMPLES_SET(gate_config->gate_count - 4)
                                                | SDMV3_SUBSYS_CH_MISC_CTRL_SGATE_TAIL1NO0_SET(gate_config->delete_tailing_samples);

    ptr->SUBSYS[subsys].CH[ch].SDCTRLE &= ~(SDMV3_SUBSYS_CH_SDCTRLE_CIC_SGATE_TYPE_MASK
                                            | SDMV3_SUBSYS_CH_SDCTRLE_CIC_SGATE_EN_MASK);

    ptr->SUBSYS[subsys].CH[ch].SDCTRLE |= SDMV3_SUBSYS_CH_SDCTRLE_CIC_SGATE_TYPE_SET(gate_config->stop_sample_by_gate_count)
                                            | SDMV3_SUBSYS_CH_SDCTRLE_CIC_SGATE_EN_SET(gate_config->enable);

    return status_success;
}

void sdmv3_config_channel_filter_timestamp(SDMV3_Type *ptr, uint8_t ch_index, sdmv3_filter_timestamp_config_t *timestamp_config)
{
    uint8_t subsys = SDMV3_CH_TO_SUBSYS_IDX(ch_index);
    uint8_t ch = SDMV3_CH_TO_IDX_IN_SUBSYS(ch_index);

    ptr->SUBSYS[subsys].CH[ch].SDCTRLE &= ~(SDMV3_SUBSYS_CH_SDCTRLE_TIMESTAMP_TYPE_MASK
                                            | SDMV3_SUBSYS_CH_SDCTRLE_DFIFO_S_T_MASK
                                            | SDMV3_SUBSYS_CH_SDCTRLE_DATA_S_T_MASK);

    ptr->SUBSYS[subsys].CH[ch].SDCTRLE |= SDMV3_SUBSYS_CH_SDCTRLE_TIMESTAMP_TYPE_SET(timestamp_config->timestamp_output_subtract_delay)
                                            | SDMV3_SUBSYS_CH_SDCTRLE_DFIFO_S_T_SET(timestamp_config->enable_fifo_output_timestamp)
                                            | SDMV3_SUBSYS_CH_SDCTRLE_DATA_S_T_SET(timestamp_config->enable_register_output_timestamp);
}
