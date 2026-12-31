/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "hpm_audio.h"
#include "hpm_audio_pipeline.h"

#include "core/pipeline_internal.h"

#include <string.h>

#define HPM_AUDIO_CONTEXT_MAGIC 0x48504150u
#define HPM_AUDIO_ALIGNMENT     8u

struct hpm_audio_context {
    uint32_t magic;
    hpm_audio_config_t config;
    hpm_pipeline_t pipeline;
};

static const hpm_audio_version_t g_hpm_audio_version = {
    0u,
    2u,
    0u,
    "hpm_audio_core (" HPM_NUM_NAME ")",
};

static size_t sample_size_bytes(hpm_audio_pcm_format_t format)
{
    switch (format) {
    case HPM_AUDIO_PCM_S16:
        return sizeof(int16_t);
    case HPM_AUDIO_PCM_S32:
        return sizeof(int32_t);
    case HPM_AUDIO_PCM_F32:
        return sizeof(float);
    default:
        return 0u;
    }
}

static int is_valid_config(const hpm_audio_config_t *config)
{
    if (config == NULL) {
        return 0;
    }
    if ((config->format.channels < HPM_AUDIO_MONO) || (config->format.channels > HPM_MAX_CHANNELS)) {
        return 0;
    }
    if (sample_size_bytes(config->format.pcm_format) == 0u) {
        return 0;
    }
    if ((config->format.sample_rate_hz == 0u) || (config->max_frame_count == 0u)) {
        return 0;
    }
    return config->max_frame_count <= SIZE_MAX / (2u * config->format.channels * sizeof(hpm_sample_t));
}

static size_t scratch_bytes_for(const hpm_audio_config_t *config)
{
    /*
     * Planar working buffers: one hpm_sample_t buffer per channel for the
     * full-range path, plus a second region the same size that
     * hpm_audio_process_interleaved_bands() uses for the split-off high
     * band (the low band reuses the full-range buffer in place).
     */
    return 2u * (size_t)config->format.channels * (size_t)config->max_frame_count * sizeof(hpm_sample_t);
}

static size_t align8(size_t x)
{
    return (x + 7u) & ~(size_t)7u;
}

/* Config rev_max_lines -> capacity tier: 0 = full (12), others round up. */
static hpm_rev_quality_t rev_capacity_quality(uint32_t rev_max_lines)
{
    if (rev_max_lines == 0u || rev_max_lines > 8u) {
        return HPM_REV_HIGH;
    }
    if (rev_max_lines > 4u) {
        return HPM_REV_NORMAL;
    }
    return HPM_REV_LITE;
}

static size_t rev_bytes_for(const hpm_audio_config_t *config)
{
    if ((config->enabled_features & HPM_AUDIO_FEATURE_REVERB) == 0u) {
        return 0u;
    }
    return (size_t)hpm_rev_memory_bytes(rev_capacity_quality(config->rev_max_lines), (float)config->format.sample_rate_hz);
}

static float read_pcm(const void *base, hpm_audio_pcm_format_t fmt, size_t idx)
{
    switch (fmt) {
    case HPM_AUDIO_PCM_S16: {
        const int16_t *p = (const int16_t *)base;
        return (float)p[idx] / HPM_AUDIO_Q15_SCALE;
    }
    case HPM_AUDIO_PCM_S32: {
        const int32_t *p = (const int32_t *)base;
        return (float)p[idx] / HPM_AUDIO_Q31_SCALE;
    }
    case HPM_AUDIO_PCM_F32: {
        const float *p = (const float *)base;
        return p[idx];
    }
    default:
        return 0.0f;
    }
}

static void write_pcm(void *base, hpm_audio_pcm_format_t fmt, size_t idx, float v)
{
    if (v > 1.0f) {
        v = 1.0f;
    }
    if (v < -1.0f) {
        v = -1.0f;
    }
    switch (fmt) {
    case HPM_AUDIO_PCM_S16: {
        int16_t *p = (int16_t *)base;
        float s = v * HPM_AUDIO_Q15_SCALE;
        if (s > (float)INT16_MAX) {
            s = (float)INT16_MAX;
        }
        p[idx] = (int16_t)(s >= 0.0f ? s + 0.5f : s - 0.5f);
        break;
    }
    case HPM_AUDIO_PCM_S32: {
        int32_t *p = (int32_t *)base;
        p[idx] = hpm__float_to_i32(v, (float)HPM_AUDIO_Q31_SCALE);
        break;
    }
    case HPM_AUDIO_PCM_F32: {
        float *p = (float *)base;
        p[idx] = v;
        break;
    }
    default:
        break;
    }
}

