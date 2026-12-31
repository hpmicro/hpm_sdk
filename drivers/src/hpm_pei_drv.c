/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include "hpm_pei_drv.h"

/*============================================================================*/
/*                     Input Module (ABZ Decoder) APIs                         */
/*============================================================================*/

/**
 * @brief Initialize PEI input
 * @param[in] pei PEI base address
 * @param[in] config Input initialization configuration
 */
void pei_input_init(PEI_Type *pei, const pei_input_init_config_t *config)
{
    assert((config->z_config != NULL) &&
           (config->phcnt_mode == pei_input_phcnt_mode_ab_state || config->ab_edge_config != NULL));

    /* Reset counters */
    pei_input_reset_counter(pei);

    /* Configure phase total and parameter */
    pei_input_config_phase_total(pei, config->phase_total);

    /* Configure phase counter mode */
    pei_input_config_phcnt_mode(pei, config->phcnt_mode);

    /* Configure AB edge (only needed for edge_count mode) */
    if (config->phcnt_mode == pei_input_phcnt_mode_edge_count) {
        pei_input_config_ab_edge(pei, config->ab_edge_config);
    }

    /* Configure Z */
    pei_input_config_z(pei, config->z_config);

    /* Configure H0 signal if provided */
    if (config->h0_config != NULL) {
        pei_input_enable_h0_reset_phcnt(pei, config->h0_config->reset_phcnt_enable);
        pei_input_enable_h0_reset_zcnt(pei, config->h0_config->reset_zcnt_enable);
        pei_input_config_h0_condition(pei, &config->h0_config->home_cond);
    }

    /* Configure H1 signal if provided */
    if (config->h1_config != NULL) {
        pei_input_enable_h1_reset_phcnt(pei, config->h1_config->reset_phcnt_enable);
        pei_input_enable_h1_reset_zcnt(pei, config->h1_config->reset_zcnt_enable);
        pei_input_config_h1_condition(pei, &config->h1_config->home_cond);
    }

    /* Release reset */
    pei_input_release_counter(pei);

    /* Set initial zcnt, phcnt, and position after release reset */
    pei_input_set_zcnt(pei, config->init_zcnt);
    pei_input_set_phcnt_position(pei, config->init_phcnt);
}

/**
 * @brief Configure input filter
 * @param[in] pei PEI base address
 * @param[in] signal Signal to configure
 * @param[in] config Filter configuration
 */
void pei_input_config_filter(PEI_Type *pei, pei_input_filter_signal_t signal, const pei_input_filter_config_t *config)
{
    uint32_t filt_cfg = 0;
    uint16_t filter_length = config->filter_length;
    uint8_t shift = 0;
    uint16_t length;

    /* Calculate optimal shift and length values */
    /* FILTLEN register: bit11-9 = shift, bit8-0 = length */
    /* Actual filter length = length << shift */
    while (shift < 7U && filter_length > 511U) {
        filter_length >>= 1;
        shift++;
    }

    if (filter_length > 511U) {
        length = 511U;
    } else {
        length = filter_length;
    }

    filt_cfg |= PEI_I_FILT_CFG_OUTINV_SET(config->invert ? 1 : 0);
    filt_cfg |= PEI_I_FILT_CFG_MODE_SET(config->mode);
    filt_cfg |= PEI_I_FILT_CFG_SYNCEN_SET(config->sync_enable ? 1 : 0);
    filt_cfg |= PEI_I_FILT_CFG_FILTLEN_SET((uint16_t)((shift << 9) | length));

    pei->I_FILT_CFG[signal] = filt_cfg;
}

/**
 * @brief Get typical ABZ mode AB edge configuration
 * @param[out] config AB edge configuration for standard ABZ encoder mode
 */
void pei_input_get_typical_abz_mode_ab_edge_config(pei_input_ab_edge_config_t *config)
{
    config->edge_en = 0xFFU;  /**< Enable all 8 edges */
    config->edge_opt = 0x96U; /**< CW: inc, CCW: dec (bit1,2,4,7 set for dec) */
}

/**
 * @brief Get typical PD mode AB edge configuration
 * @param[out] config AB edge configuration for PD mode (A as PULSE, B as DIR)
 */
void pei_input_get_typical_pd_mode_ab_edge_config(pei_input_ab_edge_config_t *config)
{
    config->edge_en = 0x0FU;  /**< Enable A signal edges only */
    config->edge_opt = 0x05U; /**< A edges (B=1): inc, A edges (B=0): dec */
}

/**
 * @brief Get typical UD mode AB edge configuration
 * @param[out] config AB edge configuration for UD mode (A as UP, B as DOWN)
 */
