/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "hpm_kws_fft.h"
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

void hpm_kws_fft_radix2(float *real, float *imag, int N)
{
    /* Bit-reversal permutation */
    int j = 0;
    for (int i = 0; i < N - 1; i++) {
        if (i < j) {
            float tr = real[j];
            real[j] = real[i];
            real[i] = tr;
            float ti = imag[j];
            imag[j] = imag[i];
            imag[i] = ti;
        }
        int k = N >> 1;
        while (k <= j) {
            j -= k;
            k >>= 1;
        }
        j += k;
    }
    /* Butterfly stages */
    for (int step = 2; step <= N; step <<= 1) {
        int half = step >> 1;
        float angle = -2.0f * (float)M_PI / step;
        float wr = cosf(angle);
        float wi = sinf(angle);
        for (int group = 0; group < N; group += step) {
            float cr = 1.0f, ci = 0.0f;
            for (int pair = 0; pair < half; pair++) {
                int a = group + pair;
                int b = a + half;
                float tr = cr * real[b] - ci * imag[b];
                float ti = cr * imag[b] + ci * real[b];
                real[b] = real[a] - tr;
                imag[b] = imag[a] - ti;
                real[a] += tr;
                imag[a] += ti;
                float nr = cr * wr - ci * wi;
                float ni = cr * wi + ci * wr;
                cr = nr;
                ci = ni;
            }
        }
    }
}