/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "hpm_kws_cnn_stream.h"
#include "hpm_kws_model_data.h"
#include <string.h>

/* ------------------------------------------------------------------ */
/*  First convolutional layer                                        */
/* ------------------------------------------------------------------ */
static void conv1_compute(const float buf[][HPM_KWS_FEATURE_DIM], float *out)
{
    int oc, k, ic;
    for (oc = 0; oc < HPM_KWS_CONV1_OUT_CH; oc++)
        out[oc] = hpm_kws_w_conv1_bias[oc];

#if HPM_KWS_QUANTIZED
    for (k = 0; k < HPM_KWS_CONV1_KERNEL; k++) {
        const float *x = buf[k];
        for (ic = 0; ic < HPM_KWS_CONV1_IN_CH; ic++) {
            float xv = x[ic];
            const int8_t *w = &hpm_kws_w_conv1_weight[(k * HPM_KWS_CONV1_IN_CH + ic) * HPM_KWS_CONV1_OUT_CH];
            for (oc = 0; oc < HPM_KWS_CONV1_OUT_CH; oc++)
                out[oc] += xv * (float)w[oc] * hpm_kws_w_conv1_weight_scale;
        }
    }
#else
    for (k = 0; k < HPM_KWS_CONV1_KERNEL; k++) {
        const float *x = buf[k];
        for (ic = 0; ic < HPM_KWS_CONV1_IN_CH; ic++) {
            float xv = x[ic];
            const float *w = &hpm_kws_w_conv1_weight[(k * HPM_KWS_CONV1_IN_CH + ic) * HPM_KWS_CONV1_OUT_CH];
            for (oc = 0; oc < HPM_KWS_CONV1_OUT_CH; oc++)
                out[oc] += xv * w[oc];
        }
    }
#endif

    for (oc = 0; oc < HPM_KWS_CONV1_OUT_CH; oc++)
        if (out[oc] < 0.0f)
            out[oc] = 0.0f;
}

/* ------------------------------------------------------------------ */
/*  SepConv single-frame: depthwise + pointwise + residual + ReLU     */
/* ------------------------------------------------------------------ */

/* weight descriptor passed to the generic sepconv compute */
typedef struct {
    const void *dw_w;
    const float *dw_scale;
    const void *pw_w;
    const float *pw_scale;
    const float *pw_bias;
    int has_res;
} sepconv_weights_t;

static void sepconv_compute(const hpm_kws_sepconv_stream_t *st, const sepconv_weights_t *w, float *out)
{
    int c, ki, oc, ic;
    int k = st->kernel;
    int ch = HPM_KWS_CNN_OUT_CH;
    float dw_out[HPM_KWS_CNN_OUT_CH];

#if HPM_KWS_QUANTIZED
    const int8_t *dw8 = (const int8_t *)w->dw_w;
    for (c = 0; c < ch; c++) {
        float sum = 0;
        for (ki = 0; ki < k; ki++)
            sum += st->buf[ki][c] * (float)dw8[ki * ch + c] * (*w->dw_scale);
        dw_out[c] = sum;
    }
    const int8_t *pw8 = (const int8_t *)w->pw_w;
    for (oc = 0; oc < ch; oc++)
        out[oc] = w->pw_bias[oc];
    for (ic = 0; ic < ch; ic++) {
        float xv = dw_out[ic];
        const int8_t *wr = &pw8[ic * ch];
        for (oc = 0; oc < ch; oc++)
            out[oc] += xv * (float)wr[oc] * (*w->pw_scale);
    }
#else
    const float *dwf = (const float *)w->dw_w;
    for (c = 0; c < ch; c++) {
        float sum = 0;
        for (ki = 0; ki < k; ki++)
            sum += st->buf[ki][c] * dwf[ki * ch + c];
        dw_out[c] = sum;
    }
    const float *pwf = (const float *)w->pw_w;
    for (oc = 0; oc < ch; oc++)
        out[oc] = w->pw_bias[oc];
    for (ic = 0; ic < ch; ic++) {
        float xv = dw_out[ic];
        const float *wr = &pwf[ic * ch];
        for (oc = 0; oc < ch; oc++)
            out[oc] += xv * wr[oc];
    }
#endif

    if (w->has_res) {
        const float *center = st->buf[st->pad];
        for (c = 0; c < ch; c++)
            out[c] += center[c];
    }
    for (c = 0; c < ch; c++)
        if (out[c] < 0.0f)
            out[c] = 0.0f;
}

