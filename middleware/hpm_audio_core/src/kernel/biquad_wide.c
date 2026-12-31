/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "biquad.h"

#include <stdlib.h>

#if HPM_AUDIO_NUM == HPM_NUM_Q31

/*
 * Splitting at the coefficient radix keeps every product and sum in int64.
 * Signal/history bounds are at most +/-2^55 and coefficients are int32.
 * The five high products sum to less than 2^62; each low product is below
 * 2^58. The fast path reserves at least one accumulator guard bit.
 */
typedef struct {
    int64_t high, low;
} biquad_wide_product;

static biquad_wide_product biquad_wide_mul(int64_t value, int32_t base, int32_t fraction, unsigned int shift)
{
    int64_t high = value / HPM_AUDIO_Q27_SCALE;
    int64_t low = value - high * HPM_AUDIO_Q27_SCALE;
    biquad_wide_product p = { high * base, low * base };
    if (fraction) {
        int64_t f = high * fraction;
        int64_t q = f >> shift;
        p.high += q;
        p.low += (f - q * (INT64_C(1) << shift)) * (INT64_C(1) << (27 - shift)) + hpm__rshift_round_i64(low * fraction, shift);
    }
    return p;
}

static int64_t biquad_wide_tick(const hpm_biquad_coef_t *coef, const int32_t *fraction, int64_t h[6], int64_t x, int allow_fast, unsigned int shift,
                                int64_t limit)
{
    int64_t bias = allow_fast == 2 ? (INT64_C(1) << 32) : (INT64_C(1) << 31);
    uint64_t range = (uint64_t)(x + bias) | (uint64_t)(h[0] + bias) | (uint64_t)(h[1] + bias) | (uint64_t)(h[2] + bias) | (uint64_t)(h[3] + bias);
    if (allow_fast && !(range >> (allow_fast == 2 ? 33 : 32))) {
        int64_t acc = x * coef->b0 + h[0] * coef->b1 + h[1] * coef->b2 - h[2] * coef->a1 - h[3] * coef->a2;
        int64_t feedback = h[4] * coef->a1 + h[5] * coef->a2;
        if (fraction) {
            acc += hpm__rshift_round_i64(x * fraction[0], shift) + hpm__rshift_round_i64(h[0] * fraction[1], shift) +
                   hpm__rshift_round_i64(h[1] * fraction[2], shift) - hpm__rshift_round_i64(h[2] * fraction[3], shift) -
                   hpm__rshift_round_i64(h[3] * fraction[4], shift);
            feedback += hpm__rshift_round_i64(h[4] * fraction[3], shift) + hpm__rshift_round_i64(h[5] * fraction[4], shift);
        }
        acc -= hpm__rshift_round_i64(feedback, 27);
        int64_t y = hpm__rshift_round_i64(acc, 27);
        h[5] = h[4];
        h[4] = acc - y * HPM_AUDIO_Q27_SCALE;
        h[1] = h[0];
        h[0] = x;
        h[3] = h[2];
        h[2] = y;
        return y;
    }
    const int32_t c[] = { coef->b0, coef->b1, coef->b2, coef->a1, coef->a2 };
    const int64_t samples[] = { x, h[0], h[1], h[2], h[3] };
    int64_t high = 0, low = 0;
    for (unsigned int i = 0; i < 5; ++i) {
        biquad_wide_product p = biquad_wide_mul(samples[i], c[i], fraction ? fraction[i] : 0, shift);
        if (i < 3) {
            high += p.high;
            low += p.low;
        } else {
            high -= p.high;
            low -= p.low;
        }
    }
    /* Error histories are <2^27, so their high product components are zero. */
    biquad_wide_product e1 = biquad_wide_mul(h[4], c[3], fraction ? fraction[3] : 0, shift);
    biquad_wide_product e2 = biquad_wide_mul(h[5], c[4], fraction ? fraction[4] : 0, shift);
    low -= hpm__rshift_round_i64(e1.low + e2.low, 27);
    int64_t rounded = hpm__rshift_round_i64(low, 27);
    int64_t y = high + rounded;
    h[5] = h[4];
    h[4] = low - rounded * HPM_AUDIO_Q27_SCALE;
    if (y > limit || y < -limit) {
        y = y > 0 ? limit : -limit;
        h[4] = h[5] = 0;
    }
    h[1] = h[0];
    h[0] = x;
    h[3] = h[2];
    h[2] = y;
    return y;
}

int hpm_biquad_block_wide_precision(const hpm_biquad_coef_t *coef, const int32_t fraction[5], unsigned int coefficient_bits, hpm_biquad_wide_state_t *state,
                                    int64_t *buffer, uint32_t n, unsigned int extra_signal_bits)
{
    if (extra_signal_bits > 4 || coef == NULL || state == NULL || (buffer == NULL && n != 0) || (fraction == NULL && coefficient_bits != 27) ||
        (fraction != NULL && coefficient_bits != 46 && coefficient_bits != 54)) {
        return 0;
    }
    int64_t limit = HPM_BIQUAD_WIDE_LIMIT << extra_signal_bits;
    int64_t history[6] = { state->x1, state->x2, state->y1, state->y2, state->error, state->previous_error };
    int64_t norm = llabs((int64_t)coef->b0) + llabs((int64_t)coef->b1) + llabs((int64_t)coef->b2) + llabs((int64_t)coef->a1) + llabs((int64_t)coef->a2);
    int allow_fast = norm <= 8 * HPM_AUDIO_Q27_SCALE ? 2 : norm <= 16 * HPM_AUDIO_Q27_SCALE;
    /* -2^32 * INT32_MIN would overflow an individual fast residual product. */
    if (allow_fast == 2 && fraction != NULL) {
        for (unsigned int i = 0; i < 5; ++i) {
            if (fraction[i] == INT32_MIN) {
                allow_fast = 1;
                break;
            }
        }
    }
    unsigned int shift = coefficient_bits == 54 ? 27 : 19;
    for (uint32_t i = 0; i < n; ++i) {
        int64_t x = buffer[i];
        if (x > limit) {
            x = limit;
        } else if (x < -limit) {
            x = -limit;
        }
        buffer[i] = biquad_wide_tick(coef, fraction, history, x, allow_fast, shift, limit);
    }
    state->x1 = history[0];
    state->x2 = history[1];
    state->y1 = history[2];
    state->y2 = history[3];
    state->error = history[4];
    state->previous_error = history[5];
    return 1;
}
int hpm_biquad_block_wide(const hpm_biquad_coef_t *coef, const int32_t fraction[5], unsigned int coefficient_bits, hpm_biquad_wide_state_t *state,
                          int64_t *buffer, uint32_t n)
{
    return hpm_biquad_block_wide_precision(coef, fraction, coefficient_bits, state, buffer, n, 0);
}
#endif
