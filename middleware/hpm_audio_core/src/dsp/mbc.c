/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "mbc.h"
#include "dsp_internal.h"
#include "xo_internal.h"

#include "kernel/envelope.h"
#include "kernel/gain.h"

#include <math.h>

#define HPM_MBC_BLOCK 64

/*
 * Band gains are re-evaluated on a coarse grid instead of every sample,
 * cutting the two powf() calls per sample down to two per grid step. The
 * grid is never coarser than GAIN_MAX_DIV (8 samples = 167 us @48k) and
 * auto-refines to at least 32 points per fastest envelope time constant —
 * so a 0.1 ms attack (~5 samples @48k) runs per-sample, not on an 8-sample
 * staircase, and attack/release = 0 (instantaneous envelope) is always
 * per-sample. The one-pole envelope itself tracks every sample regardless.
 * A fast effective-envelope change also refreshes gains between grid points.
 */
#define HPM_MBC_GAIN_MAX_DIV 8u

/*
 * Valid windows for the non-crossover fields (the crossover frequency and
 * order are validated by the XO rules). A NaN or an out-of-window value here
 * would otherwise poison the envelopes forever — and hpm_f2c(NaN) is
 * undefined behaviour on the fixed-point backends.
 */
#define HPM_MBC_MIN_THRESHOLD_DB (-80.0f)
#define HPM_MBC_MAX_THRESHOLD_DB 0.0f
#define HPM_MBC_MIN_RATIO        1.0f
#define HPM_MBC_MAX_RATIO        20.0f
#define HPM_MBC_MAX_ATTACK_MS    1000.0f
#define HPM_MBC_MAX_RELEASE_MS   5000.0f
#define HPM_MBC_MIN_MAKEUP_DB    (-24.0f)
#define HPM_MBC_MAX_MAKEUP_DB    24.0f

void hpm_mbc_params_default(hpm_mbc_params_t *p)
{
    p->enable = 0;
    p->xover_hz = 250.0f;
    p->order = 4;
    p->low_threshold_db = -24.0f;
    p->low_ratio = 3.0f;
    p->high_threshold_db = -20.0f;
    p->high_ratio = 2.0f;
    p->low_attack_ms = 5.0f;
    p->low_release_ms = 120.0f;
    p->high_attack_ms = 5.0f;
    p->high_release_ms = 120.0f;
    p->makeup_db = 0.0f;
}

static float ratio_exp(float ratio)
{
    /* validation rejects ratio < 1 before this is reached */
    return 1.0f - 1.0f / ratio; /* 0 = no compression, ->1 = hard limit */
}

/*
 * Build the crossover-kernel params from MBC params, WITHOUT modifying the
 * user's values: the crossover frequency and order are passed through and
 * validated strictly. A config the XO window rejects is reported to the
 * caller — silently clamping to a different crossover point would change
 * the sound without anyone knowing.
 */
static void mbc_xo_params(const hpm_mbc_params_t *p, hpm_xo_params_t *xp)
{
    hpm_xo_params_default(xp);
    xp->enable = 1;
    xp->cutoff_hz = p->xover_hz;
    xp->order = p->order;
}

static void mbc_update_crossover(hpm_mbc_t *m, const hpm_xo_params_t *p)
{
    (void)hpm_xo_set_params(&m->xo, p);
}

/*
 * Full parameter validation: every numeric field finite and inside its
 * window, plus the XO rules for the crossover mapping.
 */
