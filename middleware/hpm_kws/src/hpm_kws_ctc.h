/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */
/* Online CTC greedy decoder - supports frame-by-frame feeding. */
#ifndef HPM_KWS_CTC_H
#define HPM_KWS_CTC_H

#include "hpm_kws_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int decoded[HPM_KWS_MAX_DECODED];
    int num_decoded;
    int prev_idx;
} hpm_kws_ctc_ctx_t;

/* Reset decoder state for new utterance. */
void hpm_kws_ctc_reset(hpm_kws_ctc_ctx_t *ctx);

/* Feed one frame of logits [num_classes]. Returns 1 if a new symbol was emitted. */
int hpm_kws_ctc_feed_frame(hpm_kws_ctc_ctx_t *ctx, const float *logits, int num_classes);

/*
 * Batch decode: logits [num_frames, num_classes].
 * Returns number of decoded symbols.
 */
int hpm_kws_ctc_decode_batch(hpm_kws_ctc_ctx_t *ctx, const float *logits, int num_frames, int num_classes);

/* Get decoded indices array. */
const int *hpm_kws_ctc_get_decoded(const hpm_kws_ctc_ctx_t *ctx);

/* Get number of decoded symbols. */
int hpm_kws_ctc_num_decoded(const hpm_kws_ctc_ctx_t *ctx);

#ifdef __cplusplus
}
#endif

#endif /* HPM_KWS_CTC_H */
