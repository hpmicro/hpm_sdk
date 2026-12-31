/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_DSP_COMMON_H
#define HPM_AUDIO_DSP_COMMON_H

/*
 * DSP modules operate on planar sample buffers. The pipeline converts interleaved PCM.
 */

#include "kernel/hpm_num.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef HPM_MAX_CHANNELS
#define HPM_MAX_CHANNELS 2
#endif

#if HPM_MAX_CHANNELS < 1 || HPM_MAX_CHANNELS > 2
#error "HPM_MAX_CHANNELS must be 1 (mono only) or 2 (stereo)"
#endif

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_DSP_COMMON_H */
