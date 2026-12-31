/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "cs.h"
#include "dsp_internal.h"

#include "kernel/envelope.h"
#include "kernel/gain.h"

#include <math.h>
#include <string.h>

/*
 * DEFAULT mode fixed mapping: effect_level is the
 * only width knob, mapped onto side gain with a fixed side band.
 */
#define HPM_CS_DEF_MAX_SIDE_DB 12.0f
#define HPM_CS_DEF_HPF_HZ      600.0f
#define HPM_CS_DEF_LPF_HZ      8000.0f

/*
 * Reverb layout: predelay + fixed early-reflection pattern, then a damped
 * feedback loop reusing the same ring buffers as the tail.
 */
#define HPM_CS_FB_MS      45.0f  /* tail loop time */
#define HPM_CS_DAMP_MS    0.0318 /* 48 kHz reference in-loop pole, ~5 kHz */
#define HPM_CS_RT60_MIN_S 0.15f
#define HPM_CS_RT60_MAX_S 1.2f

/*
 * Headphone crossfeed: virtual speakers at +/-30 deg. Constants are head
 * geometry, not taste knobs, so they are not exposed as parameters.
 */
#define HPM_CS_CF_DELAY_S 0.00026f /* ITD(30 deg) = r(theta+sin theta)/c */
#define HPM_CS_CF_GAIN    0.631f   /* contralateral -4 dB */
#define HPM_CS_CF_LPF_MS  0.0398f  /* head shadow one-pole, ~4 kHz */

static float cs_band_freq(const hpm_cs_t *cs, float hz)
{
    float nyq_guard = cs->sample_rate * 0.45f;
    return hz > nyq_guard ? nyq_guard : hz;
}

static int cs_bool_ok(int value)
{
    return (value == 0) || (value == 1);
}

/*
 * Preserve the 48 kHz damping magnitude at 3 kHz. Mapping a
 * continuous time constant directly to exp(-1/(t*fs)) leaves a much brighter
 * loop at low sample rates. Solve the digital one-pole magnitude instead.
 */
static float cs_damping_pole(float sample_rate)
{
    double frequency = fmin(3000.0, .375 * sample_rate);
    double reference = exp(-1.0 / (HPM_CS_DAMP_MS * .001 * 48000.0));
    double ref_sine = sin(HPM_AUDIO_PI * frequency / 48000.0);
    double sine = sin(HPM_AUDIO_PI * frequency / sample_rate);
    double ratio = reference * ref_sine * ref_sine / ((1 - reference) * (1 - reference) * sine * sine);
    double weight = 2 / (1 + sqrt(1 + 4 * ratio));

    return (float)(1 - weight);
}

