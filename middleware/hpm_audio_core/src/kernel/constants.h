/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_KERNEL_CONSTANTS_H
#define HPM_AUDIO_KERNEL_CONSTANTS_H

#include <stdint.h>

/* One unit in each fixed-point format, independent of the working backend. */
#define HPM_AUDIO_Q15_SCALE (INT32_C(1) << 15)
#define HPM_AUDIO_Q27_SCALE (INT64_C(1) << 27)
#define HPM_AUDIO_Q31_SCALE (INT64_C(1) << 31)
#define HPM_AUDIO_Q46_SCALE (INT64_C(1) << 46)
#define HPM_AUDIO_Q54_SCALE (INT64_C(1) << 54)
#define HPM_AUDIO_Q58_SCALE (INT64_C(1) << 58)

#define HPM_AUDIO_PI 3.14159265358979323846

#endif /* HPM_AUDIO_KERNEL_CONSTANTS_H */
