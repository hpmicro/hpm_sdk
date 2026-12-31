/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "vc.h"

float hpm_vc_clamp_volume_db(float volume_db)
{
    if (volume_db < HPM_VC_MIN_VOLUME_DB) {
        return HPM_VC_MIN_VOLUME_DB;
    }
    if (volume_db <= HPM_VC_MAX_VOLUME_DB) {
        return volume_db;
    }
    return HPM_VC_MAX_VOLUME_DB;
}

static void compute_channel_gains(const hpm_vc_params_t *p, float volume_db, float *left_lin, float *right_lin)
{
    float volume = p->mute ? 0.0f : hpm_db_to_linear(hpm_vc_clamp_volume_db(volume_db));
    float left_atten_db = (p->balance > 0.0f) ? p->balance : 0.0f;
    float right_atten_db = (p->balance < 0.0f) ? -p->balance : 0.0f;
    *left_lin = volume * hpm_db_to_linear(-left_atten_db);
    *right_lin = volume * hpm_db_to_linear(-right_atten_db);
}

void hpm_vc_params_default(hpm_vc_params_t *p)
{
    p->enable = 1;
    p->volume_db = 0.0f;
    p->balance = 0.0f;
    p->mute = 0;
    p->smooth_ms = 10.0f;
}

void hpm_vc_init(hpm_vc_t *vc, const hpm_vc_params_t *p, float sample_rate, uint16_t channels)
{
    float lg, rg;
    uint16_t c;
    if (channels > HPM_MAX_CHANNELS) {
        channels = HPM_MAX_CHANNELS;
    }
    vc->channels = channels;
    vc->sample_rate = sample_rate;
    compute_channel_gains(p, p->volume_db, &lg, &rg);
    for (c = 0; c < HPM_MAX_CHANNELS; ++c) {
        float g = (c == 1) ? rg : lg;
        hpm_gain_init(&vc->gain[c], g);
        hpm_gain_set_time(&vc->gain[c], p->smooth_ms, sample_rate);
    }
}

void hpm_vc_set_params(hpm_vc_t *vc, const hpm_vc_params_t *p)
{
    uint16_t c;
    for (c = 0; c < HPM_MAX_CHANNELS; ++c) {
        hpm_gain_set_time(&vc->gain[c], p->smooth_ms, vc->sample_rate);
    }
    hpm_vc_set_volume_target_db(vc, p, p->volume_db);
}

void hpm_vc_set_volume_target_db(hpm_vc_t *vc, const hpm_vc_params_t *p, float volume_db)
{
    float lg, rg;
    uint16_t c;
    compute_channel_gains(p, volume_db, &lg, &rg);
    for (c = 0; c < HPM_MAX_CHANNELS; ++c) {
        float g = (c == 1) ? rg : lg;
        hpm_gain_set_target_linear(&vc->gain[c], g);
    }
}

void hpm_vc_set_volume_now(hpm_vc_t *vc, float volume_db)
{
    float g = hpm_db_to_linear(hpm_vc_clamp_volume_db(volume_db));
    uint16_t c;
    for (c = 0; c < HPM_MAX_CHANNELS; ++c) {
        hpm_gain_set_now_linear(&vc->gain[c], g);
    }
}

void hpm_vc_reset(hpm_vc_t *vc)
{
    uint16_t c;
    for (c = 0; c < HPM_MAX_CHANNELS; ++c) {
        hpm_gain_set_now_linear(&vc->gain[c], vc->gain[c].target);
    }
}

void hpm_vc_process_channel(hpm_vc_t *vc, uint16_t ch, hpm_sample_t *buf, uint32_t n)
{
    if (ch >= HPM_MAX_CHANNELS) {
        return;
    }
    hpm_gain_block(&vc->gain[ch], buf, n);
}
