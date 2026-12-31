/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "board.h"
#include "audio_input.h"
#include "hpm_clock_drv.h"
#include "hpm_i2s_drv.h"
#include "hpm_dmamux_drv.h"
#ifdef HPMSOC_HAS_HPMSDK_DMAV2
#include "hpm_dmav2_drv.h"
#else
#include "hpm_dma_drv.h"
#endif
#include "hpm_mchtmr_drv.h"

#if defined(USE_CODEC_INPUT)
#include "hpm_codec_common.h"

#define INPUT_I2S  BOARD_APP_I2S_BASE
#define INPUT_LINE BOARD_APP_I2S_RX_DATA_LINE
#define INPUT_DMA_SRC BOARD_APP_I2S_RX_DMA_REQ
#ifdef BOARD_CODEC_I2C_BASE
#define CODEC_I2C BOARD_CODEC_I2C_BASE
#else
#define CODEC_I2C BOARD_APP_I2C_BASE
#endif

static hpm_stat_t init_codec(uint32_t mclk, bool invert_lrclk)
{
    codec_control_t control = {
        .ptr = CODEC_I2C,
        .slave_address = BOARD_AUDIO_CODEC_I2C_ADDR,
    };

#if defined(CONFIG_CODEC_WM8960)
    wm8960_config_t config;
    wm8960_get_default_config(&config);
    config.route = wm8960_route_record;
    config.format.mclk_hz = mclk;
    config.format.sample_rate = HPM_KWS_SAMPLE_RATE;
    config.format.bit_width = 32;
    config.lrclk_polarity = invert_lrclk ? wm8960_lrclk_polarity_high_for_left_channel :
                                          wm8960_lrclk_polarity_low_for_left_channel;
    return wm8960_init(&control, &config);
#elif defined(CONFIG_CODEC_SGTL5000)
    sgtl_config_t config;
    sgtl_get_default_config(&config);
    config.route = sgtl_route_record;
    config.format.mclk_hz = mclk;
    config.format.sample_rate = HPM_KWS_SAMPLE_RATE;
    config.format.bit_width = 32;
    config.lrclk_polarity = invert_lrclk ? sgtl_lrclk_polarity_high_for_left_channel :
                                          sgtl_lrclk_polarity_low_for_left_channel;
    return sgtl_init(&control, &config);
#elif defined(CONFIG_CODEC_ES8389)
    es8389_config_t config;
    es8389_get_default_config(&config);
    config.mclk_hz = mclk;
    config.sample_rate = HPM_KWS_SAMPLE_RATE;
    config.data_width = 32;
    config.lrclk_polarity = invert_lrclk ? es8389_lrclk_polarity_high_for_left_channel :
                                          es8389_lrclk_polarity_low_for_left_channel;
    return es8389_init(&control, &config);
#else
#error "Unsupported audio codec"
#endif
}

static hpm_stat_t init_input(void)
{
    hpm_stat_t stat;
    i2s_config_t config;
    i2s_transfer_config_t transfer;
    uint32_t mclk;

    init_i2s_pins(INPUT_I2S);
    mclk = board_config_i2s_clock(INPUT_I2S, HPM_KWS_SAMPLE_RATE);
    i2s_get_default_config(INPUT_I2S, &config);
    config.enable_mclk_out = true;
    HPM_CHECK_RET(i2s_init(INPUT_I2S, &config));

    i2s_get_default_transfer_config(&transfer);
    transfer.sample_rate = HPM_KWS_SAMPLE_RATE;
    transfer.data_line = INPUT_LINE;
#if defined(CONFIG_CODEC_WM8960)
    transfer.channel_slot_mask = 0x2; /* WM8960 microphone on the right input */
#else
    transfer.channel_slot_mask = 0x1; /* left input */
#endif
    HPM_CHECK_RET(i2s_config_rx(INPUT_I2S, mclk, &transfer));
    board_init_i2c(CODEC_I2C);
    HPM_CHECK_RET(init_codec(mclk, config.invert_fclk_out));
    return status_success;
}

#else
#ifdef HPMSOC_HAS_HPMSDK_PDMLITE
#include "hpm_pdmlite_drv.h"
#else
#include "hpm_pdm_drv.h"
#endif

#define INPUT_I2S  BOARD_MIC_I2S
#define INPUT_LINE BOARD_MIC_I2S_DATA_LINE
#define INPUT_DMA_SRC BOARD_MIC_I2S_RX_DMAMUX_SRC

static hpm_stat_t init_input(void)
{
    hpm_stat_t stat;
    i2s_config_t config;
    i2s_transfer_config_t transfer;
    pdm_config_t pdm;
    uint32_t pdm_clock = board_init_pdm_clock();

    init_pdm_pins();
    i2s_get_default_config(INPUT_I2S, &config);
    HPM_CHECK_RET(i2s_init(INPUT_I2S, &config));
    i2s_get_default_transfer_config_for_pdm(&transfer);
    transfer.sample_rate = HPM_KWS_SAMPLE_RATE;
    transfer.data_line = INPUT_LINE;
    transfer.channel_slot_mask = BOARD_PDM_SINGLE_CHANNEL_MASK;
    HPM_CHECK_RET(i2s_config_rx(INPUT_I2S, clock_get_frequency(BOARD_MIC_I2S_CLK_NAME), &transfer));

    pdm_get_default_config(HPM_PDM, &pdm);
    HPM_CHECK_RET(pdm_init(HPM_PDM, &pdm));
    HPM_CHECK_RET(pdm_config_sample_rate(HPM_PDM, pdm_clock, HPM_KWS_SAMPLE_RATE));
    return status_success;
}
#endif

