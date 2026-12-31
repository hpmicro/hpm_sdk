/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <stdio.h>
#include "board.h"
#include "audio_input.h"
#include "hpm_clock_drv.h"
#include "command_console.h"
#include "hpm_mchtmr_drv.h"
#include "hpm_kws.h"

static hpm_kws_context_t kws;

static void recognize(void)
{
    int16_t pcm[HPM_KWS_HOP_LENGTH];
    hpm_kws_result_t result;
    hpm_stat_t stat;
    uint32_t start, ticks;

    if (hpm_kws_begin(&kws) != HPM_KWS_OK) {
        printf("Recognition initialization failed\n");
        return;
    }
    printf("Recording for 2 seconds. Speak now.\n");
    start = (uint32_t)mchtmr_get_count(HPM_MCHTMR);
    stat = audio_input_begin();
    for (unsigned int i = 0; i < AUDIO_INPUT_BLOCKS && stat == status_success; i++) {
        stat = audio_input_read(pcm);
        if (stat == status_success && hpm_kws_process(&kws, pcm, HPM_KWS_HOP_LENGTH) != HPM_KWS_OK) {
            printf("Recognition failed\n");
            return;
        }
    }
    if (stat != status_success) {
        printf("Audio input failed (%d)\n", (int)stat);
        return;
    }
    if (hpm_kws_finish(&kws, &result) != HPM_KWS_OK) {
        printf("Recognition failed\n");
        return;
    }
    ticks = (uint32_t)mchtmr_get_count(HPM_MCHTMR) - start;
    if (result.cmd_id < 0) {
        printf("No command recognized\n");
    } else {
        printf("Recognized [%d]: %s\n", result.cmd_id, command_console_name(result.cmd_id));
    }
    printf("Capture and recognition: %lu ms\n",
           (unsigned long)((uint64_t)ticks * 1000U / clock_get_frequency(clock_mchtmr0)));
}

int main(void)
{
    hpm_stat_t stat;

    board_init();
    stat = audio_input_init();
    if (stat != status_success) {
        printf("Audio input initialization failed (%d)\n", (int)stat);
        return 1;
    }
    command_console_init();
    while (1) {
        command_console_wait_for_record(&kws);
        recognize();
    }
}
