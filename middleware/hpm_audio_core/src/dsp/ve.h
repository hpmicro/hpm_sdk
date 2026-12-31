/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_DSP_VE_H
#define HPM_AUDIO_DSP_VE_H

#define HPM_VE_FILTER_TRANSITION_API 1

/*
 * Voice Enhancer.
 *
 * Processing chain (all stages independently bypassable):
 * 1. High-pass filter (removes rumble / plosives)
 * 2. Low-pass filter (removes hiss above voice band)
 * 3. Presence boost (parametric EQ band in 1-5 kHz region)
 * 4. De-esser (4-9 kHz band detector; attenuation applies to full band)
 * 5. Noise gate / expander (suppresses low-level noise floor)
 * 6. Compressor (optional, smooths dynamic range)
 *
 * Supports mono, stereo, and mono-in-stereo. f32/q31 via hpm_num.
 */

#include "dsp_common.h"
#include "hpm_audio_types.h"
#include "kernel/biquad.h"
#include "kernel/svf.h"

#ifdef __cplusplus
extern "C" {
#endif

#if HPM_AUDIO_NUM == HPM_NUM_Q31
/*
 * Keep Q31 fractional precision with wide intermediate signals; saturate to
 * Q31 only at module output. Linear filters use Q54 residuals for low-frequency
 * or high-Q designs.
 */
typedef hpm_biquad_wide_state_t hpm_ve_filter_state_t;
#else
typedef hpm_biquad_state_t hpm_ve_filter_state_t;
#endif

typedef struct hpm_ve_params {
    int enable; /* all enable/low_mips fields are strict 0/1 */

    /* High-pass: removes rumble below voice range */
    int hpf_enable;
    float hpf_hz; /* cutoff, typically 80-150 Hz */
    float hpf_q;

    /* Low-pass: removes hiss above voice range */
    int lpf_enable;
    float lpf_hz; /* cutoff, typically 8-12 kHz */
    float lpf_q;

    /* Presence boost: clarity in the 1-5 kHz range */
    int presence_enable;
    float presence_hz; /* centre frequency */
    float presence_q;
    float presence_db; /* boost amount */

    /*
     * De-esser: 4-9 kHz band-triggered full-band attenuation.
     * The bandpass only drives detection; the resulting gain multiplies
     * the full-band signal.
     */
    int deesser_enable;
    float deesser_hz;        /* detection frequency */
    float deesser_q;         /* detection bandwidth */
    float deesser_thresh_db; /* threshold above which attenuation kicks in */
    float deesser_ratio;     /* compression ratio (e.g. 4:1) */
    float deesser_attack_ms;
    float deesser_release_ms;

    /* Noise gate / expander with open/close hysteresis */
    int gate_enable;
    float gate_open_db;    /* envelope above this opens the gate */
    float gate_close_db;   /* envelope below this starts closing (<= open) */
    float gate_range_db;   /* max attenuation when fully closed */
    float gate_attack_ms;  /* time to open (gain rises towards 1) */
    float gate_release_ms; /* time to close (gain falls towards range) */
    float gate_hold_ms;    /* hold time before closing starts */

    /* Compressor (optional) */
    int comp_enable;
    float comp_thresh_db;
    float comp_ratio; /* e.g. 3.0 for 3:1 */
    float comp_attack_ms;
    float comp_release_ms;
    float comp_makeup_db; /* output makeup gain */

    /* Low MIPS mode: reduces processing complexity */
    int low_mips; /* 1 = skip de-esser (other stages unchanged) */
    /*
     * Active linear-filter retuning time, 0..1000ms; default 500ms.
     * Zero explicitly requests immediate coefficient changes.
     */
    float filter_transition_ms;
} hpm_ve_params_t;

typedef struct hpm_ve {
    int enable;
    float sample_rate;
    hpm_ve_params_t transition_current, transition_origin, transition_target;
    uint32_t transition_length, transition_remaining;
    uint32_t transition_interval, transition_countdown;

    /*
     * The *_att_coef / *_rel_coef below store incremental smoothing weights
     * 1-exp(-1/(time*fs)), not the near-unity pole. Zero time gives weight 1.
     * This preserves long-time-constant precision without extra state.
     */

    /* Filter stages */
    int hpf_enable;
    int lpf_enable;
    int presence_enable;
    hpm_biquad_coef_t hpf_coef;
    hpm_biquad_coef_t lpf_coef;
    hpm_biquad_coef_t presence_coef; /* Q31: internal bandpass; F32: peaking */
    hpm_ve_filter_state_t hpf_state[HPM_MAX_CHANNELS];
    hpm_ve_filter_state_t lpf_state[HPM_MAX_CHANNELS];
    hpm_ve_filter_state_t presence_state[HPM_MAX_CHANNELS]; /* Q31 band history */

#if HPM_AUDIO_NUM == HPM_NUM_Q31
    int32_t filter_fraction[3][5];
    uint8_t filter_extended[3];
#else
    hpm_svf_coef_t filter_svf[3];
    hpm_svf_state_t filter_state[3][HPM_MAX_CHANNELS];
    float presence_mix;
#endif

    /* De-esser */
    int deesser_enable;
    hpm_biquad_coef_t deesser_det_coef; /* detection bandpass */
    hpm_ve_filter_state_t deesser_det_state[HPM_MAX_CHANNELS];
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    int32_t deesser_fraction[5];
    int deesser_extended;
#else
    hpm_svf_coef_t deesser_svf;
    hpm_svf_state_t deesser_svf_state[HPM_MAX_CHANNELS];
#endif
    float deesser_thresh_lin;
    float deesser_ratio;
    float deesser_exp;
    float deesser_att_coef;
    float deesser_rel_coef;
    float deesser_env[HPM_MAX_CHANNELS];

    /* Noise gate */
    int gate_enable;
    float gate_open_lin;
    float gate_close_lin;
    float gate_range_lin; /* minimum gain when closed */
    float gate_att_coef;
    float gate_rel_coef;
    float gate_hold_samples;
    float gate_env[HPM_MAX_CHANNELS];
    float gate_hold_counter[HPM_MAX_CHANNELS];
    float gate_gain[HPM_MAX_CHANNELS];
    uint8_t gate_open[HPM_MAX_CHANNELS]; /* hysteresis state: 1 = open */

    /* Compressor */
    int comp_enable;
    float comp_thresh_lin;
    float comp_ratio;
    float comp_exp;
    float comp_att_coef;
    float comp_rel_coef;
    float comp_makeup_lin;
    float comp_env[HPM_MAX_CHANNELS];
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    int32_t presence_mix_q27; /* gain of normalized bandpass added to dry input */
#endif
} hpm_ve_t;

void hpm_ve_params_default(hpm_ve_params_t *p);

/*
 * Strict validation windows: frequencies [1, 24000] Hz (and below Nyquist for
 * an active stage), Q [0.05, 50], EQ gain [-24, 24] dB, thresholds [-120, 0]
 * dB, ratios [1, 100], all times [0, 10000] ms, gate range [0, 120] dB, and
 * compressor makeup [-40, 60] dB. gate_close_db must not exceed gate_open_db;
 * filter_transition_ms must be finite in [0, 1000] ms; sampling rate must
 * also fit the 32-bit transition sample counter. Active HPF/LPF edges must not cross. Every float must be finite. Invalid
 * init creates a safe disabled instance; invalid set_params changes no state.
 */
hpm_audio_status_t hpm_ve_init(hpm_ve_t *ve, const hpm_ve_params_t *p, float sample_rate);
/*
 * Reenabling resets the affected stages. With filter enables unchanged, active frequency and Q
 * changes interpolate logarithmically and presence gain interpolates in dB over
 * filter_transition_ms. A new target starts from the current values. Zero applies it
 * immediately. Reset applies the final target and clears history.
 */
hpm_audio_status_t hpm_ve_set_params(hpm_ve_t *ve, const hpm_ve_params_t *p);
void hpm_ve_reset(hpm_ve_t *ve);

void hpm_ve_process(hpm_ve_t *ve, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_DSP_VE_H */
