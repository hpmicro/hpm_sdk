/*
 * Copyright (c) 2023-2024,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include <stdio.h>
#include "board.h"
#include "hpm_debug_console.h"
#include "hpm_rdc_drv.h"
#include "hpm_trgm_drv.h"
#include "hpm_trgm_soc_drv.h"
#include "math.h"
#include "hpm_adc16_drv.h"

#define RDC_EXC_PERIOD_CYCLES 35840U
#define RESOLVER_POLE_PAIRS 4U
/* Use the other winding for timing below 1/8 of its peak-to-peak amplitude. */
#define RDC_WEAK_SIGNAL_RATIO 8
#define DAC_MODE 0
#if defined(DAC_MODE) && DAC_MODE
#if defined(BOARD_RDC_DAC_MATRIX_TO_DAC0) && defined(BOARD_RDC_DAC_MATRIX_FROM_RDC)
#define RDC_USE_DAC 1
#include "hpm_dac_drv.h"
#include "hpm_synt_drv.h"
#else
#error "RDC DAC excitation requires a board with an accessible DAC0 output and an RDC-to-DAC0 route"
#endif
#endif

void init_trigger_cfg(uint8_t trig_ch, bool inten)
{
    adc16_pmt_config_t pmt_cfg;

    pmt_cfg.trig_ch   = trig_ch;
    pmt_cfg.trig_len  = BOARD_BLDC_ADC_PREEMPT_TRIG_LEN;
    pmt_cfg.adc_ch[0] = BOARD_RDC_ADC_I_CHN;
    pmt_cfg.inten[0] = inten;
    adc16_set_pmt_config(BOARD_RDC_ADC_I_BASE, &pmt_cfg);
    pmt_cfg.adc_ch[0] = BOARD_RDC_ADC_Q_CHN;
    adc16_set_pmt_config(BOARD_RDC_ADC_Q_BASE, &pmt_cfg);
}

void adc_init(void)
{
    adc16_config_t cfg;
    adc16_channel_config_t ch_cfg;

    /* initialize an ADC instance */
    adc16_get_default_config(&cfg);
    cfg.res            = adc16_res_16_bits;
    cfg.conv_mode      = adc16_conv_mode_preemption;
    cfg.adc_clk_div    = adc16_clock_divider_4;
#if !defined(HPM_IP_FEATURE_ADC16_FORCE_SYNC_AHB) || !HPM_IP_FEATURE_ADC16_FORCE_SYNC_AHB
    cfg.sel_sync_ahb   = true;
#endif
adc16_init(BOARD_RDC_ADC_I_BASE, &cfg);
    adc16_init(BOARD_RDC_ADC_Q_BASE, &cfg);

    adc16_get_channel_default_config(&ch_cfg);
    ch_cfg.sample_cycle  = 20;
    ch_cfg.ch            = BOARD_RDC_ADC_I_CHN;
    adc16_init_channel(BOARD_RDC_ADC_I_BASE, &ch_cfg);
    ch_cfg.sample_cycle  = 20;
    ch_cfg.ch            = BOARD_RDC_ADC_Q_CHN;
    adc16_init_channel(BOARD_RDC_ADC_Q_BASE, &ch_cfg);

    adc16_enable_motor(BOARD_RDC_ADC_I_BASE);
    adc16_enable_motor(BOARD_RDC_ADC_Q_BASE);
}

void init_pwm_pla_trgm(TRGM_Type *ptr)
{
    trgm_output_t trgm_output_cfg;

/*The GPIO is designed for debug */
#ifdef RDC_SAMPLE_TEST_GPIO_OUTPUT
    /* trig0 p0 */
    trgm_output_cfg.invert = false;
    trgm_output_cfg.type   = trgm_output_pulse_at_input_falling_edge;
    trgm_output_cfg.input  = BOARD_RDC_TRG_IN;
    trgm_output_config(ptr, BOARD_RDC_TRG_OUT, &trgm_output_cfg);
    trgm_enable_io_output(ptr, 1);
#endif

    /* trig0 adc */
    trgm_output_cfg.invert = false;
    trgm_output_cfg.type   = trgm_output_pulse_at_input_falling_edge;
    trgm_output_cfg.input  = BOARD_RDC_TRG_IN;
    trgm_output_config(ptr, BOARD_RDC_TRG_ADC, &trgm_output_cfg);
}

