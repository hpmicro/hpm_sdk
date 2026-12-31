/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_H
#define HPM_AUDIO_H

#include "hpm_audio_types.h"

#ifdef __cplusplus
extern "C" {
#endif

const hpm_audio_version_t *hpm_audio_get_version(void);

hpm_audio_status_t hpm_audio_get_memory_requirements(const hpm_audio_config_t *config, hpm_audio_memory_requirements_t *requirements);

hpm_audio_status_t hpm_audio_init(hpm_audio_context_t **context, const hpm_audio_config_t *config, void *persistent_memory, size_t persistent_size);

hpm_audio_status_t hpm_audio_reset(hpm_audio_context_t *context);

/* Returns the sum of active saturation and limiter delays in base-rate samples. */
hpm_audio_status_t hpm_audio_get_latency_samples(const hpm_audio_context_t *context, uint32_t *latency_samples);

/*
 * Processes interleaved PCM. With crossover enabled, writes full-range output and returns
 * HPM_AUDIO_STATUS_XO_BANDS_DROPPED. Use hpm_audio_process_interleaved_bands() to receive both
 * bands.
 */
hpm_audio_status_t hpm_audio_process_interleaved(hpm_audio_context_t *context, const void *input, void *output, uint32_t frame_count, void *scratch_memory,
                                                 size_t scratch_size);

/*
 * Writes one interleaved block per crossover band in the configured PCM format. With crossover
 * disabled, the low output receives full-range audio and the high output receives silence.
 * Size scratch storage with hpm_audio_get_memory_requirements().
 */
hpm_audio_status_t hpm_audio_process_interleaved_bands(hpm_audio_context_t *context, const void *input, void *output_low, void *output_high,
                                                       uint32_t frame_count, void *scratch_memory, size_t scratch_size);

#ifdef __cplusplus
}
#endif

#endif
