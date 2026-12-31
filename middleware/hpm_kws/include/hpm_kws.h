/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef HPM_KWS_H
#define HPM_KWS_H

#include <stddef.h>
#include <stdint.h>
#include "hpm_kws_model_dimensions.h"

#define HPM_KWS_SAMPLE_RATE 16000
#define HPM_KWS_HOP_LENGTH 160
#define HPM_KWS_OK  0
#define HPM_KWS_ERR (-1)

#ifndef CONFIG_HPM_KWS_COMMAND_CAPACITY
#define CONFIG_HPM_KWS_COMMAND_CAPACITY 32
#endif

#ifndef CONFIG_HPM_KWS_MAX_AUDIO_MS
#define CONFIG_HPM_KWS_MAX_AUDIO_MS 2000
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define HPM_KWS_MAX_HOPS          (CONFIG_HPM_KWS_MAX_AUDIO_MS / (1000 * HPM_KWS_HOP_LENGTH / HPM_KWS_SAMPLE_RATE))
#define HPM_KWS_INVALID_ARGUMENT  (-2)
#define HPM_KWS_INVALID_STATE     (-3)
#define HPM_KWS_CAPACITY_EXCEEDED (-4)

typedef struct {
    float min_score;  /* Minimum normalized log probability, at most zero. */
    float min_margin; /* Minimum gap between the two best scores, at least zero. */
} hpm_kws_config_t;

typedef struct {
    int cmd_id;       /* Recognized command ID, or -1 for rejection. */
    float log_prob;   /* Log probability of the best match. */
    float norm_score; /* Log probability per syllable. */
    float margin;     /* Gap between the two highest normalized scores. */
} hpm_kws_result_t;

/* Keep each active context at a stable address and serialize calls on it. */
typedef struct hpm_kws_context hpm_kws_context_t;

/* Initialize a context with finite thresholds and an empty command table. */
int hpm_kws_init(hpm_kws_context_t *ctx, const hpm_kws_config_t *config);
/* Copy 1 to 16 syllable labels for a unique, nonnegative command ID between segments. */
int hpm_kws_add_command(hpm_kws_context_t *ctx, int id, const int *labels, int count);
/* Start a new segment with the registered commands. This also restarts an active segment. */
int hpm_kws_begin(hpm_kws_context_t *ctx);
/* Supply one 160-sample block of mono PCM16 at 16 kHz. A segment holds up to HPM_KWS_MAX_HOPS blocks. */
int hpm_kws_process(hpm_kws_context_t *ctx, const int16_t *pcm, size_t samples);
/* Finish the segment and return its result. Include at least 60 ms of trailing silence in the input. */
int hpm_kws_finish(hpm_kws_context_t *ctx, hpm_kws_result_t *result);
/* Return the syllable for a label, or NULL for a blank or out-of-range label. */
const char *hpm_kws_label_name(int label);

#ifdef __cplusplus
}
#endif

/* Storage for statically allocated recognition contexts. */
#define HPM_KWS_N_FFT       512
#define HPM_KWS_WIN_LENGTH  400 /* 25ms */
#define HPM_KWS_N_MELS      40
#define HPM_KWS_DELTA_WIDTH 9
#define HPM_KWS_CNN_OUT_CH HPM_KWS_CNN_FILTERS
#define HPM_KWS_LSTM_DIM HPM_KWS_LSTM_UNITS

#define HPM_KWS_FEAT_BUF_FRAMES 2
#define HPM_KWS_MEL_NNZ 512

typedef struct {
    float mel_w[HPM_KWS_MEL_NNZ];
    uint16_t mel_start[HPM_KWS_N_MELS];
    uint16_t mel_len[HPM_KWS_N_MELS];
    int mel_nnz;
    float window[HPM_KWS_WIN_LENGTH];
    float fft_real[HPM_KWS_N_FFT];
    float fft_imag[HPM_KWS_N_FFT];
    int16_t pcm_ring[HPM_KWS_WIN_LENGTH + HPM_KWS_HOP_LENGTH];
    int pcm_count;
    float fbank_ring[HPM_KWS_DELTA_WIDTH][HPM_KWS_N_MELS];
    int fbank_write_idx;
    int fbank_count;
    float cmn_sum[HPM_KWS_FEATURE_DIM];
    int cmn_count;
    float features[HPM_KWS_FEAT_BUF_FRAMES][HPM_KWS_FEATURE_DIM];
    int num_features_ready;
} hpm_kws_feature_ctx_t;

#define HPM_KWS_CNN_STREAM_MAX_KERNEL  5
#define HPM_KWS_CNN_STREAM_NUM_SEPCONV 4

typedef struct {
    float buf[HPM_KWS_CNN_STREAM_MAX_KERNEL][HPM_KWS_CNN_OUT_CH];
    int count;
    int kernel;
    int pad;
} hpm_kws_sepconv_stream_t;

typedef struct {
    float conv1_buf[3][HPM_KWS_FEATURE_DIM];
    int conv1_pos;
    hpm_kws_sepconv_stream_t sep[HPM_KWS_CNN_STREAM_NUM_SEPCONV];
    int total_feat_in;
    int total_cnn_out;
} hpm_kws_cnn_stream_ctx_t;

#define HPM_KWS_LSTM_SCRATCH (4 * HPM_KWS_LSTM_DIM)

typedef struct {
    float lstm1_h[HPM_KWS_LSTM_DIM];
    float lstm1_c[HPM_KWS_LSTM_DIM];
    float lstm2_h[HPM_KWS_LSTM_DIM];
    float lstm2_c[HPM_KWS_LSTM_DIM];
    float lstm_scratch[HPM_KWS_LSTM_SCRATCH];
    float ln_buf[HPM_KWS_LSTM_DIM];
    float dense_buf[HPM_KWS_PROJ_OUT];
    float logits[HPM_KWS_NUM_CLASSES];
    int num_output_frames;
} hpm_kws_model_ctx_t;

#define HPM_KWS_CMD_MAX_COMMANDS CONFIG_HPM_KWS_COMMAND_CAPACITY
#define HPM_KWS_CMD_MAX_LABEL_LEN 16
#define HPM_KWS_CMD_MAX_EXT_LEN   (2 * HPM_KWS_CMD_MAX_LABEL_LEN + 1)

typedef struct {
    int cmd_id;
    int labels[HPM_KWS_CMD_MAX_LABEL_LEN];
    int num_labels;
} hpm_kws_cmd_entry_t;

typedef struct {
    hpm_kws_cmd_entry_t cmds[HPM_KWS_CMD_MAX_COMMANDS];
    int num_cmds;
} hpm_kws_cmd_ctx_t;

typedef struct {
    const hpm_kws_cmd_ctx_t *commands;
    float alpha[HPM_KWS_CMD_MAX_COMMANDS][HPM_KWS_CMD_MAX_EXT_LEN];
    int num_classes;
    int blank_idx;
    int frame_index;
} hpm_kws_cmd_stream_ctx_t;

struct hpm_kws_context {
    hpm_kws_feature_ctx_t feature;
    hpm_kws_cnn_stream_ctx_t cnn;
    hpm_kws_model_ctx_t model;
    hpm_kws_cmd_ctx_t commands;
    hpm_kws_cmd_stream_ctx_t matcher;
    hpm_kws_config_t config;
    float tail[8][HPM_KWS_CNN_OUT_CH];
    unsigned int hops;
    unsigned int state;
};

#endif /* HPM_KWS_H */
