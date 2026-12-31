/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_TYPES_H
#define HPM_AUDIO_TYPES_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum hpm_audio_status {
    HPM_AUDIO_STATUS_OK = 0,
    HPM_AUDIO_STATUS_INVALID_ARGUMENT = 1,
    HPM_AUDIO_STATUS_UNSUPPORTED = 2,
    HPM_AUDIO_STATUS_BUFFER_TOO_SMALL = 3, /* provided arena/buffer short */
    HPM_AUDIO_STATUS_NOT_INITIALIZED = 4,
    /*
     * feature/storage not declared
     * at init (e.g. rev enable without HPM_AUDIO_FEATURE_REVERB)
     */
    HPM_AUDIO_STATUS_NOT_PROVISIONED = 5,
    /* Use hpm_audio_process_interleaved_bands() for crossover outputs. */
    HPM_AUDIO_STATUS_XO_BANDS_DROPPED = 6
} hpm_audio_status_t;

typedef enum hpm_audio_pcm_format {
    HPM_AUDIO_PCM_S16 = 0,
    HPM_AUDIO_PCM_S32 = 1,
    HPM_AUDIO_PCM_F32 = 2
} hpm_audio_pcm_format_t;

typedef enum hpm_audio_channel_layout {
    HPM_AUDIO_MONO = 1,
    HPM_AUDIO_STEREO = 2
} hpm_audio_channel_layout_t;

typedef enum hpm_audio_feature {
    HPM_AUDIO_FEATURE_VOLUME = 1u << 0,          /* VC  */
    HPM_AUDIO_FEATURE_EQ = 1u << 1,              /* EQNB (user) */
    HPM_AUDIO_FEATURE_BASS_ENHANCER = 1u << 2,   /* DBE */
    HPM_AUDIO_FEATURE_TREBLE_ENHANCER = 1u << 3, /* TE  */
    HPM_AUDIO_FEATURE_LIMITER = 1u << 4,         /* LIMP (peak) */
    HPM_AUDIO_FEATURE_AUTO_LEVEL = 1u << 5,      /* AVL */
    /* Reserve reverb delay storage during initialization. */
    HPM_AUDIO_FEATURE_REVERB = 1u << 6,
    HPM_AUDIO_FEATURE_SATURATION = 1u << 7, /* SAT */
    HPM_AUDIO_FEATURE_SPECTRUM = 1u << 8,   /* PSA */
    /* Deliver low and high outputs through hpm_audio_process_interleaved_bands(). */
    HPM_AUDIO_FEATURE_CROSSOVER = 1u << 9,
    HPM_AUDIO_FEATURE_STEREO_WIDEN = 1u << 10,        /* CS  */
    HPM_AUDIO_FEATURE_LOUDNESS_MAX = 1u << 11,        /* LM  */
    HPM_AUDIO_FEATURE_PRODUCT_EQ = 1u << 12,          /* PR_EQNB */
    HPM_AUDIO_FEATURE_RMS_LIMITER = 1u << 13,         /* LIMR */
    HPM_AUDIO_FEATURE_TONE_GEN = 1u << 14,            /* TG  */
    HPM_AUDIO_FEATURE_VOICE_ENHANCER = 1u << 15,      /* VE  */
    HPM_AUDIO_FEATURE_HEADROOM = 1u << 16,            /* HDRM */
    HPM_AUDIO_FEATURE_MULTIBAND_COMPRESSOR = 1u << 17 /* MBC */
} hpm_audio_feature_t;

typedef struct hpm_audio_format {
    uint32_t sample_rate_hz;
    hpm_audio_channel_layout_t channels;
    hpm_audio_pcm_format_t pcm_format;
} hpm_audio_format_t;

typedef struct hpm_audio_config {
    hpm_audio_format_t format;
    uint32_t max_frame_count;
    /*
     * Modules selected here start enabled with their default parameters.
     * REVERB additionally uses its bit to provision variable delay storage;
     * the other current modules have fixed state in the context.
     */
    uint32_t enabled_features;
    /*
     * Maximum reverb delay lines. Zero selects 12. Other values round up to the next tier (4,
     * 8 or 12), capped at 12.
     */
    uint32_t rev_max_lines;
} hpm_audio_config_t;

typedef struct hpm_audio_memory_requirements {
    size_t persistent_size;
    size_t scratch_size;
    size_t alignment;
} hpm_audio_memory_requirements_t;

typedef struct hpm_audio_version {
    uint16_t major;
    uint16_t minor;
    uint16_t patch;
    const char *name;
} hpm_audio_version_t;

typedef struct hpm_audio_context hpm_audio_context_t;

#ifdef __cplusplus
}
#endif

#endif
