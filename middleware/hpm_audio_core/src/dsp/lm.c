/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "limp_internal.h"
#include "lm.h"
#include "dsp_internal.h"

#include "kernel/gain.h"

#include <math.h>

#define HPM_LM_MAX_GAIN_DB        6.0f
#define HPM_LM_MAX_ATTENUATION_DB 6.0f

#define HPM_LM_MIN_CUTOFF_HZ 20.0f
#define HPM_LM_MAX_CUTOFF_HZ 1100.0f

/* The preset drive is added to compressor_gain_db before limiting. */
static float effect_drive_db(hpm_lm_effect_t effect)
{
    switch (effect) {
    case HPM_LM_GENTLE:
        return 3.0f;
    case HPM_LM_MEDIUM:
        return 7.5f;
    case HPM_LM_EXTREME:
        return 12.0f;
    default:
        return 7.5f;
    }
}

static float effect_release_ms(hpm_lm_effect_t effect)
{
    switch (effect) {
    case HPM_LM_GENTLE:
        return 180.0f;
    case HPM_LM_MEDIUM:
        return 90.0f;
    case HPM_LM_EXTREME:
        return 45.0f;
    default:
        return 90.0f;
    }
}

void hpm_lm_params_default(hpm_lm_params_t *p)
{
    p->enable = 1;
    p->effect = HPM_LM_MEDIUM;

    p->compressor_gain_db = 6.0f;
    p->attenuation_db = 0.0f;
    p->speaker_hpf_enable = 0;
    p->speaker_cutoff_hz = 250.0f;
}

