/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "biquad.h"

#include <math.h>
#include <stddef.h>

#ifndef HPM_PI
#define HPM_PI HPM_AUDIO_PI
#endif

/* Do not discard Q4.27 coefficient bits through an intermediate float. */
static hpm_coef_t design_coef(double value)
{
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    double scaled = value * (double)HPM_AUDIO_Q27_SCALE;
    if (scaled >= INT32_MAX) {
        return INT32_MAX;
    }
    if (scaled <= INT32_MIN) {
        return INT32_MIN;
    }
    return (hpm_coef_t)(scaled >= 0 ? scaled + 0.5 : scaled - 0.5);
#else
    return (float)value;
#endif
}

void hpm_biquad_block(const hpm_biquad_coef_t *c, hpm_biquad_state_t *st, const hpm_sample_t *in, hpm_sample_t *out, uint32_t n)
{
    hpm_biquad_runtime_t runtime;
    uint32_t i;

    hpm_biquad_runtime_begin(&runtime, c, st);
    for (i = 0; i < n; ++i) {
        out[i] = hpm_biquad_runtime_tick(&runtime, in[i]);
    }
    hpm_biquad_runtime_end(&runtime, st);
}

void hpm_biquad_cascade_block(const hpm_biquad_coef_t *coefs, hpm_biquad_state_t *states, uint32_t nsections, hpm_sample_t *buf, uint32_t n)
{
    uint32_t s;
    for (s = 0; s < nsections; ++s) {
        hpm_biquad_block(&coefs[s], &states[s], buf, buf, n);
    }
}

/*
 * RBJ cookbook coefficients. Everything is computed in double precision and
 * normalized so a0 == 1 before quantization.
 */
