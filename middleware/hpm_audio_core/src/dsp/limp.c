/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "limp_internal.h"
#include "limp.h"
#include "dsp_internal.h"

#include "kernel/envelope.h"
#include "kernel/gain.h"

#include <math.h>
#include <string.h>

#define HPM_LIMP_MIN_THRESHOLD_DB (-24.0f)
#define HPM_LIMP_MAX_THRESHOLD_DB 0.0f
#define HPM_LIMP_MAX_ATTACK_MS    1000.0f
#define HPM_LIMP_MAX_RELEASE_MS   5000.0f

static void limp_gain_queue_reset(hpm_limp_t *l)
{
    l->gqueue_head = 0U;
    l->gqueue_tail = 0U;
    l->gqueue_count = 0U;
    l->gqueue_sequence = 0U;
}

static float limp_gain_window_min(hpm_limp_t *l, float gain_target)
{
    const uint32_t capacity = HPM_LIMP_GAIN_QUEUE_CAPACITY;
    const uint32_t sequence = l->gqueue_sequence;
    uint32_t back;

    while ((l->gqueue_count > 0U) && ((sequence - l->gqueue_index[l->gqueue_head]) > (uint32_t)l->look)) {
        ++l->gqueue_head;
        if (l->gqueue_head == capacity) {
            l->gqueue_head = 0U;
        }
        --l->gqueue_count;
    }

    while (l->gqueue_count > 0U) {
        back = (l->gqueue_tail == 0U) ? capacity - 1U : l->gqueue_tail - 1U;
        if (l->gqueue[back] < gain_target) {
            break;
        }
        l->gqueue_tail = back;
        --l->gqueue_count;
    }

    l->gqueue[l->gqueue_tail] = gain_target;
    l->gqueue_index[l->gqueue_tail] = sequence;
    ++l->gqueue_tail;
    if (l->gqueue_tail == capacity) {
        l->gqueue_tail = 0U;
    }
    ++l->gqueue_count;
    l->gqueue_sequence = sequence + 1U;

    return l->gqueue[l->gqueue_head];
}

void hpm_limp_params_default(hpm_limp_params_t *p)
{
    p->enable = 1;
    p->threshold_db = -1.0f;
    p->attack_ms = 1.0f;
    p->release_ms = 100.0f;
    p->hold_ms = 0.0f;

    p->lookahead_ms = 1.0f;
    p->true_peak = 0;
    p->alr = 0;
}

static hpm_audio_status_t limp_validate(const hpm_limp_params_t *p, float sample_rate)
{
    float max_lookahead_ms;
    if ((p == NULL) || !isfinite(sample_rate) || (sample_rate <= 0.0f)) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    max_lookahead_ms = 1000.0f * (float)HPM_LIMP_LOOKAHEAD_MAX / sample_rate;
    if (((p->enable != 0) && (p->enable != 1)) || !dsp_in_range(p->threshold_db, HPM_LIMP_MIN_THRESHOLD_DB, HPM_LIMP_MAX_THRESHOLD_DB) ||
        !dsp_in_range(p->attack_ms, 0.0f, HPM_LIMP_MAX_ATTACK_MS) || !dsp_in_range(p->release_ms, 0.0f, HPM_LIMP_MAX_RELEASE_MS) ||
        !dsp_in_range(p->hold_ms, 0.0f, 1000.0f) || (p->hold_ms > 0.0f && p->lookahead_ms <= 0.0f) ||
        ((double)p->hold_ms * sample_rate / 1000.0 > UINT32_MAX - 0.5) || !dsp_in_range(p->lookahead_ms, 0.0f, max_lookahead_ms) ||
        ((p->true_peak != 0) && (p->true_peak != 1)) || ((p->alr != 0) && (p->alr != 1))) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    return HPM_AUDIO_STATUS_OK;
}

static void limp_apply(hpm_limp_t *l, const hpm_limp_params_t *p)
{
    int look;
    int true_peak_changed = (l->look >= 0) && (l->true_peak != p->true_peak);
    l->enable = p->enable;
    l->threshold_lin = hpm_db_to_linear(p->threshold_db);
    l->att_coef = hpm_one_pole_coef(p->attack_ms, l->sample_rate);
    l->rel_coef = hpm_one_pole_coef(p->release_ms, l->sample_rate);
    l->true_peak = p->true_peak;
    l->alr = p->alr;
    l->hold_samples = (uint32_t)((double)p->hold_ms * l->sample_rate / 1000.0 + 0.5);
    if (l->look < 0 || l->hold_remaining > l->hold_samples) {
        l->hold_remaining = l->hold_samples;
    }

    look = (int)(p->lookahead_ms * l->sample_rate / 1000.0f + 0.5f);
    /* Validation guarantees the rounded length fits the static ring. */
    if ((look != l->look) || true_peak_changed) {
        /* A timing or detector-mode change invalidates buffered history. */
        l->hold_remaining = 0;
        memset(l->dline, 0, sizeof(l->dline));
        limp_gain_queue_reset(l);
        l->widx = 0;
        memset(l->tp_hist, 0, sizeof(l->tp_hist));
    }
    l->look = look;
    l->atk_step = (look > 0) ? (1.0f / (float)look) : 0.0f;
}

