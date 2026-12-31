/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_DSP_CS_H
#define HPM_AUDIO_DSP_CS_H

/*
 * Stereo widening applies band-limited side gain and an optional mid shelf before reverb and
 * headphone crossfeed. Default mode maps effect_level to 0..12 dB of side gain between 600 Hz
 * and 8 kHz. Manual mode uses the band and shelf controls. Active mid-shelf coefficient
 * changes crossfade over 10 ms. During a fade, the latest request replaces the pending target.
 * Mono processing synthesizes a decorrelated side signal.
 */

#include "dsp_common.h"
#include "hpm_audio_types.h"
#include "kernel/biquad.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HPM_CS_AP_N 4 /* all-pass sections in the decorrelation cascade */

#define HPM_CS_ER_TAPS      6
#define HPM_CS_ER_MAX_DELAY 4800 /* 49 ms early taps / 45 ms loop through 96 kHz */
#define HPM_CS_CF_LEN 64 /* power of two, > 0.26 ms @ 96 kHz */

typedef enum {
    HPM_CS_MODE_DEFAULT = 0, /* one knob: effect_level */
    HPM_CS_MODE_MANUAL = 1   /* five advanced parameters */
} hpm_cs_mode_t;

typedef enum {
    HPM_CS_OUT_SPEAKER = 0,
    HPM_CS_OUT_HEADPHONE = 1
} hpm_cs_output_t;

typedef struct hpm_cs_params {
    int enable;             /* 0/1 master switch */
    int output_protect;     /* enable soft clipping at mid/side recombination */
    hpm_cs_output_t output; /* speaker | headphone */
    hpm_cs_mode_t mode;     /* parameter ownership select */

    /* DEFAULT mode. */
    float effect_level; /* 0..1, zero bypasses widening */

    /* MANUAL mode (ignored in DEFAULT). */
    float side_gain_db;  /* 0..15 dB in-band side boost */
    float side_hpf_hz;   /* 20..24000 boost band lower edge */
    float side_lpf_hz;   /* 20..24000 boost band upper edge */
    float mid_gain_db;   /* -10..10 dB mid high-shelf, 0 = flat */
    float mid_corner_hz; /* 20..24000 shelf corner */

    /* In-band texture (both modes). */
    int decorrelate;       /* 0 = plain boost, 1 = all-pass decorrelated */
    float decorr_depth;    /* 0..1 dry/decorrelated blend (decorrelate=1) */
    int transient_protect; /* reduce depth on transients (decorrelate=1) */

    /*
     * Reverb (level + tail control). Damping matches the 48 kHz
     * response at 3 kHz; higher frequency decay is shorter than low-band RT60.
     */
    int reverb_enable;        /* 0/1 */
    float reverb_level;       /* 0..1 wet/dry */
    float reverb_decay;       /* 0: no feedback; >0: low-band RT60 .15+1.05*x s */
    float reverb_predelay_ms; /* 0..15 ms gap before the first reflection */
} hpm_cs_params_t;

/* Internal transition storage; applications must not modify these fields. */
typedef struct hpm_cs_mid_history {
    hpm_biquad_coef_t coef;
    hpm_biquad_state_t state;
    int precise;
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    int32_t fraction[5];
    int64_t error[2];
#else
    float fraction[5], low[2];
#endif
} hpm_cs_mid_history_t;

typedef struct hpm_cs {
    hpm_cs_mid_history_t transition_old, transition_pending;
    int transition_pending_valid;
    uint32_t transition_position, transition_length;

    int enable;
    hpm_cs_output_t output;
    hpm_cs_mode_t mode;
    float sample_rate;
    hpm_coef_t half; /* 0.5 in coef format */
    int output_protect;
    hpm_coef_t protect_scale;
    hpm_coef_t side_boost; /* 2*(g-1), compensates half-scale side filters */
    int mid_shelf_on;
    int identity; /* boost == 0 && !mid_shelf_on: skip widening */
    hpm_biquad_coef_t side_hpf;
    hpm_biquad_coef_t side_lpf;
    hpm_biquad_coef_t mid_shelf;
    hpm_biquad_state_t side_hpf_state;
    hpm_biquad_state_t side_lpf_state;
    hpm_biquad_state_t mid_shelf_state;
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    hpm_biquad_wide_state_t side_wide[2 + HPM_CS_AP_N];
    int64_t filter_error[3 + HPM_CS_AP_N][2];
    int mid_extended;
    int32_t mid_coef_fraction[5];
#else
    int mid_precise;
    float mid_fraction[5];
    float mid_low[2];
    float side_hpf_low[2];
#endif

    /* Decorrelation texture state. */
    int decorrelate;
    int transient_protect;
    float decorr_depth;
    hpm_biquad_coef_t ap[HPM_CS_AP_N];
    hpm_biquad_state_t ap_state[HPM_CS_AP_N];
    float env_fast; /* transient detector envelopes on |band| */
    float env_slow;
    float tp_fast_coef;
    float tp_slow_coef;

    /*
     * Reverb state: predelay + fixed ER taps + damped feedback tail, all
     * living in one pair of ring buffers (feedback reuses the ER memory).
     */
    int reverb_enable;
    float reverb_level;
    float er_buf_l[HPM_CS_ER_MAX_DELAY];
    float er_buf_r[HPM_CS_ER_MAX_DELAY];
    uint32_t er_write_pos;
    uint32_t er_delays[HPM_CS_ER_TAPS]; /* tap delays in samples */
    float er_gains[HPM_CS_ER_TAPS];     /* fixed reflection pattern */
    uint32_t fb_delay;                  /* tail loop length in samples */
    float fb_gain;                      /* decay -> RT60 mapped feedback */
    float damp_coef;                    /* in-loop one-pole LPF (~5 kHz) */
    float damp_l;
    float damp_r;

    /* Headphone crossfeed state (virtual speakers at +/-30 deg). */
    float cf_buf_l[HPM_CS_CF_LEN];
    float cf_buf_r[HPM_CS_CF_LEN];
    uint32_t cf_pos;
    uint32_t cf_delay; /* interaural delay in samples */
    float cf_gain;     /* contralateral attenuation */
    float cf_lpf_coef; /* head-shadow one-pole (~4 kHz) */
    float cf_lp_l;
    float cf_lp_r;
} hpm_cs_t;

void hpm_cs_params_default(hpm_cs_params_t *p);

/*
 * All switches must be 0/1 and every numeric field must be finite and in its
 * documented range. In MANUAL mode the three frequencies must not exceed
 * 0.45 * sample_rate and side_hpf_hz must not exceed side_lpf_hz. Invalid init
 * creates a safe disabled instance; invalid set_params changes no state.
 */
hpm_audio_status_t hpm_cs_init(hpm_cs_t *cs, const hpm_cs_params_t *p, float sample_rate);
/* Reenabling a stage resets its signal history. Continuous changes preserve active history. */
hpm_audio_status_t hpm_cs_set_params(hpm_cs_t *cs, const hpm_cs_params_t *p);
void hpm_cs_reset(hpm_cs_t *cs);

/* Process a stereo pair in place. */
void hpm_cs_process_stereo(hpm_cs_t *cs, hpm_sample_t *left, hpm_sample_t *right, uint32_t n);

/* Mono entry: synthesize stereo from x into (l, r). Buffers must not alias. */
void hpm_cs_process_mono(hpm_cs_t *cs, const hpm_sample_t *x, hpm_sample_t *l, hpm_sample_t *r, uint32_t n);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_DSP_CS_H */
