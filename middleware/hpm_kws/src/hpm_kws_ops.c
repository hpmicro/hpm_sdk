/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "hpm_kws_ops.h"
#include "hpm_kws_math.h"
#include <string.h>

/* ---- Conv1D float32 (same padding, arbitrary stride) ---- */
void hpm_kws_conv1d_f32(const float *input, int T_in, int in_ch, const float *weight, const float *bias, int kernel, int out_ch, int stride, float *output,
                        float *scratch)
{
    (void)scratch;
    int T_out = (T_in + stride - 1) / stride;
    /* Split padding between the left and right edges. */
    int total_pad = (T_out - 1) * stride + kernel - T_in;
    if (total_pad < 0)
        total_pad = 0;
    int pad_left = total_pad / 2;

    for (int t = 0; t < T_out; t++) {
        /* Init with bias */
        for (int oc = 0; oc < out_ch; oc++)
            output[t * out_ch + oc] = bias[oc];

        int t_start = t * stride - pad_left;
        for (int k = 0; k < kernel; k++) {
            int ti = t_start + k;
            if (ti < 0 || ti >= T_in)
                continue;
            const float *inp = &input[ti * in_ch];
            /* weight layout: [kernel, in_ch, out_ch] */
            const float *w = &weight[(k * in_ch) * out_ch];
            for (int ic = 0; ic < in_ch; ic++) {
                float x = inp[ic];
                const float *wrow = &w[ic * out_ch];
                for (int oc = 0; oc < out_ch; oc++)
                    output[t * out_ch + oc] += x * wrow[oc];
            }
        }
    }
}

void hpm_kws_conv1d_hybrid(const float *input, int T_in, int in_ch, const int8_t *weight, float weight_scale, const float *bias, int kernel, int out_ch,
                           int stride, float *output, float *scratch)
{
    (void)scratch;
    int T_out = (T_in + stride - 1) / stride;
    int total_pad = (T_out - 1) * stride + kernel - T_in;
    if (total_pad < 0)
        total_pad = 0;
    int pad_left = total_pad / 2;

    for (int t = 0; t < T_out; t++) {
        for (int oc = 0; oc < out_ch; oc++)
            output[t * out_ch + oc] = bias[oc];

        int t_start = t * stride - pad_left;
        for (int k = 0; k < kernel; k++) {
            int ti = t_start + k;
            if (ti < 0 || ti >= T_in)
                continue;
            const float *inp = &input[ti * in_ch];
            const int8_t *w = &weight[(k * in_ch) * out_ch];
            for (int ic = 0; ic < in_ch; ic++) {
                float x = inp[ic];
                const int8_t *wrow = &w[ic * out_ch];
                for (int oc = 0; oc < out_ch; oc++)
                    output[t * out_ch + oc] += x * (float)wrow[oc] * weight_scale;
            }
        }
    }
}

/* ---- Depthwise Conv1D (same padding, stride=1) ---- */
void hpm_kws_depthwise_conv1d_f32(const float *input, int T, int ch, const float *weight, int kernel, float *output)
{
    int pad = kernel / 2;
    for (int t = 0; t < T; t++) {
        for (int c = 0; c < ch; c++) {
            float sum = 0.0f;
            for (int k = 0; k < kernel; k++) {
                int ti = t + k - pad;
                if (ti >= 0 && ti < T)
                    sum += input[ti * ch + c] * weight[k * ch + c];
            }
            output[t * ch + c] = sum;
        }
    }
}

void hpm_kws_depthwise_conv1d_hybrid(const float *input, int T, int ch, const int8_t *weight, float weight_scale, int kernel, float *output)
{
    int pad = kernel / 2;
    for (int t = 0; t < T; t++) {
        for (int c = 0; c < ch; c++) {
            float sum = 0.0f;
            for (int k = 0; k < kernel; k++) {
                int ti = t + k - pad;
                if (ti >= 0 && ti < T)
                    sum += input[ti * ch + c] * (float)weight[k * ch + c] * weight_scale;
            }
            output[t * ch + c] = sum;
        }
    }
}

