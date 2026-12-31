/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_DSP_REV_H
#define HPM_AUDIO_DSP_REV_H

/*
 * Mono and stereo reverb with early reflections, input diffusion and a 4-, 8- or 12-line
 * feedback delay network. Both backends use float for the feedback network. Size the delay
 * storage with hpm_rev_memory_bytes(). The allocated line count caps runtime quality.
 */

#include "dsp_common.h"
#include "hpm_audio_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HPM_REV_MAX_LINES 12
#define HPM_REV_DIFFUSERS 4
#define HPM_REV_ER_TAPS   12

/*
 * Longest pre-delay parameter (ms). The pre-delay storage additionally
 * covers the early-reflection tap span so every ER tap stays addressable.
 */
#define HPM_REV_MAX_PREDELAY_MS 100.0f

typedef enum hpm_rev_quality {
    HPM_REV_LITE = 0,
    HPM_REV_NORMAL = 1,
    HPM_REV_HIGH = 2
} hpm_rev_quality_t;

typedef struct hpm_rev_params {
    int enable;
    hpm_rev_quality_t quality;
    float mix;          /* 0..1 */
    float pre_delay_ms; /* 0..100 */
    /* Nominal decay time. Diffusion, damping and feedback gain affect the measured decay. */
    float rt60_ms;
    float room_size; /* 0..1 delay scaling */
    float diffusion; /* 0..1 input diffusion */
    float damping;   /* 0..1 HF absorption; 1 kHz reference anchored to 48 kHz design */
    float low_cut_hz;
    float high_cut_hz;
    float width;        /* 0 mono wet, 1 natural, >1 wider */
    float er_level;     /* early reflection gain */
    float late_level;   /* late FDN gain */
    float mod_depth_ms; /* delay modulation depth */
    float mod_rate_hz;  /* 0 disables the offset through a 35ms activation fade. */
} hpm_rev_params_t;

