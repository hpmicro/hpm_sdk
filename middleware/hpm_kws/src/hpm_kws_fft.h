/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */
/* Radix-2 FFT for portable C - no dynamic memory. */
#ifndef HPM_KWS_FFT_H
#define HPM_KWS_FFT_H

#include "hpm_kws_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* In-place radix-2 FFT. N must be power of 2. */
void hpm_kws_fft_radix2(float *real, float *imag, int N);

#ifdef __cplusplus
}
#endif

#endif /* HPM_KWS_FFT_H */
