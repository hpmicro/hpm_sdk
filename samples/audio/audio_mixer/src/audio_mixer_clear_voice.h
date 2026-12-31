/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef AUDIO_MIXER_CLEAR_VOICE_H
#define AUDIO_MIXER_CLEAR_VOICE_H

#include "hpm_audio_pipeline.h"

/* E: Reduce rumble and idle noise while retaining soft word endings. */
static const hpm_ve_params_t mixer_clear_voice = {
    .enable = 1, /* Set to 1 to run the enabled voice stages below, or 0 to bypass the entire group. */
    .hpf_enable = 1, /* Set to 1 to reduce low-frequency rumble with the voice high-pass filter. */
    .hpf_hz = 115.0f, /* Voice high-pass cutoff in Hz. Raise it to remove more low frequencies. */
    .hpf_q = 0.7071f, /* High-pass Q. Higher values increase resonance near the cutoff. */
    .lpf_enable = 1, /* Set to 1 to reduce high-frequency hiss with the voice low-pass filter. */
    .lpf_hz = 9000.0f, /* Voice low-pass cutoff in Hz. Lower it to remove more high frequencies. */
    .lpf_q = 0.7071f, /* Low-pass Q. Higher values increase resonance near the cutoff. */
    .filter_transition_ms = 20.0f, /* Time in ms to change voice filter settings during playback (0 to 1000). Zero switches immediately. */
    .presence_enable = 1, /* Set to 1 to apply the presence EQ to the voice. */
    .presence_hz = 2600.0f, /* Centre frequency of the presence EQ in Hz. */
    .presence_q = 0.85f, /* Presence EQ bandwidth control. Higher Q narrows the affected band. */
    .presence_db = 3.5f, /* Gain at the presence frequency in dB. Positive values boost and negative values cut. */
    .deesser_enable = 1, /* Set to 1 to attenuate the full signal when sibilance is detected. Requires low_mips = 0. */
    .deesser_hz = 6500.0f, /* Centre frequency of the sibilance detector in Hz. */
    .deesser_q = 2.0f, /* Detector Q. Higher values narrow the sibilance detection band. */
    .deesser_thresh_db = -17.0f, /* Sibilance threshold in dBFS. Levels above this threshold trigger attenuation. */
    .deesser_ratio = 2.0f, /* Compression ratio above the sibilance threshold. Use 4 for a four-to-one ratio or 1 for no compression. */
    .deesser_attack_ms = 1.0f, /* Detector attack time in ms. Lower values react faster to sibilance. */
    .deesser_release_ms = 50.0f, /* Detector release time in ms. Higher values keep the attenuation active longer. */
    .gate_enable = 1, /* Set to 1 to attenuate background noise between words. */
    .gate_open_db = -36.0f, /* Opening threshold in dBFS. The gate opens when the envelope reaches this level. */
    .gate_close_db = -42.0f, /* Closing threshold in dBFS. Set at or below gate_open_db. */
    .gate_range_db = 22.0f, /* Attenuation with the gate fully closed, expressed as a positive number of dB. */
    .gate_attack_ms = 1.0f, /* Gate opening time constant in ms. Lower values let sound through faster. */
    .gate_release_ms = 120.0f, /* Gate closing time constant in ms. Higher values fade the sound out more slowly. */
    .gate_hold_ms = 90.0f, /* Time in ms to keep the gate open after the level falls below gate_close_db. */
    .comp_enable = 0, /* Set to 1 to enable the voice compressor. */
    .comp_thresh_db = -18.0f, /* Compression threshold in dBFS. Above it, comp_ratio sets the gain reduction. */
    .comp_ratio = 3.0f, /* Compression ratio. At 3, a 3 dB input rise above threshold gives about a 1 dB rise in steady-state output. */
    .comp_attack_ms = 5.0f, /* Compressor detector attack time in ms. Lower values react faster to peaks. */
    .comp_release_ms = 100.0f, /* Compressor detector release time in ms. Higher values slow gain recovery. */
    .comp_makeup_db = 3.0f, /* Gain in dB applied to the voice after compression. */
    .low_mips = 0, /* Set to 1 to skip the de-esser and reduce CPU load, or 0 to follow deesser_enable. */
};

#endif /* AUDIO_MIXER_CLEAR_VOICE_H */