/* ---- Pointwise Conv1D (1x1) ---- */
void hpm_kws_pointwise_conv1d_f32(const float *input, int T, int in_ch, const float *weight, const float *bias, int out_ch, float *output)
{
    for (int t = 0; t < T; t++) {
        const float *x = &input[t * in_ch];
        float *y = &output[t * out_ch];
        for (int oc = 0; oc < out_ch; oc++)
            y[oc] = bias[oc];
        for (int ic = 0; ic < in_ch; ic++) {
            float xv = x[ic];
            const float *w = &weight[ic * out_ch];
            for (int oc = 0; oc < out_ch; oc++)
                y[oc] += xv * w[oc];
        }
    }
}

void hpm_kws_pointwise_conv1d_hybrid(const float *input, int T, int in_ch, const int8_t *weight, float weight_scale, const float *bias, int out_ch,
                                     float *output)
{
    for (int t = 0; t < T; t++) {
        const float *x = &input[t * in_ch];
        float *y = &output[t * out_ch];
        for (int oc = 0; oc < out_ch; oc++)
            y[oc] = bias[oc];
        for (int ic = 0; ic < in_ch; ic++) {
            float xv = x[ic];
            const int8_t *w = &weight[ic * out_ch];
            for (int oc = 0; oc < out_ch; oc++)
                y[oc] += xv * (float)w[oc] * weight_scale;
        }
    }
}

/* ---- Fully Connected ---- */
void hpm_kws_fc_f32(const float *input, int in_dim, const float *weight, const float *bias, int out_dim, float *output)
{
    for (int o = 0; o < out_dim; o++)
        output[o] = bias[o];
    for (int i = 0; i < in_dim; i++) {
        float x = input[i];
        const float *w = &weight[i * out_dim];
        for (int o = 0; o < out_dim; o++)
            output[o] += x * w[o];
    }
}

void hpm_kws_fc_hybrid(const float *input, int in_dim, const int8_t *weight, float weight_scale, const float *bias, int out_dim, float *output)
{
    for (int o = 0; o < out_dim; o++)
        output[o] = bias[o];
    for (int i = 0; i < in_dim; i++) {
        float x = input[i];
        const int8_t *w = &weight[i * out_dim];
        for (int o = 0; o < out_dim; o++)
            output[o] += x * (float)w[o] * weight_scale;
    }
}

void hpm_kws_fc_hybrid_transposed(const float *input, int in_dim, const int8_t *weight_T, float weight_scale, const float *bias, int out_dim, float *output)
{
    for (int o = 0; o < out_dim; o++) {
        float acc = bias[o];
        const int8_t *w = &weight_T[o * in_dim];
        for (int i = 0; i < in_dim; i++)
            acc += input[i] * (float)w[i] * weight_scale;
        output[o] = acc;
    }
}

/* ---- Layer Normalization ---- */
void hpm_kws_layernorm(const float *input, int dim, const float *gamma, const float *beta, float eps, float *output)
{
    float mean = 0.0f;
    for (int i = 0; i < dim; i++)
        mean += input[i];
    mean /= (float)dim;

    float var = 0.0f;
    for (int i = 0; i < dim; i++) {
        float d = input[i] - mean;
        var += d * d;
    }
    var /= (float)dim;
    float inv_std = 1.0f / sqrtf(var + eps);

    for (int i = 0; i < dim; i++)
        output[i] = (input[i] - mean) * inv_std * gamma[i] + beta[i];
}

/* ---- ReLU in-place ---- */
void hpm_kws_relu_inplace(float *data, int n)
{
    for (int i = 0; i < n; i++)
        if (data[i] < 0.0f)
            data[i] = 0.0f;
}

/* ---- Element-wise add ---- */
void hpm_kws_add(const float *a, const float *b, int n, float *out)
{
    for (int i = 0; i < n; i++)
        out[i] = a[i] + b[i];
}

