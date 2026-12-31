/*
 * Copyright (c) 2021-2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include "hpm_adc16_drv.h"
#include "hpm_soc_feature.h"

#ifndef ADC16_RETRY_TO_GET_RESULT_COUNT
#define ADC16_RETRY_TO_GET_RESULT_COUNT (100U)
#endif

#ifndef ADC16_PRD_PERIOD_TOL_PERCENT
#define ADC16_PRD_PERIOD_TOL_PERCENT (5U)
#endif

void adc16_get_default_config(adc16_config_t *config)
{
    config->res                = adc16_res_16_bits;
    config->conv_mode          = adc16_conv_mode_oneshot;
    config->adc_clk_div        = adc16_clock_divider_1;
    config->wait_dis           = true;
    config->port3_realtime     = false;
#if !defined(HPM_IP_FEATURE_ADC16_FORCE_SYNC_AHB) || !HPM_IP_FEATURE_ADC16_FORCE_SYNC_AHB
    config->sel_sync_ahb       = true;
#endif
    config->adc_ahb_en         = false; /* Deprecated field; ignored by @ref adc16_init. */
#if defined(HPM_IP_FEATURE_ADC16_HAS_DMA_SEQ16BIT) && HPM_IP_FEATURE_ADC16_HAS_DMA_SEQ16BIT
    config->dma_seq16bit       = false;
#endif
#if !defined(HPM_IP_FEATURE_ADC16_NO_TRIGOUT_LEN) || !HPM_IP_FEATURE_ADC16_NO_TRIGOUT_LEN
    config->trigout_len        = adc16_trigout_len_1_cycle;
#endif
}

void adc16_get_channel_default_config(adc16_channel_config_t *config)
{
    config->ch                 = 0;
    config->sample_cycle       = 10;
    config->sample_cycle_shift = 0;
    config->thshdh             = 0xffff;
    config->thshdl             = 0x0000;
    config->wdog_int_en        = false;
#if defined(HPM_IP_FEATURE_ADC16_WDOG_OPTION) && HPM_IP_FEATURE_ADC16_WDOG_OPTION
    config->wdog_opt           = adc16_wdog_out_of_window;
#endif
#if defined(HPM_IP_FEATURE_ADC16_HAS_ADC_LOOP) && HPM_IP_FEATURE_ADC16_HAS_ADC_LOOP
    config->adc_loop_exp       = 0;
#endif
}