static hpm_audio_status_t cs_validate(const hpm_cs_params_t *p, float sample_rate)
{
    float active_max;

    if ((p == NULL) || !isfinite(sample_rate) || (sample_rate < 1000.0f)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (!cs_bool_ok(p->enable) || !cs_bool_ok(p->output_protect) || !cs_bool_ok(p->decorrelate) || !cs_bool_ok(p->transient_protect) ||
        !cs_bool_ok(p->reverb_enable) || ((p->output != HPM_CS_OUT_SPEAKER) && (p->output != HPM_CS_OUT_HEADPHONE)) ||
        ((p->mode != HPM_CS_MODE_DEFAULT) && (p->mode != HPM_CS_MODE_MANUAL))) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (!dsp_in_range(p->effect_level, 0.0f, 1.0f) || !dsp_in_range(p->side_gain_db, 0.0f, 15.0f) || !dsp_in_range(p->side_hpf_hz, 20.0f, 24000.0f) ||
        !dsp_in_range(p->side_lpf_hz, 20.0f, 24000.0f) || !dsp_in_range(p->mid_gain_db, -10.0f, 10.0f) || !dsp_in_range(p->mid_corner_hz, 20.0f, 24000.0f) ||
        !dsp_in_range(p->decorr_depth, 0.0f, 1.0f) || !dsp_in_range(p->reverb_level, 0.0f, 1.0f) || !dsp_in_range(p->reverb_decay, 0.0f, 1.0f) ||
        !dsp_in_range(p->reverb_predelay_ms, 0.0f, 15.0f)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }

    active_max = 0.45f * sample_rate;
    if ((p->mode == HPM_CS_MODE_MANUAL) &&
        ((p->side_hpf_hz > active_max) || (p->side_lpf_hz > active_max) || (p->mid_corner_hz > active_max) || (p->side_hpf_hz > p->side_lpf_hz))) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    return HPM_AUDIO_STATUS_OK;
}

/*
 * cos(x * pi/2) for x in [0,1], max error ~1e-3 (4-term Taylor). Drives the
 * equal-power dry/decorrelated blend without libm in the sample loop.
 */
static float cs_cos_halfpi(float x)
{
    float y = x * 1.5707963f;
    float y2 = y * y;
    return 1.0f + y2 * (-0.5f + y2 * (1.0f / 24.0f + y2 * (-1.0f / 720.0f)));
}

void hpm_cs_params_default(hpm_cs_params_t *p)
{
    p->enable = 1;
    p->output_protect = 0;
    p->output = HPM_CS_OUT_SPEAKER;
    p->mode = HPM_CS_MODE_DEFAULT;
    p->effect_level = 0.5f;

    p->side_gain_db = 10.0f;
    p->side_hpf_hz = 600.0f;
    p->side_lpf_hz = 8000.0f;
    p->mid_gain_db = 0.0f;
    p->mid_corner_hz = 2000.0f;

    p->decorrelate = 0;
    p->decorr_depth = 0.6f;
    p->transient_protect = 1;

    p->reverb_enable = 0;
    p->reverb_level = 0.25f;
    p->reverb_decay = 0.35f;
    p->reverb_predelay_ms = 5.0f;
}

static void cs_apply(hpm_cs_t *cs, const hpm_cs_params_t *p)
{
    static const float ap_freqs[HPM_CS_AP_N] = { 500.0f, 1100.0f, 2300.0f, 4700.0f };
    static const float er_off_ms[HPM_CS_ER_TAPS] = { 0.0f, 7.0f, 12.0f, 18.0f, 26.0f, 34.0f };
    static const float er_gain[HPM_CS_ER_TAPS] = { 0.8f, 0.6f, 0.5f, 0.4f, 0.3f, 0.2f };
    float side_db, hpf_hz, lpf_hz, mid_db, corner_hz;
    float decay, predelay_ms, t_loop;
    int k;

    cs->enable = p->enable;
    cs->output = p->output;
    cs->mode = p->mode;

    /* Exactly one gain source per mode; the other mode's knobs are dead. */
    if (cs->mode == HPM_CS_MODE_DEFAULT) {
        side_db = HPM_CS_DEF_MAX_SIDE_DB * p->effect_level;
        hpf_hz = HPM_CS_DEF_HPF_HZ;
        lpf_hz = HPM_CS_DEF_LPF_HZ;
        mid_db = 0.0f;
        corner_hz = 2000.0f;
    } else {
        side_db = p->side_gain_db;
        hpf_hz = p->side_hpf_hz;
        lpf_hz = p->side_lpf_hz;
        mid_db = p->mid_gain_db;
        corner_hz = p->mid_corner_hz;
    }

    /*
     * Side filters operate 6 dB lower to retain transient headroom in Q31.
     * Restore that scale in the wide recombination accumulator.
     */
    cs->output_protect = p->output_protect;
    cs->protect_scale = hpm_f2c(1.0f / (1.0f + hpm_db_to_linear(side_db)));
    cs->side_boost = hpm_f2c(2.0f * (hpm_db_to_linear(side_db) - 1.0f));

    /*
     * Side band filters are always part of the chain; boost acts in-band
     * only, so out-of-band side (bass) and the mono sum never change.
     */
    hpm_biquad_design(&cs->side_hpf, HPM_BIQUAD_HIGHPASS, cs->sample_rate, cs_band_freq(cs, hpf_hz), 0.7071f, 0.0f);
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    /* Preserve the double DC zero after independent Q27 rounding. */
    cs->side_hpf.b1 = -2 * cs->side_hpf.b0;
#endif
    hpm_biquad_design(&cs->side_lpf, HPM_BIQUAD_LOWPASS, cs->sample_rate, cs_band_freq(cs, lpf_hz), 0.7071f, 0.0f);

    cs->mid_shelf_on = (cs->mode == HPM_CS_MODE_MANUAL) && (fabsf(mid_db) >= 0.05f);
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    cs->mid_extended = 0;
#else
    cs->mid_precise = 0;
#endif
    if (cs->mid_shelf_on) {
#if HPM_AUDIO_NUM == HPM_NUM_Q31
        /*
         * Keep recursive Mid history below full scale until the equivalent
         * unscaled output reaches 8 FS. Restore in the wide accumulator,
         * before protection/final storage, never in a Q31 temporary.
         */
        hpm_biquad_design_scaled(&cs->mid_shelf, HPM_BIQUAD_HIGHSHELF, cs->sample_rate, cs_band_freq(cs, corner_hz), 0.7071f, mid_db, 0.125f);
        if (corner_hz < .01f * cs->sample_rate) {
            double a = pow(10.0, mid_db / 40.0);
            double w = (2.0 * HPM_AUDIO_PI) * corner_hz / cs->sample_rate;
            double c = cos(w), root = sqrt(a) * sin(w) / (double)0.7071f;
            double d = (a + 1) - (a - 1) * c + root;
            double values[] = { .125 * a * ((a + 1) + (a - 1) * c + root) / d, -.25 * a * ((a - 1) + (a + 1) * c) / d,
                                .125 * a * ((a + 1) + (a - 1) * c - root) / d, 2 * ((a - 1) - (a + 1) * c) / d, ((a + 1) - (a - 1) * c - root) / d };
            const hpm_biquad_coef_t *coef = &cs->mid_shelf;
            const int32_t base[] = { coef->b0, coef->b1, coef->b2, coef->a1, coef->a2 };
            for (unsigned int i = 0; i < 5; ++i) {
                cs->mid_coef_fraction[i] = hpm_biquad_q46_residual(values[i], base[i]);
            }
            cs->mid_extended = 1;
        }
#else
        hpm_biquad_design(&cs->mid_shelf, HPM_BIQUAD_HIGHSHELF, cs->sample_rate, cs_band_freq(cs, corner_hz), 0.7071f, mid_db);
        if (corner_hz < .01f * cs->sample_rate) {
            double a = pow(10.0, mid_db / 40.0);
            double w = (2.0 * HPM_AUDIO_PI) * corner_hz / cs->sample_rate;
            double c = cos(w), root = sqrt(a) * sin(w) / (double)0.7071f;
            double d = (a + 1) - (a - 1) * c + root;
            double values[] = { a * ((a + 1) + (a - 1) * c + root) / d, -2 * a * ((a - 1) + (a + 1) * c) / d, a * ((a + 1) + (a - 1) * c - root) / d,
                                2 * ((a - 1) - (a + 1) * c) / d, ((a + 1) - (a - 1) * c - root) / d };
            const hpm_biquad_coef_t *coef = &cs->mid_shelf;
            const float base[] = { coef->b0, coef->b1, coef->b2, coef->a1, coef->a2 };
            for (unsigned int i = 0; i < 5; ++i) {
                cs->mid_fraction[i] = (float)(values[i] - base[i]);
            }
            cs->mid_precise = 1;
        }
#endif
    } else {
        hpm_biquad_design_bypass(&cs->mid_shelf);
    }

    /* side gain 0 dB + flat mid: the widening stage is skipped bit-exactly. */
    cs->identity = (side_db == 0.0f) && !cs->mid_shelf_on;

    /* Decorrelation texture. */
    cs->decorrelate = p->decorrelate;
    cs->transient_protect = p->transient_protect;
    cs->decorr_depth = p->decorr_depth;
    for (k = 0; k < HPM_CS_AP_N; ++k) {
        hpm_biquad_design(&cs->ap[k], HPM_BIQUAD_ALLPASS, cs->sample_rate, cs_band_freq(cs, ap_freqs[k]), 0.5f, 0.0f);
    }
    cs->tp_fast_coef = hpm_one_pole_coef(2.0f, cs->sample_rate);
    cs->tp_slow_coef = hpm_one_pole_coef(60.0f, cs->sample_rate);

    /* Reverb: fixed reflection pattern, decay drives only the tail. */
    cs->reverb_enable = p->reverb_enable;
    cs->reverb_level = p->reverb_level;
    decay = p->reverb_decay;
    predelay_ms = p->reverb_predelay_ms;
    for (k = 0; k < HPM_CS_ER_TAPS; ++k) {
        uint32_t d = (uint32_t)((predelay_ms + er_off_ms[k]) * 0.001f * cs->sample_rate + 0.5f);
        if (d >= HPM_CS_ER_MAX_DELAY) {
            d = HPM_CS_ER_MAX_DELAY - 1;
        }
        if (d < 1) {
            d = 1;
        }
        cs->er_delays[k] = d;
        cs->er_gains[k] = er_gain[k];
    }
    cs->fb_delay = (uint32_t)(HPM_CS_FB_MS * 0.001f * cs->sample_rate + 0.5f);
    if (cs->fb_delay >= HPM_CS_ER_MAX_DELAY) {
        cs->fb_delay = HPM_CS_ER_MAX_DELAY - 1;
    }
    t_loop = (float)cs->fb_delay / cs->sample_rate;
    if (decay <= 0.0f) {
        cs->fb_gain = 0.0f; /* tail off: early reflections only */
    } else {
        float rt60 = HPM_CS_RT60_MIN_S + (HPM_CS_RT60_MAX_S - HPM_CS_RT60_MIN_S) * decay;
        cs->fb_gain = powf(10.0f, -3.0f * t_loop / rt60);
    }
    cs->damp_coef = cs_damping_pole(cs->sample_rate);

    /* Headphone crossfeed. */
    cs->cf_delay = (uint32_t)(HPM_CS_CF_DELAY_S * cs->sample_rate + 0.5f);
    if (cs->cf_delay < 1) {
        cs->cf_delay = 1;
    }
    if (cs->cf_delay >= HPM_CS_CF_LEN) {
        cs->cf_delay = HPM_CS_CF_LEN - 1;
    }
    cs->cf_gain = HPM_CS_CF_GAIN;
    cs->cf_lpf_coef = hpm_one_pole_coef(HPM_CS_CF_LPF_MS, cs->sample_rate);
}

hpm_audio_status_t hpm_cs_init(hpm_cs_t *cs, const hpm_cs_params_t *p, float sample_rate)
{
    hpm_audio_status_t st;
    hpm_cs_params_t safe;

    if (cs == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    cs->sample_rate = (isfinite(sample_rate) && (sample_rate >= 1000.0f)) ? sample_rate : 48000.0f;
    cs->transition_position = cs->transition_length = 0;
    cs->transition_pending_valid = 0;
    cs->half = hpm_f2c(0.5f);
    st = cs_validate(p, sample_rate);
    if (st == HPM_AUDIO_STATUS_OK) {
        cs_apply(cs, p);
    } else {
        hpm_cs_params_default(&safe);
        safe.enable = 0;
        cs_apply(cs, &safe);
    }
    hpm_cs_reset(cs);
    return st;
}

#if HPM_AUDIO_NUM == HPM_NUM_Q31
typedef int64_t cs_side_sample_t;
static int64_t cs_side_mul(int64_t value, hpm_coef_t coef)
{
    int64_t high = value / HPM_AUDIO_Q27_SCALE;
    int64_t low = value - high * HPM_AUDIO_Q27_SCALE;
    return high * coef + hpm__rshift_round_i64(low * coef, 27);
}
#else
typedef hpm_sample_t cs_side_sample_t;
#endif

static void cs_reset_filter(hpm_cs_t *cs, unsigned int index, hpm_biquad_state_t *state)
{
    hpm_biquad_state_reset(state);
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    cs->filter_error[index][0] = cs->filter_error[index][1] = 0;
    if (index != 2) {
        hpm_biquad_wide_state_reset(&cs->side_wide[index > 2 ? index - 1 : index]);
    }
#else
    if (index == 0) {
        cs->side_hpf_low[0] = cs->side_hpf_low[1] = 0;
    }
    if (index == 2) {
        cs->mid_low[0] = cs->mid_low[1] = 0;
    }
#endif
}

static void cs_filter_block(hpm_cs_t *cs, unsigned int index, const hpm_biquad_coef_t *coef, hpm_biquad_state_t *state, hpm_sample_t *buf, uint32_t n)
{
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    if (index == 2 && cs->mid_extended) {
        hpm_biquad_block_extended(coef, cs->mid_coef_fraction, state, &cs->filter_error[index][0], &cs->filter_error[index][1], buf, n);
        return;
    }
    hpm_biquad_block_compensated(coef, state, &cs->filter_error[index][0], &cs->filter_error[index][1], buf, n);
#else
    if (index == 0 && coef->a1 < -1.9f) {
        const float co[] = { coef->b0, coef->b1, coef->b2, -coef->a1, -coef->a2 };
        for (uint32_t i = 0; i < n; ++i) {
            float x = buf[i], values[] = { x, state->x1, state->x2, state->y1, state->y2 };
            float hi = 0, lo = 0;
            for (unsigned int k = 0; k < 5; ++k) {
                float p = values[k] * co[k];
                float pe = fmaf(values[k], co[k], -p);
                float sum = hi + p, v = sum - hi;
                lo += (hi - (sum - v)) + (p - v) + pe;
                hi = sum;
            }
            lo += cs->side_hpf_low[0] * co[3] + cs->side_hpf_low[1] * co[4];
            float y = hi + lo;
            cs->side_hpf_low[1] = cs->side_hpf_low[0];
            cs->side_hpf_low[0] = (hi - y) + lo;
            state->x2 = state->x1;
            state->x1 = x;
            state->y2 = state->y1;
            state->y1 = y;
            buf[i] = y;
        }
        return;
    }
    if (index == 0) {
        cs->side_hpf_low[0] = cs->side_hpf_low[1] = 0;
    }
    if (index == 2 && cs->mid_precise) {
        /*
         * FMA retains each product's rounding residual; TwoSum retains
         * cancellation error. Keep two low history parts in the same DF1
         * coordinates, including across active coefficient updates.
         */
        const float co[] = { coef->b0, coef->b1, coef->b2, -coef->a1, -coef->a2 };
        const float cf[] = { cs->mid_fraction[0], cs->mid_fraction[1], cs->mid_fraction[2], -cs->mid_fraction[3], -cs->mid_fraction[4] };
        for (uint32_t i = 0; i < n; ++i) {
            float x = buf[i], values[] = { x, state->x1, state->x2, state->y1, state->y2 };
            float hi = 0, lo = 0;
            for (unsigned int k = 0; k < 5; ++k) {
                float p = values[k] * co[k];
                float pe = fmaf(values[k], co[k], -p) + values[k] * cf[k];
                float sum = hi + p, v = sum - hi;
                lo += (hi - (sum - v)) + (p - v) + pe;
                hi = sum;
            }
            lo += cs->mid_low[0] * co[3] + cs->mid_low[1] * co[4];
            float y = hi + lo;
            cs->mid_low[1] = cs->mid_low[0];
            cs->mid_low[0] = (hi - y) + lo;
            state->x2 = state->x1;
            state->x1 = x;
            state->y2 = state->y1;
            state->y1 = y;
            buf[i] = y;
        }
    } else {
        if (index == 2) {
            cs->mid_low[0] = cs->mid_low[1] = 0;
        }
        hpm_biquad_block(coef, state, buf, buf, n);
    }
#endif
}

static void cs_reset_decorr(hpm_cs_t *cs);
static void cs_reset_widen(hpm_cs_t *cs);
static void cs_reset_reverb(hpm_cs_t *cs);
static void cs_reset_crossfeed(hpm_cs_t *cs);

/*
 * Keep the old filter running while the new filter settles. The blend is
 * before output protection, in the same internal scale for both branches.
 */
#define CS_FADE_MS 10

static hpm_cs_mid_history_t cs_capture_mid(const hpm_cs_t *cs)
{
    hpm_cs_mid_history_t h;

    h.coef = cs->mid_shelf;
    h.state = cs->mid_shelf_state;
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    h.precise = cs->mid_extended;
    memcpy(h.fraction, cs->mid_coef_fraction, sizeof(h.fraction));
    memcpy(h.error, cs->filter_error[2], sizeof(h.error));
#else
    h.precise = cs->mid_precise;
    memcpy(h.fraction, cs->mid_fraction, sizeof(h.fraction));
    memcpy(h.low, cs->mid_low, sizeof(h.low));
#endif
    return h;
}

static void cs_restore_mid(hpm_cs_t *cs, const hpm_cs_mid_history_t *h)
{
    cs->mid_shelf = h->coef;
    cs->mid_shelf_state = h->state;
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    cs->mid_extended = h->precise;
    memcpy(cs->mid_coef_fraction, h->fraction, sizeof(h->fraction));
    memcpy(cs->filter_error[2], h->error, sizeof(h->error));
#else
    cs->mid_precise = h->precise;
    memcpy(cs->mid_fraction, h->fraction, sizeof(h->fraction));
    memcpy(cs->mid_low, h->low, sizeof(h->low));
#endif
}

static int cs_mid_coefficients_changed(const hpm_cs_mid_history_t *before, const hpm_cs_mid_history_t *after)
{
    return memcmp(&before->coef, &after->coef, sizeof(before->coef)) != 0 || before->precise != after->precise ||
           (before->precise && memcmp(before->fraction, after->fraction, sizeof(before->fraction)) != 0);
}

static void cs_transition_segment(hpm_cs_t *cs, hpm_sample_t *buf, uint32_t n)
{
    /* Widening call sites restrict n to at most 128 samples. */
    hpm_sample_t old[128];
    uint32_t count = cs->transition_length - cs->transition_position;

    if (count > n) {
        count = n;
    }
    if (count) {
        hpm_cs_mid_history_t target = cs_capture_mid(cs);

        memcpy(old, buf, count * sizeof(*buf));
        cs_restore_mid(cs, &cs->transition_old);
        cs_filter_block(cs, 2, &cs->mid_shelf, &cs->mid_shelf_state, old, count);
        cs->transition_old = cs_capture_mid(cs);
        cs_restore_mid(cs, &target);
    }
    cs_filter_block(cs, 2, &cs->mid_shelf, &cs->mid_shelf_state, buf, n);
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t position = cs->transition_position++;
        uint32_t length = cs->transition_length;
#if HPM_AUDIO_NUM == HPM_NUM_Q31
        buf[i] = (hpm_sample_t)(((int64_t)old[i] * (length - position) + (int64_t)buf[i] * position) / length);
#else
        float alpha = (float)position / length;

        buf[i] = old[i] + alpha * (buf[i] - old[i]);
#endif
    }
}

static void cs_transition_mid(hpm_cs_t *cs, hpm_sample_t *buf, uint32_t n)
{
    while (n) {
        uint32_t count = n;
        uint32_t remain;

        if (cs->transition_position == cs->transition_length && cs->transition_pending_valid) {
            cs->transition_old = cs_capture_mid(cs);
            cs_restore_mid(cs, &cs->transition_pending);
            cs_reset_filter(cs, 2, &cs->mid_shelf_state);
            cs->transition_pending_valid = 0;
            cs->transition_position = 0;
        }
        remain = cs->transition_length - cs->transition_position;
        if (remain && count > remain) {
            count = remain;
        }
        cs_transition_segment(cs, buf, count);
        buf += count;
        n -= count;
    }
}

static void cs_side_coordinates(const double *v, int high, double *a, double *c)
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
    /* Include the actual numerator scaling, not an idealized unit gain. */
    c[0] *= v[0] * d;
    c[1] *= v[0] * d;
}

