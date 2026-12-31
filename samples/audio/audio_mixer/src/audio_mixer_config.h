/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef AUDIO_MIXER_CONFIG_H
#define AUDIO_MIXER_CONFIG_H

#include <stdbool.h>
#include "hpm_audio_pipeline.h"

enum {
    MIXER_BLOCK_FRAMES = 256, /* Stereo frames per block. Larger blocks give the DSP more time per block and increase monitoring latency. */
    MIXER_MEMORY_KIB = 76   /* DSP state in KiB at 48 kHz. Reserve 76 with room reverb off, or 184, 248 or 344 for LITE, NORMAL or HIGH. */
};

/* When the output crossover is enabled, select the low band (false) or high band (true) for the headphones. */
static const bool mixer_monitor_high_band = false;

/* A: Clean reference and common settings for all four presets. */
static const hpm_audio_params_t mixer_preset = {
    /* Test tone generator */
    .tg = {
        .mode = HPM_TG_OFF, /* OFF uses codec input. CONTINUOUS repeats the tone or sweep. ONESHOT plays one sweep. */
        .sweep = HPM_TG_SWEEP_LOG, /* LIN changes frequency by equal steps in Hz. LOG changes it by equal ratios. */
        .wave = HPM_TG_WAVE_SINE, /* Select sine, square, triangle or white noise. For noise, only the level and duration settings apply. */
        .start_hz = 1000.0f, /* Start frequency in Hz. A fixed tone stays at this frequency. */
        .stop_hz = 1000.0f, /* End frequency of the sweep in Hz. */
        .start_db = -6.0f, /* Start level in dBFS (-120 to 0). A fixed tone stays at this level. */
        .stop_db = -6.0f, /* End level of the sweep in dBFS (-120 to 0). */
        .duration_s = 0.0f, /* Sweep duration in seconds. Zero holds the start frequency and level indefinitely, including in ONESHOT mode. */
    },
    /* Automatic headroom */
    .hdrm = {
        .enable = 0, /* Set to 1 to attenuate the input before gain-boosting effects, or 0 to bypass. */
        .offset_db = 0.0f, /* Amount in dB subtracted from the calculated attenuation. Increase to retain more input level. */
        .max_pre_atten_db = 0.0f, /* Maximum input attenuation in dB. Zero allows the full calculated attenuation. */
        .target_lufs = 0.0f, /* Integrated loudness target in LUFS. The current implementation stores this value for future use. */
        .ceiling_dbtp = -1.0f, /* True-peak ceiling in dBTP, reserved for future use. Use limp.threshold_db to set the output ceiling. */
        .adaptive_release = 1, /* Set to 1 for gradual gain recovery, or 0 to apply the new attenuation immediately. */
        .peak_predict = 1, /* Set to 1 to include an external frequency peak in the estimate. This sample supplies no external peak. */
    },
    /* User equalizer */
    .eq_user = {
        .enable = 0, /* Set to 1 to apply the user EQ, or 0 to bypass all its filters. */
        .nbands = 1, /* Number of active entries in bands (0 to HPM_EQ_MAX_BANDS). High-pass and low-pass filters can run with zero bands. */
        .bands = { /* Each entry sets one peaking EQ band. Increase nbands when adding an entry. */
            {
                .freq_hz = 1000.0f, /* Band centre frequency in Hz. Keep it below half the sample rate. */
                .gain_db = -3.0f, /* Gain at the centre frequency (-24 to +24 dB). Negative values cut and positive values boost. */
                .q = 0.7071f,       /* Quality factor (0.05 to 50). Higher values narrow the affected band. */
            },
        },
        .hpf_enable = 0, /* Set to 1 to attenuate low frequencies with the high-pass filter, or 0 to disable it. */
        .hpf_hz = 30.0f, /* High-pass cutoff in Hz. Keep it below lpf_hz when both filters are enabled. */
        .lpf_enable = 0, /* Set to 1 to attenuate high frequencies with the low-pass filter, or 0 to disable it. */
        .lpf_hz = 18000.0f, /* Low-pass cutoff in Hz. Keep it below half the sample rate (24 kHz in this sample). */
    },
    /* Product equalizer for speaker or headphone response correction */
    .eq_prod = {
        .enable = 0, /* Set to 1 to apply the product EQ in series with the user EQ, or 0 to bypass the product EQ. */
        .nbands = 0, /* Number of active entries in bands (0 to HPM_EQ_MAX_BANDS). High-pass and low-pass filters can run with zero bands. */
        .bands = { /* Each entry sets one peaking EQ band. Increase nbands when adding an entry. */
            {
                .freq_hz = 1000.0f, /* Band centre frequency in Hz. Keep it below half the sample rate. */
                .gain_db = 0.0f, /* Gain at the centre frequency (-24 to +24 dB). Negative values cut and positive values boost. */
                .q = 0.7071f,       /* Quality factor (0.05 to 50). Higher values narrow the affected band. */
            },
        },
        .hpf_enable = 0, /* Set to 1 to attenuate low frequencies with the high-pass filter, or 0 to disable it. */
        .hpf_hz = 30.0f, /* High-pass cutoff in Hz. Keep it below lpf_hz when both filters are enabled. */
        .lpf_enable = 0, /* Set to 1 to attenuate high frequencies with the low-pass filter, or 0 to disable it. */
        .lpf_hz = 18000.0f, /* Low-pass cutoff in Hz. Keep it below half the sample rate (24 kHz in this sample). */
    },
    /* Treble enhancement */
    .te = {
        .enable = 0, /* Set to 1 to boost treble with a high-shelf filter, or 0 to bypass. */
        .effect_db = 6.0f, /* Treble boost in dB (0 to 24). */
        .corner_hz = 6000.0f, /* Shelf corner frequency in Hz. Lower values extend the boost into lower frequencies. */
        .q = 0.7071f, /* Shelf Q (0.1 to 20). Higher values sharpen the transition. */
        .low_mips = 0, /* Reserved. Both 0 and 1 use the same processing. */
    },
    /* Bass enhancement */
    .dbe = {
        .enable = 0, /* Set to 1 to boost bass, or 0 to bypass. */
        .mode = HPM_DBE_MODE_DYNAMIC_BPF, /* DYNAMIC_BPF boosts a selected band. LOW_SHELF boosts frequencies below the shelf corner. */
        .effect_db = 6.0f, /* Requested bass boost in dB (0 to 24). */
        .centre_hz = 78.0f, /* Band-pass centre or low-shelf corner in Hz, depending on mode. */
        .bpf_q = 1.0f, /* Band-pass Q (0.1 to 20). Higher values narrow the boosted band. */
        .hpf_enable = 0, /* Set to 1 to remove very low frequencies with the protection high-pass filter, or 0 to disable it. */
        .hpf_hz = 55.0f, /* Protection high-pass cutoff in Hz when hpf_enable is 1. */
        .ceiling_db = -1.0f, /* Output protection ceiling in dBFS (-20 to 0). */
        .release_ms = 100.0f, /* Time constant in ms for restoring bass boost after gain reduction (1 to 5000). */
        .adaptive_release = 1, /* Set to 1 for faster recovery when the overload clears and the level is low, or 0 to use release_ms. */
    },
    /* Saturation */
    .sat = {
        .enable = 0, /* Set to 1 to apply nonlinear saturation, or 0 to bypass. */
        .quality = HPM_SAT_NORMAL, /* LOW runs at the input rate. NORMAL and HIGH oversample by factors of 2 and 4. */
        .drive = 0.50f, /* Drive amount (0 to 1). Increase for stronger distortion. */
        .mix = 1.0f, /* Wet mix from 0 (dry input) to 1 (fully saturated signal). */
        .output_db = 0.0f, /* Output gain after saturation in dB (-24 to +12). */
    },
    /* Voice processing */
    .ve = {
        .enable = 0, /* Set to 1 to run the enabled voice stages below, or 0 to bypass the entire group. */
        .hpf_enable = 1, /* Set to 1 to reduce low-frequency rumble with the voice high-pass filter. */
        .hpf_hz = 100.0f, /* Voice high-pass cutoff in Hz. Raise it to remove more low frequencies. */
        .hpf_q = 0.7071f, /* High-pass Q. Higher values increase resonance near the cutoff. */
        .lpf_enable = 1, /* Set to 1 to reduce high-frequency hiss with the voice low-pass filter. */
        .lpf_hz = 10000.0f, /* Voice low-pass cutoff in Hz. Lower it to remove more high frequencies. */
        .lpf_q = 0.7071f, /* Low-pass Q. Higher values increase resonance near the cutoff. */
        .filter_transition_ms = 500.0f, /* Time in ms to change voice filter settings during playback (0 to 1000). Zero switches immediately. */
        .presence_enable = 1, /* Set to 1 to apply the presence EQ to the voice. */
        .presence_hz = 3000.0f, /* Centre frequency of the presence EQ in Hz. */
        .presence_q = 1.2f, /* Presence EQ bandwidth control. Higher Q narrows the affected band. */
        .presence_db = 4.0f, /* Gain at the presence frequency in dB. Positive values boost and negative values cut. */
        .deesser_enable = 1, /* Set to 1 to attenuate the full signal when sibilance is detected. Requires low_mips = 0. */
        .deesser_hz = 6500.0f, /* Centre frequency of the sibilance detector in Hz. */
        .deesser_q = 2.0f, /* Detector Q. Higher values narrow the sibilance detection band. */
        .deesser_thresh_db = -20.0f, /* Sibilance threshold in dBFS. Levels above this threshold trigger attenuation. */
        .deesser_ratio = 4.0f, /* Compression ratio above the sibilance threshold. Use 4 for a four-to-one ratio or 1 for no compression. */
        .deesser_attack_ms = 1.0f, /* Detector attack time in ms. Lower values react faster to sibilance. */
        .deesser_release_ms = 50.0f, /* Detector release time in ms. Higher values keep the attenuation active longer. */
        .gate_enable = 1, /* Set to 1 to attenuate background noise between words. */
        .gate_open_db = -45.0f, /* Opening threshold in dBFS. The gate opens when the envelope reaches this level. */
        .gate_close_db = -51.0f, /* Closing threshold in dBFS. Set at or below gate_open_db. */
        .gate_range_db = 40.0f, /* Attenuation with the gate fully closed, expressed as a positive number of dB. */
        .gate_attack_ms = 0.5f, /* Gate opening time constant in ms. Lower values let sound through faster. */
        .gate_release_ms = 80.0f, /* Gate closing time constant in ms. Higher values fade the sound out more slowly. */
        .gate_hold_ms = 20.0f, /* Time in ms to keep the gate open after the level falls below gate_close_db. */
        .comp_enable = 0, /* Set to 1 to enable the voice compressor. */
        .comp_thresh_db = -18.0f, /* Compression threshold in dBFS. Above it, comp_ratio sets the gain reduction. */
        .comp_ratio = 3.0f, /* Compression ratio. At 3, a 3 dB input rise above threshold gives about a 1 dB rise in steady-state output. */
        .comp_attack_ms = 5.0f, /* Compressor detector attack time in ms. Lower values react faster to peaks. */
        .comp_release_ms = 100.0f, /* Compressor detector release time in ms. Higher values slow gain recovery. */
        .comp_makeup_db = 3.0f, /* Gain in dB applied to the voice after compression. */
        .low_mips = 0, /* Set to 1 to skip the de-esser and reduce CPU load, or 0 to follow deesser_enable. */
    },
    /* Stereo widening */
    .cs = {
        .enable = 0, /* Set to 1 to apply stereo widening, or 0 to bypass the group. */
        .output_protect = 0, /* Set to 1 to apply soft clipping when recombining the mid and side signals. */
        .output = HPM_CS_OUT_HEADPHONE, /* SPEAKER selects speaker playback. HEADPHONE also applies left/right crossfeed. */
        .mode = HPM_CS_MODE_DEFAULT, /* DEFAULT uses effect_level. MANUAL uses the five side and mid filter settings below. */
        .effect_level = 0.5f, /* Widening strength in DEFAULT mode (0 to 1). Higher values boost the side signal more. */
        .side_gain_db = 10.0f, /* Side-band gain in MANUAL mode (0 to 15 dB). */
        .side_hpf_hz = 600.0f, /* Lower edge of the boosted side band in Hz in MANUAL mode. */
        .side_lpf_hz = 8000.0f, /* Upper edge of the boosted side band in Hz in MANUAL mode. Set above side_hpf_hz. */
        .mid_gain_db = 0.0f, /* Mid-channel high-shelf gain in MANUAL mode (-10 to +10 dB). */
        .mid_corner_hz = 2000.0f, /* Corner frequency of the mid-channel high shelf in Hz in MANUAL mode. */
        .decorrelate = 0, /* Set to 1 to decorrelate the side signal with an all-pass filter. */
        .decorr_depth = 0.6f, /* Amount of decorrelated side signal to mix in (0 to 1) when decorrelate is enabled. */
        .transient_protect = 1, /* Set to 1 to reduce decorrelation on transients and preserve their attack. */
        .reverb_enable = 1, /* Set to 1 to enable the widener's built-in reverb. The rev group controls a separate room reverb. */
        .reverb_level = 0.25f, /* Wet mix of the widener's built-in reverb (0 to 1). */
        .reverb_decay = 0.35f, /* Reverb feedback (0 to 1). Zero disables feedback. Higher values lengthen the tail. */
        .reverb_predelay_ms = 5.0f, /* Delay in ms before the widener's first reflection (0 to 15). */
    },
    /* Room reverb */
    .rev = {
        .enable = 0, /* Set to 1 to enable room reverb. Reserve enough MIXER_MEMORY_KIB for the selected quality. */
        .quality = HPM_REV_LITE, /* LITE uses 4 delay lines, NORMAL uses 8 and HIGH uses 12. More lines require more RAM. */
        .mix = 0.25f, /* Reverb mix from 0 (dry signal) to 1 (wet signal only). */
        .pre_delay_ms = 18.0f, /* Time in ms between the direct sound and the reverb response (0 to 100). */
        .rt60_ms = 1800.0f, /* Nominal time in ms for the reverb tail to decay by 60 dB. Increase for a longer tail. */
        .room_size = 0.65f, /* Simulated room size (0 to 1). Higher values increase the spacing between reflections. */
        .diffusion = 0.72f, /* Reflection density (0 to 1). Higher values make the reflections denser. */
        .damping = 0.45f, /* High-frequency damping (0 to 1). Higher values shorten the high-frequency tail. */
        .low_cut_hz = 120.0f, /* Wet-signal low-cut frequency in Hz. Raise it to remove more bass from the reverb. */
        .high_cut_hz = 9200.0f, /* Wet-signal high-cut frequency in Hz. Lower it for a darker reverb. */
        .width = 1.0f, /* Wet stereo width. Use 0 for mono, 1 for natural width or more than 1 to widen the reverb. */
        .er_level = 0.32f, /* Linear gain of the early reflections. Increase to make the early echoes louder. */
        .late_level = 0.78f, /* Linear gain of the late reverb. Increase to make the tail louder. */
        .mod_depth_ms = 0.35f, /* Delay modulation depth in ms. Increase for a larger variation in delay time. */
        .mod_rate_hz = 0.27f, /* Delay modulation rate in Hz. Zero disables modulation. */
    },
    /* Two-band compressor */
    .mbc = {
        .enable = 0, /* Set to 1 to compress the low and high bands independently and recombine them, or 0 to bypass. */
        .xover_hz = 250.0f, /* Crossover frequency in Hz between the low and high compressor bands. */
        .order = 4, /* Crossover order (2 or 4). Fourth order separates the bands more sharply. */
        .low_threshold_db = -24.0f, /* Low-band compression threshold in dBFS. Compression starts above this level. */
        .low_ratio = 3.0f, /* Low-band compression ratio (1 to 20). Use 1 for no low-band compression. */
        .high_threshold_db = -20.0f, /* High-band compression threshold in dBFS. Compression starts above this level. */
        .high_ratio = 2.0f, /* High-band compression ratio (1 to 20). Use 1 for no high-band compression. */
        .low_attack_ms = 5.0f, /* Low-band compressor attack time constant in ms. */
        .low_release_ms = 120.0f, /* Low-band gain recovery time constant in ms. */
        .high_attack_ms = 5.0f, /* High-band compressor attack time constant in ms. */
        .high_release_ms = 120.0f, /* High-band gain recovery time constant in ms. */
        .makeup_db = 0.0f, /* Makeup gain in dB after recombining the two bands. */
    },
    /* Automatic volume leveling */
    .avl = {
        .enable = 0, /* Set to 1 to adjust gain toward the target level, or 0 to bypass. */
        .target_db = -18.0f, /* Target level in dBFS. Select the detector with loudness_mode. */
        .max_boost_db = 12.0f, /* Maximum gain increase for quiet passages in dB. */
        .max_cut_db = 12.0f, /* Maximum attenuation for loud passages, expressed as a positive number of dB. */
        .time_ms = 400.0f, /* Level integration and gain adaptation time in ms. Increase for slower adjustments. */
        .loudness_mode = 0, /* Use 0 for RMS detection or 1 for approximate K-weighted loudness detection. */
        .low_mips = 0, /* Set to 1 to update gain every four frames using their accumulated energy, or 0 to update every frame. */
    },
    /* Loudness maximizer */
    .lm = {
        .enable = 0, /* Set to 1 to increase loudness with lookahead limiting, or 0 to bypass. */
        .effect = HPM_LM_MEDIUM, /* GENTLE, MEDIUM and EXTREME progressively increase the effect by changing gain and release time. */
        .compressor_gain_db = 6.0f, /* Additional makeup gain above the selected preset in dB (0 to 6). */
        .attenuation_db = 0.0f, /* Output attenuation in dB (0 to 6). Enter a positive value to reduce the level. */
        .speaker_hpf_enable = 0, /* Set to 1 to apply the speaker protection high-pass filter before boosting loudness. */
        .speaker_cutoff_hz = 250.0f, /* Speaker high-pass cutoff in Hz. Keep it below half the sample rate when enabled. */
    },
    /* RMS limiter */
    .limr = {
        .enable = 0, /* Set to 1 to limit RMS level, or 0 to bypass. */
        .smooth = 0, /* Use 0 for block or exponential RMS, or 1 for smoothed energy and a gain ramp. Set all three times below to zero in smooth mode. */
        .threshold_db = -12.0f, /* RMS ceiling in dB relative to reference. Lower it to limit more strongly. */
        .attack_ms = 0.0f, /* Gain reduction time constant in ms when smooth is 0. Zero applies attenuation immediately. */
        .release_ms = 0.0f, /* Gain recovery time constant in ms when smooth is 0. Zero restores gain immediately. */
        .rms_window_ms = 0.0f, /* RMS integration time in ms when smooth is 0. Zero measures each block. Positive values use an exponential window. */
        .reference = HPM_LIMR_REF_0DBFS, /* 0DBFS uses digital full scale. INPUT uses the RMS level at the processing chain input. */
    },
    /* Peak limiter */
    .limp = {
        .enable = 0, /* Set to 1 to limit peaks, or 0 to bypass. */
        .threshold_db = -1.0f, /* Peak ceiling in dBFS. With lookahead and true_peak enabled, it approximates a ceiling in dBTP. */
        .attack_ms = 1.0f, /* Peak detector attack time in ms without lookahead. Lower values respond faster. */
        .release_ms = 100.0f, /* Time in ms for the gain to recover after a peak. */
        .hold_ms = 0.0f, /* Time in ms to hold gain reduction with lookahead (0 to 1000). Set to zero without lookahead. */
        .lookahead_ms = 1.0f, /* Lookahead time in ms. This adds the same amount of latency. Zero disables lookahead. */
        .true_peak = 0, /* With lookahead, set to 1 for fourfold interpolation of intersample peaks or 0 for sample peaks. */
        .alr = 0, /* With lookahead, set to 1 for two-stage gain recovery or 0 for the standard release. */
    },
    /* Spectrum analyzer before master volume */
    .psa = {
        .enable = 0, /* Set to 1 to measure the spectrum for inspection in the debugger. Analysis leaves the audio output unchanged. */
        .fft_size = 0, /* FFT window length in samples. Zero selects it automatically. Use a power of two from 128 to HPM_PSA_FFT_SIZE. */
        .hop_size = 0, /* Samples between spectrum updates. Zero uses half a window. Manual values span half to one full window. */
        .log_start_hz = 30.0f, /* Start frequency for logarithmic band spacing in Hz. Zero starts at the first positive FFT bin. */
        .max_hz = 24000.0f, /* Upper analysis frequency in Hz. Zero uses half the sample rate. */
        .nbands = HPM_PSA_MAX_BANDS < 16 ? HPM_PSA_MAX_BANDS : 16, /* Band count (1 to HPM_PSA_MAX_BANDS). The frequency range must contain enough FFT bins. */
        .decay_db = 3.0f, /* Peak hold decay in dB over the duration of one full FFT window. */
        .floor_db = -100.0f, /* Display floor in dB. Lower readings are reported at this level. */
    },
    /* Master volume and balance */
    .vc = {
        .enable = 1, /* Set to 1 to apply master volume, balance and mute, or 0 to bypass these controls. */
        .volume_db = -6.0f, /* Master gain in dB (-96 to 0). Zero is unity. Negative values reduce volume. */
        .balance = 0.0f, /* Stereo balance in dB. Positive values attenuate the left channel, negative values attenuate the right, and zero is centred. */
        .mute = 0, /* Set to 1 to mute both channels or 0 to play at the configured volume. */
        .smooth_ms = 10.0f, /* Time in ms to smooth a volume change. Zero applies the new volume immediately. */
    },
    /* Output crossover */
    .xo = {
        .enable = 0, /* Set to 1 to split the output and monitor the band selected by mixer_monitor_high_band, or 0 for full-range output. */
        .cutoff_hz = 200.0f, /* Crossover frequency in Hz between the low and high outputs. */
        .order = 4, /* Linkwitz-Riley crossover order (2 or 4). Fourth order gives steeper slopes. */
        .gain_db = { 0.0f, 0.0f }, /* Low-band and high-band output gains in dB, in that order. */
    },
};

#endif /* AUDIO_MIXER_CONFIG_H */
