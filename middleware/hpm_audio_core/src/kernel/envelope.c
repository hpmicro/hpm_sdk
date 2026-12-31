/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "envelope.h"

#include <math.h>

float hpm_one_pole_coef(float time_ms, float sample_rate_hz)
{
    if (time_ms <= 0.0f || sample_rate_hz <= 0.0f) {
        return 0.0f; /* instantaneous */
    }
    /* Standard exp(-1 / (t * fs)) time-constant coefficient. */
    float t = time_ms * 0.001f;
    return expf(-1.0f / (t * sample_rate_hz));
}

#define one_pole_coef hpm_one_pole_coef

void hpm_env_init(hpm_env_t *e)
{
    e->env = 0.0f;
    e->att_coef = 0.0f;
    e->rel_coef = 0.0f;
    e->rms_state = 0.0f;
    e->rms_coef = 0.0f;
}

void hpm_env_set_times(hpm_env_t *e, float attack_ms, float release_ms, float sample_rate_hz)
{
    e->att_coef = one_pole_coef(attack_ms, sample_rate_hz);
    e->rel_coef = one_pole_coef(release_ms, sample_rate_hz);
}

void hpm_env_set_rms_window(hpm_env_t *e, float window_ms, float sample_rate_hz)
{
    e->rms_coef = one_pole_coef(window_ms, sample_rate_hz);
}

float hpm_env_rms(hpm_env_t *e, float x)
{
    float sq = x * x;
    e->rms_state = e->rms_coef * (e->rms_state - sq) + sq;
    if (e->rms_state < 0.0f) {
        e->rms_state = 0.0f;
    }
    e->env = sqrtf(e->rms_state);
    return e->env;
}
