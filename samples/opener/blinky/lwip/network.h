/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef OPENER_NETWORK_H
#define OPENER_NETWORK_H

#include "stdint.h"
#include "hpm_common.h"
#include "hpm_ethernetif.h"

#define IP_ADDR0        192
#define IP_ADDR1        168
#define IP_ADDR2        100
#define IP_ADDR3        10

#define NETMASK_ADDR0   255
#define NETMASK_ADDR1   255
#define NETMASK_ADDR2   255
#define NETMASK_ADDR3   0

#define GW_ADDR0        192
#define GW_ADDR1        168
#define GW_ADDR2        100
#define GW_ADDR3        1

extern struct netif gnetif;

/**
 * @brief Create the single ENET netif and start the port services.
 *
 * tcpip_init() must have been called first. link_cb, when not NULL, is
 * registered before the PHY poll starts so that the first link-up reaches
 * the application.
 */
hpm_stat_t network_init(void (*link_cb)(struct netif *netif));

#endif /* OPENER_NETWORK_H */
