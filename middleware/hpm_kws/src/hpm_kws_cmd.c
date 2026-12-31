/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "hpm_kws_cmd.h"
#include <math.h>
#include <float.h>
#include <string.h>

#define NEG_INF (-1e30f)

static float log_sum_exp_f(float a, float b)
{
    if (a <= NEG_INF + 1.0f)
        return b;
    if (b <= NEG_INF + 1.0f)
        return a;
    float mx = (a > b) ? a : b;
    return mx + logf(expf(a - mx) + expf(b - mx));
}

/* log(sum(exp(row))) for one frame: log-softmax denominator. */
static float frame_log_denom(const float *row, int num_classes)
{
    float mx = row[0];
    for (int c = 1; c < num_classes; c++)
        if (row[c] > mx)
            mx = row[c];
    float sum = 0.0f;
    for (int c = 0; c < num_classes; c++)
        sum += expf(row[c] - mx);
    return mx + logf(sum);
}

/* Build the extended label sequence [blank, l0, blank, l1, ..., blank]. */
static int build_ext(const hpm_kws_cmd_entry_t *e, int blank_idx, int *ext)
{
    int S = 2 * e->num_labels + 1;
    for (int s = 0; s < S; s++)
        ext[s] = blank_idx;
    for (int i = 0; i < e->num_labels; i++)
        ext[2 * i + 1] = e->labels[i];
    return S;
}

/* Initialize alpha from the very first frame's log-probs (t == 0). */
static void alpha_init_frame0(float *alpha, const int *ext, int S, const float *row, float log_denom0)
{
    for (int s = 0; s < S; s++)
        alpha[s] = NEG_INF;
    alpha[0] = row[ext[0]] - log_denom0;
    if (S > 1)
        alpha[1] = row[ext[1]] - log_denom0;
}

/* Advance alpha by one frame (t >= 1), in place. */
static void alpha_step(float *alpha, const int *ext, int S, const float *row, float log_denom_t, int blank_idx)
{
    float tmp[HPM_KWS_CMD_MAX_EXT_LEN];
    for (int s = 0; s < S; s++) {
        float val = alpha[s];
        if (s > 0)
            val = log_sum_exp_f(val, alpha[s - 1]);
        if (s > 1 && ext[s] != blank_idx && ext[s] != ext[s - 2])
            val = log_sum_exp_f(val, alpha[s - 2]);
        tmp[s] = val + (row[ext[s]] - log_denom_t);
    }
    memcpy(alpha, tmp, sizeof(float) * S);
}

/* Terminal CTC probability: end on last label or last blank. */
static float alpha_finish(const float *alpha, int S)
{
    if (S > 1)
        return log_sum_exp_f(alpha[S - 1], alpha[S - 2]);
    return alpha[0];
}

void hpm_kws_cmd_init(hpm_kws_cmd_ctx_t *ctx)
{
    ctx->num_cmds = 0;
    memset(ctx->cmds, 0, sizeof(ctx->cmds));
}

int hpm_kws_cmd_add(hpm_kws_cmd_ctx_t *ctx, int cmd_id, const int *label_indices, int num_labels)
{
    if (ctx->num_cmds >= HPM_KWS_CMD_MAX_COMMANDS)
        return HPM_KWS_ERR;
    if (num_labels <= 0 || num_labels > HPM_KWS_CMD_MAX_LABEL_LEN)
        return HPM_KWS_ERR;

    hpm_kws_cmd_entry_t *e = &ctx->cmds[ctx->num_cmds];
    e->cmd_id = cmd_id;
    e->num_labels = num_labels;
    for (int i = 0; i < num_labels; i++)
        e->labels[i] = label_indices[i];

    ctx->num_cmds++;
    return HPM_KWS_OK;
}

float hpm_kws_ctc_forward_score(const float *logits, int num_frames, int num_classes, const int *label_indices, int num_labels, int blank_idx)
{
    int S = 2 * num_labels + 1;
    int ext[HPM_KWS_CMD_MAX_EXT_LEN];
    for (int s = 0; s < S; s++)
        ext[s] = blank_idx;
    for (int i = 0; i < num_labels; i++)
        ext[2 * i + 1] = label_indices[i];

    int T = (num_frames < HPM_KWS_MODEL_OUT_LEN) ? num_frames : HPM_KWS_MODEL_OUT_LEN;

    float alpha[HPM_KWS_CMD_MAX_EXT_LEN];
    alpha_init_frame0(alpha, ext, S, &logits[0], frame_log_denom(&logits[0], num_classes));

    for (int t = 1; t < T; t++) {
        const float *row = &logits[t * num_classes];
        alpha_step(alpha, ext, S, row, frame_log_denom(row, num_classes), blank_idx);
    }

    return alpha_finish(alpha, S);
}

