/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "avl.h"
#include "dsp_internal.h"

#include "kernel/biquad.h"
#include "kernel/envelope.h"
#include "kernel/gain.h"

#include <math.h>
#include <string.h>

#define HPM_AVL_MIN_TARGET_DB          (-80.0f)
#define HPM_AVL_MAX_TARGET_DB          0.0f
#define HPM_AVL_MAX_GAIN_DB            24.0f
#define HPM_AVL_MIN_TIME_MS            1.0f
#define HPM_AVL_MAX_TIME_MS            60000.0f
#define HPM_AVL_LOW_MIPS_DECIMATION    4u
#define HPM_AVL_OVERLOAD_ATTACK_MS     40.0
#define HPM_AVL_OVERLOAD_HANDOFF_RATIO 1.25f

void hpm_avl_params_default(hpm_avl_params_t *p)
{
    p->enable = 1;
    p->target_db = -18.0f;
    p->max_boost_db = 12.0f;
    p->max_cut_db = 12.0f;
    p->time_ms = 400.0f;
    p->loudness_mode = 0;
    p->low_mips = 0;
}

/* Copy a designed (quantized) biquad into float coefficients for the detector. */
static void fill_kbq(float dst[5], hpm_biquad_kind_t kind, float fs, float fc, float q, float gain_db)
{
    hpm_biquad_coef_t c;
    hpm_biquad_design(&c, kind, fs, fc, q, gain_db);
    dst[0] = hpm_c2f(c.b0);
    dst[1] = hpm_c2f(c.b1);
    dst[2] = hpm_c2f(c.b2);
    dst[3] = hpm_c2f(c.a1);
    dst[4] = hpm_c2f(c.a2);
}

static float kbq_tick(const float c[5], float s[4], float x)
{
    float y = c[0] * x + c[1] * s[0] + c[2] * s[1] - c[3] * s[2] - c[4] * s[3];
    s[1] = s[0];
    s[0] = x;
    s[3] = s[2];
    s[2] = y;
    return y;
}