/* S32 already is Q1.31: avoid a lossy float round trip at the API boundary. */
static hpm_sample_t read_sample(const void *base, hpm_audio_pcm_format_t fmt, size_t idx)
{
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    if (fmt == HPM_AUDIO_PCM_S32) {
        return ((const int32_t *)base)[idx];
    }
#endif
    return hpm_f2s(read_pcm(base, fmt, idx));
}

static void write_sample(void *base, hpm_audio_pcm_format_t fmt, size_t idx, hpm_sample_t value)
{
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    if (fmt == HPM_AUDIO_PCM_S32) {
        ((int32_t *)base)[idx] = value;
        return;
    }
#endif
    write_pcm(base, fmt, idx, hpm_s2f(value));
}

static void features_to_params(uint32_t feat, hpm_audio_params_t *p)
{
    p->vc.enable = (feat & HPM_AUDIO_FEATURE_VOLUME) ? 1 : 0;
    p->eq_user.enable = (feat & HPM_AUDIO_FEATURE_EQ) ? 1 : 0;
    p->eq_prod.enable = (feat & HPM_AUDIO_FEATURE_PRODUCT_EQ) ? 1 : 0;
    p->dbe.enable = (feat & HPM_AUDIO_FEATURE_BASS_ENHANCER) ? 1 : 0;
    p->te.enable = (feat & HPM_AUDIO_FEATURE_TREBLE_ENHANCER) ? 1 : 0;
    p->hdrm.enable = (feat & HPM_AUDIO_FEATURE_HEADROOM) ? 1 : 0;
    p->cs.enable = (feat & HPM_AUDIO_FEATURE_STEREO_WIDEN) ? 1 : 0;
    p->ve.enable = (feat & HPM_AUDIO_FEATURE_VOICE_ENHANCER) ? 1 : 0;
    p->mbc.enable = (feat & HPM_AUDIO_FEATURE_MULTIBAND_COMPRESSOR) ? 1 : 0;
    p->avl.enable = (feat & HPM_AUDIO_FEATURE_AUTO_LEVEL) ? 1 : 0;
    p->limr.enable = (feat & HPM_AUDIO_FEATURE_RMS_LIMITER) ? 1 : 0;
    p->lm.enable = (feat & HPM_AUDIO_FEATURE_LOUDNESS_MAX) ? 1 : 0;
    p->limp.enable = (feat & HPM_AUDIO_FEATURE_LIMITER) ? 1 : 0;
    p->rev.enable = (feat & HPM_AUDIO_FEATURE_REVERB) ? 1 : 0;
    p->sat.enable = (feat & HPM_AUDIO_FEATURE_SATURATION) ? 1 : 0;
    p->psa.enable = (feat & HPM_AUDIO_FEATURE_SPECTRUM) ? 1 : 0;
    p->xo.enable = (feat & HPM_AUDIO_FEATURE_CROSSOVER) ? 1 : 0;
    p->tg.mode = (feat & HPM_AUDIO_FEATURE_TONE_GEN) ? HPM_TG_CONTINUOUS : HPM_TG_OFF;
}

const hpm_audio_version_t *hpm_audio_get_version(void)
{
    return &g_hpm_audio_version;
}

hpm_audio_status_t hpm_audio_get_memory_requirements(const hpm_audio_config_t *config, hpm_audio_memory_requirements_t *requirements)
{
    if ((requirements == NULL) || !is_valid_config(config)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }

    requirements->persistent_size = align8(sizeof(struct hpm_audio_context)) + rev_bytes_for(config);
    requirements->scratch_size = scratch_bytes_for(config);
    requirements->alignment = HPM_AUDIO_ALIGNMENT;
    return HPM_AUDIO_STATUS_OK;
}

