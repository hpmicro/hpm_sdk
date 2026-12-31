/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#ifndef HPM_OTN_DRV_H
#define HPM_OTN_DRV_H

#include "hpm_common.h"
#include "hpm_otn_gpr_regs.h"
#include "hpm_soc_feature.h"
#include "hpm_evtmux_src.h"

/**
 * @brief OTN driver APIs
 * @defgroup otn_interface OTN driver APIs
 * @ingroup otn_interfaces
 * @{
 */

/**
 * @brief NMUX working mode
 *
 * The value is written to MODCTRL.SW_MODE as is. Which internal port drives
 * each of the OTN IO groups is chip specific, please refer to the NMUX
 * chapter of the user manual.
 */
typedef enum {
    OTN_NMUX_MODE0 = 0,
    OTN_NMUX_MODE1,
    OTN_NMUX_MODE2,
    OTN_NMUX_MODE3,
    OTN_NMUX_MODE4,
    OTN_NMUX_MODE5,
    OTN_NMUX_MODE6,
    OTN_NMUX_MODE7,
    OTN_NMUX_MODE8,
} otn_nmux_mode_t;

/**
 * @brief TSN stub port
 */
typedef enum {
    OTN_TSN_PORT_PM = 0,
    OTN_TSN_PORT_P0,
    OTN_TSN_PORT_P1,
    OTN_TSN_PORT_P2,
} otn_tsn_port_t;

/**
 * @brief Select the NMUX working mode
 *
 * @param ptr   OTN GPR base address
 * @param mode  working mode to be applied
 *
 * @return status_success if the mode has been applied
 */
hpm_stat_t hpm_otn_nmux_set_mode(OTN_GPR_Type *ptr, otn_nmux_mode_t mode);

/**
 * @brief Read back the NMUX working mode
 *
 * @param ptr   OTN GPR base address
 * @param mode  pointer to the buffer that receives the current mode
 *
 * @return status_success if the mode has been read
 */
hpm_stat_t hpm_otn_nmux_get_mode(OTN_GPR_Type *ptr, otn_nmux_mode_t *mode);

/**
 * @brief Configure the input of an EVTM output
 *
 * An EVTM output is hard wired to an internal trigger of a peripheral, so a
 * connection is always built by choosing the source of a given destination.
 *
 * @param ptr   OTN GPR base address
 * @param dst   output destination, one of HPM_EVTM0_OUTPUT_DST_x defined in
 *              hpm_evtmux_src.h
 * @param src   input source, one of HPM_EVTM0_INPUT_SRC_x defined in
 *              hpm_evtmux_src.h
 *
 * @return status_success if the output has been configured
 */
hpm_stat_t hpm_otn_evtm_set_output_config(OTN_GPR_Type *ptr, uint8_t dst, uint8_t src);

/**
 * @brief Read back the input selected for an EVTM output
 *
 * @param ptr   OTN GPR base address
 * @param dst   output destination, one of HPM_EVTM0_OUTPUT_DST_x defined in
 *              hpm_evtmux_src.h
 * @param src   pointer to the buffer that receives the input source
 *
 * @return status_success if the configuration has been read
 */
hpm_stat_t hpm_otn_evtm_get_output_config(OTN_GPR_Type *ptr, uint8_t dst, uint8_t *src);

/**
 * @brief Enable or disable the output driver of an EVTM IO destination
 *
 * Only the destinations that drive a physical pin have an output enable.
 * The output is disabled after reset.
 *
 * @param ptr     OTN GPR base address
 * @param dst_io  IO output destination, one of HPM_EVTM0_OUTPUT_DST_IO_Pnn_DO
 *                defined in hpm_evtmux_src.h
 * @param enable  true to drive the pin
 *
 * @return status_success if the output enable has been applied
 */
hpm_stat_t hpm_otn_evtm_set_io_out_enable(OTN_GPR_Type *ptr, uint8_t dst_io, bool enable);

/**
 * @brief Read back the output driver state of an EVTM IO destination
 *
 * @param ptr     OTN GPR base address
 * @param dst_io  IO output destination, one of HPM_EVTM0_OUTPUT_DST_IO_Pnn_DO
 *                defined in hpm_evtmux_src.h
 * @param enable  pointer to the buffer that receives the output enable state
 *
 * @return status_success if the state has been read
 */
hpm_stat_t hpm_otn_evtm_get_io_out_enable(OTN_GPR_Type *ptr, uint8_t dst_io, bool *enable);

/**
 * @brief Configure the TXCLK output enable of a TSN stub port
 *
 * @note When the GMAC is routed to an external IO port through the TSN stub,
 *       the clock output enables (OE) of the GMAC do not work. The output
 *       enables of the stub port control whether the GMAC TXC and RXC reach
 *       the pin instead. In mode 8 (SW_MODE 1000b) the GMAC is connected to
 *       the IO port directly, so its own output enables control them.
 *
 * @param ptr   OTN GPR base address
 * @param port  TSN stub port
 * @param oe    true to drive TXCLK out of the chip
 *
 * @return status_success if the configuration has been applied
 */
hpm_stat_t hpm_otn_tsn_stub_set_tx_clk_oe(OTN_GPR_Type *ptr, otn_tsn_port_t port, bool oe);

/**
 * @brief Read back the TXCLK output enable of a TSN stub port
 *
 * @param ptr   OTN GPR base address
 * @param port  TSN stub port
 * @param oe    pointer to the buffer that receives the output enable
 *
 * @return status_success if the configuration has been read
 */
hpm_stat_t hpm_otn_tsn_stub_get_tx_clk_oe(OTN_GPR_Type *ptr, otn_tsn_port_t port, bool *oe);

/**
 * @brief Configure the RXCLK output enable of a TSN stub port
 *
 * @param ptr   OTN GPR base address
 * @param port  TSN stub port
 * @param oe    true to drive RXCLK out of the chip
 *
 * @return status_success if the configuration has been applied
 */
hpm_stat_t hpm_otn_tsn_stub_set_rx_clk_oe(OTN_GPR_Type *ptr, otn_tsn_port_t port, bool oe);

/**
 * @brief Read back the RXCLK output enable of a TSN stub port
 *
 * @param ptr   OTN GPR base address
 * @param port  TSN stub port
 * @param oe    pointer to the buffer that receives the output enable
 *
 * @return status_success if the configuration has been read
 */
hpm_stat_t hpm_otn_tsn_stub_get_rx_clk_oe(OTN_GPR_Type *ptr, otn_tsn_port_t port, bool *oe);

/**
 * @}
 */

#endif /* HPM_OTN_DRV_H */