void rdc_cfg(RDC_Type *rdc)
{
    rdc_output_cfg_t cfg = {0};
    rdc_input_cfg_t inputcfg = {0};

#ifdef RDC_USE_DAC
    cfg.mode = rdc_output_dac;
#else
    cfg.mode = rdc_output_pwm;
#endif
    cfg.excitation_period_cycle = RDC_EXC_PERIOD_CYCLES;
    cfg.excitation_precision = rdc_output_precision_64_point;
    cfg.pwm_period = rdc_output_pwm_period_1_sample;
    cfg.output_swap = true;
    cfg.amp_offset = 0;
    cfg.amp_man = 2;
    cfg.amp_exp = 3;
    cfg.pwm_dither_enable = false;
    cfg.pwm_exc_n_low_active = false;
    cfg.pwm_exc_p_low_active = false;
    rdc_output_config(rdc, &cfg);
#if defined(HPM_IP_FEATURE_RDC_IIR) && (HPM_IP_FEATURE_RDC_IIR)
    trgm_adc_matrix_config(HPM_TRGM0, BOARD_APP_RDC_ADC_MATRIX_TO_ADC0, BOARD_APP_RDC_ADC_MATRIX_FROM_ADC_I, false);
    trgm_adc_matrix_config(HPM_TRGM0, BOARD_APP_RDC_ADC_MATRIX_TO_ADC1, BOARD_APP_RDC_ADC_MATRIX_FROM_ADC_Q, false);
#endif
    rdc_output_trig_offset_config(rdc, trigger_out_0, 150);
    rdc_output_trig_enable(rdc, trigger_out_0);
    rdc_output_trig_disable(rdc, trigger_out_1);
    rdc_exc_enable(rdc);

    inputcfg.rectify_signal_sel = rdc_rectify_signal_exc_0_ph;
    inputcfg.acc_cycle_len = 4;
    inputcfg.acc_input_chn_i = BOARD_RDC_ADC_I_CHN;
    inputcfg.acc_input_chn_q = BOARD_RDC_ADC_Q_CHN;
    inputcfg.acc_input_port_i = 0;
    inputcfg.acc_input_port_q = 1;
    inputcfg.acc_stamp = rdc_acc_stamp_end_of_acc;
    rdc_input_config(rdc, &inputcfg);

    rdc_acc_cfg_t acc_cfg = {0};
    acc_cfg.continue_edge_num = 4;
    acc_cfg.edge_distance = 1;
    acc_cfg.exc_carrier_period = RDC_EXC_PERIOD_CYCLES;
    acc_cfg.right_shift_without_sign = 8;
    rdc_set_acc_config(rdc, &acc_cfg);

    rdc_acc_enable(rdc);
    rdc_interrupt_config(BOARD_RDC_BASE, acc_vld_i_stat | acc_vld_q_stat);
    intc_m_enable_irq_with_priority(BOARD_RDC_IRQ, 1);
}

#ifdef RDC_USE_DAC
static hpm_stat_t init_dac(void)
{
    dac_config_t config = {0};
    uint32_t input_hz = board_init_dac_clock(BOARD_DAC_BASE, true);

    board_init_dac_pins(BOARD_DAC_BASE);
    synt_enable_timestamp(HPM_SYNT, true);
    dac_get_default_config(&config);
    config.sync_mode = true; /* DAC and RDC use the AHB clock. */
    config.dac_mode = dac_mode_trig;
    if (dac_calc_ana_divider(input_hz, DAC_SOC_ANA_CLK_FREQ_MAX, &config.ana_div) != status_success) {
        return status_invalid_argument;
    }
    hpm_stat_t status = dac_init(BOARD_DAC_BASE, &config);
    if (status != status_success) {
        return status;
    }

    trgm_dac_matrix_config(BOARD_RDC_TRGM, BOARD_RDC_DAC_MATRIX_TO_DAC0, BOARD_RDC_DAC_MATRIX_FROM_RDC, false);
    dac_enable_conversion(BOARD_DAC_BASE, true);
    return status_success;
}
#endif

