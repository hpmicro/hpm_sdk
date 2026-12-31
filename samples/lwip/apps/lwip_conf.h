/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef LWIP_CONF_H
#define LWIP_CONF_H

#include <stdint.h>

/*
 * Default static IPv4 configuration, one set per board ENET port. Used when
 * DHCP is disabled globally (LWIP_DHCP=0) or for that port (CONFIG_ENETx_DHCP_EN=0).
 * Values are dotted-quad strings; lwip_conf.c parses them with ip4addr_aton().
 */
#ifndef LWIP_CONF_IP0
#define LWIP_CONF_IP0           192.168.100.208
#endif
#ifndef LWIP_CONF_MASK0
#define LWIP_CONF_MASK0         255.255.255.0
#endif
#ifndef LWIP_CONF_GW0
#define LWIP_CONF_GW0           192.168.100.1
#endif

#ifndef LWIP_CONF_IP1
#define LWIP_CONF_IP1           192.168.200.208
#endif
#ifndef LWIP_CONF_MASK1
#define LWIP_CONF_MASK1         255.255.255.0
#endif
#ifndef LWIP_CONF_GW1
#define LWIP_CONF_GW1           192.168.200.1
#endif

#if defined(__cplusplus)
extern "C" {
#endif /* __cplusplus */

/**
 * @brief Register the netif status callback that reports IP changes.
 *
 * Call once after lwip_init()/tcpip_init() and before lwip_conf_init_all().
 * Prints the new IPv4 address/netmask/gateway whenever
 * LWIP_NSC_IPV4_SETTINGS_CHANGED fires (static setup or a DHCP lease).
 * Idempotent.
 */
void lwip_conf_status_register(void);

/**
 * @brief Initialize every enabled port and select the default netif.
 *
 * Must be called after lwip_conf_status_register(). Also starts the global PHY
 * poll. Returns -1 when no port could be set up.
 */
int lwip_conf_init_all(void);

#if defined(__cplusplus)
}
#endif /* __cplusplus */

#endif /* LWIP_CONF_H */