static void cs_decode_side(const hpm_biquad_coef_t *coef, double *v)
{
    hpm_response_coef_t decoded = hpm_biquad_response(coef);
    v[0] = decoded.b0;
    v[1] = decoded.b1;
    v[2] = decoded.b2;
    v[3] = decoded.a1;
    v[4] = decoded.a2;
}

static void cs_migrate_side(hpm_cs_t *cs, const hpm_biquad_coef_t *previous)
{
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    hpm_biquad_wide_state_t *state = &cs->side_wide[0];
#else
    hpm_biquad_state_t *state = &cs->side_hpf_state;
#endif
    double old[5], next[5], a[4], c[2];
    double h[4];
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    h[0] = state->x1 / (double)HPM_AUDIO_Q31_SCALE;
    h[1] = state->x2 / (double)HPM_AUDIO_Q31_SCALE;
    h[2] = state->y1 / (double)HPM_AUDIO_Q31_SCALE + state->error / (double)HPM_AUDIO_Q58_SCALE;
    h[3] = state->y2 / (double)HPM_AUDIO_Q31_SCALE + state->previous_error / (double)HPM_AUDIO_Q58_SCALE;
#else
    h[0] = state->x1;
    h[1] = state->x2;
    h[2] = (double)state->y1 + cs->side_hpf_low[0];
    h[3] = (double)state->y2 + cs->side_hpf_low[1];
#endif
    cs_decode_side(previous, old);
    cs_decode_side(&cs->side_hpf, next);
    double z0 = old[1] * h[0] + old[2] * h[1] - old[3] * h[2] - old[4] * h[3];
    double z1 = old[2] * h[0] - old[3] * z0 - old[4] * h[2];
    cs_side_coordinates(old, 1, a, c);
    double d0 = c[0] * a[0] + c[1] * a[2], d1 = c[0] * a[1] + c[1] * a[3];
    double determinant = c[0] * d1 - c[1] * d0;
    if (!isfinite(determinant) || fabs(determinant) < 1e-14 || fabs(next[4]) < 1e-8) {
        return;
    }
    double s0 = (z0 * d1 - c[1] * z1) / determinant;
    double s1 = (c[0] * z1 - z0 * d0) / determinant;
    cs_side_coordinates(next, 1, a, c);
    z0 = c[0] * s0 + c[1] * s1;
    z1 = c[0] * (a[0] * s0 + a[1] * s1) + c[1] * (a[2] * s0 + a[3] * s1);
    /*
     * Minimum-norm movement among equivalent four-history representations.
     * This avoids a spurious Q31 overflow from solving only output histories.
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
    for (unsigned int i = 0; i < 2; ++i) {
        h[i] += b[i] * u + d[i] * v;
        if (!isfinite(h[i])) {
            return;
        }
#if HPM_AUDIO_NUM == HPM_NUM_Q31
        if (fabs(h[i]) > HPM_BIQUAD_WIDE_FULL_SCALE) {
            return;
        }
        h[i] = llround(h[i] * HPM_AUDIO_Q31_SCALE) / (double)HPM_AUDIO_Q31_SCALE;
#else
        h[i] = (float)h[i];
#endif
    }
    /*
     * Correct output histories after input-history quantization so the first
     * two zero-input outputs remain equal to the transferred TPT response.
     */
    h[2] = (next[2] * h[0] - next[3] * z0 - z1) / next[4];
    h[3] = (next[1] * h[0] + next[2] * h[1] - next[3] * h[2] - z0) / next[4];
    if (!isfinite(h[2]) || !isfinite(h[3])) {
        return;
    }
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    if (fabs(h[2]) > HPM_BIQUAD_WIDE_FULL_SCALE || fabs(h[3]) > HPM_BIQUAD_WIDE_FULL_SCALE) {
        return;
    }
    state->x1 = (int64_t)llround(h[0] * HPM_AUDIO_Q31_SCALE);
    state->x2 = (int64_t)llround(h[1] * HPM_AUDIO_Q31_SCALE);
    state->y1 = (int64_t)llround(h[2] * HPM_AUDIO_Q31_SCALE);
    state->y2 = (int64_t)llround(h[3] * HPM_AUDIO_Q31_SCALE);
    state->error = (int64_t)llround((h[2] - state->y1 / (double)HPM_AUDIO_Q31_SCALE) * HPM_AUDIO_Q58_SCALE);
    state->previous_error = (int64_t)llround((h[3] - state->y2 / (double)HPM_AUDIO_Q31_SCALE) * HPM_AUDIO_Q58_SCALE);
#else
    state->x1 = (float)h[0];
    state->x2 = (float)h[1];
    state->y1 = (float)h[2];
    state->y2 = (float)h[3];
    cs->side_hpf_low[0] = (float)(h[2] - state->y1);
    cs->side_hpf_low[1] = (float)(h[3] - state->y2);
#endif
}

