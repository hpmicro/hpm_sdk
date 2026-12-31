/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "limr.h"
#include "dsp_internal.h"

#include "kernel/envelope.h"
#include "kernel/gain.h"

#include <math.h>

#define HPM_LIMR_MIN_THRESHOLD_DB (-60.0f)
#define HPM_LIMR_MAX_THRESHOLD_DB 0.0f
#define HPM_LIMR_MAX_ATTACK_MS    1000.0f
#define HPM_LIMR_MAX_RELEASE_MS   5000.0f
#define HPM_LIMR_MAX_WINDOW_MS    1000.0f

void hpm_limr_params_default(hpm_limr_params_t *p)
{
    p->enable = 1;
    p->smooth = 0;
    p->threshold_db = -12.0f;
    /* Zero attack and release apply the block gain immediately. */
    p->attack_ms = 0.0f;
    p->release_ms = 0.0f;
    p->rms_window_ms = 0.0f;
    p->reference = HPM_LIMR_REF_0DBFS;
}

static hpm_audio_status_t limr_validate(const hpm_limr_params_t *p, float sample_rate)
{
    if ((p == NULL) || !isfinite(sample_rate) || (sample_rate <= 0.0f)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (((p->enable != 0) && (p->enable != 1)) || ((p->smooth != 0) && (p->smooth != 1)) ||
        (p->smooth && (p->attack_ms != 0.0f || p->release_ms != 0.0f || p->rms_window_ms != 0.0f)) ||
        !dsp_in_range(p->threshold_db, HPM_LIMR_MIN_THRESHOLD_DB, HPM_LIMR_MAX_THRESHOLD_DB) || !dsp_in_range(p->attack_ms, 0.0f, HPM_LIMR_MAX_ATTACK_MS) ||
        !dsp_in_range(p->release_ms, 0.0f, HPM_LIMR_MAX_RELEASE_MS) || !dsp_in_range(p->rms_window_ms, 0.0f, HPM_LIMR_MAX_WINDOW_MS) ||
        ((p->reference != HPM_LIMR_REF_INPUT) && (p->reference != HPM_LIMR_REF_0DBFS))) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    return HPM_AUDIO_STATUS_OK;
}

static void limr_apply(hpm_limr_t *l, const hpm_limr_params_t *p)
{
    l->enable = p->enable;
    l->smooth = p->smooth;
    /* Scale the smoothing weight above 48 kHz to maintain the detector response time. */
    l->smooth_alpha = 1.0f - powf(1.0f - 6553.0f / HPM_AUDIO_Q15_SCALE, 48000.0f / fmaxf(l->sample_rate, 48000.0f));
    l->threshold_lin = hpm_db_to_linear(p->threshold_db);
    l->rms_coef = (p->rms_window_ms > 0.0f) ? hpm_one_pole_coef(p->rms_window_ms, l->sample_rate) : 0.0f;
    l->att_coef = hpm_one_pole_coef(p->attack_ms, l->sample_rate);
    l->rel_coef = hpm_one_pole_coef(p->release_ms, l->sample_rate);
    l->reference = p->reference;
}

hpm_audio_status_t hpm_limr_init(hpm_limr_t *l, const hpm_limr_params_t *p, float sample_rate)
{
    hpm_audio_status_t st;

    if (l == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    st = limr_validate(p, sample_rate);
    l->sample_rate = (isfinite(sample_rate) && (sample_rate > 0.0f)) ? sample_rate : 48000.0f;
    if (st != HPM_AUDIO_STATUS_OK) {
        hpm_limr_params_t safe;
        hpm_limr_params_default(&safe);
        safe.enable = 0;
        limr_apply(l, &safe);
        hpm_limr_reset(l);
        return st;
    }
    limr_apply(l, p);
    hpm_limr_reset(l);
    return HPM_AUDIO_STATUS_OK;
}

hpm_audio_status_t hpm_limr_set_params(hpm_limr_t *l, const hpm_limr_params_t *p)
{
    hpm_audio_status_t st;
    if (l == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    st = limr_validate(p, l->sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    {
        int changed = l->smooth != p->smooth || (!l->enable && p->enable);
        limr_apply(l, p);
        if (changed) {
            hpm_limr_reset(l);
        }
    }
    return HPM_AUDIO_STATUS_OK;
}

void hpm_limr_reset(hpm_limr_t *l)
{
    l->gain = 1.0f;
    l->rms_state = 0.0f;
    l->reference_energy = 0.0f;
}

static double limr_measure_power(hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n)
{
    double sum = 0.0;
    uint32_t i;
    uint16_t c;

    if ((ch_bufs == NULL) || (channels == 0u) || (n == 0u)) {
        return 0.0;
    }
    if (channels > HPM_MAX_CHANNELS) {
        channels = HPM_MAX_CHANNELS;
    }
    for (c = 0; c < channels; ++c) {
        for (i = 0; i < n; ++i) {
            float v = hpm_s2f(ch_bufs[c][i]);
            sum += (double)v * (double)v;
        }
    }
    return sum / ((double)channels * (double)n);
}

float hpm_limr_measure_rms(hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n)
{
    return (float)sqrt(limr_measure_power(ch_bufs, channels, n));
}

HPM_AUDIO_SAMPLE_INLINE void limr_apply_frame_gain(hpm_limr_t *l, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t i, float target)
{
    float coef = (target < l->gain) ? l->att_coef : l->rel_coef;
    hpm_coef_t g;
    l->gain = coef * (l->gain - target) + target;
    g = hpm_f2c(l->gain);
    for (uint16_t c = 0; c < channels; ++c) {
        ch_bufs[c][i] = hpm_mul_coef(ch_bufs[c][i], g);
    }
}

static void limr_process_block(hpm_limr_t *l, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n, float input_rms)
{
    float processed_rms = hpm_limr_measure_rms(ch_bufs, channels, n);
    float reference_rms = (l->reference == HPM_LIMR_REF_INPUT) ? input_rms : 1.0f;
    float ceiling_rms = reference_rms * l->threshold_lin;
    float target = 1.0f;

    l->rms_state = processed_rms * processed_rms;
    if ((processed_rms > ceiling_rms) && (processed_rms > 1e-9f)) {
        target = ceiling_rms / processed_rms;
    }
    for (uint32_t i = 0; i < n; ++i) {
        limr_apply_frame_gain(l, ch_bufs, channels, i, target);
    }
}

static void limr_process_exponential_window(hpm_limr_t *l, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n, float input_rms)
{
    float reference_rms = (l->reference == HPM_LIMR_REF_INPUT) ? input_rms : 1.0f;
    float ceiling_rms = reference_rms * l->threshold_lin;
    uint32_t i;
    uint16_t c;

    for (i = 0; i < n; ++i) {
        float ms = 0.0f;
        float rms;
        float target;

        for (c = 0; c < channels; ++c) {
            float v = hpm_s2f(ch_bufs[c][i]);
            ms += v * v;
        }
        ms /= (float)channels;
        l->rms_state = l->rms_coef * (l->rms_state - ms) + ms;
        if (l->rms_state < 0.0f) {
            l->rms_state = 0.0f;
            l->reference_energy = 0.0f;
        }
        rms = sqrtf(l->rms_state);
        target = ((rms > ceiling_rms) && (rms > 1e-9f)) ? (ceiling_rms / rms) : 1.0f;
        limr_apply_frame_gain(l, ch_bufs, channels, i, target);
    }
}

/*
 * Smooth both mean-square energies over each interval, then interpolate the gain per frame
 * across channels.
 */
static void limr_process_smooth(hpm_limr_t *l, hpm_sample_t *const *bufs, uint16_t channels, uint32_t n, float input_rms)
{
    uint32_t pos = 0;
    const uint32_t quantum = 64U;
    float reference = l->reference == HPM_LIMR_REF_INPUT ? input_rms : 1.0f;
    float ref_energy = reference * reference * l->threshold_lin * l->threshold_lin;

    while (pos < n) {
        hpm_sample_t *part[HPM_MAX_CHANNELS];
        uint32_t count = n - pos < quantum ? n - pos : quantum;
        float alpha = count == quantum ? l->smooth_alpha : 1.0f - powf(1.0f - l->smooth_alpha, (float)count / quantum);
        float energy, target, start = l->gain;
        uint32_t i;
        uint16_t c;

        for (c = 0; c < channels; ++c) {
            part[c] = bufs[c] + pos;
        }
        energy = limr_measure_power(part, channels, count);
        l->rms_state += alpha * (energy - l->rms_state);
        l->reference_energy += alpha * (ref_energy - l->reference_energy);
        target = l->rms_state > l->reference_energy && l->rms_state > 1e-20f ? sqrtf(l->reference_energy / l->rms_state) : 1.0f;
        for (i = 0; i < count; ++i) {
            hpm_coef_t gain = hpm_f2c(start + (target - start) * ((float)i / count));
            for (c = 0; c < channels; ++c) {
                part[c][i] = hpm_mul_coef(part[c][i], gain);
            }
        }
        l->gain = target;
        pos += count;
    }
}

void hpm_limr_process_with_input_rms(hpm_limr_t *l, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n, float input_rms)
{
    if ((l == NULL) || !l->enable || (channels == 0u) || (n == 0u)) {
        return;
    }
    if (channels > HPM_MAX_CHANNELS) {
        channels = HPM_MAX_CHANNELS;
    }
    if (!isfinite(input_rms) || (input_rms < 0.0f)) {
        input_rms = 0.0f;
    }
    if (l->smooth) {
        limr_process_smooth(l, ch_bufs, channels, n, input_rms);
    } else if (l->rms_coef == 0.0f) {
        limr_process_block(l, ch_bufs, channels, n, input_rms);
    } else {
        limr_process_exponential_window(l, ch_bufs, channels, n, input_rms);
    }
}

void hpm_limr_process(hpm_limr_t *l, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n)
{
    float input_rms = hpm_limr_measure_rms(ch_bufs, channels, n);
    hpm_limr_process_with_input_rms(l, ch_bufs, channels, n, input_rms);
}
