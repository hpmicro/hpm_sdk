/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_DSP_LIMR_H
#define HPM_AUDIO_DSP_LIMR_H

/*
 * Limits RMS relative to full scale or the pipeline input. With smooth disabled, a zero
 * rms_window_ms selects block RMS and a positive value selects an exponential detector. Smooth
 * mode ramps a linked gain across intervals of up to 64 frames and requires zero attack,
 * release and window times.
 */

#include "dsp_common.h"
#include "hpm_audio_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum hpm_limr_reference {
    HPM_LIMR_REF_INPUT = 0,
    HPM_LIMR_REF_0DBFS = 1
} hpm_limr_reference_t;

typedef struct hpm_limr_params {
    int enable;
    int smooth; /* 0: strict block ceiling; 1: energy smoothing + gain ramp */
    float threshold_db;
    float attack_ms;
    float release_ms;
    float rms_window_ms; /* 0 = block RMS; > 0 = exponential detector extension */
    hpm_limr_reference_t reference;
} hpm_limr_params_t;

typedef struct hpm_limr {
    int enable;
    int smooth;
    float reference_energy;
    float smooth_alpha;
    float threshold_lin;
    float rms_state; /* mean-square accumulator */
    float rms_coef;
    float gain;
    float att_coef;
    float rel_coef;
    hpm_limr_reference_t reference;
    float sample_rate;
} hpm_limr_t;

void hpm_limr_params_default(hpm_limr_params_t *p);

hpm_audio_status_t hpm_limr_init(hpm_limr_t *l, const hpm_limr_params_t *p, float sample_rate);
/*
 * Reenabling or changing smooth mode clears detector and gain history.
 * Identical updates preserve running history.
 */
hpm_audio_status_t hpm_limr_set_params(hpm_limr_t *l, const hpm_limr_params_t *p);
void hpm_limr_reset(hpm_limr_t *l);

void hpm_limr_process(hpm_limr_t *l, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n);

/*
 * Pipeline form for REF_INPUT. `input_rms` is measured at the effective source
 * of this same block: the physical entrance normally, or after TG when TG
 * replaces the physical input. REF_0DBFS ignores it. Standalone
 * hpm_limr_process() measures its own input block, which gives the same
 * semantics when LIMR is used alone.
 */
void hpm_limr_process_with_input_rms(hpm_limr_t *l, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n, float input_rms);

/* Channel-linked RMS helper shared with the pipeline reference tap. */
float hpm_limr_measure_rms(hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_DSP_LIMR_H */
