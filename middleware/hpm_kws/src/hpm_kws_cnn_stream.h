/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef HPM_KWS_CNN_STREAM_H
#define HPM_KWS_CNN_STREAM_H

#include "hpm_kws_types.h"

void hpm_kws_cnn_stream_reset(hpm_kws_cnn_stream_ctx_t *ctx);
int hpm_kws_cnn_stream_push_feature(hpm_kws_cnn_stream_ctx_t *ctx, const float *feature, float *cnn_out);
int hpm_kws_cnn_stream_flush(hpm_kws_cnn_stream_ctx_t *ctx, float *out_buf, int max_frames);

#endif /* HPM_KWS_CNN_STREAM_H */
