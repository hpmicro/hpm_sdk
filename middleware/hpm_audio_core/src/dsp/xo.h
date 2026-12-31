/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_DSP_XO_H
#define HPM_AUDIO_DSP_XO_H

/*
 * Two-way Linkwitz-Riley crossover with separate low and high outputs. LR2 inverts the high
 * band internally. With unity band gains, LR2 and LR4 both sum to a flat magnitude response.
 * Bypass copies input to the low output and writes silence to the high output.
 */

#include "dsp_common.h"
#include "hpm_audio_types.h"
#include "kernel/biquad.h"
#include "kernel/svf.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HPM_XO_BANDS        2
#define HPM_XO_MAX_SECTIONS 2

/*
 * Valid parameter window. The upper cutoff bound keeps the bilinear
 * transform comfortably below Nyquist; the gain window covers level trims
 * from mute (-60 dB) to a strong boost.
 */
#define HPM_XO_MIN_CUTOFF_HZ    20.0f
#define HPM_XO_MAX_CUTOFF_RATIO 0.45f /* times sample_rate */
#define HPM_XO_MIN_GAIN_DB      (-60.0f)
#define HPM_XO_MAX_GAIN_DB      24.0f

typedef struct hpm_xo_params {
    int enable;
    float cutoff_hz;             /* low/high split frequency */
    int order;                   /* 2 (LR2) or 4 (LR4) */
    float gain_db[HPM_XO_BANDS]; /* [0]=low band, [1]=high band */
} hpm_xo_params_t;

typedef struct hpm_xo {
    hpm_biquad_coef_t lpf[HPM_XO_MAX_SECTIONS];
    hpm_biquad_coef_t hpf[HPM_XO_MAX_SECTIONS];
#if HPM_AUDIO_NUM == HPM_NUM_F32
    hpm_svf_coef_t svf;
    hpm_svf_state_t svf_state[HPM_MAX_CHANNELS][3];
#endif
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    int extended;
    int32_t lp_fraction[5], hp_fraction[5];
    int64_t lp_error[HPM_MAX_CHANNELS][HPM_XO_MAX_SECTIONS][2];
    int64_t hp_error[HPM_MAX_CHANNELS][HPM_XO_MAX_SECTIONS][2];
#endif
    uint16_t nsections;
    int enable;
    int invert_high; /* LR2: high band is polarity-inverted, see header */
    hpm_biquad_state_t lp_state[HPM_MAX_CHANNELS][HPM_XO_MAX_SECTIONS];
    hpm_biquad_state_t hp_state[HPM_MAX_CHANNELS][HPM_XO_MAX_SECTIONS];

    /* Per-band gain (linear) */
    float band_gain[HPM_XO_BANDS];

    uint16_t channels;
    float sample_rate;
} hpm_xo_t;

void hpm_xo_params_default(hpm_xo_params_t *p);

/*
 * Parameter validation shared by init/set_params: order must be 2 or 4,
 * cutoff must be finite and inside [HPM_XO_MIN_CUTOFF_HZ,
 * HPM_XO_MAX_CUTOFF_RATIO * sample_rate], gains finite and inside
 * [HPM_XO_MIN_GAIN_DB, HPM_XO_MAX_GAIN_DB].
 */
hpm_audio_status_t hpm_xo_validate_params(const hpm_xo_params_t *p, float sample_rate);

/*
 * On invalid params the instance is left in a safe disabled pass-through
 * state (process copies in->low, zeroes high) and the status reports why.
 */
hpm_audio_status_t hpm_xo_init(hpm_xo_t *xo, const hpm_xo_params_t *p, float sample_rate, uint16_t channels);

/*
 * Invalid updates retain active coefficients. Reenabling or changing order resets filter
 * history. Same-order cutoff changes preserve physical filter state where representable.
 */
hpm_audio_status_t hpm_xo_set_params(hpm_xo_t *xo, const hpm_xo_params_t *p);

void hpm_xo_reset(hpm_xo_t *xo);

/*
 * Split one channel into low + high bands (per-band gains applied).
 * `low` may alias `in` for in-place use; `high` must not alias `in`.
 * Disabled: low = input copy, high = silence.
 */
void hpm_xo_process_channel(hpm_xo_t *xo, uint16_t ch, const hpm_sample_t *in, hpm_sample_t *low, hpm_sample_t *high, uint32_t n);

float hpm_xo_magnitude_low(const hpm_xo_t *xo, float freq_hz);
float hpm_xo_magnitude_high(const hpm_xo_t *xo, float freq_hz);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_DSP_XO_H */
