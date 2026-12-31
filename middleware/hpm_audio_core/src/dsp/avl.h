/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_DSP_AVL_H
#define HPM_AUDIO_DSP_AVL_H

/*
 * Adjusts linked channel gain toward a target RMS or K-weighted level. Maximum boost and cut
 * bound the gain.
 */

#include "dsp_common.h"
#include "hpm_audio_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hpm_avl_params {
    int enable;
    float target_db;    /* desired RMS / approximate K-weighted level in dBFS */
    float max_boost_db; /* maximum upward gain */
    float max_cut_db;   /* maximum downward gain (positive number) */
    float time_ms;      /* loudness integration / adaptation time */
    int loudness_mode;  /* 0 = RMS, 1 = approximate K-weighted level */
    int low_mips;       /* 1 = average four energies per control update */
} hpm_avl_params_t;

typedef struct hpm_avl {
    int enable;
    float target_lin;
    float max_gain; /* linear upper bound */
    float min_gain; /* linear lower bound */
    float rms_state;
    float rms_coef;
    float detector_coef;   /* coefficient at the actual detector update rate */
    float detector_weight; /* accurate 1-pole increment, including long times */
    float rms_error;       /* compensated increment rounding history */
    float gain_error;
    float overload_energy; /* fast detector used only after peak overload */
    float overload_weight;
    int overload_active;
    float gain; /* current applied gain (linear) */
    float sample_rate;

    /* K-weighted loudness detector (loudness_mode == 1). */
    int loudness_mode;
    int low_mips;
    uint32_t detector_phase;   /* persistent decimation phase across blocks */
    float detector_energy_sum; /* all samples contribute before decimation */
    float k_shelf[5];          /* b0,b1,b2,a1,a2 (pre high-shelf) */
    float k_hpf[5];            /* b0,b1,b2,a1,a2 (RLB high-pass) */
    float k_shelf_st[HPM_MAX_CHANNELS][4];
    float k_hpf_st[HPM_MAX_CHANNELS][4];
} hpm_avl_t;

void hpm_avl_params_default(hpm_avl_params_t *p);

hpm_audio_status_t hpm_avl_init(hpm_avl_t *a, const hpm_avl_params_t *p, float sample_rate);
/*
 * Disabled-to-enabled starts with fresh signal and detector history,
 * including unity startup gain. Equivalent active updates preserve history.
 */
hpm_audio_status_t hpm_avl_set_params(hpm_avl_t *a, const hpm_avl_params_t *p);
void hpm_avl_reset(hpm_avl_t *a);

/*
 * Linked peak detection reduces gain on overload. Recovery returns to the slow detector when
 * its level is within about 1 dB.
 */
void hpm_avl_process(hpm_avl_t *a, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n);

/* Current gain in linear units. */
float hpm_avl_get_gain(const hpm_avl_t *a);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_DSP_AVL_H */
