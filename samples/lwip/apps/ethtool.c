/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#include "lwip/netif.h"

#include "hpm_ethernetif.h"
#include "hpm_enet_phy.h"

#include "ethtool.h"

/* ------------------------------------------------------------------ */
/* helpers                                                             */
/* ------------------------------------------------------------------ */

/* <if>: a number is the lwIP netif index, otherwise a netif name. Same rule as
 * ifconfig / ping -I. */
static bool eth_is_number(const char *str)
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

static struct netif *eth_find(const char *spec)
{
    return eth_is_number(spec) ? netif_get_by_index((u8_t)atoi(spec)) : netif_find(spec);
}

static bool eth_is_option(const char *str)
{
    return (strcmp(str, "autoneg") == 0) ||
           (strcmp(str, "speed") == 0) ||
           (strcmp(str, "duplex") == 0);
}

static bool eth_parse_speed(const char *str, hpm_enet_phy_speed_t *speed)
{
    if (strcmp(str, "10") == 0) {
        *speed = HPM_ENET_PHY_SPEED_10M;
    } else if (strcmp(str, "100") == 0) {
        *speed = HPM_ENET_PHY_SPEED_100M;
    } else if (strcmp(str, "1000") == 0) {
        *speed = HPM_ENET_PHY_SPEED_1000M;
    } else {
        return false;
    }
    return true;
}

static bool eth_parse_duplex(const char *str, hpm_enet_phy_duplex_t *duplex)
{
    if (strcmp(str, "half") == 0) {
        *duplex = HPM_ENET_PHY_DUPLEX_HALF;
    } else if (strcmp(str, "full") == 0) {
        *duplex = HPM_ENET_PHY_DUPLEX_FULL;
    } else {
        return false;
    }
    return true;
}

static void eth_print_supported(uint32_t features)
{
    if ((features & HPM_ENET_PHY_FEATURE_10BASET_HALF) != 0U) {
        printf(" 10baseT/Half");
    }
    if ((features & HPM_ENET_PHY_FEATURE_10BASET_FULL) != 0U) {
        printf(" 10baseT/Full");
    }
    if ((features & HPM_ENET_PHY_FEATURE_100BASET_HALF) != 0U) {
        printf(" 100baseT/Half");
    }
    if ((features & HPM_ENET_PHY_FEATURE_100BASET_FULL) != 0U) {
        printf(" 100baseT/Full");
    }
    if ((features & HPM_ENET_PHY_FEATURE_1000BASET_HALF) != 0U) {
        printf(" 1000baseT/Half");
    }
    if ((features & HPM_ENET_PHY_FEATURE_1000BASET_FULL) != 0U) {
        printf(" 1000baseT/Full");
    }
}

/* ------------------------------------------------------------------ */
/* query                                                               */
/* ------------------------------------------------------------------ */

static void eth_show(struct netif *netif)
{
    hpm_enet_phy_dev_t *phy = hpm_lwip_enet_get_phy(netif);
    char name[NETIF_NAMESIZE];
    const char *nm = netif_index_to_name(netif_get_index(netif), name);
    bool link;
    hpm_enet_phy_autoneg_t autoneg;
    uint32_t advertising;
    hpm_enet_phy_speed_t speed;
    hpm_enet_phy_duplex_t duplex;
    uint32_t features = 0U;

    printf("Settings for %s%s:\n", (nm != NULL) ? nm : "?",
           (netif_default == netif) ? " (default)" : "");

    if (phy == NULL) {
        printf("\tno PHY bound\n");
        return;
    }

    hpm_enet_phy_get(phy, &link, &autoneg, &advertising, &speed, &duplex);
    hpm_enet_phy_get_features(phy, &features);

    printf("\tLink detected: %s\n", link ? "yes" : "no");
    printf("\tSpeed: %s\n", hpm_enet_phy_speed_str(speed));
    printf("\tDuplex: %s\n", hpm_enet_phy_duplex_str(duplex));
    printf("\tAuto-negotiation: %s\n",
           (autoneg == HPM_ENET_PHY_AUTONEG_ENABLE) ? "on" : "off");
    if (features != 0U) {
        printf("\tSupported link modes:");
        eth_print_supported(features);
        printf("\n");
    }
}

