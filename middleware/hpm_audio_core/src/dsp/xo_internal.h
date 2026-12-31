/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_XO_INTERNAL_H
#define HPM_AUDIO_XO_INTERNAL_H

#include "xo.h"

#if HPM_AUDIO_NUM == HPM_NUM_Q31
/*
 * MBC already reserves two guard bits before splitting and restores them
 * after wide band recombination. Avoid quantizing that input a second time.
 * Input/output retain the caller's quarter scale; states have the same scale
 * as the public XO path. This is not a public full-scale processing API.
 */
void hpm_xo_process_prescaled_channel(hpm_xo_t *xo, uint16_t ch, const hpm_sample_t *in, hpm_sample_t *low, hpm_sample_t *high, uint32_t n);
#endif

#endif
