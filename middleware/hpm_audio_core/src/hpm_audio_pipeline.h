/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef HPM_AUDIO_PIPELINE_H
#define HPM_AUDIO_PIPELINE_H

/*
 * Aggregate control parameters and pipeline control API.
 *
 * A single hpm_audio_params_t bundles the parameters of every processing
 * module. Set it once with
 * hpm_audio_set_params(); the process call then runs the enabled modules in a
 * fixed chain order.
 */

#include "hpm_audio_types.h"

#include "dsp/avl.h"
#include "dsp/cs.h"
#include "dsp/dbe.h"
#include "dsp/eqnb.h"
#include "dsp/hdrm.h"
#include "dsp/limp.h"
#include "dsp/limr.h"
#include "dsp/lm.h"
#include "dsp/mbc.h"
#include "dsp/psa.h"
#include "dsp/rev.h"
#include "dsp/sat.h"
#include "dsp/te.h"
#include "dsp/tg.h"
#include "dsp/vc.h"
#include "dsp/ve.h"
#include "dsp/xo.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Aggregate parameters. Field order is ABI layout, not processing order. The
 * dynamics chain is AVL -> LM -> LIMR -> LIMP: LIMR therefore constrains the
 * RMS after loudness maximisation, and LIMP supplies the final sample ceiling.
 * VC is an attenuation-only output control after the PSA tap, while HDRM
 * supplies automatic pre-attenuation before boosting effects.
 */
typedef struct hpm_audio_params {
    /*
     * debug tone generator: first in the chain,
     * replaces the input when not OFF (default
     * OFF); leave off in production firmware
     */
    hpm_tg_params_t tg;
    hpm_hdrm_params_t hdrm;    /* automatic head-room pre-attenuation */
    hpm_vc_params_t vc;        /* volume / balance */
    hpm_eqnb_params_t eq_user; /* user EQ (EQNB) */
    hpm_eqnb_params_t eq_prod; /* product EQ (PR_EQNB) */
    hpm_dbe_params_t dbe;      /* bass enhancement */
    hpm_te_params_t te;        /* treble enhancement */
    hpm_sat_params_t sat;      /* saturation distortion */
    hpm_ve_params_t ve;        /* voice enhancer */
    hpm_cs_params_t cs;        /* stereo widen (stereo only) */
    hpm_rev_params_t rev;      /* product reverb */
    hpm_xo_params_t xo;        /* output crossover (speaker split) */
    hpm_mbc_params_t mbc;      /* multiband compressor (XO + per-band comp) */
    hpm_avl_params_t avl;      /* auto volume leveler */
    hpm_limr_params_t limr;    /* RMS limiter */
    hpm_lm_params_t lm;        /* loudness maximiser */
    hpm_limp_params_t limp;    /* peak limiter (final ceiling) */
    hpm_psa_params_t psa;      /* spectrum analysis tap */
} hpm_audio_params_t;

/*
 * Fill with safe defaults: sensible per-module values, all modules disabled
 * (pass-through). Every HPM_AUDIO_FEATURE_* bit passed through
 * config.enabled_features enables its corresponding module at init; modules
 * can also be changed later through set_params (REVERB additionally requires
 * its init bit for variable-memory provisioning).
 */
void hpm_audio_params_default(hpm_audio_params_t *params);

/*
 * Apply parameters between blocks. Each module accepts or rejects its own settings. Returns
 * the first error. hpm_audio_get_params() reads back the effective settings. Repeating
 * unchanged settings preserves history.
 */
hpm_audio_status_t hpm_audio_set_params(hpm_audio_context_t *context, const hpm_audio_params_t *params);

/* Retrieve a copy of the current parameters. */
hpm_audio_status_t hpm_audio_get_params(const hpm_audio_context_t *context, hpm_audio_params_t *params);

/*
 * Copy the latest PSA spectrum (int8 dB peaks). Any output pointer may be NULL.
 * *nbands (if non-NULL) receives the active band count.
 */
hpm_audio_status_t hpm_audio_get_spectrum(hpm_audio_context_t *context, int8_t *curr, int8_t *past, uint16_t *freqs, uint16_t *nbands);

/* Same as hpm_audio_get_spectrum(), with the number of completed FFT updates. */
hpm_audio_status_t hpm_audio_get_spectrum_ex(hpm_audio_context_t *context, int8_t *curr, int8_t *past, uint16_t *freqs, uint16_t *nbands, uint32_t *updates);

#ifdef __cplusplus
}
#endif

#endif /* HPM_AUDIO_PIPELINE_H */
