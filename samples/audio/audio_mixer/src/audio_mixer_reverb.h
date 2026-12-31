/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef AUDIO_MIXER_REVERB_H
#define AUDIO_MIXER_REVERB_H

#include "hpm_audio_pipeline.h"

/* D: Add early reflections and a decaying stereo tail using the CS delay buffers. */
static const hpm_cs_params_t mixer_reverb = {
    .enable = 1, /* Set to 1 to apply stereo widening, or 0 to bypass the group. */
    .output_protect = 0, /* Set to 1 to apply soft clipping when recombining the mid and side signals. */
    .output = HPM_CS_OUT_HEADPHONE, /* SPEAKER selects speaker playback. HEADPHONE also applies left/right crossfeed. */
    .mode = HPM_CS_MODE_DEFAULT, /* DEFAULT uses effect_level. MANUAL uses the five side and mid filter settings below. */
    .effect_level = 0.7f, /* Widening strength in DEFAULT mode (0 to 1). Higher values boost the side signal more. */
    .side_gain_db = 10.0f, /* Side-band gain in MANUAL mode (0 to 15 dB). */
    .side_hpf_hz = 600.0f, /* Lower edge of the boosted side band in Hz in MANUAL mode. */
    .side_lpf_hz = 8000.0f, /* Upper edge of the boosted side band in Hz in MANUAL mode. Set above side_hpf_hz. */
    .mid_gain_db = 0.0f, /* Mid-channel high-shelf gain in MANUAL mode (-10 to +10 dB). */
    .mid_corner_hz = 2000.0f, /* Corner frequency of the mid-channel high shelf in Hz in MANUAL mode. */
    .decorrelate = 0, /* Set to 1 to decorrelate the side signal with an all-pass filter. */
    .decorr_depth = 0.6f, /* Amount of decorrelated side signal to mix in (0 to 1) when decorrelate is enabled. */
    .transient_protect = 1, /* Set to 1 to reduce decorrelation on transients and preserve their attack. */
    .reverb_enable = 1, /* Set to 1 to enable the widener's built-in reverb. The rev group controls a separate room reverb. */
    .reverb_level = 0.75f, /* Wet mix of the widener's built-in reverb (0 to 1). */
    .reverb_decay = 0.85f, /* Reverb feedback (0 to 1). Zero disables feedback. Higher values lengthen the tail. */
    .reverb_predelay_ms = 15.0f, /* Delay in ms before the widener's first reflection (0 to 15). */
};

#endif /* AUDIO_MIXER_REVERB_H */