static hpm_audio_status_t lm_validate(const hpm_lm_params_t *p, float sample_rate)
{
    if ((p == NULL) || !isfinite(sample_rate) || (sample_rate <= 0.0f)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (((p->enable != 0) && (p->enable != 1)) || (p->effect < HPM_LM_GENTLE) || (p->effect > HPM_LM_EXTREME) ||
        !dsp_in_range(p->compressor_gain_db, 0.0f, HPM_LM_MAX_GAIN_DB) || !dsp_in_range(p->attenuation_db, 0.0f, HPM_LM_MAX_ATTENUATION_DB) ||
        ((p->speaker_hpf_enable != 0) && (p->speaker_hpf_enable != 1)) || !dsp_in_range(p->speaker_cutoff_hz, HPM_LM_MIN_CUTOFF_HZ, HPM_LM_MAX_CUTOFF_HZ) ||
        (p->speaker_hpf_enable && p->speaker_cutoff_hz >= 0.5f * sample_rate)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    return HPM_AUDIO_STATUS_OK;
}

static void lm_limiter_params(const hpm_lm_t *m, hpm_lm_effect_t effect, hpm_limp_params_t *lp)
{
    float max_lookahead_ms = 1000.0f * (float)HPM_LIMP_LOOKAHEAD_MAX / m->sample_rate;

    hpm_limp_params_default(lp);
    lp->enable = 1;
    lp->threshold_db = -0.5f;
    lp->attack_ms = 0.0f;
    lp->release_ms = effect_release_ms(effect);
    /*
     * One rectified period at 20 Hz: avoid recovering between bass peaks.
     * This adds at most 25 ms before release, not to the audio latency.
     */
    lp->hold_ms = 25.0f;
    lp->lookahead_ms = (max_lookahead_ms < 1.0f) ? max_lookahead_ms : 1.0f;
    lp->true_peak = 0;
    lp->alr = 0;
}

static void lm_apply(hpm_lm_t *m, const hpm_lm_params_t *p)
{
    hpm_limp_params_t lp;

    m->enable = p->enable;

    m->makeup = hpm_db_to_linear(effect_drive_db(p->effect) + p->compressor_gain_db);
    m->out_atten = hpm_db_to_linear(-p->attenuation_db);
    m->hpf_on = p->speaker_hpf_enable;
    if (p->speaker_hpf_enable) {
        hpm_biquad_design(&m->hpf, HPM_BIQUAD_HIGHPASS, m->sample_rate, p->speaker_cutoff_hz, 0.7071f, 0.0f);
    } else {
        hpm_biquad_design_bypass(&m->hpf);
    }
    if (p->speaker_hpf_enable) {
        double g = tan(HPM_AUDIO_PI * p->speaker_cutoff_hz / m->sample_rate);
        double k = 1.0 / (double)0.7071f;
#if HPM_AUDIO_NUM == HPM_NUM_Q31
        double d = 1 + k * g + g * g;
        double values[5] = { 1 / d, -2 / d, 1 / d, 2 * (g * g - 1) / d, (1 - k * g + g * g) / d };
        hpm_coef_t base[5] = { m->hpf.b0, m->hpf.b1, m->hpf.b2, m->hpf.a1, m->hpf.a2 };
        unsigned int i;
        m->hpf_extended = p->speaker_cutoff_hz < .01f * m->sample_rate;
        for (i = 0; i < 5; ++i) {
            m->hpf_fraction[i] = m->hpf_extended ? hpm_biquad_q46_residual(values[i], base[i]) : 0;
        }
#else
        hpm_svf_design(&m->hpf_svf, g, k);
#endif
    }
    lm_limiter_params(m, p->effect, &lp);
    (void)hpm_limp_set_params(&m->limiter, &lp);
}

hpm_audio_status_t hpm_lm_init(hpm_lm_t *m, const hpm_lm_params_t *p, float sample_rate, uint16_t channels)
{
    hpm_audio_status_t st;
    hpm_limp_params_t lp;

    if (m == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    st = lm_validate(p, sample_rate);
    m->sample_rate = (isfinite(sample_rate) && (sample_rate > 0.0f)) ? sample_rate : 48000.0f;
    m->channels = (channels > HPM_MAX_CHANNELS) ? HPM_MAX_CHANNELS : channels;

    /* Establish a valid limiter before lm_apply() updates its character. */
    lm_limiter_params(m, HPM_LM_MEDIUM, &lp);
    (void)hpm_limp_init(&m->limiter, &lp, m->sample_rate);

    if (st != HPM_AUDIO_STATUS_OK) {
        hpm_lm_params_t safe;
        hpm_lm_params_default(&safe);
        safe.enable = 0;
        lm_apply(m, &safe);
        hpm_lm_reset(m);
        return st;
    }
    lm_apply(m, p);
    hpm_lm_reset(m);
    return HPM_AUDIO_STATUS_OK;
}

static void lm_reset_hpf(hpm_lm_t *m)
{
    uint16_t c;
    for (c = 0; c < HPM_MAX_CHANNELS; ++c) {
        hpm_biquad_state_reset(&m->hpf_state[c]);
#if HPM_AUDIO_NUM == HPM_NUM_Q31
        m->hpf_error[c][0] = m->hpf_error[c][1] = 0;
        hpm_biquad_wide_state_reset(&m->hpf_wide[c]);
#else
        hpm_svf_reset(&m->hpf_svf_state[c]);
#endif
    }
}

hpm_audio_status_t hpm_lm_set_params(hpm_lm_t *m, const hpm_lm_params_t *p)
{
    hpm_audio_status_t st;
    if (m == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    st = lm_validate(p, m->sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    {
        int reenable = !m->enable && p->enable;
        int reenable_hpf = !m->hpf_on && p->speaker_hpf_enable;
        lm_apply(m, p);
        if (reenable) {
            hpm_lm_reset(m);
        } else if (reenable_hpf) {
            lm_reset_hpf(m);
        }
    }
    return HPM_AUDIO_STATUS_OK;
}

void hpm_lm_reset(hpm_lm_t *m)
{
    lm_reset_hpf(m);
    hpm_limp_reset(&m->limiter);
}

void hpm_lm_process(hpm_lm_t *m, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n)
{
    uint16_t c;
    uint32_t i;

    if ((m == NULL) || !m->enable || (channels == 0u) || (n == 0u)) {
        return;
    }
    if (channels > HPM_MAX_CHANNELS) {
        channels = HPM_MAX_CHANNELS;
    }
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    if (m->hpf_on) {
        for (uint32_t pos = 0; pos < n;) {
            uint32_t count = n - pos < 128 ? n - pos : 128;
            int64_t wide[128];
            float filtered[HPM_MAX_CHANNELS][128];
            const float *input[HPM_MAX_CHANNELS];
            hpm_sample_t *output[HPM_MAX_CHANNELS];
            for (c = 0; c < channels; ++c) {
                for (i = 0; i < count; ++i) {
                    wide[i] = ch_bufs[c][pos + i];
                }
                (void)hpm_biquad_block_wide(&m->hpf, m->hpf_extended ? m->hpf_fraction : NULL, m->hpf_extended ? 46 : 27, &m->hpf_wide[c], wide, count);
                for (i = 0; i < count; ++i) {
                    filtered[c][i] = (float)wide[i] / HPM_AUDIO_Q31_SCALE;
                }
                input[c] = filtered[c];
                output[c] = ch_bufs[c] + pos;
            }
            hpm_limp_process_float_input(&m->limiter, output, input, channels, count, m->makeup);
            pos += count;
        }
    } else
#else
    if (m->hpf_on) {
        for (c = 0; c < channels; ++c) {
            for (i = 0; i < n; ++i) {
                float low, band, x = ch_bufs[c][i];
                hpm_svf_tick(&m->hpf_svf, &m->hpf_svf_state[c], x, &low, &band);
                ch_bufs[c][i] = x - m->hpf_svf.k * band - low;
            }
        }
    }
#endif
    {
        /* Gain and delay storage preserve headroom until final limiting. */
        hpm_limp_process_with_pre_gain(&m->limiter, ch_bufs, channels, n, m->makeup);
    }

    if (m->out_atten < 0.999999f) {
        hpm_coef_t atten_c = hpm_f2c(m->out_atten);
        for (c = 0; c < channels; ++c) {
            for (i = 0; i < n; ++i) {
                ch_bufs[c][i] = hpm_mul_coef(ch_bufs[c][i], atten_c);
            }
        }
    }
}
