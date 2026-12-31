/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef AUDIO_LOOPBACK_H
#define AUDIO_LOOPBACK_H

#include "board.h"
#include "hpm_i2s_drv.h"

#define AUDIO_LOOPBACK_SAMPLE_RATE 48000U

hpm_stat_t audio_loopback_init(void);

static inline uint32_t audio_loopback_read(void)
{
    uint32_t sample;
    while (i2s_get_rx_line_fifo_level(BOARD_APP_I2S_BASE, BOARD_APP_I2S_RX_DATA_LINE) == 0U) {
    }
    i2s_receive_data(BOARD_APP_I2S_BASE, BOARD_APP_I2S_RX_DATA_LINE, &sample);
    return sample;
}

static inline void audio_loopback_write(uint32_t sample)
{
    i2s_send_data(BOARD_APP_I2S_BASE, BOARD_APP_I2S_TX_DATA_LINE, sample);
}

#endif /* AUDIO_LOOPBACK_H */
