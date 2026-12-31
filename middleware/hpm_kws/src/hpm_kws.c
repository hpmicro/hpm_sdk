/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "hpm_kws.h"
#include "hpm_kws_cmd.h"
#include "hpm_kws_feature.h"
#include "hpm_kws_cnn_stream.h"
#include "hpm_kws_model.h"
#include <math.h>
#include <string.h>

#define KWS_READY   0x4b575301U
#define KWS_RUNNING 0x4b575302U

int hpm_kws_init(hpm_kws_context_t *ctx, const hpm_kws_config_t *config)
{
    if (ctx == NULL || config == NULL) {
        return HPM_KWS_INVALID_ARGUMENT;
    }
    if (!isfinite(config->min_score) || !isfinite(config->min_margin) || config->min_score > 0.0f || config->min_margin < 0.0f) {
        return HPM_KWS_INVALID_ARGUMENT;
    }
    hpm_kws_config_t saved = *config;
    memset(ctx, 0, sizeof(*ctx));
    ctx->config = saved;
    if (hpm_kws_feature_init(&ctx->feature) != HPM_KWS_OK) {
        return HPM_KWS_ERR;
    }
    hpm_kws_model_reset(&ctx->model);
    hpm_kws_cmd_init(&ctx->commands);
    ctx->state = KWS_READY;
    return HPM_KWS_OK;
}

int hpm_kws_add_command(hpm_kws_context_t *ctx, int id, const int *labels, int count)
{
    if (ctx == NULL || labels == NULL || id < 0 || count < 1 || count > HPM_KWS_CMD_MAX_LABEL_LEN) {
        return HPM_KWS_INVALID_ARGUMENT;
    }
    if (ctx->state != KWS_READY) {
        return HPM_KWS_INVALID_STATE;
    }
    for (int i = 0; i < count; i++) {
        if (labels[i] < 0 || labels[i] >= HPM_KWS_BLANK_IDX) {
            return HPM_KWS_INVALID_ARGUMENT;
        }
    }
    for (int i = 0; i < ctx->commands.num_cmds; i++) {
        if (ctx->commands.cmds[i].cmd_id == id) {
            return HPM_KWS_INVALID_ARGUMENT;
        }
    }
    if (ctx->commands.num_cmds >= HPM_KWS_CMD_MAX_COMMANDS) {
        return HPM_KWS_CAPACITY_EXCEEDED;
    }
    return hpm_kws_cmd_add(&ctx->commands, id, labels, count);
}

int hpm_kws_begin(hpm_kws_context_t *ctx)
{
    if (ctx == NULL) {
        return HPM_KWS_INVALID_ARGUMENT;
    }
    if ((ctx->state != KWS_READY && ctx->state != KWS_RUNNING) || ctx->commands.num_cmds == 0) {
        return HPM_KWS_INVALID_STATE;
    }
    hpm_kws_feature_reset(&ctx->feature);
    hpm_kws_cnn_stream_reset(&ctx->cnn);
    hpm_kws_model_reset(&ctx->model);
    hpm_kws_cmd_stream_begin(&ctx->matcher, &ctx->commands, HPM_KWS_NUM_CLASSES);
    ctx->hops = 0;
    ctx->state = KWS_RUNNING;
    return HPM_KWS_OK;
}

static void consume_cnn(hpm_kws_context_t *ctx, const float *frame)
{
    const float *logits = hpm_kws_model_run_step(&ctx->model, frame);
    if (logits != NULL) {
        hpm_kws_cmd_stream_feed(&ctx->matcher, logits);
    }
}

int hpm_kws_process(hpm_kws_context_t *ctx, const int16_t *pcm, size_t samples)
{
    if (ctx == NULL || pcm == NULL || samples != HPM_KWS_HOP_LENGTH) {
        return HPM_KWS_INVALID_ARGUMENT;
    }
    if (ctx->state != KWS_RUNNING) {
        return HPM_KWS_INVALID_STATE;
    }
    if (ctx->hops >= HPM_KWS_MAX_HOPS) {
        return HPM_KWS_CAPACITY_EXCEEDED;
    }
    ctx->hops++;
    if (hpm_kws_feature_push_hop(&ctx->feature, pcm)) {
        float frame[HPM_KWS_CNN_OUT_CH];
        if (hpm_kws_cnn_stream_push_feature(&ctx->cnn, hpm_kws_feature_latest(&ctx->feature), frame)) {
            consume_cnn(ctx, frame);
        }
    }
    return HPM_KWS_OK;
}

int hpm_kws_finish(hpm_kws_context_t *ctx, hpm_kws_result_t *result)
{
    if (ctx == NULL || result == NULL) {
        return HPM_KWS_INVALID_ARGUMENT;
    }
    if (ctx->state != KWS_RUNNING) {
        return HPM_KWS_INVALID_STATE;
    }
    int count = hpm_kws_cnn_stream_flush(&ctx->cnn, &ctx->tail[0][0], 8);
    for (int i = 0; i < count; i++) {
        consume_cnn(ctx, ctx->tail[i]);
    }
    hpm_kws_cmd_stream_finish(&ctx->matcher, result);
    if (!isfinite(result->norm_score) || !isfinite(result->margin) || result->norm_score < ctx->config.min_score ||
        (ctx->commands.num_cmds > 1 && result->margin < ctx->config.min_margin)) {
        result->cmd_id = -1;
    }
    ctx->state = KWS_READY;
    return HPM_KWS_OK;
}
