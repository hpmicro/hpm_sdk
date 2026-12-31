/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "hpm_enet_phy.h"
#include "hpm_enet_genphy.h"

#define DP83848_PHY_ID       0x20005C90
#define DP83848_PHY_ID_MASK  0xFFFFFFF0

#define DP83848_RBR          0x17
#define DP83848_RBR_RMII     (1 << 5)

/*
 * DP83848 has no REF_CLK direction bit: in RMII mode X1 is the 50 MHz
 * reference clock input (datasheet section 4.5, Clock Interface), so the
 * clock has to come from the board and there is nothing to program here.
 */
static int dp83848_config_init(hpm_enet_phy_dev_t *phydev)
{
    uint16_t val;
    int ret = hpm_enet_genphy_config_init(phydev);

    if (ret < 0)
        return ret;

    if ((phydev->bd_info.if_type != HPM_ENET_PHY_INTERFACE_RMII) &&
        (phydev->bd_info.if_type != HPM_ENET_PHY_INTERFACE_MII))
        return 0;

    ret = hpm_enet_phy_reg_read(phydev, DP83848_RBR, &val);
    if (ret == 0) {
        if (phydev->bd_info.if_type == HPM_ENET_PHY_INTERFACE_RMII)
            val |= DP83848_RBR_RMII;
        else
            val &= ~DP83848_RBR_RMII;
        ret = hpm_enet_phy_reg_write(phydev, DP83848_RBR, val);
    }

    return ret;
}

hpm_enet_phy_drv_t ti_dp83848 = {
    .phy_id        = DP83848_PHY_ID,
    .phy_id_mask   = DP83848_PHY_ID_MASK,
    .name          = "DP83848",
    .features      = HPM_ENET_PHY_FEATURE_BASIC,
    .soft_reset    = NULL,
    .config_init   = dp83848_config_init,
    .set_loopback  = NULL,
};