typedef struct {
    int32_t i;
    int32_t q;
    uint32_t sector;
} resolver_sample_t;

static volatile resolver_sample_t latest_sample;
static volatile bool sample_ready;

static void record_sample(int32_t i, int32_t q)
{
    if (i == 0 && q == 0) {
        return;
    }

    /*
     * atan2(I, Q) wraps at the negative Q axis. At an I sign change, the
     * cross product distinguishes crossing that axis from crossing zero.
     */
    if ((i < 0) != (latest_sample.i < 0)) {
        int64_t q_prev_i = (int64_t)latest_sample.q * i;
        int64_t i_prev_q = (int64_t)latest_sample.i * q;

        if (i < 0 && q_prev_i > i_prev_q) {
            latest_sample.sector = (latest_sample.sector + 1U) % RESOLVER_POLE_PAIRS;
        } else if (i >= 0 && q_prev_i < i_prev_q) {
            latest_sample.sector = (latest_sample.sector + RESOLVER_POLE_PAIRS - 1U) % RESOLVER_POLE_PAIRS;
        }
    }
    latest_sample.i = i;
    latest_sample.q = q;
    sample_ready = true;
}

SDK_DECLARE_EXT_ISR_M(BOARD_RDC_IRQ, isr_acc_i_q_sample)
void isr_acc_i_q_sample(void)
{
    uint32_t status = get_interrupt_status(BOARD_RDC_BASE);
    static bool acc_i_status = false;
    static bool acc_q_status = false;
    if (RDC_INT_EN_ACC_VLD_I_EN_GET(status)) {
        rdc_interrupt_clear_flag_bits(BOARD_RDC_BASE, RDC_INT_EN_ACC_VLD_I_EN_MASK);
        acc_i_status = true;

    }
    if (RDC_INT_EN_ACC_VLD_Q_EN_GET(status)) {
        rdc_interrupt_clear_flag_bits(BOARD_RDC_BASE, RDC_INT_EN_ACC_VLD_Q_EN_MASK);
        acc_q_status = true;
    }
    if ((acc_i_status) && (acc_q_status)) {
        acc_i_status = false;
        acc_q_status = false;
        int32_t i = (int32_t)rdc_get_acc_avl(BOARD_RDC_BASE, rdc_acc_chn_i);
        int32_t q = (int32_t)rdc_get_acc_avl(BOARD_RDC_BASE, rdc_acc_chn_q);
        record_sample(i, q);
    }
}

/*
 * Recover the first sample of a confirmed crossing from RISE_DELAY or FALL_DELAY.
 * All times are in RDC clocks. ADC samples must be evenly spaced. The FILTER
 * field counts the extra same-sign samples required after the first sample.
 * Return a delay usable in SYNC_DELAY, or 0 for an invalid or second-half edge.
 */
static uint32_t rdc_compensate_edge_delay(uint32_t capture, uint32_t period_cycles,
                                         uint32_t sample_interval_cycles, uint8_t filter)
{
    int64_t filter_delay = (int64_t)filter * sample_interval_cycles;
    int64_t edge = (int64_t)capture - filter_delay;

    /* The hardware counter restarts at 2 and runs through period_cycles + 1. */
    if (capture < 2U || capture - 2U >= period_cycles || sample_interval_cycles == 0U ||
        filter > 7U || filter_delay >= period_cycles) {
        return 0;
    }
    if (edge < 2) {
        edge += period_cycles;
    }
    return edge < period_cycles / 2U ? (uint32_t)edge : 0U;
}

