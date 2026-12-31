/*
 * Copyright (c) 2023-2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "hpm_mcl_abz.h"
#ifdef HPMSOC_HAS_HPMSDK_PEI
#include "hpm_pei_drv.h"
#endif
#ifdef HPMSOC_HAS_HPMSDK_QEI
#include "hpm_qei_drv.h"
#endif
#ifdef HPMSOC_HAS_HPMSDK_QEIV2
#include "hpm_qeiv2_drv.h"
#endif
#if defined(HPM_IP_FEATURE_GPTMRV2_QEI_MODE) && (HPM_IP_FEATURE_GPTMRV2_QEI_MODE == 1)
#include "hpm_gptmrv2_drv.h"
#endif

hpm_mcl_stat_t hpm_mcl_abz_get_theta(void *abz_base, mcl_abz_interface_t itf, uint32_t phase_count, float deta_theta, float *theta)
{
    uint32_t pos = 0;
    float angle = 0.0;

    MCL_ASSERT_OPT(theta != NULL, mcl_invalid_pointer);
    switch (itf) {
#if defined(HPMSOC_HAS_HPMSDK_QEI)
    case mcl_abz_interface_qei:
        pos = qei_get_current_phase_phcnt((QEI_Type *)abz_base);
        break;
#endif
#if defined(HPMSOC_HAS_HPMSDK_QEIV2)
    case mcl_abz_interface_qeiv2:
        pos = qeiv2_get_current_phase_phcnt((QEIV2_Type *)abz_base);
        break;
#endif
#if defined(HPMSOC_HAS_HPMSDK_PEI)
    case mcl_abz_interface_pei:
        pos = pei_input_get_phcnt((PEI_Type *)abz_base);
        break;
#endif
#if defined(HPM_IP_FEATURE_GPTMRV2_QEI_MODE) && (HPM_IP_FEATURE_GPTMRV2_QEI_MODE == 1)
    case mcl_abz_interface_gptmrv2:
        /* GPTMRV2 QEI mode counts opposite to QEI/QEIV2/PEI */
        pos = gptmr_get_qei_phcnt((GPTMRV2_Type *)abz_base, gptmr_qei_channel_pair_01);
        pos = (phase_count - (pos % phase_count)) % phase_count;
        break;
#endif
    default:
        return mcl_not_supported;
    }
    angle = pos % phase_count;
    angle *= deta_theta;
    *theta = angle;

    return mcl_success;
}

hpm_mcl_stat_t hpm_mcl_abz_get_abs_theta(void *abz_base, mcl_abz_interface_t itf, uint32_t phase_count, float deta_theta, float offset, float *theta)
{
    int32_t ph = 0, z = 0;
    float theta1;

    MCL_ASSERT_OPT(theta != NULL, mcl_invalid_pointer);
    switch (itf) {
#if defined(HPMSOC_HAS_HPMSDK_QEI)
    case mcl_abz_interface_qei:
        ph = qei_get_current_phase_phcnt((QEI_Type *)abz_base);
        z = qei_get_current_count((QEI_Type *)abz_base, qei_counter_type_z);
        break;
#endif
#if defined(HPMSOC_HAS_HPMSDK_QEIV2)
    case mcl_abz_interface_qeiv2:
        ph = qeiv2_get_current_phase_phcnt((QEIV2_Type *)abz_base);
        z = qeiv2_get_current_count((QEIV2_Type *)abz_base, qeiv2_counter_type_z);
        break;
#endif
#if defined(HPMSOC_HAS_HPMSDK_PEI)
    case mcl_abz_interface_pei: {
        uint32_t zcnt = pei_input_get_zcnt((PEI_Type *)abz_base);
        ph = pei_input_get_phcnt((PEI_Type *)abz_base);
        z = (zcnt & 0x00800000U) ? (int32_t)(zcnt | 0xFF000000U) : (int32_t)zcnt;
        break;
    }
#endif
#if defined(HPM_IP_FEATURE_GPTMRV2_QEI_MODE) && (HPM_IP_FEATURE_GPTMRV2_QEI_MODE == 1)
    case mcl_abz_interface_gptmrv2: {
        /* GPTMRV2 QEI mode has no Z counter; track wraps in software.
         * Called every current-loop iteration, far faster than half a
         * revolution, so wrap detection cannot miss. The static state
         * makes this interface usable for a single encoder instance.
         * GPTMRV2 QEI mode counts opposite to QEI/QEIV2/PEI, hence the
         * negated ph/z.
         */
        static uint32_t last_pos;
        static int32_t rev_cnt;
        uint32_t pos = gptmr_get_qei_phcnt((GPTMRV2_Type *)abz_base, gptmr_qei_channel_pair_01) % phase_count;
        int32_t delta = (int32_t)pos - (int32_t)last_pos;

        if (delta > (int32_t)(phase_count / 2)) {
            rev_cnt--;
        } else if (delta < -(int32_t)(phase_count / 2)) {
            rev_cnt++;
        }
        last_pos = pos;
        ph = -(int32_t)pos;
        z = -rev_cnt;
        break;
    }
#endif
    default:
        return mcl_not_supported;
    }
    theta1 = (z * (int32_t)(phase_count)) + ph;
    *theta = -theta1 * deta_theta + offset;

    return mcl_success;
}