#define RX_CHANNEL  1U
#define QUEUE_DEPTH 32U

static ATTR_PLACE_AT_NONCACHEABLE_NON_INIT_WITH_ALIGNMENT(8) uint32_t rx_words[2][HPM_KWS_HOP_LENGTH];
static dma_channel_config_t dma_config;
static uint32_t rx_index;
static volatile int16_t queue[QUEUE_DEPTH][HPM_KWS_HOP_LENGTH];
static volatile unsigned int produced;
static volatile unsigned int consumed;
static volatile bool skip_partial;
static volatile bool dma_fault;
static volatile hpm_stat_t capture_status;
static uint32_t timeout_ticks;

static hpm_stat_t start_transfer(void)
{
    dma_config.dst_addr = core_local_mem_to_sys_address(BOARD_RUNNING_CORE, (uint32_t)rx_words[rx_index]);
    return dma_setup_channel(BOARD_APP_DMA1, RX_CHANNEL, &dma_config, true);
}

SDK_DECLARE_EXT_ISR_M(BOARD_APP_DMA1_IRQ, audio_rx_isr)
void audio_rx_isr(void)
{
    uint32_t irq = dma_check_transfer_status(BOARD_APP_DMA1, RX_CHANNEL);
    const volatile uint32_t *words = rx_words[rx_index];

    if (irq & (DMA_CHANNEL_STATUS_ERROR | DMA_CHANNEL_STATUS_ABORT)) {
        dma_fault = true;
        capture_status = status_fail;
        return;
    }
    if (!(irq & DMA_CHANNEL_STATUS_TC)) {
        return;
    }
    rx_index ^= 1U;
    if (start_transfer() != status_success) {
        dma_fault = true;
        capture_status = status_fail;
        return;
    }
    uint32_t line_status = i2s_check_data_line_status(INPUT_I2S, INPUT_LINE);
    if (skip_partial) {
        /* The trigger can arrive in the middle of a DMA block. */
        skip_partial = false;
        return;
    }
    if (produced == AUDIO_INPUT_BLOCKS || capture_status != status_success) {
        return;
    }
    if ((line_status & i2s_data_line_rx_fifo_overrun) || produced - consumed == QUEUE_DEPTH) {
        capture_status = status_fail;
        return;
    }
    volatile int16_t *block = queue[produced % QUEUE_DEPTH];
    for (size_t i = 0; i < HPM_KWS_HOP_LENGTH; i++) {
        block[i] = (int16_t)(words[i] >> 16);
    }
    produced++;
}

hpm_stat_t audio_input_init(void)
{
    hpm_stat_t stat;
    HPM_CHECK_RET(init_input());
    timeout_ticks = clock_get_frequency(clock_mchtmr0) / 10; /* 100 ms */
    produced = AUDIO_INPUT_BLOCKS;
    dma_default_channel_config(BOARD_APP_DMA1, &dma_config);
    dma_config.src_addr = (uint32_t)&INPUT_I2S->RXD[INPUT_LINE];
    dma_config.src_width = DMA_TRANSFER_WIDTH_WORD;
    dma_config.dst_width = DMA_TRANSFER_WIDTH_WORD;
    dma_config.src_mode = DMA_HANDSHAKE_MODE_HANDSHAKE;
    dma_config.src_addr_ctrl = DMA_ADDRESS_CONTROL_FIXED;
    dma_config.size_in_byte = sizeof(rx_words[0]);
    dmamux_config(BOARD_APP_DMAMUX, DMA_SOC_CHN_TO_DMAMUX_CHN(BOARD_APP_DMA1, RX_CHANNEL), INPUT_DMA_SRC, true);
    HPM_CHECK_RET(start_transfer());
    intc_m_enable_irq_with_priority(BOARD_APP_DMA1_IRQ, 1);
    i2s_enable_rx_dma_request(INPUT_I2S);
    i2s_start(INPUT_I2S);
#if !defined(USE_CODEC_INPUT)
    pdm_start(HPM_PDM);
#endif
    return status_success;
}

hpm_stat_t audio_input_begin(void)
{
    intc_m_disable_irq(BOARD_APP_DMA1_IRQ);
    produced = 0;
    consumed = 0;
    skip_partial = true;
    capture_status = status_success;
    if (dma_fault) {
        capture_status = start_transfer();
        dma_fault = capture_status != status_success;
    }
    intc_m_enable_irq_with_priority(BOARD_APP_DMA1_IRQ, 1);
    return capture_status;
}

hpm_stat_t audio_input_read(int16_t pcm[HPM_KWS_HOP_LENGTH])
{
    uint32_t start = (uint32_t)mchtmr_get_count(HPM_MCHTMR);
    while (produced == consumed && capture_status == status_success) {
        if ((uint32_t)mchtmr_get_count(HPM_MCHTMR) - start >= timeout_ticks) {
            return status_timeout;
        }
    }
    if (capture_status != status_success) {
        return capture_status;
    }
    const volatile int16_t *block = queue[consumed % QUEUE_DEPTH];
    for (size_t i = 0; i < HPM_KWS_HOP_LENGTH; i++) {
        pcm[i] = block[i];
    }
    consumed++;
    return status_success;
}