static hpm_audio_status_t avl_validate(const hpm_avl_params_t *p, float sample_rate)
{
    if ((p == NULL) || !isfinite(sample_rate) || (sample_rate <= 0.0f)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (((p->enable != 0) && (p->enable != 1)) || !dsp_in_range(p->target_db, HPM_AVL_MIN_TARGET_DB, HPM_AVL_MAX_TARGET_DB) ||
        !dsp_in_range(p->max_boost_db, 0.0f, HPM_AVL_MAX_GAIN_DB) || !dsp_in_range(p->max_cut_db, 0.0f, HPM_AVL_MAX_GAIN_DB) ||
        !dsp_in_range(p->time_ms, HPM_AVL_MIN_TIME_MS, HPM_AVL_MAX_TIME_MS) || ((p->loudness_mode != 0) && (p->loudness_mode != 1)) ||
        ((p->low_mips != 0) && (p->low_mips != 1))) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    return HPM_AUDIO_STATUS_OK;
}

static void avl_apply(hpm_avl_t *a, const hpm_avl_params_t *p)
{
    unsigned int decimation = p->low_mips ? HPM_AVL_LOW_MIPS_DECIMATION : 1u;
    float maximum = hpm_db_to_linear(p->max_boost_db);
    float minimum = hpm_db_to_linear(-p->max_cut_db);
    float weight = (float)-expm1(-1000.0 * decimation / ((double)p->time_ms * a->sample_rate));
    float target = p->loudness_mode ? sqrtf(powf(10.0f, (p->target_db + .691f) / 10.0f)) : hpm_db_to_linear(p->target_db);

    /*
     * A repeated control request must not restart decimation or cancel the
     * overload detector. The sentinel at init makes this comparison safe.
     */
    if (a->enable == p->enable && a->loudness_mode == p->loudness_mode && a->low_mips == p->low_mips && a->max_gain == maximum && a->min_gain == minimum &&
        a->detector_weight == weight && a->target_lin == target) {
        return;
    }

    a->enable = p->enable;
    a->loudness_mode = p->loudness_mode;
    a->low_mips = p->low_mips;
    a->detector_phase = 0u;
    a->detector_energy_sum = 0.0f;
    a->rms_error = 0.0f;
    a->gain_error = 0.0f;
    a->overload_active = 0;
    a->overload_energy = 0.0f;
    a->max_gain = maximum;
    a->min_gain = minimum;
    a->rms_coef = hpm_one_pole_coef(p->time_ms, a->sample_rate);
    /*
     * A detector updated once every D samples needs exp(-D/tau), not the
     * per-sample coefficient. Otherwise low-MIPS changes a 400 ms control into
     * roughly 1600 ms.
     */
    a->detector_weight = weight;
    a->detector_coef = 1.0f - a->detector_weight;
    a->overload_weight = (float)-expm1(-1000.0 * decimation / (fmin((double)p->time_ms, HPM_AVL_OVERLOAD_ATTACK_MS) * a->sample_rate));
    a->target_lin = target;
}

hpm_audio_status_t hpm_avl_init(hpm_avl_t *a, const hpm_avl_params_t *p, float sample_rate)
{
    hpm_audio_status_t st;

    if (a == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    st = avl_validate(p, sample_rate);
    a->enable = -1; /* no previous configuration */
    a->sample_rate = (isfinite(sample_rate) && (sample_rate > 0.0f)) ? sample_rate : 48000.0f;
    /*
     * K-weighting: BS.1770 "pre" high-shelf (~+4 dB above ~1.5 kHz) followed by
     * a ~38 Hz RLB high-pass; RBJ-designed approximations of the standard.
     */
    fill_kbq(a->k_shelf, HPM_BIQUAD_HIGHSHELF, a->sample_rate, 1500.0f, 0.7071f, 4.0f);
    fill_kbq(a->k_hpf, HPM_BIQUAD_HIGHPASS, a->sample_rate, 38.0f, 0.5f, 0.0f);
    if (st != HPM_AUDIO_STATUS_OK) {
        hpm_avl_params_t safe;
        hpm_avl_params_default(&safe);
        safe.enable = 0;
        avl_apply(a, &safe);
        hpm_avl_reset(a);
        return st;
    }
    avl_apply(a, p);
    hpm_avl_reset(a);
    return HPM_AUDIO_STATUS_OK;
}

hpm_audio_status_t hpm_avl_set_params(hpm_avl_t *a, const hpm_avl_params_t *p)
{
    hpm_audio_status_t st;
    int reenable;
    if (a == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    st = avl_validate(p, a->sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    reenable = !a->enable && p->enable;
    avl_apply(a, p);
    if (reenable) {
        hpm_avl_reset(a);
    }
    return HPM_AUDIO_STATUS_OK;
}

void hpm_avl_reset(hpm_avl_t *a)
{
    a->overload_active = 0;
    a->overload_energy = 0.0f;
    a->gain = 1.0f;
    a->rms_state = 0.0f;
    a->detector_phase = 0u;
    a->detector_energy_sum = 0.0f;
    a->rms_error = 0.0f;
    a->gain_error = 0.0f;
    memset(a->k_shelf_st, 0, sizeof(a->k_shelf_st));
    memset(a->k_hpf_st, 0, sizeof(a->k_hpf_st));
}

void hpm_avl_process(hpm_avl_t *a, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n)
{
    uint32_t i;
    uint16_t c;

    int p_low_mips;
    uint32_t decimate;

    if ((a == NULL) || !a->enable || (channels == 0u) || (n == 0u)) {
        return;
    }
    p_low_mips = a->low_mips;
    if (channels > HPM_MAX_CHANNELS) {
        channels = HPM_MAX_CHANNELS;
    }
    decimate = p_low_mips ? HPM_AVL_LOW_MIPS_DECIMATION : 1u;

    for (i = 0; i < n; ++i) {
        float meas = 0.0f;
        float input_peak = 0.0f;
        float level, desired;

        /*
         * Every sample contributes energy, including in low-MIPS mode.
         * Subsampling squared samples can repeatedly hit a tone's zero
         * crossings. Average energy before decimating the control update.
         */
        if (a->loudness_mode) {
            for (c = 0; c < channels; ++c) {
                float v = hpm_s2f(ch_bufs[c][i]);
                float y = kbq_tick(a->k_shelf, a->k_shelf_st[c], v);
                y = kbq_tick(a->k_hpf, a->k_hpf_st[c], y);
                meas += y * y;
            }
        }

        if (!a->loudness_mode) {
            for (c = 0; c < channels; ++c) {
                float v = hpm_s2f(ch_bufs[c][i]);
                meas += v * v;
            }
            meas /= (float)channels;
        }
        a->detector_energy_sum += meas;
        ++a->detector_phase;
        if (a->detector_phase == decimate) {
            float control_energy;
            float gain_weight = a->detector_weight;
            meas = a->detector_energy_sum / (float)decimate;
            a->detector_energy_sum = 0.0f;
            a->detector_phase = 0u;
            a->rms_state = dsp_smooth_compensated(a->rms_state, meas, a->detector_weight, &a->rms_error);
            if (a->rms_state < 0.0f) {
                a->rms_state = 0.0f;
                a->rms_error = 0.0f;
            }
            control_energy = a->rms_state;
            /*
             * Only an actual peak overload activates the fast detector.
             * Ordinary programme modulation retains the slow RMS controller.
             * Hand back once the slow detector is within about 1 dB.
             */
            if (a->overload_active) {
                a->overload_energy += a->overload_weight * (meas - a->overload_energy);
                if (a->overload_energy <= HPM_AVL_OVERLOAD_HANDOFF_RATIO * a->rms_state) {
                    a->overload_active = 0;
                } else {
                    control_energy = a->overload_energy;
                }
            }
            level = sqrtf(control_energy);
            if (level > 1e-6f) {
                desired = a->target_lin / level;
                if (desired > a->max_gain) {
                    desired = a->max_gain;
                }
                if (desired < a->min_gain) {
                    desired = a->min_gain;
                }
            } else {
                desired = a->gain;
            }
            if (a->overload_active && desired < a->gain) {
                gain_weight = a->overload_weight;
            }
            a->gain = dsp_smooth_compensated(a->gain, desired, gain_weight, &a->gain_error);
        }
        /*
         * The RMS loop is deliberately slow. A quiet-to-hot transition must
         * not retain its boost until that loop settles: Q31 would saturate
         * before a downstream limiter can recover the waveform. Link the
         * instantaneous attack across channels, including skipped detector
         * ticks; recovery continues through the existing slow gain loop.
         */
        for (c = 0; c < channels; ++c) {
            float mag = fabsf(hpm_s2f(ch_bufs[c][i]));

            if (mag > input_peak) {
                input_peak = mag;
            }
        }
        if (input_peak > 0.0f && a->gain * input_peak > 1.0f) {
            if (!a->overload_active && a->overload_weight > a->detector_weight) {
                a->overload_energy = fmaxf(a->rms_state, meas);
                a->overload_active = 1;
            }
            a->gain = 1.0f / input_peak;
            a->gain_error = 0.0f;
        }
        {
            hpm_coef_t g = hpm_f2c(a->gain);
            for (c = 0; c < channels; ++c) {
                ch_bufs[c][i] = hpm_mul_coef(ch_bufs[c][i], g);
            }
        }
    }
}

float hpm_avl_get_gain(const hpm_avl_t *a)
{
    return a->gain;
}
