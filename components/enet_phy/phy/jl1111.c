/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "hpm_enet_phy.h"
#include "hpm_enet_genphy.h"

#define JL1111_PHY_ID        0x937C4020
#define JL1111_PHY_ID_MASK   0xFFFFFFF0

#define JL1111_PAGESEL        31
#define JL1111_RMSR_PAGE      7
#define JL1111_RMSR_P7        16
#define JL1111_RMII_CLKDIR    (1 << 12)
#define JL1111_RMII_TX_SKEW   0x0F00
#define JL1111_RMII_RX_SKEW   0x00F0
#define JL1111_RMII_MODE      (1 << 3)

/*
 * SMI configuration, page 128 register 19:
 *   [10]    phyid_zero_broadcast
 *   [9:5]   legal_phy_addr
 *   [4:0]   legal_phy_addr_mask
 * Writing ((addr << 5) | 0x1f) keeps this PHY's own address and mask and
 * clears the broadcast response.
 */
#define JL1111_SMI_CFG_PAGE   128
#define JL1111_SMI_CFG_REG    19
#define JL1111_SMI_ADDR_MASK  0x1FU

/* Page 7 register 19 (WOLEN), bits[5:4] select the LED function. */
#define JL1111_WOLEN_PAGE     7
#define JL1111_WOLEN_REG      19
#define JL1111_WOLEN_LED_MASK 0x0030U

static int jl1111_read_page(hpm_enet_phy_dev_t *phydev, int *page)
{
    uint16_t val;
    int ret = hpm_enet_phy_reg_read(phydev, JL1111_PAGESEL, &val);

    if (ret == 0)
        *page = (int)val;
    return ret;
}

static int jl1111_write_page(hpm_enet_phy_dev_t *phydev, int page)
{
    return hpm_enet_phy_reg_write(phydev, JL1111_PAGESEL, (uint16_t)page);
}

/*
 * Soft reset is replaced by the SMI configuration sweep: a BMCR reset would
 * re-enable the address-0 broadcast response.
 * Descending order keeps the address-0 write unicast.
 */
static int jl1111_soft_reset(hpm_enet_phy_dev_t *phydev)
{
    uint8_t addr = (uint8_t)(phydev->bd_info.phy_addr + phydev->bd_info.offset);
    uint16_t cfg = 0;

    /* the bus address is a + offset, start from 31 - offset so it never wraps to 0 */
    for (int a = 31 - phydev->bd_info.offset; a >= 0; a--) {
        uint16_t phys = (uint16_t)(a + phydev->bd_info.offset);

        (void)hpm_enet_phy_add_reg_write(phydev, a, JL1111_PAGESEL,
                                         (uint16_t)JL1111_SMI_CFG_PAGE);
        (void)hpm_enet_phy_add_reg_write(phydev, a, JL1111_SMI_CFG_REG,
                                         (uint16_t)((phys << 5) | JL1111_SMI_ADDR_MASK));
        (void)hpm_enet_phy_add_reg_write(phydev, a, JL1111_PAGESEL, 0U);
    }

    /* read back at this PHY's own address; warn if it does not match */
    if (hpm_enet_phy_page_reg_read(phydev, JL1111_SMI_CFG_PAGE, JL1111_SMI_CFG_REG, &cfg) == 0) {
        if (((cfg >> 5) & 0x1FU) != addr || ((cfg >> 10) & 0x1U) != 0U) {
            HPM_ENET_PHY_WLOG("phy addr=%u: smi cfg=0x%04x, broadcast not cleared\n",
                              addr, cfg);
        }
    }

    /* page_reg_read restores the previous page; select page 0 explicitly */
    (void)hpm_enet_phy_select_page(phydev, 0);

    return 0;
}

/*
 * Apply the board specific configuration requested through
 * hpm_enet_phy_bd_info_t::feature.
 */
static int jl1111_bd_info_feature_config(hpm_enet_phy_dev_t *phydev)
{
    uint32_t feature = phydev->bd_info.feature;
    uint16_t val;
    int ret = 0;

    if (feature & HPM_ENET_PHY_BD_FEATURE_ECAT_FUNCTION) {
        /* ECAT runs at 100M full duplex only. */
        phydev->advertising &= ~(HPM_ENET_PHY_FEATURE_10BT | HPM_ENET_PHY_FEATURE_1000BT |
                                 HPM_ENET_PHY_FEATURE_100BASET_HALF);

        /*
         * LED1 drives the ECAT link input: clear bits[5:4] so it shows a
         * steady 100M link level instead of blinking with the activity.
         */
        ret = hpm_enet_phy_page_reg_read(phydev, JL1111_WOLEN_PAGE, JL1111_WOLEN_REG, &val);
        if (ret < 0) {
            HPM_ENET_PHY_ELOG("phy addr=%d: read LED mode failed\n", phydev->bd_info.phy_addr);
            goto ERROR;
        }

        ret = hpm_enet_phy_page_reg_write(phydev, JL1111_WOLEN_PAGE, JL1111_WOLEN_REG,
                                          (uint16_t)(val & ~JL1111_WOLEN_LED_MASK));
        if (ret < 0) {
            HPM_ENET_PHY_ELOG("phy addr=%d: write LED mode failed\n", phydev->bd_info.phy_addr);
            goto ERROR;
        }
    }

ERROR:
    return ret;
}

static int jl1111_config_init(hpm_enet_phy_dev_t *phydev)
{
    int ret = hpm_enet_genphy_config_init(phydev);
    uint16_t rmsr;

    if (ret < 0)
        return ret;

    ret = hpm_enet_phy_page_reg_read(phydev, JL1111_RMSR_PAGE, JL1111_RMSR_P7, &rmsr);
    if (ret == 0) {
        switch (phydev->bd_info.if_type) {
        case HPM_ENET_PHY_INTERFACE_MII:
            rmsr &= ~JL1111_RMII_MODE;
            break;
        case HPM_ENET_PHY_INTERFACE_RMII:
            rmsr |= JL1111_RMII_MODE;
            rmsr |= JL1111_RMII_TX_SKEW;
            rmsr |= JL1111_RMII_RX_SKEW;

            if (phydev->bd_info.rmii.clk_src == HPM_ENET_PHY_REF_CLK_SRC_PHY)
                rmsr &= ~JL1111_RMII_CLKDIR;
            else if (phydev->bd_info.rmii.clk_src != HPM_ENET_PHY_REF_CLK_SRC_STRAP)
                rmsr |= JL1111_RMII_CLKDIR;
            break;
        default:
            ret = -1;
            break;
        }

        if (ret == 0)
            ret = hpm_enet_phy_page_reg_write(phydev, JL1111_RMSR_PAGE, JL1111_RMSR_P7, rmsr);
    }

    /* page_reg_* restores the previous page; select page 0 explicitly */
    (void)hpm_enet_phy_select_page(phydev, 0);

    if (ret == 0)
        ret = jl1111_bd_info_feature_config(phydev);

    return ret;
}

hpm_enet_phy_drv_t jlsemi_jl1111 = {
    .phy_id        = JL1111_PHY_ID,
    .phy_id_mask   = JL1111_PHY_ID_MASK,
    .name          = "JL1111",
    .features      = HPM_ENET_PHY_FEATURE_BASIC,
    .soft_reset    = jl1111_soft_reset,
    .config_init   = jl1111_config_init,
    .read_page     = jl1111_read_page,
    .write_page    = jl1111_write_page,
    .set_loopback  = NULL,
};
