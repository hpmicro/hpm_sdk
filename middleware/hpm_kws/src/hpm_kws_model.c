/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "hpm_kws_model.h"
#include "hpm_kws_model_data.h"
#include "hpm_kws_ops.h"
#include <string.h>

void hpm_kws_model_reset(hpm_kws_model_ctx_t *ctx)
{
    memset(ctx->lstm1_h, 0, sizeof(ctx->lstm1_h));
    memset(ctx->lstm1_c, 0, sizeof(ctx->lstm1_c));
    memset(ctx->lstm2_h, 0, sizeof(ctx->lstm2_h));
    memset(ctx->lstm2_c, 0, sizeof(ctx->lstm2_c));
    ctx->num_output_frames = 0;
}

const float *hpm_kws_model_run_step(hpm_kws_model_ctx_t *ctx, const float *cnn_frame)
{
    if (ctx->num_output_frames >= HPM_KWS_MODEL_OUT_LEN)
        return (const float *)0;

    hpm_kws_lstm_step_hybrid_transposed_i4(cnn_frame, HPM_KWS_LSTM_1_IN_DIM, hpm_kws_w_lstm_1_kernel_t4, hpm_kws_w_lstm_1_kernel_scale4,
                                           hpm_kws_w_lstm_1_recurrent_t4, hpm_kws_w_lstm_1_recurrent_scale4, hpm_kws_w_lstm_1_bias, HPM_KWS_LSTM_1_UNITS,
                                           ctx->lstm1_h, ctx->lstm1_c, ctx->lstm_scratch);
    hpm_kws_layernorm(ctx->lstm1_h, HPM_KWS_LSTM_LN_1_DIM, hpm_kws_w_lstm_ln_1_gamma, hpm_kws_w_lstm_ln_1_beta, 1e-3f, ctx->ln_buf);

    hpm_kws_lstm_step_hybrid_transposed_i4(ctx->ln_buf, HPM_KWS_LSTM_2_IN_DIM, hpm_kws_w_lstm_2_kernel_t4, hpm_kws_w_lstm_2_kernel_scale4,
                                           hpm_kws_w_lstm_2_recurrent_t4, hpm_kws_w_lstm_2_recurrent_scale4, hpm_kws_w_lstm_2_bias, HPM_KWS_LSTM_2_UNITS,
                                           ctx->lstm2_h, ctx->lstm2_c, ctx->lstm_scratch);
    hpm_kws_layernorm(ctx->lstm2_h, HPM_KWS_LSTM_LN_2_DIM, hpm_kws_w_lstm_ln_2_gamma, hpm_kws_w_lstm_ln_2_beta, 1e-3f, ctx->ln_buf);

    hpm_kws_fc_hybrid_transposed_i16(ctx->ln_buf, HPM_KWS_PROJ_IN, hpm_kws_w_proj_weight_t, hpm_kws_w_proj_weight_scale, hpm_kws_w_proj_bias,
                                     HPM_KWS_PROJ_OUT, ctx->dense_buf);
    hpm_kws_relu_inplace(ctx->dense_buf, HPM_KWS_PROJ_OUT);

    float *out = ctx->logits;
    hpm_kws_fc_hybrid_transposed_i16(ctx->dense_buf, HPM_KWS_OUTPUT_IN, hpm_kws_w_output_weight_t, hpm_kws_w_output_weight_scale, hpm_kws_w_output_bias,
                                     HPM_KWS_OUTPUT_OUT, out);
    ctx->num_output_frames++;
    return out;
}
