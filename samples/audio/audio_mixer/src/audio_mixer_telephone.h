/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef AUDIO_MIXER_TELEPHONE_H
#define AUDIO_MIXER_TELEPHONE_H

#include "hpm_audio_pipeline.h"

/* C: Emphasize the midrange and roll off both ends for a telephone voice. */
static const hpm_eqnb_params_t mixer_telephone = {
    .enable = 1, /* Set to 1 to apply the user EQ, or 0 to bypass all its filters. */
    .nbands = 1, /* Number of active entries in bands (0 to HPM_EQ_MAX_BANDS). High-pass and low-pass filters can run with zero bands. */
    .bands = { /* Each entry sets one peaking EQ band. Increase nbands when adding an entry. */
        {
            .freq_hz = 1500.0f, /* Band centre frequency in Hz. Keep it below half the sample rate. */
            .gain_db = 5.0f, /* Gain at the centre frequency (-24 to +24 dB). Negative values cut and positive values boost. */
            .q = 1.0f,       /* Quality factor (0.05 to 50). Higher values narrow the affected band. */
        },
    },
    .hpf_enable = 1, /* Set to 1 to attenuate low frequencies with the high-pass filter, or 0 to disable it. */
    .hpf_hz = 450.0f, /* High-pass cutoff in Hz. Keep it below lpf_hz when both filters are enabled. */
    .lpf_enable = 1, /* Set to 1 to attenuate high frequencies with the low-pass filter, or 0 to disable it. */
    .lpf_hz = 2500.0f, /* Low-pass cutoff in Hz. Keep it below half the sample rate (24 kHz in this sample). */
};

#endif /* AUDIO_MIXER_TELEPHONE_H */