static hpm_stat_t adc16_do_calibration(ADC16_Type *ptr)
{
    uint32_t i, j;
    uint32_t clk_div_temp;
    uint32_t adc16_params[ADC16_SOC_PARAMS_LEN];
    int32_t  param01;
    uint32_t param02;
    uint64_t param64;
    uint32_t param32;
    uint32_t temp;

    /* Get input clock divider */
    clk_div_temp = ADC16_CONV_CFG1_CLOCK_DIVIDER_GET(ptr->CONV_CFG1);

    /* Set input clock divider temporarily */
    ptr->CONV_CFG1 = (ptr->CONV_CFG1 & ~ADC16_CONV_CFG1_CLOCK_DIVIDER_MASK)
                   | ADC16_CONV_CFG1_CLOCK_DIVIDER_SET(1);

    /* Enable ADC config clock */
    ptr->ANA_CTRL0 |= ADC16_ANA_CTRL0_ADC_CLK_ON_MASK;

    for (i = 0; i < ADC16_SOC_PARAMS_LEN; i++) {
        adc16_params[i] = 0;
    }

    /* Enable reg_en */
    /* Enable bandgap_en */
    ptr->ADC16_CONFIG0 |= ADC16_ADC16_CONFIG0_REG_EN_MASK
                       |  ADC16_ADC16_CONFIG0_BANDGAP_EN_MASK;

    /* Set cal_avg_cfg for 32 loops */
    ptr->ADC16_CONFIG0 = (ptr->ADC16_CONFIG0 & ~ADC16_ADC16_CONFIG0_CAL_AVG_CFG_MASK)
                       | ADC16_ADC16_CONFIG0_CAL_AVG_CFG_SET(5);

    /* Enable ahb_en */
    ptr->ADC_CFG0 |= ADC16_ADC_CFG0_ADC_AHB_EN_MASK | (1 << 2);

    /* Disable ADC config clock */
    ptr->ANA_CTRL0 &= ~ADC16_ANA_CTRL0_ADC_CLK_ON_MASK;

    /* Recover input clock divider */
    ptr->CONV_CFG1 = (ptr->CONV_CFG1 & ~ADC16_CONV_CFG1_CLOCK_DIVIDER_MASK)
                   | ADC16_CONV_CFG1_CLOCK_DIVIDER_SET(clk_div_temp);

    for (j = 0; j < 4; j++) {
        /* Set startcal */
        ptr->ANA_CTRL0 |= ADC16_ANA_CTRL0_STARTCAL_MASK;

        /* Clear startcal */
        ptr->ANA_CTRL0 &= ~ADC16_ANA_CTRL0_STARTCAL_MASK;

        /* Polling calibration status */
        while (ADC16_ANA_STATUS_CALON_GET(ptr->ANA_STATUS)) {
        }

        /* Read parameters */
        for (i = 0; i < ADC16_SOC_PARAMS_LEN; i++) {
            adc16_params[i] += ADC16_ADC16_PARAMS_PARAM_VAL_GET(ptr->ADC16_PARAMS[i]);
        }
    }

    adc16_params[ADC16_ADC16_PARAMS_ADC16_PARA33] -= 0x800;
    param01 = adc16_params[ADC16_ADC16_PARAMS_ADC16_PARA32] - adc16_params[ADC16_ADC16_PARAMS_ADC16_PARA33];
    adc16_params[ADC16_ADC16_PARAMS_ADC16_PARA32] = adc16_params[ADC16_ADC16_PARAMS_ADC16_PARA00] -
                                                    adc16_params[ADC16_ADC16_PARAMS_ADC16_PARA33];
    adc16_params[ADC16_ADC16_PARAMS_ADC16_PARA00] = 0;

    for (i = 1; i < ADC16_SOC_PARAMS_LEN - 2; i++) {
        adc16_params[i] = adc16_params[ADC16_ADC16_PARAMS_ADC16_PARA32] + adc16_params[i] -
                          adc16_params[ADC16_ADC16_PARAMS_ADC16_PARA33] + adc16_params[i - 1];
    }

    param02 = (param01 + adc16_params[ADC16_ADC16_PARAMS_ADC16_PARA31] + adc16_params[ADC16_ADC16_PARAMS_ADC16_PARA32]) >> 6;
    param64 = 0x10000ll * param02;
    param64 = param64 / (0x20000 - param02 / 2);
    param32 = (uint32_t)param64;

    for (i = 0; i < ADC16_SOC_PARAMS_LEN; i++) {
        adc16_params[i] >>= 6;
    }

    /* Enable ADC config clock */
    ptr->ANA_CTRL0 |= ADC16_ANA_CTRL0_ADC_CLK_ON_MASK;

    ptr->CONV_CFG1 = (ptr->CONV_CFG1 & ~ADC16_CONV_CFG1_CLOCK_DIVIDER_MASK)
                   | ADC16_CONV_CFG1_CLOCK_DIVIDER_SET(1);

    /* Write parameters */
    for (i = 0; i < ADC16_SOC_PARAMS_LEN ; i++) {
        ptr->ADC16_PARAMS[i] = (uint16_t)(adc16_params[i]);
    }

    /* Set ADC16 Config0 */
    temp = ptr->ADC16_CONFIG0;

    temp &= ~(ADC16_ADC16_CONFIG0_CAL_AVG_CFG_MASK | ADC16_ADC16_CONFIG0_CONV_PARAM_MASK);

    temp |= ADC16_ADC16_CONFIG0_REG_EN_MASK
         |  ADC16_ADC16_CONFIG0_BANDGAP_EN_MASK
         |  ADC16_ADC16_CONFIG0_CAL_AVG_CFG_MASK
         |  ADC16_ADC16_CONFIG0_CONV_PARAM_SET(param32);

    ptr->ADC16_CONFIG0 = temp;

    /* Recover input clock divider */
    ptr->CONV_CFG1 = (ptr->CONV_CFG1 & ~ADC16_CONV_CFG1_CLOCK_DIVIDER_MASK)
                   | ADC16_CONV_CFG1_CLOCK_DIVIDER_SET(clk_div_temp);

    /* Disable ADC config clock */
    ptr->ANA_CTRL0 &= ~ADC16_ANA_CTRL0_ADC_CLK_ON_MASK;

    return status_success;
}

hpm_stat_t adc16_deinit(ADC16_Type *ptr)
{
    /* disable all interrupts */
    ptr->INT_EN = 0;

    return status_success;
}

