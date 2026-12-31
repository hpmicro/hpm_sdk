/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "tg.h"

#include "kernel/gain.h"

#include <math.h>

#ifndef HPM_PI
#define HPM_PI HPM_AUDIO_PI
#endif

/* Fixed noise seed: reset restores it so noise runs are reproducible. */
#define HPM_TG_NOISE_SEED 0x12345678u

/* Amplitude bounds in dB: the generator must never exceed full scale. */
#define HPM_TG_MIN_DB (-120.0f)
#define HPM_TG_MAX_DB 0.0f

void hpm_tg_params_default(hpm_tg_params_t *p)
{
    p->mode = HPM_TG_OFF;
    p->sweep = HPM_TG_SWEEP_LOG;
    p->wave = HPM_TG_WAVE_SINE;
    p->start_hz = 1000.0f;
    p->stop_hz = 1000.0f;
    p->start_db = -6.0f;
    p->stop_db = -6.0f;
    p->duration_s = 0.0f;
}

/*
 * fminf/fmaxf drop a NaN argument, so a NaN parameter lands on the bound
 * instead of poisoning the state.
 */
static float tg_clamp(float v, float lo, float hi)
{
    return fminf(fmaxf(v, lo), hi);
}

void hpm_tg_init(hpm_tg_t *t, const hpm_tg_params_t *p, float sample_rate)
{
    int valid_rate = isfinite(sample_rate) && sample_rate > 0.0f;
    t->sample_rate = valid_rate ? sample_rate : 48000.0f;
    /* set_params preserves the current sweep position on runtime updates. */
    t->position_error = 0;
    t->sweep_pos_s = 0.0;
    t->duration_s = -1.0f; /* cannot equal a clamped runtime duration */
    hpm_tg_set_params(t, p);
    if (!valid_rate) {
        t->mode = HPM_TG_OFF;
    }
    hpm_tg_reset(t);
}

void hpm_tg_set_params(hpm_tg_t *t, const hpm_tg_params_t *p)
{
    float nyquist = 0.5f * t->sample_rate;
    double total; /* samples per sweep pass */
    float start_hz = tg_clamp(p->start_hz, 0.0f, nyquist);
    float stop_hz = tg_clamp(p->stop_hz, 0.0f, nyquist);
    float start_db = tg_clamp(p->start_db, HPM_TG_MIN_DB, HPM_TG_MAX_DB);
    float stop_db = tg_clamp(p->stop_db, HPM_TG_MIN_DB, HPM_TG_MAX_DB);
    float duration = tg_clamp(p->duration_s, 0.0f, 36000.0f);

    /*
     * Re-evaluating a sweep at a block boundary perturbs its accumulated
     * frequency/amplitude and may move its wrap by one sample. Identical
     * requests preserve the live ramp, phase, and noise generator history.
     */
    if (t->duration_s == duration && t->mode == p->mode && t->sweep == p->sweep && t->wave == p->wave && t->start_hz == start_hz && t->stop_hz == stop_hz &&
        t->start_db == start_db && t->stop_db == stop_db) {
        return;
    }

    t->refresh_remaining = 256;
    t->frequency_error = 0;
    t->frequency_delta = 0;
    t->mode = p->mode;
    t->sweep = p->sweep;
    t->wave = p->wave;
    /* Test signals above Nyquist fold back and measure nothing useful. */
    t->start_hz = start_hz;
    t->stop_hz = stop_hz;
    t->start_db = start_db;
    t->stop_db = stop_db;
    t->duration_s = duration;

    /* A log sweep with a non-positive bound falls back to the linear law. */
    t->law_log = (t->sweep == HPM_TG_SWEEP_LOG && t->start_hz > 0.0f && t->stop_hz > 0.0f);
    t->start_amp_lin = (double)hpm_db_to_linear(t->start_db);

    total = (double)t->duration_s * (double)t->sample_rate;
    if (total > 0.0) {
        double frac;
        if (t->law_log) {
            t->f_step_mul = pow((double)t->stop_hz / (double)t->start_hz, 1.0 / total);
            t->frequency_delta = expm1(log((double)t->stop_hz / t->start_hz) / total);
            t->f_step_add = 0.0;
        } else {
            t->f_step_mul = 1.0;
            t->f_step_add = ((double)t->stop_hz - (double)t->start_hz) / total;
        }
        t->amp_step_mul = pow(10.0, ((double)t->stop_db - (double)t->start_db) / (20.0 * total));
        /*
         * A runtime param change keeps the sweep position but re-evaluates
         * the laws at it, matching a fresh computation from frac.
         */
        if (t->sweep_pos_s >= (double)t->duration_s) {
            t->sweep_pos_s = fmod(t->sweep_pos_s, (double)t->duration_s);
            t->position_error = 0;
        }
        frac = t->sweep_pos_s / (double)t->duration_s;
        if (t->law_log) {
            t->f_cur = (double)t->start_hz * pow((double)t->stop_hz / (double)t->start_hz, frac);
        } else {
            t->f_cur = (double)t->start_hz + ((double)t->stop_hz - (double)t->start_hz) * frac;
        }
        t->amp_cur = (double)hpm_db_to_linear((float)((double)t->start_db + ((double)t->stop_db - (double)t->start_db) * frac));
    } else {
        t->f_step_mul = 1.0;
        t->f_step_add = 0.0;
        t->amp_step_mul = 1.0;
        t->position_error = 0;
        t->sweep_pos_s = 0.0;
        t->f_cur = (double)t->start_hz;
        t->amp_cur = t->start_amp_lin;
    }
}