typedef struct hpm_rev {
    int enable;
    hpm_rev_quality_t quality;
    uint16_t lines;     /* active line count (clamped to lines_cap) */
    uint16_t lines_cap; /* provisioned capacity: 4/8/12 */
    uint16_t channels;
    float sample_rate;
    float inv_sample_rate; /* precomputed: divisions become multiplies */

    float mix;
    float mix_target;
    float er_level;
    float er_level_target;
    float late_level;
    float late_level_target;
    float width;
    float width_target;
    float diffusion_gain;
    float diffusion_gain_target;
    float damping_alpha;
    float damping_alpha_target;
    float mod_depth_samples;
    float mod_depth_samples_target;
    float mod_rate_hz;
    float mod_rate_hz_target;
    float wet_lpf_alpha;
    float wet_lpf_alpha_target;
    float wet_hpf_alpha;
    float wet_hpf_alpha_target;
    float smooth_alpha;
    float wet_lpf_float_state[HPM_MAX_CHANNELS];
    float wet_hpf_float_state[HPM_MAX_CHANNELS];

    /*
     * Fixed loop-input high-pass (~190 Hz): keeps sustained LF energy out
     * of the feedback network, which is where clamp hits otherwise come
     * from. One-pole, mono, applied before the diffusers.
     */
    float loop_hpf_alpha;
    float loop_hpf_state;
    float side_hpf_state;

    /*
     * Diffuser state bounding: input pre-scale 1/(1+g) keeps the all-pass
     * delay content within input amplitude; the compensation factor
     * (1+g) is folded into input_scale.
     */
    float diffusion_in_scale;
    float diffusion_in_scale_target;
    /*
     * FDN input scale: 0.28 * (1+g_diff) * energy normalization factor.
     * The normalization divides by the steady-state loop energy buildup
     * of the current feedback/damping/HPF configuration, anchored so the
     * default configuration has unity normalization.
     */
    float input_scale;
    float input_scale_target;

    /* Delay storage: pointers carved from caller-provided memory. */
    uint32_t predelay_samples;
    uint32_t predelay_pos;
    uint32_t predelay_cap; /* samples per pre-delay buffer */
    hpm_sample_t *predelay_l;
    hpm_sample_t *predelay_r;

    uint32_t er_delays[HPM_REV_ER_TAPS];
    float er_gains_l[HPM_REV_ER_TAPS];
    float er_gains_r[HPM_REV_ER_TAPS];

    uint32_t diffuser_delay[HPM_REV_DIFFUSERS];
    uint32_t diffuser_pos[HPM_REV_DIFFUSERS];
    uint32_t diffuser_cap[HPM_REV_DIFFUSERS];
    hpm_sample_t *diffuser_buf[HPM_REV_DIFFUSERS];

    uint32_t delay_len[HPM_REV_MAX_LINES];      /* target acoustic length, not storage wrap */
    uint32_t delay_base_len[HPM_REV_MAX_LINES]; /* topology-change detect */
    uint32_t delay_pos[HPM_REV_MAX_LINES];      /* writes wrap at provisioned delay_cap */
    uint32_t delay_cap[HPM_REV_MAX_LINES];      /* first lines_cap valid */
    /* Internal float FDN for both PCM formats; feedback math is float. */
    float *delay[HPM_REV_MAX_LINES];
    float feedback_gain[HPM_REV_MAX_LINES];
    float feedback_gain_target[HPM_REV_MAX_LINES];
    float damp_state[HPM_REV_MAX_LINES];
    float mod_phase[HPM_REV_MAX_LINES];
    float mod_sine[HPM_REV_MAX_LINES];
    float mod_sine_step[HPM_REV_MAX_LINES];
    uint32_t mod_segment_left; /* stream-based interpolation grid */
    float inject_sign[HPM_REV_MAX_LINES];

    /*
     * Internal +-1.2 backstop hit counters (fdn writes / diffuser stores).
     * Zero in normal operation by design; non-zero means pathological
     * input (sustained tone near a comb peak at extreme decay settings).
     */
    uint32_t clip_count_fdn;
    uint32_t clip_count_diffuser;
    /*
     * Nonzero when set_params() asked for enable=1 without provisioned
     * memory: the request is rejected (reported by the set_params return
     * code) and the module stays inert. Counts rejected attempts.
     */
    uint32_t enable_rejected;
    float mod_activity; /* Smoothed activation weight for the modulation offset. */
} hpm_rev_t;

void hpm_rev_params_default(hpm_rev_params_t *p);

/*
 * Exact delay-storage bytes needed to run `max_quality` at `sample_rate`
 * with any legal parameter combination (worst-case room size, pre-delay,
 * modulation depth). Does NOT include the hpm_rev_t struct itself.
 */
uint32_t hpm_rev_memory_bytes(hpm_rev_quality_t max_quality, float sample_rate);

/*
 * `mem`/`mem_size`: delay storage of hpm_rev_memory_bytes(max_quality,
 * sample_rate) bytes provided by the caller. `max_quality` caps the FDN
 * line count for the lifetime of this instance; later set_params() calls
 * asking for more lines are clamped to the provisioned tier.
 */
hpm_audio_status_t hpm_rev_init(hpm_rev_t *r, const hpm_rev_params_t *p, float sample_rate, uint16_t channels, hpm_rev_quality_t max_quality, void *mem,
                                uint32_t mem_size);
/*
 * Enabling reverb without delay storage returns HPM_AUDIO_STATUS_NOT_PROVISIONED. Reenabling
 * clears delay history and retains clip counters. Modulation depth updates preserve delay
 * history. Starting or stopping modulation fades the offset over 35 ms.
 */
hpm_audio_status_t hpm_rev_set_params(hpm_rev_t *r, const hpm_rev_params_t *p);
void hpm_rev_reset(hpm_rev_t *r);

void hpm_rev_process(hpm_rev_t *r, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_DSP_REV_H */
