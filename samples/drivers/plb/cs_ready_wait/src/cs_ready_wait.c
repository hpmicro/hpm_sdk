/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <stdio.h>

#include "board.h"
#include "hpm_cs_ready_wait.h"
#include "hpm_trgm_drv.h"

int main(void)
{
    const plb_cs_ready_wait_config_t config = {
        .plb = BOARD_PLB_COUNTER,
        .trgm = BOARD_PLB_TRGM,
        .plb_chn = plb_chn0,
        .cs_input_trgmux = BOARD_PLB_CS_INPUT_TRGMUX,
        .ready_input_trgmux = BOARD_PLB_READY_INPUT_TRGMUX,
        .wait_output_trgmux = BOARD_PLB_WAIT_OUTPUT_TRGMUX,
        .initial_wait = true,
    };

    board_init();
    init_plb_cs_ready_wait_pins();
    plb_cs_ready_wait_init(&config);
#if !defined(TRGM_SOC_HAS_IO_OUTPUT_ENABLE) || TRGM_SOC_HAS_IO_OUTPUT_ENABLE
    trgm_enable_io_output(BOARD_PLB_TRGM, 1U << BOARD_PLB_WAIT_OUTPUT_IO_SHIFT);
#else
    enable_plb_output();
#endif

    printf("PLB CS/READY WAIT demo.\r\n");
    printf("WAIT starts high, rises on CS/READY rising edges, and clears on CS/READY falling edges.\r\n");

    while (1) {
    }

    return 0;
}