void hpm_tg_reset(hpm_tg_t *t)
{
    t->frequency_error = 0;
    t->phase = 0.0;
    t->phase_error = 0;
    t->refresh_remaining = 256;
    t->elapsed_error = 0;
    t->elapsed_s = 0.0;
    t->position_error = 0;
    t->sweep_pos_s = 0.0;
    t->f_cur = (double)t->start_hz;
    t->amp_cur = t->start_amp_lin;
    t->finished = 0;
    t->noise_state = HPM_TG_NOISE_SEED;
}

/* xorshift32 PRNG for white noise */
static float tg_noise(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    /* Convert to float in [-1, 1) */
    return (float)(int32_t)x / (float)INT32_MAX;
}

/*
 * PolyBLEP residual of a bandlimited step at phase 0. `t` is the phase in
 * cycles, `dt` the phase increment per sample. Adding this to a naive step
 * replaces the instantaneous jump with a two-sample ramp, which removes most
 * of the aliasing the jump would cause.
 */
static double tg_polyblep(double t, double dt)
{
    if (dt <= 0.0) {
        return 0.0;
    }
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0;
    }
    if (t > 1.0 - dt) {
        t = (t - 1.0) / dt;
        return t * t + t + t + 1.0;
    }
    return 0.0;
}

/*
 * Correction bump for a kink (slope discontinuity) at phase t0: the integral
 * of the PolyBLEP step residual, (1-|tau|)^3 over |tau| <= 1 sample.
 */
static double tg_kink_bump(double t, double t0, double dt)
{
    double d, tau, a;
    if (dt <= 0.0) {
        return 0.0;
    }
    d = t - t0;
    if (d > 0.5) {
        d -= 1.0;
    } else if (d < -0.5) {
        d += 1.0;
    }
    tau = d / dt;
    if (tau < -1.0 || tau > 1.0) {
        return 0.0;
    }
    a = 1.0 - fabs(tau);
    return a * a * a;
}

/*
 * Waveform generation from normalized phase in cycles [0, 1). dt is the
 * per-sample phase increment, needed by the anti-alias corrections.
 */
static double tg_waveform(hpm_tg_wave_t wave, double phase, double dt)
{
    switch (wave) {
    case HPM_TG_WAVE_SINE:
        return sin(2.0 * HPM_PI * phase);
    case HPM_TG_WAVE_SQUARE: {
        /* Steps of +/-2 at phase 0 and 0.5; PolyBLEP smooths both. */
        double v = (phase < 0.5) ? 1.0 : -1.0;
        double t2 = (phase >= 0.5) ? phase - 0.5 : phase + 0.5;
        return v + tg_polyblep(phase, dt) - tg_polyblep(t2, dt);
    }
    case HPM_TG_WAVE_TRIANGLE: {
        /*
         * Slope changes by -8 at the top (0.25) and +8 at the bottom (0.75);
         * each kink gets the integrated bump scaled by slope*dt/6.
         */
        double v;
        if (phase < 0.25) {
            v = 4.0 * phase;
        } else if (phase < 0.75) {
            v = 2.0 - 4.0 * phase;
        } else {
            v = -4.0 + 4.0 * phase;
        }
        v += (-8.0 * dt / 6.0) * tg_kink_bump(phase, 0.25, dt);
        v += (8.0 * dt / 6.0) * tg_kink_bump(phase, 0.75, dt);
        return v;
    }
    case HPM_TG_WAVE_NOISE:
    default:
        return 0.0; /* noise handled separately */
    }
}

static double tg_advance_elapsed_time(double value, double *error, double increment)
{
    double corrected = increment - *error;
    double next = value + corrected;
    *error = (next - value) - corrected;
    return next;
}

/* Preserve the low part even when subtracting a nearly equal sweep period. */
static double tg_advance_time(double value, double *error, double increment)
{
    double next = value + increment;
    double recovered = next - value;
    double low = ((value - (next - recovered)) + (increment - recovered)) - *error;
    double result = next + low;
    *error = (result - next) - low;
    return result;
}

/*
 * Fixed tones have no sweep-law drift to refresh. Keep this loop free of
 * sweep control and preserve the original fixed-tone PCM trajectory.
 */
