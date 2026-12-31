/*
 * Copyright (c) 2021,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include <stdio.h>
#include "audio_loopback.h"

int main(void)
{
    board_init();
    printf("audio codec example\n");
    if (audio_loopback_init() != status_success) {
        return 1;
    }

    printf("Test Codec playback and record\n");
    i2s_start(BOARD_APP_I2S_BASE);
    while (1) {
        audio_loopback_write(audio_loopback_read());
    }
}
