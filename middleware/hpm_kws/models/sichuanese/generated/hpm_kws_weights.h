/* Auto-generated - DO NOT EDIT.
 * Quantized deployment weights.
 */
#ifndef HPM_KWS_WEIGHTS_H
#define HPM_KWS_WEIGHTS_H

#include "../include/hpm_kws_model_dimensions.h"
#include <stdint.h>

#define HPM_KWS_NUM_LSTM     2

extern const int8_t  hpm_kws_w_conv1_weight[30720];
extern const float   hpm_kws_w_conv1_weight_scale;
extern const float   hpm_kws_w_conv1_bias[128];
#define HPM_KWS_CONV1_KERNEL 3
#define HPM_KWS_CONV1_IN_CH  80
#define HPM_KWS_CONV1_OUT_CH 128
#define HPM_KWS_CONV1_STRIDE 2

extern const int8_t  hpm_kws_w_sep_conv2_dw[384];
extern const float   hpm_kws_w_sep_conv2_dw_scale;
extern const int8_t  hpm_kws_w_sep_conv2_pw[16384];
extern const float   hpm_kws_w_sep_conv2_pw_scale;
extern const float   hpm_kws_w_sep_conv2_bias[128];
#define HPM_KWS_SEP_CONV2_KERNEL 3
#define HPM_KWS_SEP_CONV2_CH     128
#define HPM_KWS_SEP_CONV2_RES    0

extern const int8_t  hpm_kws_w_sep_conv3_dw[384];
extern const float   hpm_kws_w_sep_conv3_dw_scale;
extern const int8_t  hpm_kws_w_sep_conv3_pw[16384];
extern const float   hpm_kws_w_sep_conv3_pw_scale;
extern const float   hpm_kws_w_sep_conv3_bias[128];
#define HPM_KWS_SEP_CONV3_KERNEL 3
#define HPM_KWS_SEP_CONV3_CH     128
#define HPM_KWS_SEP_CONV3_RES    1

extern const int8_t  hpm_kws_w_sep_conv4_dw[384];
extern const float   hpm_kws_w_sep_conv4_dw_scale;
extern const int8_t  hpm_kws_w_sep_conv4_pw[16384];
extern const float   hpm_kws_w_sep_conv4_pw_scale;
extern const float   hpm_kws_w_sep_conv4_bias[128];
#define HPM_KWS_SEP_CONV4_KERNEL 3
#define HPM_KWS_SEP_CONV4_CH     128
#define HPM_KWS_SEP_CONV4_RES    1

extern const int8_t  hpm_kws_w_sep_conv5_dw[640];
extern const float   hpm_kws_w_sep_conv5_dw_scale;
extern const int8_t  hpm_kws_w_sep_conv5_pw[16384];
extern const float   hpm_kws_w_sep_conv5_pw_scale;
extern const float   hpm_kws_w_sep_conv5_bias[128];
#define HPM_KWS_SEP_CONV5_KERNEL 5
#define HPM_KWS_SEP_CONV5_CH     128
#define HPM_KWS_SEP_CONV5_RES    1

extern const float   hpm_kws_w_lstm_1_bias[1024];
#define HPM_KWS_LSTM_1_IN_DIM 128
#define HPM_KWS_LSTM_1_UNITS  256

extern const float   hpm_kws_w_lstm_ln_1_gamma[256];
extern const float   hpm_kws_w_lstm_ln_1_beta[256];
#define HPM_KWS_LSTM_LN_1_DIM    256

extern const float   hpm_kws_w_lstm_2_bias[1024];
#define HPM_KWS_LSTM_2_IN_DIM 256
#define HPM_KWS_LSTM_2_UNITS  256

extern const float   hpm_kws_w_lstm_ln_2_gamma[256];
extern const float   hpm_kws_w_lstm_ln_2_beta[256];
#define HPM_KWS_LSTM_LN_2_DIM    256

extern const float   hpm_kws_w_proj_weight_scale;
extern const float   hpm_kws_w_proj_bias[256];
#define HPM_KWS_PROJ_IN     256

extern const float   hpm_kws_w_output_weight_scale;
extern const float   hpm_kws_w_output_bias[411];
#define HPM_KWS_OUTPUT_IN     256
#define HPM_KWS_OUTPUT_OUT    411

#define HPM_KWS_QUANTIZED  1

#endif /* HPM_KWS_WEIGHTS_H */
