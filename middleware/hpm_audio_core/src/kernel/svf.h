/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_KERNEL_SVF_H
#define HPM_AUDIO_KERNEL_SVF_H

/*
 * Float trapezoidal state-variable section with compensated integrators.
 * Used where direct-form pole/zero cancellation loses low-frequency accuracy.
 * Design runs at control rate; the sample loop uses float only.
 */
#include <math.h>
#include "response.h"

typedef struct hpm_svf_coef {
    float a2, a3, a1_minus_one, k;
} hpm_svf_coef_t;

typedef struct hpm_svf_state {
    float ic1, ic2, error1, error2;
} hpm_svf_state_t;

/*
 * g = tan(pi*cutoff/fs), k = 1/Q. Shelf realizations may scale g.
 * The module validates its physical parameters before calling this kernel.
 */
static inline void hpm_svf_design(hpm_svf_coef_t *c, double g, double k)
{
    double a1 = 1.0 / (1.0 + g * (g + k));
    c->a2 = (float)(g * a1);
    c->a3 = (float)(g * g * a1);
    c->a1_minus_one = (float)(-g * (g + k) * a1);
    c->k = (float)k;
}

static inline void hpm_svf_reset(hpm_svf_state_t *s)
{
    s->ic1 = s->ic2 = s->error1 = s->error2 = 0.0f;
}

/* Both outputs refer to this sample, before advancing the integrators. */
static inline void hpm_svf_tick(const hpm_svf_coef_t *c, hpm_svf_state_t *s, float input, float *low, float *band)
{
    float v3 = input - s->ic2;
    float delta1 = 2.0f * (c->a1_minus_one * s->ic1 + c->a2 * v3);
    float delta2 = 2.0f * (c->a2 * s->ic1 + c->a3 * v3);
    float step1 = delta1 - s->error1;
    float step2 = delta2 - s->error2;
    float next1 = s->ic1 + step1;
    float next2 = s->ic2 + step2;
    *band = s->ic1 + .5f * delta1;
    *low = s->ic2 + .5f * delta2;
    s->error1 = (next1 - s->ic1) - step1;
    s->error2 = (next2 - s->ic2) - step2;
    s->ic1 = next1;
    s->ic2 = next2;
}

/* Magnitude of m0*input + m1*band + m2*low with the stored coefficients. */
static inline hpm_response_coef_t hpm_svf_response(const hpm_svf_coef_t *c, double m0, double m1, double m2)
{
    /* Frequency response of the quantized SVF state-space system. */
    double a2 = c->a2, a3 = c->a3;
    double m11 = 1.0 + 2.0 * c->a1_minus_one;
    double m22 = 1.0 - 2.0 * a3;
    double trace = m11 + m22;
    double determinant = m11 * m22 + 4.0 * a2 * a2;
    double d = m0 + m1 * a2 + m2 * a3;
    double c1 = m1 * (1.0 + c->a1_minus_one) + m2 * a2;
    double c2 = -m1 * a2 + m2 * (1.0 - a3);
    double b1 = -d * trace + 2.0 * c1 * a2 + 2.0 * c2 * a3;
    double b2 = d * determinant + c1 * (-2.0 * m22 * a2 - 4.0 * a2 * a3) + c2 * (4.0 * a2 * a2 - 2.0 * m11 * a3);
    hpm_response_coef_t out = { d, b1, b2, -trace, determinant, HPM_RESPONSE_SVF };
    return out;
}

static inline float hpm_svf_magnitude(const hpm_svf_coef_t *c, double m0, double m1, double m2, float sample_rate, float freq_hz)
{
    hpm_response_phase_t phase = hpm_response_phase(sample_rate, freq_hz);
    hpm_response_coef_t response = hpm_svf_response(c, m0, m1, m2);
    return hpm_response_magnitude(&response, &phase);
}
#endif