hpm_audio_status_t hpm_cs_set_params(hpm_cs_t *cs, const hpm_cs_params_t *p)
{
    hpm_audio_status_t st;

    if (cs == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    st = cs_validate(p, cs->sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    {
        int was_enabled = cs->enable;
        int was_identity = cs->identity;
        int had_mid = cs->mid_shelf_on;
        int had_decorr = cs->decorrelate;
        int had_transient = cs->transient_protect;
        int had_reverb = cs->reverb_enable;
        hpm_cs_output_t old_output = cs->output;
        hpm_biquad_coef_t previous_side = cs->side_hpf;
        hpm_cs_mid_history_t previous_mid = cs_capture_mid(cs);
        hpm_cs_mid_history_t requested_mid;
        int mid_changed;

        cs_apply(cs, p);
        if (was_enabled && cs->enable && !was_identity && !cs->identity && memcmp(&previous_side, &cs->side_hpf, sizeof(previous_side))) {
            cs_migrate_side(cs, &previous_side);
        }
        requested_mid = cs_capture_mid(cs);
        mid_changed = cs_mid_coefficients_changed(&previous_mid, &requested_mid);
        if (was_enabled && cs->enable && had_mid && cs->mid_shelf_on && mid_changed) {
            if (cs->transition_position < cs->transition_length) {
                /* Coalesce rapid updates instead of discarding a live blend. */
                cs->transition_pending = requested_mid;
                cs->transition_pending_valid = 1;
                cs_restore_mid(cs, &previous_mid);
            } else {
                cs->transition_old = previous_mid;
                cs->transition_position = 0;
                cs->transition_length = (uint32_t)(cs->sample_rate * CS_FADE_MS * .001f + .5f);
                if (!cs->transition_length) {
                    cs->transition_length = 1;
                }
                cs_reset_filter(cs, 2, &cs->mid_shelf_state);
            }
        } else if (had_mid && cs->mid_shelf_on && !mid_changed) {
            cs->transition_pending_valid = 0;
        }
        if (!was_enabled || !cs->enable || !had_mid || !cs->mid_shelf_on) {
            cs->transition_position = cs->transition_length = 0;
            cs->transition_pending_valid = 0;
        }
        if (!was_enabled && cs->enable) {
            hpm_cs_reset(cs);
        } else {
            if (was_identity && !cs->identity) {
                cs_reset_widen(cs);
            } else {
                if (!had_mid && cs->mid_shelf_on) {
                    cs_reset_filter(cs, 2, &cs->mid_shelf_state);
                }
                if (!had_decorr && cs->decorrelate) {
                    cs_reset_decorr(cs);
                } else if (!had_transient && cs->transient_protect) {
                    cs->env_fast = cs->env_slow = 0;
                }
            }
            if (!had_reverb && cs->reverb_enable) {
                cs_reset_reverb(cs);
            }
            if (old_output != HPM_CS_OUT_HEADPHONE && cs->output == HPM_CS_OUT_HEADPHONE) {
                cs_reset_crossfeed(cs);
            }
        }
    }
    return HPM_AUDIO_STATUS_OK;
}

static void cs_reset_decorr(hpm_cs_t *cs)
{
    int k;
    for (k = 0; k < HPM_CS_AP_N; ++k) {
        cs_reset_filter(cs, 3 + k, &cs->ap_state[k]);
    }
    cs->env_fast = 0.0f;
    cs->env_slow = 0.0f;
}

static void cs_reset_widen(hpm_cs_t *cs)
{
    cs_reset_filter(cs, 0, &cs->side_hpf_state);
    cs_reset_filter(cs, 1, &cs->side_lpf_state);
    cs_reset_filter(cs, 2, &cs->mid_shelf_state);
    cs_reset_decorr(cs);
}

static void cs_reset_reverb(hpm_cs_t *cs)
{
    uint32_t i;
    for (i = 0; i < HPM_CS_ER_MAX_DELAY; ++i) {
        cs->er_buf_l[i] = 0.0f;
        cs->er_buf_r[i] = 0.0f;
    }
    cs->er_write_pos = 0;
    cs->damp_l = 0.0f;
    cs->damp_r = 0.0f;
}

static void cs_reset_crossfeed(hpm_cs_t *cs)
{
    uint32_t i;
    for (i = 0; i < HPM_CS_CF_LEN; ++i) {
        cs->cf_buf_l[i] = 0.0f;
        cs->cf_buf_r[i] = 0.0f;
    }
    cs->cf_pos = 0;
    cs->cf_lp_l = 0.0f;
    cs->cf_lp_r = 0.0f;
}

void hpm_cs_reset(hpm_cs_t *cs)
{
    if (cs->transition_pending_valid) {
        cs_restore_mid(cs, &cs->transition_pending);
    }
    cs->transition_position = cs->transition_length = 0;
    cs->transition_pending_valid = 0;
    cs_reset_widen(cs);
    cs_reset_reverb(cs);
    cs_reset_crossfeed(cs);
}

HPM_AUDIO_SAMPLE_INLINE float cs_transient_depth(hpm_cs_t *cs, float mag)
{
    float ratio, tp = 1.0f;

    cs->env_fast = cs->tp_fast_coef * (cs->env_fast - mag) + mag;
    cs->env_slow = cs->tp_slow_coef * (cs->env_slow - mag) + mag;
    ratio = cs->env_fast / (cs->env_slow + 5e-7f);
    if (ratio > 1.0f) {
        float tr = ratio - 1.0f;
        if (tr > 1.0f) {
            tr = 1.0f;
        }
        tp = 1.0f - tr;
    }
    return cs->decorr_depth * tp;
}

/*
 * Band-limit the side material of one chunk and blend in the decorrelated
 * copy. Runs the transient detector per sample. Equal-power weights do not
 * imply constant level when the dry and all-pass signals are correlated.
 */
#if HPM_AUDIO_NUM == HPM_NUM_Q31
static void cs_band_enhance(hpm_cs_t *cs, cs_side_sample_t *band, cs_side_sample_t *dec, uint32_t m)
{
    uint32_t i;
    int k;

    for (i = 0; i < m; ++i) {
        band[i] = cs_side_mul(band[i], cs->half);
    }
    hpm_biquad_block_wide(&cs->side_hpf, NULL, 27, &cs->side_wide[0], band, m);
    hpm_biquad_block_wide(&cs->side_lpf, NULL, 27, &cs->side_wide[1], band, m);

    if (!cs->decorrelate) {
        return;
    }

    for (i = 0; i < m; ++i) {
        dec[i] = band[i];
    }
    for (k = 0; k < HPM_CS_AP_N; ++k) {
        hpm_biquad_block_wide(&cs->ap[k], NULL, 27, &cs->side_wide[2 + k], dec, m);
    }

    if (cs->transient_protect) {
        for (i = 0; i < m; ++i) {
            float mag = (float)band[i] / HPM_AUDIO_Q31_SCALE;
            float d;
            hpm_coef_t a, b;
            mag = mag < 0.0f ? -mag : mag;
            d = cs_transient_depth(cs, mag);
            a = hpm_f2c(cs_cos_halfpi(d));
            b = hpm_f2c(cs_cos_halfpi(1.0f - d));
            band[i] = cs_side_mul(band[i], a) + cs_side_mul(dec[i], b);
        }
    } else {
        hpm_coef_t a = hpm_f2c(cs_cos_halfpi(cs->decorr_depth));
        hpm_coef_t b = hpm_f2c(cs_cos_halfpi(1.0f - cs->decorr_depth));
        for (i = 0; i < m; ++i) {
            band[i] = cs_side_mul(band[i], a) + cs_side_mul(dec[i], b);
        }
    }
}

#else
static void cs_band_enhance(hpm_cs_t *cs, hpm_sample_t *band, hpm_sample_t *dec, uint32_t m)
{
    uint32_t i;
    int k;

    for (i = 0; i < m; ++i) {
        band[i] = hpm_mul_coef(band[i], cs->half);
    }
    cs_filter_block(cs, 0, &cs->side_hpf, &cs->side_hpf_state, band, m);
    cs_filter_block(cs, 1, &cs->side_lpf, &cs->side_lpf_state, band, m);

    if (!cs->decorrelate) {
        return;
    }

    for (i = 0; i < m; ++i) {
        dec[i] = band[i];
    }
    for (k = 0; k < HPM_CS_AP_N; ++k) {
        cs_filter_block(cs, 3 + k, &cs->ap[k], &cs->ap_state[k], dec, m);
    }

    if (cs->transient_protect) {
        for (i = 0; i < m; ++i) {
            float mag = hpm_s2f(band[i]);
            float d, a, b;
            mag = mag < 0.0f ? -mag : mag;
            d = cs_transient_depth(cs, mag);
            a = hpm_f2c(cs_cos_halfpi(d));
            b = hpm_f2c(cs_cos_halfpi(1.0f - d));
            band[i] = hpm_add_sat(hpm_mul_coef(band[i], a), hpm_mul_coef(dec[i], b));
        }
    } else {
        hpm_coef_t a = hpm_f2c(cs_cos_halfpi(cs->decorr_depth));
        hpm_coef_t b = hpm_f2c(cs_cos_halfpi(1.0f - cs->decorr_depth));
        for (i = 0; i < m; ++i) {
            band[i] = hpm_add_sat(hpm_mul_coef(band[i], a), hpm_mul_coef(dec[i], b));
        }
    }
}

#endif

static hpm_acc_t cs_unboosted_accumulate(hpm_sample_t sample, hpm_coef_t coef)
{
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    return hpm__rshift_round_i64((int64_t)sample * coef, 3);
#else
    return hpm_acc_mac(hpm_acc_zero(), sample, coef);
#endif
}

static hpm_acc_t cs_guarded_side_accumulate(const hpm_cs_t *cs, cs_side_sample_t sample)
{
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    /*
     * Limit the wide side signal to +/-16 full scale. Split the Q58 product before rounding to
     * Q55.
     */
    const int64_t limit = 16 * HPM_AUDIO_Q31_SCALE;
    if (sample > limit) {
        sample = limit;
    } else if (sample < -limit) {
        sample = -limit;
    }
    int64_t high = sample / 8, low = sample - high * 8;
    return high * cs->side_boost + hpm__rshift_round_i64(low * cs->side_boost, 3);
#else
    return hpm_acc_mac(hpm_acc_zero(), sample, cs->side_boost);
#endif
}

static hpm_sample_t cs_store_output(const hpm_cs_t *cs, hpm_acc_t value)
{
    if (!cs->output_protect || cs->identity) {
#if HPM_AUDIO_NUM == HPM_NUM_Q31
        return hpm__sat_i32(hpm__rshift_round_i64(value, HPM_COEF_FRAC - 3));
#else
        return hpm_acc_result(value);
#endif
    }
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    int64_t wide = hpm__rshift_round_i64(value, HPM_COEF_FRAC - 3);
    int64_t scaled = hpm__rshift_round_i64(wide * cs->protect_scale, HPM_COEF_FRAC);
    int64_t x = hpm__sat_i32(scaled);
    int64_t square = (x * x) >> 31;
    return hpm__sat_i32(2 * x + (x < 0 ? square : -square));
#else
    float x = value * cs->protect_scale;
    x = fmaxf(-1.0f, fminf(1.0f, x));
    return x * (2.0f - fabsf(x));
#endif
}

static hpm_acc_t cs_mid_accumulate(const hpm_cs_t *cs, hpm_sample_t mid)
{
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    hpm_coef_t scale = cs->mid_shelf_on ? hpm_f2c(8.0f) : hpm_coef_one();
#else
    (void)cs;
    hpm_coef_t scale = hpm_coef_one();
#endif
    return cs_unboosted_accumulate(mid, scale);
}

/*
 * Widening stage: split, enhance the band-limited side, boost in-band only,
 * shelf the mid, recombine. L/R stay untouched until the combine step so the
 * original side can be recomputed exactly.
 */
static void cs_process_widen(hpm_cs_t *cs, hpm_sample_t *left, hpm_sample_t *right, uint32_t n)
{
    enum {
        CS_CHUNK = 128
    };
    hpm_sample_t mid_b[CS_CHUNK];
    cs_side_sample_t band_b[CS_CHUNK];
    cs_side_sample_t dec_b[CS_CHUNK];
    uint32_t off;
    uint32_t i;

    if (cs->identity) {
        return;
    }

    for (off = 0; off < n; off += CS_CHUNK) {
        uint32_t m = n - off;
        if (m > CS_CHUNK) {
            m = CS_CHUNK;
        }

        for (i = 0; i < m; ++i) {
            hpm_sample_t lh = hpm_mul_coef(left[off + i], cs->half);
            hpm_sample_t rh = hpm_mul_coef(right[off + i], cs->half);
            mid_b[i] = hpm_add_sat(lh, rh);
            band_b[i] = hpm_sub_sat(lh, rh);
        }

        cs_band_enhance(cs, band_b, dec_b, m);

        if (cs->mid_shelf_on) {
            cs_transition_mid(cs, mid_b, m);
        }

        for (i = 0; i < m; ++i) {
            hpm_sample_t lh = hpm_mul_coef(left[off + i], cs->half);
            hpm_sample_t rh = hpm_mul_coef(right[off + i], cs->half);
            hpm_sample_t side = hpm_sub_sat(lh, rh);
            /*
             * Keep the enhanced side wide until M/S recombination. Saturating
             * it first corrupts even the opposite, non-clipping channel.
             */
            hpm_acc_t side_out = cs_unboosted_accumulate(side, hpm_coef_one());
            hpm_acc_t mid = cs_mid_accumulate(cs, mid_b[i]);
#if HPM_AUDIO_NUM == HPM_NUM_Q31
            side_out += cs_guarded_side_accumulate(cs, band_b[i]);
#else
            side_out = hpm_acc_mac(side_out, band_b[i], cs->side_boost);
#endif
            left[off + i] = cs_store_output(cs, mid + side_out);
            right[off + i] = cs_store_output(cs, mid - side_out);
        }
    }
}

/*
 * Reverb: 6 fixed early taps + damped feedback tail in the same ring buffer.
 * Ring indices use conditional wrap (no modulo) on the per-sample path.
 */
static void cs_process_reverb(hpm_cs_t *cs, hpm_sample_t *left, hpm_sample_t *right, uint32_t n)
{
    float level = cs->reverb_level;
    float dry = 1.0f - level;
    uint32_t w = cs->er_write_pos;
    float damp_l = cs->damp_l;
    float damp_r = cs->damp_r;
    uint32_t i;
    int t;

    for (i = 0; i < n; ++i) {
        float in_l = hpm_s2f(left[i]);
        float in_r = hpm_s2f(right[i]);
        float wet_l = 0.0f;
        float wet_r = 0.0f;
        int32_t rd;

        /* Tail: read the loop tap, damp it, mix back into the write. */
        rd = (int32_t)w - (int32_t)cs->fb_delay;
        if (rd < 0) {
            rd += HPM_CS_ER_MAX_DELAY;
        }
        damp_l = cs->damp_coef * (damp_l - cs->er_buf_l[rd]) + cs->er_buf_l[rd];
        damp_r = cs->damp_coef * (damp_r - cs->er_buf_r[rd]) + cs->er_buf_r[rd];
        cs->er_buf_l[w] = in_l + cs->fb_gain * damp_l;
        cs->er_buf_r[w] = in_r + cs->fb_gain * damp_r;

        /* Early reflections: fixed pattern, alternating L/R for spread. */
        for (t = 0; t < HPM_CS_ER_TAPS; ++t) {
            float tap_l, tap_r;
            rd = (int32_t)w - (int32_t)cs->er_delays[t];
            if (rd < 0) {
                rd += HPM_CS_ER_MAX_DELAY;
            }
            tap_l = cs->er_buf_l[rd] * cs->er_gains[t];
            tap_r = cs->er_buf_r[rd] * cs->er_gains[t];
            if (t & 1) {
                wet_l += tap_r;
                wet_r += tap_l;
            } else {
                wet_l += tap_l;
                wet_r += tap_r;
            }
        }

        left[i] = hpm_f2s(dry * in_l + level * wet_l);
        right[i] = hpm_f2s(dry * in_r + level * wet_r);

        ++w;
        if (w == HPM_CS_ER_MAX_DELAY) {
            w = 0;
        }
    }

    cs->er_write_pos = w;
    cs->damp_l = damp_l;
    cs->damp_r = damp_r;
}

/*
 * Headphone crossfeed: L/R play as two virtual speakers at +/-30 deg; each
 * ear hears its own speaker directly plus the other speaker through an
 * interaural delay, a head-shadow one-pole and a contralateral gain.
 */
static void cs_process_crossfeed(hpm_cs_t *cs, hpm_sample_t *left, hpm_sample_t *right, uint32_t n)
{
    uint32_t pos = cs->cf_pos;
    float lp_l = cs->cf_lp_l;
    float lp_r = cs->cf_lp_r;
    uint32_t i;

    for (i = 0; i < n; ++i) {
        float in_l = hpm_s2f(left[i]);
        float in_r = hpm_s2f(right[i]);
        uint32_t rd = (pos + HPM_CS_CF_LEN - cs->cf_delay) & (HPM_CS_CF_LEN - 1);
        float del_l = cs->cf_buf_l[rd];
        float del_r = cs->cf_buf_r[rd];

        cs->cf_buf_l[pos] = in_l;
        cs->cf_buf_r[pos] = in_r;

        lp_l = cs->cf_lpf_coef * (lp_l - del_l) + del_l;
        lp_r = cs->cf_lpf_coef * (lp_r - del_r) + del_r;

        /* lp_l is the filtered left-speaker signal heard by the right ear. */
        left[i] = hpm_f2s(in_l + cs->cf_gain * lp_r);
        right[i] = hpm_f2s(in_r + cs->cf_gain * lp_l);

        pos = (pos + 1) & (HPM_CS_CF_LEN - 1);
    }

    cs->cf_pos = pos;
    cs->cf_lp_l = lp_l;
    cs->cf_lp_r = lp_r;
}

void hpm_cs_process_stereo(hpm_cs_t *cs, hpm_sample_t *left, hpm_sample_t *right, uint32_t n)
{
    if (!cs->enable) {
        return;
    }
    cs_process_widen(cs, left, right, n);
    if (cs->reverb_enable) {
        cs_process_reverb(cs, left, right, n);
    }
    if (cs->output == HPM_CS_OUT_HEADPHONE) {
        cs_process_crossfeed(cs, left, right, n);
    }
}

void hpm_cs_process_mono(hpm_cs_t *cs, const hpm_sample_t *x, hpm_sample_t *l, hpm_sample_t *r, uint32_t n)
{
    enum {
        CS_CHUNK = 128
    };
    hpm_sample_t mid_b[CS_CHUNK];
    cs_side_sample_t band_b[CS_CHUNK];
    cs_side_sample_t dec_b[CS_CHUNK];
    uint32_t off;
    uint32_t i;

    if (!cs->enable) {
        for (i = 0; i < n; ++i) {
            l[i] = x[i];
            r[i] = x[i];
        }
        return;
    }

    /*
     * Artificial width: the side material is synthesized from a decorrelated
     * copy of the input itself. Mono sum (L+R)/2 == processed mid holds.
     */
    for (off = 0; off < n; off += CS_CHUNK) {
        uint32_t m = n - off;
        if (m > CS_CHUNK) {
            m = CS_CHUNK;
        }

        for (i = 0; i < m; ++i) {
            mid_b[i] = x[off + i];
            band_b[i] = hpm_mul_coef(x[off + i], cs->half);
        }

        cs_band_enhance(cs, band_b, dec_b, m);

        if (cs->mid_shelf_on) {
            cs_transition_mid(cs, mid_b, m);
        }

        for (i = 0; i < m; ++i) {
            hpm_acc_t side = cs_guarded_side_accumulate(cs, band_b[i]);
            hpm_acc_t mid = cs_mid_accumulate(cs, mid_b[i]);
            l[off + i] = cs_store_output(cs, mid + side);
            r[off + i] = cs_store_output(cs, mid - side);
        }
    }

    if (cs->reverb_enable) {
        cs_process_reverb(cs, l, r, n);
    }
    if (cs->output == HPM_CS_OUT_HEADPHONE) {
        cs_process_crossfeed(cs, l, r, n);
    }
}
