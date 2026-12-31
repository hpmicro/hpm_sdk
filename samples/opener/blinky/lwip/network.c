/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include <stdio.h>

#include "board.h"
#include "hpm_enet_phy.h"
#include "lwip/dhcp.h"
#include "lwip/ip_addr.h"
#include "lwip/netif.h"
#include "lwip/netifapi.h"
#include "lwip/tcpip.h"
#include "netif/ethernet.h"

#include "network.h"

struct netif gnetif;

hpm_stat_t network_init(void (*link_cb)(struct netif *netif))
{
    hpm_lwip_bd_info_t bd;
    hpm_enet_phy_bd_info_t phy_bd;
    hpm_enet_phy_dev_t *phydev;
    ip_addr_t ipaddr;
    ip_addr_t netmask;
    ip_addr_t gw;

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

    bd.rxdesc_num = 20U;
    bd.txdesc_num = 20U;

    IP_ADDR4(&ipaddr, IP_ADDR0, IP_ADDR1, IP_ADDR2, IP_ADDR3);
    IP_ADDR4(&netmask, NETMASK_ADDR0, NETMASK_ADDR1, NETMASK_ADDR2, NETMASK_ADDR3);
    IP_ADDR4(&gw, GW_ADDR0, GW_ADDR1, GW_ADDR2, GW_ADDR3);

    if (netifapi_netif_add(&gnetif, &ipaddr, &netmask, &gw, &bd,
                           hpm_lwip_ethernetif_init, tcpip_input) != ERR_OK) {
        return status_fail;
    }

    LOCK_TCPIP_CORE();
    if (hpm_lwip_enet_bind_phy(&gnetif, phydev) != ERR_OK) {
        UNLOCK_TCPIP_CORE();
        return status_fail;
    }
    netif_set_default(&gnetif);
    if (link_cb != NULL) {
        netif_set_link_callback(&gnetif, link_cb);
    }
    netif_set_up(&gnetif);
    UNLOCK_TCPIP_CORE();

    LOCK_TCPIP_CORE();
    hpm_lwip_enet_phy_poll_start();
    UNLOCK_TCPIP_CORE();

#if LWIP_DHCP
    LOCK_TCPIP_CORE();
    dhcp_start(&gnetif);
    UNLOCK_TCPIP_CORE();
#endif

    printf("IPv4 Address: %s\n", ipaddr_ntoa(&gnetif.ip_addr));

    return status_success;
}

#if !NO_SYS
#if (BOARD_ENET_DEF_IDX == 0)
SDK_DECLARE_EXT_ISR_M(IRQn_ENET0, isr_enet0)
void isr_enet0(void)
{
    hpm_lwip_enet_irq_handle(&gnetif);
}
#else
SDK_DECLARE_EXT_ISR_M(IRQn_ENET1, isr_enet1)
void isr_enet1(void)
{
    hpm_lwip_enet_irq_handle(&gnetif);
}
#endif
#endif
