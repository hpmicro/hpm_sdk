/*
 * Copyright (c) 2023-2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#ifndef MODBUS_NETWORK
#define MODBUS_NETWORK
#include "stdint.h"
#include "hpm_common.h"
#include "hpm_ethernetif.h"

#if defined(__cplusplus)
extern "C" {
#endif /* __cplusplus */

/* Static IP ADDRESS */
#define IP_ADDR0    192
#define IP_ADDR1    168
#define IP_ADDR2    100
#ifdef MODBUS_TCP_SLAVE
#define IP_ADDR3    10
#else
#define IP_ADDR3    11
#endif
/* NETMASK */
#define NETMASK_ADDR0   255
#define NETMASK_ADDR1   255
#define NETMASK_ADDR2   255
#define NETMASK_ADDR3   0

/* Gateway Address */
#define GW_ADDR0   192
#define GW_ADDR1   168
#define GW_ADDR2   100
#define GW_ADDR3   1

/* Remote IP Address */
#define REMOTE_IP_ADDR0 192
#define REMOTE_IP_ADDR1 168
#define REMOTE_IP_ADDR2 100
#define REMOTE_IP_ADDR3 10

#define TCP_SERVER_PORT          (5001U)
#define NETWORK_BUFFER_SIZE      (4096U)

typedef struct {
    uint32_t front_index;
    uint32_t rear_index;
} network_rx_t;

/* Exported variables---------------------------------------------------------*/
extern struct netif gnetif;

/* Exported functions ------------------------------------------------------- */
hpm_stat_t network_init(void);

#if defined(__cplusplus)
}
#endif /* __cplusplus */
#endif
