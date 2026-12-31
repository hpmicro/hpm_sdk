/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_CORE_PIPELINE_INTERNAL_H
#define HPM_AUDIO_CORE_PIPELINE_INTERNAL_H

/*
 * Internal processing pipeline: owns every module's state and runs the enabled
 * modules in chain order over planar per-channel buffers.
 */

#include "hpm_audio_pipeline.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hpm_pipeline {
    hpm_audio_params_t params;
    float sample_rate;
    uint16_t channels;
    float post_vc_db; /* pipeline-owned HDRM/VC allocation result */

    hpm_tg_t tg;
    hpm_hdrm_t hdrm;
    hpm_vc_t vc;
    hpm_eqnb_t eq_user;
    hpm_eqnb_t eq_prod;
    hpm_dbe_t dbe;
    hpm_te_t te;
    hpm_sat_t sat;
    hpm_ve_t ve;
    hpm_cs_t cs;
    hpm_rev_t rev;
    hpm_xo_t xo;
    hpm_mbc_t mbc;
    hpm_avl_t avl;
    hpm_limr_t limr;
    hpm_lm_t lm;
    hpm_limp_t limp;
    hpm_psa_t psa;
} hpm_pipeline_t;

/*
 * `rev_mem`/`rev_mem_bytes`: delay storage for the reverb module, carved
 * by the caller (see hpm_rev_memory_bytes). `rev_max_quality` caps the
 * reverb FDN line count for the lifetime of the pipeline.
 */
hpm_audio_status_t hpm_pipeline_init(hpm_pipeline_t *pl, const hpm_audio_params_t *params, float sample_rate, uint16_t channels,
                                     hpm_rev_quality_t rev_max_quality, void *rev_mem, uint32_t rev_mem_bytes);
/*
 * All module params are applied regardless; the return code only reports
 * modules that rejected their params (e.g. reverb enable without
 * provisioned memory).
 */
hpm_audio_status_t hpm_pipeline_set_params(hpm_pipeline_t *pl, const hpm_audio_params_t *params);
void hpm_pipeline_reset(hpm_pipeline_t *pl);

/* Sum the enabled modules' explicit integer delay at the base sample rate. */
uint32_t hpm_pipeline_latency_samples(const hpm_pipeline_t *pl);

/*
 * Process planar buffers in place. With crossover enabled, returns
 * HPM_AUDIO_STATUS_XO_BANDS_DROPPED after processing.
 */
hpm_audio_status_t hpm_pipeline_process(hpm_pipeline_t *pl, hpm_sample_t *const *ch_bufs, uint16_t channels, uint32_t n);

/*
 * Same chain as hpm_pipeline_process(), plus the output crossover as the
 * LAST stage (right before the DAC). Per channel, the processed full-range
 * signal in ch_bufs[c] is split into low_bufs[c] / high_bufs[c]; the bands
 * are delivered separately, never summed back inside the library.
 * low_bufs[c] may alias ch_bufs[c]; high_bufs[c] must not alias anything.
 * With the crossover disabled, low = full-range copy and high = silence.
 */
void hpm_pipeline_process_split(hpm_pipeline_t *pl, hpm_sample_t *const *ch_bufs, hpm_sample_t *const *low_bufs, hpm_sample_t *const *high_bufs,
                                uint16_t channels, uint32_t n);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_CORE_PIPELINE_INTERNAL_H */
