/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "te.h"
#include "dsp_internal.h"
#include "te_internal.h"

#include <math.h>

static hpm_audio_status_t te_validate(const hpm_te_params_t *p, float sample_rate)
{
    if ((p == NULL) || !isfinite(sample_rate) || (sample_rate < 1000.0f) || ((p->enable != 0) && (p->enable != 1)) ||
        ((p->low_mips != 0) && (p->low_mips != 1)) || !dsp_in_range(p->effect_db, 0.0f, 24.0f) || !dsp_in_range(p->corner_hz, 1.0f, 24000.0f) ||
        (p->enable && (p->corner_hz >= 0.5f * sample_rate)) || !dsp_in_range(p->q, 0.1f, 20.0f)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    return HPM_AUDIO_STATUS_OK;
}

void hpm_te_params_default(hpm_te_params_t *p)
{
    p->enable = 1;
    p->effect_db = 6.0f;
    p->corner_hz = 6000.0f;
    p->q = 0.7071f;
    p->low_mips = 0;
}

hpm_audio_status_t hpm_te_init(hpm_te_t *t, const hpm_te_params_t *p, float sample_rate, uint16_t channels)
{
    hpm_audio_status_t st;
    hpm_te_params_t safe;

    if (t == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (channels > HPM_MAX_CHANNELS) {
        channels = HPM_MAX_CHANNELS;
    }
    t->channels = channels;
    t->sample_rate = (isfinite(sample_rate) && (sample_rate >= 1000.0f)) ? sample_rate : 48000.0f;
    t->output_scale = 1.0f;
    t->enable = 0;
    hpm_te_reset(t);
    st = te_validate(p, sample_rate);
    if (st == HPM_AUDIO_STATUS_OK) {
        (void)hpm_te_set_params(t, p);
    } else {
        hpm_te_params_default(&safe);
        safe.enable = 0;
        (void)hpm_te_set_params(t, &safe);
    }
    hpm_te_reset(t);
    return st;
}

hpm_audio_status_t hpm_te_set_params(hpm_te_t *t, const hpm_te_params_t *p)
{
    hpm_audio_status_t st;
    float old_scale;
    int reset_history;

    if (t == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    st = te_validate(p, t->sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    reset_history = !t->enable && p->enable;
#if HPM_AUDIO_NUM == HPM_NUM_F32
    {
        /*
         * Trapezoidal state-variable realization of the same RBJ shelf.
         * Small pole distances are stored directly, without subtracting
         * rounded coefficients near 1 and -2. No per-sample double math.
         */
        double a = pow(10.0, p->effect_db / 40.0);
        double g = sqrt(a) * tan(HPM_AUDIO_PI * p->corner_hz / t->sample_rate);
        double k = 1.0 / p->q;
        hpm_svf_design(&t->svf, g, k);
        t->svf_m0 = (float)(a * a);
        t->svf_m1 = (float)((a - a * a) * k);
        t->svf_m2 = (float)(1.0 - a * a);
    }
#endif
    old_scale = t->output_scale;
    t->output_scale = 1.0f;
    if (p->enable && p->effect_db != 0.0f) {
#if HPM_AUDIO_NUM == HPM_NUM_Q31
        /*
         * Reserve feedback-state headroom even at small boosts. At 24 dB,
         * scaling also keeps b1 and the accumulator within their formats.
         * Restore only at the output, after the history has been updated.
         */
        t->output_scale = 4.0f;
#endif
        hpm_biquad_design_scaled(&t->shelf, HPM_BIQUAD_HIGHSHELF, t->sample_rate, p->corner_hz, p->q, p->effect_db, 1.0f / t->output_scale);
    } else {
        hpm_biquad_design_bypass(&t->shelf);
    }
    if (old_scale != t->output_scale) {
        uint16_t c;
#if HPM_AUDIO_NUM == HPM_NUM_Q31
        for (c = 0; c < HPM_MAX_CHANNELS; ++c) {
            int64_t *history[] = { &t->state[c].y1, &t->state[c].y2 };
            for (unsigned int i = 0; i < 2; ++i) {
                int64_t y = old_scale > t->output_scale ? *history[i] * 4 : hpm__rshift_round_i64(*history[i], 2);
                int64_t limit = HPM_BIQUAD_WIDE_LIMIT * 4;
                *history[i] = y > limit ? limit : y < -limit ? -limit : y;
            }
            t->state[c].error = t->state[c].previous_error = 0;
        }
#else
        hpm_coef_t ratio = hpm_f2c(old_scale / t->output_scale);
        for (c = 0; c < HPM_MAX_CHANNELS; ++c) {
            t->state[c].y1 = hpm_mul_coef(t->state[c].y1, ratio);
            t->state[c].y2 = hpm_mul_coef(t->state[c].y2, ratio);
        }
#endif
    }
    t->enable = p->enable;
    if (reset_history) {
        hpm_te_reset(t);
    }
    return HPM_AUDIO_STATUS_OK;
}

void hpm_te_reset(hpm_te_t *t)
{
    uint16_t c;
    for (c = 0; c < HPM_MAX_CHANNELS; ++c) {
#if HPM_AUDIO_NUM == HPM_NUM_Q31
        hpm_biquad_wide_state_reset(&t->state[c]);
#else
        hpm_biquad_state_reset(&t->state[c]);
        hpm_svf_reset(&t->svf_state[c]);
#endif
    }
}

#if HPM_AUDIO_NUM == HPM_NUM_Q31
void hpm_te_process_wide_channel(hpm_te_t *t, uint16_t ch, int64_t *work, uint32_t n)
{
    if (ch >= HPM_MAX_CHANNELS || !t->enable) {
        return;
    }
    hpm_biquad_block_wide_precision(&t->shelf, NULL, 27, &t->state[ch], work, n, 2);
    if (t->output_scale == 4.0f) {
        for (uint32_t i = 0; i < n; ++i) {
            work[i] *= 4;
        }
    }
}
#endif

void hpm_te_process_channel(hpm_te_t *t, uint16_t ch, hpm_sample_t *buf, uint32_t n)
{
    if (ch >= HPM_MAX_CHANNELS || !t->enable) {
        return;
    }
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    int64_t work[64];
    for (uint32_t off = 0; off < n;) {
        uint32_t count = n - off < 64 ? n - off : 64;
        for (uint32_t i = 0; i < count; ++i) {
            work[i] = (int64_t)buf[off + i] * 4;
        }
        hpm_te_process_wide_channel(t, ch, work, count);
        for (uint32_t i = 0; i < count; ++i) {
            buf[off + i] = hpm__sat_i32(hpm__rshift_round_i64(work[i], 2));
        }
        off += count;
    }
#else
    {
        uint32_t i;
        for (i = 0; i < n; ++i) {
            float x = buf[i], low, band;
            hpm_svf_tick(&t->svf, &t->svf_state[ch], x, &low, &band);
            buf[i] = t->svf_m0 * x + t->svf_m1 * band + t->svf_m2 * low;
        }
    }
    if (t->output_scale != 1.0f) {
        uint32_t i;
        hpm_coef_t scale = hpm_f2c(t->output_scale);
        for (i = 0; i < n; ++i) {
            buf[i] = hpm_mul_coef(buf[i], scale);
        }
    }
#endif
}

float hpm_te_magnitude(const hpm_te_t *t, float freq_hz)
{
#if HPM_AUDIO_NUM == HPM_NUM_F32
    if (!t->enable)
        return 1.0f;
#endif
    hpm_response_phase_t phase = hpm_response_phase(t->sample_rate, freq_hz);
    hpm_response_coef_t response = hpm_te_response(t);
    float magnitude = hpm_response_magnitude(&response, &phase);
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    return t->output_scale * magnitude;
#else
    return magnitude;
#endif
}
