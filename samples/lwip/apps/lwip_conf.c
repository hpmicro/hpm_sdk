/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "lwip_conf.h"

#include <stdbool.h>
#include <stdio.h>

#include "board.h"
#include "hpm_common.h"
#include "hpm_interrupt.h"
#include "hpm_enet_phy.h"
#include "hpm_ethernetif.h"

#include "lwip/opt.h"
#include "lwip/ip4_addr.h"
#include "lwip/netif.h"
#include "netif/ethernet.h"
#if !NO_SYS
#include "lwip/tcpip.h"
#include "lwip/netifapi.h"
#endif
#if LWIP_DHCP
#include "lwip/dhcp.h"
#endif

/* ------------------------------------------------------------------ */
/* Port selection                                                      */
/* ------------------------------------------------------------------ */

#ifndef CONFIG_ENET0_EN
#define CONFIG_ENET0_EN         (1)
#endif
#ifndef CONFIG_ENET1_EN
#define CONFIG_ENET1_EN         (1)
#endif
#ifndef CONFIG_ENET0_DHCP_EN
#define CONFIG_ENET0_DHCP_EN    (0)
#endif
#ifndef CONFIG_ENET1_DHCP_EN
#define CONFIG_ENET1_DHCP_EN    (0)
#endif

/* A port is usable only when asked for and present on the board. */
#if (BOARD_ENET_COUNT > 0) && CONFIG_ENET0_EN
#define LWIP_CONF_ENET0_EN      1
#else
#define LWIP_CONF_ENET0_EN      0
#endif
#if (BOARD_ENET_COUNT > 1) && CONFIG_ENET1_EN
#define LWIP_CONF_ENET1_EN      1
#else
#define LWIP_CONF_ENET1_EN      0
#endif

/* Board-selected default netif (falls back to the other port). */
#ifndef BOARD_ENET_DEF_IDX
#define BOARD_ENET_DEF_IDX      0
#endif

/* ------------------------------------------------------------------ */
/* Port 0                                                              */
/* ------------------------------------------------------------------ */

#if LWIP_CONF_ENET0_EN
static struct netif netif_enet0;

static struct netif *lwip_conf_init_enet0(void)
{
    hpm_lwip_bd_info_t bd;
    hpm_enet_phy_bd_info_t phy_bd;
    hpm_enet_phy_dev_t *phydev;

    if (board_enet_phy_get_bd_info_by_idx(0, &phy_bd) != status_success) {
        return NULL;
    }
    phydev = hpm_enet_phy_create(&phy_bd);
    if (phydev == NULL) {
        return NULL;
    }
    hpm_enet_phy_poll_start(phydev);

    if (board_enet_get_bd_info_by_idx(0, &bd) != status_success) {
        return NULL;
    }

#if defined(CONFIG_ENET0_RX_DESC_NUM) && (CONFIG_ENET0_RX_DESC_NUM)
    bd.rxdesc_num = CONFIG_ENET0_RX_DESC_NUM;
#endif
#if defined(CONFIG_ENET0_TX_DESC_NUM) && (CONFIG_ENET0_TX_DESC_NUM)
    bd.txdesc_num = CONFIG_ENET0_TX_DESC_NUM;
#endif

#if NO_SYS
    if (netif_add(&netif_enet0, IP4_ADDR_ANY, IP4_ADDR_ANY, IP4_ADDR_ANY, &bd,
                  hpm_lwip_ethernetif_init, ethernet_input) == NULL) {
        return NULL;
    }
#else
    if (netifapi_netif_add(&netif_enet0, IP4_ADDR_ANY, IP4_ADDR_ANY, IP4_ADDR_ANY, &bd,
                           hpm_lwip_ethernetif_init, tcpip_input) != ERR_OK) {
        return NULL;
    }
#endif

    if (hpm_lwip_enet_bind_phy(&netif_enet0, phydev) != ERR_OK) {
        return NULL;
    }

#if !(LWIP_DHCP && CONFIG_ENET0_DHCP_EN)
    ip4_addr_t ip;
    ip4_addr_t mask;
    ip4_addr_t gw;

