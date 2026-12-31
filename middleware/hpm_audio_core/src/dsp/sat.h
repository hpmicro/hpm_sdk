/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_DSP_SAT_H
#define HPM_AUDIO_DSP_SAT_H

/*
 * Applies a mildly asymmetric saturation curve. LOW runs at the input rate. NORMAL and HIGH
 * mix dry and wet audio at the oversampled rate before FIR decimation.
 */

#include "dsp_common.h"
#include "hpm_audio_types.h"
#include "kernel/fir.h"
#include "kernel/gain.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HPM_SAT_MAX_OS_STAGES 2U

typedef enum hpm_sat_quality {
    HPM_SAT_LOW = 0,    /* 1x */
    HPM_SAT_NORMAL = 1, /* 2x */
    HPM_SAT_HIGH = 2    /* 4x */
} hpm_sat_quality_t;

typedef struct hpm_sat_params {
    int enable; /* 0/1 */
    hpm_sat_quality_t quality;
    float drive;     /* curve intensity [0, 1] */
    float mix;       /* dry/nonlinear blend [0, 1] */
    float output_db; /* output trim [-24, 12] dB */
} hpm_sat_params_t;

typedef struct hpm_sat_dc {
    float x1;
    float y1;
} hpm_sat_dc_t;

typedef struct hpm_sat_final_down {
    float history[61];
    uint16_t pos;
} hpm_sat_final_down_t;

typedef struct hpm_sat_normal_down {
    float history[74];
    uint16_t pos;
} hpm_sat_normal_down_t;

typedef union hpm_sat_down {
    hpm_sat_normal_down_t normal_final;
    hpm_fir_halfband_down_state_t normal;
    struct {
        hpm_fir_halfband_down_state_t inner;
        hpm_sat_final_down_t outer;
    } high;
} hpm_sat_down_t;

typedef struct hpm_sat {
    int enable;
    hpm_sat_quality_t quality;
    uint16_t channels;
    uint16_t os_factor;
    uint16_t os_stages;
    uint16_t latency_samples;
    float sample_rate;
    float dc_coef;

    hpm_gain_t drive_smooth;
    hpm_gain_t mix_smooth;
    hpm_gain_t out_smooth;

    hpm_sat_dc_t dc[HPM_MAX_CHANNELS];
    hpm_fir_halfband_up_state_t up[HPM_MAX_CHANNELS][HPM_SAT_MAX_OS_STAGES];
    hpm_sat_down_t down[HPM_MAX_CHANNELS];
} hpm_sat_t;

void hpm_sat_params_default(hpm_sat_params_t *p);

/*
 * quality must be a declared enum and every float must be finite and in its
 * documented range. Invalid init creates a safe disabled NORMAL instance and
 * reports INVALID_ARGUMENT. Invalid set_params leaves quality, latency,
 * smoothing targets, and all signal history unchanged.
 */
hpm_audio_status_t hpm_sat_init(hpm_sat_t *s, const hpm_sat_params_t *p, float sample_rate, uint16_t channels);
/*
 * Reenabling or changing quality clears oversampling/DC signal history.
 * This can produce a restart transient and changes processing latency;
 * select quality before playback when seamless output is required.
 * Parameter smoothing is retained; identical updates preserve history.
 */
hpm_audio_status_t hpm_sat_set_params(hpm_sat_t *s, const hpm_sat_params_t *p);
void hpm_sat_reset(hpm_sat_t *s);

void hpm_sat_process(hpm_sat_t *s, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n);

/*
 * Nearest whole-sample latency of the selected quality at the base rate.
 * Exact group delay: LOW=0, NORMAL=14.5, HIGH=30.25 samples.
 * Integer report: LOW=0, NORMAL=15, HIGH=30 samples.
 */
uint16_t hpm_sat_get_latency_samples(const hpm_sat_t *s);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_DSP_SAT_H */
