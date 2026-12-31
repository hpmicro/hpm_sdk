/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "rev.h"

#include <math.h>
#include <string.h>

#ifndef HPM_PI
#define HPM_PI ((float)HPM_AUDIO_PI)
#endif

#define HPM_REV_MOD_SEGMENT_FRAMES 32U

/*
 * Fixed loop-input HPF corner: sustained LF energy drives the feedback
 * lines into their +-1.2 backstop on long decays; cutting it at the loop
 * input removes the dominant clamp source. The wet output still gets its
 * user-facing low_cut via the wet HPF, so this fixed pole only shapes the
 * tail's LF sustain, not the direct early reflections.
 */
#define HPM_REV_LOOP_HPF_HZ 190.0f

/* Frequency bins for the loop energy buildup estimate. */
#define HPM_REV_ENERGY_BINS 12

/*
 * Diffuser backstops are +/-1.2, beyond a Q31 sample's unit range.
 * Store half amplitude in Q31 diffuser memories and restore on read.
 * The FDN uses float storage in both backends, with +/-16 backstops;
 * its feedback arithmetic was already float.
 * Predelay and public samples retain their normal scale.
 */
static hpm_sample_t rev_store_internal(float value)
{
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    return hpm_f2s(value * 0.5f);
#else
    return hpm_f2s(value);
#endif
}

static float rev_load_internal(hpm_sample_t value)
{
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    return 2.0f * hpm_s2f(value);
#else
    return hpm_s2f(value);
#endif
}

static const float hpm_rev_base_delay_ms[HPM_REV_MAX_LINES] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.1f, 61.7f, 67.9f, 79.3f, 83.9f, 89.3f, 97.1f, 103.3f };

static const float hpm_rev_diff_ms[HPM_REV_DIFFUSERS] = { 3.1f, 4.7f, 8.3f, 12.9f };

static const float hpm_rev_er_ms[HPM_REV_ER_TAPS] = { 5.3f, 7.9f, 11.3f, 13.7f, 17.1f, 19.9f, 23.3f, 28.9f, 31.7f, 37.1f, 41.9f, 47.3f };

static float clampf(float x, float lo, float hi)
{
    if (x < lo) {
        return lo;
    }
    if (x > hi) {
        return hi;
    }
    return x;
}

static uint32_t ms_to_samples(float ms, float sample_rate)
{
    float s = ms * 0.001f * sample_rate;
    if (s < 0.0f) {
        s = 0.0f;
    }
    return (uint32_t)(s + 0.5f);
}

static float one_pole_alpha(float hz, float sample_rate)
{
    float x;
    if (hz <= 0.0f) {
        return 1.0f;
    }
    x = expf(-2.0f * HPM_PI * hz / sample_rate);
    return 1.0f - x;
}

/*
 * Preserve the 48 kHz damping magnitude at the nominal 1 kHz
 * decay reference. A fixed discrete pole otherwise changes the audible
 * decay dramatically with sample rate. For H(z)=a/(1-(1-a)z^-1),
 * |H|^-2-1 = 4*sin(w/2)^2*(1-a)/a^2. Solve this for the new a.
 * This changes configuration math only, not the per-sample loop.
 */
static float rev_damping_alpha(float damping, float sample_rate)
{
    double a = 1.0 - 0.90 * (double)clampf(damping, 0.0f, 1.0f);
    double frequency = fmin(1000.0, (double)sample_rate * .125);
    double reference = sin(HPM_AUDIO_PI * frequency / 48000.0);
    double current = sin(HPM_AUDIO_PI * frequency / sample_rate);
    double c = (1.0 - a) / (a * a) * reference * reference / (current * current);
    return (float)(2.0 / (1.0 + sqrt(1.0 + 4.0 * c)));
}

static float smooth_alpha_ms(float ms, float sample_rate)
{
    if (ms <= 0.0f) {
        return 1.0f;
    }
    return 1.0f - expf(-1.0f / (ms * 0.001f * sample_rate));
}

static float smooth_to(float current, float target, float alpha)
{
    return current + alpha * (target - current);
}

static float rev_tail_floor(void)
{
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    return 0.000000002f;
#else
    return 0.000000001f;
#endif
}

/*
 * Steady-state loop energy buildup of one feedback line for white input:
 * mean over frequency of |H_in(w)|^2 / (1 - g^2 |H_damp(w)|^2), where H_in
 * is the loop-input HPF and H_damp the in-loop one-pole damping low-pass.
 * Long decays (g -> 1) store proportionally more energy; the FDN input
 * scale divides this out so wet loudness stops growing with rt60 and the
 * internal bounds stay out of reach for normal material.
 */
