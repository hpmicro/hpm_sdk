/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef HPM_KWS_CMD_H
#define HPM_KWS_CMD_H

#include "hpm_kws_types.h"

void hpm_kws_cmd_init(hpm_kws_cmd_ctx_t *ctx);
int hpm_kws_cmd_add(hpm_kws_cmd_ctx_t *ctx, int cmd_id, const int *label_indices, int num_labels);
int hpm_kws_cmd_match(const hpm_kws_cmd_ctx_t *ctx, const float *logits, int num_frames, int num_classes, hpm_kws_cmd_result_t *result);
float hpm_kws_ctc_forward_score(const float *logits, int num_frames, int num_classes, const int *label_indices, int num_labels, int blank_idx);
void hpm_kws_cmd_stream_begin(hpm_kws_cmd_stream_ctx_t *sctx, const hpm_kws_cmd_ctx_t *commands, int num_classes);
void hpm_kws_cmd_stream_feed(hpm_kws_cmd_stream_ctx_t *sctx, const float *frame_logits);
int hpm_kws_cmd_stream_finish(const hpm_kws_cmd_stream_ctx_t *sctx, hpm_kws_cmd_result_t *result);

#endif /* HPM_KWS_CMD_H */
