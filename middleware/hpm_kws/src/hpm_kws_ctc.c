/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "hpm_kws_ctc.h"

void hpm_kws_ctc_reset(hpm_kws_ctc_ctx_t *ctx)
{
    ctx->num_decoded = 0;
    ctx->prev_idx = -1;
}

int hpm_kws_ctc_feed_frame(hpm_kws_ctc_ctx_t *ctx, const float *logits, int num_classes)
{
    if (ctx->num_decoded >= HPM_KWS_MAX_DECODED)
        return 0;

    int blank_idx = num_classes - 1;

    /* Argmax */
    int best = 0;
    float best_val = logits[0];
    for (int c = 1; c < num_classes; c++) {
        if (logits[c] > best_val) {
            best_val = logits[c];
            best = c;
        }
    }

    int emitted = 0;
    if (best != blank_idx && best != ctx->prev_idx) {
        ctx->decoded[ctx->num_decoded++] = best;
        emitted = 1;
    }
    ctx->prev_idx = best;
    return emitted;
}

int hpm_kws_ctc_decode_batch(hpm_kws_ctc_ctx_t *ctx, const float *logits, int num_frames, int num_classes)
{
    hpm_kws_ctc_reset(ctx);
    for (int t = 0; t < num_frames; t++)
        hpm_kws_ctc_feed_frame(ctx, &logits[t * num_classes], num_classes);
    return ctx->num_decoded;
}

const int *hpm_kws_ctc_get_decoded(const hpm_kws_ctc_ctx_t *ctx)
{
    return ctx->decoded;
}

int hpm_kws_ctc_num_decoded(const hpm_kws_ctc_ctx_t *ctx)
{
    return ctx->num_decoded;
}