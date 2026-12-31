/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include "hpm_enet_phy.h"
#include "hpm_enet_genphy.h"

#define VSC8541_PHY_ID        0x00070772U
#define VSC8541_PHY_ID_MASK   0xFFFFFFF0U

/* Register 31 selects the extended register page; 0 is the IEEE main page. */
#define VSC8541_PAGE_MAIN     0x0000U
#define VSC8541_PAGE_2        0x0002U
#define VSC8541_REG_PAGE_SEL  0x1FU

/* Register 23 (0x17), Extended PHY Control 1. */
#define VSC8541_REG_EXT_CTRL1      0x17U
#define VSC8541_EXT_CTRL1_MAC_IF_MASK   (0x3U << 11)
#define VSC8541_EXT_CTRL1_MAC_IF_GMII_MII   (0x0U << 11)
#define VSC8541_EXT_CTRL1_MAC_IF_RMII       (0x1U << 11)
#define VSC8541_EXT_CTRL1_MAC_IF_RGMII      (0x2U << 11)

/* Register 20E2, RGMII control: page 2, address 0x14. */
#define VSC8541_REG_RGMII_CTRL     0x14U
#define VSC8541_RGMII_RX_DLY_SHIFT 4U
#define VSC8541_RGMII_TX_DLY_SHIFT 0U
#define VSC8541_RGMII_DLY_MASK     0x7U
#define VSC8541_RGMII_BIT11        (0x1U << 11)

/* Register 27E2, WoL and MAC interface control: page 2, address 0x1B. */
#define VSC8541_REG_WOL_CTRL       0x1BU
#define VSC8541_WOL_CTRL_RMII_CLKOUT_EN  (0x1U << 4)

/* Register 29, LED mode select: mode 2 for both LEDs. */
#define VSC8541_REG_LED_MODE       0x1DU
#define VSC8541_LED_MODE_100BT_LINK  0x0022U
/* Register 30, LED behavior: bit1 disables the LED1 combine. */
#define VSC8541_REG_LED_BEHAVIOR   0x1EU
#define VSC8541_LED_BEHAVIOR_LED1_COMB_DIS  (0x1U << 1)
/* GPIO page, register 14: bit9 is the LED tri-state enable. */
#define VSC8541_PAGE_GPIO          0x0010U
#define VSC8541_REG_GPIO_CTRL2     0x0EU
#define VSC8541_GPIO_CTRL2_LED_DRV (0x1U << 9)

static int vsc8541_read_page(hpm_enet_phy_dev_t *phydev, int *page)
{
    uint16_t val;
    int ret = hpm_enet_phy_reg_read(phydev, VSC8541_REG_PAGE_SEL, &val);

    if (ret == 0)
        *page = (int)val;
    return ret;
}

static int vsc8541_write_page(hpm_enet_phy_dev_t *phydev, int page)
{
    return hpm_enet_phy_reg_write(phydev, VSC8541_REG_PAGE_SEL, (uint16_t)page);
}

/*
 * Map a delay in picoseconds to the 3-bit code of register 20E2, choosing the
 * nearest entry of the datasheet table (0.2/0.8/1.1/1.7/2.0/2.3/2.6/3.4 ns).
 */
static uint16_t vsc8541_delay_code(uint32_t ps)
{
    static const uint16_t delay_ps[8] = {200, 800, 1100, 1700, 2000, 2300, 2600, 3400};
    uint16_t code = 0;
    uint32_t best = 0xFFFFFFFFU;
    uint32_t i;

    for (i = 0; i < 8U; i++) {
        uint32_t diff = (ps > delay_ps[i]) ? (ps - delay_ps[i]) : (delay_ps[i] - ps);

        if (diff < best) {
            best = diff;
            code = (uint16_t)i;
        }
    }

    return code;
}

/*
 * The MAC interface mode is latched from register 23 bits 12:11 and only takes
 * effect after a software reset. Reads return the active mode, not a pending
 * one, so the write and the reset are skipped when the part already runs in
 * the requested mode (which is the common case with strapped boards).
 */