    if ((ip4addr_aton(HPM_STRINGIFY(LWIP_CONF_IP0), &ip) == 0) ||
        (ip4addr_aton(HPM_STRINGIFY(LWIP_CONF_MASK0), &mask) == 0) ||
        (ip4addr_aton(HPM_STRINGIFY(LWIP_CONF_GW0), &gw) == 0)) {
        return NULL;
    }
#if !NO_SYS
    if (netifapi_netif_set_addr(&netif_enet0, &ip, &mask, &gw) != ERR_OK) {
        return NULL;
    }
#else
    netif_set_addr(&netif_enet0, &ip, &mask, &gw);
#endif
#endif

    /* The DHCP client requires an up netif. */
#if !NO_SYS
    if (netifapi_netif_set_up(&netif_enet0) != ERR_OK) {
        return NULL;
    }
#else
    netif_set_up(&netif_enet0);
#endif

#if LWIP_DHCP && CONFIG_ENET0_DHCP_EN
#if !NO_SYS
    LOCK_TCPIP_CORE();
    (void)dhcp_start(&netif_enet0);
    UNLOCK_TCPIP_CORE();
#else
    (void)dhcp_start(&netif_enet0);
#endif
#endif

    return &netif_enet0;
}
#endif /* LWIP_CONF_ENET0_EN */

/* ------------------------------------------------------------------ */
/* Port 1                                                              */
/* ------------------------------------------------------------------ */

#if LWIP_CONF_ENET1_EN
static struct netif netif_enet1;

static struct netif *lwip_conf_init_enet1(void)
{
    hpm_lwip_bd_info_t bd;
    hpm_enet_phy_bd_info_t phy_bd;
    hpm_enet_phy_dev_t *phydev;

    if (board_enet_phy_get_bd_info_by_idx(1, &phy_bd) != status_success) {
        return NULL;
    }
    phydev = hpm_enet_phy_create(&phy_bd);
    if (phydev == NULL) {
        return NULL;
    }
    hpm_enet_phy_poll_start(phydev);

    if (board_enet_get_bd_info_by_idx(1, &bd) != status_success) {
        return NULL;
    }

#if defined(CONFIG_ENET1_RX_DESC_NUM) && (CONFIG_ENET1_RX_DESC_NUM)
    bd.rxdesc_num = CONFIG_ENET1_RX_DESC_NUM;
#endif
#if defined(CONFIG_ENET1_TX_DESC_NUM) && (CONFIG_ENET1_TX_DESC_NUM)
    bd.txdesc_num = CONFIG_ENET1_TX_DESC_NUM;
#endif

#if NO_SYS
    if (netif_add(&netif_enet1, IP4_ADDR_ANY, IP4_ADDR_ANY, IP4_ADDR_ANY, &bd,
                  hpm_lwip_ethernetif_init, ethernet_input) == NULL) {
        return NULL;
    }
#else
    if (netifapi_netif_add(&netif_enet1, IP4_ADDR_ANY, IP4_ADDR_ANY, IP4_ADDR_ANY, &bd,
                           hpm_lwip_ethernetif_init, tcpip_input) != ERR_OK) {
        return NULL;
    }
#endif

    if (hpm_lwip_enet_bind_phy(&netif_enet1, phydev) != ERR_OK) {
        return NULL;
    }

#if !(LWIP_DHCP && CONFIG_ENET1_DHCP_EN)
    ip4_addr_t ip;
    ip4_addr_t mask;
    ip4_addr_t gw;

    if ((ip4addr_aton(HPM_STRINGIFY(LWIP_CONF_IP1), &ip) == 0) ||
        (ip4addr_aton(HPM_STRINGIFY(LWIP_CONF_MASK1), &mask) == 0) ||
        (ip4addr_aton(HPM_STRINGIFY(LWIP_CONF_GW1), &gw) == 0)) {
        return NULL;
    }
#if !NO_SYS
    if (netifapi_netif_set_addr(&netif_enet1, &ip, &mask, &gw) != ERR_OK) {
        return NULL;
    }
#else
    netif_set_addr(&netif_enet1, &ip, &mask, &gw);
#endif
#endif

