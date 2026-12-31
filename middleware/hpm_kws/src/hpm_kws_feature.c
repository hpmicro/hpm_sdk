/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "hpm_kws_feature.h"
#include "hpm_kws_fft.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

/* Mel scale with a linear region below 1 kHz and a logarithmic region above it. */
#define HPM_KWS_MEL_F_SP        (200.0f / 3.0f)
#define HPM_KWS_MEL_MIN_LOG_HZ  1000.0f
#define HPM_KWS_MEL_MIN_LOG_MEL (HPM_KWS_MEL_MIN_LOG_HZ / HPM_KWS_MEL_F_SP) /* 15 mel */
#define HPM_KWS_MEL_LOGSTEP     0.0687515894f                               /* ln(6.4)/27 */

static float hz_to_mel(float f)
{
    if (f >= HPM_KWS_MEL_MIN_LOG_HZ)
        return HPM_KWS_MEL_MIN_LOG_MEL + logf(f / HPM_KWS_MEL_MIN_LOG_HZ) / HPM_KWS_MEL_LOGSTEP;
    return f / HPM_KWS_MEL_F_SP;
}
static float mel_to_hz(float m)
{
    if (m >= HPM_KWS_MEL_MIN_LOG_MEL)
        return HPM_KWS_MEL_MIN_LOG_HZ * expf(HPM_KWS_MEL_LOGSTEP * (m - HPM_KWS_MEL_MIN_LOG_MEL));
    return HPM_KWS_MEL_F_SP * m;
}

int hpm_kws_feature_init(hpm_kws_feature_ctx_t *ctx)
{
    if (!ctx)
        return HPM_KWS_ERR;
    memset(ctx, 0, sizeof(*ctx));

    /* Hann window (periodic) */
    for (int i = 0; i < HPM_KWS_WIN_LENGTH; i++)
        ctx->window[i] = 0.5f * (1.0f - cosf(2.0f * (float)M_PI * i / HPM_KWS_WIN_LENGTH));

    /* Store the contiguous nonzero span of each filter. */
    float mel_min = hz_to_mel(0.0f);
    float mel_max = hz_to_mel((float)HPM_KWS_SAMPLE_RATE / 2.0f);
    float mel_pts[HPM_KWS_N_MELS + 2];
    float hz_pts[HPM_KWS_N_MELS + 2];
    float bin_pts[HPM_KWS_N_MELS + 2];
    for (int i = 0; i < HPM_KWS_N_MELS + 2; i++) {
        mel_pts[i] = mel_min + (mel_max - mel_min) * i / (HPM_KWS_N_MELS + 1);
        hz_pts[i] = mel_to_hz(mel_pts[i]);
        bin_pts[i] = hz_pts[i] * HPM_KWS_N_FFT / HPM_KWS_SAMPLE_RATE;
    }
    int widx = 0;
    for (int m = 0; m < HPM_KWS_N_MELS; m++) {
        float fl = bin_pts[m], fc = bin_pts[m + 1], fr = bin_pts[m + 2];
        float enorm = 2.0f / (hz_pts[m + 2] - hz_pts[m]);
        float row[HPM_KWS_FFT_BINS];
        int kfirst = -1, klast = -1;
        for (int k = 0; k < HPM_KWS_FFT_BINS; k++) {
            float fk = (float)k, w;
            if (fk >= fl && fk < fc)
                w = enorm * (fk - fl) / (fc - fl);
            else if (fk >= fc && fk <= fr)
                w = enorm * (fr - fk) / (fr - fc);
            else
                w = 0.0f;
            row[k] = w;
            if (w != 0.0f) {
                if (kfirst < 0)
                    kfirst = k;
                klast = k;
            }
        }
        int len = (kfirst < 0) ? 0 : (klast - kfirst + 1);
        if (widx + len > HPM_KWS_MEL_NNZ)
            return HPM_KWS_ERR; /* sparse buffer too small - raise HPM_KWS_MEL_NNZ */
        ctx->mel_start[m] = (uint16_t)(kfirst < 0 ? 0 : kfirst);
        ctx->mel_len[m] = (uint16_t)len;
        for (int j = 0; j < len; j++)
            ctx->mel_w[widx++] = row[kfirst + j];
    }
    ctx->mel_nnz = widx;
    return HPM_KWS_OK;
}

void hpm_kws_feature_reset(hpm_kws_feature_ctx_t *ctx)
{
    ctx->pcm_count = 0;
    ctx->fbank_write_idx = 0;
    ctx->fbank_count = 0;
    memset(ctx->cmn_sum, 0, sizeof(ctx->cmn_sum));
    ctx->cmn_count = 0;
    ctx->num_features_ready = 0;
}

