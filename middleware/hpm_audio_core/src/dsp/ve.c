/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "ve.h"
#include "dsp_internal.h"

#include "kernel/gain.h"

#include <math.h>

#if HPM_AUDIO_NUM == HPM_NUM_Q31
#define VE_WORK_CHUNK 64
typedef int64_t ve_work_sample_t;
static float ve_work_s2f(ve_work_sample_t value)
{
    return (float)value / HPM_AUDIO_Q31_SCALE;
}
static ve_work_sample_t ve_work_f2s(float value)
{
    if (value >= (float)HPM_BIQUAD_WIDE_FULL_SCALE) {
        return HPM_BIQUAD_WIDE_LIMIT;
    }
    if (value <= -(float)HPM_BIQUAD_WIDE_FULL_SCALE) {
        return -HPM_BIQUAD_WIDE_LIMIT;
    }
    return llroundf(value * HPM_AUDIO_Q31_SCALE);
}
#else
#define VE_WORK_CHUNK 128
typedef float ve_work_sample_t;
static float ve_work_s2f(ve_work_sample_t value)
{
    return value;
}
static ve_work_sample_t ve_work_f2s(float value)
{
    return value;
}
#endif

static void ve_filter_state_reset(hpm_ve_filter_state_t *state)
{
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    hpm_biquad_wide_state_reset(state);
#else
    hpm_biquad_state_reset(state);
#endif
}

static void ve_design_filter(hpm_ve_t *ve, unsigned int stage, hpm_biquad_coef_t *coef, hpm_biquad_kind_t kind, float frequency, float q, float gain)
{
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    ve->filter_extended[stage] = 0;
    if (frequency < .01f * ve->sample_rate || q > 8) {
        ve->filter_extended[stage] = hpm_biquad_design_q54(coef, ve->filter_fraction[stage], kind, ve->sample_rate, frequency, q, gain);
        return;
    }
#else
    (void)stage;
#endif
    hpm_biquad_design(coef, kind, ve->sample_rate, frequency, q, gain);
}

static float one_pole_step(float time_ms, float sr)
{
    if (time_ms <= 0.0f) {
        return 1.0f;
    }
    float samples = time_ms * 0.001f * sr;
    /*
     * A positive sub-sample time constant still has a well-defined pole.
     * Only zero means instantaneous. Store the incremental weight using
     * expm1f so long time constants retain precision near a unit pole.
     */
    return -expm1f(-1.0f / samples);
}

static int ve_bool_ok(int value)
{
    return (value == 0) || (value == 1);
}

