/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_KERNEL_RESPONSE_H
#define HPM_AUDIO_KERNEL_RESPONSE_H

#include "constants.h"

#include <math.h>

/*
 * Control-rate response queries can share one phase across all sections at
 * the same sample rate and frequency. This is not an audio-loop state.
 */
typedef struct hpm_response_phase {
    double cos1, sin1, cos2, sin2;
} hpm_response_phase_t;

typedef enum hpm_response_kind {
    HPM_RESPONSE_SVF,
    HPM_RESPONSE_BIQUAD,
    HPM_RESPONSE_EXTENDED
} hpm_response_kind_t;

typedef struct hpm_response_coef {
    double b0, b1, b2, a1, a2;
    /* Preserve the originating kernel's magnitude and near-zero handling. */
    hpm_response_kind_t kind;
} hpm_response_coef_t;

static inline float hpm_response_magnitude(const hpm_response_coef_t *c, const hpm_response_phase_t *p)
{
    double nr = c->b0 + c->b1 * p->cos1 + c->b2 * p->cos2;
    double ni = c->b1 * p->sin1 + c->b2 * p->sin2;
    double dr = 1.0 + c->a1 * p->cos1 + c->a2 * p->cos2;
    double di = c->a1 * p->sin1 + c->a2 * p->sin2;
    if (c->kind == HPM_RESPONSE_EXTENDED) {
        return (float)(hypot(nr, ni) / hypot(dr, di));
    }
    if (c->kind == HPM_RESPONSE_SVF) {
        return (float)sqrt((nr * nr + ni * ni) / (dr * dr + di * di));
    }
    double denominator = sqrt(dr * dr + di * di);
    return denominator < 1e-20 ? 0.0f : (float)(sqrt(nr * nr + ni * ni) / denominator);
}

static inline hpm_response_phase_t hpm_response_phase(float sample_rate, float frequency)
{
    double w = 2.0 * HPM_AUDIO_PI * frequency / sample_rate;
    hpm_response_phase_t phase = { cos(w), sin(w), cos(2.0 * w), sin(2.0 * w) };
    return phase;
}

#endif
