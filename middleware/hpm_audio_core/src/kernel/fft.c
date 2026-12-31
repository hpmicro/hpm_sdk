/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "fft.h"
#include "constants.h"

#include <math.h>
#ifndef HPM_PI
#define HPM_PI HPM_AUDIO_PI
#endif
int hpm_is_pow2(uint32_t n)
{
    return (n != 0u) && ((n & (n - 1u)) == 0u);
}
void hpm_hann_window(float *w, uint32_t n)
{
    uint32_t i;
    if (n == 0u) {
        return;
    }
    if (n == 1u) {
        w[0] = 1.0f;
        return;
    }
    for (i = 0; i < n; ++i) {
        w[i] = 0.5f * (1.0f - cosf(2.0f * (float)HPM_PI * (float)i / (float)(n - 1u)));
    }
}
void hpm_fft_radix2(float *re, float *im, uint32_t n, int inverse)
{
    uint32_t i, j, len;
    if (!hpm_is_pow2(n)) {
        return;
    }
    /* Bit-reversal permutation. */
    j = 0;
    for (i = 1; i < n; ++i) {
        uint32_t bit = n >> 1;
        for (; (j & bit) != 0u; bit >>= 1) {
            j &= ~bit;
        }
        j |= bit;
        if (i < j) {
            float tr = re[i];
            float ti = im[i];
            re[i] = re[j];
            im[i] = im[j];
            re[j] = tr;
            im[j] = ti;
        }
    }
    /* Danielson-Lanczos butterflies. */
    for (len = 2; len <= n; len <<= 1) {
        double angle = 2.0 * HPM_PI / (double)len * (inverse ? 1.0 : -1.0);
        float wlen_re = (float)cos(angle);
        float wlen_im = (float)sin(angle);
        for (i = 0; i < n; i += len) {
            float w_re = 1.0f;
            float w_im = 0.0f;
            uint32_t half = len >> 1;
            for (j = 0; j < half; ++j) {
                float u_re = re[i + j];
                float u_im = im[i + j];
                float v_re = re[i + j + half] * w_re - im[i + j + half] * w_im;
                float v_im = re[i + j + half] * w_im + im[i + j + half] * w_re;
                re[i + j] = u_re + v_re;
                im[i + j] = u_im + v_im;
                re[i + j + half] = u_re - v_re;
                im[i + j + half] = u_im - v_im;
                float nw_re = w_re * wlen_re - w_im * wlen_im;
                float nw_im = w_re * wlen_im + w_im * wlen_re;
                w_re = nw_re;
                w_im = nw_im;
            }
        }
    }
    if (inverse) {
        float inv_n = 1.0f / (float)n;
        for (i = 0; i < n; ++i) {
            re[i] *= inv_n;
            im[i] *= inv_n;
        }
    }
}
int hpm_rfft_forward(float *re, float *im, uint32_t n)
{
    if (!re || !im || n < 4 || n > 32768 || !hpm_is_pow2(n)) {
        return 0;
    }
    uint32_t half = n / 2;
    hpm_fft_radix2(re, im, half, 0);
    float zero = re[0];
    re[0] = zero + im[0];
    im[0] = zero - im[0];
    float step = 2.0f * (float)HPM_PI / n;
    float step_cosine = cosf(step), step_sine = sinf(step);
    float cosine = step_cosine, sine = step_sine;
    for (uint32_t k = 1; k < half / 2; ++k) {
        uint32_t mirror = half - k;
        float ar = re[k], ai = im[k], br = re[mirror], bi = im[mirror];
        float even_re = .5f * (ar + br), even_im = .5f * (ai - bi);
        float odd_re = .5f * (ai + bi), odd_im = .5f * (br - ar);
        float twiddle_re = cosine * odd_re + sine * odd_im;
        float twiddle_im = cosine * odd_im - sine * odd_re;
        re[k] = even_re + twiddle_re;
        im[k] = even_im + twiddle_im;
        re[mirror] = even_re - twiddle_re;
        im[mirror] = twiddle_im - even_im;
        float next_cosine = cosine * step_cosine - sine * step_sine;
        sine = sine * step_cosine + cosine * step_sine;
        cosine = next_cosine;
        if (((k + 1) & 63u) == 0) {
            float angle = step * (k + 1);
            cosine = cosf(angle);
            sine = sinf(angle);
        }
    }
    im[half / 2] = -im[half / 2];
    return 1;
}
