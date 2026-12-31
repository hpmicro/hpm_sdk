/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef ETHTOOL_H
#define ETHTOOL_H

#include <stdint.h>

/**
 * @brief Command usage string (no command name), for shell help/description.
 */
const char *ethtool_cmd_helper(void);

/**
 * @brief "ethtool [<if> | -s <if> [autoneg on|off] [speed 10|100|1000] [duplex half|full]]"
 *
 * The PHY settings are read (or, with -s, written through hpm_enet_phy_set()).
 * <if> is either the lwIP netif index (number) or the netif name, as in
 * ifconfig; when omitted the default netif is used.
 *
 * @return 0 on success, -1 on error.
 */
int32_t ethtool_cmd(int32_t argc, char **argv);

#endif /* ETHTOOL_H */
