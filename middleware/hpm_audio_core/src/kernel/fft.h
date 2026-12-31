/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_KERNEL_FFT_H
#define HPM_AUDIO_KERNEL_FFT_H

/*
 * Radix-2 iterative FFT in float.
 *
 * Spectrum analysis (PSA) is an analysis-only path whose output is quantized
 * to int8 dB peaks, so the transform itself always runs in float regardless of
 * the audio numeric backend. This keeps the analysis stable and comparable.
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * In-place complex FFT. `n` must be a power of two.
 * inverse == 0 forward, inverse != 0 inverse (with 1/n scaling).
 */
void hpm_fft_radix2(float *re, float *im, uint32_t n, int inverse);

/* Return 1 if n is a non-zero power of two. */
int hpm_is_pow2(uint32_t n);

/* Fill a Hann window of length n. */
void hpm_hann_window(float *w, uint32_t n);

/*
 * Forward FFT of n real samples packed as re[i]=x[2*i], im[i]=x[2*i+1].
 * Both arrays have n/2 entries. Output bins 1..n/2-1 are ordinary complex bins;
 * re[0] is DC and im[0] is the real Nyquist value. No normalization is applied.
 * n must be a power of two in 4..32768. Returns 1 on success; invalid arguments
 * return 0 without modifying either array.
 */
int hpm_rfft_forward(float *re, float *im, uint32_t n);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_KERNEL_FFT_H */
