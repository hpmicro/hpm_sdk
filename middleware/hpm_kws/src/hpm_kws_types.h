/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef HPM_KWS_TYPES_H
#define HPM_KWS_TYPES_H

#include "hpm_kws.h"

#define HPM_KWS_MAX_FRAMES HPM_KWS_MAX_HOPS
#define HPM_KWS_FFT_BINS (HPM_KWS_N_FFT / 2 + 1)
#define HPM_KWS_MODEL_OUT_LEN ((HPM_KWS_MAX_FRAMES + HPM_KWS_INIT_STRIDE - 1) / HPM_KWS_INIT_STRIDE)
#define HPM_KWS_BLANK_IDX (HPM_KWS_NUM_CLASSES - 1)
#define HPM_KWS_DELTA_HALF (HPM_KWS_DELTA_WIDTH / 2)
#define HPM_KWS_MAX_DECODED 64

typedef hpm_kws_result_t hpm_kws_cmd_result_t;

#endif /* HPM_KWS_TYPES_H */
