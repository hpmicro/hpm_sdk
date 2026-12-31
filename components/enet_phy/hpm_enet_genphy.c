/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "hpm_enet_phy.h"

int hpm_enet_genphy_soft_reset(hpm_enet_phy_dev_t *phydev)
{
    uint16_t val;
    int ret;
    int retry = CONFIG_HPM_ENET_PHY_SOFT_RESET_TIMEOUT_MS;

    HPM_ENET_PHY_DLOG("phy addr=%d: triggering BMCR reset\n", phydev->bd_info.phy_addr);

    ret = hpm_enet_phy_reg_write(phydev, HPM_ENET_GENPHY_BMCR,
                           HPM_ENET_GENPHY_BMCR_RESET);
    if (ret < 0) {
        HPM_ENET_PHY_ELOG("phy addr=%d: write BMCR failed\n", phydev->bd_info.phy_addr);
        return ret;
    }

    do {
        HPM_ENET_PHY_DELAY_MS(1);

        ret = hpm_enet_phy_reg_read(phydev, HPM_ENET_GENPHY_BMCR, &val);
        if (ret < 0) {
            HPM_ENET_PHY_ELOG("phy addr=%d: read BMCR failed\n", phydev->bd_info.phy_addr);
            return ret;
        }

        if (!(val & HPM_ENET_GENPHY_BMCR_RESET)) {
            HPM_ENET_PHY_DLOG("phy addr=%d: reset done, retry left=%d\n",
                        phydev->bd_info.phy_addr, retry);
            return 0;
        }
    } while (--retry > 0);

    HPM_ENET_PHY_ELOG("phy addr=%d: reset timeout\n", phydev->bd_info.phy_addr);
    return -1;
}

int hpm_enet_genphy_config_init(hpm_enet_phy_dev_t *phydev)
{
    uint16_t bmsr, estatus;
    uint32_t supported;
    int ret;

    supported = phydev->phy_drv->features;

    /* Rate capabilities come from hardware only: drop every rate bit that
     * the driver features may have declared, then rebuild them from
     * BMSR/ESTATUS so supported never claims a rate the part lacks. */
    supported &= ~(HPM_ENET_PHY_FEATURE_10BASET_HALF |
                   HPM_ENET_PHY_FEATURE_10BASET_FULL |
                   HPM_ENET_PHY_FEATURE_100BASET_HALF |
                   HPM_ENET_PHY_FEATURE_100BASET_FULL |
                   HPM_ENET_PHY_FEATURE_1000BASET_HALF |
                   HPM_ENET_PHY_FEATURE_1000BASET_FULL);

    HPM_ENET_PHY_DLOG("phy addr=%d: reading BMSR\n", phydev->bd_info.phy_addr);

    ret = hpm_enet_phy_reg_read(phydev, HPM_ENET_GENPHY_BMSR, &bmsr);
    if (ret < 0) {
        HPM_ENET_PHY_ELOG("phy addr=%d: read BMSR failed\n", phydev->bd_info.phy_addr);
        return ret;
    }

    if (bmsr & HPM_ENET_GENPHY_BMSR_10HALF)
        supported |= HPM_ENET_PHY_FEATURE_10BASET_HALF;
    if (bmsr & HPM_ENET_GENPHY_BMSR_10FULL)
        supported |= HPM_ENET_PHY_FEATURE_10BASET_FULL;
    if (bmsr & HPM_ENET_GENPHY_BMSR_100HALF)
        supported |= HPM_ENET_PHY_FEATURE_100BASET_HALF;
    if (bmsr & HPM_ENET_GENPHY_BMSR_100FULL)
        supported |= HPM_ENET_PHY_FEATURE_100BASET_FULL;

    if (bmsr & HPM_ENET_GENPHY_BMSR_ESTATEN) {
        ret = hpm_enet_phy_reg_read(phydev, HPM_ENET_GENPHY_ESTATUS, &estatus);
        if (ret < 0) {
            HPM_ENET_PHY_ELOG("phy addr=%d: read ESTATUS failed\n", phydev->bd_info.phy_addr);
            return ret;
        }
        if (estatus & HPM_ENET_GENPHY_ESTATUS_1000_THALF)
            supported |= HPM_ENET_PHY_FEATURE_1000BASET_HALF;
        if (estatus & HPM_ENET_GENPHY_ESTATUS_1000_TFULL)
            supported |= HPM_ENET_PHY_FEATURE_1000BASET_FULL;
    }

    /*
     * 1000BASE-T needs the 8-bit GMII data path, MII and RMII carry four data
     * lines only, so the gigabit modes are not usable on those interfaces.
     * The PHY keeps advertising them after a reset, clear CTRL1000 first.
     */
    if (phydev->bd_info.if_type != HPM_ENET_PHY_INTERFACE_RGMII) {
        if (supported & (HPM_ENET_PHY_FEATURE_1000BASET_HALF |
                         HPM_ENET_PHY_FEATURE_1000BASET_FULL)) {
            ret = hpm_enet_phy_reg_write(phydev, HPM_ENET_GENPHY_CTRL1000, 0);
            if (ret < 0) {
                HPM_ENET_PHY_ELOG("phy addr=%d: clear CTRL1000 failed\n",
                            phydev->bd_info.phy_addr);
                return ret;
            }
        }

        supported &= ~(HPM_ENET_PHY_FEATURE_1000BASET_HALF |
                       HPM_ENET_PHY_FEATURE_1000BASET_FULL);
    }

    phydev->supported = supported;
    phydev->advertising = supported;

    HPM_ENET_PHY_DLOG("phy addr=%d: supported=0x%x, advertising=0x%x\n",
                phydev->bd_info.phy_addr, supported, supported);

    return 0;
}

