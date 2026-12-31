/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "hpm_audio_pipeline.h"

void hpm_audio_params_default(hpm_audio_params_t *params)
{
    if (params == NULL) {
        return;
    }

    hpm_tg_params_default(&params->tg);
    hpm_hdrm_params_default(&params->hdrm);
    hpm_vc_params_default(&params->vc);
    hpm_eqnb_params_default(&params->eq_user);
    hpm_eqnb_params_default(&params->eq_prod);
    hpm_dbe_params_default(&params->dbe);
    hpm_te_params_default(&params->te);
    hpm_sat_params_default(&params->sat);
    hpm_ve_params_default(&params->ve);
    hpm_cs_params_default(&params->cs);
    hpm_rev_params_default(&params->rev);
    hpm_xo_params_default(&params->xo);
    hpm_mbc_params_default(&params->mbc);
    hpm_avl_params_default(&params->avl);
    hpm_limr_params_default(&params->limr);
    hpm_lm_params_default(&params->lm);
    hpm_limp_params_default(&params->limp);
    hpm_psa_params_default(&params->psa);

    /*
     * Start fully disabled: a freshly configured instance is pass-through.
     * Callers enable modules explicitly or via enabled_features at init.
     */
    params->tg.mode = HPM_TG_OFF;
    params->hdrm.enable = 0;
    params->vc.enable = 0;
    params->eq_user.enable = 0;
    params->eq_prod.enable = 0;
    params->dbe.enable = 0;
    params->te.enable = 0;
    params->sat.enable = 0;
    params->ve.enable = 0;
    params->cs.enable = 0;
    params->rev.enable = 0;
    params->xo.enable = 0;
    params->mbc.enable = 0;
    params->avl.enable = 0;
    params->limr.enable = 0;
    params->lm.enable = 0;
    params->limp.enable = 0;
    params->psa.enable = 0;
}
