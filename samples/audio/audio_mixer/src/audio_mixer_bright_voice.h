/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef AUDIO_MIXER_BRIGHT_VOICE_H
#define AUDIO_MIXER_BRIGHT_VOICE_H

#include "hpm_audio_pipeline.h"

/* G: Bring consonants forward while controlling sibilance. */
static const hpm_eqnb_params_t mixer_bright_voice = {
    .enable = 1, /* Apply the voice EQ. */
    .nbands = 3, /* Number of active peaking filters below. */
    .bands = { /* Each band sets centre frequency in Hz, gain in dB and bandwidth (Q). */
        /* Reduce chest resonance. */
        { .freq_hz = 250.0f, .gain_db = -5.5f, .q = 0.8f },
        /* Boost the articulation band. */
        { .freq_hz = 3200.0f, .gain_db = 6.5f, .q = 0.85f },
        /* Soften sharp S sounds above the presence boost. */
        { .freq_hz = 7000.0f, .gain_db = -2.5f, .q = 1.25f },
    },
    .hpf_enable = 1, /* Filter low-frequency rumble. */
    .hpf_hz = 125.0f, /* High-pass cutoff in Hz. */
    .lpf_enable = 1, /* Roll off the upper treble. */
    .lpf_hz = 11500.0f, /* Low-pass cutoff in Hz. */
};

#endif /* AUDIO_MIXER_BRIGHT_VOICE_H */