static float rev_line_buildup(float g, float damp_alpha, float hpf_alpha)
{
    float b = 1.0f - damp_alpha;
    float bh = 1.0f - hpf_alpha;
    float g2 = g * g;
    float acc = 0.0f;
    int k;
    for (k = 0; k < HPM_REV_ENERGY_BINS; ++k) {
        float w = HPM_PI * ((float)k + 0.5f) / (float)HPM_REV_ENERGY_BINS;
        float cw = cosf(w);
        float lp2 = (damp_alpha * damp_alpha) / (1.0f - 2.0f * b * cw + b * b);
        float hp2 = (bh * bh) * (2.0f - 2.0f * cw) / (1.0f - 2.0f * bh * cw + bh * bh);
        float denom = 1.0f - g2 * lp2;
        if (denom < 0.02f) {
            denom = 0.02f;
        }
        acc += hp2 / denom;
    }
    return acc / (float)HPM_REV_ENERGY_BINS;
}

static float rev_config_buildup(const float *gains, uint16_t lines, float damp_alpha, float hpf_alpha)
{
    double acc = 0.0;
    uint16_t i;
    for (i = 0; i < lines; ++i) {
        acc += (double)rev_line_buildup(gains[i], damp_alpha, hpf_alpha);
    }
    return (float)(acc / (double)lines);
}

/*
 * Buildup of the library-default reference configuration (NORMAL 8 lines,
 * room 0.65, rt60 1800 ms, damping 0.45). The normalization factor is 1.0
 * there, so default/medium settings keep their historical wet level and
 * only long high-g tails are pulled down.
 */
static float rev_reference_buildup(float hpf_alpha, float sample_rate)
{
    float ref_gains[8];
    float rt60_s = 1800.0f * 0.001f * 1.18f;
    float room_scale = 0.72f + 0.58f * 0.65f;
    float damp_alpha = rev_damping_alpha(0.45f, sample_rate);
    int i;
    for (i = 0; i < 8; ++i) {
        float delay_s = hpm_rev_base_delay_ms[i] * room_scale * 0.001f;
        float g = powf(10.0f, -3.0f * delay_s / rt60_s);
        if (g > 0.985f) {
            g = 0.985f;
        }
        ref_gains[i] = g;
    }
    return rev_config_buildup(ref_gains, 8u, damp_alpha, hpf_alpha);
}

void hpm_rev_params_default(hpm_rev_params_t *p)
{
    if (p == NULL) {
        return;
    }
    p->enable = 1;
    p->quality = HPM_REV_NORMAL;
    p->mix = 0.25f;
    p->pre_delay_ms = 18.0f;
    p->rt60_ms = 1800.0f;
    p->room_size = 0.65f;
    p->diffusion = 0.72f;
    p->damping = 0.45f;
    p->low_cut_hz = 120.0f;
    p->high_cut_hz = 9200.0f;
    p->width = 1.0f;
    p->er_level = 0.32f;
    p->late_level = 0.78f;
    p->mod_depth_ms = 0.35f;
    p->mod_rate_hz = 0.27f;
}

static uint16_t rev_quality_lines(hpm_rev_quality_t q)
{
    if (q == HPM_REV_LITE) {
        return 4u;
    }
    if (q == HPM_REV_HIGH) {
        return 12u;
    }
    return 8u;
}

static hpm_rev_quality_t rev_lines_quality(uint16_t lines)
{
    if (lines <= 4u) {
        return HPM_REV_LITE;
    }
    if (lines <= 8u) {
        return HPM_REV_NORMAL;
    }
    return HPM_REV_HIGH;
}

/*
 * Per-line storage: worst case is room_size 1.0 (scale 1.30), maximum
 * modulation delay, and the interpolation guard.
 */
static uint32_t rev_line_cap_samples(uint16_t line, float sample_rate)
{
    uint32_t n = ms_to_samples(hpm_rev_base_delay_ms[line] * 1.30f, sample_rate);
    if (n < 8u) {
        n = 8u;
    }
    return n + ms_to_samples(2.0f, sample_rate) + 2u;
}

/*
 * Pre-delay storage: the 100 ms parameter max plus the longest early-
 * reflection tap span (last tap * max room scale), so every ER tap stays
 * addressable at any legal parameter combination.
 */
static uint32_t rev_predelay_cap_samples(float sample_rate)
{
    float span_ms = HPM_REV_MAX_PREDELAY_MS + hpm_rev_er_ms[HPM_REV_ER_TAPS - 1] * 1.30f;
    return ms_to_samples(span_ms, sample_rate) + 1u;
}

static uint32_t rev_diffuser_cap_samples(uint16_t idx, float sample_rate)
{
    uint32_t n = ms_to_samples(hpm_rev_diff_ms[idx] * 1.30f, sample_rate);
    if (n < 1u) {
        n = 1u;
    }
    return n;
}