hpm_stat_t adc16_init(ADC16_Type *ptr, adc16_config_t *config)
{
    uint32_t clk_div_temp;
    uint32_t sel_sync_ahb;
    uint32_t adc_ahb_en;

    /* Set convert clock number and clock period */
    if (config->adc_clk_div - 1 > ADC16_CONV_CFG1_CLOCK_DIVIDER_MASK)  {
        return status_invalid_argument;
    }
#if !defined(HPM_IP_FEATURE_ADC16_NO_TRIGOUT_LEN) || !HPM_IP_FEATURE_ADC16_NO_TRIGOUT_LEN
    if ((uint32_t)config->trigout_len > (uint32_t)adc16_trigout_len_8_cycles) {
        return status_invalid_argument;
    }
#endif

    /* Set ADC minimum conversion cycle and ADC clock divider */
    ptr->CONV_CFG1 = ADC16_CONV_CFG1_CONVERT_CLOCK_NUMBER_SET(config->res)
                   | ADC16_CONV_CFG1_CLOCK_DIVIDER_SET(config->adc_clk_div - 1);

    /* Set ahb_en */
    /* Set the duration of the conversion */
#if defined(HPM_IP_FEATURE_ADC16_FORCE_SYNC_AHB) && HPM_IP_FEATURE_ADC16_FORCE_SYNC_AHB
    sel_sync_ahb = 0U;
#else
    sel_sync_ahb = (uint32_t)config->sel_sync_ahb;
#endif
    if ((config->conv_mode == adc16_conv_mode_sequence) || (config->conv_mode == adc16_conv_mode_preemption)) {
        adc_ahb_en = 1U;
    } else {
        adc_ahb_en = 0U;
    }
    ptr->ADC_CFG0 = ADC16_ADC_CFG0_SEL_SYNC_AHB_SET(sel_sync_ahb)
                  | ADC16_ADC_CFG0_ADC_AHB_EN_SET(adc_ahb_en)
                  | ADC16_ADC_CFG0_PORT3_REALTIME_SET(config->port3_realtime)
#if defined(HPM_IP_FEATURE_ADC16_HAS_DMA_SEQ16BIT) && HPM_IP_FEATURE_ADC16_HAS_DMA_SEQ16BIT
                  | ADC16_ADC_CFG0_DMA_SEQ16BIT_SET(config->dma_seq16bit ? 1U : 0U)
#endif
#if !defined(HPM_IP_FEATURE_ADC16_NO_TRIGOUT_LEN) || !HPM_IP_FEATURE_ADC16_NO_TRIGOUT_LEN
                  | ADC16_ADC_CFG0_TRIGOUT_LEN_SET(config->trigout_len)
#endif
                  ;

    /* Set wait_dis */
    ptr->BUF_CFG0 = ADC16_BUF_CFG0_WAIT_DIS_SET(config->wait_dis);

    /* Get input clock divider */
    clk_div_temp = ADC16_CONV_CFG1_CLOCK_DIVIDER_GET(ptr->CONV_CFG1);

    /* Set input clock divider temporarily */
    ptr->CONV_CFG1 = (ptr->CONV_CFG1 & ~ADC16_CONV_CFG1_CLOCK_DIVIDER_MASK)
                   | ADC16_CONV_CFG1_CLOCK_DIVIDER_SET(1);

    /* Enable ADC config clock */
    ptr->ANA_CTRL0 |= ADC16_ANA_CTRL0_ADC_CLK_ON_MASK;

    /* Set end count */
    ptr->ADC16_CONFIG1 &= ~ADC16_ADC16_CONFIG1_COV_END_CNT_MASK;
    ptr->ADC16_CONFIG1 |= ADC16_ADC16_CONFIG1_COV_END_CNT_SET(ADC16_SOC_MAX_CONV_CLK_NUM - config->res + 1);

    /* Disable ADC config clock */
    ptr->ANA_CTRL0 &= ~ADC16_ANA_CTRL0_ADC_CLK_ON_MASK;

    /* Recover input clock divider */
    ptr->CONV_CFG1 = (ptr->CONV_CFG1 & ~ADC16_CONV_CFG1_CLOCK_DIVIDER_MASK)
                   | ADC16_CONV_CFG1_CLOCK_DIVIDER_SET(clk_div_temp);

    /* Do a calibration */
    adc16_do_calibration(ptr);

    return status_success;
}

hpm_stat_t adc16_init_channel(ADC16_Type *ptr, adc16_channel_config_t *config)
{
    /* Check the specified channel number */
    if (ADC16_IS_CHANNEL_INVALID(config->ch)) {
        return status_invalid_argument;
    }

    /* Check sample cycle */
    if (ADC16_IS_CHANNEL_SAMPLE_CYCLE_INVALID(config->sample_cycle)) {
        return status_invalid_argument;
    }

#if defined(HPM_IP_FEATURE_ADC16_HAS_ADC_LOOP) && HPM_IP_FEATURE_ADC16_HAS_ADC_LOOP
    if (ADC16_IS_ADC_LOOP_INVALID(config->adc_loop_exp)) {
        return status_invalid_argument;
    }
#endif

    /* Set warning threshold */
    ptr->PRD_CFG[config->ch].PRD_THSHD_CFG = ADC16_PRD_CFG_PRD_THSHD_CFG_THSHDH_SET(config->thshdh)
                                           | ADC16_PRD_CFG_PRD_THSHD_CFG_THSHDL_SET(config->thshdl);

#if defined(HPM_IP_FEATURE_ADC16_WDOG_OPTION) && HPM_IP_FEATURE_ADC16_WDOG_OPTION
    /* Set watchdog event condition */
    adc16_set_channel_wdog_option(ptr, config->ch, config->wdog_opt);
#endif

    /* Set ADC sample cycles multiple */
    /* Set ADC sample cycles */
    ptr->SAMPLE_CFG[config->ch] = ADC16_SAMPLE_CFG_SAMPLE_CLOCK_NUMBER_SHIFT_SET(config->sample_cycle_shift)
                                | ADC16_SAMPLE_CFG_SAMPLE_CLOCK_NUMBER_SET(config->sample_cycle)
#if defined(HPM_IP_FEATURE_ADC16_HAS_ADC_LOOP) && HPM_IP_FEATURE_ADC16_HAS_ADC_LOOP
                                | ADC16_SAMPLE_CFG_ADC_LOOP_SET(config->adc_loop_exp)
#endif
                                ;

#if defined(ADC16_SOC_WDOG_INT_EN_DEFERRED) && (ADC16_SOC_WDOG_INT_EN_DEFERRED)
    /* Watchdog IRQ enable is deferred: see adc16_enable_wdog_interrupt() after in-window conversion. */
    (void) config->wdog_int_en;
#else
    /* Enable WDOG interrupt together with threshold (SoCs / callers without deferred mode). */
    if (config->wdog_int_en) {
        ptr->INT_EN |= 1U << config->ch;
    }
#endif

    return status_success;
}