/* ------------------------------------------------------------------ */
/*  Weight table — order: SepConv2, 3, 4, 5                           */
/* ------------------------------------------------------------------ */
static const sepconv_weights_t s_sep_weights[HPM_KWS_CNN_STREAM_NUM_SEPCONV] = {
    { hpm_kws_w_sep_conv2_dw, &hpm_kws_w_sep_conv2_dw_scale, hpm_kws_w_sep_conv2_pw, &hpm_kws_w_sep_conv2_pw_scale, hpm_kws_w_sep_conv2_bias,
      HPM_KWS_SEP_CONV2_RES },
    { hpm_kws_w_sep_conv3_dw, &hpm_kws_w_sep_conv3_dw_scale, hpm_kws_w_sep_conv3_pw, &hpm_kws_w_sep_conv3_pw_scale, hpm_kws_w_sep_conv3_bias,
      HPM_KWS_SEP_CONV3_RES },
    { hpm_kws_w_sep_conv4_dw, &hpm_kws_w_sep_conv4_dw_scale, hpm_kws_w_sep_conv4_pw, &hpm_kws_w_sep_conv4_pw_scale, hpm_kws_w_sep_conv4_bias,
      HPM_KWS_SEP_CONV4_RES },
    { hpm_kws_w_sep_conv5_dw, &hpm_kws_w_sep_conv5_dw_scale, hpm_kws_w_sep_conv5_pw, &hpm_kws_w_sep_conv5_pw_scale, hpm_kws_w_sep_conv5_bias,
      HPM_KWS_SEP_CONV5_RES },
};