static hpm_audio_status_t mbc_validate(const hpm_mbc_params_t *p, float sample_rate)
{
    hpm_xo_params_t xp;

    if (p == NULL || (p->enable != 0 && p->enable != 1)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (!dsp_in_range(p->low_threshold_db, HPM_MBC_MIN_THRESHOLD_DB, HPM_MBC_MAX_THRESHOLD_DB) ||
        !dsp_in_range(p->high_threshold_db, HPM_MBC_MIN_THRESHOLD_DB, HPM_MBC_MAX_THRESHOLD_DB)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (!dsp_in_range(p->low_ratio, HPM_MBC_MIN_RATIO, HPM_MBC_MAX_RATIO) || !dsp_in_range(p->high_ratio, HPM_MBC_MIN_RATIO, HPM_MBC_MAX_RATIO)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (!dsp_in_range(p->low_attack_ms, 0.0f, HPM_MBC_MAX_ATTACK_MS) || !dsp_in_range(p->low_release_ms, 0.0f, HPM_MBC_MAX_RELEASE_MS) ||
        !dsp_in_range(p->high_attack_ms, 0.0f, HPM_MBC_MAX_ATTACK_MS) || !dsp_in_range(p->high_release_ms, 0.0f, HPM_MBC_MAX_RELEASE_MS)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (!dsp_in_range(p->makeup_db, HPM_MBC_MIN_MAKEUP_DB, HPM_MBC_MAX_MAKEUP_DB)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    mbc_xo_params(p, &xp);
    return hpm_xo_validate_params(&xp, sample_rate);
}

/*
 * Gain grid from the fastest envelope time constant: at least 32 evaluation
 * points per time constant, capped at HPM_MBC_GAIN_MAX_DIV samples, and
 * per-sample (interval 1) whenever attack or release is instantaneous —
 * there the envelope IS the rectified band signal and a held gain would lag
 * it.
 */
static uint32_t mbc_gain_interval(float min_ms, float sample_rate)
{
    uint32_t iv;
    if (min_ms <= 0.0f) {
        return 1u;
    }
    /* Bound in floating point before conversion, including huge valid rates. */
    float steps = min_ms * 0.001f * sample_rate / 32.0f;
    if (steps >= HPM_MBC_GAIN_MAX_DIV) {
        return HPM_MBC_GAIN_MAX_DIV;
    }
    iv = (uint32_t)steps;
    if (iv < 1u) {
        iv = 1u;
    }
    if (iv > HPM_MBC_GAIN_MAX_DIV) {
        iv = HPM_MBC_GAIN_MAX_DIV;
    }
    return iv;
}

/* Apply the non-crossover fields. Only called with a validated param set. */
static void hpm_mbc_apply(hpm_mbc_t *m, const hpm_mbc_params_t *p)
{
    float fastest = p->low_attack_ms;
    float low_thr = hpm_db_to_linear(p->low_threshold_db);
    float high_thr = hpm_db_to_linear(p->high_threshold_db);
    float low_exp = ratio_exp(p->low_ratio), high_exp = ratio_exp(p->high_ratio);
    float att_low = hpm_one_pole_coef(p->low_attack_ms, m->sample_rate);
    float rel_low = hpm_one_pole_coef(p->low_release_ms, m->sample_rate);
    float att_high = hpm_one_pole_coef(p->high_attack_ms, m->sample_rate);
    float rel_high = hpm_one_pole_coef(p->high_release_ms, m->sample_rate);
    float makeup = hpm_db_to_linear(p->makeup_db);
    uint32_t old_interval = m->gain_interval;
    int changed = !old_interval || m->enable != p->enable || m->low_thr_lin != low_thr || m->high_thr_lin != high_thr || m->low_exp != low_exp ||
                  m->high_exp != high_exp || m->att_low != att_low || m->rel_low != rel_low || m->att_high != att_high || m->rel_high != rel_high ||
                  m->makeup != makeup;

    if (changed && old_interval && m->enable && p->enable) {
        double samples = ceil(.010 * (double)m->sample_rate);
        if (samples < 1) {
            samples = 1;
        }
        if (samples > UINT32_MAX) {
            samples = UINT32_MAX;
        }
        m->transition_low = hpm_c2f(m->gain_low_c);
        m->transition_high = hpm_c2f(m->gain_high_c);
        m->transition_left = (uint32_t)samples;
        m->transition_step = (float)(1.0 / samples);
    }
    m->enable = p->enable;
    m->low_thr_lin = low_thr;
    m->high_thr_lin = high_thr;
    m->low_exp = low_exp;
    m->high_exp = high_exp;
    m->att_low = att_low;
    m->rel_low = rel_low;
    m->att_high = att_high;
    m->rel_high = rel_high;
    m->makeup = makeup;

    if (p->low_release_ms < fastest) {
        fastest = p->low_release_ms;
    }
    if (p->high_attack_ms < fastest) {
        fastest = p->high_attack_ms;
    }
    if (p->high_release_ms < fastest) {
        fastest = p->high_release_ms;
    }
    m->gain_interval = mbc_gain_interval(fastest, m->sample_rate);
    /*
     * Changed dynamics are evaluated at the next sample. Repeated settings
     * preserve the existing stream grid, independent of update block size.
     */
    if (changed || m->gain_interval != old_interval) {
        m->gain_phase = 0u;
    }
}

hpm_audio_status_t hpm_mbc_init(hpm_mbc_t *m, const hpm_mbc_params_t *p, float sample_rate, uint16_t channels)
{
    hpm_xo_params_t xp;
    hpm_audio_status_t st;

    if (m == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (channels > HPM_MAX_CHANNELS) {
        channels = HPM_MAX_CHANNELS;
    }
    m->gain_interval = 0; /* no previous controller configuration */
    m->channels = channels;
    m->sample_rate = isfinite(sample_rate) && sample_rate > 0 ? sample_rate : 48000.0f;

    st = mbc_validate(p, sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        /*
         * Safe inert state: defaults with enable=0, so every field holds a
         * sane value and process() is a pass-through.
         */
        hpm_mbc_params_t safe;
        hpm_mbc_params_default(&safe);
        safe.enable = 0;
        mbc_xo_params(&safe, &xp);
        (void)hpm_xo_init(&m->xo, &xp, sample_rate, channels);
        hpm_mbc_apply(m, &safe);
        hpm_mbc_reset(m);
        return st;
    }

    mbc_xo_params(p, &xp);
    (void)hpm_xo_init(&m->xo, &xp, sample_rate, channels);
    hpm_mbc_apply(m, p);
    hpm_mbc_reset(m);
    return HPM_AUDIO_STATUS_OK;
}

hpm_audio_status_t hpm_mbc_set_params(hpm_mbc_t *m, const hpm_mbc_params_t *p)
{
    hpm_xo_params_t xp;
    hpm_audio_status_t st;
    int reenable;

    if (m == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    /*
     * Validate everything before touching anything: on rejection the module
     * keeps running with its previous configuration.
     */
    st = mbc_validate(p, m->sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    reenable = !m->enable && p->enable;
    mbc_xo_params(p, &xp);
    mbc_update_crossover(m, &xp);

    hpm_mbc_apply(m, p);
    if (reenable) {
        hpm_mbc_reset(m);
    }
    return HPM_AUDIO_STATUS_OK;
}

void hpm_mbc_reset(hpm_mbc_t *m)
{
    hpm_xo_reset(&m->xo);
    m->env_low = 0.0f;
    m->env_high = 0.0f;
    m->gain_phase = 0u;
    m->gain_env_low = m->gain_env_high = 0.0f;
    m->gain_low_c = hpm_coef_one();
    m->gain_high_c = hpm_coef_one();
    m->target_low_c = m->target_high_c = hpm_coef_one();
    m->transition_left = 0;
    m->transition_low = m->transition_high = 1;
    m->transition_step = 0;
}

/* Downward compressor gain for a peak envelope: gain = (thr/level)^exp. */
static int gain_stale(float level, float threshold, float exponent, float previous)
{
    /*
     * Clamp at the threshold because the curve is unity below it. For the
     * supported exponent <= .95, a 5% envelope ratio bounds gain hold error
     * by 20*.95*log10(1.05) < .403 dB, including threshold crossings.
     * No logarithm, division or power is needed to check this bound.
     */
    float effective = level > threshold ? level : threshold;
    return exponent > 0.0f && (effective > previous * 1.05f || effective * 1.05f < previous);
}

static float comp_gain(float level, float thr_lin, float expo)
{
    if (level <= thr_lin || level < 1e-9f) {
        return 1.0f;
    }
    return powf(thr_lin / level, expo);
}

void hpm_mbc_process(hpm_mbc_t *m, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n)
{
    hpm_sample_t low[HPM_MAX_CHANNELS][HPM_MBC_BLOCK];
    hpm_sample_t high[HPM_MAX_CHANNELS][HPM_MBC_BLOCK];
    uint32_t off;
    uint16_t c;

    if (!m->enable || channels == 0) {
        return;
    }
    if (channels > HPM_MAX_CHANNELS) {
        channels = HPM_MAX_CHANNELS;
    }

    for (off = 0; off < n; off += HPM_MBC_BLOCK) {
        uint32_t b = n - off;
        uint32_t i;
        if (b > HPM_MBC_BLOCK) {
            b = HPM_MBC_BLOCK;
        }
        for (c = 0; c < channels; ++c) {
#if HPM_AUDIO_NUM == HPM_NUM_Q31
            /*
             * Reserve two guard bits for crossover transients. Restore the
             * level in the detector and after wide band recombination.
             * The low scratch buffer can serve as the crossover input.
             */
            for (i = 0; i < b; ++i) {
                low[c][i] = (hpm_sample_t)hpm__rshift_round_i64(ch_bufs[c][off + i], 2);
            }
            hpm_xo_process_prescaled_channel(&m->xo, c, low[c], low[c], high[c], b);
#else
            hpm_xo_process_channel(&m->xo, c, ch_bufs[c] + off, low[c], high[c], b);
#endif
        }
        for (i = 0; i < b; ++i) {
            float peak_low = 0.0f;
            float peak_high = 0.0f;
            for (c = 0; c < channels; ++c) {
                float al = hpm_s2f(low[c][i]);
                float ah = hpm_s2f(high[c][i]);
#if HPM_AUDIO_NUM == HPM_NUM_Q31
                al *= 4.0f;
                ah *= 4.0f;
#endif
                al = al < 0.0f ? -al : al;
                ah = ah < 0.0f ? -ah : ah;
                if (al > peak_low) {
                    peak_low = al;
                }
                if (ah > peak_high) {
                    peak_high = ah;
                }
            }
            m->env_low = hpm_env_peak_step(m->env_low, peak_low, m->att_low, m->rel_low);
            m->env_high = hpm_env_peak_step(m->env_high, peak_high, m->att_high, m->rel_high);
            /*
             * gain_phase counts STREAM samples (reset only by
             * hpm_mbc_reset), so the grid does not depend on the caller's
             * block size or where the 64-sample sub-blocks happen to start;
             * the gains themselves live in the module state so they survive
             * buffer boundaries unchanged. Makeup is folded into the band
             * gains here so the final conversion only ever clips a result that
             * would exceed full scale AFTER makeup — with a negative makeup
             * a hot sum must not be clipped first and then attenuated.
             */
            if (m->gain_phase == 0u || gain_stale(m->env_low, m->low_thr_lin, m->low_exp, m->gain_env_low) ||
                gain_stale(m->env_high, m->high_thr_lin, m->high_exp, m->gain_env_high)) {
                m->gain_env_low = m->env_low > m->low_thr_lin ? m->env_low : m->low_thr_lin;
                m->gain_env_high = m->env_high > m->high_thr_lin ? m->env_high : m->high_thr_lin;
                m->target_low_c = hpm_f2c(comp_gain(m->env_low, m->low_thr_lin, m->low_exp) * m->makeup);
                m->target_high_c = hpm_f2c(comp_gain(m->env_high, m->high_thr_lin, m->high_exp) * m->makeup);
                if (!m->transition_left) {
                    m->gain_low_c = m->target_low_c;
                    m->gain_high_c = m->target_high_c;
                }
            }
            if (m->transition_left) {
                float weight = 1.0f - (float)(m->transition_left - 1u) * m->transition_step;
                m->gain_low_c = hpm_f2c(m->transition_low + (hpm_c2f(m->target_low_c) - m->transition_low) * weight);
                m->gain_high_c = hpm_f2c(m->transition_high + (hpm_c2f(m->target_high_c) - m->transition_high) * weight);
                --m->transition_left;
            }
            ++m->gain_phase;
            if (m->gain_phase >= m->gain_interval) {
                m->gain_phase = 0u;
            }
            for (c = 0; c < channels; ++c) {
#if HPM_AUDIO_NUM == HPM_NUM_Q31
                /*
                 * Keep both products wide until recombination: individual
                 * amplified bands may exceed full scale yet cancel in the
                 * sum. Gains are nonnegative Q4.27 values, so the sum of
                 * these two int32 sample products fits an int64 accumulator.
                 */
                hpm_acc_t sum = hpm_acc_mac(hpm_acc_zero(), low[c][i], m->gain_low_c);
                sum = hpm_acc_mac(sum, high[c][i], m->gain_high_c);
                ch_bufs[c][off + i] = hpm__sat_i32(hpm__rshift_round_i64(sum, HPM_COEF_FRAC - 2));
#else
                hpm_sample_t lo = hpm_mul_coef(low[c][i], m->gain_low_c);
                hpm_sample_t hi = hpm_mul_coef(high[c][i], m->gain_high_c);
                ch_bufs[c][off + i] = hpm_add_sat(lo, hi);
#endif
            }
        }
    }
}