#if defined(HPM_IP_FEATURE_ADC16_HAS_ADC_LOOP) && HPM_IP_FEATURE_ADC16_HAS_ADC_LOOP
hpm_stat_t adc16_set_channel_adc_loop(ADC16_Type *ptr, uint8_t ch, uint8_t adc_loop_exponent)
{
    if (ADC16_IS_CHANNEL_INVALID(ch)) {
        return status_invalid_argument;
    }
    if (ADC16_IS_ADC_LOOP_INVALID(adc_loop_exponent)) {
        return status_invalid_argument;
    }
    ptr->SAMPLE_CFG[ch] = (ptr->SAMPLE_CFG[ch] & ~ADC16_SAMPLE_CFG_ADC_LOOP_MASK)
                        | ADC16_SAMPLE_CFG_ADC_LOOP_SET(adc_loop_exponent);
    return status_success;
}
#endif

hpm_stat_t adc16_get_channel_adc_loop(ADC16_Type *ptr, uint8_t ch, uint8_t *adc_loop_exponent)
{
    if (ADC16_IS_CHANNEL_INVALID(ch) || (adc_loop_exponent == NULL)) {
        return status_invalid_argument;
    }
#if defined(HPM_IP_FEATURE_ADC16_HAS_ADC_LOOP) && HPM_IP_FEATURE_ADC16_HAS_ADC_LOOP
    *adc_loop_exponent = (uint8_t)ADC16_SAMPLE_CFG_ADC_LOOP_GET(ptr->SAMPLE_CFG[ch]);
#else
    (void) ptr;
    *adc_loop_exponent = 0U;
#endif
    return status_success;
}

hpm_stat_t adc16_get_channel_threshold(ADC16_Type *ptr, uint8_t ch, adc16_channel_threshold_t *config)
{
    /* Check the specified channel number */
    if (ADC16_IS_CHANNEL_INVALID(ch)) {
        return status_invalid_argument;
    }

    config->ch     = ch;
    config->thshdh = ADC16_PRD_CFG_PRD_THSHD_CFG_THSHDH_GET(ptr->PRD_CFG[ch].PRD_THSHD_CFG);
    config->thshdl = ADC16_PRD_CFG_PRD_THSHD_CFG_THSHDL_GET(ptr->PRD_CFG[ch].PRD_THSHD_CFG);
#if defined(HPM_IP_FEATURE_ADC16_WDOG_OPTION) && HPM_IP_FEATURE_ADC16_WDOG_OPTION
    config->wdog_opt = (adc16_wdog_option_t)ADC16_PRD_CFG_PRD_CFG_WDOG_OPT_GET(ptr->PRD_CFG[ch].PRD_CFG);
#endif

    return status_success;
}

#if defined(HPM_IP_FEATURE_ADC16_WDOG_OPTION) && HPM_IP_FEATURE_ADC16_WDOG_OPTION
hpm_stat_t adc16_set_channel_wdog_option(ADC16_Type *ptr, uint8_t ch, adc16_wdog_option_t option)
{
    if (ADC16_IS_CHANNEL_INVALID(ch)) {
        return status_invalid_argument;
    }
    ptr->PRD_CFG[ch].PRD_CFG = (ptr->PRD_CFG[ch].PRD_CFG & ~ADC16_PRD_CFG_PRD_CFG_WDOG_OPT_MASK)
                             | ADC16_PRD_CFG_PRD_CFG_WDOG_OPT_SET(option);
    return status_success;
}
#endif

#if defined(ADC_SOC_BUSMODE_ENABLE_CTRL_SUPPORT) && ADC_SOC_BUSMODE_ENABLE_CTRL_SUPPORT
void adc16_enable_oneshot_mode(ADC16_Type *ptr)
{
    ptr->BUF_CFG0 |= ADC16_BUF_CFG0_BUS_MODE_EN_MASK;
}

void adc16_disable_oneshot_mode(ADC16_Type *ptr)
{
    ptr->BUF_CFG0 &= ~ADC16_BUF_CFG0_BUS_MODE_EN_MASK;
}
#endif