int hpm_kws_cmd_match(const hpm_kws_cmd_ctx_t *ctx, const float *logits, int num_frames, int num_classes, hpm_kws_cmd_result_t *result)
{
    result->cmd_id = -1;
    result->log_prob = NEG_INF;
    result->norm_score = NEG_INF;
    result->margin = 0.0f;

    if (ctx->num_cmds == 0)
        return -1;

    int blank_idx = num_classes - 1;
    int T = (num_frames < HPM_KWS_MODEL_OUT_LEN) ? num_frames : HPM_KWS_MODEL_OUT_LEN;

    /* Share the frame normalization across commands. */
    float log_denom[HPM_KWS_MODEL_OUT_LEN];
    for (int t = 0; t < T; t++)
        log_denom[t] = frame_log_denom(&logits[t * num_classes], num_classes);

    float best_norm = NEG_INF;
    float second_norm = NEG_INF;

    for (int i = 0; i < ctx->num_cmds; i++) {
        const hpm_kws_cmd_entry_t *e = &ctx->cmds[i];
        int ext[HPM_KWS_CMD_MAX_EXT_LEN];
        int S = build_ext(e, blank_idx, ext);

        float alpha[HPM_KWS_CMD_MAX_EXT_LEN];
        alpha_init_frame0(alpha, ext, S, &logits[0], log_denom[0]);
        for (int t = 1; t < T; t++)
            alpha_step(alpha, ext, S, &logits[t * num_classes], log_denom[t], blank_idx);

        float lp = alpha_finish(alpha, S);
        float norm = lp / (float)e->num_labels;

        if (norm > best_norm) {
            second_norm = best_norm;
            best_norm = norm;
            result->cmd_id = e->cmd_id;
            result->log_prob = lp;
            result->norm_score = norm;
        } else if (norm > second_norm) {
            second_norm = norm;
        }
    }

    result->margin = best_norm - second_norm;
    return result->cmd_id;
}

/* ---- Incremental matcher ---- */

void hpm_kws_cmd_stream_begin(hpm_kws_cmd_stream_ctx_t *sctx, const hpm_kws_cmd_ctx_t *commands, int num_classes)
{
    sctx->commands = commands;
    sctx->num_classes = num_classes;
    sctx->blank_idx = num_classes - 1;
    sctx->frame_index = 0;
    /* alpha is initialized lazily from the first fed frame. */
}

void hpm_kws_cmd_stream_feed(hpm_kws_cmd_stream_ctx_t *sctx, const float *frame_logits)
{
    const hpm_kws_cmd_ctx_t *ctx = sctx->commands;
    if (ctx == 0 || ctx->num_cmds == 0)
        return;
    if (sctx->frame_index >= HPM_KWS_MODEL_OUT_LEN)
        return; /* same clamp as the batch path */

    float log_denom_t = frame_log_denom(frame_logits, sctx->num_classes);
    int first = (sctx->frame_index == 0);

    for (int i = 0; i < ctx->num_cmds; i++) {
        const hpm_kws_cmd_entry_t *e = &ctx->cmds[i];
        int ext[HPM_KWS_CMD_MAX_EXT_LEN];
        int S = build_ext(e, sctx->blank_idx, ext);
        if (first)
            alpha_init_frame0(sctx->alpha[i], ext, S, frame_logits, log_denom_t);
        else
            alpha_step(sctx->alpha[i], ext, S, frame_logits, log_denom_t, sctx->blank_idx);
    }

    sctx->frame_index++;
}

int hpm_kws_cmd_stream_finish(const hpm_kws_cmd_stream_ctx_t *sctx, hpm_kws_cmd_result_t *result)
{
    result->cmd_id = -1;
    result->log_prob = NEG_INF;
    result->norm_score = NEG_INF;
    result->margin = 0.0f;

    const hpm_kws_cmd_ctx_t *ctx = sctx->commands;
    if (ctx == 0 || ctx->num_cmds == 0 || sctx->frame_index == 0)
        return -1;

    float best_norm = NEG_INF;
    float second_norm = NEG_INF;

    for (int i = 0; i < ctx->num_cmds; i++) {
        const hpm_kws_cmd_entry_t *e = &ctx->cmds[i];
        int S = 2 * e->num_labels + 1;

        float lp = alpha_finish(sctx->alpha[i], S);
        float norm = lp / (float)e->num_labels;

        if (norm > best_norm) {
            second_norm = best_norm;
            best_norm = norm;
            result->cmd_id = e->cmd_id;
            result->log_prob = lp;
            result->norm_score = norm;
        } else if (norm > second_norm) {
            second_norm = norm;
        }
    }

    result->margin = best_norm - second_norm;
    return result->cmd_id;
}