int hpm_enet_genphy_restart_aneg(hpm_enet_phy_dev_t *phydev)
{
    uint16_t clr_mask = HPM_ENET_GENPHY_BMCR_ISOLATE;
    uint16_t set_mask = HPM_ENET_GENPHY_BMCR_ANENABLE |
                        HPM_ENET_GENPHY_BMCR_ANRESTART;

    HPM_ENET_PHY_DLOG("phy addr=%d: restarting auto-negotiation\n",
                phydev->bd_info.phy_addr);

    int ret = hpm_enet_phy_reg_modify(phydev, HPM_ENET_GENPHY_BMCR, clr_mask, set_mask);
    if (ret < 0)
        HPM_ENET_PHY_ELOG("phy addr=%d: restart AN failed\n",
                    phydev->bd_info.phy_addr);

    return ret;
}

int hpm_enet_genphy_config_aneg(hpm_enet_phy_dev_t *phydev)
{
    uint16_t val;
    int ret;

    if (phydev->autoneg == HPM_ENET_PHY_AUTONEG_ENABLE) {
        phydev->advertising &= phydev->supported;

        val = HPM_ENET_GENPHY_ADVERTISE_CSMA;
        if (phydev->advertising & HPM_ENET_PHY_FEATURE_10BASET_HALF)
            val |= HPM_ENET_GENPHY_ADVERTISE_10HALF;
        if (phydev->advertising & HPM_ENET_PHY_FEATURE_10BASET_FULL)
            val |= HPM_ENET_GENPHY_ADVERTISE_10FULL;
        if (phydev->advertising & HPM_ENET_PHY_FEATURE_100BASET_HALF)
            val |= HPM_ENET_GENPHY_ADVERTISE_100HALF;
        if (phydev->advertising & HPM_ENET_PHY_FEATURE_100BASET_FULL)
            val |= HPM_ENET_GENPHY_ADVERTISE_100FULL;
        if (phydev->advertising & HPM_ENET_PHY_FEATURE_PAUSE)
            val |= HPM_ENET_GENPHY_ADVERTISE_PAUSE_CAP;
        if (phydev->advertising & HPM_ENET_PHY_FEATURE_ASYM_PAUSE)
            val |= HPM_ENET_GENPHY_ADVERTISE_PAUSE_ASYM;

        ret = hpm_enet_phy_reg_write(phydev, HPM_ENET_GENPHY_ADVERTISE, val);
        if (ret < 0) {
            HPM_ENET_PHY_ELOG("phy addr=%d: write ADVERTISE failed\n",
                        phydev->bd_info.phy_addr);
            return ret;
        }

        /* 0x09 is reserved or vendor private on a PHY without 1000BASE-T. */
        if (phydev->supported & (HPM_ENET_PHY_FEATURE_1000BASET_HALF |
                                  HPM_ENET_PHY_FEATURE_1000BASET_FULL)) {
            val = 0;
            if (phydev->advertising & HPM_ENET_PHY_FEATURE_1000BASET_HALF)
                val |= HPM_ENET_GENPHY_CTRL1000_ADVERTISE_1000HALF;
            if (phydev->advertising & HPM_ENET_PHY_FEATURE_1000BASET_FULL)
                val |= HPM_ENET_GENPHY_CTRL1000_ADVERTISE_1000FULL;

            ret = hpm_enet_phy_reg_write(phydev, HPM_ENET_GENPHY_CTRL1000, val);
            if (ret < 0) {
                HPM_ENET_PHY_ELOG("phy addr=%d: write CTRL1000 failed\n",
                            phydev->bd_info.phy_addr);
                return ret;
            }
        }

        HPM_ENET_PHY_DLOG("phy addr=%d: advertising=0x%x\n",
                    phydev->bd_info.phy_addr, phydev->advertising);

        return hpm_enet_genphy_restart_aneg(phydev);
    }

    /* IEEE 802.3 Clause 28: 1000BASE-T requires auto-negotiation */
    if (phydev->speed == HPM_ENET_PHY_SPEED_1000M) {
        HPM_ENET_PHY_ELOG("phy addr=%d: 1000M requires auto-negotiation\n",
                    phydev->bd_info.phy_addr);
        return -1;
    }

    val = 0;
    if (phydev->speed == HPM_ENET_PHY_SPEED_100M)
        val |= HPM_ENET_GENPHY_BMCR_SPEED100;
    if (phydev->duplex == HPM_ENET_PHY_DUPLEX_FULL)
        val |= HPM_ENET_GENPHY_BMCR_FULLDPLX;

    HPM_ENET_PHY_DLOG("phy addr=%d: forced mode speed=%d duplex=%d\n",
                phydev->bd_info.phy_addr, phydev->speed, phydev->duplex);

    ret = hpm_enet_phy_reg_write(phydev, HPM_ENET_GENPHY_BMCR, val);
    if (ret < 0)
        HPM_ENET_PHY_ELOG("phy addr=%d: write BMCR forced mode failed\n",
                    phydev->bd_info.phy_addr);

    return ret;
}