hpm_stat_t adc16_init_seq_dma(ADC16_Type *ptr, adc16_dma_config_t *dma_config)
{
    /* Sequence DMA: 32b packed (DMA_SEQ16BIT off) vs 16b per result (on). buf_len is the
     * logical entry count N (dwords vs halfwords); SEQ_DMA_CFG.BUF_LEN is programmed as N-1. */
    uint32_t buf_len;
    size_t clear_len;

#if defined(HPM_IP_FEATURE_ADC16_HAS_DMA_SEQ16BIT) && HPM_IP_FEATURE_ADC16_HAS_DMA_SEQ16BIT
    if (ADC16_ADC_CFG0_DMA_SEQ16BIT_GET(ptr->ADC_CFG0) != 0U) {
        if (ADC16_IS_SEQ_DMA_BUFF_LEN_IN_2BYTES_INVALID(dma_config->buff_len_in_2bytes)) {
            return status_invalid_argument;
        }
        buf_len = dma_config->buff_len_in_2bytes;
        clear_len = (size_t)buf_len * 2U;
    } else
#endif
    {
        if (ADC16_IS_SEQ_DMA_BUFF_LEN_IN_4BYTES_INVALID(dma_config->buff_len_in_4bytes)) {
            return status_invalid_argument;
        }
        buf_len = dma_config->buff_len_in_4bytes;
        clear_len = (size_t)buf_len * sizeof(uint32_t);
    }

    /* Reset ADC DMA  */
    ptr->SEQ_DMA_CFG |= ADC16_SEQ_DMA_CFG_DMA_RST_MASK;

    /* Reset memory to clear all of cycle bits */
    memset((void *)dma_config->start_addr, 0x0, clear_len);

    /* De-reset ADC DMA */
    ptr->SEQ_DMA_CFG &= ~ADC16_SEQ_DMA_CFG_DMA_RST_MASK;

    /* Set ADC DMA target address which should be 4-byte aligned */
    ptr->SEQ_DMA_ADDR = (uint32_t)dma_config->start_addr & ADC16_SEQ_DMA_ADDR_TAR_ADDR_MASK;

    /* BUF_LEN field stores (N-1); N is buf_len dwords (32b path) or halfwords (16b path). */
    ptr->SEQ_DMA_CFG = (ptr->SEQ_DMA_CFG & ~ADC16_SEQ_DMA_CFG_BUF_LEN_MASK)
                     | ADC16_SEQ_DMA_CFG_BUF_LEN_SET(buf_len - 1U);

    #if defined(HPM_IP_FEATURE_ADC16_SEQ_HCFG_EN) && HPM_IP_FEATURE_ADC16_SEQ_HCFG_EN
    /* Set high-half buffer length */
    ptr->SEQ_HIGH_CFG = (ptr->SEQ_HIGH_CFG & ~ADC16_SEQ_HIGH_CFG_BUF_LEN_HIGH_MASK)
                      | ADC16_SEQ_HIGH_CFG_BUF_LEN_HIGH_SET(((buf_len - 1U) >> 12));
    #endif

    /* SEQ_DMA_CFG: STOP_EN and STOP_POS are programmed independently (threshold vs DMA stop at stop_pos). */
    ptr->SEQ_DMA_CFG = (ptr->SEQ_DMA_CFG
                        & ~(ADC16_SEQ_DMA_CFG_STOP_EN_MASK | ADC16_SEQ_DMA_CFG_STOP_POS_MASK))
                     | ADC16_SEQ_DMA_CFG_STOP_POS_SET(dma_config->stop_pos)
                     | (dma_config->stop_en ? ADC16_SEQ_DMA_CFG_STOP_EN_MASK : 0U);

    #if defined(HPM_IP_FEATURE_ADC16_SEQ_HCFG_EN) && HPM_IP_FEATURE_ADC16_SEQ_HCFG_EN
    ptr->SEQ_HIGH_CFG = (ptr->SEQ_HIGH_CFG & ~ADC16_SEQ_HIGH_CFG_STOP_POS_HIGH_MASK)
                      | ADC16_SEQ_HIGH_CFG_STOP_POS_HIGH_SET(((dma_config->stop_pos) >> 12));
    #endif

    return status_success;
}

hpm_stat_t adc16_set_prd_config(ADC16_Type *ptr, adc16_prd_config_t *config)
{
    uint16_t result;
    uint32_t buf_cfg0_bkp;
    uint8_t retry_cnt = 0;

    /* Check the specified channel number */
    if (ADC16_IS_CHANNEL_INVALID(config->ch)) {
        return status_invalid_argument;
    }

    /* Check the prescale */
    if (config->prescale > (ADC16_PRD_CFG_PRD_CFG_PRESCALE_MASK >> ADC16_PRD_CFG_PRD_CFG_PRESCALE_SHIFT)) {
        return status_invalid_argument;
    }

    /* save BUF_CFG0 */
    buf_cfg0_bkp = ptr->BUF_CFG0;

    ptr->BUF_CFG0 |= ADC16_BUF_CFG0_WAIT_DIS_MASK;

#if defined(ADC_SOC_BUSMODE_ENABLE_CTRL_SUPPORT) && ADC_SOC_BUSMODE_ENABLE_CTRL_SUPPORT
    ptr->BUF_CFG0 |= ADC16_BUF_CFG0_BUS_MODE_EN_MASK;
#endif

    /* The result will be synced to the register PRD_CFG[config->ch].PRD_RESULT after ADC finishs one conversion in oneshot mode. */
    adc16_get_oneshot_result(ptr, config->ch, &result);

    /* Set periodic prescale */
    ptr->PRD_CFG[config->ch].PRD_CFG = (ptr->PRD_CFG[config->ch].PRD_CFG & ~ADC16_PRD_CFG_PRD_CFG_PRESCALE_MASK)
                                     | ADC16_PRD_CFG_PRD_CFG_PRESCALE_SET(config->prescale);

    /* Set period count */
    ptr->PRD_CFG[config->ch].PRD_CFG = (ptr->PRD_CFG[config->ch].PRD_CFG & ~ADC16_PRD_CFG_PRD_CFG_PRD_MASK)
                                     | ADC16_PRD_CFG_PRD_CFG_PRD_SET(config->period_count);

    /* The following logic is applied in the periodic mode to obtain the first valid result as early as possible. */
    while (adc16_get_oneshot_result(ptr, config->ch, &result) != status_success) {
        if (retry_cnt++ > ADC16_RETRY_TO_GET_RESULT_COUNT) {
            break;
        }
    }

    /* restore BUF_CFG0 */
    ptr->BUF_CFG0 = buf_cfg0_bkp;

    return status_success;
}

