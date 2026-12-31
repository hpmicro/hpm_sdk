/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef AUDIO_MIXER_AUTO_VOLUME_H
#define AUDIO_MIXER_AUTO_VOLUME_H

#include "hpm_audio_pipeline.h"

/* H: Bring quiet and loud passages closer to the same listening level. */
static const hpm_avl_params_t mixer_auto_volume = {
    .enable = 1, /* Set to 1 to adjust gain toward the target level, or 0 to bypass. */
    .target_db = -24.0f, /* Target level in dBFS. Select the detector with loudness_mode. */
    .max_boost_db = 15.0f, /* Maximum gain increase for quiet passages in dB. */
    .max_cut_db = 12.0f, /* Maximum attenuation for loud passages, expressed as a positive number of dB. */
    .time_ms = 700.0f, /* Level integration and gain adaptation time in ms. Increase for slower adjustments. */
    .loudness_mode = 0, /* Use 0 for RMS detection or 1 for approximate K-weighted loudness detection. */
    .low_mips = 1, /* Set to 1 to update gain every four frames using their accumulated energy, or 0 to update every frame. */
};

#endif /* AUDIO_MIXER_AUTO_VOLUME_H */
