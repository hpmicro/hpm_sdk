/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_KERNEL_ENVELOPE_H
#define HPM_AUDIO_KERNEL_ENVELOPE_H

/*
 * Envelope followers for dynamics processors (peak and RMS).
 *
 * The detector runs in float. Dynamics side-chains need attack/release
 * coefficients near 1.0, which can degenerate in fixed point, so
 * the control computation stays in float while the resulting gain is applied
 * to the audio in the selected backend (see gain.h). Inputs are normalized
 * float magnitudes obtained via hpm_s2f.
 */

#include "hpm_num.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hpm_env {
    float env;       /* current envelope value (linear) */
    float att_coef;  /* one-pole attack coefficient */
    float rel_coef;  /* one-pole release coefficient */
    float rms_state; /* mean-square accumulator for RMS mode */
    float rms_coef;  /* averaging coefficient for RMS mode */
} hpm_env_t;

/* One-pole time-constant coefficient exp(-1/(t*fs)); 0 for instantaneous. */
float hpm_one_pole_coef(float time_ms, float sample_rate_hz);

void hpm_env_init(hpm_env_t *e);

void hpm_env_set_times(hpm_env_t *e, float attack_ms, float release_ms, float sample_rate_hz);

/* Set RMS averaging window in ms (used by hpm_env_rms). */
void hpm_env_set_rms_window(hpm_env_t *e, float window_ms, float sample_rate_hz);

/* Advance the envelope from a nonnegative peak and attack/release decay coefficients. */
HPM_AUDIO_SAMPLE_INLINE float hpm_env_peak_step(float env, float peak, float att_coef, float rel_coef)
{
    float coef = (peak > env) ? att_coef : rel_coef;
    return coef * (env - peak) + peak;
}

/* Peak follower on a normalized float sample; returns the envelope. */
static inline float hpm_env_peak(hpm_env_t *e, float x)
{
    float mag = x < 0.0f ? -x : x;
    e->env = hpm_env_peak_step(e->env, mag, e->att_coef, e->rel_coef);
    return e->env;
}

/* RMS follower on a normalized float sample; returns the RMS envelope. */
float hpm_env_rms(hpm_env_t *e, float x);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_KERNEL_ENVELOPE_H */
