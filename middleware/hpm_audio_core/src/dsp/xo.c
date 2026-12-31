/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "xo.h"
#include "xo_internal.h"

#include "kernel/gain.h"

#include <math.h>

void hpm_xo_params_default(hpm_xo_params_t *p)
{
    p->enable = 1;
    p->cutoff_hz = 200.0f;
    p->order = 4;
    p->gain_db[0] = 0.0f;
    p->gain_db[1] = 0.0f;
}

hpm_audio_status_t hpm_xo_validate_params(const hpm_xo_params_t *p, float sample_rate)
{
    float fc_max = HPM_XO_MAX_CUTOFF_RATIO * sample_rate;
    uint16_t b;

    if (p == NULL || !isfinite(sample_rate) || sample_rate <= 0.0f || (p->enable != 0 && p->enable != 1)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if ((p->order != 2) && (p->order != 4)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (!isfinite(p->cutoff_hz) || (p->cutoff_hz < HPM_XO_MIN_CUTOFF_HZ) || (p->cutoff_hz > fc_max)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    for (b = 0; b < HPM_XO_BANDS; ++b) {
        if (!isfinite(p->gain_db[b]) || (p->gain_db[b] < HPM_XO_MIN_GAIN_DB) || (p->gain_db[b] > HPM_XO_MAX_GAIN_DB)) {
            return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
        }
    }
    return HPM_AUDIO_STATUS_OK;
}

static uint16_t build_lr(hpm_biquad_coef_t *lpf, hpm_biquad_coef_t *hpf, float sample_rate, float cutoff_hz, int order)
{
    uint16_t nsections;
    if (order == 4) {
        nsections = 2;
        hpm_biquad_design(&lpf[0], HPM_BIQUAD_LOWPASS, sample_rate, cutoff_hz, 0.7071067811865476f, 0.0f);
        lpf[1] = lpf[0];
        hpm_biquad_design(&hpf[0], HPM_BIQUAD_HIGHPASS, sample_rate, cutoff_hz, 0.7071067811865476f, 0.0f);
        hpf[1] = hpf[0];
    } else {
        nsections = 1;
        hpm_biquad_design(&lpf[0], HPM_BIQUAD_LOWPASS, sample_rate, cutoff_hz, 0.5f, 0.0f);
        hpm_biquad_design(&hpf[0], HPM_BIQUAD_HIGHPASS, sample_rate, cutoff_hz, 0.5f, 0.0f);
    }
    return nsections;
}

/* Caller must have validated params with hpm_xo_validate_params(). */
static void build_coefs(hpm_xo_t *xo, const hpm_xo_params_t *p)
{
    uint16_t b;
    xo->nsections = build_lr(xo->lpf, xo->hpf, xo->sample_rate, p->cutoff_hz, p->order);
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    xo->extended = p->cutoff_hz < .01f * xo->sample_rate;
    {
        double g = tan(HPM_AUDIO_PI * p->cutoff_hz / xo->sample_rate);
        double k = p->order == 2 ? 2.0 : sqrt(2.0);
        double d = 1 + g * (g + k);
        for (b = 0; b < HPM_XO_BANDS; ++b) {
            const hpm_biquad_coef_t *c = b ? &xo->hpf[0] : &xo->lpf[0];
            const int32_t base[] = { c->b0, c->b1, c->b2, c->a1, c->a2 };
            int32_t *fraction = b ? xo->hp_fraction : xo->lp_fraction;
            double v[5];
            v[0] = (b ? 1 : g * g) / d;
            v[1] = (b ? -2 : 2) * v[0];
            v[2] = v[0];
            v[3] = 2 * (g * g - 1) / d;
            v[4] = (1 + g * (g - k)) / d;
            for (unsigned int i = 0; i < 5; ++i) {
                fraction[i] = xo->extended ? hpm_biquad_q46_residual(v[i], base[i]) : 0;
            }
        }
    }
#endif
#if HPM_AUDIO_NUM == HPM_NUM_F32
    hpm_svf_design(&xo->svf, tan(HPM_AUDIO_PI * p->cutoff_hz / xo->sample_rate), p->order == 2 ? 2.0 : sqrt(2.0));
#endif
    xo->enable = p->enable;
    /*
     * LR2 (one Q=0.5 critically damped pair) puts the two bands 180 deg apart at
     * the crossover; only the inverted-high sum low+(-high) is a flat
     * all-pass. LR4 (two Q=0.7071 pairs per band) sums flat as-is.
     */
    xo->invert_high = (p->order == 2) ? 1 : 0;
    for (b = 0; b < HPM_XO_BANDS; ++b) {
        xo->band_gain[b] = hpm_db_to_linear(p->gain_db[b]);
    }
}

hpm_audio_status_t hpm_xo_init(hpm_xo_t *xo, const hpm_xo_params_t *p, float sample_rate, uint16_t channels)
{
    hpm_audio_status_t st;

    if (xo == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (channels > HPM_MAX_CHANNELS) {
        channels = HPM_MAX_CHANNELS;
    }
    xo->channels = channels;
    xo->sample_rate = isfinite(sample_rate) && sample_rate > 0 ? sample_rate : 48000.0f;

    st = hpm_xo_validate_params(p, sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        /* Safe inert state: disabled pass-through, unity coefficients. */
        uint16_t section;
        xo->enable = 0;
        xo->nsections = 1;
        xo->invert_high = 0;
        xo->band_gain[0] = xo->band_gain[1] = 1.0f;
        for (section = 0; section < HPM_XO_MAX_SECTIONS; ++section) {
            hpm_biquad_design_bypass(&xo->lpf[section]);
            hpm_biquad_design_bypass(&xo->hpf[section]);
        }
    } else {
        build_coefs(xo, p);
    }
    hpm_xo_reset(xo);
    return st;
}

#if HPM_AUDIO_NUM == HPM_NUM_Q31
static void xo_decode_section(const hpm_biquad_coef_t *c, const int32_t *fraction, double *v)
{
    const int32_t base[] = { c->b0, c->b1, c->b2, c->a1, c->a2 };
    for (unsigned int i = 0; i < 5; ++i) {
        v[i] = base[i] / (double)HPM_AUDIO_Q27_SCALE + fraction[i] / (double)HPM_AUDIO_Q46_SCALE;
    }
}

/*
 * TPT integrator coordinates for the same transfer function. Unlike DF
 * sample histories, these states retain their meaning when cutoff changes.
 * This is control-rate double arithmetic; the audio path stays integer.
 */
static void xo_physical_section(const double *v, int high, double *a, double *c)
{
    double numerator = 1 + v[3] + v[4];
    double denominator = 1 - v[3] + v[4];
    double g = sqrt(numerator / denominator);
    double k = 2 * (1 - v[4]) / sqrt(numerator * denominator);
    double d = 1 + g * (g + k);
    a[0] = 2 / d - 1;
    a[1] = -2 * g / d;
    a[2] = 2 * g / d;
    a[3] = 1 - 2 * g * g / d;
    c[0] = high ? -(k + g) / d : g / d;
    c[1] = high ? -1 / d : (1 + g * k) / d;
}

static void xo_migrate_section(hpm_biquad_state_t *state, const double *old, const double *next, int high)
{
    const double scale = HPM_AUDIO_Q31_SCALE;
    double h[] = { state->x1 / scale, state->x2 / scale, state->y1 / scale, state->y2 / scale };
    double z0 = old[1] * h[0] + old[2] * h[1] - old[3] * h[2] - old[4] * h[3];
    double z1 = old[2] * h[0] - old[3] * z0 - old[4] * h[2];
    double a[4], c[2];
    xo_physical_section(old, high, a, c);
    double d0 = c[0] * a[0] + c[1] * a[2];
    double d1 = c[0] * a[1] + c[1] * a[3];
    double determinant = c[0] * d1 - c[1] * d0;
    if (!isfinite(determinant) || fabs(determinant) < 1e-14) {
        return;
    }
    double s0 = (z0 * d1 - c[1] * z1) / determinant;
    double s1 = (c[0] * z1 - z0 * d0) / determinant;
    xo_physical_section(next, high, a, c);
    z0 = c[0] * s0 + c[1] * s1;
    z1 = c[0] * (a[0] * s0 + a[1] * s1) + c[1] * (a[2] * s0 + a[3] * s1);

    /*
     * Match the next two zero-input outputs using a minimum-norm change
     * to all four histories. Solving only for y1/y2 is singular when a2=0.
     * XO's two guard bits make this practical without widening the states.
     */
    double b[] = { next[1], next[2], -next[3], -next[4] };
    double d[] = { next[2], 0, -next[4], 0 };
    double bb = 0, bd = 0, dd = 0, e0 = z0, e1 = z1 + next[3] * z0;
    for (unsigned int i = 0; i < 4; ++i) {
        bb += b[i] * b[i];
        bd += b[i] * d[i];
        dd += d[i] * d[i];
        e0 -= b[i] * h[i];
        e1 -= d[i] * h[i];
    }
    determinant = bb * dd - bd * bd;
    if (!isfinite(determinant) || fabs(determinant) < 1e-20) {
        return;
    }
    double u = (e0 * dd - e1 * bd) / determinant;
    double v = (e1 * bb - e0 * bd) / determinant;
    for (unsigned int i = 0; i < 4; ++i) {
        h[i] += b[i] * u + d[i] * v;
        /*
         * Retain the previous histories if the representation is exceeded;
         * never wrap or partially commit a migrated section.
         */
        if (!isfinite(h[i]) || h[i] < -1 || h[i] > 1 - 1.0 / scale) {
            return;
        }
    }
    state->x1 = (int32_t)llround(h[0] * scale);
    state->x2 = (int32_t)llround(h[1] * scale);
    state->y1 = (int32_t)llround(h[2] * scale);
    state->y2 = (int32_t)llround(h[3] * scale);
}
#endif

hpm_audio_status_t hpm_xo_set_params(hpm_xo_t *xo, const hpm_xo_params_t *p)
{
    hpm_audio_status_t st;
    if (xo == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    st = hpm_xo_validate_params(p, xo->sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    {
        int reset_history = (!xo->enable && p->enable) || xo->nsections != (p->order == 2 ? 1 : 2);
#if HPM_AUDIO_NUM == HPM_NUM_Q31
        int preserve = !reset_history && xo->enable && p->enable;
        double old_lp[5], old_hp[5];
        /*
         * Invalid init leaves a disabled bypass, without residual coefficients.
         * Only an active history can be decoded and migrated safely.
         */
        if (preserve) {
            xo_decode_section(&xo->lpf[0], xo->lp_fraction, old_lp);
            xo_decode_section(&xo->hpf[0], xo->hp_fraction, old_hp);
        }
#endif
        build_coefs(xo, p);
        if (reset_history) {
            hpm_xo_reset(xo);
        }
#if HPM_AUDIO_NUM == HPM_NUM_Q31
        else if (preserve) {
            double new_lp[5], new_hp[5];
            xo_decode_section(&xo->lpf[0], xo->lp_fraction, new_lp);
            xo_decode_section(&xo->hpf[0], xo->hp_fraction, new_hp);
            if (old_lp[3] != new_lp[3] || old_lp[4] != new_lp[4]) {
                for (unsigned int ch = 0; ch < xo->channels; ++ch) {
                    for (unsigned int stage = 0; stage < xo->nsections; ++stage) {
                        xo_migrate_section(&xo->lp_state[ch][stage], old_lp, new_lp, 0);
                        xo_migrate_section(&xo->hp_state[ch][stage], old_hp, new_hp, 1);
                        xo->lp_error[ch][stage][0] = xo->lp_error[ch][stage][1] = 0;
                        xo->hp_error[ch][stage][0] = xo->hp_error[ch][stage][1] = 0;
                    }
                }
            }
        }
#endif
    }
    return HPM_AUDIO_STATUS_OK;
}

void hpm_xo_reset(hpm_xo_t *xo)
{
    uint16_t c, s;
    for (c = 0; c < HPM_MAX_CHANNELS; ++c) {
#if HPM_AUDIO_NUM == HPM_NUM_F32
        for (s = 0; s < 3; ++s) {
            hpm_svf_reset(&xo->svf_state[c][s]);
        }
#endif
        for (s = 0; s < HPM_XO_MAX_SECTIONS; ++s) {
            hpm_biquad_state_reset(&xo->lp_state[c][s]);
            hpm_biquad_state_reset(&xo->hp_state[c][s]);
#if HPM_AUDIO_NUM == HPM_NUM_Q31
            xo->lp_error[c][s][0] = xo->lp_error[c][s][1] = 0;
            xo->hp_error[c][s][0] = xo->hp_error[c][s][1] = 0;
#endif
        }
    }
}

static void xo_process_channel(hpm_xo_t *xo, uint16_t ch, const hpm_sample_t *in, hpm_sample_t *low, hpm_sample_t *high, uint32_t n, unsigned int guard_bits)
{
    uint32_t i;
    hpm_coef_t g_lo, g_hi;

    if (ch >= HPM_MAX_CHANNELS) {
        return;
    }
    if (!xo->enable) {
        for (i = 0; i < n; ++i) {
            low[i] = in[i];
            high[i] = hpm_f2s(0.0f);
        }
        return;
    }

#if HPM_AUDIO_NUM == HPM_NUM_F32
    (void)guard_bits;
    for (i = 0; i < n; ++i) {
        float lp, bp, hp;
        hpm_svf_tick(&xo->svf, &xo->svf_state[ch][0], in[i], &lp, &bp);
        hp = in[i] - xo->svf.k * bp - lp;
        if (xo->nsections == 2) {
            float second_lp, second_bp;
            hpm_svf_tick(&xo->svf, &xo->svf_state[ch][1], lp, &second_lp, &second_bp);
            lp = second_lp;
            hpm_svf_tick(&xo->svf, &xo->svf_state[ch][2], hp, &second_lp, &second_bp);
            hp = hp - xo->svf.k * second_bp - second_lp;
        }
        low[i] = lp;
        high[i] = hp;
    }
#else
    /*
     * Quarter-scale histories leave room for physical cutoff transients.
     * Restore this scale only in the final wide band-gain product below.
     */
    for (i = 0; i < n; ++i) {
        hpm_sample_t guarded = (hpm_sample_t)hpm__rshift_round_i64(in[i], (int)guard_bits);
        low[i] = guarded;
        high[i] = guarded;
    }
    for (i = 0; i < xo->nsections; ++i) {
        if (xo->extended) {
            hpm_biquad_block_extended(&xo->lpf[i], xo->lp_fraction, &xo->lp_state[ch][i], &xo->lp_error[ch][i][0], &xo->lp_error[ch][i][1], low, n);
            hpm_biquad_block_extended(&xo->hpf[i], xo->hp_fraction, &xo->hp_state[ch][i], &xo->hp_error[ch][i][0], &xo->hp_error[ch][i][1], high, n);
        } else {
            hpm_biquad_block_compensated(&xo->lpf[i], &xo->lp_state[ch][i], &xo->lp_error[ch][i][0], &xo->lp_error[ch][i][1], low, n);
            hpm_biquad_block_compensated(&xo->hpf[i], &xo->hp_state[ch][i], &xo->hp_error[ch][i][0], &xo->hp_error[ch][i][1], high, n);
        }
    }

#endif

    g_lo = hpm_f2c(xo->band_gain[0]);
    g_hi = hpm_f2c(xo->band_gain[1]);
    if (xo->invert_high) {
        for (i = 0; i < n; ++i) {
            high[i] = hpm_sub_sat(hpm_f2s(0.0f), high[i]);
        }
    }
    for (i = 0; i < n; ++i) {
#if HPM_AUDIO_NUM == HPM_NUM_Q31
        low[i] = hpm__sat_i32(hpm__rshift_round_i64((int64_t)low[i] * g_lo, HPM_COEF_FRAC - (int)guard_bits));
        high[i] = hpm__sat_i32(hpm__rshift_round_i64((int64_t)high[i] * g_hi, HPM_COEF_FRAC - (int)guard_bits));
#else
        low[i] = hpm_mul_coef(low[i], g_lo);
        high[i] = hpm_mul_coef(high[i], g_hi);
#endif
    }
}

void hpm_xo_process_channel(hpm_xo_t *xo, uint16_t ch, const hpm_sample_t *in, hpm_sample_t *low, hpm_sample_t *high, uint32_t n)
{
    xo_process_channel(xo, ch, in, low, high, n, 2);
}

#if HPM_AUDIO_NUM == HPM_NUM_Q31
void hpm_xo_process_prescaled_channel(hpm_xo_t *xo, uint16_t ch, const hpm_sample_t *in, hpm_sample_t *low, hpm_sample_t *high, uint32_t n)
{
    xo_process_channel(xo, ch, in, low, high, n, 0);
}
#endif

#if HPM_AUDIO_NUM == HPM_NUM_Q31
static float xo_magnitude(const hpm_xo_t *xo, const hpm_biquad_coef_t *c, const int32_t fraction[5], float frequency)
{
    double v[5];
    if (!xo->extended) {
        return hpm_biquad_magnitude(c, xo->sample_rate, frequency);
    }
    xo_decode_section(c, fraction, v);
    hpm_response_coef_t coef = { v[0], v[1], v[2], v[3], v[4], HPM_RESPONSE_EXTENDED };
    hpm_response_phase_t phase = hpm_response_phase(xo->sample_rate, frequency);
    return hpm_response_magnitude(&coef, &phase);
}
#endif

float hpm_xo_magnitude_low(const hpm_xo_t *xo, float freq_hz)
{
    float mag = 1.0f;
    uint16_t s;
    if (!xo->enable) {
        return 1.0f;
    }
    for (s = 0; s < xo->nsections; ++s) {
#if HPM_AUDIO_NUM == HPM_NUM_F32
        mag *= hpm_svf_magnitude(&xo->svf, 0, 0, 1, xo->sample_rate, freq_hz);
#else
        mag *= xo_magnitude(xo, &xo->lpf[s], xo->lp_fraction, freq_hz);
#endif
    }
    return mag * xo->band_gain[0];
}

float hpm_xo_magnitude_high(const hpm_xo_t *xo, float freq_hz)
{
    float mag = 1.0f;
    uint16_t s;
    if (!xo->enable) {
        return 0.0f;
    }
    for (s = 0; s < xo->nsections; ++s) {
#if HPM_AUDIO_NUM == HPM_NUM_F32
        mag *= hpm_svf_magnitude(&xo->svf, 1, -xo->svf.k, -1, xo->sample_rate, freq_hz);
#else
        mag *= xo_magnitude(xo, &xo->hpf[s], xo->hp_fraction, freq_hz);
#endif
    }
    return mag * xo->band_gain[1];
}