static int biquad_design_internal(hpm_biquad_coef_t *out, hpm_biquad_kind_t kind, float sample_rate_hz, float freq_hz, float q, float gain_db,
                                  float numerator_scale, int32_t *fraction)
{
    double fs = (double)sample_rate_hz;
    double f0 = (double)freq_hz;
    double qf = (double)q;

    if (fs <= 0.0) {
        hpm_biquad_design_bypass(out);
        return 0;
    }
    if (f0 <= 0.0) {
        f0 = 1.0;
    }
    if (f0 > fs * 0.5) {
        f0 = fs * 0.5;
    }
    if (qf <= 1e-6) {
        qf = 0.7071067811865476;
    }

    double w0 = 2.0 * HPM_PI * f0 / fs;
    double cw = cos(w0);
    double sw = sin(w0);
    double alpha = sw / (2.0 * qf);
    double A = pow(10.0, (double)gain_db / 40.0);

    double b0 = 1.0, b1 = 0.0, b2 = 0.0;
    double a0 = 1.0, a1 = 0.0, a2 = 0.0;

    switch (kind) {
    case HPM_BIQUAD_LOWPASS:
        b0 = (1.0 - cw) * 0.5;
        b1 = 1.0 - cw;
        b2 = (1.0 - cw) * 0.5;
        a0 = 1.0 + alpha;
        a1 = -2.0 * cw;
        a2 = 1.0 - alpha;
        break;
    case HPM_BIQUAD_HIGHPASS:
        b0 = (1.0 + cw) * 0.5;
        b1 = -(1.0 + cw);
        b2 = (1.0 + cw) * 0.5;
        a0 = 1.0 + alpha;
        a1 = -2.0 * cw;
        a2 = 1.0 - alpha;
        break;
    case HPM_BIQUAD_BANDPASS:
        b0 = alpha;
        b1 = 0.0;
        b2 = -alpha;
        a0 = 1.0 + alpha;
        a1 = -2.0 * cw;
        a2 = 1.0 - alpha;
        break;
    case HPM_BIQUAD_NOTCH:
        b0 = 1.0;
        b1 = -2.0 * cw;
        b2 = 1.0;
        a0 = 1.0 + alpha;
        a1 = -2.0 * cw;
        a2 = 1.0 - alpha;
        break;
    case HPM_BIQUAD_ALLPASS:
        b0 = 1.0 - alpha;
        b1 = -2.0 * cw;
        b2 = 1.0 + alpha;
        a0 = 1.0 + alpha;
        a1 = -2.0 * cw;
        a2 = 1.0 - alpha;
        break;
    case HPM_BIQUAD_PEAKING:
        b0 = 1.0 + alpha * A;
        b1 = -2.0 * cw;
        b2 = 1.0 - alpha * A;
        a0 = 1.0 + alpha / A;
        a1 = -2.0 * cw;
        a2 = 1.0 - alpha / A;
        break;
    case HPM_BIQUAD_LOWSHELF: {
        double sq = 2.0 * sqrt(A) * alpha;
        b0 = A * ((A + 1.0) - (A - 1.0) * cw + sq);
        b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cw);
        b2 = A * ((A + 1.0) - (A - 1.0) * cw - sq);
        a0 = (A + 1.0) + (A - 1.0) * cw + sq;
        a1 = -2.0 * ((A - 1.0) + (A + 1.0) * cw);
        a2 = (A + 1.0) + (A - 1.0) * cw - sq;
        break;
    }
    case HPM_BIQUAD_HIGHSHELF: {
        double sq = 2.0 * sqrt(A) * alpha;
        b0 = A * ((A + 1.0) + (A - 1.0) * cw + sq);
        b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cw);
        b2 = A * ((A + 1.0) + (A - 1.0) * cw - sq);
        a0 = (A + 1.0) - (A - 1.0) * cw + sq;
        a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cw);
        a2 = (A + 1.0) - (A - 1.0) * cw - sq;
        break;
    }
    default:
        hpm_biquad_design_bypass(out);
        return 0;
    }

    double inv_a0 = 1.0 / a0;
    const double values[5] = { b0 * inv_a0 * numerator_scale, b1 * inv_a0 * numerator_scale, b2 * inv_a0 * numerator_scale, a1 * inv_a0, a2 * inv_a0 };
    out->b0 = design_coef(values[0]);
    out->b1 = design_coef(values[1]);
    out->b2 = design_coef(values[2]);
    out->a1 = design_coef(values[3]);
    out->a2 = design_coef(values[4]);
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    if (fraction != NULL) {
        const int32_t base[5] = { out->b0, out->b1, out->b2, out->a1, out->a2 };
        int32_t residual[5];
        for (unsigned int i = 0; i < 5; ++i) {
            double value = (values[i] - base[i] / (double)HPM_AUDIO_Q27_SCALE) * HPM_AUDIO_Q54_SCALE;
            if (!isfinite(value) || value < INT32_MIN || value > INT32_MAX) {
                return 0;
            }
            residual[i] = (int32_t)llround(value);
        }
        for (unsigned int i = 0; i < 5; ++i) {
            fraction[i] = residual[i];
        }
    }
#else
    (void)fraction;
#endif
    return 1;
}

void hpm_biquad_design_scaled(hpm_biquad_coef_t *out, hpm_biquad_kind_t kind, float sample_rate_hz, float freq_hz, float q, float gain_db,
                              float numerator_scale)
{
    (void)biquad_design_internal(out, kind, sample_rate_hz, freq_hz, q, gain_db, numerator_scale, NULL);
}

#if HPM_AUDIO_NUM == HPM_NUM_Q31
int hpm_biquad_design_q54(hpm_biquad_coef_t *out, int32_t fraction[5], hpm_biquad_kind_t kind, float sample_rate_hz, float freq_hz, float q, float gain_db)
{
    if (out == NULL || fraction == NULL) {
        return 0;
    }
    for (unsigned int i = 0; i < 5; ++i) {
        fraction[i] = 0;
    }
    if (!isfinite(sample_rate_hz) || sample_rate_hz <= 0 || !isfinite(freq_hz) || !isfinite(q) || !isfinite(gain_db)) {
        hpm_biquad_design_bypass(out);
        return 0;
    }
    return biquad_design_internal(out, kind, sample_rate_hz, freq_hz, q, gain_db, 1, fraction);
}
#endif

void hpm_biquad_design(hpm_biquad_coef_t *out, hpm_biquad_kind_t kind, float sample_rate_hz, float freq_hz, float q, float gain_db)
{
    hpm_biquad_design_scaled(out, kind, sample_rate_hz, freq_hz, q, gain_db, 1.0f);
}