/* Gate order: input, forget, cell, output. */
void hpm_kws_lstm_step_f32(const float *x, int input_dim, const float *kernel, const float *recurrent, const float *bias, int units, float *h, float *c,
                           float *scratch)
{
    int g4 = 4 * units;
    /* gates = bias */
    for (int j = 0; j < g4; j++)
        scratch[j] = bias[j];
    /* += kernel @ x */
    for (int i = 0; i < input_dim; i++) {
        float xv = x[i];
        const float *w = &kernel[i * g4];
        for (int j = 0; j < g4; j++)
            scratch[j] += xv * w[j];
    }
    /* += recurrent @ h */
    for (int i = 0; i < units; i++) {
        float hv = h[i];
        const float *w = &recurrent[i * g4];
        for (int j = 0; j < g4; j++)
            scratch[j] += hv * w[j];
    }
    /* Apply gate activations and update state */
    for (int i = 0; i < units; i++) {
        float ig = hpm_kws_sigmoidf(scratch[i]);             /* input gate */
        float fg = hpm_kws_sigmoidf(scratch[units + i]);     /* forget gate */
        float cg = hpm_kws_tanhf(scratch[2 * units + i]);    /* cell candidate */
        float og = hpm_kws_sigmoidf(scratch[3 * units + i]); /* output gate */
        c[i] = fg * c[i] + ig * cg;
        h[i] = og * hpm_kws_tanhf(c[i]);
    }
}

void hpm_kws_lstm_step_hybrid(const float *x, int input_dim, const int8_t *kernel, float kernel_scale, const int8_t *recurrent, float recurrent_scale,
                              const float *bias, int units, float *h, float *c, float *scratch)
{
    int g4 = 4 * units;
    for (int j = 0; j < g4; j++)
        scratch[j] = bias[j];
    for (int i = 0; i < input_dim; i++) {
        float xv = x[i];
        const int8_t *w = &kernel[i * g4];
        for (int j = 0; j < g4; j++)
            scratch[j] += xv * (float)w[j] * kernel_scale;
    }
    for (int i = 0; i < units; i++) {
        float hv = h[i];
        const int8_t *w = &recurrent[i * g4];
        for (int j = 0; j < g4; j++)
            scratch[j] += hv * (float)w[j] * recurrent_scale;
    }
    for (int i = 0; i < units; i++) {
        float ig = hpm_kws_sigmoidf(scratch[i]);
        float fg = hpm_kws_sigmoidf(scratch[units + i]);
        float cg = hpm_kws_tanhf(scratch[2 * units + i]);
        float og = hpm_kws_sigmoidf(scratch[3 * units + i]);
        c[i] = fg * c[i] + ig * cg;
        h[i] = og * hpm_kws_tanhf(c[i]);
    }
}

/* Sign-extend a packed 4-bit two's-complement code to a signed int. */
#define HPM_KWS_I4_LO(b) (((int8_t)((uint8_t)(b) << 4)) >> 4)
#define HPM_KWS_I4_HI(b) (((int8_t)((uint8_t)(b) & 0xF0u)) >> 4)

#define HPM_KWS_LSTM_I4_MAX_DIM 512
#define HPM_KWS_LSTM_I4_QMAX    32767.0f /* int16 full scale */

/* Round a float to int16, saturating to [-32767, 32767]. */
static inline int16_t hpm_kws_q_i16(float v)
{
    int q = (int)(v + (v >= 0.0f ? 0.5f : -0.5f));
    if (q > 32767)
        q = 32767;
    else if (q < -32767)
        q = -32767;
    return (int16_t)q;
}

#if (defined(HPM_KWS_USE_DSP_MAC) && defined(__riscv))
#define HPM_KWS_DSP_DOT 1
#endif

#ifdef HPM_KWS_DSP_DOT

