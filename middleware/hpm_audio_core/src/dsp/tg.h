/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_DSP_TG_H
#define HPM_AUDIO_DSP_TG_H

/*
 * Replaces the pipeline input with a fixed tone or a sweep. Frequency varies linearly or
 * logarithmically and level varies linearly in dB. Continuous sweeps preserve oscillator phase
 * across wraps. Square and triangle waves use PolyBLEP correction.
 */

#include "dsp_common.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum hpm_tg_mode {
    HPM_TG_OFF = 0,
    HPM_TG_CONTINUOUS = 1,
    HPM_TG_ONESHOT = 2
} hpm_tg_mode_t;

typedef enum hpm_tg_sweep {
    HPM_TG_SWEEP_LIN = 0,
    HPM_TG_SWEEP_LOG = 1
} hpm_tg_sweep_t;

typedef enum hpm_tg_wave {
    HPM_TG_WAVE_SINE = 0,
    HPM_TG_WAVE_SQUARE = 1,
    HPM_TG_WAVE_TRIANGLE = 2,
    HPM_TG_WAVE_NOISE = 3 /* white noise (frequency/sweep ignored) */
} hpm_tg_wave_t;

typedef struct hpm_tg_params {
    hpm_tg_mode_t mode;
    hpm_tg_sweep_t sweep;
    hpm_tg_wave_t wave;
    float start_hz;
    float stop_hz;
    float start_db; /* dBr, <= 0 */
    float stop_db;
    /*
     * 0 = infinite fixed tone at start_hz/start_db
     * semantics; a one-shot with duration 0 never ends)
     */
    float duration_s;
} hpm_tg_params_t;

typedef struct hpm_tg {
    hpm_tg_mode_t mode;
    hpm_tg_sweep_t sweep;
    hpm_tg_wave_t wave;
    float start_hz;
    float stop_hz;
    float start_db;
    float stop_db;
    float duration_s;
    double phase; /* cycles, [0, 1) */
    double elapsed_s;
    /*
     * Sweep ramps: log frequency and dB amplitude are geometric in linear
     * domain. Steps are precomputed in set_params. Sweeps refresh frequency and
     * amplitude every 256 generated samples and at wraps to limit long-run
     * drift. Refresh cadence is independent of caller block size. Fixed tones
     * keep their original trajectory without the sweep refresh work.
     */
    double sweep_pos_s; /* position within one sweep pass */
    double f_cur;       /* ramp state: current frequency / amplitude */
    double amp_cur;
    double f_step_mul;   /* log law: per-sample frequency multiplier */
    double f_step_add;   /* linear law: per-sample frequency increment */
    double amp_step_mul; /* dB law: per-sample amplitude multiplier */
    double start_amp_lin;
    int law_log; /* 1 = logarithmic frequency law in use */
    float sample_rate;
    double phase_error;         /* compensated swept-phase accumulation residual */
    uint32_t refresh_remaining; /* samples until sweep-law refresh */
    int finished;
    uint32_t noise_state;   /* PRNG state for noise generation */
    double frequency_error; /* compensated frequency accumulation residual */
    double frequency_delta; /* expm1(log(stop/start)/samples) for log sweeps */
    double position_error;  /* compensated sweep-time accumulation residual */
    double elapsed_error;   /* compensated elapsed-time accumulation residual */
} hpm_tg_t;

void hpm_tg_params_default(hpm_tg_params_t *p);

/*
 * A non-positive or non-finite sample rate initializes an OFF generator
 * with a safe 48 kHz fallback rate.
 */
void hpm_tg_init(hpm_tg_t *t, const hpm_tg_params_t *p, float sample_rate);
/* Unchanged effective parameters preserve phase and the live sweep ramp. */
void hpm_tg_set_params(hpm_tg_t *t, const hpm_tg_params_t *p);

/*
 * Restarts the sweep, zeroes the phase and restores the fixed noise seed, so
 * a noise run after reset reproduces the exact same sequence.
 */
void hpm_tg_reset(hpm_tg_t *t);

/*
 * Generate a mono block of tone into buf. Returns 1 while active, 0 when a
 * one-shot sweep has finished (buf then filled with silence).
 */
int hpm_tg_generate(hpm_tg_t *t, hpm_sample_t *buf, uint32_t n);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_DSP_TG_H */