static uint32_t measure_sync_delay(RDC_Type *rdc, rdc_input_acc_chn_t chn)
{
    uint32_t rise_sum = 0, fall_sum = 0;
    uint32_t rise_count = 0, fall_count = 0;
    uint32_t rise_flag = (chn == rdc_acc_chn_i) ? rising_delay_i_stat : rising_delay_q_stat;
    uint32_t fall_flag = (chn == rdc_acc_chn_i) ? falling_delay_i_stat : falling_delay_q_stat;
    uint32_t rise, fall, status;
    uint32_t timing = rdc->EXC_TIMMING;
    uint32_t period = RDC_EXC_PERIOD_EXC_PERIOD_GET(rdc->EXC_PERIOD);
    /* This sample triggers the ADC once per excitation PWM period. */
    uint32_t sample_interval = RDC_EXC_TIMMING_SMP_RATE_GET(timing) * (1U + RDC_EXC_TIMMING_PWM_PRD_GET(timing));
    uint8_t filter = RDC_EDG_DET_CTL_FILTER_GET(rdc->EDG_DET_CTL);

    rdc_interrupt_config(rdc, rise_flag | fall_flag);
    for (uint32_t i = 0; i < 100; i++) {
        rdc_interrupt_clear_flag_bits(rdc, rise_flag | fall_flag);
        board_delay_ms(1);
        status = get_interrupt_status(rdc);
        if (chn == rdc_acc_chn_i) {
            rise = rdc_get_rise_delay_i(rdc);
            fall = rdc_get_fall_delay_i(rdc);
        } else {
            rise = rdc_get_rise_delay_q(rdc);
            fall = rdc_get_fall_delay_q(rdc);
        }

        /* Either crossing can be in the first half-cycle, depending on resolver position. */
        rise = rdc_compensate_edge_delay(rise, period, sample_interval, filter);
        fall = rdc_compensate_edge_delay(fall, period, sample_interval, filter);
        if ((status & rise_flag) && (rise != 0)) {
            rise_sum += rise;
            rise_count++;
        }
        if ((status & fall_flag) && (fall != 0)) {
            fall_sum += fall;
            fall_count++;
        }
    }
    rdc_interrupt_reset_config(rdc, rise_flag | fall_flag);
    rdc_interrupt_clear_flag_bits(rdc, rise_flag | fall_flag);

    /* Keep one edge polarity so jitter at the half-cycle boundary cannot mix opposite edges. */
    if ((rise_count > 0) && (rise_count >= fall_count)) {
        return rise_sum / rise_count;
    }
    return fall_count > 0 ? fall_sum / fall_count : 0;
}

static bool set_measured_sync_delays(RDC_Type *rdc, bool measure_i, bool measure_q)
{
    uint32_t delay_i = measure_i ? measure_sync_delay(rdc, rdc_acc_chn_i) : 0U;
    uint32_t delay_q = measure_q ? measure_sync_delay(rdc, rdc_acc_chn_q) : 0U;

    /* A winding at a null borrows the timing of the other winding. */
    if (!measure_i) {
        delay_i = delay_q;
    } else if (!measure_q) {
        delay_q = delay_i;
    }

    uint32_t difference = (delay_i > delay_q) ? delay_i - delay_q : delay_q - delay_i;
    uint32_t period = RDC_EXC_PERIOD_EXC_PERIOD_GET(rdc->EXC_PERIOD);
    if (delay_i == 0U || delay_q == 0U || difference > period / 4U) {
        return false;
    }
    rdc_set_acc_sync_delay(rdc, rdc_acc_chn_i, delay_i);
    rdc_set_acc_sync_delay(rdc, rdc_acc_chn_q, delay_q);
    return true;
}

