/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef HPM_KWS_FEATURE_H
#define HPM_KWS_FEATURE_H

#include "hpm_kws_types.h"

int hpm_kws_feature_init(hpm_kws_feature_ctx_t *ctx);
void hpm_kws_feature_reset(hpm_kws_feature_ctx_t *ctx);
int hpm_kws_feature_push_hop(hpm_kws_feature_ctx_t *ctx, const int16_t *hop_samples);
const float *hpm_kws_feature_latest(const hpm_kws_feature_ctx_t *ctx);

#endif /* HPM_KWS_FEATURE_H */
