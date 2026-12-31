/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_DSP_VC_H
#define HPM_AUDIO_DSP_VC_H

/*
 * Volume and balance control.
 *
 * Applies a smoothly ramped master volume plus a left/right balance. Balance is
 * expressed in dB of attenuation applied to the quieter side.
 */

#include "dsp_common.h"
#include "kernel/gain.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HPM_VC_MIN_VOLUME_DB (-96.0f)
#define HPM_VC_MAX_VOLUME_DB (0.0f)

typedef struct hpm_vc_params {
    int enable;
    float volume_db; /* master volume in dB, clamped to [-96, 0] */
    float balance;   /* dB; >0 shifts right, <0 shifts left */
    int mute;
    float smooth_ms; /* volume ramp time; 0 for immediate */
} hpm_vc_params_t;

typedef struct hpm_vc {
    hpm_gain_t gain[HPM_MAX_CHANNELS];
    uint16_t channels;
    float sample_rate;
} hpm_vc_t;

void hpm_vc_params_default(hpm_vc_params_t *p);

/*
 * Clamp master volume to the supported attenuation-only range. NaN and
 * positive values resolve to unity gain (0 dB), never amplification.
 */
float hpm_vc_clamp_volume_db(float volume_db);

void hpm_vc_init(hpm_vc_t *vc, const hpm_vc_params_t *p, float sample_rate, uint16_t channels);
void hpm_vc_set_params(hpm_vc_t *vc, const hpm_vc_params_t *p);

/*
 * Update only the runtime volume target, preserving balance, mute and ramp
 * configuration established by hpm_vc_set_params().
 */
void hpm_vc_set_volume_target_db(hpm_vc_t *vc, const hpm_vc_params_t *p, float volume_db);

/* Apply the volume change immediately. */
void hpm_vc_set_volume_now(hpm_vc_t *vc, float volume_db);

void hpm_vc_reset(hpm_vc_t *vc);
void hpm_vc_process_channel(hpm_vc_t *vc, uint16_t ch, hpm_sample_t *buf, uint32_t n);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_DSP_VC_H */
