/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "dbe.h"
#include "dsp_internal.h"

#include "kernel/envelope.h"
#include "kernel/gain.h"

#include <math.h>

#define HPM_DBE_MIN_FREQ_HZ        1.0f
#define HPM_DBE_MIN_EFFECT_DB      0.0f
#define HPM_DBE_MAX_EFFECT_DB      24.0f
#define HPM_DBE_MIN_Q              0.1f
#define HPM_DBE_MAX_Q              20.0f
#define HPM_DBE_MIN_CEILING_DB     (-20.0f)
#define HPM_DBE_MAX_CEILING_DB     0.0f
#define HPM_DBE_MIN_RELEASE_MS     1.0f
#define HPM_DBE_MAX_RELEASE_MS     5000.0f
#define HPM_DBE_HOLD_CEILING_RATIO 0.998f
#define HPM_DBE_MIN_HOLD_MS        50.0f

static hpm_audio_status_t dbe_validate(const hpm_dbe_params_t *p, float sample_rate)
{
    float nyquist;

    if ((p == NULL) || !isfinite(sample_rate) || (sample_rate < 1000.0f)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (p->adaptive_release != 0 && p->adaptive_release != 1) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (((p->enable != 0) && (p->enable != 1)) || ((p->hpf_enable != 0) && (p->hpf_enable != 1)) ||
        ((p->mode != HPM_DBE_MODE_LOW_SHELF) && (p->mode != HPM_DBE_MODE_DYNAMIC_BPF))) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    nyquist = 0.5f * sample_rate;
    if (!dsp_in_range(p->effect_db, HPM_DBE_MIN_EFFECT_DB, HPM_DBE_MAX_EFFECT_DB) || !isfinite(p->centre_hz) || (p->centre_hz < HPM_DBE_MIN_FREQ_HZ) ||
        (p->centre_hz >= nyquist) || !dsp_in_range(p->bpf_q, HPM_DBE_MIN_Q, HPM_DBE_MAX_Q) || !dsp_in_range(p->hpf_hz, HPM_DBE_MIN_FREQ_HZ, 24000.0f) ||
        !dsp_in_range(p->ceiling_db, HPM_DBE_MIN_CEILING_DB, HPM_DBE_MAX_CEILING_DB) ||
        !dsp_in_range(p->release_ms, HPM_DBE_MIN_RELEASE_MS, HPM_DBE_MAX_RELEASE_MS)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (p->hpf_enable && (p->hpf_hz >= nyquist)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    return HPM_AUDIO_STATUS_OK;
}

void hpm_dbe_params_default(hpm_dbe_params_t *p)
{
    p->enable = 1;
    p->mode = HPM_DBE_MODE_DYNAMIC_BPF;
    p->effect_db = 6.0f;
    p->centre_hz = 78.0f;
    p->bpf_q = 1.0f;
    p->hpf_enable = 0;
    p->hpf_hz = 55.0f;
    p->ceiling_db = -1.0f;
    p->release_ms = 100.0f;
    p->adaptive_release = 1;
}

#if HPM_AUDIO_NUM == HPM_NUM_Q31
static void dbe_extend_coef(hpm_dbe_t *d, unsigned int stage, hpm_biquad_coef_t *coef, double g, double k, double m0, double m1, double m2)
{
    double denominator = 1 + g * (g + k);
    double values[5] = { (m0 + (m0 * k + m1) * g + (m0 + m2) * g * g) / denominator, 2 * ((m0 + m2) * g * g - m0) / denominator,
                         (m0 - (m0 * k + m1) * g + (m0 + m2) * g * g) / denominator, 2 * (g * g - 1) / denominator, (1 + g * (g - k)) / denominator };
    const int32_t base[5] = { coef->b0, coef->b1, coef->b2, coef->a1, coef->a2 };
    unsigned int i;

    /* Recover curvature lost near DC/Nyquist without changing sample format. */
    d->extended[stage] = g < .04 || g > 25;
    for (i = 0; i < 5; ++i) {
        d->coef_fraction[stage][i] = d->extended[stage] ? hpm_biquad_q46_residual(values[i], base[i]) : 0;
    }
}
#endif

static void build_coefs(hpm_dbe_t *d, const hpm_dbe_params_t *p)
{
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    /* Reserve internal shelf headroom before the linked branch controller. */
    hpm_biquad_design_scaled(&d->shelf, HPM_BIQUAD_LOWSHELF, d->sample_rate, p->centre_hz, 0.7071f, p->effect_db, 1.0f / 32);
#else
    hpm_biquad_design(&d->shelf, HPM_BIQUAD_LOWSHELF, d->sample_rate, p->centre_hz, 0.7071f, p->effect_db);
#endif
    hpm_biquad_design(&d->bpf, HPM_BIQUAD_BANDPASS, d->sample_rate, p->centre_hz, p->bpf_q, 0.0f);
    d->hpf_on = p->hpf_enable;
    if (p->hpf_enable) {
        hpm_biquad_design(&d->hpf, HPM_BIQUAD_HIGHPASS, d->sample_rate, p->hpf_hz, 0.7071f, 0.0f);
    } else {
        hpm_biquad_design_bypass(&d->hpf);
    }
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    {
        double a = pow(10.0, p->effect_db / 40.0);
        double g = tan(HPM_AUDIO_PI * p->centre_hz / d->sample_rate);
        double k = 1.0 / (double)0.7071f;

        dbe_extend_coef(d, 0, &d->shelf, g / sqrt(a), k, 1.0 / 32, k * (a - 1) / 32, (a * a - 1) / 32);
        dbe_extend_coef(d, 2, &d->bpf, g, 1.0 / p->bpf_q, 0, 1.0 / p->bpf_q, 0);
        if (p->hpf_enable) {
            dbe_extend_coef(d, 1, &d->hpf, tan(HPM_AUDIO_PI * p->hpf_hz / d->sample_rate), k, 1, -k, -1);
        }
    }
#else
    {
        double a = pow(10.0, p->effect_db / 40.0);
        double g = tan(HPM_AUDIO_PI * p->centre_hz / d->sample_rate);
        double k = 1.0 / (double)0.7071f;

        hpm_svf_design(&d->shelf_svf, g / sqrt(a), k);
        d->shelf_band_mix = (float)(k * (a - 1));
        d->shelf_low_mix = (float)(a * a - 1);
        hpm_svf_design(&d->bpf_svf, g, 1.0 / p->bpf_q);
        if (p->hpf_enable) {
            hpm_svf_design(&d->hpf_svf, tan(HPM_AUDIO_PI * p->hpf_hz / d->sample_rate), k);
        }
    }
#endif
    d->mode = p->mode;
    d->max_branch_gain = d->mode == HPM_DBE_MODE_DYNAMIC_BPF ? hpm_db_to_linear(p->effect_db) - 1.0f : 1.0f;
    if (d->branch_gain > d->max_branch_gain || d->branch_gain < 0.0f) {
        d->branch_gain = d->max_branch_gain;
        d->release_error = 0;
    }
    d->ceiling = hpm_db_to_linear(p->ceiling_db);
    if (d->adaptive_release != p->adaptive_release) {
        d->release_error = 0;
    }
    d->adaptive_release = p->adaptive_release;
    if (!d->adaptive_release) {
        d->recovery_armed = 0;
        d->unsafe_remaining = 0;
    }
    d->release_coef = hpm_one_pole_coef(p->release_ms, d->sample_rate);
    d->safe_release_weight = (float)-expm1(-1000.0 / ((double)fminf(p->release_ms, 10.0f) * d->sample_rate));
    {
        float weight = (float)-expm1(-1000.0 / ((double)p->release_ms * d->sample_rate));

        if (weight != d->release_weight) {
            d->release_error = 0;
        }
        d->release_weight = weight;
    }
    /*
     * Do not regrow enhancement between constrained bass peaks.
     * This hold precedes the configured recovery time.
     */
    {
        float hold = ceilf(fmaxf(d->sample_rate / p->centre_hz, HPM_DBE_MIN_HOLD_MS * d->sample_rate / 1000.0f));

        d->overload_hold_samples = hold >= DSP_UINT32_LIMIT_F ? UINT32_MAX : (uint32_t)hold;
    }
    if (d->unsafe_remaining > d->overload_hold_samples) {
        d->unsafe_remaining = d->overload_hold_samples;
    }
    if (d->overload_hold_remaining > d->overload_hold_samples) {
        d->overload_hold_remaining = d->overload_hold_samples;
    }
    d->enable = p->enable;
}

hpm_audio_status_t hpm_dbe_init(hpm_dbe_t *d, const hpm_dbe_params_t *p, float sample_rate, uint16_t channels)
{
    hpm_audio_status_t st;
    hpm_dbe_params_t safe;

    if (d == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (channels > HPM_MAX_CHANNELS) {
        channels = HPM_MAX_CHANNELS;
    }
    d->channels = channels;
    d->sample_rate = (isfinite(sample_rate) && (sample_rate >= 1000.0f)) ? sample_rate : 48000.0f;
    d->branch_gain = -1.0f;
    d->release_weight = 0;
    d->adaptive_release = 0;
    d->release_error = 0;
    d->overload_hold_remaining = 0;
    d->unsafe_remaining = 0;
    d->recovery_armed = 0;
    st = dbe_validate(p, sample_rate);
    if (st == HPM_AUDIO_STATUS_OK) {
        build_coefs(d, p);
    } else {
        hpm_dbe_params_default(&safe);
        safe.enable = 0;
        build_coefs(d, &safe);
    }
    hpm_dbe_reset(d);
    return st;
}

static void dbe_reset_filters(hpm_dbe_t *d);

hpm_audio_status_t hpm_dbe_set_params(hpm_dbe_t *d, const hpm_dbe_params_t *p)
{
    hpm_audio_status_t st;

    if (d == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    st = dbe_validate(p, d->sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    {
        int reset_history = (!d->enable && p->enable) || d->mode != p->mode || d->hpf_on != !!p->hpf_enable;
        build_coefs(d, p);
        if (reset_history) {
            dbe_reset_filters(d);
        }
    }
    return HPM_AUDIO_STATUS_OK;
}

static void dbe_reset_filters(hpm_dbe_t *d)
{
    uint16_t c;
    for (c = 0; c < HPM_MAX_CHANNELS; ++c) {
        hpm_biquad_state_reset(&d->shelf_state[c]);
        hpm_biquad_state_reset(&d->hpf_state[c]);
#if HPM_AUDIO_NUM == HPM_NUM_Q31
        d->shelf_error[c][0] = d->shelf_error[c][1] = 0;
        d->hpf_error[c][0] = d->hpf_error[c][1] = 0;
#else
        hpm_svf_reset(&d->shelf_svf_state[c]);
        hpm_svf_reset(&d->hpf_svf_state[c]);
#endif
    }
    hpm_biquad_state_reset(&d->bpf_state);
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    d->bpf_error[0] = d->bpf_error[1] = 0;
#else
    hpm_svf_reset(&d->bpf_svf_state);
#endif
}

void hpm_dbe_reset(hpm_dbe_t *d)
{
    dbe_reset_filters(d);
    d->branch_gain = d->max_branch_gain;
    d->release_error = 0;
    d->overload_hold_remaining = 0;
    d->unsafe_remaining = 0;
    d->recovery_armed = 0;
}

static float allowed_branch_gain(float dry, float branch, float ceiling, float max_gain)
{
    float allowed;
    float projected;

    if (fabsf(branch) < 1e-12f) {
        return max_gain;
    }
    if (dry >= ceiling || dry <= -ceiling) {
        return 0.0f;
    }
    projected = dry + branch * max_gain;
    if (projected <= ceiling && projected >= -ceiling) {
        return max_gain;
    }
    allowed = branch > 0.0f ? (ceiling - dry) / branch : (-ceiling - dry) / branch;
    if (allowed < 0.0f) {
        allowed = 0.0f;
    } else if (allowed > max_gain) {
        allowed = max_gain;
    }
    return allowed;
}

static float recovered_branch_gain(hpm_dbe_t *d, float current, float allowed)
{
    float next;

    if (allowed < current) {
        d->release_error = 0;
        return allowed;
    }
    if (current >= d->max_branch_gain) {
        d->recovery_armed = 0;
        d->release_error = 0;
        return d->max_branch_gain;
    }
    /*
     * Accurate increment and compensated accumulation preserve slow release
     * at high rates, without quantizing 1-exp(-1/tau) by subtraction.
     */
    /*
     * Accelerate only after real protection and sustained spare headroom.
     * Fixed mode and ordinary startup retain the configured time constant.
     */
    float weight = (d->adaptive_release && d->recovery_armed && !d->unsafe_remaining) ? d->safe_release_weight : d->release_weight;
    next = dsp_smooth_compensated(current, d->max_branch_gain, weight, &d->release_error);
    if (next > allowed) {
        d->release_error = 0;
        next = allowed;
    }
    return next;
}

static float fixed_controlled_branch_gain(hpm_dbe_t *d, float current, float allowed, int near_ceiling);

static float controlled_branch_gain(hpm_dbe_t *d, float current, float allowed, int near_ceiling, int unsafe)
{
    if (!d->recovery_armed && allowed >= current) {
        return fixed_controlled_branch_gain(d, current, allowed, near_ceiling);
    }
    if (d->adaptive_release && allowed < current) {
        d->recovery_armed = 1;
    }
    if (d->adaptive_release && unsafe) {
        d->unsafe_remaining = d->overload_hold_samples;
    } else if (d->unsafe_remaining) {
        --d->unsafe_remaining;
    }
    /*
     * Hold every reduction for a bass cycle, including partial attenuation.
     * Releasing between peaks otherwise flattens the waveform even when the
     * unenhanced signal itself is below the output ceiling.
     */
    /*
     * Refresh on output proximity rather than exact gain equality: sampled
     * peaks can change phase from cycle to cycle. A 0.2% output guard costs
     * at most .0174 dB for an in-phase steady enhancement at the ceiling.
     */
    if (allowed < current || near_ceiling) {
        d->overload_hold_remaining = d->overload_hold_samples;
        allowed = fminf(allowed, current);
    } else if (d->overload_hold_remaining > 0U) {
        --d->overload_hold_remaining;
        allowed = current;
    }
    return recovered_branch_gain(d, current, allowed);
}

static float fixed_recovered_branch_gain(hpm_dbe_t *d, float current, float allowed)
{
    float next;

    if (allowed < current) {
        d->release_error = 0;
        return allowed;
    }
    if (current >= d->max_branch_gain) {
        d->recovery_armed = 0;
        d->release_error = 0;
        return d->max_branch_gain;
    }
    /*
     * Accurate increment and compensated accumulation preserve slow release
     * at high rates, without quantizing 1-exp(-1/tau) by subtraction.
     */
    next = dsp_smooth_compensated(current, d->max_branch_gain, d->release_weight, &d->release_error);
    if (next > allowed) {
        d->release_error = 0;
        next = allowed;
    }
    return next;
}

static float fixed_controlled_branch_gain(hpm_dbe_t *d, float current, float allowed, int near_ceiling)
{
    if (allowed < current) {
        d->recovery_armed = 1;
    }
    /*
     * Hold every reduction for a bass cycle, including partial attenuation.
     * Releasing between peaks otherwise flattens the waveform even when the
     * unenhanced signal itself is below the output ceiling.
     */
    /*
     * Refresh on output proximity rather than exact gain equality: sampled
     * peaks can change phase from cycle to cycle. A 0.2% output guard costs
     * at most .0174 dB for an in-phase steady enhancement at the ceiling.
     */
    if (allowed < current || near_ceiling) {
        d->overload_hold_remaining = d->overload_hold_samples;
        allowed = fminf(allowed, current);
    } else if (d->overload_hold_remaining > 0U) {
        --d->overload_hold_remaining;
        allowed = current;
    }
    return fixed_recovered_branch_gain(d, current, allowed);
}

static float managed_output(float dry, float branch, float branch_gain, float ceiling)
{
    float out = dry + branch * branch_gain;

    if (dry < ceiling && dry > -ceiling) {
        if (out > ceiling) {
            out = ceiling;
        } else if (out < -ceiling) {
            out = -ceiling;
        }
    }
    return out;
}

/*
 * Keep the existing transfer functions while avoiding low-frequency
 * direct-form rounding amplification. Branch control is applied afterward.
 */
static hpm_sample_t dbe_filter_tick(hpm_dbe_t *d, unsigned int stage, uint16_t ch, hpm_sample_t x)
{
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    const hpm_biquad_coef_t *coef = stage == 0 ? &d->shelf : stage == 1 ? &d->hpf : &d->bpf;
    hpm_biquad_state_t *state = stage == 0 ? &d->shelf_state[ch] : stage == 1 ? &d->hpf_state[ch] : &d->bpf_state;
    int64_t *error = stage == 0 ? d->shelf_error[ch] : stage == 1 ? d->hpf_error[ch] : d->bpf_error;

    if (d->extended[stage]) {
        hpm_biquad_block_extended(coef, d->coef_fraction[stage], state, &error[0], &error[1], &x, 1);
    } else {
        hpm_biquad_block_compensated(coef, state, &error[0], &error[1], &x, 1);
    }
    return x;
#else
    const hpm_svf_coef_t *coef = stage == 0 ? &d->shelf_svf : stage == 1 ? &d->hpf_svf : &d->bpf_svf;
    hpm_svf_state_t *state = stage == 0 ? &d->shelf_svf_state[ch] : stage == 1 ? &d->hpf_svf_state[ch] : &d->bpf_svf_state;
    float low, band;

    hpm_svf_tick(coef, state, x, &low, &band);
    return stage == 0 ? x + d->shelf_band_mix * band + d->shelf_low_mix * low : stage == 1 ? x - coef->k * band - low : coef->k * band;
#endif
}

static void dbe_hpf(hpm_dbe_t *d, uint16_t ch, hpm_sample_t *buf, uint32_t n)
{
    uint32_t i;

    for (i = 0; i < n; ++i) {
        buf[i] = dbe_filter_tick(d, 1, ch, buf[i]);
    }
}

static void process_low_shelf_fixed_scan(hpm_dbe_t *d, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n, uint16_t first_channel)
{
    float branches[HPM_MAX_CHANNELS];
    uint32_t i;
    uint32_t last_unsafe = 0, initial_remaining = d->unsafe_remaining;

    for (i = 0; i < n; ++i) {
        float allowed = d->max_branch_gain;
        int near_ceiling = 0;
        uint16_t c;

        for (c = 0; c < channels; ++c) {
            float dry = hpm_s2f(ch_bufs[c][i]);
            float wet = hpm_s2f(dbe_filter_tick(d, 0, c + first_channel, ch_bufs[c][i]));
#if HPM_AUDIO_NUM == HPM_NUM_Q31
            wet *= 32;
#endif
            float channel_allowed;

            branches[c] = wet - dry;
            if (fabsf(dry + branches[c] * d->max_branch_gain) > .5f * d->ceiling) {
                last_unsafe = i + 1;
            }
            if (fabsf(dry + branches[c] * d->branch_gain) >= HPM_DBE_HOLD_CEILING_RATIO * d->ceiling) {
                near_ceiling = 1;
            }
            channel_allowed = allowed_branch_gain(dry, branches[c], d->ceiling, d->max_branch_gain);
            if (channel_allowed < allowed) {
                allowed = channel_allowed;
            }
        }
        d->branch_gain = fixed_controlled_branch_gain(d, d->branch_gain, allowed, near_ceiling);
        for (c = 0; c < channels; ++c) {
            float dry = hpm_s2f(ch_bufs[c][i]);
            ch_bufs[c][i] = hpm_f2s(managed_output(dry, branches[c], d->branch_gain, d->ceiling));
        }
    }
    d->unsafe_remaining = last_unsafe ? d->overload_hold_samples - (n - last_unsafe) : initial_remaining - n;
}

static void process_low_shelf(hpm_dbe_t *d, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n, uint16_t first_channel)
{
    if (d->adaptive_release && n && d->unsafe_remaining > n) {
        process_low_shelf_fixed_scan(d, ch_bufs, channels, n, first_channel);
        return;
    }
    float branches[HPM_MAX_CHANNELS];
    uint32_t i;

    for (i = 0; i < n; ++i) {
        float allowed = d->max_branch_gain;
        int near_ceiling = 0;
        int unsafe = 0;
        uint16_t c;

        for (c = 0; c < channels; ++c) {
            float dry = hpm_s2f(ch_bufs[c][i]);
            float wet = hpm_s2f(dbe_filter_tick(d, 0, c + first_channel, ch_bufs[c][i]));
#if HPM_AUDIO_NUM == HPM_NUM_Q31
            wet *= 32;
#endif
            float channel_allowed;

            branches[c] = wet - dry;
            unsafe |= fabsf(dry + branches[c] * d->max_branch_gain) > .5f * d->ceiling;
            if (fabsf(dry + branches[c] * d->branch_gain) >= HPM_DBE_HOLD_CEILING_RATIO * d->ceiling) {
                near_ceiling = 1;
            }
            channel_allowed = allowed_branch_gain(dry, branches[c], d->ceiling, d->max_branch_gain);
            if (channel_allowed < allowed) {
                allowed = channel_allowed;
            }
        }
        d->branch_gain = controlled_branch_gain(d, d->branch_gain, allowed, near_ceiling, unsafe);
        for (c = 0; c < channels; ++c) {
            float dry = hpm_s2f(ch_bufs[c][i]);
            ch_bufs[c][i] = hpm_f2s(managed_output(dry, branches[c], d->branch_gain, d->ceiling));
        }
    }
}

static float dynamic_allowed_gain(const hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t i, float branch, float ceiling, float max_gain)
{
    float worst_dry;
    uint16_t c;

    if (fabsf(branch) < 1e-12f) {
        return max_gain;
    }
    worst_dry = hpm_s2f(ch_bufs[0][i]);
    if (worst_dry >= ceiling || worst_dry <= -ceiling) {
        return 0.0f;
    }
    for (c = 1; c < channels; ++c) {
        float dry = hpm_s2f(ch_bufs[c][i]);

        if (dry >= ceiling || dry <= -ceiling) {
            return 0.0f;
        }
        if ((branch > 0.0f && dry > worst_dry) || (branch < 0.0f && dry < worst_dry)) {
            worst_dry = dry;
        }
    }
    return allowed_branch_gain(worst_dry, branch, ceiling, max_gain);
}

static float dynamic_allowed_gain_stereo(float dry_left, float dry_right, float branch, float ceiling, float max_gain)
{
    float worst_dry;

    if (dry_left >= ceiling || dry_left <= -ceiling || dry_right >= ceiling || dry_right <= -ceiling) {
        return 0.0f;
    }
    if (branch > 0.0f) {
        worst_dry = dry_left > dry_right ? dry_left : dry_right;
    } else {
        worst_dry = dry_left < dry_right ? dry_left : dry_right;
    }
    return allowed_branch_gain(worst_dry, branch, ceiling, max_gain);
}

static void process_dynamic_filtered_fixed_scan(hpm_dbe_t *d, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n)
{
    const float max_branch_gain = d->max_branch_gain;
    const float ceiling = d->ceiling;
    float branch_gain = d->branch_gain;
    uint32_t i;
    uint32_t last_unsafe = 0, initial_remaining = d->unsafe_remaining;

    for (i = 0; i < n; ++i) {
        hpm_sample_t mono_sample;
        float dry_left = 0.0f;
        float dry_right = 0.0f;
        float branch;
        float allowed;
        int near_ceiling = 0;
        uint16_t c;

        if (channels == 2U) {
            dry_left = hpm_s2f(ch_bufs[0][i]);
            dry_right = hpm_s2f(ch_bufs[1][i]);
            mono_sample = hpm_f2s((dry_left + dry_right) * 0.5f);
        } else {
            float mono = 0.0f;
            for (c = 0; c < channels; ++c) {
                mono += hpm_s2f(ch_bufs[c][i]);
            }
            mono_sample = hpm_f2s(mono / (float)channels);
        }
        branch = hpm_s2f(dbe_filter_tick(d, 2, 0, mono_sample));
        if (channels == 2U) {
            allowed = dynamic_allowed_gain_stereo(dry_left, dry_right, branch, ceiling, max_branch_gain);
        } else {
            allowed = dynamic_allowed_gain((const hpm_sample_t *const *)ch_bufs, channels, i, branch, ceiling, max_branch_gain);
        }
        for (c = 0; c < channels; ++c) {
            float dry = hpm_s2f(ch_bufs[c][i]);

            if (fabsf(dry + branch * max_branch_gain) > .5f * ceiling) {
                last_unsafe = i + 1;
            }
            if (fabsf(dry + branch * branch_gain) >= HPM_DBE_HOLD_CEILING_RATIO * ceiling) {
                near_ceiling = 1;
            }
        }
        branch_gain = fixed_controlled_branch_gain(d, branch_gain, allowed, near_ceiling);
        if (channels == 2U) {
            ch_bufs[0][i] = hpm_f2s(managed_output(dry_left, branch, branch_gain, ceiling));
            ch_bufs[1][i] = hpm_f2s(managed_output(dry_right, branch, branch_gain, ceiling));
        } else {
            for (c = 0; c < channels; ++c) {
                float dry = hpm_s2f(ch_bufs[c][i]);
                ch_bufs[c][i] = hpm_f2s(managed_output(dry, branch, branch_gain, ceiling));
            }
        }
    }
    d->branch_gain = branch_gain;
    d->unsafe_remaining = last_unsafe ? d->overload_hold_samples - (n - last_unsafe) : initial_remaining - n;
}

static void process_dynamic_filtered(hpm_dbe_t *d, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n)
{
    if (d->adaptive_release && n && d->unsafe_remaining > n) {
        process_dynamic_filtered_fixed_scan(d, ch_bufs, channels, n);
        return;
    }
    const float max_branch_gain = d->max_branch_gain;
    const float ceiling = d->ceiling;
    float branch_gain = d->branch_gain;
    uint32_t i;

    for (i = 0; i < n; ++i) {
        hpm_sample_t mono_sample;
        float dry_left = 0.0f;
        float dry_right = 0.0f;
        float branch;
        float allowed;
        int near_ceiling = 0;
        int unsafe = 0;
        uint16_t c;

        if (channels == 2U) {
            dry_left = hpm_s2f(ch_bufs[0][i]);
            dry_right = hpm_s2f(ch_bufs[1][i]);
            mono_sample = hpm_f2s((dry_left + dry_right) * 0.5f);
        } else {
            float mono = 0.0f;
            for (c = 0; c < channels; ++c) {
                mono += hpm_s2f(ch_bufs[c][i]);
            }
            mono_sample = hpm_f2s(mono / (float)channels);
        }
        branch = hpm_s2f(dbe_filter_tick(d, 2, 0, mono_sample));
        if (channels == 2U) {
            allowed = dynamic_allowed_gain_stereo(dry_left, dry_right, branch, ceiling, max_branch_gain);
        } else {
            allowed = dynamic_allowed_gain((const hpm_sample_t *const *)ch_bufs, channels, i, branch, ceiling, max_branch_gain);
        }
        for (c = 0; c < channels; ++c) {
            float dry = hpm_s2f(ch_bufs[c][i]);

            unsafe |= fabsf(dry + branch * max_branch_gain) > .5f * ceiling;
            if (fabsf(dry + branch * branch_gain) >= HPM_DBE_HOLD_CEILING_RATIO * ceiling) {
                near_ceiling = 1;
            }
        }
        branch_gain = controlled_branch_gain(d, branch_gain, allowed, near_ceiling, unsafe);
        if (channels == 2U) {
            ch_bufs[0][i] = hpm_f2s(managed_output(dry_left, branch, branch_gain, ceiling));
            ch_bufs[1][i] = hpm_f2s(managed_output(dry_right, branch, branch_gain, ceiling));
        } else {
            for (c = 0; c < channels; ++c) {
                float dry = hpm_s2f(ch_bufs[c][i]);
                ch_bufs[c][i] = hpm_f2s(managed_output(dry, branch, branch_gain, ceiling));
            }
        }
    }
    d->branch_gain = branch_gain;
}

void hpm_dbe_process(hpm_dbe_t *d, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n)
{
    uint16_t c;

    if (!d->enable || channels == 0U) {
        return;
    }
    if (channels > d->channels) {
        channels = d->channels;
    }
    if (channels > HPM_MAX_CHANNELS) {
        channels = HPM_MAX_CHANNELS;
    }
    if (channels == 0U) {
        return;
    }

    if (d->mode == HPM_DBE_MODE_LOW_SHELF) {
        for (c = 0; c < channels; ++c) {
            if (d->hpf_on) {
                dbe_hpf(d, c, ch_bufs[c], n);
            }
        }
        process_low_shelf(d, ch_bufs, channels, n, 0);
        return;
    }

    if (d->hpf_on) {
        for (c = 0; c < channels; ++c) {
            dbe_hpf(d, c, ch_bufs[c], n);
        }
    }
    process_dynamic_filtered(d, ch_bufs, channels, n);
}

void hpm_dbe_process_channel(hpm_dbe_t *d, uint16_t ch, hpm_sample_t *buf, uint32_t n)
{
    hpm_sample_t *channels[1];

    if (ch >= d->channels || ch >= HPM_MAX_CHANNELS || !d->enable) {
        return;
    }
    if (d->hpf_on) {
        dbe_hpf(d, ch, buf, n);
    }
    channels[0] = buf;
    if (d->mode == HPM_DBE_MODE_LOW_SHELF) {
        process_low_shelf(d, channels, 1U, n, ch);
    } else {
        process_dynamic_filtered(d, channels, 1U, n);
    }
}

static float dbe_filter_magnitude(const hpm_dbe_t *d, unsigned int stage, float freq_hz)
{
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    const hpm_biquad_coef_t *coef = stage == 0 ? &d->shelf : stage == 1 ? &d->hpf : &d->bpf;
    const int32_t base[5] = { coef->b0, coef->b1, coef->b2, coef->a1, coef->a2 };
    double values[5];
    double w = 2 * HPM_AUDIO_PI * freq_hz / d->sample_rate;
    double nr, ni, dr, di;
    unsigned int i;

    for (i = 0; i < 5; ++i) {
        values[i] = (double)base[i] / HPM_AUDIO_Q27_SCALE;
        if (d->extended[stage]) {
            values[i] += d->coef_fraction[stage][i] / (double)HPM_AUDIO_Q46_SCALE;
        }
    }
    nr = values[0] + values[1] * cos(w) + values[2] * cos(2 * w);
    ni = -values[1] * sin(w) - values[2] * sin(2 * w);
    dr = 1 + values[3] * cos(w) + values[4] * cos(2 * w);
    di = -values[3] * sin(w) - values[4] * sin(2 * w);
    return (float)(sqrt((nr * nr + ni * ni) / (dr * dr + di * di)) * (stage == 0 ? 32 : 1));
#else
    const hpm_svf_coef_t *coef = stage == 0 ? &d->shelf_svf : stage == 1 ? &d->hpf_svf : &d->bpf_svf;
    double m0 = stage == 2 ? 0 : 1;
    double m1 = stage == 0 ? d->shelf_band_mix : stage == 1 ? -coef->k : coef->k;
    double m2 = stage == 0 ? d->shelf_low_mix : stage == 1 ? -1 : 0;

    return hpm_svf_magnitude(coef, m0, m1, m2, d->sample_rate, freq_hz);
#endif
}

float hpm_dbe_magnitude(const hpm_dbe_t *d, float freq_hz)
{
    float mag;

    if (d->mode == HPM_DBE_MODE_DYNAMIC_BPF) {
        float branch = dbe_filter_magnitude(d, 2, freq_hz);

        /* Triangle-inequality bound, not the complex parallel-sum response. */
        mag = 1.0f + d->max_branch_gain * branch;
    } else {
        mag = dbe_filter_magnitude(d, 0, freq_hz);
    }
    if (d->hpf_on) {
        mag *= dbe_filter_magnitude(d, 1, freq_hz);
    }
    return mag;
}