int hpm_enet_genphy_read_status(hpm_enet_phy_dev_t *phydev)
{
    uint16_t bmsr, lpa, stat1000;
    uint32_t lp_adv, common;
    int ret;

    ret = hpm_enet_phy_reg_read(phydev, HPM_ENET_GENPHY_BMSR, &bmsr);
    if (ret < 0) {
        phydev->link = false;
        HPM_ENET_PHY_ELOG("phy addr=%d: read BMSR failed\n", phydev->bd_info.phy_addr);
        return ret;
    }

    phydev->lp_advertising = 0;

    if (!(bmsr & HPM_ENET_GENPHY_BMSR_LSTATUS)) {
        phydev->link = false;
        return 0;
    }

    /*
     * BMSR LSTATUS is a latched indicator reflecting the most recent
     * link establishment attempt.  Polling refreshes the latch each
     * tick, so a single read per cycle suffices — the double-read
     * required in interrupt mode is unnecessary here.
     */
    phydev->link = true;

    if (phydev->autoneg == HPM_ENET_PHY_AUTONEG_DISABLE)
        return 0;

    if (!(bmsr & HPM_ENET_GENPHY_BMSR_ANEGCOMPLETE))
        return 0;

    lp_adv = 0;

    if (phydev->supported & (HPM_ENET_PHY_FEATURE_1000BASET_HALF |
                              HPM_ENET_PHY_FEATURE_1000BASET_FULL)) {
        ret = hpm_enet_phy_reg_read(phydev, HPM_ENET_GENPHY_STAT1000, &stat1000);
        if (ret < 0) {
            phydev->link = false;
            HPM_ENET_PHY_ELOG("phy addr=%d: read STAT1000 failed\n",
                        phydev->bd_info.phy_addr);
            return ret;
        }

        if (stat1000 & HPM_ENET_GENPHY_STAT1000_MSFAIL) {
            phydev->link = false;
            HPM_ENET_PHY_ELOG("phy addr=%d: master/slave resolution failed\n",
                        phydev->bd_info.phy_addr);
            return -1;
        }

        if (stat1000 & HPM_ENET_GENPHY_STAT1000_FULL)
            lp_adv |= HPM_ENET_PHY_FEATURE_1000BASET_FULL;
        if (stat1000 & HPM_ENET_GENPHY_STAT1000_HALF)
            lp_adv |= HPM_ENET_PHY_FEATURE_1000BASET_HALF;
    }

    ret = hpm_enet_phy_reg_read(phydev, HPM_ENET_GENPHY_LPA, &lpa);
    if (ret < 0) {
        phydev->link = false;
        HPM_ENET_PHY_ELOG("phy addr=%d: read LPA failed\n", phydev->bd_info.phy_addr);
        return ret;
    }

    if (lpa & HPM_ENET_GENPHY_LPA_10HALF)
        lp_adv |= HPM_ENET_PHY_FEATURE_10BASET_HALF;
    if (lpa & HPM_ENET_GENPHY_LPA_10FULL)
        lp_adv |= HPM_ENET_PHY_FEATURE_10BASET_FULL;
    if (lpa & HPM_ENET_GENPHY_LPA_100HALF)
        lp_adv |= HPM_ENET_PHY_FEATURE_100BASET_HALF;
    if (lpa & HPM_ENET_GENPHY_LPA_100FULL)
        lp_adv |= HPM_ENET_PHY_FEATURE_100BASET_FULL;
    if (lpa & HPM_ENET_GENPHY_LPA_PAUSE_CAP)
        lp_adv |= HPM_ENET_PHY_FEATURE_PAUSE;
    if (lpa & HPM_ENET_GENPHY_LPA_PAUSE_ASYM)
        lp_adv |= HPM_ENET_PHY_FEATURE_ASYM_PAUSE;

    phydev->lp_advertising = lp_adv;

    common = lp_adv & phydev->advertising;

    phydev->speed = HPM_ENET_PHY_SPEED_10M;
    phydev->duplex = HPM_ENET_PHY_DUPLEX_HALF;

    if (common & HPM_ENET_PHY_FEATURE_1000BASET_FULL) {
        phydev->speed = HPM_ENET_PHY_SPEED_1000M;
        phydev->duplex = HPM_ENET_PHY_DUPLEX_FULL;
    } else if (common & HPM_ENET_PHY_FEATURE_1000BASET_HALF) {
        phydev->speed = HPM_ENET_PHY_SPEED_1000M;
    } else if (common & HPM_ENET_PHY_FEATURE_100BASET_FULL) {
        phydev->speed = HPM_ENET_PHY_SPEED_100M;
        phydev->duplex = HPM_ENET_PHY_DUPLEX_FULL;
    } else if (common & HPM_ENET_PHY_FEATURE_100BASET_HALF) {
        phydev->speed = HPM_ENET_PHY_SPEED_100M;
    } else if (common & HPM_ENET_PHY_FEATURE_10BASET_FULL) {
        phydev->duplex = HPM_ENET_PHY_DUPLEX_FULL;
    }

    HPM_ENET_PHY_DLOG("phy addr=%d: link up, speed=%d duplex=%d lp_adv=0x%x common=0x%x\n",
                phydev->bd_info.phy_addr, phydev->speed, phydev->duplex,
                lp_adv, common);

    return 0;
}

