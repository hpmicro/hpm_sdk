/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_DSP_INTERNAL_H
#define HPM_AUDIO_DSP_INTERNAL_H

#include "kernel/hpm_num.h"

#include <math.h>

/* First float outside the uint32_t range. */
#define DSP_UINT32_LIMIT_F 0x1p32f

static inline int dsp_in_range(float value, float min_value, float max_value)
{
    return isfinite(value) && (value >= min_value) && (value <= max_value);
}

/* Preserve increments below one state LSB during long integration times. */
HPM_AUDIO_SAMPLE_INLINE float dsp_smooth_compensated(float value, float target, float weight, float *error)
{
    float increment = weight * (target - value) - *error;
    float next = value + increment;

    *error = (next - value) - increment;
    return next;
}

#endif /* HPM_AUDIO_DSP_INTERNAL_H */
