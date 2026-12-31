/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_DSP_PSA_H
#define HPM_AUDIO_DSP_PSA_H

/*
 * Computes logarithmic bands from a Hann-windowed mono downmix. Levels are
 * 20*log10(|DFT|/fft_size). A bin-centred full-scale sine measures approximately -12.06 dB.
 * The default window is 1024 samples through 48 kHz and 2048 above, with 50% overlap. The
 * default grid starts at 30 Hz and ends at the lower of 24 kHz and Nyquist.
 */

#include "dsp_common.h"
#include "hpm_audio_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef HPM_PSA_FFT_SIZE
#define HPM_PSA_FFT_SIZE 2048
#endif

#ifndef HPM_PSA_MAX_BANDS
#define HPM_PSA_MAX_BANDS 64
#endif

typedef struct hpm_psa_params {
    int enable;
    uint16_t nbands;    /* 1..HPM_PSA_MAX_BANDS; range must contain enough bins. */
    float decay_db;     /* finite, nonnegative decay per full analysis-window duration, dB */
    float floor_db;     /* finite lowest reported dB, -128..127 */
    uint16_t fft_size;  /* 0:auto; otherwise power of two, 128..HPM_PSA_FFT_SIZE. */
    uint16_t hop_size;  /* 0: half-window; otherwise fft_size/2..fft_size. */
    float log_start_hz; /* finite >= 0; log-grid anchor, not a high-pass cutoff. 0:first bin. */
    float max_hz;       /* finite >= 0; 0: Nyquist, else exclusive upper bound capped at Nyquist. */
} hpm_psa_params_t;

typedef struct hpm_psa {
    int enable;
    uint16_t nbands;
    float sample_rate;
    float decay_db;
    float floor_db;
    uint32_t fill;
    uint16_t fft_size, hop_size;
    float log_start_hz, max_hz;
    float win[HPM_PSA_FFT_SIZE / 2];  /* Symmetric Hann: store the first half. */
    float tail[HPM_PSA_FFT_SIZE / 2]; /* At most half a window of overlap. */
    float re[HPM_PSA_FFT_SIZE / 2];   /* Even inputs, then positive-bin real components. */
    float im[HPM_PSA_FFT_SIZE / 2];   /* Odd inputs, then positive-bin imaginary components. */
    int8_t curr[HPM_PSA_MAX_BANDS];
    int8_t past[HPM_PSA_MAX_BANDS];
    float past_db[HPM_PSA_MAX_BANDS]; /* Preserve fractional decay between updates. */
    uint16_t freqs[HPM_PSA_MAX_BANDS];
    uint32_t band_lo[HPM_PSA_MAX_BANDS];
    uint32_t band_hi[HPM_PSA_MAX_BANDS];
    uint32_t updates; /* number of completed FFT frames */
} hpm_psa_t;

/*
 * For a peak decay of R dB/s, set decay_db to R * fft_size / sample_rate after initialization
 * resolves the window size.
 */
void hpm_psa_params_default(hpm_psa_params_t *p);

/*
 * Invalid init creates a disabled safe instance; invalid updates leave the
 * complete state unchanged. Both report INVALID_ARGUMENT. Sample rate must
 * be finite and >= 1000 Hz. Reenabling or changing band count clears history
 * and the partial frame. Window, hop, and frequency-range changes also reset
 * history. Identical updates and decay/floor-only updates preserve history.
 */
hpm_audio_status_t hpm_psa_init(hpm_psa_t *psa, const hpm_psa_params_t *p, float sample_rate);
hpm_audio_status_t hpm_psa_set_params(hpm_psa_t *psa, const hpm_psa_params_t *p);
void hpm_psa_reset(hpm_psa_t *psa);

/*
 * Feed audio, downmixed to mono. The first spectrum needs fft_size samples;
 * later spectra advance every hop_size samples. Input audio is unchanged.
 */
void hpm_psa_process(hpm_psa_t *psa, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n);

/*
 * Read-only snapshot: repeated reads never advance decay or analysis time.
 * Any output pointer may be NULL. Returns the number of
 * completed FFT updates since reset/reconfiguration. Labels are the truncated
 * midpoints of first/last included FFT bin centres, saturated at 65535 Hz.
 * Logarithmic target edges are quantized into contiguous, nonempty bands;
 * every bin from 1 up to the selected upper edge belongs to exactly one band.
 * DC, Nyquist and bins above the configured upper edge are excluded. Positive log_start_hz reserves at least two
 * bins per band where capacity permits; log_start_hz=0 preserves a grid starting at the first positive bin.
 * Labels describe band coverage, not estimated source frequencies.
 */
uint32_t hpm_psa_get_spectrum(const hpm_psa_t *psa, int8_t *curr, int8_t *past, uint16_t *freqs);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_DSP_PSA_H */
