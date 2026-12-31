/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_TE_INTERNAL_H
#define HPM_AUDIO_TE_INTERNAL_H

#include "te.h"

#if HPM_AUDIO_NUM == HPM_NUM_Q31
/* Q33 in/out; share the same histories as the public Q31 path. */
void hpm_te_process_wide_channel(hpm_te_t *te, uint16_t ch, int64_t *work, uint32_t n);
#endif

static inline hpm_response_coef_t hpm_te_response(const hpm_te_t *te)
{
#if HPM_AUDIO_NUM == HPM_NUM_Q31
    return hpm_biquad_response(&te->shelf);
#else
    return hpm_svf_response(&te->svf, te->svf_m0, te->svf_m1, te->svf_m2);
#endif
}

#endif
