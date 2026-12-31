/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_DSP_LIMP_H
#define HPM_AUDIO_DSP_LIMP_H

/*
 * Channel-linked peak limiter. A positive lookahead_ms delays the audio and anticipates peaks
 * within the delay window. Zero selects feed-forward processing with no delay. The true_peak
 * option uses 4x cubic interpolation in the look-ahead detector. Both modes clamp output
 * samples to the ceiling and count clamp events.
 */

#include "dsp_common.h"
#include "hpm_audio_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Delay capacity in samples: 5.33 ms at 48 kHz or 2.67 ms at 96 kHz. */
#define HPM_LIMP_LOOKAHEAD_MAX       256
#define HPM_LIMP_GAIN_QUEUE_CAPACITY (HPM_LIMP_LOOKAHEAD_MAX + 1)

typedef struct hpm_limp_params {
    int enable;
    float threshold_db; /* sample ceiling; approximate dBTP with LA+true_peak */
    float attack_ms;    /* zero-latency envelope attack; LA uses its window */
    float release_ms;
    float hold_ms;      /* LA only: hold gain reduction before release, 0..1000 ms */
    float lookahead_ms; /* 0 = feed-forward; > 0 = anticipatory */
    int true_peak;      /* LA path: 1 = approximate 4x inter-sample detection */
    int alr;            /* LA path: 1 = faster two-stage gain recovery */
} hpm_limp_params_t;

typedef struct hpm_limp {
    int enable;
    float threshold_lin;
    float env;      /* peak-follower envelope (feed-forward path) */
    float gain;     /* current smoothed gain (linear, <= 1) */
    float att_coef; /* envelope attack smoothing (feed-forward path) */
    float rel_coef; /* envelope release smoothing */
    float sample_rate;
    uint32_t hold_samples;
    uint32_t hold_remaining;

    /* look-ahead state (used when look > 0) */
    int look;       /* look-ahead length in samples (0 = feed-forward) */
    int true_peak;  /* inter-sample peak detection flag */
    int alr;        /* auto level release flag */
    int widx;       /* ring write index */
    float atk_step; /* per-sample linear attack step (1/look) */
    /* Same float domain as peak/gain arithmetic; preserves wide LM input. */
    float dline[HPM_MAX_CHANNELS][HPM_LIMP_LOOKAHEAD_MAX];
    float gqueue[HPM_LIMP_GAIN_QUEUE_CAPACITY];
    uint32_t gqueue_index[HPM_LIMP_GAIN_QUEUE_CAPACITY];
    uint32_t gqueue_head;
    uint32_t gqueue_tail;
    uint32_t gqueue_count;
    uint32_t gqueue_sequence;
    float tp_hist[HPM_MAX_CHANNELS][4]; /* recent samples for ISP estimate */
    uint32_t clip_count;
} hpm_limp_t;

void hpm_limp_params_default(hpm_limp_params_t *p);

hpm_audio_status_t hpm_limp_init(hpm_limp_t *l, const hpm_limp_params_t *p, float sample_rate);
/*
 * Reenabling clears audio/detector/hold history but retains clip_count.
 * Explicit reset also clears clip_count. Identical updates preserve history.
 */
hpm_audio_status_t hpm_limp_set_params(hpm_limp_t *l, const hpm_limp_params_t *p);
void hpm_limp_reset(hpm_limp_t *l);

void hpm_limp_process(hpm_limp_t *l, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n);

/*
 * Apply a positive pre-gain inside the limiter without first writing an
 * out-of-range intermediate sample. Used by LM so Q31 match the float
 * topology instead of hard-clipping before the limiter.
 */
void hpm_limp_process_with_pre_gain(hpm_limp_t *l, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n, float pre_gain);

/* Current limiter latency in samples (0 for the feed-forward path). */
uint32_t hpm_limp_latency(const hpm_limp_t *l);
uint32_t hpm_limp_clip_count(const hpm_limp_t *l);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_DSP_LIMP_H */