/* ------------------------------------------------------------------ */
/*  SepConv shift-buffer push                                         */
/* ------------------------------------------------------------------ */
static int sepconv_push(hpm_kws_sepconv_stream_t *st, const float *frame, const sepconv_weights_t *w, float *out)
{
    int k = st->kernel;
    int ch = HPM_KWS_CNN_OUT_CH;

    /* shift left by 1, insert new frame at right end */
    if (k > 1)
        memmove(&st->buf[0][0], &st->buf[1][0], (k - 1) * ch * sizeof(float));
    memcpy(&st->buf[k - 1][0], frame, ch * sizeof(float));
    st->count++;

    if (st->count < st->pad + 1)
        return 0;

    sepconv_compute(st, w, out);
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Pipeline: push Conv1 output through SepConv2..5                   */
/*  Returns 1 if a final CNN output was produced.                     */
/* ------------------------------------------------------------------ */
static int pipeline_push(hpm_kws_cnn_stream_ctx_t *ctx, const float *conv1_frame, float *cnn_out)
{
    float tmp_a[HPM_KWS_CNN_OUT_CH];
    float tmp_b[HPM_KWS_CNN_OUT_CH];
    const float *cur = conv1_frame;
    float *dst;
    int i;

    for (i = 0; i < HPM_KWS_CNN_STREAM_NUM_SEPCONV; i++) {
        dst = (i & 1) ? tmp_b : tmp_a;
        if (!sepconv_push(&ctx->sep[i], cur, &s_sep_weights[i], dst))
            return 0;
        cur = dst;
    }
    memcpy(cnn_out, cur, HPM_KWS_CNN_OUT_CH * sizeof(float));
    ctx->total_cnn_out++;
    return 1;
}

/* Propagate the remaining frames through the downstream layers. */
static int flush_push_from_layer(hpm_kws_cnn_stream_ctx_t *ctx, int start_layer, const float *frame, float *cnn_out)
{
    float tmp_a[HPM_KWS_CNN_OUT_CH];
    float tmp_b[HPM_KWS_CNN_OUT_CH];
    const float *cur = frame;
    float *dst;
    int i;

    for (i = start_layer; i < HPM_KWS_CNN_STREAM_NUM_SEPCONV; i++) {
        dst = (i & 1) ? tmp_b : tmp_a;
        if (!sepconv_push(&ctx->sep[i], cur, &s_sep_weights[i], dst))
            return 0;
        cur = dst;
    }
    memcpy(cnn_out, cur, HPM_KWS_CNN_OUT_CH * sizeof(float));
    ctx->total_cnn_out++;
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Stream processing                                                 */
/* ------------------------------------------------------------------ */

void hpm_kws_cnn_stream_reset(hpm_kws_cnn_stream_ctx_t *ctx)
{
    static const int kernels[HPM_KWS_CNN_STREAM_NUM_SEPCONV] = { HPM_KWS_SEP_CONV2_KERNEL, HPM_KWS_SEP_CONV3_KERNEL, HPM_KWS_SEP_CONV4_KERNEL,
                                                                 HPM_KWS_SEP_CONV5_KERNEL };
    int i;

    memset(ctx, 0, sizeof(*ctx));
    for (i = 0; i < HPM_KWS_CNN_STREAM_NUM_SEPCONV; i++) {
        ctx->sep[i].kernel = kernels[i];
        ctx->sep[i].pad = kernels[i] / 2;
    }
}

int hpm_kws_cnn_stream_push_feature(hpm_kws_cnn_stream_ctx_t *ctx, const float *feature, float *cnn_out)
{
    /* Accumulate into Conv1 window */
    memcpy(ctx->conv1_buf[ctx->conv1_pos], feature, HPM_KWS_FEATURE_DIM * sizeof(float));
    ctx->conv1_pos++;
    ctx->total_feat_in++;

    if (ctx->conv1_pos < HPM_KWS_CONV1_KERNEL)
        return 0;

    /* Window full — compute Conv1 output */
    float conv1_out[HPM_KWS_CNN_OUT_CH];
    conv1_compute(ctx->conv1_buf, conv1_out);

    /* Keep last frame for overlap (stride=2, kernel=3 => overlap 1) */
    memcpy(ctx->conv1_buf[0], ctx->conv1_buf[HPM_KWS_CONV1_KERNEL - 1], HPM_KWS_FEATURE_DIM * sizeof(float));
    ctx->conv1_pos = 1;

    return pipeline_push(ctx, conv1_out, cnn_out);
}

int hpm_kws_cnn_stream_flush(hpm_kws_cnn_stream_ctx_t *ctx, float *out_buf, int max_frames)
{
    static const int layer_pads[HPM_KWS_CNN_STREAM_NUM_SEPCONV] = { HPM_KWS_SEP_CONV2_KERNEL / 2, HPM_KWS_SEP_CONV3_KERNEL / 2, HPM_KWS_SEP_CONV4_KERNEL / 2,
                                                                    HPM_KWS_SEP_CONV5_KERNEL / 2 };
    float zero_feat[HPM_KWS_FEATURE_DIM];
    float zero_ch[HPM_KWS_CNN_OUT_CH];
    float cnn_out[HPM_KWS_CNN_OUT_CH];
    int count = 0;
    int i, p;

    if (ctx->total_feat_in == 0) {
        return 0;
    }

    memset(zero_feat, 0, sizeof(zero_feat));
    memset(zero_ch, 0, sizeof(zero_ch));

    /* Phase 1: flush Conv1 with zero features to emit last Conv1 output */
    while (ctx->conv1_pos > 0 && ctx->conv1_pos < HPM_KWS_CONV1_KERNEL) {
        memset(ctx->conv1_buf[ctx->conv1_pos], 0, HPM_KWS_FEATURE_DIM * sizeof(float));
        ctx->conv1_pos++;
        if (ctx->conv1_pos == HPM_KWS_CONV1_KERNEL) {
            float conv1_out[HPM_KWS_CNN_OUT_CH];
            conv1_compute(ctx->conv1_buf, conv1_out);
            ctx->conv1_pos = 0;
            if (pipeline_push(ctx, conv1_out, cnn_out) && count < max_frames) {
                memcpy(&out_buf[count * HPM_KWS_CNN_OUT_CH], cnn_out, HPM_KWS_CNN_OUT_CH * sizeof(float));
                count++;
            }
        }
    }

    /* Apply right padding to each layer. */
    for (i = 0; i < HPM_KWS_CNN_STREAM_NUM_SEPCONV; i++) {
        for (p = 0; p < layer_pads[i]; p++) {
            if (flush_push_from_layer(ctx, i, zero_ch, cnn_out) && count < max_frames) {
                memcpy(&out_buf[count * HPM_KWS_CNN_OUT_CH], cnn_out, HPM_KWS_CNN_OUT_CH * sizeof(float));
                count++;
            }
        }
    }

    return count;
}
