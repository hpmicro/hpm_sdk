/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_DSP_TE_H
#define HPM_AUDIO_DSP_TE_H

/*
 * High-shelf treble boost. F32 uses a compensated state-variable filter and Q31 uses a wide
 * direct-form filter. Zero boost passes samples through. Both low_mips settings use the same
 * filter.
 */

#include "dsp_common.h"
#include "hpm_audio_types.h"
#include "kernel/biquad.h"
#include "kernel/svf.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hpm_te_params {
    int enable;      /* 0/1 */
    float effect_db; /* treble boost [0, 24] dB */
    float corner_hz; /* [1, 24000], and below Nyquist when enabled */
    float q;         /* shelf transition Q [0.1, 20] */
    int low_mips;    /* reserved, accepts 0 or 1 */
} hpm_te_params_t;

typedef struct hpm_te {
    hpm_biquad_coef_t shelf;
    float output_scale;
#if HPM_AUDIO_NUM == HPM_NUM_F32
    hpm_svf_coef_t svf;
    hpm_svf_state_t svf_state[HPM_MAX_CHANNELS];
    float svf_m0, svf_m1, svf_m2;
#endif
    int enable;
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    hpm_biquad_wide_state_t state[HPM_MAX_CHANNELS];
#else
    hpm_biquad_state_t state[HPM_MAX_CHANNELS];
#endif
    uint16_t channels;
    float sample_rate;
} hpm_te_t;

void hpm_te_params_default(hpm_te_params_t *p);

/*
 * All numeric parameters must be finite. Invalid init creates a safe disabled
 * instance and reports INVALID_ARGUMENT. Invalid set_params leaves the
 * complete running state and coefficients unchanged.
 */
hpm_audio_status_t hpm_te_init(hpm_te_t *t, const hpm_te_params_t *p, float sample_rate, uint16_t channels);
/*
 * Reenabling clears filter history.
 */
hpm_audio_status_t hpm_te_set_params(hpm_te_t *t, const hpm_te_params_t *p);
void hpm_te_reset(hpm_te_t *t);
void hpm_te_process_channel(hpm_te_t *t, uint16_t ch, hpm_sample_t *buf, uint32_t n);

float hpm_te_magnitude(const hpm_te_t *t, float freq_hz);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_DSP_TE_H */
