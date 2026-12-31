/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_KERNEL_GAIN_H
#define HPM_AUDIO_KERNEL_GAIN_H

/*
 * Smoothly ramped scalar gain applied in the working sample format.
 *
 * The target gain is set in linear or dB units; the applied gain approaches it
 * with a fixed-slope linear ramp per sample to avoid zipper noise. The ramp
 * math runs in float (control rate) while the multiply of the audio sample runs
 * in the selected backend, so quantization is exercised on the audio path.
 */

#include "hpm_num.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hpm_gain {
    float current; /* current linear gain */
    float target;  /* target linear gain */
    float step;    /* per-sample increment magnitude toward target */
    float error;   /* compensated accumulation residual */
} hpm_gain_t;

void hpm_gain_init(hpm_gain_t *g, float initial_linear);

/*
 * Configure the time for a 0..1 linear-gain traversal at the given sample
 * rate. Other gain distances take proportionally longer or shorter.
 * Nonpositive or nonfinite time/rate uses a unit step (immediate for 0..1).
 */
void hpm_gain_set_time(hpm_gain_t *g, float time_ms, float sample_rate_hz);

void hpm_gain_set_target_linear(hpm_gain_t *g, float linear);
void hpm_gain_set_target_db(hpm_gain_t *g, float gain_db);

/* Apply the target gain immediately. */
void hpm_gain_set_now_linear(hpm_gain_t *g, float linear);

static inline float hpm_gain_step_value(hpm_gain_t *g)
{
    if (g->current < g->target || g->current > g->target) {
        int rising = g->current < g->target;
        float increment = (rising ? g->step : -g->step) - g->error;
        float next = g->current + increment;
        g->error = (next - g->current) - increment;
        g->current = next;
        if ((rising && next >= g->target) || (!rising && next <= g->target)) {
            g->current = g->target;
            g->error = 0;
        }
    } else {
        g->error = 0;
    }
    return g->current;
}

static inline hpm_sample_t hpm_gain_tick(hpm_gain_t *g, hpm_sample_t x)
{
    float lin = hpm_gain_step_value(g);
    return hpm_mul_coef(x, hpm_f2c(lin));
}

void hpm_gain_block(hpm_gain_t *g, hpm_sample_t *buf, uint32_t n);

/* Utility conversions. */
float hpm_db_to_linear(float gain_db);
float hpm_linear_to_db(float linear);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_KERNEL_GAIN_H */
