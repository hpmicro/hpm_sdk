/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */
/* Math utilities: sigmoid, tanh, relu, softmax for portable C inference. */
#ifndef HPM_KWS_MATH_H
#define HPM_KWS_MATH_H

#include <math.h>

#ifdef HPM_KWS_USE_HW_ACT

float hpm_kws_sigmoidf(float x);
float hpm_kws_tanhf(float x);
#else
static inline float hpm_kws_sigmoidf(float x)
{
    if (x >= 0.0f) {
        float ez = expf(-x);
        return 1.0f / (1.0f + ez);
    } else {
        float ez = expf(x);
        return ez / (1.0f + ez);
    }
}

static inline float hpm_kws_tanhf(float x)
{
    return tanhf(x);
}
#endif /* HPM_KWS_USE_HW_ACT */

static inline float hpm_kws_reluf(float x)
{
    return x > 0.0f ? x : 0.0f;
}

static inline float hpm_kws_maxf(float a, float b)
{
    return a > b ? a : b;
}

static inline float hpm_kws_minf(float a, float b)
{
    return a < b ? a : b;
}

static inline float hpm_kws_absf(float x)
{
    return x >= 0.0f ? x : -x;
}

#endif /* HPM_KWS_MATH_H */