static hpm_audio_status_t ve_validate(const hpm_ve_params_t *p, float sample_rate)
{
    float nyquist;

    if ((p == NULL) || !isfinite(sample_rate) || (sample_rate < 1000.0f) || sample_rate >= DSP_UINT32_LIMIT_F) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (!ve_bool_ok(p->enable) || !ve_bool_ok(p->hpf_enable) || !ve_bool_ok(p->lpf_enable) || !ve_bool_ok(p->presence_enable) ||
        !ve_bool_ok(p->deesser_enable) || !ve_bool_ok(p->gate_enable) || !ve_bool_ok(p->comp_enable) || !ve_bool_ok(p->low_mips)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (!dsp_in_range(p->hpf_hz, 1.0f, 24000.0f) || !dsp_in_range(p->hpf_q, 0.05f, 50.0f) || !dsp_in_range(p->lpf_hz, 1.0f, 24000.0f) ||
        !dsp_in_range(p->lpf_q, 0.05f, 50.0f) || !dsp_in_range(p->filter_transition_ms, 0.0f, 1000.0f) || !dsp_in_range(p->presence_hz, 1.0f, 24000.0f) ||
        !dsp_in_range(p->presence_q, 0.05f, 50.0f) || !dsp_in_range(p->presence_db, -24.0f, 24.0f) || !dsp_in_range(p->deesser_hz, 1.0f, 24000.0f) ||
        !dsp_in_range(p->deesser_q, 0.05f, 50.0f) || !dsp_in_range(p->deesser_thresh_db, -120.0f, 0.0f) || !dsp_in_range(p->deesser_ratio, 1.0f, 100.0f) ||
        !dsp_in_range(p->deesser_attack_ms, 0.0f, 10000.0f) || !dsp_in_range(p->deesser_release_ms, 0.0f, 10000.0f) ||
        !dsp_in_range(p->gate_open_db, -120.0f, 0.0f) || !dsp_in_range(p->gate_close_db, -120.0f, 0.0f) || !dsp_in_range(p->gate_range_db, 0.0f, 120.0f) ||
        !dsp_in_range(p->gate_attack_ms, 0.0f, 10000.0f) || !dsp_in_range(p->gate_release_ms, 0.0f, 10000.0f) ||
        !dsp_in_range(p->gate_hold_ms, 0.0f, 10000.0f) ||
        !dsp_in_range(p->comp_thresh_db, -120.0f, 0.0f) || !dsp_in_range(p->comp_ratio, 1.0f, 100.0f) || !dsp_in_range(p->comp_attack_ms, 0.0f, 10000.0f) ||
        !dsp_in_range(p->comp_release_ms, 0.0f, 10000.0f) || !dsp_in_range(p->comp_makeup_db, -40.0f, 60.0f) || (p->gate_close_db > p->gate_open_db)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }

    nyquist = 0.5f * sample_rate;
    if (p->enable &&
        ((p->hpf_enable && (p->hpf_hz >= nyquist)) || (p->lpf_enable && (p->lpf_hz >= nyquist)) || (p->presence_enable && (p->presence_hz >= nyquist)) ||
         (p->deesser_enable && !p->low_mips && (p->deesser_hz >= nyquist)) || (p->hpf_enable && p->lpf_enable && (p->hpf_hz >= p->lpf_hz)))) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    return HPM_AUDIO_STATUS_OK;
}

void hpm_ve_params_default(hpm_ve_params_t *p)
{
    p->enable = 0;

    p->hpf_enable = 1;
    p->hpf_hz = 100.0f;
    p->hpf_q = 0.7071f;

    p->lpf_enable = 1;
    p->lpf_hz = 10000.0f;
    p->lpf_q = 0.7071f;

    p->filter_transition_ms = 500.0f;
    p->presence_enable = 1;
    p->presence_hz = 3000.0f;
    p->presence_q = 1.2f;
    p->presence_db = 4.0f;

    p->deesser_enable = 1;
    p->deesser_hz = 6500.0f;
    p->deesser_q = 2.0f;
    p->deesser_thresh_db = -20.0f;
    p->deesser_ratio = 4.0f;
    p->deesser_attack_ms = 1.0f;
    p->deesser_release_ms = 50.0f;

    p->gate_enable = 1;
    p->gate_open_db = -45.0f;
    p->gate_close_db = -51.0f;
    p->gate_range_db = 40.0f;
    p->gate_attack_ms = 0.5f;
    p->gate_release_ms = 80.0f;
    p->gate_hold_ms = 20.0f;

    p->comp_enable = 0;
    p->comp_thresh_db = -18.0f;
    p->comp_ratio = 3.0f;
    p->comp_attack_ms = 5.0f;
    p->comp_release_ms = 100.0f;
    p->comp_makeup_db = 3.0f;

    p->low_mips = 0;
}

#if HPM_AUDIO_NUM == HPM_NUM_Q31
/* The normalized band remains observable when the external EQ gain is zero. */
static void ve_design_presence_band(hpm_ve_t *ve, const hpm_ve_params_t *p)
{
    double amplitude = pow(10.0, p->presence_db / 40.0);
    double g = tan(HPM_AUDIO_PI * p->presence_hz / ve->sample_rate);
    double k = 1.0 / (p->presence_q * amplitude);
    double d = 1 + g * (g + k);
    double values[] = { k * g / d, 0, -k * g / d, 2 * (g * g - 1) / d, (1 - k * g + g * g) / d };
    int32_t encoded[5];
    for (unsigned int i = 0; i < 5; ++i) {
        encoded[i] = (int32_t)llround(values[i] * HPM_AUDIO_Q27_SCALE);
        ve->filter_fraction[2][i] = (int32_t)llround((values[i] - encoded[i] / (double)HPM_AUDIO_Q27_SCALE) * HPM_AUDIO_Q54_SCALE);
    }
    ve->presence_coef = (hpm_biquad_coef_t){ encoded[0], encoded[1], encoded[2], encoded[3], encoded[4] };
    ve->filter_extended[2] = p->presence_hz < .01f * ve->sample_rate || p->presence_q * amplitude > 8;
    ve->presence_mix_q27 = (int32_t)llround((amplitude * amplitude - 1) * HPM_AUDIO_Q27_SCALE);
}

static int64_t ve_presence_mix(int64_t dry, int64_t band, int32_t mix)
{
    int64_t high = band / HPM_AUDIO_Q27_SCALE;
    int64_t low = band - high * HPM_AUDIO_Q27_SCALE;
    int64_t value = dry + high * mix + hpm__rshift_round_i64(low * mix, 27);
    return value > HPM_BIQUAD_WIDE_LIMIT ? HPM_BIQUAD_WIDE_LIMIT : value < -HPM_BIQUAD_WIDE_LIMIT ? -HPM_BIQUAD_WIDE_LIMIT : value;
}
#endif

static void ve_apply(hpm_ve_t *ve, const hpm_ve_params_t *p)
{
    ve->enable = p->enable;
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    for (unsigned int stage = 0; stage < 3; ++stage) {
        ve->filter_extended[stage] = 0;
    }
#endif

    /* HPF */
    ve->hpf_enable = p->hpf_enable;
    if (p->enable && p->hpf_enable) {
        ve_design_filter(ve, 0, &ve->hpf_coef, HPM_BIQUAD_HIGHPASS, p->hpf_hz, p->hpf_q, 0.0f);
    }

    /* LPF */
    ve->lpf_enable = p->lpf_enable;
    if (p->enable && p->lpf_enable) {
        ve_design_filter(ve, 1, &ve->lpf_coef, HPM_BIQUAD_LOWPASS, p->lpf_hz, p->lpf_q, 0.0f);
    }

    /* Presence boost */
    ve->presence_enable = p->presence_enable;
    if (p->enable && p->presence_enable) {
#if HPM_AUDIO_NUM == HPM_NUM_Q31
        ve_design_presence_band(ve, p);
#else
        ve_design_filter(ve, 2, &ve->presence_coef, HPM_BIQUAD_PEAKING, p->presence_hz, p->presence_q, p->presence_db);
#endif
    }

#if HPM_AUDIO_NUM == HPM_NUM_F32
    if (p->enable && p->hpf_enable) {
        hpm_svf_design(&ve->filter_svf[0], tan(HPM_AUDIO_PI * p->hpf_hz / ve->sample_rate), 1.0 / p->hpf_q);
    }
    if (p->enable && p->lpf_enable) {
        hpm_svf_design(&ve->filter_svf[1], tan(HPM_AUDIO_PI * p->lpf_hz / ve->sample_rate), 1.0 / p->lpf_q);
    }
    if (p->enable && p->presence_enable) {
        double amplitude = pow(10.0, p->presence_db / 40.0);
        double k = 1.0 / (p->presence_q * amplitude);
        hpm_svf_design(&ve->filter_svf[2], tan(HPM_AUDIO_PI * p->presence_hz / ve->sample_rate), k);
        ve->presence_mix = (float)(k * (amplitude * amplitude - 1));
    }
#endif

    /* De-esser (skipped in low_mips mode) */
    ve->deesser_enable = p->enable && p->deesser_enable && !p->low_mips;
    if (ve->deesser_enable) {
        hpm_biquad_design(&ve->deesser_det_coef, HPM_BIQUAD_BANDPASS, ve->sample_rate, p->deesser_hz, p->deesser_q, 0.0f);
        {
            double g = tan(HPM_AUDIO_PI * p->deesser_hz / ve->sample_rate);
            double k = 1.0 / p->deesser_q;
#if HPM_AUDIO_NUM == HPM_NUM_Q31
            double d = 1 + g * g + k * g;
            double values[5] = { k * g / d, 0, -k * g / d, 2 * (g * g - 1) / d, (1 - k * g + g * g) / d };
            const hpm_biquad_coef_t *coef = &ve->deesser_det_coef;
            const int32_t base[5] = { coef->b0, coef->b1, coef->b2, coef->a1, coef->a2 };
            unsigned int i;
            ve->deesser_extended = g < .04 || g > 25;
            for (i = 0; i < 5; ++i) {
                ve->deesser_fraction[i] = ve->deesser_extended ? hpm_biquad_q46_residual(values[i], base[i]) : 0;
            }
#else
            hpm_svf_design(&ve->deesser_svf, g, k);
#endif
        }
        ve->deesser_thresh_lin = hpm_db_to_linear(p->deesser_thresh_db);
        ve->deesser_ratio = p->deesser_ratio;
        ve->deesser_exp = 1.0f - 1.0f / p->deesser_ratio;
        ve->deesser_att_coef = one_pole_step(p->deesser_attack_ms, ve->sample_rate);
        ve->deesser_rel_coef = one_pole_step(p->deesser_release_ms, ve->sample_rate);
    }

    /* Noise gate: close threshold never exceeds open threshold */
    ve->gate_enable = p->gate_enable;
    if (p->gate_enable) {
        ve->gate_open_lin = hpm_db_to_linear(p->gate_open_db);
        ve->gate_close_lin = hpm_db_to_linear(p->gate_close_db);
        ve->gate_range_lin = hpm_db_to_linear(-p->gate_range_db);
        ve->gate_att_coef = one_pole_step(p->gate_attack_ms, ve->sample_rate);
        ve->gate_rel_coef = one_pole_step(p->gate_release_ms, ve->sample_rate);
        ve->gate_hold_samples = p->gate_hold_ms * 0.001f * ve->sample_rate;
    }

    /* Compressor */
    ve->comp_enable = p->comp_enable;
    if (p->comp_enable) {
        ve->comp_thresh_lin = hpm_db_to_linear(p->comp_thresh_db);
        ve->comp_ratio = p->comp_ratio;
        ve->comp_exp = 1.0f - 1.0f / p->comp_ratio;
        ve->comp_att_coef = one_pole_step(p->comp_attack_ms, ve->sample_rate);
        ve->comp_rel_coef = one_pole_step(p->comp_release_ms, ve->sample_rate);
        ve->comp_makeup_lin = hpm_db_to_linear(p->comp_makeup_db);
    }
}

hpm_audio_status_t hpm_ve_init(hpm_ve_t *ve, const hpm_ve_params_t *p, float sample_rate)
{
    hpm_audio_status_t st;
    hpm_ve_params_t safe;

    if (ve == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    ve->sample_rate = (isfinite(sample_rate) && (sample_rate >= 1000.0f) && sample_rate < DSP_UINT32_LIMIT_F) ? sample_rate : 48000.0f;
    st = ve_validate(p, sample_rate);
    if (st == HPM_AUDIO_STATUS_OK) {
        ve->transition_target = *p;
        ve_apply(ve, p);
    } else {
        hpm_ve_params_default(&safe);
        safe.enable = 0;
        ve->transition_target = safe;
        ve_apply(ve, &safe);
    }
    hpm_ve_reset(ve);
    return st;
}

static void ve_reset_deesser(hpm_ve_t *ve, uint16_t c)
{
    ve_filter_state_reset(&ve->deesser_det_state[c]);
#if HPM_AUDIO_NUM == HPM_NUM_F32
    hpm_svf_reset(&ve->deesser_svf_state[c]);
#endif
    ve->deesser_env[c] = 0;
}

static void ve_reset_filter_history(hpm_ve_t *ve, unsigned int stage)
{
    uint16_t c;
    hpm_ve_filter_state_t *states = stage == 0 ? ve->hpf_state : stage == 1 ? ve->lpf_state : ve->presence_state;
    for (c = 0; c < HPM_MAX_CHANNELS; ++c) {
        ve_filter_state_reset(&states[c]);
#if HPM_AUDIO_NUM == HPM_NUM_F32
        hpm_svf_reset(&ve->filter_state[stage][c]);
#endif
    }
}

#if HPM_AUDIO_NUM == HPM_NUM_Q31
static void ve_decode_filter(const hpm_ve_t *ve, unsigned int stage, double values[5])
{
    const hpm_biquad_coef_t *c = stage == 0 ? &ve->hpf_coef : stage == 1 ? &ve->lpf_coef : &ve->presence_coef;
    const int32_t base[] = { c->b0, c->b1, c->b2, c->a1, c->a2 };
    for (unsigned int i = 0; i < 5; ++i) {
        values[i] = base[i] / (double)HPM_AUDIO_Q27_SCALE;
        if (ve->filter_extended[stage]) {
            values[i] += ve->filter_fraction[stage][i] / (double)HPM_AUDIO_Q54_SCALE;
        }
    }
}

static void ve_physical_section(const double *v, unsigned int stage, double *a, double *c)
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
    if (stage == 2) {
        c[0] = k / d;
        c[1] = -k * g / d;
    } else {
        c[0] = stage == 0 ? -(k + g) / d : g / d;
        c[1] = stage == 0 ? -1 / d : (1 + g * k) / d;
    }
}

static void ve_migrate_section(hpm_biquad_wide_state_t *state, const double *old, const double *next, unsigned int stage)
{
    const double scale = HPM_AUDIO_Q31_SCALE;
    double h[] = { state->x1 / scale, state->x2 / scale, state->y1 / scale, state->y2 / scale };
    double z0 = old[1] * h[0] + old[2] * h[1] - old[3] * h[2] - old[4] * h[3];
    double z1 = old[2] * h[0] - old[3] * z0 - old[4] * h[2];
    double a[4], c[2];
    ve_physical_section(old, stage, a, c);
    double d0 = c[0] * a[0] + c[1] * a[2];
    double d1 = c[0] * a[1] + c[1] * a[3];
    double determinant = c[0] * d1 - c[1] * d0;
    if (!isfinite(determinant) || fabs(determinant) < 1e-14) {
        return;
    }
    double s0 = (z0 * d1 - c[1] * z1) / determinant;
    double s1 = (c[0] * z1 - z0 * d0) / determinant;
    ve_physical_section(next, stage, a, c);
    z0 = c[0] * s0 + c[1] * s1;
    z1 = c[0] * (a[0] * s0 + a[1] * s1) + c[1] * (a[2] * s0 + a[3] * s1);

    /*
     * Match the next two zero-input outputs using a minimum-norm change
     * to all four histories. Solving only for y1/y2 is singular when a2=0.
     * VE uses wide histories and keeps the sample loop integer.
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
        if (!isfinite(h[i]) || h[i] < -HPM_BIQUAD_WIDE_FULL_SCALE || h[i] > HPM_BIQUAD_WIDE_FULL_SCALE) {
            return;
        }
    }
    state->x1 = (int64_t)llround(h[0] * scale);
    state->x2 = (int64_t)llround(h[1] * scale);
    state->y1 = (int64_t)llround(h[2] * scale);
    state->y2 = (int64_t)llround(h[3] * scale);
    state->error = state->previous_error = 0;
}
#endif

static hpm_audio_status_t ve_set_immediate(hpm_ve_t *ve, const hpm_ve_params_t *p)
{
    hpm_audio_status_t st;

    if (ve == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    st = ve_validate(p, ve->sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    {
        int reenable = !ve->enable && p->enable;
        int reset_hpf = !ve->hpf_enable && p->hpf_enable;
        int reset_lpf = !ve->lpf_enable && p->lpf_enable;
        int reset_presence = !ve->presence_enable && p->presence_enable;
        int reset_deesser = !ve->deesser_enable && p->enable && p->deesser_enable && !p->low_mips;
        int reset_gate = !ve->gate_enable && p->gate_enable;
        int reset_comp = !ve->comp_enable && p->comp_enable;
        uint16_t c;
#if HPM_AUDIO_NUM == HPM_NUM_Q31
        int active[] = { ve->enable && ve->hpf_enable && p->enable && p->hpf_enable, ve->enable && ve->lpf_enable && p->enable && p->lpf_enable,
                         ve->enable && ve->presence_enable && p->enable && p->presence_enable };
        double old[3][5];
        for (unsigned int stage = 0; stage < 3; ++stage) {
            if (active[stage]) {
                ve_decode_filter(ve, stage, old[stage]);
            }
        }
#endif
        ve_apply(ve, p);
#if HPM_AUDIO_NUM == HPM_NUM_Q31
        for (unsigned int stage = 0; stage < 3; ++stage) {
            if (!active[stage]) {
                continue;
            }
            double next[5];
            int changed = 0;
            ve_decode_filter(ve, stage, next);
            for (unsigned int i = 0; i < 5; ++i) {
                changed |= old[stage][i] != next[i];
            }
            if (changed) {
                hpm_ve_filter_state_t *states = stage == 0 ? ve->hpf_state : stage == 1 ? ve->lpf_state : ve->presence_state;
                for (c = 0; c < HPM_MAX_CHANNELS; ++c) {
                    ve_migrate_section(&states[c], old[stage], next, stage);
                }
            }
        }
#endif
        if (reenable) {
            hpm_ve_reset(ve);
        } else {
            if (reset_hpf) {
                ve_reset_filter_history(ve, 0);
            }
            if (reset_lpf) {
                ve_reset_filter_history(ve, 1);
            }
            if (reset_presence) {
                ve_reset_filter_history(ve, 2);
            }
            for (c = 0; c < HPM_MAX_CHANNELS; ++c) {
                if (reset_deesser) {
                    ve_reset_deesser(ve, c);
                }
                if (reset_gate) {
                    ve->gate_env[c] = 0;
                    ve->gate_hold_counter[c] = 0;
                    ve->gate_gain[c] = 1;
                    ve->gate_open[c] = 0;
                }
                if (reset_comp) {
                    ve->comp_env[c] = 0;
                }
            }
        }
    }
    return HPM_AUDIO_STATUS_OK;
}

static int ve_filter_request_equal(const hpm_ve_params_t *a, const hpm_ve_params_t *b)
{
    return a->hpf_hz == b->hpf_hz && a->hpf_q == b->hpf_q && a->lpf_hz == b->lpf_hz && a->lpf_q == b->lpf_q && a->presence_hz == b->presence_hz &&
           a->presence_q == b->presence_q && a->presence_db == b->presence_db;
}

static void ve_copy_filter_request(hpm_ve_params_t *a, const hpm_ve_params_t *b)
{
    a->hpf_hz = b->hpf_hz;
    a->hpf_q = b->hpf_q;
    a->lpf_hz = b->lpf_hz;
    a->lpf_q = b->lpf_q;
    a->presence_hz = b->presence_hz;
    a->presence_q = b->presence_q;
    a->presence_db = b->presence_db;
}

hpm_audio_status_t hpm_ve_set_params(hpm_ve_t *ve, const hpm_ve_params_t *p)
{
    if (ve == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    hpm_audio_status_t status = ve_validate(p, ve->sample_rate);
    if (status != HPM_AUDIO_STATUS_OK) {
        return status;
    }
    int immediate = !ve->enable || !p->enable || p->filter_transition_ms == 0 || ve->hpf_enable != p->hpf_enable || ve->lpf_enable != p->lpf_enable ||
                    ve->presence_enable != p->presence_enable;
    if (immediate) {
        ve->transition_target = ve->transition_origin = ve->transition_current = *p;
        ve->transition_remaining = ve->transition_countdown = 0;
        return ve_set_immediate(ve, p);
    }
    int changed = !ve_filter_request_equal(p, &ve->transition_target) || p->filter_transition_ms != ve->transition_target.filter_transition_ms;
    hpm_ve_params_t effective = *p;
    ve_copy_filter_request(&effective, &ve->transition_current);
    ve->transition_target = *p;
    ve->transition_current = effective;
    if (changed) {
        ve->transition_origin = effective;
        ve->transition_length = (uint32_t)ceil(p->filter_transition_ms * .001 * ve->sample_rate);
        ve->transition_remaining = ve->transition_length;
        ve->transition_countdown = 0;
    }
    return ve_set_immediate(ve, &effective);
}

static float ve_transition_log(float a, float b, double w)
{
    return (float)exp((1 - w) * log(a) + w * log(b));
}

static void ve_transition_update(hpm_ve_t *ve)
{
    double w = (double)(ve->transition_length - ve->transition_remaining + 1) / ve->transition_length;
    hpm_ve_params_t next = ve->transition_target;
    const hpm_ve_params_t *a = &ve->transition_origin;
    const hpm_ve_params_t *b = &ve->transition_target;
    if (ve->transition_remaining > 1) {
        next.hpf_hz = ve_transition_log(a->hpf_hz, b->hpf_hz, w);
        next.lpf_hz = ve_transition_log(a->lpf_hz, b->lpf_hz, w);
        next.presence_hz = ve_transition_log(a->presence_hz, b->presence_hz, w);
        next.hpf_q = ve_transition_log(a->hpf_q, b->hpf_q, w);
        next.lpf_q = ve_transition_log(a->lpf_q, b->lpf_q, w);
        next.presence_q = ve_transition_log(a->presence_q, b->presence_q, w);
        next.presence_db = (float)((1 - w) * a->presence_db + w * b->presence_db);
    }
    (void)ve_set_immediate(ve, &next);
    ve->transition_current = next;
    ve->transition_countdown = ve->transition_interval;
}

void hpm_ve_reset(hpm_ve_t *ve)
{
    uint16_t c;
    ve_apply(ve, &ve->transition_target);
    ve->transition_current = ve->transition_origin = ve->transition_target;
    ve->transition_length = ve->transition_remaining = 0;
    ve->transition_countdown = 0;
    ve->transition_interval = (uint32_t)ceil(ve->sample_rate / 750.0);
    for (c = 0; c < HPM_MAX_CHANNELS; ++c) {
        ve_filter_state_reset(&ve->hpf_state[c]);
        ve_filter_state_reset(&ve->lpf_state[c]);
        ve_filter_state_reset(&ve->presence_state[c]);
        ve_reset_deesser(ve, c);
#if HPM_AUDIO_NUM == HPM_NUM_F32
        for (unsigned int stage = 0; stage < 3; ++stage) {
            hpm_svf_reset(&ve->filter_state[stage][c]);
        }
#endif
        ve->gate_env[c] = 0.0f;
        ve->gate_hold_counter[c] = 0.0f;
        ve->gate_gain[c] = 1.0f;
        ve->gate_open[c] = 0;
        ve->comp_env[c] = 0.0f;
    }
}

static void ve_filter_block(hpm_ve_t *ve, unsigned int stage, uint16_t ch, const hpm_biquad_coef_t *coef, hpm_ve_filter_state_t *state, ve_work_sample_t *buf,
                            uint32_t n)
{
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    (void)ch;
    const int32_t *fraction = ve->filter_extended[stage] ? ve->filter_fraction[stage] : NULL;
    if (stage == 2) {
        int64_t dry[VE_WORK_CHUNK];
        for (uint32_t i = 0; i < n; ++i) {
            dry[i] = buf[i];
        }
        (void)hpm_biquad_block_wide(coef, fraction, fraction != NULL ? 54 : 27, state, buf, n);
        for (uint32_t i = 0; i < n; ++i) {
            buf[i] = ve_presence_mix(dry[i], buf[i], ve->presence_mix_q27);
        }
    } else {
        (void)hpm_biquad_block_wide(coef, fraction, fraction != NULL ? 54 : 27, state, buf, n);
    }
#else
    (void)coef;
    (void)state;
    for (uint32_t i = 0; i < n; ++i) {
        float x = buf[i], low, band;
        hpm_svf_tick(&ve->filter_svf[stage], &ve->filter_state[stage][ch], x, &low, &band);
        buf[i] = stage == 0 ? x - ve->filter_svf[stage].k * band - low : stage == 1 ? low : x + ve->presence_mix * band;
    }
#endif
}

HPM_AUDIO_SAMPLE_INLINE float ve_smooth_step(float current, float target, float rising_weight, float falling_weight)
{
    float weight = (target > current) ? rising_weight : falling_weight;
    return current + weight * (target - current);
}

HPM_AUDIO_SAMPLE_INLINE float ve_compression_gain(float envelope, float threshold, float exponent)
{
    if (envelope > threshold) {
        return powf(threshold / envelope, exponent);
    }
    return 1.0f;
}

static void ve_process_work_channel(hpm_ve_t *ve, uint16_t ch, ve_work_sample_t *buf, uint32_t n)
{
    uint32_t i;

    /* Stage 1: High-pass filter */
    if (ve->hpf_enable) {
        ve_filter_block(ve, 0, ch, &ve->hpf_coef, &ve->hpf_state[ch], buf, n);
    }

    /* Stage 2: Low-pass filter */
    if (ve->lpf_enable) {
        ve_filter_block(ve, 1, ch, &ve->lpf_coef, &ve->lpf_state[ch], buf, n);
    }

    /* Stage 3: Presence boost */
    if (ve->presence_enable) {
        ve_filter_block(ve, 2, ch, &ve->presence_coef, &ve->presence_state[ch], buf, n);
    }

    /*
     * Stage 4: De-esser (band-triggered, full-band attenuation). The
     * bandpass filter only feeds the detector; the computed gain applies
     * to the unfiltered full-band signal. Run the independent detector
     * filter by block, then preserve the envelope/gain sample order.
     */
    if (ve->deesser_enable) {
        enum {
            VE_CHUNK = VE_WORK_CHUNK
        };
        ve_work_sample_t det[VE_CHUNK];
        uint32_t off;
        for (off = 0; off < n; off += VE_CHUNK) {
            uint32_t m = n - off;
            if (m > VE_CHUNK) {
                m = VE_CHUNK;
            }
            for (i = 0; i < m; ++i) {
                det[i] = buf[off + i];
            }
#if HPM_AUDIO_NUM == HPM_NUM_Q31
            const int32_t *fraction = ve->deesser_extended ? ve->deesser_fraction : NULL;
            (void)hpm_biquad_block_wide(&ve->deesser_det_coef, fraction, fraction != NULL ? 46 : 27, &ve->deesser_det_state[ch], det, m);
#else
            for (i = 0; i < m; ++i) {
                float low, band;
                hpm_svf_tick(&ve->deesser_svf, &ve->deesser_svf_state[ch], det[i], &low, &band);
                det[i] = ve->deesser_svf.k * band;
            }
#endif
            for (i = 0; i < m; ++i) {
                float x = ve_work_s2f(buf[off + i]);
                float det_level = ve_work_s2f(det[i]);
                det_level = det_level < 0.0f ? -det_level : det_level;

                /* Envelope follower on the detected band */
                ve->deesser_env[ch] = ve_smooth_step(ve->deesser_env[ch], det_level, ve->deesser_att_coef, ve->deesser_rel_coef);

                /* Gain computation: compress only above threshold */
                float gain = ve_compression_gain(ve->deesser_env[ch], ve->deesser_thresh_lin, ve->deesser_exp);
                buf[off + i] = ve_work_f2s(x * gain);
            }
        }
    }

    /* Stage 5: Noise gate (hysteresis: separate open/close thresholds) */
    if (ve->gate_enable) {
        for (i = 0; i < n; ++i) {
            float x = ve_work_s2f(buf[i]);
            float level = x < 0.0f ? -x : x;

            /* Peak envelope for gate detection */
            ve->gate_env[ch] = ve_smooth_step(ve->gate_env[ch], level, 1.0f, ve->gate_rel_coef);

            float target_gain;
            if (ve->gate_open[ch]) {
                if (ve->gate_env[ch] >= ve->gate_close_lin) {
                    target_gain = 1.0f;
                    ve->gate_hold_counter[ch] = ve->gate_hold_samples;
                } else if (ve->gate_hold_counter[ch] > 0.0f) {
                    target_gain = 1.0f;
                    ve->gate_hold_counter[ch] -= 1.0f;
                } else {
                    ve->gate_open[ch] = 0;
                    target_gain = ve->gate_range_lin;
                }
            } else {
                if (ve->gate_env[ch] >= ve->gate_open_lin) {
                    ve->gate_open[ch] = 1;
                    ve->gate_hold_counter[ch] = ve->gate_hold_samples;
                    target_gain = 1.0f;
                } else {
                    target_gain = ve->gate_range_lin;
                }
            }

            /*
             * Smooth gain transition: attack opens the gate (gain rises),
             * release closes it (gain falls).
             */
            ve->gate_gain[ch] = ve_smooth_step(ve->gate_gain[ch], target_gain, ve->gate_att_coef, ve->gate_rel_coef);

            buf[i] = ve_work_f2s(x * ve->gate_gain[ch]);
        }
    }

    /* Stage 6: Compressor */
    if (ve->comp_enable) {
        for (i = 0; i < n; ++i) {
            float x = ve_work_s2f(buf[i]);
            float level = x < 0.0f ? -x : x;

            ve->comp_env[ch] = ve_smooth_step(ve->comp_env[ch], level, ve->comp_att_coef, ve->comp_rel_coef);

            float gain = ve_compression_gain(ve->comp_env[ch], ve->comp_thresh_lin, ve->comp_exp);
            gain *= ve->comp_makeup_lin;
            buf[i] = ve_work_f2s(x * gain);
        }
    }
}

static void ve_process_channel(hpm_ve_t *ve, uint16_t ch, hpm_sample_t *buffer, uint32_t n)
{
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    ve_work_sample_t wide[VE_WORK_CHUNK];
    for (uint32_t off = 0; off < n; off += VE_WORK_CHUNK) {
        uint32_t count = n - off < VE_WORK_CHUNK ? n - off : VE_WORK_CHUNK;
        for (uint32_t i = 0; i < count; ++i) {
            wide[i] = buffer[off + i];
        }
        ve_process_work_channel(ve, ch, wide, count);
        for (uint32_t i = 0; i < count; ++i) {
            buffer[off + i] = hpm__sat_i32(wide[i]);
        }
    }
#else
    ve_process_work_channel(ve, ch, buffer, n);
#endif
}

static void ve_process_immediate(hpm_ve_t *ve, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n)
{
    uint16_t c;
    if (!ve->enable) {
        return;
    }
    if (channels > HPM_MAX_CHANNELS) {
        channels = HPM_MAX_CHANNELS;
    }
    for (c = 0; c < channels; ++c) {
        ve_process_channel(ve, c, ch_bufs[c], n);
    }
}

void hpm_ve_process(hpm_ve_t *ve, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n)
{
    if (!ve->enable || !channels || !n) {
        return;
    }
    if (channels > HPM_MAX_CHANNELS) {
        channels = HPM_MAX_CHANNELS;
    }
    uint32_t offset = 0;
    while (offset < n) {
        uint32_t count = n - offset;
        if (ve->transition_remaining) {
            if (!ve->transition_countdown || ve->transition_remaining == 1) {
                ve_transition_update(ve);
            }
            if (count > ve->transition_countdown) {
                count = ve->transition_countdown;
            }
            uint32_t until_final = ve->transition_remaining > 1 ? ve->transition_remaining - 1 : 1;
            if (count > until_final) {
                count = until_final;
            }
        }
        hpm_sample_t *at[HPM_MAX_CHANNELS];
        for (uint16_t c = 0; c < channels; ++c) {
            at[c] = ch_bufs[c] + offset;
        }
        ve_process_immediate(ve, at, channels, count);
        if (ve->transition_remaining) {
            ve->transition_remaining -= count;
            ve->transition_countdown -= count;
        }
        offset += count;
    }
}