static inline int32_t hpm_kws_dsp_kmada(int32_t acc, uint32_t a, uint32_t b)
{
    __asm__("kmada %0, %1, %2" : "+r"(acc) : "r"(a), "r"(b));
    return acc;
}
static inline uint32_t hpm_kws_dsp_sunpkd810(uint32_t a)
{
    uint32_t r;
    __asm__("sunpkd810 %0, %1" : "=r"(r) : "r"(a));
    return r;
}
static inline uint32_t hpm_kws_dsp_sunpkd832(uint32_t a)
{
    uint32_t r;
    __asm__("sunpkd832 %0, %1" : "=r"(r) : "r"(a));
    return r;
}
static inline uint32_t hpm_kws_dsp_srai8(uint32_t a, const int s)
{
    uint32_t r;
    __asm__("srai8 %0, %1, %2" : "=r"(r) : "r"(a), "i"(s));
    return r;
}
static inline uint32_t hpm_kws_dsp_slli8(uint32_t a, const int s)
{
    uint32_t r;
    __asm__("slli8 %0, %1, %2" : "=r"(r) : "r"(a), "i"(s));
    return r;
}

/*
 * Dot product of int16 activations (split into even qe[i]=q[2i] and odd
 * qo[i]=q[2i+1] lanes) with packed int4 weights, `half` weight bytes (= 2*half
 * activations). q is the un-split activation array used for the <4 tail.
 */
static inline int32_t hpm_kws_dsp_dot_i4(const int16_t *qe, const int16_t *qo, const int16_t *q, const uint8_t *w, int half)
{
    int32_t a0 = 0, a1 = 0;
    int i = 0;
    for (; i + 4 <= half; i += 4) {
        uint32_t W = *(const uint32_t *)&w[i];                        /* 4 bytes = 8 int4 */
        uint32_t lo8 = hpm_kws_dsp_srai8(hpm_kws_dsp_slli8(W, 4), 4); /* low nibbles, sext */
        uint32_t hi8 = hpm_kws_dsp_srai8(W, 4);                       /* high nibbles, sext */
        uint32_t lo01 = hpm_kws_dsp_sunpkd810(lo8), lo23 = hpm_kws_dsp_sunpkd832(lo8);
        uint32_t hi01 = hpm_kws_dsp_sunpkd810(hi8), hi23 = hpm_kws_dsp_sunpkd832(hi8);
        uint32_t e01 = *(const uint32_t *)&qe[i];
        uint32_t e23 = *(const uint32_t *)&qe[i + 2];
        uint32_t o01 = *(const uint32_t *)&qo[i];
        uint32_t o23 = *(const uint32_t *)&qo[i + 2];
        a0 = hpm_kws_dsp_kmada(a0, e01, lo01); /* even lanes x low nibbles  */
        a1 = hpm_kws_dsp_kmada(a1, e23, lo23);
        a0 = hpm_kws_dsp_kmada(a0, o01, hi01); /* odd  lanes x high nibbles */
        a1 = hpm_kws_dsp_kmada(a1, o23, hi23);
    }
    int32_t a = a0 + a1;
    for (; i < half; i++) {
        uint8_t b = w[i];
        a += (int32_t)q[2 * i] * HPM_KWS_I4_LO(b) + (int32_t)q[2 * i + 1] * HPM_KWS_I4_HI(b);
    }
    return a;
}
#endif /* HPM_KWS_DSP_DOT */