void hpm_biquad_design_bypass(hpm_biquad_coef_t *out)
{
    out->b0 = hpm_f2c(1.0f);
    out->b1 = hpm_f2c(0.0f);
    out->b2 = hpm_f2c(0.0f);
    out->a1 = hpm_f2c(0.0f);
    out->a2 = hpm_f2c(0.0f);
}

float hpm_biquad_magnitude(const hpm_biquad_coef_t *c, float sample_rate_hz, float freq_hz)
{
    hpm_response_phase_t phase = hpm_response_phase(sample_rate_hz, freq_hz);
    hpm_response_coef_t response = hpm_biquad_response(c);
    return hpm_response_magnitude(&response, &phase);
}

#if HPM_AUDIO_NUM == HPM_NUM_Q31
void hpm_biquad_block_compensated(const hpm_biquad_coef_t *coef, hpm_biquad_state_t *state, int64_t *error_state, int64_t *previous_error_state,
                                  hpm_sample_t *buf, uint32_t n)
{
    /*
     * Feed the two discarded fractions through the denominator polynomial.
     * The resulting noise transfer is unity instead of 1/A(z), so resonant
     * poles cannot amplify output rounding. No floating-point audio math.
     */
    {
        hpm_biquad_runtime_t r;
        int64_t error = *error_state;
        int64_t prev = *previous_error_state;
        uint32_t i;
        hpm_biquad_runtime_begin(&r, coef, state);
        for (i = 0; i < n; ++i) {
            hpm_sample_t x = buf[i];
            int64_t acc = (int64_t)x * r.b0 + (int64_t)r.x1 * r.b1 + (int64_t)r.x2 * r.b2 - (int64_t)r.y1 * r.a1 - (int64_t)r.y2 * r.a2 -
                          hpm__rshift_round_i64((int64_t)r.a1 * error + (int64_t)r.a2 * prev, HPM_COEF_FRAC);
            hpm_sample_t y = hpm_acc_result(acc);
            prev = error;
            error = (y == INT32_MIN || y == INT32_MAX) ? 0 : acc - (int64_t)y * HPM_AUDIO_Q27_SCALE;
            if (y == INT32_MIN || y == INT32_MAX) {
                prev = 0;
            }
            r.x2 = r.x1;
            r.x1 = x;
            r.y2 = r.y1;
            r.y1 = y;
            buf[i] = y;
        }
        *error_state = error;
        *previous_error_state = prev;
        hpm_biquad_runtime_end(&r, state);
    }
}
/*
 * Split product keeps 46 coefficient bits without a 128-bit accumulator.
 * The result retains the standard Q27 fraction used by the error feedback.
 */
static int64_t precise_product(int32_t sample, int32_t base, int32_t fraction)
{
    return (int64_t)sample * base + hpm__rshift_round_i64((int64_t)sample * fraction, 19);
}

void hpm_biquad_block_extended(const hpm_biquad_coef_t *coef, const int32_t fraction[5], hpm_biquad_state_t *state, int64_t *error_state,
                               int64_t *previous_error_state, hpm_sample_t *buffer, uint32_t n)
{
    hpm_biquad_runtime_t r;
    const int32_t *f = fraction;
    int64_t error = *error_state;
    int64_t previous = *previous_error_state;
    hpm_biquad_runtime_begin(&r, coef, state);
    for (uint32_t i = 0; i < n; ++i) {
        int32_t x = buffer[i];
        int64_t acc = precise_product(x, r.b0, f[0]) + precise_product(r.x1, r.b1, f[1]) + precise_product(r.x2, r.b2, f[2]) -
                      precise_product(r.y1, r.a1, f[3]) - precise_product(r.y2, r.a2, f[4]) -
                      hpm__rshift_round_i64(precise_product((int32_t)error, r.a1, f[3]) + precise_product((int32_t)previous, r.a2, f[4]), HPM_COEF_FRAC);
        int32_t y = hpm_acc_result(acc);
        previous = error;
        error = acc - (int64_t)y * HPM_AUDIO_Q27_SCALE;
        if (y == INT32_MIN || y == INT32_MAX) {
            error = previous = 0;
        }
        r.x2 = r.x1;
        r.x1 = x;
        r.y2 = r.y1;
        r.y1 = y;
        buffer[i] = y;
    }
    *error_state = error;
    *previous_error_state = previous;
    hpm_biquad_runtime_end(&r, state);
}
#endif