void pei_input_get_typical_ud_mode_ab_edge_config(pei_input_ab_edge_config_t *config)
{
    config->edge_en = 0x55U;  /**< Enable A edges when B=0 and B edges when A=0 */
    config->edge_opt = 0x50U; /**< A edges (B=0): inc, B edges (A=0): dec */
}

/**
 * @brief Get typical Z signal configuration
 * @param[out] config Z signal configuration for standard ABZ encoder mode
 */
void pei_input_get_typical_z_config(pei_input_z_config_t *config)
{
    config->zcnt_mode = pei_input_zcnt_mode_z_sig_and_phase_total;
    config->z_point_sel = pei_input_z_point_sel_inside_zone;
    config->z_at_ab = pei_input_z_at_ab_11;
    config->z_edge_opt = pei_input_z_edge_opt_posedge_fwd_negedge_rev;
}

/*============================================================================*/
/*                        Prediction Module APIs                               */
/*============================================================================*/

/**
 * @brief Initialize prediction
 * @param[in] pei PEI base address
 * @param[in] config Prediction configuration
 */
void pei_prediction_init(PEI_Type *pei, const pei_prediction_config_t *config)
{
    uint32_t cfg = pei->PRED_CFG;

    pei->PRED_CFG &= ~PEI_PRED_CFG_PRED_EN_MASK;

    cfg &= ~(PEI_PRED_CFG_PRED_EN_MASK | PEI_PRED_CFG_PRED_MODE_MASK |
             PEI_PRED_CFG_PRED_SRC_SEL_MASK);
    cfg |= PEI_PRED_CFG_PRED_MODE_SET(config->pred_mode);
    cfg |= PEI_PRED_CFG_PRED_SRC_SEL_SET(config->src_sel);

    if (config->pred_position_config != NULL) {
        cfg &= ~PEI_PRED_CFG_PRED_DELTA_PRD_MASK;
        cfg |= PEI_PRED_CFG_PRED_DELTA_PRD_SET(config->pred_position_config->delta_period);
    }

    if (config->pred_time_config != NULL) {
        /* Monotonicity check: [ultra_time_d < ultra_time_u] < fast_time_d < fast_time_u < slow_time_d < slow_time_u < max_latency */
        assert(config->pred_time_config->fast_time_d < config->pred_time_config->fast_time_u);
        assert(config->pred_time_config->fast_time_u < config->pred_time_config->slow_time_d);
        assert(config->pred_time_config->slow_time_d < config->pred_time_config->slow_time_u);
        assert(config->pred_time_config->slow_time_u < config->pred_time_config->max_latency);
        assert(config->pred_time_config->delta_phase_slow <= config->pred_time_config->delta_phase_fast);

        if (config->pred_time_config->ultra_time_config != NULL) {
            assert(config->pred_time_config->ultra_time_config->ultra_time_d < config->pred_time_config->ultra_time_config->ultra_time_u);
            assert(config->pred_time_config->ultra_time_config->ultra_time_u < config->pred_time_config->fast_time_d);
            cfg &= ~PEI_PRED_CFG_PRED_BASE_SHIFT_MASK;
            cfg |= PEI_PRED_CFG_PRED_BASE_SHIFT_SET(config->pred_time_config->ultra_time_config->base_shift);
            pei->PRED_ULTRA_TIME_U = PEI_PRED_ULTRA_TIME_U_PRED_ULTRA_TIME_U_SET(config->pred_time_config->ultra_time_config->ultra_time_u);
            pei->PRED_ULTRA_TIME_D = PEI_PRED_ULTRA_TIME_D_PRED_ULTRA_TIME_D_SET(config->pred_time_config->ultra_time_config->ultra_time_d);
        }

        cfg &= ~(PEI_PRED_CFG_PRED_DELTA_PHASE_S_MASK | PEI_PRED_CFG_PRED_DELTA_PHASE_F_MASK);
        cfg |= PEI_PRED_CFG_PRED_DELTA_PHASE_S_SET(config->pred_time_config->delta_phase_slow);
        cfg |= PEI_PRED_CFG_PRED_DELTA_PHASE_F_SET(config->pred_time_config->delta_phase_fast);
        pei->PRED_MAX_LAT = PEI_PRED_MAX_LAT_PRED_MAX_LAT_SET(config->pred_time_config->max_latency);
        pei->PRED_SLOW_TIME_U = PEI_PRED_SLOW_TIME_U_PRED_SLOW_TIME_U_SET(config->pred_time_config->slow_time_u);
        pei->PRED_SLOW_TIME_D = PEI_PRED_SLOW_TIME_D_PRED_SLOW_TIME_D_SET(config->pred_time_config->slow_time_d);
        pei->PRED_FAST_TIME_U = PEI_PRED_FAST_TIME_U_PRED_FAST_TIME_U_SET(config->pred_time_config->fast_time_u);
        pei->PRED_FAST_TIME_D = PEI_PRED_FAST_TIME_D_PRED_FAST_TIME_D_SET(config->pred_time_config->fast_time_d);
    }

    pei->PRED_CFG = cfg;

    pei_prediction_load_preset_param(pei);

    /* Enable prediction at last */
    if (config->pred_enable) {
        pei->PRED_CFG |= PEI_PRED_CFG_PRED_EN_MASK;
    }
}