    /* The DHCP client requires an up netif. */
#if !NO_SYS
    if (netifapi_netif_set_up(&netif_enet1) != ERR_OK) {
        return NULL;
    }
#else
    netif_set_up(&netif_enet1);
#endif

#if LWIP_DHCP && CONFIG_ENET1_DHCP_EN
#if !NO_SYS
    LOCK_TCPIP_CORE();
    (void)dhcp_start(&netif_enet1);
    UNLOCK_TCPIP_CORE();
#else
    (void)dhcp_start(&netif_enet1);
#endif
#endif

    return &netif_enet1;
}
#endif /* LWIP_CONF_ENET1_EN */

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

int lwip_conf_init_all(void)
{
#if !LWIP_CONF_ENET0_EN && !LWIP_CONF_ENET1_EN
    printf("[lwip_conf] no ENET port is enabled\n");
    return -1;
#else
    struct netif *netif0 = NULL;
    struct netif *netif1 = NULL;
    struct netif *def;

#if LWIP_CONF_ENET0_EN
    netif0 = lwip_conf_init_enet0();
    if (netif0 == NULL) {
        printf("[lwip_conf] port 0: init failed\n");
    }
#endif
#if LWIP_CONF_ENET1_EN
    netif1 = lwip_conf_init_enet1();
    if (netif1 == NULL) {
        printf("[lwip_conf] port 1: init failed\n");
    }
#endif

#if BOARD_ENET_DEF_IDX == 1
    def = (netif1 != NULL) ? netif1 : netif0;
#else
    def = (netif0 != NULL) ? netif0 : netif1;
#endif

    if (def == NULL) {
        printf("[lwip_conf] no ENET port is enabled\n");
        return -1;
    }

#if NO_SYS
    netif_set_default(def);
#else
    netifapi_netif_set_default(def);
#endif
    hpm_lwip_enet_phy_poll_start();
    return 0;
#endif
}

static void lwip_conf_ext_cb(struct netif *netif, netif_nsc_reason_t reason,
                             const netif_ext_callback_args_t *args)
{
    char name[NETIF_NAMESIZE];
    char ip[IP4ADDR_STRLEN_MAX];
    char mask[IP4ADDR_STRLEN_MAX];
    char gw[IP4ADDR_STRLEN_MAX];
    const char *ifname;

    (void)args;

    if ((reason & LWIP_NSC_IPV4_SETTINGS_CHANGED) == 0) {
        return;
    }

    ifname = netif_index_to_name(netif_get_index(netif), name);
    if (ifname == NULL) {
        ifname = "?";
    }
    ip4addr_ntoa_r(netif_ip4_addr(netif), ip, sizeof(ip));
    ip4addr_ntoa_r(netif_ip4_netmask(netif), mask, sizeof(mask));
    ip4addr_ntoa_r(netif_ip4_gw(netif), gw, sizeof(gw));
    printf("[lwip_conf] %s IPv4 %s/%s gw %s\n", ifname, ip, mask, gw);
}

void lwip_conf_status_register(void)
{
    static netif_ext_callback_t ext_cb;
    static bool added;

    if (added) {
        return;
    }
#if !NO_SYS
    LOCK_TCPIP_CORE();
    netif_add_ext_callback(&ext_cb, lwip_conf_ext_cb);
    UNLOCK_TCPIP_CORE();
#else
    netif_add_ext_callback(&ext_cb, lwip_conf_ext_cb);
#endif
    added = true;
}

/* ------------------------------------------------------------------ */
/* ENET interrupts (RTOS only: NO_SYS services the port by polling)    */
/* ------------------------------------------------------------------ */

#if !NO_SYS && LWIP_CONF_ENET0_EN
SDK_DECLARE_EXT_ISR_M(IRQn_ENET0, isr_enet0)
void isr_enet0(void)
{
    hpm_lwip_enet_irq_handle(&netif_enet0);
}
#endif

#if !NO_SYS && LWIP_CONF_ENET1_EN
SDK_DECLARE_EXT_ISR_M(IRQn_ENET1, isr_enet1)
void isr_enet1(void)
{
    hpm_lwip_enet_irq_handle(&netif_enet1);
}
#endif
