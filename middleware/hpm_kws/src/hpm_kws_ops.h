/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */
/*
 * Neural network operators for HPM KWS C inference.
 * Supports float32 and int8-weight-float-activation hybrid.
 */
#ifndef HPM_KWS_OPS_H
#define HPM_KWS_OPS_H

#include "hpm_kws_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * ---- Conv1D (with BN folded) ----
 * input:  [T_in, in_ch]
 * weight: [kernel, in_ch, out_ch] (row-major)
 * bias:   [out_ch]
 * output: [T_out, out_ch]  where T_out = ceil(T_in / stride) for 'same' padding
 * Scratch must be >= out_ch floats.
 */
void hpm_kws_conv1d_f32(const float *input, int T_in, int in_ch, const float *weight, const float *bias, int kernel, int out_ch, int stride, float *output,
                        float *scratch);

/* Int8 weight variant */
void hpm_kws_conv1d_hybrid(const float *input, int T_in, int in_ch, const int8_t *weight, float weight_scale, const float *bias, int kernel, int out_ch,
                           int stride, float *output, float *scratch);

/*
 * ---- Depthwise Conv1D ----
 * input:  [T, ch]
 * weight: [kernel, ch] (row-major)
 * output: [T, ch]  same padding, stride=1
 */
void hpm_kws_depthwise_conv1d_f32(const float *input, int T, int ch, const float *weight, int kernel, float *output);

void hpm_kws_depthwise_conv1d_hybrid(const float *input, int T, int ch, const int8_t *weight, float weight_scale, int kernel, float *output);

/*
 * ---- Pointwise Conv1D (1x1) ----
 * input:  [T, in_ch]
 * weight: [in_ch, out_ch]
 * bias:   [out_ch]
 * output: [T, out_ch]
 */
void hpm_kws_pointwise_conv1d_f32(const float *input, int T, int in_ch, const float *weight, const float *bias, int out_ch, float *output);

void hpm_kws_pointwise_conv1d_hybrid(const float *input, int T, int in_ch, const int8_t *weight, float weight_scale, const float *bias, int out_ch,
                                     float *output);

/*
 * ---- Fully Connected ----
 * input:  [in_dim]
 * weight: [in_dim, out_dim] (row-major)
 * bias:   [out_dim]
 * output: [out_dim]
 */
void hpm_kws_fc_f32(const float *input, int in_dim, const float *weight, const float *bias, int out_dim, float *output);

void hpm_kws_fc_hybrid(const float *input, int in_dim, const int8_t *weight, float weight_scale, const float *bias, int out_dim, float *output);

void hpm_kws_fc_hybrid_transposed(const float *input, int in_dim, const int8_t *weight_T, float weight_scale, const float *bias, int out_dim, float *output);

/* The input dimension is at most 512. */
void hpm_kws_fc_hybrid_transposed_i16(const float *input, int in_dim, const int8_t *weight_T, float weight_scale, const float *bias, int out_dim,
                                      float *output);

/*
 * ---- Layer Normalization ----
 * input:  [dim]
 * gamma:  [dim]
 * beta:   [dim]
 * output: [dim]
 * eps: typically 1e-5 or 1e-6
 */
void hpm_kws_layernorm(const float *input, int dim, const float *gamma, const float *beta, float eps, float *output);

/* ---- ReLU (in-place) ---- */
void hpm_kws_relu_inplace(float *data, int n);

/* ---- Element-wise Add ---- */
void hpm_kws_add(const float *a, const float *b, int n, float *out);

/*
 * ---- LSTM single step ----
 * Performs one timestep of LSTM:
 * gates = kernel @ x + recurrent @ h + bias
 * i,f,g,o = sigmoid,sigmoid,tanh,sigmoid(gates split by units)
 * c_new = f*c + i*g
 * h_new = o*tanh(c_new)
 *
 * kernel:    [input_dim, 4*units]
 * recurrent: [units, 4*units]
 * bias:      [4*units]
 * x:         [input_dim]
 * h:         [units] (in/out)
 * c:         [units] (in/out)
 * scratch:   [4*units] temp buffer for gate values
 */
void hpm_kws_lstm_step_f32(const float *x, int input_dim, const float *kernel, const float *recurrent, const float *bias, int units, float *h, float *c,
                           float *scratch);

void hpm_kws_lstm_step_hybrid(const float *x, int input_dim, const int8_t *kernel, float kernel_scale, const int8_t *recurrent, float recurrent_scale,
                              const float *bias, int units, float *h, float *c, float *scratch);

void hpm_kws_lstm_step_hybrid_transposed(const float *x, int input_dim, const int8_t *kernel_T, float kernel_scale, const int8_t *recurrent_T,
                                         float recurrent_scale, const float *bias, int units, float *h, float *c, float *scratch);

/* Input and recurrent dimensions are even. */
void hpm_kws_lstm_step_hybrid_transposed_i4(const float *x, int input_dim, const uint8_t *kernel_T4, const float *kernel_scale, const uint8_t *recurrent_T4,
                                            const float *recurrent_scale, const float *bias, int units, float *h, float *c, float *scratch);

#ifdef __cplusplus
}
#endif

#endif /* HPM_KWS_OPS_H */
