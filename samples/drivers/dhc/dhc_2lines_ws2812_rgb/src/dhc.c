/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include "board.h"
#include "hpm_clock_drv.h"
#include "hpm_dhc_drv.h"
#include "hpm_interrupt.h"
#include "hpm_dmamux_drv.h"
#include "hpm_dmav2_drv.h"

#define WS2812_BIT_RATE 800000U
#define WS2812_CNT      60

#define DHC_LINE_EN (BOARD_DHC_APP_TX_LINE0 | BOARD_DHC_APP_TX_LINE1)

#define DHC_DMA_TX_CH 0

#define DHC_USING_IRQ 1

ATTR_PLACE_AT_WITH_ALIGNMENT(".ahb_sram", 4) static uint16_t s_tx_data[WS2812_CNT][3];
static volatile bool s_trans_end_flag;
static uint8_t s_loop_cnt;

static void init_dhc_config(void)
{
    dhc_data_config_t data_config = { 0 };
    dhc_clk_config_t clk_config = { 0 };
    dhc_cs_config_t cs_config = { 0 };
    dhc_dma_config_t dma_config = { 0 };

    init_dhc_pins();

    clock_add_to_group(BOARD_DHC_APP_CLK_NAME, BOARD_RUNNING_CORE);

    dhc_trans_reset(BOARD_DHC_APP_BASE);

    data_config.data_line_en = DHC_LINE_EN;
    data_config.data_dir_output = DHC_LINE_EN;
    data_config.data_invert = 0x0u;
    data_config.rx_msb_first = true;
    data_config.tx_msb_first = true;
    dhc_config_data_lines(BOARD_DHC_APP_BASE, &data_config);

    clk_config.encoding_mode = dhc_pulse_width_encoding_mode;
    clk_config.clk_div = 1;
    /* WS2812 bit time is 1.25 us with a 200 MHz DHC source clock. */
    clk_config.clk_low_cycle = clock_get_frequency(BOARD_DHC_APP_CLK_NAME) / (2U * WS2812_BIT_RATE);
    clk_config.clk_high_cycle = clk_config.clk_low_cycle;
    clk_config.clk_output_en = true;
    clk_config.clk_invert = false;
    dhc_config_clk_line(BOARD_DHC_APP_BASE, &clk_config);

    cs_config.cs_sel_dataline = 0;
    cs_config.cs_output_enable = false;
    cs_config.cs_wakeup_len = 0;
    cs_config.cs_output_disable_point = 0;
    cs_config.cs_recover_link_num = 0;
    dhc_config_cs_line(BOARD_DHC_APP_BASE, &cs_config);

    dma_config.rx_dma_en = false;
    dma_config.tx_dma_en = true;
    dma_config.rx_data_format = dhc_data_2_byte;
    dma_config.tx_data_format = dhc_data_2_byte;
    dhc_config_dma(BOARD_DHC_APP_BASE, &dma_config);

#ifdef DHC_USING_IRQ
    dhc_clear_irq_flag(BOARD_DHC_APP_BASE, dhc_irq_trans_end);
    dhc_set_irq_enable(BOARD_DHC_APP_BASE, dhc_irq_trans_end);
    intc_m_enable_irq_with_priority(BOARD_DHC_APP_IRQ, 1);
#endif
}

static void init_dma_config(void)
{
    dma_channel_config_t dma_ch_config;

    dmamux_config(BOARD_APP_DMAMUX, DMA_SOC_CHN_TO_DMAMUX_CHN(BOARD_APP_DMA0, DHC_DMA_TX_CH), BOARD_DHC_APP_TX_DMA_REQ, true);

    /* tx config */
    dma_default_channel_config(BOARD_APP_DMA0, &dma_ch_config);
    dma_ch_config.en_infiniteloop = true;
    dma_ch_config.handshake_opt = DMA_HANDSHAKE_OPT_ONE_BURST;
    dma_ch_config.burst_opt = DMA_SRC_BURST_OPT_STANDAND_SIZE;
    dma_ch_config.priority = DMA_CHANNEL_PRIORITY_LOW;
    dma_ch_config.src_mode = DMA_HANDSHAKE_MODE_NORMAL;
    dma_ch_config.dst_mode = DMA_HANDSHAKE_MODE_HANDSHAKE;
    dma_ch_config.src_burst_size = DMA_NUM_TRANSFER_PER_BURST_1T;
    dma_ch_config.src_addr_ctrl = DMA_ADDRESS_CONTROL_INCREMENT;
    dma_ch_config.dst_addr_ctrl = DMA_ADDRESS_CONTROL_FIXED;
    dma_ch_config.interrupt_mask = 0;
    dma_ch_config.linked_ptr = 0;
    dma_ch_config.en_src_burst_in_fixed_trans = false;
    dma_ch_config.en_dst_burst_in_fixed_trans = false;
    dma_ch_config.swap_mode = DMA_SWAP_MODE_TABLE;
    dma_ch_config.swap_table = 0;
    dma_ch_config.src_addr = core_local_mem_to_sys_address(BOARD_RUNNING_CORE, (uint32_t)&s_tx_data[0][0]);
    dma_ch_config.dst_addr = dhc_get_txdata_addr(BOARD_DHC_APP_BASE);
    dma_ch_config.src_width = DMA_TRANSFER_WIDTH_HALF_WORD;
    dma_ch_config.dst_width = DMA_TRANSFER_WIDTH_HALF_WORD;
    dma_ch_config.size_in_byte = sizeof(s_tx_data);
    dma_setup_channel(BOARD_APP_DMA0, DHC_DMA_TX_CH, &dma_ch_config, true);
}

static void send_ws2812_data(void)
{
    for (uint8_t i = 0; i < WS2812_CNT; i++) {
        if (s_loop_cnt == 0) {
            s_tx_data[i][0] = 0xFFFF; /* G */
            s_tx_data[i][1] = 0;      /* R */
            s_tx_data[i][2] = 0;      /* B */
        } else if (s_loop_cnt == 1) {
            s_tx_data[i][0] = 0;      /* G */
            s_tx_data[i][1] = 0xFFFF; /* R */
            s_tx_data[i][2] = 0;      /* B */
        } else {
            s_tx_data[i][0] = 0;      /* G */
            s_tx_data[i][1] = 0;      /* R */
            s_tx_data[i][2] = 0xFFFF; /* B */
        }
    }
    s_loop_cnt++;
    if (s_loop_cnt >= 3) {
        s_loop_cnt = 0;
    }

    s_trans_end_flag = false;
    dhc_trans_sw_start(BOARD_DHC_APP_BASE, (WS2812_CNT * 24)); /* xxxx clk */
#ifdef DHC_USING_IRQ
    while (!s_trans_end_flag) {
        ;
    }
#else
    while ((dhc_get_irq_status(BOARD_DHC_APP_BASE) & dhc_irq_trans_end) != dhc_irq_trans_end) {
        ;
    }
#endif
}

int main(void)
{
    board_init();

    printf("dhc ws2812 example\n\n");

    init_dhc_config();
    init_dma_config();

    while (1) {
        send_ws2812_data();
        board_delay_ms(500);
    }

    return 0;
}

SDK_DECLARE_EXT_ISR_M(BOARD_DHC_APP_IRQ, dhc_isr)
void dhc_isr(void)
{
    if ((dhc_get_irq_status(BOARD_DHC_APP_BASE) & dhc_irq_trans_end) == dhc_irq_trans_end) {
        dhc_clear_irq_flag(BOARD_DHC_APP_BASE, dhc_irq_trans_end);
        s_trans_end_flag = true;
    }
}
