/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef AUDIO_INPUT_H
#define AUDIO_INPUT_H

#include "hpm_common.h"
#include "hpm_kws.h"

#define AUDIO_INPUT_BLOCKS (2 * HPM_KWS_SAMPLE_RATE / HPM_KWS_HOP_LENGTH)

hpm_stat_t audio_input_init(void);
hpm_stat_t audio_input_begin(void);
hpm_stat_t audio_input_read(int16_t pcm[HPM_KWS_HOP_LENGTH]);

#endif /* AUDIO_INPUT_H */