hpm_stat_t adc16_trigger_seq_by_sw(ADC16_Type *ptr)
{
    if (ADC16_INT_STS_SEQ_SW_CFLCT_GET(ptr->INT_STS)) {
        return status_fail;
    }
    ptr->SEQ_CFG0 |= ADC16_SEQ_CFG0_SW_TRIG_MASK;

    return status_success;
}

/* Note: the sequence length can not be larger or equal than 2 in HPM6750EVK Revision A0 */
hpm_stat_t adc16_set_seq_config(ADC16_Type *ptr, adc16_seq_config_t *config)
{
    /* Check sequence length */
    if (ADC16_IS_SEQ_LEN_INVLAID(config->seq_len)) {
        return status_invalid_argument;
    }

    ptr->SEQ_CFG0 = ADC16_SEQ_CFG0_SEQ_LEN_SET(config->seq_len - 1)
                  | ADC16_SEQ_CFG0_RESTART_EN_SET(config->restart_en)
                  | ADC16_SEQ_CFG0_CONT_EN_SET(config->cont_en)
                  | ADC16_SEQ_CFG0_SW_TRIG_EN_SET(config->sw_trig_en)
                  | ADC16_SEQ_CFG0_HW_TRIG_EN_SET(config->hw_trig_en);

    /* Set sequence queue */
    for (int i = 0; i < config->seq_len; i++) {
        /* Check the specified channel number */
        if (ADC16_IS_CHANNEL_INVALID(config->queue[i].ch)) {
            return status_invalid_argument;
        }

        ptr->SEQ_QUE[i] = ADC16_SEQ_QUE_SEQ_INT_EN_SET(config->queue[i].seq_int_en)
                        | ADC16_SEQ_QUE_CHAN_NUM_4_0_SET(config->queue[i].ch);
    }

    return status_success;
}

hpm_stat_t adc16_trigger_pmt_by_sw(ADC16_Type *ptr, uint8_t trig_ch)
{
    ptr->TRG_SW_STA = ADC16_TRG_SW_STA_TRG_SW_STA_MASK | ADC16_TRG_SW_STA_TRIG_SW_INDEX_SET(trig_ch);

    return status_success;
}

hpm_stat_t adc16_set_pmt_config(ADC16_Type *ptr, adc16_pmt_config_t *config)
{
    uint32_t temp = 0;

    /* Check the specified trigger length */
    if (ADC16_IS_TRIG_LEN_INVLAID(config->trig_len)) {
        return status_invalid_argument;
    }

    /* Check the trigger channel */
    if (ADC16_IS_TRIG_CH_INVLAID(config->trig_ch)) {
        return status_invalid_argument;
    }

    temp |= ADC16_CONFIG_TRIG_LEN_SET(config->trig_len - 1);

    for (int i = 0; i < config->trig_len; i++) {
        if (ADC16_IS_CHANNEL_INVALID(config->adc_ch[i])) {
            return status_invalid_argument;
        }

        temp |= config->inten[i] << (ADC16_CONFIG_INTEN0_SHIFT + i * ADC_SOC_CONFIG_INTEN_CHAN_BIT_SIZE)
             |  config->adc_ch[i] << (ADC16_CONFIG_CHAN0_SHIFT + i * ADC_SOC_CONFIG_INTEN_CHAN_BIT_SIZE);
    }

    ptr->CONFIG[config->trig_ch] = temp;

    return status_success;
}

hpm_stat_t adc16_set_pmt_queue_enable(ADC16_Type *ptr, uint8_t trig_ch, bool enable)
{
    (void) ptr;
    /* Check the specified trigger channel */
    if (ADC16_IS_TRIG_CH_INVLAID(trig_ch)) {
        return status_invalid_argument;
    }

#if defined(ADC_SOC_PREEMPT_ENABLE_CTRL_SUPPORT) && ADC_SOC_PREEMPT_ENABLE_CTRL_SUPPORT
    /* Set queue enable control */
    ptr->CONFIG[trig_ch] &= ~ADC16_CONFIG_QUEUE_EN_MASK;
    ptr->CONFIG[trig_ch] |= ADC16_CONFIG_QUEUE_EN_SET(enable);
    return status_success;
#else
    (void) enable;
    return status_success;
#endif
}

