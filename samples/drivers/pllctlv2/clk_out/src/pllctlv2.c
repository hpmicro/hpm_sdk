/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include "board.h"
#include <stdio.h>
#include "hpm_common.h"
#include "hpm_clock_drv.h"
#include "hpm_pllctlv2_drv.h"

#define TEST_PLLCTL HPM_PLLCTLV2

#ifndef BOARD_APP_PLLCTLV2_TEST_PLL
#if defined(PLLCTL_SOC_PLL_MAX_COUNT) && (PLLCTL_SOC_PLL_MAX_COUNT > 2)
#define TEST_PLL         pllctlv2_pll2
#define TEST_PLL_CLK     pllctlv2_clk0
#define TEST_PLL_NAME    clk_pll2clk0
#define TEST_CLK_REF_SRC clk_src_pll2_clk0
#else
#define TEST_PLL         pllctlv2_pll1
#define TEST_PLL_CLK     pllctlv2_clk0
#define TEST_PLL_NAME    clk_pll1clk0
#define TEST_CLK_REF_SRC clk_src_pll1_clk0
#endif
#else
#define TEST_PLL         BOARD_APP_PLLCTLV2_TEST_PLL
#define TEST_PLL_CLK     BOARD_APP_PLLCTLV2_TEST_PLL_CLK
#define TEST_PLL_NAME    BOARD_APP_PLLCTLV2_TEST_PLL_NAME
#define TEST_CLK_REF_SRC BOARD_APP_CLK_REF_SRC_NAME
#endif

#ifndef TEST_PLL_FREQ
#define TEST_PLL_FREQ (960000000UL)
#endif
#ifndef TEST_PLL_DIV
#define TEST_PLL_DIV (24U)
#endif

int main(void)
{
    hpm_stat_t stat;

    board_init();
    /* Keep the console on the oscillator while reconfiguring the test PLL. */
    HPM_CHECK_RET(clock_set_source_divider(BOARD_CONSOLE_UART_CLK_NAME, clk_src_osc24m, 1));
    board_init_console();

    /* Hold REF on the oscillator until the PLL configuration is complete. */
    clock_add_to_group(BOARD_APP_CLK_REF_CLK_NAME, BOARD_RUNNING_CORE);
    HPM_CHECK_RET(clock_set_source_divider(BOARD_APP_CLK_REF_CLK_NAME, clk_src_osc24m, 1));
    clock_enable(TEST_PLL_NAME);
    while (!pllctlv2_pll_is_enabled(TEST_PLLCTL, TEST_PLL)) {
        NOP();
    }
    HPM_CHECK_RET(pllctlv2_init_pll_with_freq(TEST_PLLCTL, TEST_PLL, TEST_PLL_FREQ));
    pllctlv2_set_postdiv(TEST_PLLCTL, TEST_PLL, TEST_PLL_CLK, pllctlv2_div_1p0);
    HPM_CHECK_RET(clock_set_source_divider(BOARD_APP_CLK_REF_CLK_NAME, TEST_CLK_REF_SRC, TEST_PLL_DIV));
    board_init_clk_ref_pin();

    printf("PLLCTLV2 clock output example\n");
    printf("PLL%uCLK%u / %u: %luHz on %s\n", (unsigned)TEST_PLL, (unsigned)TEST_PLL_CLK, TEST_PLL_DIV,
           (unsigned long)clock_get_frequency(BOARD_APP_CLK_REF_CLK_NAME), BOARD_APP_CLK_REF_PIN_NAME);
    while (1) {
        NOP();
    }
    return 0;
}
