/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_KERNEL_BIQUAD_H
#define HPM_AUDIO_KERNEL_BIQUAD_H

/*
 * Biquad IIR filter kernel (Direct Form I).
 *
 * Difference equation:
 * y[n] = b0*x[n] + b1*x[n-1] + b2*x[n-2] - a1*y[n-1] - a2*y[n-2]
 *
 * History is stored in the working sample format so the whole audio path runs
 * in the selected numeric backend. Coefficient design is done in float (RBJ
 * cookbook) and quantized once into the coefficient format.
 */

#include "hpm_num.h"
#include "response.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hpm_biquad_coef {
    hpm_coef_t b0;
    hpm_coef_t b1;
    hpm_coef_t b2;
    hpm_coef_t a1; /* feedback, subtracted in the difference equation */
    hpm_coef_t a2;
} hpm_biquad_coef_t;

/* Decode once for a batch of control-rate response queries. */
static inline hpm_response_coef_t hpm_biquad_response(const hpm_biquad_coef_t *c)
{
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    const double scale = (double)HPM_AUDIO_Q27_SCALE;
    hpm_response_coef_t out = { c->b0 / scale, c->b1 / scale, c->b2 / scale, c->a1 / scale, c->a2 / scale, HPM_RESPONSE_BIQUAD };
#else
    hpm_response_coef_t out = { hpm_c2f(c->b0), hpm_c2f(c->b1), hpm_c2f(c->b2), hpm_c2f(c->a1), hpm_c2f(c->a2), HPM_RESPONSE_BIQUAD };
#endif
    return out;
}

typedef struct hpm_biquad_state {
    hpm_sample_t x1;
    hpm_sample_t x2;
    hpm_sample_t y1;
    hpm_sample_t y2;
} hpm_biquad_state_t;

typedef struct hpm_biquad_runtime {
    hpm_coef_t b0;
    hpm_coef_t b1;
    hpm_coef_t b2;
    hpm_coef_t a1;
    hpm_coef_t a2;
    hpm_sample_t x1;
    hpm_sample_t x2;
    hpm_sample_t y1;
    hpm_sample_t y2;
} hpm_biquad_runtime_t;

typedef enum hpm_biquad_kind {
    HPM_BIQUAD_LOWPASS = 0,
    HPM_BIQUAD_HIGHPASS,
    HPM_BIQUAD_BANDPASS, /* constant 0 dB peak gain */
    HPM_BIQUAD_NOTCH,
    HPM_BIQUAD_PEAKING, /* parametric EQ band */
    HPM_BIQUAD_LOWSHELF,
    HPM_BIQUAD_HIGHSHELF,
    HPM_BIQUAD_ALLPASS
} hpm_biquad_kind_t;

static inline void hpm_biquad_state_reset(hpm_biquad_state_t *st)
{
    st->x1 = hpm_f2s(0.0f);
    st->x2 = hpm_f2s(0.0f);
    st->y1 = hpm_f2s(0.0f);
    st->y2 = hpm_f2s(0.0f);
}

static inline void hpm_biquad_runtime_begin(hpm_biquad_runtime_t *runtime, const hpm_biquad_coef_t *coef, const hpm_biquad_state_t *state)
{
    runtime->b0 = coef->b0;
    runtime->b1 = coef->b1;
    runtime->b2 = coef->b2;
    runtime->a1 = coef->a1;
    runtime->a2 = coef->a2;
    runtime->x1 = state->x1;
    runtime->x2 = state->x2;
    runtime->y1 = state->y1;
    runtime->y2 = state->y2;
}

static inline hpm_sample_t hpm_biquad_runtime_tick(hpm_biquad_runtime_t *runtime, hpm_sample_t input)
{
    hpm_acc_t acc = hpm_acc_zero();
    hpm_sample_t output;

    acc = hpm_acc_mac(acc, input, runtime->b0);
    acc = hpm_acc_mac(acc, runtime->x1, runtime->b1);
    acc = hpm_acc_mac(acc, runtime->x2, runtime->b2);
    acc = hpm_acc_msac(acc, runtime->y1, runtime->a1);
    acc = hpm_acc_msac(acc, runtime->y2, runtime->a2);
    output = hpm_acc_result(acc);
    runtime->x2 = runtime->x1;
    runtime->x1 = input;
    runtime->y2 = runtime->y1;
    runtime->y1 = output;
    return output;
}

static inline void hpm_biquad_runtime_end(const hpm_biquad_runtime_t *runtime, hpm_biquad_state_t *state)
{
    state->x1 = runtime->x1;
    state->x2 = runtime->x2;
    state->y1 = runtime->y1;
    state->y2 = runtime->y2;
}

static inline hpm_sample_t hpm_biquad_tick(const hpm_biquad_coef_t *c, hpm_biquad_state_t *st, hpm_sample_t x)
{
    hpm_biquad_runtime_t runtime;
    hpm_sample_t output;

    hpm_biquad_runtime_begin(&runtime, c, st);
    output = hpm_biquad_runtime_tick(&runtime, x);
    hpm_biquad_runtime_end(&runtime, st);
    return output;
}

void hpm_biquad_block(const hpm_biquad_coef_t *c, hpm_biquad_state_t *st, const hpm_sample_t *in, hpm_sample_t *out, uint32_t n);

