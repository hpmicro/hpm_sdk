/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "hpm_enet_phy.h"
#include "hpm_enet_genphy.h"

#define RTL8211F_PHY_ID       0x001CC910
#define RTL8211F_PHY_ID_MASK  0xFFFFFFF0

hpm_enet_phy_drv_t realtek_rtl8211f = {
    .phy_id        = RTL8211F_PHY_ID,
    .phy_id_mask   = RTL8211F_PHY_ID_MASK,
    .name          = "RTL8211F",
    .features      = HPM_ENET_PHY_FEATURE_GBIT,
    .soft_reset    = NULL,
    .config_init   = NULL,
    .set_loopback  = NULL,
};
