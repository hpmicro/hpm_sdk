/*
 * Copyright (c) 2024-2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

/*---------------------------------------------------------------------*
 * Includes
 *---------------------------------------------------------------------*/
#include "frame_preemption_egress.h"

uint8_t mac[] = {0x98, 0x2c, 0xbc, 0xb1, 0x9f, 0x17};
ATTR_PLACE_AT_NONCACHEABLE_INIT_WITH_ALIGNMENT(4) tsw_tsf_t entry[10];
ATTR_PLACE_AT_NONCACHEABLE_BSS_WITH_ALIGNMENT(TSW_SOC_DATA_BUS_WIDTH) uint8_t send_buff[TSW_SEND_DESC_COUNT][TSW_SEND_BUFF_LEN];
ATTR_PLACE_AT_NONCACHEABLE_BSS_WITH_ALIGNMENT(TSW_SOC_DATA_BUS_WIDTH) uint8_t recv_buff[TSW_RECV_DESC_COUNT][TSW_RECV_BUFF_LEN];
ATTR_PLACE_AT_NONCACHEABLE_INIT_WITH_ALIGNMENT(4) uint8_t data_buff[] = {
0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00,
0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
0x98, 0x2c, 0xbc, 0xb1, 0x9f, 0x17,
0x08, 0x06,
0x00, 0x01,
0x08, 0x00,
0x06,
0x04,
0x00, 0x01,
0x98, 0x2c, 0xbc, 0xb1, 0x9f, 0x17,
0xc0, 0xa8, 0x64, 0x0a,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0xc0, 0xa8, 0x64, 0x05,
};

ATTR_PLACE_AT_NONCACHEABLE_INIT_WITH_ALIGNMENT(4) uint8_t data_buff1[TSW_SOC_SWITCH_HEADER_LEN + 1024] = {
0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00,
0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
0x98, 0x2c, 0xbc, 0xb1, 0x9f, 0x17,
0x08, 0x06,
0x00, 0x01,
0x08, 0x00,
0x06,
0x04,
0x00, 0x01,
0x98, 0x2c, 0xbc, 0xb1, 0x9f, 0x17,
0xc0, 0xa8, 0x64, 0x0a,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0xc0, 0xa8, 0x64, 0x05,
};
/*---------------------------------------------------------------------*
 * Initialization
 *---------------------------------------------------------------------*/
hpm_stat_t tsw_init(TSW_Type *ptr)
{
    tsw_dma_config_t config;
    hpm_enet_phy_bd_info_t bd_info;

    board_tsw_phy_get_bd_info(&bd_info);

    /* Disable all MACs(TX/RX) */
    tsw_ep_disable_all_mac_ctrl(ptr, tsw_mac_type_emac);

    tsw_ep_disable_all_mac_ctrl(ptr, tsw_mac_type_pmac);

    /* Set Mac Address */
    tsw_ep_set_mac_addr(ptr, BOARD_TSW_PORT, mac, true);

    /* Set MAC Mode: GMII, CLKSEL: refclk */
    tsw_ep_set_mac_mode(ptr, bd_info.port,
                        bd_info.if_type == HPM_ENET_PHY_INTERFACE_RGMII ?
                        tsw_mac_mode_gmii : tsw_mac_mode_mii);

    /* Enable all MACs(TX/RX) */
    tsw_ep_enable_all_mac_ctrl(ptr, tsw_mac_type_emac);

    tsw_ep_enable_all_mac_ctrl(ptr, tsw_mac_type_pmac);

    /* Clear CAM */
    tsw_clear_cam(ptr);

    /* Wait for cam clearing completion */
    board_delay_ms(10);

    /* Enable VLAN-ID 1 at all ports */
    tsw_set_cam_vlan_port(ptr);

    /* Get the default DMA config */
    tsw_get_default_dma_config(&config);

    /* Initialize DMA for sending */
    tsw_init_send(ptr, &config);

    /* Initialize DMA for receiving */
    tsw_init_recv(ptr, &config);

    for (uint8_t i = 0; i < TSW_RECV_DESC_COUNT; i++) {
        tsw_commit_recv_desc(ptr, recv_buff[i], TSW_RECV_BUFF_LEN, i);
    }

    /* Initialize PHY */
    if (tsw_phy_init() == NULL) {
        printf("TSW phy init failed !\n");
        return status_fail;
    }

    printf("TSW phy init passed !\n");
    return status_success;
}

bool tsw_get_link_status(void)
{
    return tsw_phy_link_up();
}

/*---------------------------------------------------------------------*
 * Main
 *---------------------------------------------------------------------*/
int main(void)
{
    tsw_fpe_config_t config;
    uint32_t value = 0;

    /* Initialize BSP */
    board_init();

    /* Initialize GPIOs */
    board_init_tsw_pins(BOARD_TSW);

    printf("This is a TSW demo: Frame Preemption Egress\n");

    board_timer_create(TSW_APP_TIMER_INTERVAL, tsw_phy_timer_isr);

    /* Set RTC increment */
    tsw_set_rtc_time_increment(BOARD_TSW, 10, 0);

    /* Initialize MAC and DMA */
    if (tsw_init(BOARD_TSW) == 0) {
        /* Prepare streams */
        memcpy(send_buff[0], data_buff, sizeof(data_buff));
        memcpy(send_buff[1], data_buff1, sizeof(data_buff1));

        /* Set FPE config */
        tsw_fpe_get_default_mms_ctrl_config(BOARD_TSW, BOARD_TSW_PORT, &config);
        tsw_fpe_set_mms_ctrl(BOARD_TSW, BOARD_TSW_PORT, &config);
        tsw_fpe_enable_mms(BOARD_TSW, BOARD_TSW_PORT);

        while (1) {
            tsw_phy_poll();

            if (tsw_get_link_status()) {
                tsw_set_tx_hdr_route((tx_hdr_desc_t *)send_buff[1], TSW_CPU_SEND_TO_PORT(BOARD_TSW_PORT), tsw_traffic_queue_1, 2);
                tsw_send_frame(BOARD_TSW, send_buff[1], TSW_DMA_FRAME_LEN(data_buff1), 1);

                tsw_set_tx_hdr_route((tx_hdr_desc_t *)send_buff[0], TSW_CPU_SEND_TO_PORT(BOARD_TSW_PORT), tsw_traffic_queue_0, 1);
                tsw_send_frame(BOARD_TSW, send_buff[0], TSW_DMA_FRAME_LEN(data_buff), 0);
                board_delay_ms(500);

                tsw_fpe_get_mms_statistics_counter(BOARD_TSW, BOARD_TSW_PORT, tsw_fpe_mms_fragment_tx_counter, &value);
                printf("FPE MMS Fragment Tx Counter: %d\n", value);

              printf("==================================================================\n");
            }

        }
    } else {
        printf("TSW initialization fails !!!\n");

        while (1) {

        }
    }

    return 0;
}
