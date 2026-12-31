/*
 * Copyright (c) 2024-2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include "board.h"
#include "hpm_tsw_drv.h"
#include "hpm_enet_phy.h"
#include "tsw_phy_common.h"

#ifndef DEST_MAC0
#define DEST_MAC0 (0x982cbcb19f17)
#endif

#ifndef DEST_MAC1
#define DEST_MAC1 (0x381428149078)
#endif

#ifndef DEST_MAC2
#define DEST_MAC2 (0x381428149079)
#endif

#ifndef DEST_MAC3
#define DEST_MAC3 (0x38142814907a)
#endif

#define APP_TSW BOARD_TSW
#define APP_TIMER_INTERVAL (1) /* 1 ms*/

uint8_t mac1[] = {0x98, 0x2c, 0xbc, 0xb1, 0x9f, 0x17};
uint8_t mac2[] = {0x98, 0x2c, 0xbc, 0xb1, 0x9f, 0x18};
uint8_t mac3[] = {0x98, 0x2c, 0xbc, 0xb1, 0x9f, 0x19};

static uint32_t sys_tick = 0;
static hpm_enet_phy_dev_t *tsw_phy[BOARD_TSW_PORT_NUM];

static const uint8_t dest_port[] = {tsw_dst_port_1, tsw_dst_port_2, tsw_dst_port_3};

