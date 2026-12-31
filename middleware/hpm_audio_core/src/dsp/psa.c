/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "psa.h"
#include "kernel/fft.h"
#include <math.h>
void hpm_psa_params_default(hpm_psa_params_t *p)
{
    p->enable = 1;
    p->fft_size = 0;
    p->hop_size = 0;
    p->log_start_hz = 30.0f;
    p->max_hz = 24000.0f;
    p->nbands = HPM_PSA_MAX_BANDS < 16 ? HPM_PSA_MAX_BANDS : 16;
    p->decay_db = 3.0f;
    p->floor_db = -100.0f;
}
#if HPM_PSA_FFT_SIZE < 128 || HPM_PSA_FFT_SIZE > 32768 || (HPM_PSA_FFT_SIZE & (HPM_PSA_FFT_SIZE - 1))
#error HPM_PSA_FFT_SIZE must be a power of two between 128 and 32768
#endif
static unsigned int analysis_size(const hpm_psa_params_t *p, float sample_rate)
{
    unsigned int n = p->fft_size ? p->fft_size : sample_rate > 48000 ? 2048 : 1024;
    if (!p->fft_size && n > HPM_PSA_FFT_SIZE) {
        n = HPM_PSA_FFT_SIZE;
    }
    return n;
}
static void limits(const hpm_psa_params_t *p, float fs, unsigned int n, unsigned int *first, unsigned int *end)
{
    double upper = p->max_hz > 0 ? fmin(p->max_hz, .5 * (double)fs) : .5 * (double)fs;
    *first = 1u;
    *end = (unsigned int)ceil(upper * n / fs);
}
static void build_bands(hpm_psa_t *psa)
{
    unsigned int first, end;
    hpm_psa_params_t p = { 0 };
    p.log_start_hz = psa->log_start_hz;
    p.max_hz = psa->max_hz;
    limits(&p, psa->sample_rate, psa->fft_size, &first, &end);
    unsigned int k0 = first;
    double start_hz = psa->log_start_hz > 0 ? psa->log_start_hz : psa->sample_rate / (double)psa->fft_size;
    double upper = psa->max_hz > 0 ? fmin(psa->max_hz, .5 * (double)psa->sample_rate) : .5 * (double)psa->sample_rate;
    for (unsigned int b = 0; b < psa->nbands; ++b) {
        double ideal = start_hz * pow(upper / start_hz, (double)(b + 1) / psa->nbands) * psa->fft_size / psa->sample_rate;
        unsigned int k1 = (unsigned int)(ideal + .5);
        unsigned int last = end - (psa->nbands - b - 1u);
        /*
         * Hann spreads a single tone over adjacent bins. Avoid allocating
         * one-bin low-frequency bands while enough bins remain.
         */
        unsigned int minimum = psa->log_start_hz > 0 ? 2 : 1;
        if (k1 < k0 + minimum) {
            k1 = k0 + minimum;
        }
        if (k1 > last || b + 1 == psa->nbands) {
            k1 = last;
        }
        psa->band_lo[b] = k0;
        psa->band_hi[b] = k1;
        double hz = .5 * (k0 + k1 - 1u) * (double)psa->sample_rate / psa->fft_size;
        psa->freqs[b] = (uint16_t)fmin(hz, UINT16_MAX);
        k0 = k1;
    }
}
static hpm_audio_status_t psa_validate(const hpm_psa_params_t *p, float fs)
{
    if (p == NULL || !isfinite(fs) || fs < 1000 || (p->enable != 0 && p->enable != 1) || p->nbands < 1 || p->nbands > HPM_PSA_MAX_BANDS ||
        !isfinite(p->decay_db) || p->decay_db < 0 || !isfinite(p->floor_db) || p->floor_db < -128 || p->floor_db > 127 || !isfinite(p->log_start_hz) ||
        p->log_start_hz < 0 || p->log_start_hz >= .5 * (double)fs || !isfinite(p->max_hz) || p->max_hz < 0 || (p->max_hz > 0 && p->max_hz <= p->log_start_hz)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    unsigned int n = analysis_size(p, fs);
    unsigned int hop = p->hop_size ? p->hop_size : n / 2;
    if (n < 128 || n > HPM_PSA_FFT_SIZE || (n & (n - 1)) || hop < n / 2 || hop > n) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    unsigned int first, end;
    limits(p, fs, n, &first, &end);
    if (end <= first || p->nbands > end - first) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    return HPM_AUDIO_STATUS_OK;
}
hpm_audio_status_t hpm_psa_init(hpm_psa_t *psa, const hpm_psa_params_t *p, float sample_rate)
{
    hpm_audio_status_t st;
    hpm_psa_params_t safe;
    if (psa == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    st = psa_validate(p, sample_rate);
    psa->sample_rate = isfinite(sample_rate) && sample_rate >= 1000.0f ? sample_rate : 48000.0f;
    psa->enable = 0;
    psa->nbands = 0;
    psa->fft_size = 0;
    psa->hop_size = 0;
    psa->log_start_hz = 0;
    psa->max_hz = 0;
    if (st == HPM_AUDIO_STATUS_OK) {
        (void)hpm_psa_set_params(psa, p);
    } else {
        hpm_psa_params_default(&safe);
        safe.enable = 0;
        safe.log_start_hz = 0;
        safe.max_hz = 0;
        if (safe.nbands >= HPM_PSA_FFT_SIZE / 2) {
            safe.nbands = 1;
        }
        (void)hpm_psa_set_params(psa, &safe);
    }
    hpm_psa_reset(psa);
    return st;
}
hpm_audio_status_t hpm_psa_set_params(hpm_psa_t *psa, const hpm_psa_params_t *p)
{
    hpm_audio_status_t st;
    int reset_history;
    if (psa == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    st = psa_validate(p, psa->sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    unsigned int size = analysis_size(p, psa->sample_rate);
    unsigned int hop = p->hop_size ? p->hop_size : size / 2;
    reset_history = psa->nbands != p->nbands || (!psa->enable && p->enable) || psa->fft_size != size || psa->hop_size != hop ||
                    psa->log_start_hz != p->log_start_hz || psa->max_hz != p->max_hz;
    if (psa->fft_size != size) {
        for (unsigned int i = 0; i < size / 2; ++i) {
            psa->win[i] = .5f * (1.0f - cosf((2.0f * (float)HPM_AUDIO_PI) * i / (size - 1)));
        }
    }
    psa->fft_size = size;
    psa->hop_size = hop;
    psa->log_start_hz = p->log_start_hz;
    psa->max_hz = p->max_hz;
    psa->enable = p->enable;
    psa->nbands = p->nbands;
    psa->decay_db = p->decay_db;
    psa->floor_db = p->floor_db;
    build_bands(psa);
    if (reset_history) {
        hpm_psa_reset(psa);
    }
    return HPM_AUDIO_STATUS_OK;
}
void hpm_psa_reset(hpm_psa_t *psa)
{
    uint16_t b;
    uint32_t i;
    psa->fill = 0;
    psa->updates = 0;
    for (i = 0; i < psa->fft_size / 2; ++i) {
        psa->re[i] = psa->im[i] = 0.0f;
    }
    for (b = 0; b < HPM_PSA_MAX_BANDS; ++b) {
        psa->curr[b] = (int8_t)-128;
        psa->past[b] = (int8_t)-128;
        psa->past_db[b] = -128.0f;
    }
}
static int8_t clamp_i8_db(float db)
{
    if (db > 127.0f) {
        return (int8_t)127;
    }
    if (db < -128.0f) {
        return (int8_t)-128;
    }
    return (int8_t)(db >= 0.0f ? db + 0.5f : db - 0.5f);
}
static void compute_frame(hpm_psa_t *psa)
{
    uint16_t b;
    uint32_t i;
    float decay = psa->decay_db * ((float)psa->hop_size / psa->fft_size);
    unsigned int overlap = psa->fft_size - psa->hop_size;
    for (i = 0; i < overlap; ++i) {
        unsigned int source = psa->hop_size + i;
        psa->tail[i] = source & 1 ? psa->im[source / 2] : psa->re[source / 2];
    }
    for (i = 0; i < psa->fft_size / 2; ++i) {
        unsigned int even = 2 * i, odd = even + 1;
        unsigned int a = even < psa->fft_size / 2 ? even : psa->fft_size - 1 - even;
        unsigned int c = odd < psa->fft_size / 2 ? odd : psa->fft_size - 1 - odd;
        psa->re[i] *= psa->win[a];
        psa->im[i] *= psa->win[c];
    }
    hpm_rfft_forward(psa->re, psa->im, psa->fft_size);
    for (b = 0; b < psa->nbands; ++b) {
        double maxmag = 0.0;
        uint32_t k;
        float db;
        int8_t q;
        for (k = psa->band_lo[b]; k < psa->band_hi[b]; ++k) {
            double m = (double)psa->re[k] * psa->re[k] + (double)psa->im[k] * psa->im[k];
            if (m > maxmag) {
                maxmag = m;
            }
        }
        /*
         * Normalize by FFT size;
         * magnitude^2 -> dB.
         */
        {
            double norm = maxmag / ((double)psa->fft_size * (double)psa->fft_size);
            db = (norm > 1e-20) ? (float)(10.0 * log10(norm)) : psa->floor_db;
        }
        if (db < psa->floor_db) {
            db = psa->floor_db;
        }
        q = clamp_i8_db(db);
        psa->curr[b] = q;
        /* Scale each decay step by elapsed hop/full-window duration. */
        {
            float decayed = psa->past_db[b] - decay;
            if (decayed < -128.0f) {
                decayed = -128.0f;
            }
            psa->past_db[b] = ((float)q > decayed) ? (float)q : decayed;
            psa->past[b] = clamp_i8_db(psa->past_db[b]);
        }
    }
    for (i = 0; i < overlap; ++i) {
        if (i & 1) {
            psa->im[i / 2] = psa->tail[i];
        } else {
            psa->re[i / 2] = psa->tail[i];
        }
    }
    psa->updates++;
}
void hpm_psa_process(hpm_psa_t *psa, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n)
{
    uint32_t i;
    uint16_t c;
    if (!psa->enable || channels == 0) {
        return;
    }
    for (i = 0; i < n; ++i) {
        float mono = 0.0f;
        for (c = 0; c < channels; ++c) {
            mono += hpm_s2f(ch_bufs[c][i]);
        }
        mono /= (float)channels;
        /*
         * Retained overlap is already packed at the front. New input fills
         * the remaining even/odd slots before the next transform.
         */
        if (psa->fill & 1) {
            psa->im[psa->fill / 2] = mono;
        } else {
            psa->re[psa->fill / 2] = mono;
        }
        psa->fill++;
        if (psa->fill >= psa->fft_size) {
            compute_frame(psa);
            psa->fill = psa->fft_size - psa->hop_size;
        }
    }
}
uint32_t hpm_psa_get_spectrum(const hpm_psa_t *psa, int8_t *curr, int8_t *past, uint16_t *freqs)
{
    uint16_t b;
    for (b = 0; b < psa->nbands; ++b) {
        if (curr) {
            curr[b] = psa->curr[b];
        }
        if (past) {
            past[b] = psa->past[b];
        }
        if (freqs) {
            freqs[b] = psa->freqs[b];
        }
    }
    return psa->updates;
}
