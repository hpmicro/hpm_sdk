/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_DSP_LM_H
#define HPM_AUDIO_DSP_LM_H

/*
 * Combines optional speaker high-pass filtering, preset drive and a look-ahead limiter. Effect
 * level selects the drive and release time. Output attenuation trims the limited signal.
 */

#include "dsp_common.h"
#include "hpm_audio_types.h"
#include "limp.h"
#include "kernel/svf.h"
#include "kernel/biquad.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum hpm_lm_effect {
    HPM_LM_GENTLE = 0,
    HPM_LM_MEDIUM = 1,
    HPM_LM_EXTREME = 2
} hpm_lm_effect_t;

typedef struct hpm_lm_params {
    int enable;
    hpm_lm_effect_t effect;
    float compressor_gain_db; /* additional makeup (0-6 dB) */
    float attenuation_db;     /* output attenuation (0-6 dB, positive number) */
    int speaker_hpf_enable;
    float speaker_cutoff_hz; /* Must be below Nyquist when HPF is enabled. */
} hpm_lm_params_t;

typedef struct hpm_lm {
    int enable;
    float makeup;    /* effect drive + target compressor gain */
    float out_atten; /* linear output attenuation */
    int hpf_on;
    hpm_biquad_coef_t hpf;
    hpm_biquad_state_t hpf_state[HPM_MAX_CHANNELS];
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    int64_t hpf_error[HPM_MAX_CHANNELS][2];
    int32_t hpf_fraction[5];
    int hpf_extended;
    hpm_biquad_wide_state_t hpf_wide[HPM_MAX_CHANNELS];
#else
    hpm_svf_coef_t hpf_svf;
    hpm_svf_state_t hpf_svf_state[HPM_MAX_CHANNELS];
#endif
    hpm_limp_t limiter;
    uint16_t channels;
    float sample_rate;
} hpm_lm_t;

void hpm_lm_params_default(hpm_lm_params_t *p);

hpm_audio_status_t hpm_lm_init(hpm_lm_t *m, const hpm_lm_params_t *p, float sample_rate, uint16_t channels);
/*
 * Reenabling resets buffered audio and detector history. Reenabling only the
 * HPF clears its filter state, preserving the active limiter. Identical
 * updates preserve history. Q31 HPF uses rounding-error feedback and extended low-frequency
 * coefficients and wide integer history; filtered headroom is retained through
 * the limiter delay. F32 uses a compensated state-variable high-pass.
 */
hpm_audio_status_t hpm_lm_set_params(hpm_lm_t *m, const hpm_lm_params_t *p);
void hpm_lm_reset(hpm_lm_t *m);

void hpm_lm_process(hpm_lm_t *m, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_DSP_LM_H */