static uint32_t rev_align8(uint32_t x)
{
    return (x + 7u) & ~7u;
}

uint32_t hpm_rev_memory_bytes(hpm_rev_quality_t max_quality, float sample_rate)
{
    uint16_t lines = rev_quality_lines(max_quality);
    uint32_t total = 0u;
    uint16_t i;
    for (i = 0; i < lines; ++i) {
        total += rev_align8(rev_line_cap_samples(i, sample_rate) * (uint32_t)sizeof(float));
    }
    total += 2u * rev_align8(rev_predelay_cap_samples(sample_rate) * (uint32_t)sizeof(hpm_sample_t));
    for (i = 0; i < HPM_REV_DIFFUSERS; ++i) {
        total += rev_align8(rev_diffuser_cap_samples(i, sample_rate) * (uint32_t)sizeof(hpm_sample_t));
    }
    return total;
}

hpm_audio_status_t hpm_rev_init(hpm_rev_t *r, const hpm_rev_params_t *p, float sample_rate, uint16_t channels, hpm_rev_quality_t max_quality, void *mem,
                                uint32_t mem_size)
{
    uint8_t *cursor;
    uint32_t need;
    uint16_t i;

    if ((r == NULL) || (p == NULL)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    memset(r, 0, sizeof(*r));
    r->sample_rate = sample_rate;
    r->inv_sample_rate = 1.0f / sample_rate;
    r->channels = channels;

    need = hpm_rev_memory_bytes(max_quality, sample_rate);
    if ((mem == NULL) || (mem_size < need)) {
        /* Unprovisioned: lines stays 0 and process() is a safe no-op. */
        return (mem == NULL) ? HPM_AUDIO_STATUS_INVALID_ARGUMENT : HPM_AUDIO_STATUS_BUFFER_TOO_SMALL;
    }

    r->lines_cap = rev_quality_lines(max_quality);
    cursor = (uint8_t *)mem;
    for (i = 0; i < r->lines_cap; ++i) {
        r->delay_cap[i] = rev_line_cap_samples(i, sample_rate);
        r->delay[i] = (float *)cursor;
        cursor += rev_align8(r->delay_cap[i] * (uint32_t)sizeof(float));
    }
    r->predelay_cap = rev_predelay_cap_samples(sample_rate);
    r->predelay_l = (hpm_sample_t *)cursor;
    cursor += rev_align8(r->predelay_cap * (uint32_t)sizeof(hpm_sample_t));
    r->predelay_r = (hpm_sample_t *)cursor;
    cursor += rev_align8(r->predelay_cap * (uint32_t)sizeof(hpm_sample_t));
    for (i = 0; i < HPM_REV_DIFFUSERS; ++i) {
        r->diffuser_cap[i] = rev_diffuser_cap_samples(i, sample_rate);
        r->diffuser_buf[i] = (hpm_sample_t *)cursor;
        cursor += rev_align8(r->diffuser_cap[i] * (uint32_t)sizeof(hpm_sample_t));
    }

    (void)hpm_rev_set_params(r, p); /* provisioned: cannot reject */
    hpm_rev_reset(r);
    return HPM_AUDIO_STATUS_OK;
}

static void rev_reset_signal_states(hpm_rev_t *r);

hpm_audio_status_t hpm_rev_set_params(hpm_rev_t *r, const hpm_rev_params_t *p)
{
    static const float er_gain[HPM_REV_ER_TAPS] = { 0.72f, 0.58f, 0.52f, 0.45f, 0.38f, 0.34f, 0.30f, 0.26f, 0.23f, 0.20f, 0.17f, 0.15f };
    static const float inject_sign[HPM_REV_MAX_LINES] = { 1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, -1.0f, 1.0f, 1.0f, -1.0f, -1.0f, 1.0f };
    float rt60_s;
    float room_scale;
    float low_cut;
    float high_cut;
    float max_mod;
    float loop_hpf_hz;
    float buildup;
    float norm_c;
    uint16_t old_lines;
    int first_config;
    int reenable;
    int topology_dirty = 0;
    int i;

    if ((r == NULL) || (p == NULL)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    if (r->lines_cap == 0u) {
        /*
         * Unprovisioned instance: process() stays a no-op. An enable
         * request is a configuration error - mark and report it.
         * NOT_PROVISIONED is distinct from BUFFER_TOO_SMALL: the arena
         * size is not the problem, the feature was never declared.
         */
        if (p->enable) {
            ++r->enable_rejected;
            return HPM_AUDIO_STATUS_NOT_PROVISIONED;
        }
        return HPM_AUDIO_STATUS_OK;
    }

    first_config = (r->lines == 0u);
    reenable = !r->enable && p->enable;
    old_lines = r->lines;
    r->enable = p->enable;
    r->lines = rev_quality_lines(p->quality);
    if (r->lines > r->lines_cap) {
        /*
         * Quality above the provisioned tier: clamp, never overrun. The
         * effective tier stays observable: r->quality holds what actually
         * runs, and the pipeline echoes it via get_params.
         */
        r->lines = r->lines_cap;
    }
    r->quality = rev_lines_quality(r->lines);
    if ((old_lines != 0u) && (old_lines != r->lines)) {
        topology_dirty = 1;
    }
    r->smooth_alpha = smooth_alpha_ms(35.0f, r->sample_rate);
    r->mix_target = clampf(p->mix, 0.0f, 1.0f);
    r->er_level_target = clampf(p->er_level, 0.0f, 1.5f);
    r->late_level_target = clampf(p->late_level, 0.0f, 1.5f);
    r->width_target = clampf(p->width, 0.0f, 1.8f);
    r->diffusion_gain_target = clampf(p->diffusion, 0.0f, 1.0f) * 0.72f;
    r->damping_alpha_target = rev_damping_alpha(p->damping, r->sample_rate);
    r->mod_depth_samples_target = (float)ms_to_samples(clampf(p->mod_depth_ms, 0.0f, 2.0f), r->sample_rate);
    r->mod_rate_hz_target = clampf(p->mod_rate_hz, 0.0f, 3.0f);

    r->predelay_samples = ms_to_samples(clampf(p->pre_delay_ms, 0.0f, 100.0f), r->sample_rate);
    if (r->predelay_samples >= r->predelay_cap) {
        r->predelay_samples = r->predelay_cap - 1u;
    }

    room_scale = 0.72f + 0.58f * clampf(p->room_size, 0.0f, 1.0f);
    /*
     * Calibration keeps the public rt60_ms parameter close to the measured
     * mid-band Schroeder RT60 after damping, wet filtering, and diffusion.
     */
    rt60_s = clampf(p->rt60_ms, 120.0f, 12000.0f) * 0.001f * 1.18f;
    max_mod = r->mod_depth_samples_target + 2.0f;

    for (i = 0; i < HPM_REV_MAX_LINES; ++i) {
        uint32_t base_len = ms_to_samples(hpm_rev_base_delay_ms[i] * room_scale, r->sample_rate);
        uint32_t len;
        float delay_s;
        if (base_len < 8u) {
            base_len = 8u;
        }
        /*
         * Topology change = active line lengths moved. Modulation depth
         * changes smoothed read timing, not the storage geometry, so
         * depth tweaks alone do not clear the tail.
         */
        if (!first_config && ((uint32_t)i < r->lines) && (r->delay_base_len[i] != base_len)) {
            topology_dirty = 1;
        }
        r->delay_base_len[i] = base_len;
        len = base_len + (uint32_t)max_mod;
        if ((uint32_t)i < r->lines_cap) {
            /*
             * Capacity is sized for the worst case, so this never engages
             * with a correctly provisioned buffer; it is the guard that
             * keeps a bad one from overrunning memory.
             */
            if (len > r->delay_cap[i]) {
                len = r->delay_cap[i];
            }
        }
        r->delay_len[i] = len;
        /*
         * The storage ring keeps chronological history across depth updates.
         * delay_len is the target acoustic delay, not the write wrap.
         */
        delay_s = (float)len / r->sample_rate;
        r->feedback_gain_target[i] = powf(10.0f, -3.0f * delay_s / rt60_s);
        if (r->feedback_gain_target[i] > 0.985f) {
            r->feedback_gain_target[i] = 0.985f;
        }
        if (first_config) {
            r->feedback_gain[i] = r->feedback_gain_target[i];
            r->mod_phase[i] = (float)i * 0.173f;
        }
        r->inject_sign[i] = inject_sign[i];
    }

    for (i = 0; i < HPM_REV_DIFFUSERS; ++i) {
        uint32_t d = ms_to_samples(hpm_rev_diff_ms[i] * room_scale, r->sample_rate);
        if (d < 1u) {
            d = 1u;
        }
        if (d > r->diffuser_cap[i]) {
            d = r->diffuser_cap[i];
        }
        if (!first_config && (r->diffuser_delay[i] != d)) {
            topology_dirty = 1;
        }
        r->diffuser_delay[i] = d;
        if (r->diffuser_pos[i] >= d) {
            r->diffuser_pos[i] %= d;
        }
    }

    for (i = 0; i < HPM_REV_ER_TAPS; ++i) {
        uint32_t d = r->predelay_samples + ms_to_samples(hpm_rev_er_ms[i] * room_scale, r->sample_rate);
        if (d >= r->predelay_cap) {
            d = r->predelay_cap - 1u;
        }
        r->er_delays[i] = d;
        if (i & 1) {
            r->er_gains_l[i] = er_gain[i] * 0.72f;
            r->er_gains_r[i] = er_gain[i];
        } else {
            r->er_gains_l[i] = er_gain[i];
            r->er_gains_r[i] = er_gain[i] * 0.72f;
        }
    }

    low_cut = clampf(p->low_cut_hz, 20.0f, r->sample_rate * 0.40f);
    high_cut = clampf(p->high_cut_hz, low_cut * 1.5f, r->sample_rate * 0.45f);
    r->wet_hpf_alpha_target = one_pole_alpha(low_cut, r->sample_rate);
    r->wet_lpf_alpha_target = one_pole_alpha(high_cut, r->sample_rate);

    loop_hpf_hz = HPM_REV_LOOP_HPF_HZ;
    if (loop_hpf_hz > r->sample_rate * 0.25f) {
        loop_hpf_hz = r->sample_rate * 0.25f;
    }
    r->loop_hpf_alpha = one_pole_alpha(loop_hpf_hz, r->sample_rate);

    /*
     * Energy buildup normalization, anchored to the default reference
     * configuration (factor 1.0 there, never above 1.0).
     */
    buildup = rev_config_buildup(r->feedback_gain_target, r->lines, r->damping_alpha_target, r->loop_hpf_alpha);
    norm_c = sqrtf(rev_reference_buildup(r->loop_hpf_alpha, r->sample_rate) / buildup);
    if (norm_c > 1.0f) {
        norm_c = 1.0f;
    }
    if (norm_c < 0.2f) {
        norm_c = 0.2f;
    }
    r->diffusion_in_scale_target = 1.0f / (1.0f + r->diffusion_gain_target);
    r->input_scale_target = 0.28f * (1.0f + r->diffusion_gain_target) * norm_c;

    if (first_config) {
        r->mix = r->mix_target;
        r->er_level = r->er_level_target;
        r->late_level = r->late_level_target;
        r->width = r->width_target;
        r->diffusion_gain = r->diffusion_gain_target;
        r->damping_alpha = r->damping_alpha_target;
        r->mod_depth_samples = r->mod_depth_samples_target;
        r->mod_rate_hz = r->mod_rate_hz_target;
        r->mod_activity = r->mod_rate_hz_target > 0.0f ? 1.0f : 0.0f;
        r->wet_hpf_alpha = r->wet_hpf_alpha_target;
        r->wet_lpf_alpha = r->wet_lpf_alpha_target;
        r->diffusion_in_scale = r->diffusion_in_scale_target;
        r->input_scale = r->input_scale_target;
    }

    /*
     * Delay topology moved (room size / quality / sample-rate): the stored
     * tail no longer matches the new geometry. Clear the recirculating
     * state instead of reading discontinuous history. The pre-delay buffer
     * holds plain dry input and stays valid.
     */
    if (first_config || topology_dirty) {
        r->mod_segment_left = 0u;
    }
    if (!first_config && !reenable && topology_dirty && (r->lines_cap > 0u)) {
        for (i = 0; i < (int)r->lines_cap; ++i) {
            memset(r->delay[i], 0, r->delay_cap[i] * sizeof(r->delay[i][0]));
        }
        for (i = 0; i < HPM_REV_MAX_LINES; ++i) {
            r->delay_pos[i] = 0u;
            r->damp_state[i] = 0.0f;
            r->feedback_gain[i] = r->feedback_gain_target[i];
        }
        for (i = 0; i < HPM_REV_DIFFUSERS; ++i) {
            memset(r->diffuser_buf[i], 0, r->diffuser_cap[i] * sizeof(r->diffuser_buf[i][0]));
            r->diffuser_pos[i] = 0u;
        }
        r->loop_hpf_state = 0.0f;
        r->side_hpf_state = 0.0f;
    }
    if (!first_config && reenable) {
        /* Bypass does not advance delay time: old input is no longer current. */
        rev_reset_signal_states(r);
    }
    return HPM_AUDIO_STATUS_OK;
}

static void rev_reset_signal_states(hpm_rev_t *r)
{
    int i;
    if (r == NULL) {
        return;
    }
    if (r->lines_cap == 0u) {
        return; /* unprovisioned instance: no buffers to clear */
    }
    memset(r->predelay_l, 0, r->predelay_cap * sizeof(r->predelay_l[0]));
    memset(r->predelay_r, 0, r->predelay_cap * sizeof(r->predelay_r[0]));
    for (i = 0; i < HPM_REV_DIFFUSERS; ++i) {
        memset(r->diffuser_buf[i], 0, r->diffuser_cap[i] * sizeof(r->diffuser_buf[i][0]));
        r->diffuser_pos[i] = 0u;
    }
    for (i = 0; i < (int)r->lines_cap; ++i) {
        memset(r->delay[i], 0, r->delay_cap[i] * sizeof(r->delay[i][0]));
    }
    r->predelay_pos = 0u;
    r->mod_segment_left = 0u;
    r->loop_hpf_state = 0.0f;
    r->side_hpf_state = 0.0f;
    for (i = 0; i < HPM_REV_MAX_LINES; ++i) {
        r->delay_pos[i] = 0u;
        r->damp_state[i] = 0.0f;
    }
    for (i = 0; i < HPM_MAX_CHANNELS; ++i) {
        r->wet_lpf_float_state[i] = 0.0f;
        r->wet_hpf_float_state[i] = 0.0f;
    }
}

void hpm_rev_reset(hpm_rev_t *r)
{
    if (r == NULL || r->lines_cap == 0u) {
        return;
    }
    rev_reset_signal_states(r);
    r->clip_count_fdn = 0u;
    r->clip_count_diffuser = 0u;
}

static float wet_filter_tick(hpm_rev_t *r, uint16_t ch, float x)
{
    float hp;
    r->wet_hpf_float_state[ch] += r->wet_hpf_alpha * (x - r->wet_hpf_float_state[ch]);
    hp = x - r->wet_hpf_float_state[ch];
    r->wet_lpf_float_state[ch] += r->wet_lpf_alpha * (hp - r->wet_lpf_float_state[ch]);
    return r->wet_lpf_float_state[ch];
}

static float read_delay_mod_sine(const hpm_rev_t *r, uint16_t line, float mod_sine)
{
    uint32_t capacity = r->delay_cap[line];
    uint32_t wp = r->delay_pos[line];
    float depth = r->mod_depth_samples;
    if (depth <= 0.0f) {
        uint32_t age = r->delay_base_len[line] + 2u;
        uint32_t index = wp >= age ? wp - age : capacity + wp - age;
        return r->delay[line][index];
    }
    float extra = depth;
    /*
     * Rate controls phase speed; its zero crossing must not switch the
     * entire offset on in one sample. Activation has its own smoothing.
     */
    if (r->mod_activity == 1.0f) {
        /* Preserve the reviewed steady-state arithmetic and rounding. */
        extra = clampf(depth - 0.5f * depth * (1.0f + mod_sine), 0.0f, depth);
    } else if (r->mod_activity > 0.0f) {
        extra = clampf(depth - 0.5f * depth * (1.0f + mod_sine) * r->mod_activity, 0.0f, depth);
    }
    /*
     * Keep the fractional term independent of the absolute ring position.
     * Current (smoothed) depth controls both the guard and modulation offset.
     * The old target-dependent wrap changed history before smoothing ran.
     */
    uint32_t whole = (uint32_t)extra;
    float fraction = extra - (float)whole;
    uint32_t age = r->delay_base_len[line] + 2u + whole;
    uint32_t idx0 = wp >= age ? wp - age : capacity + wp - age;
    uint32_t idx1 = idx0 ? idx0 - 1u : capacity - 1u;
    float a = r->delay[line][idx0];
    float b = r->delay[line][idx1];
    return a + (b - a) * fraction;
}

static float diffuser_tick(hpm_rev_t *r, float x)
{
    int i;
    for (i = 0; i < HPM_REV_DIFFUSERS; ++i) {
        uint32_t d = r->diffuser_delay[i];
        uint32_t pos = r->diffuser_pos[i];
        float delayed = rev_load_internal(r->diffuser_buf[i][pos]);
        float y = delayed - r->diffusion_gain * x;
        float store = x + r->diffusion_gain * y;
        float st = clampf(store, -1.2f, 1.2f);
        if (st != store) {
            ++r->clip_count_diffuser;
        }
        r->diffuser_buf[i][pos] = rev_store_internal(st);
        ++pos;
        if (pos >= d) {
            pos = 0u;
        }
        r->diffuser_pos[i] = pos;
        x = y;
    }
    return x;
}

static void predelay_write(hpm_rev_t *r, float l, float rr)
{
    r->predelay_l[r->predelay_pos] = hpm_f2s(l);
    r->predelay_r[r->predelay_pos] = hpm_f2s(rr);
    ++r->predelay_pos;
    if (r->predelay_pos >= r->predelay_cap) {
        r->predelay_pos = 0u;
    }
}

static uint32_t predelay_read_index(const hpm_rev_t *r, uint32_t delay)
{
    /*
     * predelay_pos points to the next write slot. All delays, including
     * zero, must be relative to the sample just written.
     */
    uint32_t pos = r->predelay_pos == 0u ? r->predelay_cap - 1u : r->predelay_pos - 1u;
    if (delay >= r->predelay_cap) {
        delay = r->predelay_cap - 1u;
    }
    if (pos >= delay) {
        return pos - delay;
    }
    return r->predelay_cap + pos - delay;
}

static void early_reflections(const hpm_rev_t *r, float *el, float *er)
{
    int t;
    *el = 0.0f;
    *er = 0.0f;
    for (t = 0; t < HPM_REV_ER_TAPS; ++t) {
        uint32_t idx = predelay_read_index(r, r->er_delays[t]);
        float l = hpm_s2f(r->predelay_l[idx]);
        float rr = hpm_s2f(r->predelay_r[idx]);
        if (t & 1) {
            *el += rr * r->er_gains_l[t];
            *er += l * r->er_gains_r[t];
        } else {
            *el += l * r->er_gains_l[t];
            *er += rr * r->er_gains_r[t];
        }
    }
}

static void wet_width(float *l, float *r, float width)
{
    float mid = 0.5f * (*l + *r);
    float side = 0.5f * (*l - *r) * width;
    *l = mid + side;
    *r = mid - side;
}

static void smooth_runtime_params(hpm_rev_t *r)
{
    uint16_t i;
    float a = r->smooth_alpha;
    r->mix = smooth_to(r->mix, r->mix_target, a);
    r->er_level = smooth_to(r->er_level, r->er_level_target, a);
    r->late_level = smooth_to(r->late_level, r->late_level_target, a);
    r->width = smooth_to(r->width, r->width_target, a);
    r->diffusion_gain = smooth_to(r->diffusion_gain, r->diffusion_gain_target, a);
    r->damping_alpha = smooth_to(r->damping_alpha, r->damping_alpha_target, a);
    r->mod_depth_samples = smooth_to(r->mod_depth_samples, r->mod_depth_samples_target, a);
    r->mod_rate_hz = smooth_to(r->mod_rate_hz, r->mod_rate_hz_target, a);
    float activity_target = r->mod_rate_hz_target > 0.0f ? 1.0f : 0.0f;
    if (r->mod_activity != activity_target) {
        r->mod_activity = smooth_to(r->mod_activity, activity_target, a);
    }
    r->wet_hpf_alpha = smooth_to(r->wet_hpf_alpha, r->wet_hpf_alpha_target, a);
    r->wet_lpf_alpha = smooth_to(r->wet_lpf_alpha, r->wet_lpf_alpha_target, a);
    r->diffusion_in_scale = smooth_to(r->diffusion_in_scale, r->diffusion_in_scale_target, a);
    r->input_scale = smooth_to(r->input_scale, r->input_scale_target, a);
    for (i = 0; i < r->lines; ++i) {
        r->feedback_gain[i] = smooth_to(r->feedback_gain[i], r->feedback_gain_target[i], a);
    }
}

void hpm_rev_process(hpm_rev_t *r, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n)
{
    uint32_t i;
    uint16_t line;
    float norm;
    const float *right_sign;
    static const float out_l_sign[HPM_REV_MAX_LINES] = { 1.0f, 1.0f, -1.0f, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f };
    static const float out_r_sign[HPM_REV_MAX_LINES] = { 1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, -1.0f, -1.0f, 1.0f, -1.0f, 1.0f };

    if ((r == NULL) || !r->enable || (ch_bufs == NULL) || (channels == 0u) || (r->lines == 0u)) {
        return;
    }

    norm = 1.0f / sqrtf((float)r->lines);
    /*
     * In LITE, the old permuted right readout aligned with the injection
     * vector while the left was orthogonal. Select two zero-sum orthogonal
     * directions so direct injected energy does not favor one output.
     */
    right_sign = r->lines == 4u ? out_l_sign : out_r_sign;

    for (i = 0; i < n; ++i) {
        float dry_l = hpm_s2f(ch_bufs[0][i]);
        float dry_r = (channels > 1u) ? hpm_s2f(ch_bufs[1][i]) : dry_l;
        float pd_l;
        float pd_r;
        float input;
        float side;
        float diffused;
        float reads[HPM_REV_MAX_LINES];
        float fb_sum = 0.0f;
        float late_l = 0.0f;
        float late_r = 0.0f;
        float er_l;
        float er_r;
        float wet_l;
        float wet_r;
        float out_l;
        float out_r;
        float mod_inc;

        smooth_runtime_params(r);
        if (r->mod_segment_left == 0U) {
            uint32_t segment_frames = HPM_REV_MOD_SEGMENT_FRAMES;
            float base_inc = r->mod_rate_hz * r->inv_sample_rate;
            for (line = 0; line < r->lines; ++line) {
                float phase = r->mod_phase[line];
                float phase_end = phase + base_inc * (1.0f + 0.071f * (float)line) * (float)segment_frames;
                float sine_start = sinf(2.0f * HPM_PI * phase);
                float sine_end;
                while (phase_end >= 1.0f) {
                    phase_end -= 1.0f;
                }
                sine_end = sinf(2.0f * HPM_PI * phase_end);
                r->mod_sine[line] = sine_start;
                r->mod_sine_step[line] = (sine_end - sine_start) / (float)segment_frames;
            }
            r->mod_segment_left = segment_frames;
        }
        mod_inc = r->mod_rate_hz * r->inv_sample_rate;
        predelay_write(r, dry_l, dry_r);

        {
            uint32_t idx = predelay_read_index(r, r->predelay_samples);
            pd_l = hpm_s2f(r->predelay_l[idx]);
            pd_r = hpm_s2f(r->predelay_r[idx]);
        }
        input = 0.5f * (pd_l + pd_r);
        /*
         * Fixed loop-input HPF: sustained LF otherwise builds up in the
         * feedback lines until the internal bound engages.
         */
        r->loop_hpf_state += r->loop_hpf_alpha * (input - r->loop_hpf_state);
        input -= r->loop_hpf_state;
        diffused = diffuser_tick(r, input * r->diffusion_in_scale) * r->input_scale;
        /*
         * The side vector is orthogonal to the zero-sum mid
         * injection at every quality tier. Equal vector norms preserve
         * total injection energy without cancelling antiphase input.
         * Keep the reviewed mid diffusion path unchanged.
         */
        side = 0.5f * (pd_l - pd_r);
        r->side_hpf_state += r->loop_hpf_alpha * (side - r->side_hpf_state);
        side = (side - r->side_hpf_state) * r->diffusion_in_scale * r->input_scale;

        for (line = 0; line < r->lines; ++line) {
            float rd = read_delay_mod_sine(r, line, r->mod_sine[line]);
            r->damp_state[line] += r->damping_alpha * (rd - r->damp_state[line]);
            if (fabsf(r->damp_state[line]) < rev_tail_floor()) {
                r->damp_state[line] = 0.0f;
            }
            reads[line] = r->damp_state[line];
            fb_sum += reads[line];
        }
        fb_sum *= 2.0f / (float)r->lines;

        for (line = 0; line < r->lines; ++line) {
            float householder = fb_sum - reads[line];
            float write = diffused * r->inject_sign[line] + householder * r->feedback_gain[line];
            /*
             * A zero-sum LITE side direction avoids exciting the uniform
             * Householder mode; equal norm and mid orthogonality remain.
             */
            if (r->lines == 4u) {
                static const float side_sign[4] = { 1.41421356237f, 0.0f, -1.41421356237f, 0.0f };
                write += side * side_sign[line];
            } else {
                write += side;
            }
            float wc;
            uint32_t pos = r->delay_pos[line];
            if (fabsf(write) < rev_tail_floor()) {
                write = 0.0f;
            }
            wc = clampf(write, -16.0f, 16.0f);
            if (wc != write) {
                ++r->clip_count_fdn;
            }
            r->delay[line][pos] = wc;
            ++pos;
            if (pos >= r->delay_cap[line]) {
                pos = 0u;
            }
            r->delay_pos[line] = pos;
            if (mod_inc > 0.0f) {
                r->mod_phase[line] += mod_inc * (1.0f + 0.071f * (float)line);
                if (r->mod_phase[line] >= 1.0f) {
                    r->mod_phase[line] -= 1.0f;
                }
            }
        }

        for (line = 0; line < r->lines; ++line) {
            r->mod_sine[line] += r->mod_sine_step[line];
        }
        --r->mod_segment_left;
        early_reflections(r, &er_l, &er_r);

        for (line = 0; line < r->lines; ++line) {
            uint16_t rline = (uint16_t)(((uint32_t)line * 5u + 3u) % (uint32_t)r->lines);
            float vl = reads[line] * norm;
            float vr = reads[rline] * norm;
            late_l += vl * out_l_sign[line];
            late_r += vr * right_sign[line];
        }

        wet_l = r->er_level * 0.26f * er_l + r->late_level * 0.90f * late_l;
        wet_r = r->er_level * 0.26f * er_r + r->late_level * 0.90f * late_r;
        wet_width(&wet_l, &wet_r, r->width);

        wet_l = wet_filter_tick(r, 0u, wet_l);
        wet_r = wet_filter_tick(r, 1u, wet_r);

        out_l = (1.0f - r->mix) * dry_l + r->mix * wet_l;
        out_r = (1.0f - r->mix) * dry_r + r->mix * wet_r;
        /*
         * No hard clamp: gain staging keeps normal material in range, and
         * rare peaks must reach the downstream LIMR/LIMP unclipped on f32
         * (a limiter cannot undo a clip). Fixed-point backends saturate in
         * hpm_f2s by storage format.
         */
        ch_bufs[0][i] = hpm_f2s(out_l);
        if (channels > 1u) {
            ch_bufs[1][i] = hpm_f2s(out_r);
        }
    }
}
