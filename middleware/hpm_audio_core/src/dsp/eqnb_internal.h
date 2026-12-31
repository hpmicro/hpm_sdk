/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_EQNB_INTERNAL_H
#define HPM_AUDIO_EQNB_INTERNAL_H

#include "eqnb.h"

static inline hpm_response_coef_t hpm_eqnb_response_section(const hpm_eqnb_t *eq, unsigned int section)
{
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    hpm_response_coef_t out = hpm_biquad_response(&eq->coefs[section]);
    if (eq->extended[section]) {
        const int32_t *fraction = eq->coef_fraction[section];
        out.b0 += fraction[0] / (double)HPM_AUDIO_Q54_SCALE;
        out.b1 += fraction[1] / (double)HPM_AUDIO_Q54_SCALE;
        out.b2 += fraction[2] / (double)HPM_AUDIO_Q54_SCALE;
        out.a1 += fraction[3] / (double)HPM_AUDIO_Q54_SCALE;
        out.a2 += fraction[4] / (double)HPM_AUDIO_Q54_SCALE;
        out.kind = HPM_RESPONSE_EXTENDED;
    }
    return out;
#else
    return hpm_svf_response(&eq->svf[section], eq->mix[section][0], eq->mix[section][1], eq->mix[section][2]);
#endif
}

#if HPM_AUDIO_NUM == HPM_NUM_Q31
/* Private Q33 intermediate signal, no public full-scale saturation. */
void hpm_eqnb_process_wide_channel(hpm_eqnb_t *eq, uint16_t ch, int64_t *work, uint32_t n);

/*
 * Adjacent pipeline EQs share Q33 intermediate samples, retaining independent
 * coefficients and histories. Saturate only at the pair's public Q31 output.
 */
void hpm_eqnb_process_pair_channel(hpm_eqnb_t *first, hpm_eqnb_t *second, uint16_t ch, hpm_sample_t *buf, uint32_t n);
#endif

#endif
