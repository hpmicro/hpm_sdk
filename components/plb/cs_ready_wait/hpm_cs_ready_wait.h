/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_CS_READY_WAIT_H
#define HPM_CS_READY_WAIT_H

#include "hpm_plb_drv.h"
#include "hpm_trgm_drv.h"

/**
 * @brief PLB CS/READY to WAIT logic configuration.
 *
 * The logic is a one-bit state machine:
 *
 * - `initial_wait` is the state before the first edge is observed. Set it to
 *   true when CS is idle high at startup.
 * - CS falling clears WAIT.
 * - READY rising or CS rising sets WAIT.
 * - READY falling or CS falling clears WAIT.
 *
 * The state is held in a PLB Type-B data cell. The output changes on the next
 * PLB clock after an edge pulse reaches the PLB input.
 */
typedef struct {
    PLB_Type *plb;
    TRGM_Type *trgm;
    plb_chn_t plb_chn;
    uint16_t cs_input_trgmux;
    uint16_t ready_input_trgmux;
    uint16_t wait_output_trgmux;
    bool initial_wait;
} plb_cs_ready_wait_config_t;

#if defined(__cplusplus)
extern "C" {
#endif

/**
 * @brief Initialize the PLB CS/READY to WAIT state machine.
 *
 * @param cfg Configuration, including TRGM input and output selectors.
 */
void plb_cs_ready_wait_init(const plb_cs_ready_wait_config_t *cfg);

#if defined(__cplusplus)
}
#endif

#endif /* HPM_CS_READY_WAIT_H */