hpm_stat_t adc16_enable_pmt_queue(ADC16_Type *ptr, uint8_t trig_ch)
{
    (void) ptr;
    /* Check the specified trigger channel */
    if (ADC16_IS_TRIG_CH_INVLAID(trig_ch)) {
        return status_invalid_argument;
    }

#if defined(ADC_SOC_PREEMPT_ENABLE_CTRL_SUPPORT) && ADC_SOC_PREEMPT_ENABLE_CTRL_SUPPORT
    /* Set queue enable control */
    ptr->CONFIG[trig_ch] |= ADC16_CONFIG_QUEUE_EN_MASK;
#endif

    return status_success;
}

hpm_stat_t adc16_disable_pmt_queue(ADC16_Type *ptr, uint8_t trig_ch)
{
    (void) ptr;
    /* Check the specified trigger channel */
    if (ADC16_IS_TRIG_CH_INVLAID(trig_ch)) {
        return status_invalid_argument;
    }

#if defined(ADC_SOC_PREEMPT_ENABLE_CTRL_SUPPORT) && ADC_SOC_PREEMPT_ENABLE_CTRL_SUPPORT
    /* Set queue enable control */
    ptr->CONFIG[trig_ch] &= ~ADC16_CONFIG_QUEUE_EN_MASK;
#endif

    return status_success;
}

/* one shot mode */
hpm_stat_t adc16_get_oneshot_result(ADC16_Type *ptr, uint8_t ch, uint16_t *result)
{
    uint32_t bus_res;

    /* Check the specified channel number */
    if (ADC16_IS_CHANNEL_INVALID(ch)) {
        return status_invalid_argument;
    }

    bus_res = ptr->BUS_RESULT[ch];
    *result = ADC16_BUS_RESULT_CHAN_RESULT_GET(bus_res);

    if (ADC16_BUF_CFG0_WAIT_DIS_GET(ptr->BUF_CFG0)) {
        if (!ADC16_BUS_RESULT_VALID_GET(bus_res)) {
            return status_fail;
        }
    }

    return status_success;
}

/* period mode */
hpm_stat_t adc16_get_prd_result(ADC16_Type *ptr, uint8_t ch, uint16_t *result)
{
    /* Check the specified channel number */
    if (ADC16_IS_CHANNEL_INVALID(ch)) {
        return status_invalid_argument;
    }

    *result = ADC16_PRD_CFG_PRD_RESULT_CHAN_RESULT_GET(ptr->PRD_CFG[ch].PRD_RESULT);

    return status_success;
}

#if defined(ADC16_SOC_TEMP_CH_EN) && ADC16_SOC_TEMP_CH_EN
void adc16_enable_temp_sensor(ADC16_Type *ptr)
{
    uint32_t clk_div_temp;

    /* Get input clock divider */
    clk_div_temp = ADC16_CONV_CFG1_CLOCK_DIVIDER_GET(ptr->CONV_CFG1);

    /* Set input clock divider temporarily */
    ptr->CONV_CFG1 = (ptr->CONV_CFG1 & ~ADC16_CONV_CFG1_CLOCK_DIVIDER_MASK) | ADC16_CONV_CFG1_CLOCK_DIVIDER_SET(1);

    /* Enable ADC config clock */
    ptr->ANA_CTRL0 |= ADC16_ANA_CTRL0_ADC_CLK_ON_MASK;

    /* Enable the temperature sensor */
    ptr->ADC16_CONFIG0 |= ADC16_ADC16_CONFIG0_TEMPSNS_EN_MASK | ADC16_ADC16_CONFIG0_REG_EN_MASK
                        | ADC16_ADC16_CONFIG0_BANDGAP_EN_MASK | ADC16_ADC16_CONFIG0_CAL_AVG_CFG_SET(5);

    /* Disable ADC config clock */
    ptr->ANA_CTRL0 &= ~ADC16_ANA_CTRL0_ADC_CLK_ON_MASK;

    /* Recover input clock divider */
    ptr->CONV_CFG1 = (ptr->CONV_CFG1 & ~ADC16_CONV_CFG1_CLOCK_DIVIDER_MASK) | ADC16_CONV_CFG1_CLOCK_DIVIDER_SET(clk_div_temp);
}

void adc16_disable_temp_sensor(ADC16_Type *ptr)
{
    uint32_t clk_div_temp;

    /* Get input clock divider */
    clk_div_temp = ADC16_CONV_CFG1_CLOCK_DIVIDER_GET(ptr->CONV_CFG1);

    /* Set input clock divider temporarily */
    ptr->CONV_CFG1 = (ptr->CONV_CFG1 & ~ADC16_CONV_CFG1_CLOCK_DIVIDER_MASK)
                   | ADC16_CONV_CFG1_CLOCK_DIVIDER_SET(1);

    /* Enable ADC config clock */
    ptr->ANA_CTRL0 |= ADC16_ANA_CTRL0_ADC_CLK_ON_MASK;

    /* Disable the temp sensor */
    ptr->ADC16_CONFIG0 &= ~ADC16_ADC16_CONFIG0_TEMPSNS_EN_MASK;

    /* Disable ADC config clock */
    ptr->ANA_CTRL0 &= ~ADC16_ANA_CTRL0_ADC_CLK_ON_MASK;

    /* Recover input clock divider */
    ptr->CONV_CFG1 = (ptr->CONV_CFG1 & ~ADC16_CONV_CFG1_CLOCK_DIVIDER_MASK)
                   | ADC16_CONV_CFG1_CLOCK_DIVIDER_SET(clk_div_temp);
}
#endif