/*============================================================================*/
/*                       Output Module (ABZ Encoder) APIs                      */
/*============================================================================*/

/**
 * @brief Initialize PEI output
 * @param[in] pei PEI base address
 * @param[in] config Output initialization configuration
 */
void pei_output_init(PEI_Type *pei, const pei_output_config_t *config)
{
    uint32_t cfg;
    uint32_t phase_total = config->phase_total;
    uint32_t phcnt_scale = 1;

    /* Reset output counter */
    pei_output_reset_counter(pei);

    /* Calculate effective phase_total: UD/PD modes need 2x, e.g. AB mode 1024 phases/rev,
     * PD/UD mode needs 2048 phases/rev for the same revolution.
     */
    if (config->output_mode == pei_output_mode_ud || config->output_mode == pei_output_mode_pd) {
        phase_total = config->phase_total << 1;
        phcnt_scale = 2;
    }

    /* Configure O_CFG_0 register */
    cfg = pei->O_CFG_0;
    cfg &= ~(PEI_O_CFG_0_O_ENABLE_MASK | PEI_O_CFG_0_O_SYNC_IN_POS_EN_MASK |
             PEI_O_CFG_0_O_SRC_SEL_MASK | PEI_O_CFG_0_OUTPUT_MODE_MASK);
    cfg |= PEI_O_CFG_0_OUTPUT_MODE_SET(config->output_mode);
    cfg |= PEI_O_CFG_0_O_SRC_SEL_SET(config->src_sel);
    if (config->sync_first_pos_enable) {
        cfg |= PEI_O_CFG_0_O_SYNC_IN_POS_EN_MASK;
    }
    pei->O_CFG_0 = cfg;

    /* Configure phase cycle minimum in O_CFG_1 */
    pei->O_CFG_1 = (pei->O_CFG_1 & ~PEI_O_CFG_1_PHASE_CYCLE_MIN_MASK)
                 | PEI_O_CFG_1_PHASE_CYCLE_MIN_SET((config->phase_cycle_min > 0) ? (config->phase_cycle_min - 1) : 0);

    /* Configure phase total and parameter */
    pei_output_config_phase_total(pei, phase_total);

    /* Release reset */
    pei_output_release_counter(pei);

    /* Set initial position, zcnt, and phcnt before output enable */
    pei_output_set_position_phcnt(pei, config->init_position);
    pei_output_set_zcnt(pei, config->init_zcnt);

    /* Configure position change minimum */
    pei_output_set_pos_chg_min(pei, config->pos_chg_min);

    /* Configure Z signal if provided */
    if (config->z_config != NULL) {
        pei_output_config_z(pei, config->z_config->z_mode, config->z_config->z_start,
                            config->z_config->z_length,
                            (config->z_config->z_cycle > 0) ? (config->z_config->z_cycle - 1) : 0);
    }

    /* Configure H0 signal if provided */
    if (config->h0_config != NULL) {
        pei_output_config_h0(pei, config->h0_config->start_phcnt * phcnt_scale,
                             config->h0_config->start_zcnt,
                             (config->h0_config->length > 0) ? (config->h0_config->length - 1) : 0);
    }

    /* Configure H1 signal if provided */
    if (config->h1_config != NULL) {
        pei_output_config_h1(pei, config->h1_config->start_phcnt * phcnt_scale,
                             config->h1_config->start_zcnt,
                             (config->h1_config->length > 0) ? (config->h1_config->length - 1) : 0);
    }

    /* Configure output signal polarity if provided */
    if (config->pol_config != NULL) {
        pei_output_config_polarity(pei, config->pol_config->a_pol, config->pol_config->b_pol,
                                   config->pol_config->z_pol, config->pol_config->h0_pol,
                                   config->pol_config->h1_pol);
    }

    /* Enable output module */
    if (config->output_enable) {
        pei->O_CFG_0 |= PEI_O_CFG_0_O_ENABLE_MASK;
    }
}

