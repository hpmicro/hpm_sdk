/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "gain.h"

#include <math.h>

float hpm_db_to_linear(float gain_db)
{
    return powf(10.0f, gain_db / 20.0f);
}

float hpm_linear_to_db(float linear)
{
    if (linear < 1e-9f) {
        linear = 1e-9f;
    }
    return 20.0f * log10f(linear);
}

void hpm_gain_init(hpm_gain_t *g, float initial_linear)
{
    g->error = 0;
    g->current = initial_linear;
    g->target = initial_linear;
    g->step = 1.0f; /* effectively immediate until a time is set */
}

void hpm_gain_set_time(hpm_gain_t *g, float time_ms, float sample_rate_hz)
{
    if (!isfinite(time_ms) || !isfinite(sample_rate_hz) || time_ms <= 0.0f || sample_rate_hz <= 0.0f) {
        g->step = 1.0f;
        return;
    }
    float samples = (time_ms * 0.001f) * sample_rate_hz;
    if (samples < 1.0f) {
        samples = 1.0f;
    }
    /* Full-scale (0..1) traversal in `samples` steps. */
    g->step = 1.0f / samples;
}

void hpm_gain_set_target_linear(hpm_gain_t *g, float linear)
{
    if (g->current == g->target) {
        g->error = 0;
    }
    g->target = linear;
}

void hpm_gain_set_target_db(hpm_gain_t *g, float gain_db)
{
    hpm_gain_set_target_linear(g, hpm_db_to_linear(gain_db));
}

void hpm_gain_set_now_linear(hpm_gain_t *g, float linear)
{
    g->error = 0;
    g->current = linear;
    g->target = linear;
}

void hpm_gain_block(hpm_gain_t *g, hpm_sample_t *buf, uint32_t n)
{
    uint32_t i;
    if (n == 0U) {
        return;
    }
    if (g->current == g->target) {
        hpm_coef_t coefficient = hpm_f2c(g->current);
        g->error = 0.0f;
        for (i = 0; i < n; ++i) {
            buf[i] = hpm_mul_coef(buf[i], coefficient);
        }
        return;
    }
    if (!isfinite(g->current) || !isfinite(g->target) || !isfinite(g->step) || !isfinite(g->error) || g->step < 0.0f) {
        for (i = 0; i < n; ++i) {
            buf[i] = hpm_gain_tick(g, buf[i]);
        }
        return;
    }
    if (g->current < g->target) {
        for (i = 0; i < n; ++i) {
            float increment = g->step - g->error;
            float next = g->current + increment;
            g->error = (next - g->current) - increment;
            g->current = next;
            if (next >= g->target) {
                g->current = g->target;
                g->error = 0;
                break;
            }
            buf[i] = hpm_mul_coef(buf[i], hpm_f2c(g->current));
        }
    } else {
        for (i = 0; i < n; ++i) {
            float increment = -g->step - g->error;
            float next = g->current + increment;
            g->error = (next - g->current) - increment;
            g->current = next;
            if (next <= g->target) {
                g->current = g->target;
                g->error = 0;
                break;
            }
            buf[i] = hpm_mul_coef(buf[i], hpm_f2c(g->current));
        }
    }
    if (i < n) {
        hpm_coef_t coefficient = hpm_f2c(g->current);
        for (; i < n; ++i) {
            buf[i] = hpm_mul_coef(buf[i], coefficient);
        }
    }
}
