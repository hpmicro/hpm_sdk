/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_DSP_HDRM_H
#define HPM_AUDIO_DSP_HDRM_H

/*
 * Applies pre-attenuation based on the largest estimated steady-state boost of the enabled
 * stages. A positive offset_db reduces the reserved headroom.
 */

#include "dsp_common.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hpm_hdrm_params {
    int enable;
    float offset_db;        /* reclaimed level below the full compensation (>= 0) */
    float max_pre_atten_db; /* max pre-attenuation cap (>0); 0 = use max_boost directly */
    float target_lufs;      /* reserved metadata: no LUFS measurement/control */
    float ceiling_dbtp;     /* reserved metadata: no true-peak limiter */
    int adaptive_release;   /* 1 = adaptive release (slower decay on transients) */
    /*
     * 1 = include externally supplied freq_peak_db;
     * no spectral predictor runs in this module
     */
    int peak_predict;
} hpm_hdrm_params_t;

typedef struct hpm_hdrm {
    int enable;
    float offset_db;
    float max_pre_atten_db; /* max pre-attenuation cap; 0 = unlimited */
    float pre_gain;         /* linear pre-attenuation (<= 1) */
    float target_pre_gain;  /* release target for pre_gain */
    float target_lufs;
    float ceiling_dbtp;
    int adaptive_release;
    int peak_predict;
    float peak_env;     /* tracked peak envelope for adaptive release */
    float release_coef; /* reference coefficient per 256 frames at 48 kHz */
    float release_step; /* per-frame recovery fraction */
    float slow_release_step;
    float peak_decay;
    float release_error; /* compensated sum prevents long-release stalls */
    float freq_peak_db;  /* frequency-predicted worst-case peak */
} hpm_hdrm_t;

void hpm_hdrm_params_default(hpm_hdrm_params_t *p);

void hpm_hdrm_init(hpm_hdrm_t *h, const hpm_hdrm_params_t *p);
/*
 * Init uses 48 kHz. Set the actual rate before processing; invalid rates
 * leave the current timing unchanged.
 */
void hpm_hdrm_set_sample_rate(hpm_hdrm_t *h, float sample_rate);
void hpm_hdrm_set_params(hpm_hdrm_t *h, const hpm_hdrm_params_t *p);
void hpm_hdrm_reset(hpm_hdrm_t *h);

/*
 * Recompute the pre-attenuation from the worst-case boost (dB) of the enabled
 * boost section. Call whenever the filter parameters change.
 */
void hpm_hdrm_set_max_boost_db(hpm_hdrm_t *h, float max_boost_db);

/* Applied pre-attenuation in dB (<= 0). */
float hpm_hdrm_gain_db(const hpm_hdrm_t *h);

void hpm_hdrm_process(hpm_hdrm_t *h, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_DSP_HDRM_H */
