/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef HPM_KWS_MODEL_H
#define HPM_KWS_MODEL_H

#include "hpm_kws_types.h"

void hpm_kws_model_reset(hpm_kws_model_ctx_t *ctx);
const float *hpm_kws_model_run_step(hpm_kws_model_ctx_t *ctx, const float *cnn_frame);

#endif /* HPM_KWS_MODEL_H */
