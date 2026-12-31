/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_DSP_MBC_H
#define HPM_AUDIO_DSP_MBC_H

/*
 * Two-band compressor with a Linkwitz-Riley crossover and an independent channel-linked peak
 * detector per band. Thresholds span -80..0 dB, ratios 1..20, makeup -24..24 dB, attack
 * 0..1000 ms and release 0..5000 ms. The crossover accepts order 2 or 4 and the cutoff range
 * defined by hpm_xo.
 */

#include "dsp_common.h"
#include "xo.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hpm_mbc_params {
    int enable;
    float xover_hz;
    int order; /* crossover order (2 or 4; 4 gives stronger band isolation) */
    float low_threshold_db;
    float low_ratio;
    float high_threshold_db;
    float high_ratio;
    /*
     * Per-band dynamics timing: the low band typically wants a slow release
     * (pumping control), the high band a fast one (transient recovery).
     */
    float low_attack_ms;
    float low_release_ms;
    float high_attack_ms;
    float high_release_ms;
    float makeup_db;
} hpm_mbc_params_t;

typedef struct hpm_mbc {
    int enable;
    hpm_xo_t xo;
    float low_thr_lin;
    float high_thr_lin;
    float low_exp; /* 1 - 1/ratio for the low band */
    float high_exp;
    float att_low; /* one-pole coefficients, per band */
    float rel_low;
    float att_high;
    float rel_high;
    float makeup;
    float env_low;  /* channel-linked low-band envelope */
    float env_high; /* channel-linked high-band envelope */
    /* Count gain updates in stream samples so block boundaries preserve the update phase. */
    uint32_t gain_interval;
    uint32_t gain_phase;
    /*
     * Effective envelopes used by the last gain calculation. A >5% change
     * refreshes both gains early; the regular stream grid is unchanged.
     */
    float gain_env_low, gain_env_high;
    /* Hold the last band gains, including makeup, across block boundaries. */
    hpm_coef_t gain_low_c;
    hpm_coef_t gain_high_c;
    hpm_coef_t target_low_c, target_high_c;
    float transition_low, transition_high, transition_step;
    uint32_t transition_left;
    uint16_t channels;
    float sample_rate;
} hpm_mbc_t;

void hpm_mbc_params_default(hpm_mbc_params_t *p);

/* Invalid parameters leave the instance disabled. */
hpm_audio_status_t hpm_mbc_init(hpm_mbc_t *m, const hpm_mbc_params_t *p, float sample_rate, uint16_t channels);

/*
 * Reenabling resets the detector and gain. Changes to gain or dynamics blend over 10 ms.
 * Same-order cutoff updates migrate representable crossover histories.
 */
hpm_audio_status_t hpm_mbc_set_params(hpm_mbc_t *m, const hpm_mbc_params_t *p);
void hpm_mbc_reset(hpm_mbc_t *m);

void hpm_mbc_process(hpm_mbc_t *m, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_DSP_MBC_H */
