/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_LIMP_INTERNAL_H
#define HPM_LIMP_INTERNAL_H

#include "limp.h"

/*
 * LM's wide integer HPF converts at the limiter's existing float arithmetic
 * boundary. Preserve over-range input until peak detection and delayed gain.
 */
void hpm_limp_process_float_input(hpm_limp_t *l, hpm_sample_t *const *output, const float *const *input, uint16_t channels, uint32_t n, float pre_gain);
#endif