static int vsc8541_set_mac_interface(hpm_enet_phy_dev_t *phydev)
{
    uint16_t mac_if;
    uint16_t ctrl1;
    int ret;

    switch (phydev->bd_info.if_type) {
    case HPM_ENET_PHY_INTERFACE_MII:
        mac_if = VSC8541_EXT_CTRL1_MAC_IF_GMII_MII;
        break;
    case HPM_ENET_PHY_INTERFACE_RMII:
        mac_if = VSC8541_EXT_CTRL1_MAC_IF_RMII;
        break;
    case HPM_ENET_PHY_INTERFACE_RGMII:
        mac_if = VSC8541_EXT_CTRL1_MAC_IF_RGMII;
        break;
    default:
        return -1;
    }

    ret = hpm_enet_phy_reg_read(phydev, VSC8541_REG_EXT_CTRL1, &ctrl1);
    if (ret < 0) {
        HPM_ENET_PHY_ELOG("phy addr=%d: read ext ctrl1 failed\n", phydev->bd_info.phy_addr);
        return ret;
    }

    if ((ctrl1 & VSC8541_EXT_CTRL1_MAC_IF_MASK) == mac_if)
        return 0;

    HPM_ENET_PHY_ILOG("phy addr=%d: mac interface 0x%04x -> 0x%04x\n",
                      phydev->bd_info.phy_addr,
                      (unsigned int)(ctrl1 & VSC8541_EXT_CTRL1_MAC_IF_MASK),
                      (unsigned int)mac_if);

    ret = hpm_enet_phy_reg_write(phydev, VSC8541_REG_EXT_CTRL1,
                                 (uint16_t)((ctrl1 & ~VSC8541_EXT_CTRL1_MAC_IF_MASK) | mac_if));
    if (ret < 0) {
        HPM_ENET_PHY_ELOG("phy addr=%d: write ext ctrl1 failed\n", phydev->bd_info.phy_addr);
        return ret;
    }

    /* A software reset is required before the new mode becomes active. */
    return hpm_enet_genphy_soft_reset(phydev);
}

/*
 * Program the RGMII clock delays. A delay owned by the MAC is written as the
 * minimum 0.2 ns so that the PHY does not add a second compensation on top of
 * the MAC one; a strapped delay is left untouched.
 */
static int vsc8541_rgmii_delay(hpm_enet_phy_dev_t *phydev)
{
    hpm_enet_phy_bd_info_rgmii_t *rgmii = &phydev->bd_info.rgmii;
    uint16_t val;
    int ret;

    if ((rgmii->tx_delay_type == HPM_ENET_PHY_RGMII_DELAY_STRAP) &&
        (rgmii->rx_delay_type == HPM_ENET_PHY_RGMII_DELAY_STRAP))
        return 0;

    ret = hpm_enet_phy_page_reg_read(phydev, VSC8541_PAGE_2, VSC8541_REG_RGMII_CTRL, &val);
    if (ret < 0) {
        HPM_ENET_PHY_ELOG("phy addr=%d: read rgmii ctrl failed\n", phydev->bd_info.phy_addr);
        return ret;
    }

    /* Step 10 of the managed sequence: bit 11 is 0 while the delays are set. */
    val &= (uint16_t)~VSC8541_RGMII_BIT11;

    /* A strapped field keeps whatever the pins latched. */
    if (rgmii->tx_delay_type != HPM_ENET_PHY_RGMII_DELAY_STRAP)
        val &= (uint16_t)~(VSC8541_RGMII_DLY_MASK << VSC8541_RGMII_TX_DLY_SHIFT);
    if (rgmii->rx_delay_type != HPM_ENET_PHY_RGMII_DELAY_STRAP)
        val &= (uint16_t)~(VSC8541_RGMII_DLY_MASK << VSC8541_RGMII_RX_DLY_SHIFT);

    if (rgmii->tx_delay_type == HPM_ENET_PHY_RGMII_DELAY_PHY)
        val |= (uint16_t)(vsc8541_delay_code(rgmii->tx_delay_val) << VSC8541_RGMII_TX_DLY_SHIFT);
    if (rgmii->rx_delay_type == HPM_ENET_PHY_RGMII_DELAY_PHY)
        val |= (uint16_t)(vsc8541_delay_code(rgmii->rx_delay_val) << VSC8541_RGMII_RX_DLY_SHIFT);

    HPM_ENET_PHY_DLOG("phy addr=%d: rgmii ctrl=0x%04x\n", phydev->bd_info.phy_addr, val);

    return hpm_enet_phy_page_reg_write(phydev, VSC8541_PAGE_2, VSC8541_REG_RGMII_CTRL, val);
}

/*
 * RMII only: decide which side drives the 50 MHz RMII clock. When the PHY
 * sources it, RMII_CLKOUT (shared with the RX_CLK pin) has to be enabled;
 * when the system feeds both ends, the output must be disabled so that two
 * drivers do not fight over the net. The reference clock frequency itself
 * (25/50/125 MHz) is selected by the REFCLK_SEL pins only, there is no
 * register for it.
 */
