/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "eqnb.h"
#include "dsp_internal.h"
#include "eqnb_internal.h"

#include <math.h>

#define HPM_EQ_MIN_FREQ_HZ 1.0f
#define HPM_EQ_MIN_GAIN_DB (-24.0f)
#define HPM_EQ_MAX_GAIN_DB 24.0f
#define HPM_EQ_MIN_Q       0.05f
#define HPM_EQ_MAX_Q       50.0f

static int eqnb_bool_ok(int value)
{
    return (value == 0) || (value == 1);
}

static hpm_audio_status_t eqnb_validate(const hpm_eqnb_params_t *p, float sample_rate)
{
    float max_freq;
    uint16_t i;

    if ((p == NULL) || !isfinite(sample_rate) || (sample_rate < 1000.0f)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (!eqnb_bool_ok(p->enable) || !eqnb_bool_ok(p->hpf_enable) || !eqnb_bool_ok(p->lpf_enable) || (p->nbands > HPM_EQ_MAX_BANDS)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }

    max_freq = 0.5f * sample_rate;
    for (i = 0; i < p->nbands; ++i) {
        if (!dsp_in_range(p->bands[i].freq_hz, HPM_EQ_MIN_FREQ_HZ, max_freq) || (p->bands[i].freq_hz >= max_freq) ||
            !dsp_in_range(p->bands[i].gain_db, HPM_EQ_MIN_GAIN_DB, HPM_EQ_MAX_GAIN_DB) || !dsp_in_range(p->bands[i].q, HPM_EQ_MIN_Q, HPM_EQ_MAX_Q)) {
            return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
        }
    }
    if (!dsp_in_range(p->hpf_hz, HPM_EQ_MIN_FREQ_HZ, 24000.0f) || !dsp_in_range(p->lpf_hz, HPM_EQ_MIN_FREQ_HZ, 24000.0f) ||
        (p->hpf_enable && (p->hpf_hz >= max_freq)) || (p->lpf_enable && (p->lpf_hz >= max_freq)) ||
        (p->hpf_enable && p->lpf_enable && (p->hpf_hz >= p->lpf_hz))) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    return HPM_AUDIO_STATUS_OK;
}

void hpm_eqnb_params_default(hpm_eqnb_params_t *p)
{
    uint16_t i;
    p->enable = 1;
    p->nbands = 0;
    for (i = 0; i < HPM_EQ_MAX_BANDS; ++i) {
        p->bands[i].freq_hz = 1000.0f;
        p->bands[i].gain_db = 0.0f;
        p->bands[i].q = 1.0f;
    }
    p->hpf_enable = 0;
    p->hpf_hz = 30.0f;
    p->lpf_enable = 0;
    p->lpf_hz = 18000.0f;
}

static void build_section(hpm_eqnb_t *eq, uint16_t index, hpm_biquad_kind_t kind, float frequency, float q, float gain)
{
#if HPM_AUDIO_NUM == HPM_NUM_F32
    double g = tan(HPM_AUDIO_PI * frequency / eq->sample_rate);
    double A = pow(10.0, gain / 40.0);
    double k = kind == HPM_BIQUAD_PEAKING ? 1.0 / (q * A) : 1.0 / q;
    hpm_biquad_design(&eq->coefs[index], kind, eq->sample_rate, frequency, q, gain);
#endif
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    eq->extended[index] = hpm_biquad_design_q54(&eq->coefs[index], eq->coef_fraction[index], kind, eq->sample_rate, frequency, q, gain);
#else
    hpm_svf_design(&eq->svf[index], g, k);
    eq->mix[index][0] = kind == HPM_BIQUAD_LOWPASS ? 0 : 1;
    eq->mix[index][1] = kind == HPM_BIQUAD_PEAKING ? (float)(k * (A * A - 1)) : kind == HPM_BIQUAD_HIGHPASS ? (float)-k : 0;
    eq->mix[index][2] = kind == HPM_BIQUAD_LOWPASS ? 1 : kind == HPM_BIQUAD_HIGHPASS ? -1 : 0;
#endif
}

static void build_coefs(hpm_eqnb_t *eq, const hpm_eqnb_params_t *p)
{
    uint16_t n = p->nbands;
    uint16_t s = 0;
    uint16_t i;
    if (p->hpf_enable) {
        build_section(eq, s++, HPM_BIQUAD_HIGHPASS, p->hpf_hz, 0.7071f, 0.0f);
    }
    for (i = 0; i < n; ++i) {
        build_section(eq, s++, HPM_BIQUAD_PEAKING, p->bands[i].freq_hz, p->bands[i].q, p->bands[i].gain_db);
    }
    if (p->lpf_enable) {
        build_section(eq, s++, HPM_BIQUAD_LOWPASS, p->lpf_hz, 0.7071f, 0.0f);
    }
    eq->nsections = s;
    eq->hpf_on = p->hpf_enable != 0;
    eq->lpf_on = p->lpf_enable != 0;
    eq->enable = p->enable;
}

hpm_audio_status_t hpm_eqnb_init(hpm_eqnb_t *eq, const hpm_eqnb_params_t *p, float sample_rate, uint16_t channels)
{
    hpm_audio_status_t st;
    hpm_eqnb_params_t safe;

    if (eq == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (channels > HPM_MAX_CHANNELS) {
        channels = HPM_MAX_CHANNELS;
    }
    eq->channels = channels;
    eq->sample_rate = (isfinite(sample_rate) && (sample_rate >= 1000.0f)) ? sample_rate : 48000.0f;
    st = eqnb_validate(p, sample_rate);
    if (st == HPM_AUDIO_STATUS_OK) {
        build_coefs(eq, p);
    } else {
        hpm_eqnb_params_default(&safe);
        safe.enable = 0;
        build_coefs(eq, &safe);
    }
    hpm_eqnb_reset(eq);
    return st;
}

hpm_audio_status_t hpm_eqnb_set_params(hpm_eqnb_t *eq, const hpm_eqnb_params_t *p)
{
    hpm_audio_status_t st;

    if (eq == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    st = eqnb_validate(p, eq->sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    /* Preserve continuous updates, but never reuse a retired topology. */
    {
        int reset_history = (!eq->enable && p->enable) || eq->nsections != p->nbands + !!p->hpf_enable + !!p->lpf_enable || eq->hpf_on != !!p->hpf_enable ||
                            eq->lpf_on != !!p->lpf_enable;
        build_coefs(eq, p);
        if (reset_history) {
            hpm_eqnb_reset(eq);
        }
    }
    return HPM_AUDIO_STATUS_OK;
}

void hpm_eqnb_reset(hpm_eqnb_t *eq)
{
    uint16_t c, s;
    for (c = 0; c < HPM_MAX_CHANNELS; ++c) {
        for (s = 0; s < HPM_EQ_MAX_SECTIONS; ++s) {
#if HPM_AUDIO_NUM == HPM_NUM_Q31
            hpm_biquad_wide_state_reset(&eq->states[c][s]);
#else
            hpm_biquad_state_reset(&eq->states[c][s]);
            hpm_svf_reset(&eq->svf_state[c][s]);
#endif
        }
    }
}

#if HPM_AUDIO_NUM == HPM_NUM_Q31
void hpm_eqnb_process_wide_channel(hpm_eqnb_t *eq, uint16_t ch, int64_t *work, uint32_t count)
{
    if (!eq || !eq->enable || ch >= HPM_MAX_CHANNELS) {
        return;
    }
    for (uint16_t section = 0; section < eq->nsections; ++section) {
        hpm_biquad_block_wide_precision(&eq->coefs[section], eq->extended[section] ? eq->coef_fraction[section] : NULL, eq->extended[section] ? 54 : 27,
                                        &eq->states[ch][section], work, count, 2);
    }
}

void hpm_eqnb_process_pair_channel(hpm_eqnb_t *first, hpm_eqnb_t *second, uint16_t ch, hpm_sample_t *buf, uint32_t n)
{
    if (ch >= HPM_MAX_CHANNELS) {
        return;
    }
    /* Q33 spans both cascades; chunking retains the existing stack bound. */
    int64_t work[64];
    for (uint32_t off = 0; off < n;) {
        uint32_t count = n - off < 64 ? n - off : 64;
        for (uint32_t i = 0; i < count; ++i) {
            work[i] = (int64_t)buf[off + i] * 4;
        }
        hpm_eqnb_process_wide_channel(first, ch, work, count);
        hpm_eqnb_process_wide_channel(second, ch, work, count);
        for (uint32_t i = 0; i < count; ++i) {
            buf[off + i] = hpm__sat_i32(hpm__rshift_round_i64(work[i], 2));
        }
        off += count;
    }
}
#endif

void hpm_eqnb_process_channel(hpm_eqnb_t *eq, uint16_t ch, hpm_sample_t *buf, uint32_t n)
{
    if (ch >= HPM_MAX_CHANNELS || !eq->enable || !eq->nsections) {
        return;
    }
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    hpm_eqnb_process_pair_channel(eq, NULL, ch, buf, n);
#else
    for (uint16_t section = 0; section < eq->nsections; ++section) {
        for (uint32_t i = 0; i < n; ++i) {
            float x = buf[i], low, band;
            hpm_svf_tick(&eq->svf[section], &eq->svf_state[ch][section], x, &low, &band);
            buf[i] = eq->mix[section][0] * x + eq->mix[section][1] * band + eq->mix[section][2] * low;
        }
    }
#endif
}

float hpm_eqnb_magnitude(const hpm_eqnb_t *eq, float freq_hz)
{
    hpm_response_phase_t phase = hpm_response_phase(eq->sample_rate, freq_hz);
    float mag = 1.0f;
    uint16_t s;
    for (s = 0; s < eq->nsections; ++s) {
        hpm_response_coef_t response = hpm_eqnb_response_section(eq, s);
        mag *= hpm_response_magnitude(&response, &phase);
    }
    return mag;
}