/* Cascade of biquad sections applied in place over a mono block. */
void hpm_biquad_cascade_block(const hpm_biquad_coef_t *coefs, hpm_biquad_state_t *states, uint32_t nsections, hpm_sample_t *buf, uint32_t n);

/*
 * Float-domain coefficient design (RBJ audio EQ cookbook). Results are
 * normalized so a0 == 1, then quantized with hpm_f2c.
 *
 * gain_db is used by PEAKING / LOWSHELF / HIGHSHELF only.
 * q is the quality factor (>0). For LOWPASS/HIGHPASS a q of 0.7071 gives a
 * Butterworth response.
 */
void hpm_biquad_design(hpm_biquad_coef_t *out, hpm_biquad_kind_t kind, float sample_rate_hz, float freq_hz, float q, float gain_db);

/*
 * Scale feedforward coefficients before quantization, preserving poles.
 * The caller must account for numerator_scale in output gain and headroom.
 */
void hpm_biquad_design_scaled(hpm_biquad_coef_t *out, hpm_biquad_kind_t kind, float sample_rate_hz, float freq_hz, float q, float gain_db,
                              float numerator_scale);

/* Fill coefficients with a pass-through (unity) response. */
void hpm_biquad_design_bypass(hpm_biquad_coef_t *out);

/*
 * Evaluate the magnitude response (linear) of a float-domain coefficient set
 * at a given frequency. Uses de-quantized coefficients so it reflects what the
 * backend actually runs. Useful for frequency-response verification.
 */
float hpm_biquad_magnitude(const hpm_biquad_coef_t *c, float sample_rate_hz, float freq_hz);

#if HPM_AUDIO_NUM == HPM_NUM_Q31
/* Encode the Q46 residual of a coefficient relative to its Q27 base. */
static inline int32_t hpm_biquad_q46_residual(double value, hpm_coef_t base)
{
    return (int32_t)llround((value - (double)base / HPM_AUDIO_Q27_SCALE) * HPM_AUDIO_Q46_SCALE);
}

/*
 * Q31 fractional precision with wide signal history. Internal protection
 * bounds samples to +/-2^51 raw units (about +/-1048576 full scale).
 * Reset the whole state, including the two rounding-error histories.
 */
#define HPM_BIQUAD_WIDE_LIMIT (INT64_C(1) << 51)
#define HPM_BIQUAD_WIDE_FULL_SCALE (HPM_BIQUAD_WIDE_LIMIT / HPM_AUDIO_Q31_SCALE)
typedef struct hpm_biquad_wide_state {
    int64_t x1, x2, y1, y2;
    int64_t error, previous_error;
} hpm_biquad_wide_state_t;

static inline void hpm_biquad_wide_state_reset(hpm_biquad_wide_state_t *state)
{
    state->x1 = state->x2 = state->y1 = state->y2 = 0;
    state->error = state->previous_error = 0;
}

/*
 * Coefficients use Q27 base values and optional signed Q46/Q54 residuals.
 * coefficient_bits must be 27 with fraction=NULL, or 46/54 with residuals.
 * Input is clamped to the wide range; output histories saturate only there.
 * Returns 1 on success, 0 for invalid arguments without changing state/audio.
 */
int hpm_biquad_block_wide(const hpm_biquad_coef_t *coef, const int32_t fraction[5], unsigned int coefficient_bits, hpm_biquad_wide_state_t *state,
                          int64_t *buffer, uint32_t n);

/*
 * Same arithmetic with up to four additional signal fraction bits. The caller
 * scales input/history units; this function scales the integer protection limit
 * to retain the same physical headroom. Precision must remain fixed for the
 * lifetime of nonzero histories. Invalid precision leaves state/output unchanged.
 */
int hpm_biquad_block_wide_precision(const hpm_biquad_coef_t *coef, const int32_t fraction[5], unsigned int coefficient_bits, hpm_biquad_wide_state_t *state,
                                    int64_t *buffer, uint32_t n, unsigned int extra_signal_bits);

/*
 * Same RBJ design as hpm_biquad_design, with Q54 residual encoding.
 * Returns 1 when representable; 0 clears residuals (base coefficients remain
 * the ordinary design, or bypass for non-finite/invalid sample rate input).
 * Q54 encoding does not imply more precision than the double design itself.
 */
int hpm_biquad_design_q54(hpm_biquad_coef_t *out, int32_t fraction[5], hpm_biquad_kind_t kind, float sample_rate_hz, float freq_hz, float q, float gain_db);

/*
 * Error-feedback DF1 for low-level resonant filters. Reset both discarded
 * fractions alongside signal history. Saturation clears error history.
 */
void hpm_biquad_block_compensated(const hpm_biquad_coef_t *coef, hpm_biquad_state_t *state, int64_t *error, int64_t *previous_error, hpm_sample_t *buffer,
                                  uint32_t n);
/* Q4.27 coefficients plus signed Q46 residuals; same error-feedback state. */
void hpm_biquad_block_extended(const hpm_biquad_coef_t *coef, const int32_t fraction[5], hpm_biquad_state_t *state, int64_t *error, int64_t *previous_error,
                               hpm_sample_t *buffer, uint32_t n);

#endif

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_KERNEL_BIQUAD_H */