static int tg_generate_fixed(hpm_tg_t *t, hpm_sample_t *buf, uint32_t n)
{
    double dt = 1.0 / (double)t->sample_rate;
    double f = fmin(fmax(t->f_cur, 0.0), .5 * (double)t->sample_rate);
    double phase = t->phase, elapsed = t->elapsed_s;
    uint32_t i;
    if (t->mode == HPM_TG_OFF || t->finished) {
        for (i = 0; i < n; ++i) {
            buf[i] = hpm_f2s(0.0f);
        }
        return 0;
    }
    if (n) {
        t->phase_error = 0;
    }
    for (i = 0; i < n; ++i) {
        double sample;
        if (t->wave == HPM_TG_WAVE_NOISE) {
            sample = t->amp_cur * (double)tg_noise(&t->noise_state);
        } else {
            double pstep = f * dt;
            phase += pstep;
            while (phase >= 1.0) {
                phase -= 1.0;
            }
            sample = t->amp_cur * tg_waveform(t->wave, phase, pstep);
        }
        buf[i] = hpm_f2s((float)sample);
        elapsed = tg_advance_elapsed_time(elapsed, &t->elapsed_error, dt);
    }
    t->phase = phase;
    t->elapsed_s = elapsed;
    return 1;
}

int hpm_tg_generate(hpm_tg_t *t, hpm_sample_t *buf, uint32_t n)
{
    if (t->duration_s == 0.0f) {
        return tg_generate_fixed(t, buf, n);
    }
    uint32_t i;
    double dt = 1.0 / (double)t->sample_rate;
    double nyquist = 0.5 * (double)t->sample_rate;
    double dur = (double)t->duration_s;
    int sweeping = dur > 0.0;
    double dt_error = sweeping ? fma(-dt, (double)t->sample_rate, 1.0) / t->sample_rate : 0;
    double phase = t->phase;
    double f_cur = t->f_cur;
    double amp = t->amp_cur;
    double pos = t->sweep_pos_s;
    double elapsed = t->elapsed_s;

    if (t->mode == HPM_TG_OFF || t->finished) {
        for (i = 0; i < n; ++i) {
            buf[i] = hpm_f2s(0.0f);
        }
        return 0;
    }

    for (i = 0; i < n; ++i) {
        double f, sample;

        if (sweeping && !t->refresh_remaining) {
            double fraction = pos / dur;
            f_cur = t->law_log ? (double)t->start_hz * pow((double)t->stop_hz / t->start_hz, fraction) :
                                 t->start_hz + ((double)t->stop_hz - t->start_hz) * fraction;
            amp = pow(10.0, ((double)t->start_db + ((double)t->stop_db - t->start_db) * fraction) / 20.0);
            t->frequency_error = 0;
            t->refresh_remaining = 256;
        }
        /* Use stored ramps; loop boundaries re-evaluate at residual time. */
        f = fmin(fmax(f_cur, 0.0), nyquist);

        if (t->wave == HPM_TG_WAVE_NOISE) {
            sample = amp * (double)tg_noise(&t->noise_state);
        } else {
            double pstep = f * dt;
            double increment = pstep - t->phase_error;
            double next_phase = phase + increment;
            t->phase_error = (next_phase - phase) - increment;
            phase = next_phase;
            while (phase >= 1.0) {
                phase -= 1.0;
            }
            sample = amp * tg_waveform(t->wave, phase, pstep);
        }
        buf[i] = hpm_f2s((float)sample);

        if (sweeping) {
            --t->refresh_remaining;
            double increment = (t->law_log ? f_cur * t->frequency_delta : t->f_step_add) - t->frequency_error;
            double next = f_cur + increment;
            t->frequency_error = (next - f_cur) - increment;
            f_cur = next;
            amp *= t->amp_step_mul;
            pos = tg_advance_time(pos, &t->position_error, dt);
            pos = tg_advance_time(pos, &t->position_error, dt_error);
            if (t->mode == HPM_TG_CONTINUOUS && pos >= dur) {
                /* A continuous sweep loops; a one-shot clamps at the end. */
                double periods = floor(pos / dur);
                pos = tg_advance_time(pos, &t->position_error, -periods * dur);
                double fraction = pos / dur;
                t->frequency_error = 0;
                f_cur = t->law_log ? (double)t->start_hz * pow((double)t->stop_hz / t->start_hz, fraction) :
                                     t->start_hz + ((double)t->stop_hz - t->start_hz) * fraction;
                amp = pow(10.0, ((double)t->start_db + ((double)t->stop_db - t->start_db) * fraction) / 20.0);
            }
        }
        /* duration_s == 0: infinite fixed tone at the start values. */

        elapsed = tg_advance_elapsed_time(elapsed, &t->elapsed_error, dt);
        if (t->mode == HPM_TG_ONESHOT && sweeping && elapsed >= dur) {
            t->finished = 1;
            t->phase = phase;
            t->f_cur = f_cur;
            t->amp_cur = amp;
            t->sweep_pos_s = pos;
            t->elapsed_s = elapsed;
            for (++i; i < n; ++i) {
                buf[i] = hpm_f2s(0.0f);
            }
            return 0;
        }
    }
    t->phase = phase;
    t->f_cur = f_cur;
    t->amp_cur = amp;
    t->sweep_pos_s = pos;
    t->elapsed_s = elapsed;
    return 1;
}
