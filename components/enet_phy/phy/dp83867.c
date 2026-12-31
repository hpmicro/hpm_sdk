/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "hpm_enet_phy.h"
#include "hpm_enet_genphy.h"

#define DP83867_PHY_ID       0x2000A231
#define DP83867_PHY_ID_MASK  0xFFFFFFF0

#define DP83867_DEVAD         0x1F
#define DP83867_RGMIIDCTL     0x0086
#define DP83867_RGMIIDCTL_TX_SHIFT  4
#define DP83867_RGMIIDCTL_RX_SHIFT  0

static void dp83867_rgmii_delay(hpm_enet_phy_dev_t *phydev)
{
    hpm_enet_phy_bd_info_rgmii_t *rgmii = &phydev->bd_info.rgmii;

    if (rgmii->tx_delay_type != HPM_ENET_PHY_RGMII_DELAY_PHY &&
        rgmii->rx_delay_type != HPM_ENET_PHY_RGMII_DELAY_PHY)
        return;

    uint16_t data = 0;

    if (rgmii->tx_delay_type == HPM_ENET_PHY_RGMII_DELAY_PHY)
        data |= (uint16_t)(rgmii->tx_delay_val / 250) << DP83867_RGMIIDCTL_TX_SHIFT;
    if (rgmii->rx_delay_type == HPM_ENET_PHY_RGMII_DELAY_PHY)
        data |= (uint16_t)(rgmii->rx_delay_val / 250) << DP83867_RGMIIDCTL_RX_SHIFT;

    hpm_enet_genphy_write_mmd(phydev, DP83867_DEVAD, DP83867_RGMIIDCTL, data);
}

static int dp83867_config_init(hpm_enet_phy_dev_t *phydev)
{
    int ret = hpm_enet_genphy_config_init(phydev);
    if (ret < 0)
        return ret;

    if (phydev->bd_info.if_type == HPM_ENET_PHY_INTERFACE_RGMII)
        dp83867_rgmii_delay(phydev);

    return 0;
}

hpm_enet_phy_drv_t ti_dp83867 = {
    .phy_id        = DP83867_PHY_ID,
    .phy_id_mask   = DP83867_PHY_ID_MASK,
    .name          = "DP83867",
    .features      = HPM_ENET_PHY_FEATURE_GBIT,
    .soft_reset    = NULL,
    .config_init   = dp83867_config_init,
    .set_loopback  = NULL,
};
