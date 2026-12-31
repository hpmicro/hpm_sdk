/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "ifconfig.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#include "lwip/opt.h"
#include "lwip/netif.h"
#include "lwip/ip4_addr.h"
#if !NO_SYS
#include "lwip/netifapi.h"
#endif

/* ------------------------------------------------------------------ */
/* helpers                                                            */
/* ------------------------------------------------------------------ */

static bool ifc_is_number(const char *str)
{
    if (*str == '\0') {
        return false;
    }
    for (; *str != '\0'; str++) {
        if (*str < '0' || *str > '9') {
            return false;
        }
    }
    return true;
}

/* <if>: number -> lwIP netif index, otherwise -> netif name. */
static struct netif *ifc_find(const char *spec)
{
    return ifc_is_number(spec) ? netif_get_by_index((u8_t)atoi(spec)) : netif_find(spec);
}

static void ifc_show(const struct netif *n)
{
    char name[NETIF_NAMESIZE];
    char ip[IP4ADDR_STRLEN_MAX];
    char mask[IP4ADDR_STRLEN_MAX];
    char gw[IP4ADDR_STRLEN_MAX];
    const char *nm;
    uint8_t i;

    ip4addr_ntoa_r(netif_ip4_addr(n), ip, sizeof(ip));
    ip4addr_ntoa_r(netif_ip4_netmask(n), mask, sizeof(mask));
    ip4addr_ntoa_r(netif_ip4_gw(n), gw, sizeof(gw));
    nm = netif_index_to_name(netif_get_index(n), name);

    printf("%s: index=%u flags=%s%s mtu=%u%s\n",
           (nm != NULL) ? nm : "?", (unsigned)netif_get_index(n),
           netif_is_up(n) ? "UP" : "DOWN",
           netif_is_link_up(n) ? ",LINK" : "",
           (unsigned)n->mtu,
           (netif_default == n) ? " (default)" : "");
    printf("    inet %s netmask %s gw %s\n", ip, mask, gw);
    printf("    ether ");
    for (i = 0; i < n->hwaddr_len; i++) {
        printf("%s%02x", (i != 0U) ? ":" : "", n->hwaddr[i]);
    }
    printf("\n");
}

/*
 * The netif_set_*() functions return void in NO_SYS builds, while the
 * netifapi_* proxies (RTOS, they run in the tcpip thread) return err_t.
 * Hence the slightly different shape of the two branches below.
 */
static int ifc_set_addr(struct netif *n, const ip4_addr_t *ip,
                        const ip4_addr_t *mask, const ip4_addr_t *gw)
{
#if NO_SYS
    netif_set_addr(n, ip, mask, gw);
    return 0;
#else
    return (netifapi_netif_set_addr(n, ip, mask, gw) == ERR_OK) ? 0 : -1;
#endif
}

static int ifc_set_up(struct netif *n, bool up)
{
#if NO_SYS
    if (up) {
        netif_set_up(n);
    } else {
        netif_set_down(n);
    }
    return 0;
#else
    return ((up ? netifapi_netif_set_up(n) : netifapi_netif_set_down(n)) == ERR_OK) ? 0 : -1;
#endif
}

static int ifc_set_link(struct netif *n, bool up)
{
#if NO_SYS
    if (up) {
        netif_set_link_up(n);
    } else {
        netif_set_link_down(n);
    }
    return 0;
#else
    return ((up ? netifapi_netif_set_link_up(n) : netifapi_netif_set_link_down(n)) == ERR_OK) ? 0 : -1;
#endif
}

static bool ifc_parse_addr(const char *str, ip4_addr_t *addr)
{
    return ip4addr_aton(str, addr) != 0;
}

/*
 * Every command must leave a visible result. The specific error is printed
 * where it is detected; a command that has nothing else to report prints a
 * short acknowledgment instead of staying silent.
 */
static int32_t ifc_result(int rc)
{
    printf("%s\n", (rc == 0) ? "success" : "failed");
    return rc;
}

/* ------------------------------------------------------------------ */
/* command                                                           */
/* ------------------------------------------------------------------ */

const char *ifconfig_cmd_helper(void)
{
    return "[<if> [<ip> [netmask <m>] [gw <g>] | up|down|linkup|linkdown]]";
}

int32_t ifconfig_cmd(int32_t argc, char **argv)
{
    struct netif *n;

    if (argc <= 1) {
        NETIF_FOREACH(n) {
            ifc_show(n);
        }
        return 0;
    }

    n = ifc_find(argv[1]);
    if (n == NULL) {
        printf("ifconfig: no such interface \"%s\"\n", argv[1]);
        return -1;
    }

    if (argc == 2) {
        ifc_show(n);
        return 0;
    }

    if (argc == 3) {
        if (strcmp(argv[2], "up") == 0) {
            return ifc_result(ifc_set_up(n, true));
        }
        if (strcmp(argv[2], "down") == 0) {
            return ifc_result(ifc_set_up(n, false));
        }
        if (strcmp(argv[2], "linkup") == 0) {
            return ifc_result(ifc_set_link(n, true));
        }
        if (strcmp(argv[2], "linkdown") == 0) {
            return ifc_result(ifc_set_link(n, false));
        }
    }

    /* <if> <ip> [netmask <m>] [gw <g>] */
    {
        ip4_addr_t ip;
        /* lwIP treats a NULL netmask/gw as 0.0.0.0, so start from the current
         * values and only overwrite what the user actually specifies. */
        ip4_addr_t mask = *netif_ip4_netmask(n);
        ip4_addr_t gw = *netif_ip4_gw(n);
        int32_t i;

        if (!ifc_parse_addr(argv[2], &ip)) {
            printf("ifconfig: bad address \"%s\"\n", argv[2]);
            return -1;
        }
        for (i = 3; i < argc; i++) {
            if ((strcmp(argv[i], "netmask") == 0) && ((i + 1) < argc)) {
                if (!ifc_parse_addr(argv[++i], &mask)) {
                    printf("ifconfig: bad netmask \"%s\"\n", argv[i]);
                    return -1;
                }
            } else if ((strcmp(argv[i], "gw") == 0) && ((i + 1) < argc)) {
                if (!ifc_parse_addr(argv[++i], &gw)) {
                    printf("ifconfig: bad gateway \"%s\"\n", argv[i]);
                    return -1;
                }
            } else {
                printf("usage: ifconfig %s\n", ifconfig_cmd_helper());
                return -1;
            }
        }
        return ifc_result(ifc_set_addr(n, &ip, &mask, &gw));
    }
}