void hpm_kws_lstm_step_hybrid_transposed_i4(const float *x, int input_dim, const uint8_t *kernel_T4, const float *kernel_scale, const uint8_t *recurrent_T4,
                                            const float *recurrent_scale, const float *bias, int units, float *h, float *c, float *scratch)
{
    int g4 = 4 * units;
    int in_half = input_dim >> 1;
    int un_half = units >> 1;

    int16_t xq[HPM_KWS_LSTM_I4_MAX_DIM];
    int16_t hq[HPM_KWS_LSTM_I4_MAX_DIM];

    /* Per-step symmetric quantization scales for the activations. */
    float xmax = 0.0f, hmax = 0.0f;
    for (int i = 0; i < input_dim; i++) {
        float a = hpm_kws_absf(x[i]);
        if (a > xmax)
            xmax = a;
    }
    for (int i = 0; i < units; i++) {
        float a = hpm_kws_absf(h[i]);
        if (a > hmax)
            hmax = a;
    }
    const float qmax = HPM_KWS_LSTM_I4_QMAX;
    float x_to_q = (xmax > 0.0f) ? (qmax / xmax) : 0.0f;
    float h_to_q = (hmax > 0.0f) ? (qmax / hmax) : 0.0f;
    float x_dq = (xmax > 0.0f) ? (xmax / qmax) : 0.0f; /* int sum -> float */
    float h_dq = (hmax > 0.0f) ? (hmax / qmax) : 0.0f;
    for (int i = 0; i < input_dim; i++)
        xq[i] = hpm_kws_q_i16(x[i] * x_to_q);
    for (int i = 0; i < units; i++)
        hq[i] = hpm_kws_q_i16(h[i] * h_to_q);

#ifdef HPM_KWS_DSP_DOT

    /*
     * Even/odd lane split of the int16 activations (built once per step):
     * KMADA pairs even activations with the low nibbles and odd with the
     * high nibbles. 4-byte aligned so the dot helper can word-load.
     */
    int16_t xqe[HPM_KWS_LSTM_I4_MAX_DIM / 2] __attribute__((aligned(4)));
    int16_t xqo[HPM_KWS_LSTM_I4_MAX_DIM / 2] __attribute__((aligned(4)));
    int16_t hqe[HPM_KWS_LSTM_I4_MAX_DIM / 2] __attribute__((aligned(4)));
    int16_t hqo[HPM_KWS_LSTM_I4_MAX_DIM / 2] __attribute__((aligned(4)));
    for (int i = 0; i < in_half; i++) {
        xqe[i] = xq[2 * i];
        xqo[i] = xq[2 * i + 1];
    }
    for (int i = 0; i < un_half; i++) {
        hqe[i] = hq[2 * i];
        hqo[i] = hq[2 * i + 1];
    }
    for (int j = 0; j < g4; j++) {
        int32_t ik = hpm_kws_dsp_dot_i4(xqe, xqo, xq, &kernel_T4[j * in_half], in_half);
        int32_t ir = hpm_kws_dsp_dot_i4(hqe, hqo, hq, &recurrent_T4[j * un_half], un_half);
        scratch[j] = bias[j] + (float)ik * (x_dq * kernel_scale[j]) + (float)ir * (h_dq * recurrent_scale[j]);
    }
#else
    for (int j = 0; j < g4; j++) {
        /* Accumulate four groups of packed weights. */
        const uint8_t *wk = &kernel_T4[j * in_half];
        int32_t k0 = 0, k1 = 0, k2 = 0, k3 = 0;
        int i = 0;
        for (; i + 4 <= in_half; i += 4) {
            const int16_t *xp = &xq[2 * i];
            uint8_t b0 = wk[i], b1 = wk[i + 1], b2 = wk[i + 2], b3 = wk[i + 3];
            k0 += (int32_t)xp[0] * HPM_KWS_I4_LO(b0) + (int32_t)xp[1] * HPM_KWS_I4_HI(b0);
            k1 += (int32_t)xp[2] * HPM_KWS_I4_LO(b1) + (int32_t)xp[3] * HPM_KWS_I4_HI(b1);
            k2 += (int32_t)xp[4] * HPM_KWS_I4_LO(b2) + (int32_t)xp[5] * HPM_KWS_I4_HI(b2);
            k3 += (int32_t)xp[6] * HPM_KWS_I4_LO(b3) + (int32_t)xp[7] * HPM_KWS_I4_HI(b3);
        }
        for (; i < in_half; i++) {
            uint8_t b = wk[i];
            k0 += (int32_t)xq[2 * i] * HPM_KWS_I4_LO(b) + (int32_t)xq[2 * i + 1] * HPM_KWS_I4_HI(b);
        }
        int32_t ik = (k0 + k1) + (k2 + k3);

        const uint8_t *wr = &recurrent_T4[j * un_half];
        int32_t r0 = 0, r1 = 0, r2 = 0, r3 = 0;
        i = 0;
        for (; i + 4 <= un_half; i += 4) {
            const int16_t *hp = &hq[2 * i];
            uint8_t b0 = wr[i], b1 = wr[i + 1], b2 = wr[i + 2], b3 = wr[i + 3];
            r0 += (int32_t)hp[0] * HPM_KWS_I4_LO(b0) + (int32_t)hp[1] * HPM_KWS_I4_HI(b0);
            r1 += (int32_t)hp[2] * HPM_KWS_I4_LO(b1) + (int32_t)hp[3] * HPM_KWS_I4_HI(b1);
            r2 += (int32_t)hp[4] * HPM_KWS_I4_LO(b2) + (int32_t)hp[5] * HPM_KWS_I4_HI(b2);
            r3 += (int32_t)hp[6] * HPM_KWS_I4_LO(b3) + (int32_t)hp[7] * HPM_KWS_I4_HI(b3);
        }
        for (; i < un_half; i++) {
            uint8_t b = wr[i];
            r0 += (int32_t)hq[2 * i] * HPM_KWS_I4_LO(b) + (int32_t)hq[2 * i + 1] * HPM_KWS_I4_HI(b);
        }
        int32_t ir = (r0 + r1) + (r2 + r3);

        scratch[j] = bias[j] + (float)ik * (x_dq * kernel_scale[j]) + (float)ir * (h_dq * recurrent_scale[j]);
    }
#endif
    for (int i = 0; i < units; i++) {
        float ig = hpm_kws_sigmoidf(scratch[i]);
        float fg = hpm_kws_sigmoidf(scratch[units + i]);
        float cg = hpm_kws_tanhf(scratch[2 * units + i]);
        float og = hpm_kws_sigmoidf(scratch[3 * units + i]);
        c[i] = fg * c[i] + ig * cg;
        h[i] = og * hpm_kws_tanhf(c[i]);
    }
}