static int vsc8541_rmii_clk(hpm_enet_phy_dev_t *phydev)
{
    hpm_enet_phy_ref_clk_src_t clk_src = phydev->bd_info.rmii.clk_src;
    uint16_t val;
    int ret;

    if (clk_src == HPM_ENET_PHY_REF_CLK_SRC_STRAP)
        return 0;

    ret = hpm_enet_phy_page_reg_read(phydev, VSC8541_PAGE_2, VSC8541_REG_WOL_CTRL, &val);
    if (ret < 0) {
        HPM_ENET_PHY_ELOG("phy addr=%d: read wol ctrl failed\n", phydev->bd_info.phy_addr);
        return ret;
    }

    if (clk_src == HPM_ENET_PHY_REF_CLK_SRC_PHY)
        val |= VSC8541_WOL_CTRL_RMII_CLKOUT_EN;
    else
        val &= (uint16_t)~VSC8541_WOL_CTRL_RMII_CLKOUT_EN;

    return hpm_enet_phy_page_reg_write(phydev, VSC8541_PAGE_2, VSC8541_REG_WOL_CTRL, val);
}

/*
 * Apply the board specific configuration requested through
 * hpm_enet_phy_bd_info_t::feature.
 */
static int vsc8541_bd_info_feature_config(hpm_enet_phy_dev_t *phydev)
{
    uint32_t feature = phydev->bd_info.feature;
    uint16_t val;
    int ret = 0;

    if (feature & HPM_ENET_PHY_BD_FEATURE_ECAT_FUNCTION) {
        /* ECAT runs at 100M full duplex only. */
        phydev->advertising &= ~(HPM_ENET_PHY_FEATURE_10BT | HPM_ENET_PHY_FEATURE_1000BT |
                                 HPM_ENET_PHY_FEATURE_100BASET_HALF);

        /*
         * LED1 drives the ECAT link input: select the 100BASE-TX link
         * indication for both LEDs, disable the LED1 combine and drive the
         * LED pins push-pull.
         */
        ret = hpm_enet_phy_reg_write(phydev, VSC8541_REG_LED_MODE, VSC8541_LED_MODE_100BT_LINK);
        if (ret < 0) {
            HPM_ENET_PHY_ELOG("phy addr=%d: write LED mode failed\n", phydev->bd_info.phy_addr);
            goto ERROR;
        }

        ret = hpm_enet_phy_reg_modify(phydev, VSC8541_REG_LED_BEHAVIOR, 0,
                                      VSC8541_LED_BEHAVIOR_LED1_COMB_DIS);
        if (ret < 0) {
            HPM_ENET_PHY_ELOG("phy addr=%d: write LED behavior failed\n", phydev->bd_info.phy_addr);
            goto ERROR;
        }

        ret = hpm_enet_phy_page_reg_read(phydev, VSC8541_PAGE_GPIO, VSC8541_REG_GPIO_CTRL2, &val);
        if (ret < 0) {
            HPM_ENET_PHY_ELOG("phy addr=%d: read GPIO control failed\n", phydev->bd_info.phy_addr);
            goto ERROR;
        }

        ret = hpm_enet_phy_page_reg_write(phydev, VSC8541_PAGE_GPIO, VSC8541_REG_GPIO_CTRL2,
                                          (uint16_t)(val & ~VSC8541_GPIO_CTRL2_LED_DRV));
        if (ret < 0) {
            HPM_ENET_PHY_ELOG("phy addr=%d: write GPIO control failed\n", phydev->bd_info.phy_addr);
            goto ERROR;
        }
    }

ERROR:
    return ret;
}

static int vsc8541_config_init(hpm_enet_phy_dev_t *phydev)
{
    int ret;

    /* Register 23 is only reachable from the main page. */
    (void)hpm_enet_phy_select_page(phydev, VSC8541_PAGE_MAIN);

    ret = vsc8541_set_mac_interface(phydev);
    if (ret < 0)
        return ret;

    if (phydev->bd_info.if_type == HPM_ENET_PHY_INTERFACE_RGMII) {
        ret = vsc8541_rgmii_delay(phydev);
        if (ret < 0)
            return ret;
    } else if (phydev->bd_info.if_type == HPM_ENET_PHY_INTERFACE_RMII) {
        ret = vsc8541_rmii_clk(phydev);
        if (ret < 0)
            return ret;
    }

    ret = hpm_enet_genphy_config_init(phydev);
    if (ret < 0)
        return ret;

    return vsc8541_bd_info_feature_config(phydev);
}

hpm_enet_phy_drv_t microchip_vsc8541 = {
    .phy_id        = VSC8541_PHY_ID,
    .phy_id_mask   = VSC8541_PHY_ID_MASK,
    .name          = "VSC8541",
    .features      = HPM_ENET_PHY_FEATURE_GBIT,
    .soft_reset    = NULL,
    .config_init   = vsc8541_config_init,
    .read_page     = vsc8541_read_page,
    .write_page    = vsc8541_write_page,
    .set_loopback  = NULL,
};