int hpm_enet_genphy_aneg_is_done(hpm_enet_phy_dev_t *phydev, bool *done)
{
    uint16_t bmsr;
    int ret;

    ret = hpm_enet_phy_reg_read(phydev, HPM_ENET_GENPHY_BMSR, &bmsr);
    if (ret < 0)
        return ret;

    *done = !!(bmsr & HPM_ENET_GENPHY_BMSR_ANEGCOMPLETE);
    return 0;
}

int hpm_enet_genphy_set_loopback(hpm_enet_phy_dev_t *phydev, bool enable)
{
    uint16_t mask = enable ? HPM_ENET_GENPHY_BMCR_LOOPBACK : 0;

    return hpm_enet_phy_reg_modify(phydev, HPM_ENET_GENPHY_BMCR,
                             HPM_ENET_GENPHY_BMCR_LOOPBACK, mask);
}

int hpm_enet_genphy_read_mmd(hpm_enet_phy_dev_t *phydev, int devad,
                            uint16_t regnum, uint16_t *val)
{
    hpm_enet_phy_bd_info_t *bd = &phydev->bd_info;
    int addr = bd->phy_addr;
    int ret;

    HPM_ENET_PHY_LOCK();
    ret = bd->ops.write(bd, addr, HPM_ENET_GENPHY_MMD_CTRL, (uint16_t)devad);
    if (ret == 0)
        ret = bd->ops.write(bd, addr, HPM_ENET_GENPHY_MMD_DATA, regnum);
    if (ret == 0)
        ret = bd->ops.write(bd, addr, HPM_ENET_GENPHY_MMD_CTRL,
                            (uint16_t)(devad | HPM_ENET_GENPHY_MMD_CTRL_NOINCR));
    if (ret == 0)
        ret = bd->ops.read(bd, addr, HPM_ENET_GENPHY_MMD_DATA, val);
    HPM_ENET_PHY_UNLOCK();
    return ret;
}

