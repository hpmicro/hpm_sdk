/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_KERNEL_HPM_NUM_H
#define HPM_AUDIO_KERNEL_HPM_NUM_H

/*
 * Shared arithmetic for the selected backend. F32 uses floating-point samples and
 * coefficients. Q31 uses signed Q1.31 samples, fixed-point coefficients and 64-bit
 * accumulators.
 */

#include "constants.h"

#include <math.h>

/* Keep shared per-sample operations inline in unoptimized builds as well. */
#if defined(__GNUC__)
#define HPM_AUDIO_SAMPLE_INLINE static inline __attribute__((always_inline))
#else
#define HPM_AUDIO_SAMPLE_INLINE static inline
#endif

#define HPM_NUM_F32 0
#define HPM_NUM_Q31 1

#ifndef HPM_AUDIO_NUM
#define HPM_AUDIO_NUM HPM_NUM_F32
#endif

/*
 * Validate tokens too: an obsolete/unknown symbolic selector must not
 * silently evaluate to zero (F32) in a preprocessor comparison.
 */
#define HPM_NUM_VALID_0     1
#define HPM_NUM_VALID_1     1
#define HPM_NUM_JOIN_(a, b) a##b
#define HPM_NUM_JOIN(a, b)  HPM_NUM_JOIN_(a, b)
#if !HPM_NUM_JOIN(HPM_NUM_VALID_, HPM_AUDIO_NUM)
#error "Unsupported HPM_AUDIO_NUM: select HPM_NUM_F32 or HPM_NUM_Q31"
#endif
#undef HPM_NUM_JOIN
#undef HPM_NUM_JOIN_
#undef HPM_NUM_VALID_0
#undef HPM_NUM_VALID_1

#ifdef __cplusplus
extern "C" {
#endif

/* ---- shared integer saturation / rounding helpers ---- */

static inline int32_t hpm__sat_i32(int64_t v)
{
    if (v > (int64_t)INT32_MAX) {
        return INT32_MAX;
    }
    if (v < (int64_t)INT32_MIN) {
        return INT32_MIN;
    }
    return (int32_t)v;
}

/* Arithmetic right shift with round-to-nearest bias. */
static inline int64_t hpm__rshift_round_i64(int64_t v, int sh)
{
    if (sh <= 0) {
        return v;
    }
    return (v + ((int64_t)1 << (sh - 1))) >> sh;
}

/* Scale by a power of two, round ties away from zero and saturate to int32. */
static inline int32_t hpm__float_to_i32(float x, float scale)
{
    const float limit = (float)HPM_AUDIO_Q31_SCALE / scale;
    if (x >= limit) {
        return INT32_MAX;
    }
    if (x <= -limit) {
        return INT32_MIN;
    }
    return (int32_t)lroundf(x * scale);
}

#if HPM_AUDIO_NUM == HPM_NUM_F32
/* ============================ float backend ============================ */

typedef float hpm_sample_t;
typedef float hpm_coef_t;
typedef float hpm_acc_t;

#define HPM_NUM_NAME    "f32"
#define HPM_SAMPLE_FRAC 0
#define HPM_COEF_FRAC   0

static inline hpm_sample_t hpm_f2s(float x)
{
    return x;
}
static inline float hpm_s2f(hpm_sample_t s)
{
    return s;
}
static inline hpm_coef_t hpm_f2c(float x)
{
    return x;
}
static inline float hpm_c2f(hpm_coef_t c)
{
    return c;
}

static inline hpm_acc_t hpm_acc_zero(void)
{
    return 0.0f;
}

static inline hpm_acc_t hpm_acc_mac(hpm_acc_t a, hpm_sample_t s, hpm_coef_t c)
{
    return a + s * c;
}

static inline hpm_acc_t hpm_acc_msac(hpm_acc_t a, hpm_sample_t s, hpm_coef_t c)
{
    return a - s * c;
}

/* Convert accumulator to a working sample (no scaling for float). */
static inline hpm_sample_t hpm_acc_result(hpm_acc_t a)
{
    return a;
}

/* sample * coef -> sample */
static inline hpm_sample_t hpm_mul_coef(hpm_sample_t s, hpm_coef_t c)
{
    return s * c;
}

static inline hpm_sample_t hpm_add_sat(hpm_sample_t a, hpm_sample_t b)
{
    return a + b;
}

static inline hpm_sample_t hpm_sub_sat(hpm_sample_t a, hpm_sample_t b)
{
    return a - b;
}

/* Clamp a working sample to the representable normalized range. */
static inline hpm_sample_t hpm_sample_clip(hpm_sample_t s)
{
    if (s > 1.0f) {
        return 1.0f;
    }
    if (s < -1.0f) {
        return -1.0f;
    }
    return s;
}

#elif HPM_AUDIO_NUM == HPM_NUM_Q31
/* ============================ Q1.31 backend ============================ */

typedef int32_t hpm_sample_t;
typedef int32_t hpm_coef_t;
typedef int64_t hpm_acc_t;

#define HPM_NUM_NAME    "q31"
#define HPM_SAMPLE_FRAC 31
#define HPM_COEF_FRAC   27 /* Q4.27, coefficient magnitude up to ~16 */

static inline hpm_sample_t hpm_f2s(float x)
{
    return hpm__float_to_i32(x, (float)HPM_AUDIO_Q31_SCALE);
}

static inline float hpm_s2f(hpm_sample_t s)
{
    return (float)s / HPM_AUDIO_Q31_SCALE;
}

static inline hpm_coef_t hpm_f2c(float x)
{
    return hpm__float_to_i32(x, (float)HPM_AUDIO_Q27_SCALE);
}

static inline float hpm_c2f(hpm_coef_t c)
{
    return (float)c / HPM_AUDIO_Q27_SCALE;
}

static inline hpm_acc_t hpm_acc_zero(void)
{
    return 0;
}

static inline hpm_acc_t hpm_acc_mac(hpm_acc_t a, hpm_sample_t s, hpm_coef_t c)
{
    return a + (int64_t)s * (int64_t)c;
}

static inline hpm_acc_t hpm_acc_msac(hpm_acc_t a, hpm_sample_t s, hpm_coef_t c)
{
    return a - (int64_t)s * (int64_t)c;
}

static inline hpm_sample_t hpm_acc_result(hpm_acc_t a)
{
    /* accumulator carries SAMPLE_FRAC + COEF_FRAC bits; drop COEF_FRAC */
    return hpm__sat_i32(hpm__rshift_round_i64(a, HPM_COEF_FRAC));
}

static inline hpm_sample_t hpm_mul_coef(hpm_sample_t s, hpm_coef_t c)
{
    int64_t p = (int64_t)s * (int64_t)c;
    return hpm__sat_i32(hpm__rshift_round_i64(p, HPM_COEF_FRAC));
}

static inline hpm_sample_t hpm_add_sat(hpm_sample_t a, hpm_sample_t b)
{
    return hpm__sat_i32((int64_t)a + (int64_t)b);
}

static inline hpm_sample_t hpm_sub_sat(hpm_sample_t a, hpm_sample_t b)
{
    return hpm__sat_i32((int64_t)a - (int64_t)b);
}

static inline hpm_sample_t hpm_sample_clip(hpm_sample_t s)
{
    return s;
}

#else
#error "Unsupported HPM_AUDIO_NUM backend"
#endif

/* Unity gain expressed in the coefficient format. */
static inline hpm_coef_t hpm_coef_one(void)
{
    return hpm_f2c(1.0f);
}

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_KERNEL_HPM_NUM_H */
