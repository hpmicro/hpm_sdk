/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef AUDIO_MIXER_WARM_VOICE_H
#define AUDIO_MIXER_WARM_VOICE_H

#include "hpm_audio_pipeline.h"

/* F: Give the voice more body and soften its upper midrange. */
static const hpm_eqnb_params_t mixer_warm_voice = {
    .enable = 1, /* Apply the voice EQ. */
    .nbands = 3, /* Number of active peaking filters below. */
    .bands = { /* Each band sets centre frequency in Hz, gain in dB and bandwidth (Q). */
        /* Boost the low-mid body of the voice. */
        { .freq_hz = 220.0f, .gain_db = 6.5f, .q = 0.85f },
        /* Reduce the boxy resonance above the body boost. */
        { .freq_hz = 480.0f, .gain_db = -2.5f, .q = 1.2f },
        /* Soften consonant edges. */
        { .freq_hz = 3200.0f, .gain_db = -4.5f, .q = 0.85f },
    },
    .hpf_enable = 1, /* Filter low-frequency rumble. */
    .hpf_hz = 65.0f, /* High-pass cutoff in Hz. */
    .lpf_enable = 1, /* Roll off the upper treble. */
    .lpf_hz = 10500.0f, /* Low-pass cutoff in Hz. */
};

#endif /* AUDIO_MIXER_WARM_VOICE_H */