int hpm_enet_genphy_write_mmd(hpm_enet_phy_dev_t *phydev, int devad,
                             uint16_t regnum, uint16_t val)
{
    hpm_enet_phy_bd_info_t *bd = &phydev->bd_info;
    int addr = bd->phy_addr;
    int ret;

    HPM_ENET_PHY_LOCK();
    ret = bd->ops.write(bd, addr, HPM_ENET_GENPHY_MMD_CTRL, (uint16_t)devad);
    if (ret == 0)
        ret = bd->ops.write(bd, addr, HPM_ENET_GENPHY_MMD_DATA, regnum);
    if (ret == 0)
        ret = bd->ops.write(bd, addr, HPM_ENET_GENPHY_MMD_CTRL,
                            (uint16_t)(devad | HPM_ENET_GENPHY_MMD_CTRL_NOINCR));
    if (ret == 0)
        ret = bd->ops.write(bd, addr, HPM_ENET_GENPHY_MMD_DATA, val);
    HPM_ENET_PHY_UNLOCK();
    return ret;
}

hpm_enet_phy_drv_t hpm_enet_genphy_drv = {
    .phy_id        = 0xffffffff,
    .phy_id_mask   = 0xffffffff,
    .name          = "Generic PHY",
    .features      = HPM_ENET_PHY_FEATURE_GBIT,
    .soft_reset    = NULL,
    .config_init   = NULL,
    .set_loopback  = hpm_enet_genphy_set_loopback,
};