#define HPM_KWS_FC_I16_MAX_DIM 512
void hpm_kws_fc_hybrid_transposed_i16(const float *input, int in_dim, const int8_t *weight_T, float weight_scale, const float *bias, int out_dim, float *output)
{
    int16_t xq[HPM_KWS_FC_I16_MAX_DIM];

    float amax = 0.0f;
    for (int i = 0; i < in_dim; i++) {
        float a = hpm_kws_absf(input[i]);
        if (a > amax)
            amax = a;
    }
    float to_q = (amax > 0.0f) ? (HPM_KWS_LSTM_I4_QMAX / amax) : 0.0f;
    float dq = (amax > 0.0f) ? (amax / HPM_KWS_LSTM_I4_QMAX) : 0.0f;
    for (int i = 0; i < in_dim; i++)
        xq[i] = hpm_kws_q_i16(input[i] * to_q);

    float out_scale = dq * weight_scale;
    for (int o = 0; o < out_dim; o++) {
        const int8_t *w = &weight_T[o * in_dim];
        int32_t acc = 0;
        for (int i = 0; i < in_dim; i++)
            acc += (int32_t)xq[i] * (int32_t)w[i];
        output[o] = bias[o] + (float)acc * out_scale;
    }
}

void hpm_kws_lstm_step_hybrid_transposed(const float *x, int input_dim, const int8_t *kernel_T, float kernel_scale, const int8_t *recurrent_T,
                                         float recurrent_scale, const float *bias, int units, float *h, float *c, float *scratch)
{
    int g4 = 4 * units;
    for (int j = 0; j < g4; j++) {
        float acc = bias[j];
        const int8_t *wk = &kernel_T[j * input_dim];
        for (int i = 0; i < input_dim; i++)
            acc += x[i] * (float)wk[i] * kernel_scale;
        const int8_t *wr = &recurrent_T[j * units];
        for (int i = 0; i < units; i++)
            acc += h[i] * (float)wr[i] * recurrent_scale;
        scratch[j] = acc;
    }
    for (int i = 0; i < units; i++) {
        float ig = hpm_kws_sigmoidf(scratch[i]);
        float fg = hpm_kws_sigmoidf(scratch[units + i]);
        float cg = hpm_kws_tanhf(scratch[2 * units + i]);
        float og = hpm_kws_sigmoidf(scratch[3 * units + i]);
        c[i] = fg * c[i] + ig * cg;
        h[i] = og * hpm_kws_tanhf(c[i]);
    }
}
