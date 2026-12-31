/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "hdrm.h"
#include "dsp_internal.h"

#include "kernel/gain.h"

#include <math.h>

void hpm_hdrm_params_default(hpm_hdrm_params_t *p)
{
    p->enable = 0;
    p->offset_db = 0.0f;
    p->max_pre_atten_db = 0.0f; /* unlimited: cover the measured max boost */
    p->target_lufs = 0.0f;      /* 0 = disabled */
    p->ceiling_dbtp = -1.0f;
    p->adaptive_release = 1;
    p->peak_predict = 1;
}

void hpm_hdrm_init(hpm_hdrm_t *h, const hpm_hdrm_params_t *p)
{
    h->pre_gain = 1.0f;
    h->target_pre_gain = 1.0f;
    h->peak_env = 0.0f;
    h->release_coef = 0.9995f;
    h->release_error = 0.0f;
    hpm_hdrm_set_sample_rate(h, 48000.0f);
    h->freq_peak_db = 0.0f;
    hpm_hdrm_set_params(h, p);
}

void hpm_hdrm_set_sample_rate(hpm_hdrm_t *h, float sample_rate)
{
    float ratio;

    if (!isfinite(sample_rate) || sample_rate <= 0.0f) {
        return;
    }
    /*
     * Preserve the previous 256-frame / 48 kHz recovery speed, while making
     * elapsed audio time independent of block size and channel count.
     */
    ratio = 48000.0f / sample_rate;
    h->release_step = -expm1f(logf(h->release_coef) * ratio / 256.0f);
    h->slow_release_step = -expm1f(logf(0.9999f) * ratio / 256.0f);
    h->peak_decay = expf(logf(0.9999f) * ratio);
}

void hpm_hdrm_set_params(hpm_hdrm_t *h, const hpm_hdrm_params_t *p)
{
    h->enable = p->enable;
    h->offset_db = p->offset_db;
    h->max_pre_atten_db = p->max_pre_atten_db;
    h->target_lufs = p->target_lufs;
    h->ceiling_dbtp = p->ceiling_dbtp;
    h->adaptive_release = p->adaptive_release;
    h->peak_predict = p->peak_predict;
    if (!h->enable) {
        h->pre_gain = 1.0f;
        h->target_pre_gain = 1.0f;
        h->release_error = 0.0f;
    }
}

void hpm_hdrm_reset(hpm_hdrm_t *h)
{
    h->peak_env = 0.0f;
    h->freq_peak_db = 0.0f;
}

void hpm_hdrm_set_max_boost_db(hpm_hdrm_t *h, float max_boost_db)
{
    float pre_db;
    if (!h->enable) {
        h->pre_gain = 1.0f;
        h->target_pre_gain = 1.0f;
        h->release_error = 0.0f;
        return;
    }
    if (max_boost_db < 0.0f) {
        max_boost_db = 0.0f;
    }

    /* If peak prediction is enabled, use the tracked frequency peak */
    if (h->peak_predict && h->freq_peak_db > max_boost_db) {
        max_boost_db = h->freq_peak_db;
    }

    /*
     * Cap pre-attenuation: max_pre_atten_db > 0 limits the headroom depth.
     * 0 means unlimited (use actual max_boost directly).
     */
    if (h->max_pre_atten_db > 0.0f && max_boost_db > h->max_pre_atten_db) {
        max_boost_db = h->max_pre_atten_db;
    }

    pre_db = -(max_boost_db - h->offset_db);
    if (pre_db > 0.0f) {
        pre_db = 0.0f; /* never boost */
    }

    float target_gain = hpm_db_to_linear(pre_db);
    h->target_pre_gain = target_gain;
    if (!h->adaptive_release) {
        h->pre_gain = target_gain;
        h->release_error = 0.0f;
    } else if (target_gain < h->pre_gain) {
        h->pre_gain = target_gain;
        h->release_error = 0.0f;
    }
}

float hpm_hdrm_gain_db(const hpm_hdrm_t *h)
{
    return hpm_linear_to_db(h->pre_gain);
}

void hpm_hdrm_process(hpm_hdrm_t *h, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n)
{
    hpm_coef_t g;
    uint16_t c;
    uint32_t i;

    if (!h->enable) {
        return;
    }

    if (h->pre_gain == 1.0f && h->target_pre_gain == 1.0f) {
        return;
    }

    /*
     * Fixed allocation keeps its exact gain. During recovery, update once
     * per frame and apply one shared gain to all channels.
     */
    if (!h->adaptive_release) {
        g = hpm_f2c(h->pre_gain);
        for (c = 0; c < channels; ++c) {
            for (i = 0; i < n; ++i) {
                ch_bufs[c][i] = hpm_mul_coef(ch_bufs[c][i], g);
            }
        }
        return;
    }
    g = hpm_f2c(h->pre_gain);
    for (i = 0; i < n; ++i) {
        float peak = 0.0f;
        float step;

        for (c = 0; c < channels; ++c) {
            float mag = fabsf(hpm_s2f(ch_bufs[c][i]));
            if (mag > peak) {
                peak = mag;
            }
        }
        h->peak_env *= h->peak_decay;
        if (peak > h->peak_env) {
            h->peak_env = peak;
        }
        step = h->peak_env > 0.5f ? h->slow_release_step : h->release_step;
        if (h->target_pre_gain > h->pre_gain) {
            h->pre_gain = dsp_smooth_compensated(h->pre_gain, h->target_pre_gain, step, &h->release_error);
            g = hpm_f2c(h->pre_gain);
        }
        for (c = 0; c < channels; ++c) {
            ch_bufs[c][i] = hpm_mul_coef(ch_bufs[c][i], g);
        }
    }
}
