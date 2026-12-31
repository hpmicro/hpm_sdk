/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_KERNEL_FIR_H
#define HPM_AUDIO_KERNEL_FIR_H

/*
 * Polyphase halfband FIR kernel for 2x interpolation and decimation.
 *
 * The kernel keeps the oversampled linear path in float on every numeric
 * backend. This is intentional: converting intermediate samples to the
 * working fixed-point format would quantize or saturate before a nonlinear
 * effect has finished its internal processing.
 *
 * A symmetric odd-length halfband has zero taps on one parity except for its
 * centre. side[] stores one half of the non-zero symmetric taps, ordered from
 * the outermost pair towards the centre. The full length is
 * 4 * side_count + 1 and the input-rate interpolation phase has
 * 2 * side_count samples of history.
 */

#include "hpm_num.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HPM_FIR_HALFBAND_MAX_SIDE_TAPS     8U
#define HPM_FIR_HALFBAND_MAX_PHASE_HISTORY (2U * HPM_FIR_HALFBAND_MAX_SIDE_TAPS)
#define HPM_FIR_HALFBAND_MAX_FULL_HISTORY  (4U * HPM_FIR_HALFBAND_MAX_SIDE_TAPS + 1U)

typedef struct hpm_fir_halfband_desc {
    const float *side;
    uint16_t side_count; /* 1..HPM_FIR_HALFBAND_MAX_SIDE_TAPS */
    float center;
} hpm_fir_halfband_desc_t;

typedef struct hpm_fir_halfband_up_state {
    float history[HPM_FIR_HALFBAND_MAX_PHASE_HISTORY];
    uint16_t pos;
} hpm_fir_halfband_up_state_t;

typedef struct hpm_fir_halfband_down_state {
    float history[HPM_FIR_HALFBAND_MAX_FULL_HISTORY];
    uint16_t pos;
} hpm_fir_halfband_down_state_t;

void hpm_fir_halfband_up_reset(hpm_fir_halfband_up_state_t *state);
void hpm_fir_halfband_down_reset(hpm_fir_halfband_down_state_t *state);

/*
 * Consume one input-rate sample and emit its two interpolated samples. The
 * descriptor is a trusted static filter definition and must obey the range
 * above.
 */
void hpm_fir_halfband_upsample2(hpm_fir_halfband_up_state_t *state, const hpm_fir_halfband_desc_t *desc, float input, float *even, float *odd);

/* Consume one even/odd pair at 2x rate and return one decimated sample. */
float hpm_fir_halfband_downsample2(hpm_fir_halfband_down_state_t *state, const hpm_fir_halfband_desc_t *desc, float even, float odd);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_KERNEL_FIR_H */
