/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef AUDIO_MIXER_BASS_H
#define AUDIO_MIXER_BASS_H

#include "hpm_audio_pipeline.h"

/* B: Boost the low end of music with a 180 Hz shelf. */
static const hpm_dbe_params_t mixer_bass = {
    .enable = 1, /* Set to 1 to boost bass, or 0 to bypass. */
    .mode = HPM_DBE_MODE_LOW_SHELF, /* DYNAMIC_BPF boosts a selected band. LOW_SHELF boosts frequencies below the shelf corner. */
    .effect_db = 12.0f, /* Requested bass boost in dB (0 to 24). */
    .centre_hz = 180.0f, /* Band-pass centre or low-shelf corner in Hz, depending on mode. */
    .bpf_q = 1.0f, /* Band-pass Q (0.1 to 20). Higher values narrow the boosted band. */
    .hpf_enable = 0, /* Set to 1 to remove very low frequencies with the protection high-pass filter, or 0 to disable it. */
    .hpf_hz = 55.0f, /* Protection high-pass cutoff in Hz when hpf_enable is 1. */
    .ceiling_db = -2.0f, /* Output protection ceiling in dBFS (-20 to 0). */
    .release_ms = 100.0f, /* Time constant in ms for restoring bass boost after gain reduction (1 to 5000). */
    .adaptive_release = 1, /* Set to 1 for faster recovery when the overload clears and the level is low, or 0 to use release_ms. */
};

#endif /* AUDIO_MIXER_BASS_H */
