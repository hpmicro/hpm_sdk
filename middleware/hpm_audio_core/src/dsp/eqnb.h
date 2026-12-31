/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_DSP_EQNB_H
#define HPM_AUDIO_DSP_EQNB_H

/*
 * Cascaded peaking filters with optional high-pass and low-pass sections. The pipeline uses
 * separate user and product equalizers. An empty cascade passes samples through.
 */

#include "dsp_common.h"
#include "hpm_audio_types.h"
#include "kernel/biquad.h"
#include "kernel/svf.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef HPM_EQ_MAX_BANDS
#define HPM_EQ_MAX_BANDS 10
#endif

/* peaking bands + optional HPF + optional LPF */
#define HPM_EQ_MAX_SECTIONS (HPM_EQ_MAX_BANDS + 2)

typedef struct hpm_eq_band {
    float freq_hz; /* active bands: [1, Nyquist) Hz */
    float gain_db; /* [-24, 24] dB */
    float q;       /* [0.05, 50] */
} hpm_eq_band_t;

typedef struct hpm_eqnb_params {
    int enable;      /* 0/1 */
    uint16_t nbands; /* 0..HPM_EQ_MAX_BANDS */
    hpm_eq_band_t bands[HPM_EQ_MAX_BANDS];
    int hpf_enable; /* 0/1 */
    float hpf_hz;   /* [1, 24000], and below Nyquist when enabled */
    int lpf_enable; /* 0/1 */
    float lpf_hz;   /* [1, 24000], and below Nyquist when enabled */
} hpm_eqnb_params_t;

typedef struct hpm_eqnb {
    uint16_t nsections;
    uint8_t hpf_on, lpf_on;
    hpm_biquad_coef_t coefs[HPM_EQ_MAX_SECTIONS];
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    hpm_biquad_wide_state_t states[HPM_MAX_CHANNELS][HPM_EQ_MAX_SECTIONS];
#else
    hpm_biquad_state_t states[HPM_MAX_CHANNELS][HPM_EQ_MAX_SECTIONS];
#endif
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    int32_t coef_fraction[HPM_EQ_MAX_SECTIONS][5]; /* Q54 residuals relative to Q27 base */
    uint8_t extended[HPM_EQ_MAX_SECTIONS];
#else
    hpm_svf_coef_t svf[HPM_EQ_MAX_SECTIONS];
    hpm_svf_state_t svf_state[HPM_MAX_CHANNELS][HPM_EQ_MAX_SECTIONS];
    float mix[HPM_EQ_MAX_SECTIONS][3];
#endif
    uint16_t channels;
    float sample_rate;
    int enable;
} hpm_eqnb_t;

void hpm_eqnb_params_default(hpm_eqnb_params_t *p);

/*
 * All active values must be finite and in the ranges above. When both corner
 * filters are enabled, hpf_hz must be lower than lpf_hz. Invalid init creates
 * a safe disabled instance and reports INVALID_ARGUMENT. Invalid set_params
 * leaves the complete running state and coefficients unchanged.
 */
hpm_audio_status_t hpm_eqnb_init(hpm_eqnb_t *eq, const hpm_eqnb_params_t *p, float sample_rate, uint16_t channels);
/*
 * Reenabling or changing section topology clears filter history.
 */
hpm_audio_status_t hpm_eqnb_set_params(hpm_eqnb_t *eq, const hpm_eqnb_params_t *p);
void hpm_eqnb_reset(hpm_eqnb_t *eq);
void hpm_eqnb_process_channel(hpm_eqnb_t *eq, uint16_t ch, hpm_sample_t *buf, uint32_t n);

/*
 * Combined magnitude response of the implemented coefficients (linear),
 * including SVF or extended coefficient precision, across all sections.
 */
float hpm_eqnb_magnitude(const hpm_eqnb_t *eq, float freq_hz);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_DSP_EQNB_H */
