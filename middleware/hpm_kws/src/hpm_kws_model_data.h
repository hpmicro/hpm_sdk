/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef HPM_KWS_MODEL_DATA_H
#define HPM_KWS_MODEL_DATA_H

#include "hpm_kws_model_dimensions.h"

#if defined(HPM_KWS_MODEL_MANDARIN)
#include "../models/mandarin/generated/hpm_kws_weights.h"
#include "../models/mandarin/generated/hpm_kws_weights_t.h"
#elif defined(HPM_KWS_MODEL_CANTONESE)
#include "../models/cantonese/generated/hpm_kws_weights.h"
#include "../models/cantonese/generated/hpm_kws_weights_t.h"
#elif defined(HPM_KWS_MODEL_SICHUANESE)
#include "../models/sichuanese/generated/hpm_kws_weights.h"
#include "../models/sichuanese/generated/hpm_kws_weights_t.h"
#endif

#endif /* HPM_KWS_MODEL_DATA_H */
