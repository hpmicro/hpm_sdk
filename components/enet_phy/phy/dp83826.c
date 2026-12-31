/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include "hpm_enet_phy.h"
#include "hpm_enet_genphy.h"

/*
 * DP83826 PHY ID (registers 2/3): OUI 0x2000; ID2 bits[9:4] hold the model
 * number, 0x11 in Basic mode (ModeSelect strap low) and 0x13 in Enhanced
 * mode; the low nibble is the silicon revision.  The mask ignores the
 * revision nibble and the model bit that only encodes the mode strap, so a
 * single entry matches both the Basic and the Enhanced variants.
 */
#define DP83826_PHY_ID        0x2000A110U
#define DP83826_PHY_ID_MASK   0xFFFFFFD0U

/*
 * TI register map: registers 9..11 are CR1..CR3.
 */
#define DP83826_REG_CR1       0x09U   /* auto-MDIX control */
#define DP83826_REG_CR2       0x0AU   /* odd nibble detection */
#define DP83826_REG_CR3       0x0BU   /* fast link drop */

/*
 * Register write values follow the sequence verified on hardware (TI
 * application note SNLA344C Rev C, October 2023)
 */
#define DP83826_CR1_ROBUST_AMDIX         0x0020U  /* robust auto-MDIX */
#define DP83826_CR2_ODD_NIBBLE_DIS       0x0002U  /* disable odd nibble detection */
#define DP83826_CR3_FLD_RX_ERR_CNT       0x0008U  /* fast link drop via RX error count only */

/*
 * Apply the board specific configuration requested through
 * hpm_enet_phy_bd_info_t::feature.
 */
static int dp83826_bd_info_feature_config(hpm_enet_phy_dev_t *phydev)
{
    uint32_t feature = phydev->bd_info.feature;
    int ret = 0;

    if (feature & HPM_ENET_PHY_BD_FEATURE_ECAT_FUNCTION) {
        /* ECAT runs at 100M full duplex only. */
        phydev->advertising &= ~(HPM_ENET_PHY_FEATURE_10BT | HPM_ENET_PHY_FEATURE_1000BT |
                                 HPM_ENET_PHY_FEATURE_100BASET_HALF);

        /* Chip-specific EtherCAT setup of this part (SNLA344C) */
        /* disable odd-nibble detection */
        ret = hpm_enet_phy_reg_write(phydev, DP83826_REG_CR2, DP83826_CR2_ODD_NIBBLE_DIS);
        if (ret < 0) {
            HPM_ENET_PHY_ELOG("phy addr=%d: write CR2 failed\n", phydev->bd_info.phy_addr);
            goto ERROR;
        }

        /* enable fast link-drop, RX error count mechanism only */
        ret = hpm_enet_phy_reg_write(phydev, DP83826_REG_CR3, DP83826_CR3_FLD_RX_ERR_CNT);
        if (ret < 0) {
            HPM_ENET_PHY_ELOG("phy addr=%d: write CR3 failed\n", phydev->bd_info.phy_addr);
            goto ERROR;
        }
    }

ERROR:
    return ret;
}

static int dp83826_config_init(hpm_enet_phy_dev_t *phydev)
{
    int ret;

    /*
     * The MAC interface mode (MII / RMII master / RMII slave) is latched
     * from hardware straps (Strap10 + Strap4) and there is no register to
     * change it;
     */
    if (phydev->bd_info.if_type == HPM_ENET_PHY_INTERFACE_RGMII) {
        HPM_ENET_PHY_ELOG("phy addr=%d: RGMII not supported\n", phydev->bd_info.phy_addr);
        return -1;
    }

    ret = hpm_enet_genphy_config_init(phydev);
    if (ret < 0)
        return ret;

    /* enable robust auto-MDIX */
    ret = hpm_enet_phy_reg_write(phydev, DP83826_REG_CR1, DP83826_CR1_ROBUST_AMDIX);
    if (ret < 0) {
        HPM_ENET_PHY_ELOG("phy addr=%d: write CR1 failed\n", phydev->bd_info.phy_addr);
        return ret;
    }

    return dp83826_bd_info_feature_config(phydev);
}

hpm_enet_phy_drv_t ti_dp83826 = {
    .phy_id        = DP83826_PHY_ID,
    .phy_id_mask   = DP83826_PHY_ID_MASK,
    .name          = "DP83826",
    .features      = HPM_ENET_PHY_FEATURE_BASIC,
    .soft_reset    = NULL,
    .config_init   = dp83826_config_init,
    .read_page     = NULL,
    .write_page    = NULL,
    .set_loopback  = NULL,
};