static bool calibrate_sync_delay(RDC_Type *rdc)
{
    int32_t max_i, min_i, max_q, min_q;
    int32_t span_i, span_q;
    bool measure_i, measure_q;

    rdc_clear_i_maxval(rdc);
    rdc_clear_i_minval(rdc);
    rdc_clear_q_maxval(rdc);
    rdc_clear_q_minval(rdc);
    board_delay_ms(20);
    max_i = rdc_get_i_maxval(rdc);
    min_i = rdc_get_i_minval(rdc);
    max_q = rdc_get_q_maxval(rdc);
    min_q = rdc_get_q_minval(rdc);
    if (min_i < 0 || max_i < min_i || min_q < 0 || max_q < min_q) {
        printf("RDC calibration failed: missing ADC samples.\r\n");
        return false;
    }

    span_i = max_i - min_i;
    span_q = max_q - min_q;
    rdc_set_edge_detection_offset(rdc, rdc_acc_chn_i, min_i + span_i / 2 - 0x800000);
    rdc_set_edge_detection_offset(rdc, rdc_acc_chn_q, min_q + span_q / 2 - 0x800000);
    measure_i = span_i > 0 && span_i * RDC_WEAK_SIGNAL_RATIO >= span_q;
    measure_q = span_q > 0 && span_q * RDC_WEAK_SIGNAL_RATIO >= span_i;
    if (measure_i || measure_q) {
        if (set_measured_sync_delays(rdc, measure_i, measure_q)) {
            return true;
        }
        /* Move the half-cycle boundary away from the crossing and measure both channels on the same reference. */
        rdc->RDC_CTL = (rdc->RDC_CTL & ~RDC_RDC_CTL_RECTIFY_SEL_MASK) |
                       RDC_RDC_CTL_RECTIFY_SEL_SET(rdc_rectify_signal_exc_90_ph);
        if (set_measured_sync_delays(rdc, measure_i, measure_q)) {
            return true;
        }
    }

    printf("RDC calibration failed: no consistent reference crossing.\r\n");
    return false;
}

static float get_relative_mechanical_angle(const resolver_sample_t *sample)
{
    static bool initialized;
    static float initial_deg;
    float electrical_deg = atan2f((float)sample->i, (float)sample->q) * (180.0f / HPM_PI_FLOAT);
    float mechanical_deg = (sample->sector * 360.0f + electrical_deg) / RESOLVER_POLE_PAIRS;

    if (!initialized) {
        initial_deg = mechanical_deg;
        initialized = true;
    }
    mechanical_deg -= initial_deg;
    if (mechanical_deg < 0.0f) {
        mechanical_deg += 360.0f;
    }
    return mechanical_deg >= 360.0f ? 0.0f : mechanical_deg;
}

int main(void)
{
    uint32_t freq;

    board_init();
    board_init_adc_clock(BOARD_RDC_ADC_I_BASE, true);
    board_init_adc_clock(BOARD_RDC_ADC_Q_BASE, true);
#ifdef RDC_USE_DAC
    if (init_dac() != status_success) {
        printf("RDC DAC initialization failed.\r\n");
        return 1;
    }
#endif
    init_rdc_pin();
    adc_init();
    init_pwm_pla_trgm(BOARD_RDC_TRGM);
    init_trigger_cfg(BOARD_RDC_ADC_TRG, true);
    adc16_enable_pmt_queue(BOARD_RDC_ADC_I_BASE, BOARD_RDC_ADC_TRG);
    adc16_enable_pmt_queue(BOARD_RDC_ADC_Q_BASE, BOARD_RDC_ADC_TRG);
    freq = clock_get_frequency(BOARD_PLB_PWM_CLOCK_NAME);
    printf("freq:%d.\r\n", freq);
    rdc_cfg(BOARD_RDC_BASE);
    rdc_output_trig_sw(BOARD_RDC_BASE);
    if (!calibrate_sync_delay(BOARD_RDC_BASE)) {
        return 1;
    }
    board_delay_ms(100);
    rdc_interrupt_enable(BOARD_RDC_BASE);
    while (1) {
        if (sample_ready) {
            uint32_t irq_state = disable_global_irq(CSR_MSTATUS_MIE_MASK);
            resolver_sample_t sample = latest_sample;
            sample_ready = false;
            restore_global_irq(irq_state & CSR_MSTATUS_MIE_MASK);

            printf("theta:%f.\r\n", get_relative_mechanical_angle(&sample));
        }
    }
}