hpm_audio_status_t hpm_audio_init(hpm_audio_context_t **context, const hpm_audio_config_t *config, void *persistent_memory, size_t persistent_size)
{
    hpm_audio_context_t *ctx;
    hpm_audio_params_t params;
    size_t ctx_size = align8(sizeof(struct hpm_audio_context));
    void *rev_mem;
    size_t rev_mem_bytes;
    hpm_audio_status_t st;

    if ((context == NULL) || (persistent_memory == NULL) || !is_valid_config(config)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (persistent_size < ctx_size) {
        return HPM_AUDIO_STATUS_BUFFER_TOO_SMALL;
    }

    ctx = (hpm_audio_context_t *)persistent_memory;
    memset(ctx, 0, sizeof(*ctx));
    ctx->magic = HPM_AUDIO_CONTEXT_MAGIC;
    ctx->config = *config;

    rev_mem = (uint8_t *)persistent_memory + ctx_size;
    rev_mem_bytes = persistent_size - ctx_size;
    {
        size_t declared = rev_bytes_for(config);
        if (rev_mem_bytes > declared) {
            rev_mem_bytes = declared;
        }
    }

    hpm_audio_params_default(&params);
    features_to_params(config->enabled_features, &params);
    st = hpm_pipeline_init(&ctx->pipeline, &params, (float)config->format.sample_rate_hz, (uint16_t)config->format.channels,
                           rev_capacity_quality(config->rev_max_lines), rev_mem, (uint32_t)rev_mem_bytes);
    if (st != HPM_AUDIO_STATUS_OK) {
        ctx->magic = 0u;
        return st;
    }

    *context = ctx;
    return HPM_AUDIO_STATUS_OK;
}

hpm_audio_status_t hpm_audio_reset(hpm_audio_context_t *context)
{
    if ((context == NULL) || (context->magic != HPM_AUDIO_CONTEXT_MAGIC)) {
        return HPM_AUDIO_STATUS_NOT_INITIALIZED;
    }
    hpm_pipeline_reset(&context->pipeline);
    return HPM_AUDIO_STATUS_OK;
}

hpm_audio_status_t hpm_audio_get_latency_samples(const hpm_audio_context_t *context, uint32_t *latency_samples)
{
    if ((context == NULL) || (context->magic != HPM_AUDIO_CONTEXT_MAGIC)) {
        return HPM_AUDIO_STATUS_NOT_INITIALIZED;
    }
    if (latency_samples == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    *latency_samples = hpm_pipeline_latency_samples(&context->pipeline);
    return HPM_AUDIO_STATUS_OK;
}

hpm_audio_status_t hpm_audio_set_params(hpm_audio_context_t *context, const hpm_audio_params_t *params)
{
    if ((context == NULL) || (context->magic != HPM_AUDIO_CONTEXT_MAGIC)) {
        return HPM_AUDIO_STATUS_NOT_INITIALIZED;
    }
    if (params == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    return hpm_pipeline_set_params(&context->pipeline, params);
}

hpm_audio_status_t hpm_audio_get_params(const hpm_audio_context_t *context, hpm_audio_params_t *params)
{
    if ((context == NULL) || (context->magic != HPM_AUDIO_CONTEXT_MAGIC)) {
        return HPM_AUDIO_STATUS_NOT_INITIALIZED;
    }
    if (params == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    *params = context->pipeline.params;
    return HPM_AUDIO_STATUS_OK;
}

hpm_audio_status_t hpm_audio_get_spectrum(hpm_audio_context_t *context, int8_t *curr, int8_t *past, uint16_t *freqs, uint16_t *nbands)
{
    return hpm_audio_get_spectrum_ex(context, curr, past, freqs, nbands, NULL);
}

hpm_audio_status_t hpm_audio_get_spectrum_ex(hpm_audio_context_t *context, int8_t *curr, int8_t *past, uint16_t *freqs, uint16_t *nbands, uint32_t *updates)
{
    if ((context == NULL) || (context->magic != HPM_AUDIO_CONTEXT_MAGIC)) {
        return HPM_AUDIO_STATUS_NOT_INITIALIZED;
    }
    {
        uint32_t nupdates = hpm_psa_get_spectrum(&context->pipeline.psa, curr, past, freqs);
        if (updates != NULL) {
            *updates = nupdates;
        }
    }
    if (nbands != NULL) {
        *nbands = context->pipeline.psa.nbands;
    }
    return HPM_AUDIO_STATUS_OK;
}

hpm_audio_status_t hpm_audio_process_interleaved(hpm_audio_context_t *context, const void *input, void *output, uint32_t frame_count, void *scratch_memory,
                                                 size_t scratch_size)
{
    hpm_audio_pcm_format_t fmt;
    uint16_t channels;
    hpm_sample_t *planar[HPM_MAX_CHANNELS];
    hpm_sample_t *base;
    hpm_audio_status_t st;
    uint32_t i;
    uint16_t c;

    if ((context == NULL) || (context->magic != HPM_AUDIO_CONTEXT_MAGIC)) {
        return HPM_AUDIO_STATUS_NOT_INITIALIZED;
    }
    if ((input == NULL) || (output == NULL) || (scratch_memory == NULL)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (frame_count > context->config.max_frame_count) {
        return HPM_AUDIO_STATUS_UNSUPPORTED;
    }
    channels = (uint16_t)context->config.format.channels;
    if (scratch_size < (size_t)channels * (size_t)frame_count * sizeof(hpm_sample_t)) {
        return HPM_AUDIO_STATUS_BUFFER_TOO_SMALL;
    }
    fmt = context->config.format.pcm_format;

    base = (hpm_sample_t *)scratch_memory;
    for (c = 0; c < channels; ++c) {
        planar[c] = base + (size_t)c * frame_count;
    }

    /* De-interleave PCM -> planar working samples. */
    for (i = 0; i < frame_count; ++i) {
        for (c = 0; c < channels; ++c) {
            planar[c][i] = read_sample(input, fmt, (size_t)i * channels + c);
        }
    }

    st = hpm_pipeline_process(&context->pipeline, planar, channels, frame_count);

    /* Interleave planar working samples -> PCM. */
    for (i = 0; i < frame_count; ++i) {
        for (c = 0; c < channels; ++c) {
            write_sample(output, fmt, (size_t)i * channels + c, planar[c][i]);
        }
    }

    return st;
}

hpm_audio_status_t hpm_audio_process_interleaved_bands(hpm_audio_context_t *context, const void *input, void *output_low, void *output_high,
                                                       uint32_t frame_count, void *scratch_memory, size_t scratch_size)
{
    hpm_audio_pcm_format_t fmt;
    uint16_t channels;
    hpm_sample_t *planar[HPM_MAX_CHANNELS];
    hpm_sample_t *band_hi[HPM_MAX_CHANNELS];
    hpm_sample_t *base;
    uint32_t i;
    uint16_t c;

    if ((context == NULL) || (context->magic != HPM_AUDIO_CONTEXT_MAGIC)) {
        return HPM_AUDIO_STATUS_NOT_INITIALIZED;
    }
    if ((input == NULL) || (output_low == NULL) || (output_high == NULL) || (scratch_memory == NULL)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (frame_count > context->config.max_frame_count) {
        return HPM_AUDIO_STATUS_UNSUPPORTED;
    }
    channels = (uint16_t)context->config.format.channels;
    if (scratch_size < 2u * (size_t)channels * (size_t)frame_count * sizeof(hpm_sample_t)) {
        return HPM_AUDIO_STATUS_BUFFER_TOO_SMALL;
    }
    fmt = context->config.format.pcm_format;

    /*
     * First region: full-range planar working buffers. Second region: the
     * split-off high band (the low band reuses the full-range buffer in
     * place after the chain has run).
     */
    base = (hpm_sample_t *)scratch_memory;
    for (c = 0; c < channels; ++c) {
        planar[c] = base + (size_t)c * frame_count;
        band_hi[c] = base + ((size_t)channels + c) * frame_count;
    }

    /* De-interleave PCM -> planar working samples. */
    for (i = 0; i < frame_count; ++i) {
        for (c = 0; c < channels; ++c) {
            planar[c][i] = read_sample(input, fmt, (size_t)i * channels + c);
        }
    }

    hpm_pipeline_process_split(&context->pipeline, planar, planar, band_hi, channels, frame_count);

    /* Interleave each band's planar samples -> its own PCM output. */
    for (i = 0; i < frame_count; ++i) {
        for (c = 0; c < channels; ++c) {
            write_sample(output_low, fmt, (size_t)i * channels + c, planar[c][i]);
            write_sample(output_high, fmt, (size_t)i * channels + c, band_hi[c][i]);
        }
    }

    return HPM_AUDIO_STATUS_OK;
}
