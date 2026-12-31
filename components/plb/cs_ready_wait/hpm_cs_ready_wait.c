/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "hpm_soc_feature.h"
#include "hpm_cs_ready_wait.h"

/* Type-B inputs are indexed as IN0..IN3 by the PLB LUT. */
enum {
    cs_falling_edge_input = 0,
    ready_rising_edge_input = 1,
    ready_falling_edge_input = 2,
    cs_rising_edge_input = 3,
};

static void configure_edge_input(TRGM_Type *trgm, uint16_t destination, uint16_t source, trgm_output_type_t type)
{
    trgm_output_t output = {
        .invert = false,
        .type = type,
        .input = source,
    };

    trgm_output_config(trgm, destination, &output);
}

void plb_cs_ready_wait_init(const plb_cs_ready_wait_config_t *cfg)
{
    uint16_t type_b_input = PLB_SOC_TYPEB_TRGM_INPUT0 + (cfg->plb_chn * 4U);
    uint16_t type_b_output = PLB_SOC_TYPEB_TRGM_OUTPUT0 + (cfg->plb_chn * 4U);

    /* One pulse is generated for every relevant edge. */
    configure_edge_input(cfg->trgm, type_b_input + cs_falling_edge_input, cfg->cs_input_trgmux, trgm_output_pulse_at_input_falling_edge);
    configure_edge_input(cfg->trgm, type_b_input + ready_rising_edge_input, cfg->ready_input_trgmux, trgm_output_pulse_at_input_rising_edge);
    configure_edge_input(cfg->trgm, type_b_input + ready_falling_edge_input, cfg->ready_input_trgmux, trgm_output_pulse_at_input_falling_edge);
    configure_edge_input(cfg->trgm, type_b_input + cs_rising_edge_input, cfg->cs_input_trgmux, trgm_output_pulse_at_input_rising_edge);

    /* CMP0 is the asserted WAIT state; CMP1 is the cleared state. */
    plb_type_b_set_cmp_val(cfg->plb, cfg->plb_chn, plb_type_b_cmp0, 1U);
    plb_type_b_set_cmp_val(cfg->plb, cfg->plb_chn, plb_type_b_cmp1, 0U);
    plb_type_b_set_cmp_mode(cfg->plb, cfg->plb_chn, plb_type_b_cmp0, plb_cmp_mode_ge);

    /* No edge keeps the state. Rising edges set WAIT; falling edges clear it. */
    for (uint8_t slice = plb_type_b_slice_0; slice <= plb_type_b_slice_15; slice++) {
        if ((slice & ((1U << ready_rising_edge_input) | (1U << cs_rising_edge_input))) != 0U) {
            plb_type_b_set_lut(cfg->plb, cfg->plb_chn, slice, plb_slice_opt_get_cmp0_val);
        } else if ((slice & ((1U << cs_falling_edge_input) | (1U << ready_falling_edge_input))) != 0U) {
            plb_type_b_set_lut(cfg->plb, cfg->plb_chn, slice, plb_slice_opt_get_cmp1_val);
        } else {
            plb_type_b_set_lut(cfg->plb, cfg->plb_chn, slice, plb_slice_opt_keep);
        }
    }

    /* Seed the state before enabling the external event stream. */
    plb_type_b_inject_by_sw(cfg->plb, cfg->plb_chn, cfg->initial_wait ? 1U : 0U);

    configure_edge_input(cfg->trgm, cfg->wait_output_trgmux, type_b_output, trgm_output_same_as_input);
}