#if defined(HPM_IP_FEATURE_ADC16_HAS_DIFF_MODE) && HPM_IP_FEATURE_ADC16_HAS_DIFF_MODE
void adc16_get_default_diff_mode_config(ADC16_Type *ptr, adc16_diff_config_t *config)
{
    (void) ptr;

    config->full_resolution = 1;
    config->position_mode   = adc16_diff_pos_mode_single_ended;
    config->master          = true;
}

void adc16_enable_diff_mode(ADC16_Type *ptr, adc16_diff_config_t *config)
{
    ptr->CONV_CFG0 = ADC16_CONV_CFG0_FULL_RESOLUTION_SET(config->full_resolution)
                   | ADC16_CONV_CFG0_POS_MODE_SET(config->position_mode)
                   | ADC16_CONV_CFG0_DIFF_MASTER_SET(config->master)
                   | ADC16_CONV_CFG0_ADC_DIFF_MODE_MASK;
}

void adc16_disable_diff_mode(ADC16_Type *ptr)
{
    ptr->CONV_CFG0 &= ~(ADC16_CONV_CFG0_DIFF_MASTER_MASK | ADC16_CONV_CFG0_ADC_DIFF_MODE_MASK);
}
#endif

hpm_stat_t adc16_calc_clock_divider(uint32_t input_hz, uint32_t target_conv_hz, uint32_t *div)
{
    uint32_t d;

    if ((input_hz == 0) || (target_conv_hz == 0) || (div == NULL)) {
        return status_invalid_argument;
    }

    d = (input_hz + target_conv_hz - 1U) / target_conv_hz;
    if (d < adc16_clock_divider_1) {
        d = adc16_clock_divider_1;
    }
    if ((d > adc16_clock_divider_16) || ((input_hz / d) > target_conv_hz)) {
        return status_invalid_argument;
    }

    *div = d;
    return status_success;
}

uint64_t adc16_get_prd_period_ns(uint32_t input_clk_hz, uint8_t prescale, uint8_t period_count)
{
    uint64_t ticks;
    uint64_t sec;
    uint64_t rem;

    if ((period_count == 0U) || (input_clk_hz == 0U)) {
        return 0ULL;
    }

    ticks = ((uint64_t)period_count + 1ULL) << prescale;
    sec = ticks / input_clk_hz;
    rem = ticks % input_clk_hz;
    return (sec * 1000000000ULL) + ((rem * 1000000000ULL) / input_clk_hz);
}

hpm_stat_t adc16_calc_prd_config(uint32_t input_clk_hz, uint64_t target_period_ns, adc16_prd_config_t *cfg)
{
    uint8_t prescale;
    uint8_t prescale_max;
    uint8_t best_prescale;
    uint8_t best_period_count;
    uint16_t period_count;
    uint64_t actual_ns;
    uint64_t diff;
    uint64_t best_diff;

    if ((input_clk_hz == 0) || (target_period_ns == 0) || (cfg == NULL)) {
        return status_invalid_argument;
    }

    prescale_max = (uint8_t)(ADC16_PRD_CFG_PRD_CFG_PRESCALE_MASK >> ADC16_PRD_CFG_PRD_CFG_PRESCALE_SHIFT);
    best_diff = UINT64_MAX;
    best_prescale = 0;
    best_period_count = 1;

    /* nearest (PRD+1)*2^prescale step; period timer resolution is coarse at long periods */
    for (prescale = 0; prescale <= prescale_max; prescale++) {
        for (period_count = 1; period_count <= 255; period_count++) {
            actual_ns = adc16_get_prd_period_ns(input_clk_hz, prescale, (uint8_t)period_count);
            if (actual_ns > target_period_ns) {
                diff = actual_ns - target_period_ns;
            } else {
                diff = target_period_ns - actual_ns;
            }
            if (diff < best_diff) {
                best_diff = diff;
                best_prescale = prescale;
                best_period_count = (uint8_t)period_count;
            }
        }
    }

    if ((best_diff * 100ULL) > (target_period_ns * ADC16_PRD_PERIOD_TOL_PERCENT)) {
        return status_invalid_argument;
    }

    cfg->prescale = best_prescale;
    cfg->period_count = best_period_count;
    return status_success;
}

hpm_stat_t adc16_calc_sample_rate(uint32_t conv_hz, uint32_t sample_cycle, uint32_t convert_cycles, uint32_t *fs_hz)
{
    uint32_t cycles;

    if ((conv_hz == 0) || (sample_cycle == 0) || (convert_cycles == 0) || (fs_hz == NULL)) {
        return status_invalid_argument;
    }

    cycles = sample_cycle + convert_cycles;
    *fs_hz = conv_hz / cycles;
    return status_success;
}
