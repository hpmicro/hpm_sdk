/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_DSP_DBE_H
#define HPM_AUDIO_DSP_DBE_H

/*
 * Low-shelf mode adds one filtered branch per channel. Dynamic band-pass mode adds a shared
 * mono branch. The output ceiling controls the gain of the added signal. The dry signal
 * retains its level.
 */

#include "dsp_common.h"
#include "hpm_audio_types.h"
#include "kernel/biquad.h"
#include "kernel/svf.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum hpm_dbe_mode {
    HPM_DBE_MODE_LOW_SHELF = 0,
    HPM_DBE_MODE_DYNAMIC_BPF = 1
} hpm_dbe_mode_t;

typedef struct hpm_dbe_params {
    int enable; /* 0/1 */
    hpm_dbe_mode_t mode;
    float effect_db;  /* bass boost amount in dB, 0..24 */
    float centre_hz;  /* centre/shelf frequency: 1 Hz .. below Nyquist */
    float bpf_q;      /* dynamic mode centre-band Q, 0.1..20 */
    int hpf_enable;   /* 0/1 protective high-pass */
    float hpf_hz;     /* [1, 24000], below Nyquist when enabled */
    float ceiling_db; /* DBE output ceiling, [-20, 0] dBFS */
    float release_ms; /* normal enhancement recovery time, [1, 5000] ms */
    /*
     * Default 1. Set 0 for fixed release. After actual protection, cap release
     * at 10ms after a hold interval with full requested output below half
     * the ceiling.
     */
    int adaptive_release;
} hpm_dbe_params_t;

typedef struct hpm_dbe {
    hpm_biquad_coef_t shelf;
    hpm_biquad_coef_t hpf;
    hpm_biquad_coef_t bpf;
    hpm_dbe_mode_t mode;
    int hpf_on;
    int enable;
    hpm_biquad_state_t shelf_state[HPM_MAX_CHANNELS];
    hpm_biquad_state_t hpf_state[HPM_MAX_CHANNELS];
    hpm_biquad_state_t bpf_state;
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    int32_t coef_fraction[3][5];
    int extended[3];
    int64_t shelf_error[HPM_MAX_CHANNELS][2];
    int64_t hpf_error[HPM_MAX_CHANNELS][2];
    int64_t bpf_error[2];
#else
    hpm_svf_coef_t shelf_svf, hpf_svf, bpf_svf;
    hpm_svf_state_t shelf_svf_state[HPM_MAX_CHANNELS];
    hpm_svf_state_t hpf_svf_state[HPM_MAX_CHANNELS];
    hpm_svf_state_t bpf_svf_state;
    float shelf_band_mix, shelf_low_mix;
#endif
    float max_branch_gain;
    float branch_gain;
    float ceiling;
    float release_coef;
    float release_weight;
    float safe_release_weight;
    uint32_t unsafe_remaining;
    int recovery_armed;
    int adaptive_release;
    float release_error;
    uint32_t overload_hold_samples;
    uint32_t overload_hold_remaining;
    uint16_t channels;
    float sample_rate;
} hpm_dbe_t;

void hpm_dbe_params_default(hpm_dbe_params_t *p);

/*
 * All numeric parameters must be finite. Invalid init creates a safe disabled
 * instance and reports INVALID_ARGUMENT. Invalid set_params leaves the
 * complete running state and coefficients unchanged. Reapplying identical
 * parameters preserves the running filter and controller history.
 */
hpm_audio_status_t hpm_dbe_init(hpm_dbe_t *d, const hpm_dbe_params_t *p, float sample_rate, uint16_t channels);
/*
 * Reenabling, changing mode or toggling HPF clears filter history,
 * while retaining the branch controller.
 */
hpm_audio_status_t hpm_dbe_set_params(hpm_dbe_t *d, const hpm_dbe_params_t *p);
void hpm_dbe_reset(hpm_dbe_t *d);

/*
 * Preferred entry point. All channels are processed together so DBE can use
 * one linked branch-gain controller; BPF mode also builds one mono branch.
 */
void hpm_dbe_process(hpm_dbe_t *d, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n);

/* Compatibility entry point for mono processing and LOW_SHELF callers. */
void hpm_dbe_process_channel(hpm_dbe_t *d, uint16_t ch, hpm_sample_t *buf, uint32_t n);

/*
 * Returns a steady-state magnitude upper bound; running gain can be lower.
 * BPF mode uses 1 + gain*abs(BPF), a conservative parallel-branch bound,
 * rather than the exact complex sum abs(1 + gain*BPF).
 */
float hpm_dbe_magnitude(const hpm_dbe_t *d, float freq_hz);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_DSP_DBE_H */
