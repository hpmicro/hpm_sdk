/*
 * Copyright (c) 2023-2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include <stdio.h>

#include "board.h"
#include "hpm_enet_phy.h"
#include "lwip/init.h"
#include "lwip/ip_addr.h"
#include "lwip/netif.h"
#include "netif/ethernet.h"

#include "network.h"

struct netif gnetif;

hpm_stat_t network_init(void)
{
    hpm_lwip_bd_info_t bd;
    hpm_enet_phy_bd_info_t phy_bd;
    hpm_enet_phy_dev_t *phydev;
    ip_addr_t ipaddr;
    ip_addr_t netmask;
    ip_addr_t gw;

    printf("LwIP Version: %s\n", LWIP_VERSION_STRING);

    lwip_init();

    if (board_enet_phy_get_bd_info(&phy_bd) != status_success) {
        return status_fail;
    }

    phydev = hpm_enet_phy_create(&phy_bd);
    if (phydev == NULL) {
        return status_fail;
    }
    hpm_enet_phy_poll_start(phydev);

    if (board_enet_get_bd_info(&bd) != status_success) {
        return status_fail;
    }

    /* modbus is a control protocol with one short request/response at a time */
    bd.rxdesc_num = 20U;
    bd.txdesc_num = 20U;

    IP_ADDR4(&ipaddr, IP_ADDR0, IP_ADDR1, IP_ADDR2, IP_ADDR3);
    IP_ADDR4(&netmask, NETMASK_ADDR0, NETMASK_ADDR1, NETMASK_ADDR2, NETMASK_ADDR3);
    IP_ADDR4(&gw, GW_ADDR0, GW_ADDR1, GW_ADDR2, GW_ADDR3);

    if (netif_add(&gnetif, &ipaddr, &netmask, &gw, &bd, &hpm_lwip_ethernetif_init,
                  &ethernet_input) == NULL) {
        return status_fail;
    }

    if (hpm_lwip_enet_bind_phy(&gnetif, phydev) != ERR_OK) {
        return status_fail;
    }

    netif_set_default(&gnetif);

    /*
     * Administrative and physical link states are independent in lwIP.
     * The port updates the latter after auto-negotiation.
     */
    netif_set_up(&gnetif);

    /* Drives the 1 Hz PHY poll that reports link up/down to lwIP. */
    hpm_lwip_enet_phy_poll_start();

    printf("IPv4 Address: %s\n", ipaddr_ntoa(&gnetif.ip_addr));
    printf("IPv4 Netmask: %s\n", ipaddr_ntoa(&gnetif.netmask));
    printf("IPv4 Gateway: %s\n", ipaddr_ntoa(&gnetif.gw));

    return status_success;
}