static void print_mac_addr(const uint8_t *mac)
{
    printf("%02x:%02x:%02x:%02x:%02x:%02x",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

static void print_lookup_mac(uint64_t mac)
{
    printf("%02x:%02x:%02x:%02x:%02x:%02x",
           (unsigned int)((mac >> 40) & 0xffU), (unsigned int)((mac >> 32) & 0xffU),
           (unsigned int)((mac >> 24) & 0xffU), (unsigned int)((mac >> 16) & 0xffU),
           (unsigned int)((mac >> 8) & 0xffU), (unsigned int)(mac & 0xffU));
}

static void print_tsn_switch_port_info(void)
{
    static const uint8_t * const port_mac[] = {mac1, mac2, mac3};
    static const uint64_t lookup_mac[] = {DEST_MAC1, DEST_MAC2, DEST_MAC3};
    static const char * const port_itf[] = {"MII", "MII", "RGMII"};
    static const char * const port_speed[] = {"100Mbps", "100Mbps", "1000Mbps"};

    for (uint8_t i = 0; i < BOARD_TSW_PORT_NUM; i++) {
        printf("Port%u: %s %s, Switch MAC ", i + 1U, port_itf[i], port_speed[i]);
        print_mac_addr(port_mac[i]);
        printf(", Lookup dest MAC ");
        print_lookup_mac(lookup_mac[i]);
        printf("\n");
    }
}

static tsw_port_speed_t tsw_speed_map(hpm_enet_phy_speed_t speed)
{
    switch (speed) {
    case HPM_ENET_PHY_SPEED_10M:
        return tsw_port_speed_10mbps;
    case HPM_ENET_PHY_SPEED_100M:
        return tsw_port_speed_100mbps;
    case HPM_ENET_PHY_SPEED_1000M:
        return tsw_port_speed_1000mbps;
    default:
        return tsw_port_speed_100mbps;
    }
}

static void tsw_phy_link_cb(hpm_enet_phy_dev_t *phydev, void *priv,
                            hpm_enet_phy_link_event_t event,
                            hpm_enet_phy_speed_t speed,
                            hpm_enet_phy_duplex_t duplex)
{
    uint8_t port = (uint8_t)phydev->bd_info.port;
    uint8_t addr = (uint8_t)phydev->bd_info.phy_addr;

    (void)priv;

    if (event == HPM_ENET_PHY_LINK_DOWN) {
        printf("Port%u(%s@%u): link down\n",
               port + 1U, hpm_enet_phy_get_name(phydev), addr);
        tsw_clear_unknown_frame_action(BOARD_TSW, dest_port[port]);
        tsw_clear_broadcast_frame_action(BOARD_TSW, dest_port[port]);
        return;
    }

    printf("Port%u(%s@%u): link up, %s, %s\n", port + 1U,
           hpm_enet_phy_get_name(phydev), addr,
           hpm_enet_phy_speed_str(speed), hpm_enet_phy_duplex_str(duplex));

    if (duplex != HPM_ENET_PHY_DUPLEX_FULL) {
        printf("Error: PHY is in half duplex now, but TSW MAC supports only full duplex mode!\n");
        return;
    }

    tsw_set_port_speed(BOARD_TSW, port, tsw_speed_map(speed));
    tsw_set_unknown_frame_action(BOARD_TSW, dest_port[port]);
    tsw_set_broadcast_frame_action(BOARD_TSW, dest_port[port]);
}

static void tsw_switch_phy_init(void)
{
    for (uint8_t idx = 0; idx < BOARD_TSW_PORT_NUM; idx++) {
        hpm_enet_phy_bd_info_t bd_info;
        hpm_stat_t stat;

        stat = board_tsw_phy_get_bd_info_by_idx(idx, &bd_info);
        if (stat != status_success) {
            printf("TSN PHY %u: bd_info failed\n", idx + 1U);
            continue;
        }

        tsw_phy[idx] = hpm_enet_phy_create(&bd_info);
        if (tsw_phy[idx] == NULL) {
            printf("TSN PHY %u: create failed\n", idx + 1U);
            continue;
        }

        printf("Port%u(%s@%u): id=0x%08lx\n", idx + 1U,
               hpm_enet_phy_get_name(tsw_phy[idx]),
               (uint32_t)tsw_phy[idx]->bd_info.phy_addr,
               (unsigned long)tsw_phy[idx]->phy_id);

        hpm_enet_phy_register_adjust_link(tsw_phy[idx], tsw_phy_link_cb, (void *)(uintptr_t)idx);
        hpm_enet_phy_poll_start(tsw_phy[idx]);
    }
}

void sys_timer_callback(void)
{
    sys_tick++;

    if (sys_tick % (2000 * APP_TIMER_INTERVAL) == 0) {
        tsw_phy_timer_isr();
    }
}

int main(void)
{
    board_init();

    board_init_tsw_pins(APP_TSW);

    printf("This is a TSN switch demo\n");

    /* Disable All MACs(TX/RX) */
    tsw_ep_disable_all_mac_ctrl(APP_TSW, tsw_mac_type_emac);

    /* Set Mac Address */
    tsw_ep_set_mac_addr(APP_TSW, TSW_TSNPORT_PORT1, mac1, true);
    tsw_ep_set_mac_addr(APP_TSW, TSW_TSNPORT_PORT2, mac2, true);
    tsw_ep_set_mac_addr(APP_TSW, TSW_TSNPORT_PORT3, mac3, true);

    /* Set MAC Mode, port number and interface come from the board info */
    for (uint8_t idx = 0; idx < BOARD_TSW_PORT_NUM; idx++) {
        hpm_enet_phy_bd_info_t bd_info;

        if (board_tsw_phy_get_bd_info_by_idx(idx, &bd_info) != status_success) {
            continue;
        }

        tsw_ep_set_mac_mode(APP_TSW, bd_info.port,
                            bd_info.if_type == HPM_ENET_PHY_INTERFACE_RGMII ?
                            tsw_mac_mode_gmii : tsw_mac_mode_mii);
    }

    /* Enable All MACs(TX/RX) */
    tsw_ep_enable_all_mac_ctrl(APP_TSW, tsw_mac_type_emac);

    /* Clear CAM */
    tsw_clear_cam(APP_TSW);

    /* Wait for cam clearing completion */
    board_delay_ms(10);

    /* Enable VLAN-ID 1 at all ports */
    tsw_set_cam_vlan_port(APP_TSW);

    /* Set unknown frames to no ports */
    tsw_set_unknown_frame_action(APP_TSW, tsw_dst_port_null);

    /* Set broadcast frames to no ports */
    tsw_set_broadcast_frame_action(APP_TSW, tsw_dst_port_null);

    /* Set a lookup table */
    tsw_set_lookup_table(APP_TSW, 0, tsw_dst_port_1,  DEST_MAC1);
    tsw_set_lookup_table(APP_TSW, 1, tsw_dst_port_2,  DEST_MAC2);
    tsw_set_lookup_table(APP_TSW, 2, tsw_dst_port_3,  DEST_MAC3);

    /* Set all ports to Store & Forward mode */
    tsw_enable_store_forward_mode(APP_TSW, TSW_TSNPORT_PORT1);
    tsw_enable_store_forward_mode(APP_TSW, TSW_TSNPORT_PORT2);
    tsw_enable_store_forward_mode(APP_TSW, TSW_TSNPORT_PORT3);

    tsw_switch_phy_init();

    /* Start a board timer */
    board_timer_create(APP_TIMER_INTERVAL, sys_timer_callback);

    printf("\n===========================================================Tips=======================================================================\n");
    printf("Here are three TSN switch ports\n");
    printf("1. Network devices can be connected to TSN switch ports.\n");
    printf("2. If no specified MAC address is defined, frames will be forwarded to all ports.\n");
    printf("3. If one or more specified MAC addresses are defined, frames will be forwarded to the matched destination port(s).\n");
    print_tsn_switch_port_info();
    printf("\n======================================================================================================================================\n");

    while (1) {
        tsw_phy_poll();
    }

    return 0;
}