/* ------------------------------------------------------------------ */
/* set                                                                 */
/* ------------------------------------------------------------------ */

static int eth_set(struct netif *netif, int32_t argc, char **argv, int32_t start)
{
    hpm_enet_phy_dev_t *phy = hpm_lwip_enet_get_phy(netif);
    bool link;
    hpm_enet_phy_autoneg_t autoneg;
    uint32_t advertising;
    hpm_enet_phy_speed_t speed;
    hpm_enet_phy_duplex_t duplex;
    bool autoneg_set = false;
    bool speed_set = false;
    bool duplex_set = false;
    int32_t i;
    int rc;

    if (phy == NULL) {
        printf("ethtool: no PHY bound\n");
        return -1;
    }

    /* Unspecified fields keep their current value. */
    hpm_enet_phy_get(phy, &link, &autoneg, &advertising, &speed, &duplex);

    for (i = start; i < argc; i++) {
        const char *arg = argv[i];
        const char *val = ((i + 1) < argc) ? argv[i + 1] : NULL;

        if (strcmp(arg, "autoneg") == 0) {
            if ((val == NULL) || ((strcmp(val, "on") != 0) && (strcmp(val, "off") != 0))) {
                goto usage;
            }
            autoneg = (strcmp(val, "on") == 0) ? HPM_ENET_PHY_AUTONEG_ENABLE
                                               : HPM_ENET_PHY_AUTONEG_DISABLE;
            autoneg_set = true;
            i++;
        } else if (strcmp(arg, "speed") == 0) {
            if ((val == NULL) || !eth_parse_speed(val, &speed)) {
                goto usage;
            }
            speed_set = true;
            i++;
        } else if (strcmp(arg, "duplex") == 0) {
            if ((val == NULL) || !eth_parse_duplex(val, &duplex)) {
                goto usage;
            }
            duplex_set = true;
            i++;
        } else {
            goto usage;
        }
    }

    /* Giving a speed or duplex means "force it": disable auto-negotiation
     * unless the caller said otherwise (like Linux's -s without autoneg). */
    if ((speed_set || duplex_set) && !autoneg_set) {
        autoneg = HPM_ENET_PHY_AUTONEG_DISABLE;
    }

    /* advertising == 0 lets the PHY layer advertise everything it supports. */
    rc = hpm_enet_phy_set(phy, autoneg, 0U, speed, duplex);
    printf("%s\n", (rc == 0) ? "success" : "failed");
    return (rc == 0) ? 0 : -1;

usage:
    printf("usage: ethtool %s\n", ethtool_cmd_helper());
    return -1;
}

/* ------------------------------------------------------------------ */
/* command                                                             */
/* ------------------------------------------------------------------ */

const char *ethtool_cmd_helper(void)
{
    return "[<if> | -s <if> [autoneg on|off] [speed 10|100|1000] [duplex half|full]]";
}

int32_t ethtool_cmd(int32_t argc, char **argv)
{
    struct netif *netif;

    if ((argc >= 2) && (strcmp(argv[1], "-s") == 0)) {
        int32_t opt = 2;

        /* Optional <if> before the options. */
        if ((opt < argc) && !eth_is_option(argv[opt])) {
            netif = eth_find(argv[opt++]);
            if (netif == NULL) {
                printf("ethtool: no such interface \"%s\"\n", argv[2]);
                return -1;
            }
        } else {
            netif = netif_default;
        }
        if (netif == NULL) {
            printf("ethtool: no interface\n");
            return -1;
        }
        return eth_set(netif, argc, argv, opt);
    }

    if (argc >= 2) {
        netif = eth_find(argv[1]);
        if (netif == NULL) {
            printf("ethtool: no such interface \"%s\"\n", argv[1]);
            return -1;
        }
        if (argc > 2) {
            printf("usage: ethtool %s\n", ethtool_cmd_helper());
            return -1;
        }
        eth_show(netif);
    } else {
        /* No argument: show every interface, like ifconfig. */
        NETIF_FOREACH(netif) {
            eth_show(netif);
        }
    }
    return 0;
}
