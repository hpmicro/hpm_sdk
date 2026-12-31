/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "hpm_enet_phy.h"
#include "hpm_enet_genphy.h"

#define RTL8201F_PHY_ID     0x001CC810
#define RTL8201F_PHY_ID_MASK  0xFFFFFFF0

#define RTL8201F_PAGESEL     31
#define RTL8201F_PSMR        24
#define RTL8201F_PSMR_LDPS   (1 << 15)
#define RTL8201F_RMSR_P7     16
#define RTL8201F_RMII_MODE   (1 << 3)
#define RTL8201F_RMII_CLKDIR (1 << 12)

static int rtl8201f_read_page(hpm_enet_phy_dev_t *phydev, int *page)
{
    uint16_t val;
    int ret = hpm_enet_phy_reg_read(phydev, RTL8201F_PAGESEL, &val);
    if (ret == 0)
        *page = (int)val;
    return ret;
}

static int rtl8201f_write_page(hpm_enet_phy_dev_t *phydev, int page)
{
    return hpm_enet_phy_reg_write(phydev, RTL8201F_PAGESEL, (uint16_t)page);
}

static int rtl8201f_config_init(hpm_enet_phy_dev_t *phydev)
{
    int ret = hpm_enet_genphy_config_init(phydev);
    if (ret < 0)
        return ret;

    if (phydev->bd_info.if_type != HPM_ENET_PHY_INTERFACE_RMII)
        return 0;

    if (phydev->bd_info.rmii.clk_src == HPM_ENET_PHY_REF_CLK_SRC_STRAP)
        return 0;

    int oldpage = hpm_enet_phy_select_page(phydev, 7);
    if (oldpage < 0)
        return oldpage;

    uint16_t val;
    ret = hpm_enet_phy_reg_read(phydev, RTL8201F_RMSR_P7, &val);
    if (ret == 0) {
        val |= RTL8201F_RMII_MODE;

        if (phydev->bd_info.rmii.clk_src == HPM_ENET_PHY_REF_CLK_SRC_PHY)
            val &= ~RTL8201F_RMII_CLKDIR;
        else
            val |= RTL8201F_RMII_CLKDIR;

        ret = hpm_enet_phy_reg_write(phydev, RTL8201F_RMSR_P7, val);
    }

    hpm_enet_phy_restore_page(phydev, oldpage);
    if (ret < 0) {
        return ret;
    }

    /* LDPS also gates the REF_CLK output, so it must be off when the PHY
     * feeds the MAC (datasheet section 7.10 and Table 43).
     */
    if (phydev->bd_info.rmii.clk_src == HPM_ENET_PHY_REF_CLK_SRC_PHY) {
        ret = hpm_enet_phy_reg_read(phydev, RTL8201F_PSMR, &val);
        if (ret == 0) {
            val &= ~RTL8201F_PSMR_LDPS;
            ret = hpm_enet_phy_reg_write(phydev, RTL8201F_PSMR, val);
        }
    }

    return ret;
}

hpm_enet_phy_drv_t realtek_rtl8201f = {
    .phy_id        = RTL8201F_PHY_ID,
    .phy_id_mask   = RTL8201F_PHY_ID_MASK,
    .name          = "RTL8201F",
    .features      = HPM_ENET_PHY_FEATURE_BASIC,
    .soft_reset    = NULL,
    .config_init   = rtl8201f_config_init,
    .read_page     = rtl8201f_read_page,
    .write_page    = rtl8201f_write_page,
    .set_loopback  = NULL,
};
