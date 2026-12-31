/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "hpm_enet_phy.h"
#include "hpm_enet_genphy.h"

#define LAN8720_PHY_ID       0x0007C0F0
#define LAN8720_PHY_ID_MASK  0xFFFFFFF0

/*
 * The RMII reference clock direction is selected by the nINTSEL strap and has
 * no SMI control: the strap is latched at power-on and on the rising edge of
 * nRST (datasheet section 3.8.1.2, Table 3.6), and none of the implemented
 * registers (0-6, 17, 18, 26, 27, 29-31) carries a REF_CLK direction bit.
 * The board therefore has to match its strap; the driver only records which
 * source the board requested.
 */
static int lan8720_config_init(hpm_enet_phy_dev_t *phydev)
{
    int ret = hpm_enet_genphy_config_init(phydev);

    if (ret < 0)
        return ret;

    switch (phydev->bd_info.rmii.clk_src) {
    case HPM_ENET_PHY_REF_CLK_SRC_STRAP:
    case HPM_ENET_PHY_REF_CLK_SRC_EXTERNAL:
    case HPM_ENET_PHY_REF_CLK_SRC_PHY:
    case HPM_ENET_PHY_REF_CLK_SRC_MAC:
        break;
    default:
        HPM_ENET_PHY_WLOG("phy addr=%d: invalid rmii ref clk src=%d\n",
                          phydev->bd_info.phy_addr, (int)phydev->bd_info.rmii.clk_src);
        return -1;
    }

    HPM_ENET_PHY_DLOG("phy addr=%d: rmii ref clk src=%d (strap only)\n",
                      phydev->bd_info.phy_addr, (int)phydev->bd_info.rmii.clk_src);

    return 0;
}

hpm_enet_phy_drv_t microchip_lan8720 = {
    .phy_id        = LAN8720_PHY_ID,
    .phy_id_mask   = LAN8720_PHY_ID_MASK,
    .name          = "LAN8720A",
    .features      = HPM_ENET_PHY_FEATURE_BASIC,
    .soft_reset    = NULL,
    .config_init   = lan8720_config_init,
    .set_loopback  = NULL,
};
