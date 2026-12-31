/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include "hpm_otn_drv.h"

hpm_stat_t hpm_otn_nmux_set_mode(OTN_GPR_Type *ptr, otn_nmux_mode_t mode)
{
    if (ptr == NULL) {
        return status_invalid_argument;
    }

    ptr->MODCTRL = (ptr->MODCTRL & ~OTN_GPR_MODCTRL_SW_MODE_MASK) |
                   OTN_GPR_MODCTRL_SW_MODE_SET(mode);

    return status_success;
}

hpm_stat_t hpm_otn_nmux_get_mode(OTN_GPR_Type *ptr, otn_nmux_mode_t *mode)
{
    if ((ptr == NULL) || (mode == NULL)) {
        return status_invalid_argument;
    }

    *mode = (otn_nmux_mode_t)OTN_GPR_MODCTRL_SW_MODE_GET(ptr->MODCTRL);

    return status_success;
}

hpm_stat_t hpm_otn_evtm_set_output_config(OTN_GPR_Type *ptr, uint8_t dst, uint8_t src)
{
    if ((ptr == NULL) || (dst > OTN_EVTM_OUTPUT_DST_NUM_MAX) ||
        (src > OTN_EVTM_INPUT_SRC_NUM_MAX)) {
        return status_invalid_argument;
    }

    ptr->EVTMOCFG[dst] = OTN_GPR_EVTMOCFG_EVTMOSEL_SET(src);

    return status_success;
}

hpm_stat_t hpm_otn_evtm_get_output_config(OTN_GPR_Type *ptr, uint8_t dst, uint8_t *src)
{
    if ((ptr == NULL) || (src == NULL) || (dst > OTN_EVTM_OUTPUT_DST_NUM_MAX)) {
        return status_invalid_argument;
    }

    *src = (uint8_t)OTN_GPR_EVTMOCFG_EVTMOSEL_GET(ptr->EVTMOCFG[dst]);

    return status_success;
}

hpm_stat_t hpm_otn_evtm_set_io_out_enable(OTN_GPR_Type *ptr, uint8_t dst_io, bool enable)
{
    uint32_t io;
    uint32_t bit;

    if ((ptr == NULL) || (dst_io < OTN_EVTM_OUTPUT_IO_NUM_START)) {
        return status_invalid_argument;
    }

    io = (uint32_t)(dst_io - OTN_EVTM_OUTPUT_IO_NUM_START);
    if (io >= OTN_EVTM_OUTPUT_IO_NUM_MAX) {
        return status_invalid_argument;
    }

    bit = 1UL << (io % 32U);

    if (enable) {
        ptr->EVTMOE[io / 32U] |= bit;
    } else {
        ptr->EVTMOE[io / 32U] &= ~bit;
    }

    return status_success;
}

hpm_stat_t hpm_otn_evtm_get_io_out_enable(OTN_GPR_Type *ptr, uint8_t dst_io, bool *enable)
{
    uint32_t io;

    if ((ptr == NULL) || (enable == NULL) || (dst_io < OTN_EVTM_OUTPUT_IO_NUM_START)) {
        return status_invalid_argument;
    }

    io = (uint32_t)(dst_io - OTN_EVTM_OUTPUT_IO_NUM_START);
    if (io >= OTN_EVTM_OUTPUT_IO_NUM_MAX) {
        return status_invalid_argument;
    }

    *enable = ((ptr->EVTMOE[io / 32U] & (1UL << (io % 32U))) != 0U);

    return status_success;
}

hpm_stat_t hpm_otn_tsn_stub_set_tx_clk_oe(OTN_GPR_Type *ptr, otn_tsn_port_t port, bool oe)
{
    uint32_t shift;

    if ((ptr == NULL) || ((uint32_t)port > (uint32_t)OTN_TSN_PORT_P2)) {
        return status_invalid_argument;
    }

    shift = (uint32_t)port * 2U + 1U;

    if (oe) {
        ptr->TSNCTRL |= 1UL << shift;
    } else {
        ptr->TSNCTRL &= ~(1UL << shift);
    }

    return status_success;
}

hpm_stat_t hpm_otn_tsn_stub_get_tx_clk_oe(OTN_GPR_Type *ptr, otn_tsn_port_t port, bool *oe)
{
    uint32_t shift;

    if ((ptr == NULL) || (oe == NULL) || ((uint32_t)port > (uint32_t)OTN_TSN_PORT_P2)) {
        return status_invalid_argument;
    }

    shift = (uint32_t)port * 2U + 1U;
    *oe = ((ptr->TSNCTRL & (1UL << shift)) != 0U);

    return status_success;
}

hpm_stat_t hpm_otn_tsn_stub_set_rx_clk_oe(OTN_GPR_Type *ptr, otn_tsn_port_t port, bool oe)
{
    uint32_t shift;

    if ((ptr == NULL) || ((uint32_t)port > (uint32_t)OTN_TSN_PORT_P2)) {
        return status_invalid_argument;
    }

    shift = (uint32_t)port * 2U;

    if (oe) {
        ptr->TSNCTRL |= 1UL << shift;
    } else {
        ptr->TSNCTRL &= ~(1UL << shift);
    }

    return status_success;
}

hpm_stat_t hpm_otn_tsn_stub_get_rx_clk_oe(OTN_GPR_Type *ptr, otn_tsn_port_t port, bool *oe)
{
    uint32_t shift;

    if ((ptr == NULL) || (oe == NULL) || ((uint32_t)port > (uint32_t)OTN_TSN_PORT_P2)) {
        return status_invalid_argument;
    }

    shift = (uint32_t)port * 2U;
    *oe = ((ptr->TSNCTRL & (1UL << shift)) != 0U);

    return status_success;
}
