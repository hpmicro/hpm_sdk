/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef IFCONFIG_H
#define IFCONFIG_H

#include <stdint.h>

/**
 * @brief Command usage string (no command name), for shell help/description.
 */
const char *ifconfig_cmd_helper(void);

/**
 * @brief "ifconfig [<if> [<ip> [netmask <m>] [gw <g>] | up|down|linkup|linkdown]]"
 *
 * Board-agnostic: everything goes through the lwIP netif API. <if> is either
 * the lwIP netif index (number) or the netif name. On RTOS builds the modifying
 * commands are routed through netifapi_* (tcpip thread).
 *
 * @return 0 on success, -1 on error.
 */
int32_t ifconfig_cmd(int32_t argc, char **argv);

#endif /* IFCONFIG_H */
