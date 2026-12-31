/*
 * Copyright (c) 2024-2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

/*---------------------------------------------------------------------*
 * Includes
 *---------------------------------------------------------------------*/
#include "stmid_frer_egress.h"
#include "stmid_frer_cb_ports.h"

static const uint8_t cb_ports[] = {
#if APP_TSN_CB_SEL_P1
    TSW_TSNPORT_PORT1,
#endif
#if APP_TSN_CB_SEL_P2
    TSW_TSNPORT_PORT2,
#endif
#if APP_TSN_CB_SEL_P3
    TSW_TSNPORT_PORT3,
#endif
};

static hpm_enet_phy_dev_t *cb_phy[APP_TSN_CB_PORT_COUNT];
static bool cb_link_up[APP_TSN_CB_PORT_COUNT];

uint8_t mac[] = {0x98, 0x2c, 0xbc, 0xb1, 0x9f, 0x17};
uint8_t mac_dst[] = {APP_TSN_CB_DEST_MAC_B(0), APP_TSN_CB_DEST_MAC_B(1), APP_TSN_CB_DEST_MAC_B(2), APP_TSN_CB_DEST_MAC_B(3), APP_TSN_CB_DEST_MAC_B(4), APP_TSN_CB_DEST_MAC_B(5)};

ATTR_PLACE_AT_NONCACHEABLE_BSS_WITH_ALIGNMENT(TSW_SOC_DATA_BUS_WIDTH) uint8_t send_buff[TSW_SEND_DESC_COUNT][TSW_SEND_BUFF_LEN];
ATTR_PLACE_AT_NONCACHEABLE_BSS_WITH_ALIGNMENT(TSW_SOC_DATA_BUS_WIDTH) uint8_t recv_buff[TSW_RECV_DESC_COUNT][TSW_RECV_BUFF_LEN];
ATTR_PLACE_AT_NONCACHEABLE_INIT_WITH_ALIGNMENT(4) uint8_t data_buff[] = {
0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00,
APP_TSN_CB_DEST_MAC_B(0), APP_TSN_CB_DEST_MAC_B(1), APP_TSN_CB_DEST_MAC_B(2), APP_TSN_CB_DEST_MAC_B(3), APP_TSN_CB_DEST_MAC_B(4), APP_TSN_CB_DEST_MAC_B(5),
0x98, 0x2c, 0xbc, 0xb1, 0x9f, 0x17,
#ifdef APP_TSN_CB_VLAN_SRC_VID
0x81, 0x00,
APP_TSN_CB_ACT_TCI_HI(APP_TSN_CB_VLAN_SRC_VID), APP_TSN_CB_ACT_TCI_LO(APP_TSN_CB_VLAN_SRC_VID),
#endif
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

static tsw_port_speed_t cb_speed_map(hpm_enet_phy_speed_t speed)
{
    switch (speed) {
    case HPM_ENET_PHY_SPEED_10M:
        return tsw_port_speed_10mbps;
    case HPM_ENET_PHY_SPEED_100M:
        return tsw_port_speed_100mbps;
    default:
        return tsw_port_speed_1000mbps;
    }
}

static void cb_phy_link_cb(hpm_enet_phy_dev_t *phydev, void *priv,
                           hpm_enet_phy_link_event_t event,
                           hpm_enet_phy_speed_t speed,
                           hpm_enet_phy_duplex_t duplex)
{
    uint8_t index = (uint8_t)(uintptr_t)priv;
    uint8_t port = cb_ports[index];

    (void)phydev;

    if (event == HPM_ENET_PHY_LINK_DOWN) {
        cb_link_up[index] = false;
        printf("Port%u Link Status: Down\n", port + 1U);
        return;
    }
    if (duplex != HPM_ENET_PHY_DUPLEX_FULL) {
        cb_link_up[index] = false;
        printf("Port%u Error: PHY is in half duplex now, but TSW MAC supports only full duplex mode!\n", port + 1U);
        return;
    }

    cb_link_up[index] = true;
    tsw_set_port_speed(BOARD_TSW, port, cb_speed_map(speed));
    printf("Port%u Link Status: Up\n", port + 1U);
    printf("Port%u Link Speed:  %s\n", port + 1U, hpm_enet_phy_speed_str(speed));
    printf("Port%u Link Duplex: %s\n", port + 1U, hpm_enet_phy_duplex_str(duplex));
}

/*---------------------------------------------------------------------*
 * Initialization
 *---------------------------------------------------------------------*/
hpm_stat_t tsw_init(TSW_Type *ptr)
{
    tsw_dma_config_t config;
    hpm_enet_phy_bd_info_t bd_info;
    hpm_stat_t stat;

    /* Disable all MACs(TX/RX) */
    tsw_ep_disable_all_mac_ctrl(ptr, tsw_mac_type_emac);

    /* Set MAC address and mode on selected TSW ports */
    for (uint8_t i = 0; i < ARRAY_SIZE(cb_ports); i++) {
        stat = board_tsw_phy_get_bd_info_by_idx(cb_ports[i], &bd_info);
        if (stat != status_success) {
            return stat;
        }
        tsw_ep_set_mac_addr(ptr, bd_info.port, mac, true);
        tsw_ep_set_mac_mode(ptr, bd_info.port,
                            bd_info.if_type == HPM_ENET_PHY_INTERFACE_RGMII ?
                            tsw_mac_mode_gmii : tsw_mac_mode_mii);
    }

    /* Enable all MACs(TX/RX) */
    tsw_ep_enable_all_mac_ctrl(ptr, tsw_mac_type_emac);

    /* Clear CAM */
    tsw_clear_cam(ptr);

    /* Wait for cam clearing completion */
    board_delay_ms(10);

    /* Enable VLAN-ID 1 at all ports */
    tsw_set_cam_vlan_port(ptr);

    /* Set unknown frames to no ports */
    tsw_set_unknown_frame_action(ptr, tsw_dst_port_null);

    /* Set broadcast frames to no ports */
    tsw_set_broadcast_frame_action(ptr, tsw_dst_port_null);

    /* Set matched frames to the selected CB ports */
    app_tsn_cb_set_lookup(ptr, APP_TSN_CB_DST_PORTS, 1U);

    /* Get the default DMA config */
    tsw_get_default_dma_config(&config);

    /* Initialize DMA for sending */
    tsw_init_send(ptr, &config);

    /* Initialize DMA for receiving */
    tsw_init_recv(ptr, &config);

    for (uint8_t i = 0; i < TSW_RECV_DESC_COUNT; i++) {
        tsw_commit_recv_desc(ptr, recv_buff[i], TSW_RECV_BUFF_LEN, i);
    }

    for (uint8_t i = 0; i < ARRAY_SIZE(cb_ports); i++) {
        stat = board_tsw_phy_get_bd_info_by_idx(cb_ports[i], &bd_info);
        if (stat != status_success) {
            printf("TSW phy init failed !\n");
            return stat;
        }
        cb_phy[i] = hpm_enet_phy_create(&bd_info);
        if (cb_phy[i] == NULL) {
            printf("TSW phy init failed !\n");
            return status_fail;
        }
        hpm_enet_phy_register_adjust_link(cb_phy[i], cb_phy_link_cb, (void *)(uintptr_t)i);
        if (hpm_enet_phy_poll_start(cb_phy[i]) != 0) {
            printf("TSW phy init failed !\n");
            return status_fail;
        }
    }

    printf("TSW phy init passed !\n");
    return status_success;
}

bool tsw_get_link_status(void)
{
    for (uint8_t i = 0; i < ARRAY_SIZE(cb_ports); i++) {
        if (cb_link_up[i]) {
            return true;
        }
    }
    return false;
}

/*---------------------------------------------------------------------*
 * Main
 *---------------------------------------------------------------------*/
int main(void)
{
    tsw_cb_stmid_entry_t cb_stmid_entry;
    hpm_stat_t send_stat;

    /* Initialize BSP */
    board_init();

    /* Initialize GPIOs */
    board_init_tsw_pins(BOARD_TSW);

    printf("This is a TSW demo: CB Stmid Frer Egress\n");
    printf("CB multipath:");
    for (uint8_t i = 0; i < ARRAY_SIZE(cb_ports); i++) {
        printf("%sPort%u", (i == 0U) ? " " : " + ", cb_ports[i] + 1U);
    }
    printf("\n");

#if APP_TSN_CB_ACTCTL != 0
    printf("CB actctl: %u\n", APP_TSN_CB_ACTCTL);
#endif

    board_timer_create(TSW_APP_TIMER_INTERVAL, tsw_phy_timer_isr);

    /* Set RTC increment */
    tsw_set_rtc_time_increment(BOARD_TSW, 10, 0);

    /* Initialize MAC and DMA */
    if (tsw_init(BOARD_TSW) == 0) {
        memcpy(send_buff[0], data_buff, sizeof(data_buff));

        app_tsn_cb_set_stmid_entry(&cb_stmid_entry, mac_dst, true);
        tsw_cb_stmid_ingress_set_entry(BOARD_TSW, &cb_stmid_entry);
        tsw_cb_frer_ingress_enable_rtag(BOARD_TSW);
        tsw_cb_frer_set_msec_cycles(BOARD_TSW, clock_get_frequency(APP_TSN_CB_SYS_CLK_NAME) / 1000U);

        while (1) {
            tsw_phy_poll();

            if (tsw_get_link_status()) {
                tsw_set_tx_hdr_route((tx_hdr_desc_t *)send_buff[0], TSW_CPU_SEND_TO_LOOKUP, tsw_traffic_queue_0, 1);
                send_stat = tsw_send_frame(BOARD_TSW, send_buff[0], TSW_DMA_FRAME_LEN(data_buff), 0);
                board_delay_ms(500);

                memset(&cb_stmid_entry, 0x00, sizeof(cb_stmid_entry));
                cb_stmid_entry.idx = 0;
                tsw_cb_stmid_ingress_get_entry(BOARD_TSW, &cb_stmid_entry);
                printf("Stream Match Count: %d,  SeqNo: %d", cb_stmid_entry.match, cb_stmid_entry.seqnum);
                if (send_stat != status_success) {
                    printf(", tsw send fail: %d", send_stat);
                }
                printf("\n");
            }
        }
    } else {
        printf("TSW initialization fails !!!\n");

        while (1) {

        }
    }

    return 0;
}
