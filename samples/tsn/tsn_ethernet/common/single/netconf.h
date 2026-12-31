/*
 * Copyright (c) 2024-2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef NETCONF_H
#define NETCONF_H

#include "lwipopts.h"
#include "sys_arch.h"
#include "lwip/netif.h"

#ifdef __cplusplus
extern "C" {
#endif
/* Exported functions ------------------------------------------------------- */

#if defined(LWIP_DHCP) && LWIP_DHCP
void LwIP_DHCP_task(void *pvParameters);
#endif

void netif_config(struct netif *netif);
void netif_user_notification(struct netif *netif);

#ifdef __cplusplus /* __cplusplus */
}
#endif

#endif /* NETCONF_H */