/* Compute log-mel for one frame of PCM starting at pcm[offset]. */
static void compute_one_logmel(hpm_kws_feature_ctx_t *ctx, const int16_t *pcm, int offset, int num_samples, float out_logmel[HPM_KWS_N_MELS])
{
    memset(ctx->fft_real, 0, HPM_KWS_N_FFT * sizeof(float));
    memset(ctx->fft_imag, 0, HPM_KWS_N_FFT * sizeof(float));
    for (int i = 0; i < HPM_KWS_WIN_LENGTH; i++) {
        int idx = offset + i;
        float s = (idx < num_samples) ? (float)pcm[idx] / 32768.0f : 0.0f;
        ctx->fft_real[i] = s * ctx->window[i];
    }
    hpm_kws_fft_radix2(ctx->fft_real, ctx->fft_imag, HPM_KWS_N_FFT);
    /* Power spectrum */
    float power[HPM_KWS_FFT_BINS];
    for (int k = 0; k < HPM_KWS_FFT_BINS; k++)
        power[k] = ctx->fft_real[k] * ctx->fft_real[k] + ctx->fft_imag[k] * ctx->fft_imag[k];
    /* Sum the weighted power spectrum over each filter. */
    int widx = 0;
    for (int m = 0; m < HPM_KWS_N_MELS; m++) {
        float sum = 0.0f;
        int ks = ctx->mel_start[m];
        int kn = ctx->mel_len[m];
        const float *w = &ctx->mel_w[widx];
        for (int j = 0; j < kn; j++)
            sum += w[j] * power[ks + j];
        widx += kn;
        out_logmel[m] = logf(sum < 1e-10f ? 1e-10f : sum);
    }
}

int hpm_kws_feature_push_hop(hpm_kws_feature_ctx_t *ctx, const int16_t *hop_samples)
{
    if (!ctx || !hop_samples)
        return 0;
    if (ctx->num_features_ready >= HPM_KWS_MAX_FRAMES)
        return 0;

    /*
     * Keep all samples beyond the previous window start, including the
     * 80-sample remainder when a 400-sample window spans three 160 hops.
     */
    if (ctx->pcm_count >= HPM_KWS_WIN_LENGTH) {
        ctx->pcm_count -= HPM_KWS_HOP_LENGTH;
        memmove(ctx->pcm_ring, ctx->pcm_ring + HPM_KWS_HOP_LENGTH, ctx->pcm_count * sizeof(int16_t));
    }
    memcpy(ctx->pcm_ring + ctx->pcm_count, hop_samples, HPM_KWS_HOP_LENGTH * sizeof(int16_t));
    ctx->pcm_count += HPM_KWS_HOP_LENGTH;
    if (ctx->pcm_count < HPM_KWS_WIN_LENGTH) {
        return 0;
    }

    /* Compute log-mel for current frame */
    int slot = ctx->fbank_write_idx % HPM_KWS_DELTA_WIDTH;
    compute_one_logmel(ctx, ctx->pcm_ring, 0, HPM_KWS_WIN_LENGTH, ctx->fbank_ring[slot]);
    ctx->fbank_write_idx++;
    ctx->fbank_count++;

    /* Need at least DELTA_HALF+1 fbank frames to produce first delta output */
    if (ctx->fbank_count < HPM_KWS_DELTA_HALF + 1)
        return 0;

    /* Compute delta for the frame that is DELTA_HALF frames behind current */
    int center = ctx->fbank_write_idx - 1 - HPM_KWS_DELTA_HALF;
    if (center < 0)
        return 0;

    float fbank_out[HPM_KWS_N_MELS];
    float delta_out[HPM_KWS_N_MELS];
    int center_slot = center % HPM_KWS_DELTA_WIDTH;
    memcpy(fbank_out, ctx->fbank_ring[center_slot], HPM_KWS_N_MELS * sizeof(float));

    float norm = 0.0f;
    for (int n = 1; n <= HPM_KWS_DELTA_HALF; n++)
        norm += (float)(n * n);
    norm *= 2.0f;

    for (int m = 0; m < HPM_KWS_N_MELS; m++) {
        float sum = 0.0f;
        for (int n = 1; n <= HPM_KWS_DELTA_HALF; n++) {
            int tp = center + n;
            int tm = center - n;
            /* Edge padding */
            if (tp >= ctx->fbank_write_idx)
                tp = ctx->fbank_write_idx - 1;
            if (tm < 0)
                tm = 0;
            /* Handle ring wrap for early frames */
            if (tm < ctx->fbank_write_idx - HPM_KWS_DELTA_WIDTH)
                tm = ctx->fbank_write_idx - HPM_KWS_DELTA_WIDTH;
            int tp_slot = tp % HPM_KWS_DELTA_WIDTH;
            int tm_slot = tm % HPM_KWS_DELTA_WIDTH;
            sum += (float)n * (ctx->fbank_ring[tp_slot][m] - ctx->fbank_ring[tm_slot][m]);
        }
        delta_out[m] = sum / norm;
    }

    /* Store the normalized features in the next ring slot. */
    int fi = ctx->num_features_ready;
    int feat_slot = fi % HPM_KWS_FEAT_BUF_FRAMES;
    for (int m = 0; m < HPM_KWS_N_MELS; m++) {
        ctx->cmn_sum[m] += fbank_out[m];
        ctx->cmn_sum[HPM_KWS_N_MELS + m] += delta_out[m];
    }
    ctx->cmn_count++;
    for (int m = 0; m < HPM_KWS_N_MELS; m++) {
        float fmean = ctx->cmn_sum[m] / (float)ctx->cmn_count;
        float dmean = ctx->cmn_sum[HPM_KWS_N_MELS + m] / (float)ctx->cmn_count;
        ctx->features[feat_slot][m] = fbank_out[m] - fmean;
        ctx->features[feat_slot][HPM_KWS_N_MELS + m] = delta_out[m] - dmean;
    }
    ctx->num_features_ready++;
    return 1;
}

const float *hpm_kws_feature_latest(const hpm_kws_feature_ctx_t *ctx)
{
    if (!ctx || ctx->num_features_ready <= 0)
        return (const float *)0;
    int slot = (ctx->num_features_ready - 1) % HPM_KWS_FEAT_BUF_FRAMES;
    return &ctx->features[slot][0];
}