hpm_audio_status_t hpm_limp_init(hpm_limp_t *l, const hpm_limp_params_t *p, float sample_rate)
{
    hpm_audio_status_t st;

    if (l == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    st = limp_validate(p, sample_rate);
    l->sample_rate = (isfinite(sample_rate) && (sample_rate > 0.0f)) ? sample_rate : 48000.0f;
    l->look = -1; /* force ring clear on first apply */
    if (st != HPM_AUDIO_STATUS_OK) {
        hpm_limp_params_t safe;
        hpm_limp_params_default(&safe);
        safe.enable = 0;
        safe.lookahead_ms = 0.0f;
        limp_apply(l, &safe);
        hpm_limp_reset(l);
        return st;
    }
    limp_apply(l, p);
    hpm_limp_reset(l);
    return HPM_AUDIO_STATUS_OK;
}

static void limp_reset_signal_history(hpm_limp_t *l);

hpm_audio_status_t hpm_limp_set_params(hpm_limp_t *l, const hpm_limp_params_t *p)
{
    hpm_audio_status_t st;
    if (l == NULL) {
        return HPM_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    st = limp_validate(p, l->sample_rate);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    {
        int reenable = !l->enable && p->enable;
        limp_apply(l, p);
        if (reenable) {
            limp_reset_signal_history(l);
        }
    }
    return HPM_AUDIO_STATUS_OK;
}

static void limp_reset_signal_history(hpm_limp_t *l)
{
    l->gain = 1.0f;
    l->env = 0.0f;
    l->widx = 0;
    memset(l->dline, 0, sizeof(l->dline));
    memset(l->tp_hist, 0, sizeof(l->tp_hist));
    limp_gain_queue_reset(l);
    l->hold_remaining = 0;
}

void hpm_limp_reset(hpm_limp_t *l)
{
    limp_reset_signal_history(l);
    l->clip_count = 0u;
}

uint32_t hpm_limp_latency(const hpm_limp_t *l)
{
    return (l->look > 0) ? (uint32_t)l->look : 0u;
}

uint32_t hpm_limp_clip_count(const hpm_limp_t *l)
{
    return l->clip_count;
}

/*
 * Inter-sample (true) peak estimate for the segment between p1 and p2 using a
 * Catmull-Rom cubic through p0..p3; returns the max magnitude at 1/4-sample
 * sub-positions.
 */
static float isp_seg(float p0, float p1, float p2, float p3)
{
    static const float us[3] = { 0.25f, 0.5f, 0.75f };
    float m = 0.0f;
    int k;
    for (k = 0; k < 3; ++k) {
        float u = us[k];
        float q = 0.5f * ((2.0f * p1) + (-p0 + p2) * u + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * u * u + (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * u * u * u);
        float a = q < 0.0f ? -q : q;
        if (a > m) {
            m = a;
        }
    }
    return m;
}

/*
 * Specialize the two input sources at their callers: a per-sample nullable
 * input branch measurably penalizes the ordinary PCM path.
 *
 * Zero-latency feed-forward peak limiter. The envelope may not react fully to
 * the first hot sample, so a final sample-domain clamp enforces the public
 * ceiling contract and makes those fallback events observable.
 */
HPM_AUDIO_SAMPLE_INLINE void limp_process_feed_forward(hpm_limp_t *l, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n, float pre_gain,
                                                       const float *const *input)
{
    uint32_t i;
    uint16_t c;
    for (i = 0; i < n; ++i) {
        float peak = 0.0f;
        float target;
        for (c = 0; c < channels; ++c) {
            float a = (input ? input[c][i] : hpm_s2f(ch_bufs[c][i])) * pre_gain;
            a = a < 0.0f ? -a : a;
            if (a > peak) {
                peak = a;
            }
        }
        l->env = hpm_env_peak_step(l->env, peak, l->att_coef, l->rel_coef);
        target = (l->env > l->threshold_lin && l->env > 1e-9f) ? (l->threshold_lin / l->env) : 1.0f;
        l->gain = target;
        for (c = 0; c < channels; ++c) {
            float o = (input ? input[c][i] : hpm_s2f(ch_bufs[c][i])) * pre_gain * l->gain;
            if (o > l->threshold_lin) {
                o = l->threshold_lin;
                ++l->clip_count;
            } else if (o < -l->threshold_lin) {
                o = -l->threshold_lin;
                ++l->clip_count;
            }
            ch_bufs[c][i] = hpm_f2s(o);
        }
    }
}

/* Anticipatory look-ahead true-peak brickwall (latency = look samples). */
HPM_AUDIO_SAMPLE_INLINE void limp_process_lookahead(hpm_limp_t *l, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n, float pre_gain,
                                                    const float *const *input)
{
    const int look = l->look;
    const float thr = l->threshold_lin;
    uint32_t i;
    uint16_t c;

    for (i = 0; i < n; ++i) {
        float tp = 0.0f;
        float gt, mwin;

        /* Detect (true) peak of the incoming (future) sample. */
        for (c = 0; c < channels; ++c) {
            float cur = (input ? input[c][i] : hpm_s2f(ch_bufs[c][i])) * pre_gain;
            float acur = cur < 0.0f ? -cur : cur;
            if (acur > tp) {
                tp = acur;
            }
            if (l->true_peak) {
                float h0 = l->tp_hist[c][0];
                float h1 = l->tp_hist[c][1];
                float h2 = l->tp_hist[c][2];
                float isp = isp_seg(h0, h1, h2, cur);
                if (isp > tp) {
                    tp = isp;
                }
                l->tp_hist[c][0] = h1;
                l->tp_hist[c][1] = h2;
                l->tp_hist[c][2] = cur;
            }
        }

        gt = (tp > thr && tp > 1e-9f) ? (thr / tp) : 1.0f;

        /*
         * The queue contains the current target and the previous `look`
         * targets. This is exactly the same look+1 sample window as the
         * former full gain-ring scan, with amortized O(1) work.
         */
        mwin = limp_gain_window_min(l, gt);

        /*
         * Smooth the applied gain: linear attack (settles within look), and a
         * one-pole release (optionally doubled for auto level release).
         */
        if (mwin <= l->gain) {
            l->hold_remaining = l->hold_samples;
            l->gain -= l->atk_step;
            if (l->gain < mwin) {
                l->gain = mwin;
            }
        } else if (l->hold_samples > 0U && mwin < 1.0f && mwin <= l->gain * 1.001f) {
            /*
             * Nearby sampled peaks need not be bit-identical. A 0.1%
             * deadband avoids periodic release on fractional-bin tones;
             * it can retain at most 0.0087 dB extra gain reduction.
             */
            l->hold_remaining = l->hold_samples;
        } else if (l->hold_remaining > 0U) {
            --l->hold_remaining;
        } else {
            l->gain = l->rel_coef * (l->gain - mwin) + mwin;
            if (l->alr) {
                l->gain = l->rel_coef * (l->gain - mwin) + mwin;
            }
        }

        /*
         * Emit the delayed sample with the anticipatory gain plus a
         * sample-domain safety clamp guaranteeing the brickwall ceiling.
         */
        for (c = 0; c < channels; ++c) {
            float saved = input ? input[c][i] : hpm_s2f(ch_bufs[c][i]);
            float d = l->dline[c][l->widx];
            float o = d * pre_gain * l->gain;
            if (o > thr) {
                o = thr;
                ++l->clip_count;
            } else if (o < -thr) {
                o = -thr;
                ++l->clip_count;
            }
            ch_bufs[c][i] = hpm_f2s(o);
            l->dline[c][l->widx] = saved;
        }

        l->widx = (l->widx + 1) % look;
    }
}

void hpm_limp_process(hpm_limp_t *l, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n)
{
    hpm_limp_process_with_pre_gain(l, ch_bufs, channels, n, 1.0f);
}

void hpm_limp_process_with_pre_gain(hpm_limp_t *l, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n, float pre_gain)
{
    if ((l == NULL) || !l->enable || (channels == 0u) || (n == 0u) || !isfinite(pre_gain) || (pre_gain <= 0.0f)) {
        return;
    }
    if (channels > HPM_MAX_CHANNELS) {
        channels = HPM_MAX_CHANNELS;
    }
    if (l->look > 0) {
        limp_process_lookahead(l, ch_bufs, channels, n, pre_gain, NULL);
    } else {
        limp_process_feed_forward(l, ch_bufs, channels, n, pre_gain, NULL);
    }
}

void hpm_limp_process_float_input(hpm_limp_t *l, hpm_sample_t *const *output, const float *const *input, uint16_t channels, uint32_t n, float pre_gain)
{
    if (!l || !l->enable || !output || !input || !channels || !n || !isfinite(pre_gain) || pre_gain <= 0.0f) {
        return;
    }
    if (channels > HPM_MAX_CHANNELS) {
        channels = HPM_MAX_CHANNELS;
    }
    if (l->look > 0) {
        limp_process_lookahead(l, output, channels, n, pre_gain, input);
    } else {
        limp_process_feed_forward(l, output, channels, n, pre_gain, input);
    }
}
