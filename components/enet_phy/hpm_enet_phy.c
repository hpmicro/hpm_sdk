/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include "hpm_enet_phy.h"

extern hpm_enet_phy_drv_t hpm_enet_genphy_drv;
#if defined(CONFIG_HPM_ENET_PHY_RTL8211) && CONFIG_HPM_ENET_PHY_RTL8211
extern hpm_enet_phy_drv_t realtek_rtl8211f;
#endif
#if defined(CONFIG_HPM_ENET_PHY_RTL8201) && CONFIG_HPM_ENET_PHY_RTL8201
extern hpm_enet_phy_drv_t realtek_rtl8201f;
#endif
#if defined(CONFIG_HPM_ENET_PHY_JL1111) && CONFIG_HPM_ENET_PHY_JL1111
extern hpm_enet_phy_drv_t jlsemi_jl1111;
#endif
#if defined(CONFIG_HPM_ENET_PHY_LAN8720) && CONFIG_HPM_ENET_PHY_LAN8720
extern hpm_enet_phy_drv_t microchip_lan8720;
#endif
#if defined(CONFIG_HPM_ENET_PHY_DP83848) && CONFIG_HPM_ENET_PHY_DP83848
extern hpm_enet_phy_drv_t ti_dp83848;
#endif
#if defined(CONFIG_HPM_ENET_PHY_DP83826) && CONFIG_HPM_ENET_PHY_DP83826
extern hpm_enet_phy_drv_t ti_dp83826;
#endif
#if defined(CONFIG_HPM_ENET_PHY_DP83867) && CONFIG_HPM_ENET_PHY_DP83867
extern hpm_enet_phy_drv_t ti_dp83867;
#endif
#if defined(CONFIG_HPM_ENET_PHY_VSC8541) && CONFIG_HPM_ENET_PHY_VSC8541
extern hpm_enet_phy_drv_t microchip_vsc8541;
#endif

static hpm_enet_phy_drv_t *phy_drvs[] = {
    &hpm_enet_genphy_drv,
#if defined(CONFIG_HPM_ENET_PHY_RTL8211) && CONFIG_HPM_ENET_PHY_RTL8211
    &realtek_rtl8211f,
#endif
#if defined(CONFIG_HPM_ENET_PHY_RTL8201) && CONFIG_HPM_ENET_PHY_RTL8201
    &realtek_rtl8201f,
#endif
#if defined(CONFIG_HPM_ENET_PHY_JL1111) && CONFIG_HPM_ENET_PHY_JL1111
    &jlsemi_jl1111,
#endif
#if defined(CONFIG_HPM_ENET_PHY_LAN8720) && CONFIG_HPM_ENET_PHY_LAN8720
    &microchip_lan8720,
#endif
#if defined(CONFIG_HPM_ENET_PHY_DP83848) && CONFIG_HPM_ENET_PHY_DP83848
    &ti_dp83848,
#endif
#if defined(CONFIG_HPM_ENET_PHY_DP83826) && CONFIG_HPM_ENET_PHY_DP83826
    &ti_dp83826,
#endif
#if defined(CONFIG_HPM_ENET_PHY_DP83867) && CONFIG_HPM_ENET_PHY_DP83867
    &ti_dp83867,
#endif
#if defined(CONFIG_HPM_ENET_PHY_VSC8541) && CONFIG_HPM_ENET_PHY_VSC8541
    &microchip_vsc8541,
#endif
};

#define HPM_ENET_PHY_ARRAY_SIZE(a)  (sizeof(a) / sizeof((a)[0]))

struct hpm_enet_phy_notifier {
    struct hpm_enet_phy_notifier *next;
    union {
        hpm_enet_phy_adjust_link_t link_cb;
        hpm_enet_phy_event_hook_t event_cb;
    };
    void *priv;
};

static hpm_enet_phy_dev_t phy_devs[CONFIG_HPM_ENET_PHY_MAX_PHY_NUM];
static hpm_enet_phy_notifier_t phy_notifiers[CONFIG_HPM_ENET_PHY_MAX_NOTIFIER_NUM];

static int __hpm_enet_phy_start_aneg(hpm_enet_phy_dev_t *phydev);
static void __hpm_enet_phy_poll_one(hpm_enet_phy_dev_t *phydev);
static void hpm_enet_phy_event_notify(hpm_enet_phy_dev_t *phydev, hpm_enet_phy_event_t event);
static void hpm_enet_phy_link_notify(hpm_enet_phy_dev_t *phydev,
                                    hpm_enet_phy_link_event_t event,
                                    hpm_enet_phy_speed_t speed, hpm_enet_phy_duplex_t duplex);
static int hpm_enet_phy_mdio_scan_phy(hpm_enet_phy_bd_info_t *bd_info, int *phy_addr);
static void hpm_enet_phy_notifier_release(hpm_enet_phy_dev_t *phydev);
static void hpm_enet_phy_dev_clear(hpm_enet_phy_dev_t *phydev);
static int phy_scan_read_locked(hpm_enet_phy_bd_info_t *bd_info, int addr,
                                uint16_t reg, uint16_t *val);

hpm_enet_phy_dev_t *hpm_enet_phy_create(hpm_enet_phy_bd_info_t *bd_info)
{
    hpm_enet_phy_dev_t *phydev = NULL;
    hpm_enet_phy_drv_t *drv;
    uint32_t phy_id;
    uint16_t id1, id2;
    int i, ret;

    HPM_ENET_PHY_LOCK();
    for (i = 0; i < CONFIG_HPM_ENET_PHY_MAX_PHY_NUM; i++) {
        if (!phy_devs[i].used) {
            phydev = &phy_devs[i];
            memset(phydev, 0, sizeof(*phydev));
            phydev->used = true;
            break;
        }
    }
    HPM_ENET_PHY_UNLOCK();
    if (!phydev) {
        HPM_ENET_PHY_ELOG("no free PHY device slot\n");
        return NULL;
    }

    phydev->bd_info      = *bd_info;
    phydev->autoneg      = HPM_ENET_PHY_AUTONEG_ENABLE;
    phydev->link         = false;
    phydev->link_timeout = CONFIG_HPM_ENET_PHY_PHY_AN_TIMEOUT_S;

    if (!bd_info->ops.read || !bd_info->ops.write) {
        HPM_ENET_PHY_ELOG("bd_info->ops.read/write are mandatory\n");
        goto err;
    }

    if (bd_info->offset > 31) {
        HPM_ENET_PHY_ELOG("bd_info->offset %u out of range\n", bd_info->offset);
        goto err;
    }
    if ((bd_info->phy_addr != HPM_ENET_PHY_PHY_ADDR_AUTO) &&
        ((bd_info->phy_addr < 0) || (bd_info->phy_addr + bd_info->offset > 31))) {
        HPM_ENET_PHY_ELOG("bd_info->phy_addr %d out of range\n", bd_info->phy_addr);
        goto err;
    }

    if (bd_info->ops.init)
        bd_info->ops.init(phydev);
    if (bd_info->ops.reset) {
        hpm_enet_phy_event_notify(phydev, HPM_ENET_PHY_EVENT_PRE_HW_RESET);
        bd_info->ops.reset(phydev);
        hpm_enet_phy_event_notify(phydev, HPM_ENET_PHY_EVENT_POST_HW_RESET);
    }

    if (phydev->bd_info.phy_addr == HPM_ENET_PHY_PHY_ADDR_AUTO) {
        for (i = 0; i < 5; i++) {
            ret = hpm_enet_phy_mdio_scan_phy(&phydev->bd_info,
                                        &phydev->bd_info.phy_addr);
            if (ret == 0)
                break;
            HPM_ENET_PHY_DELAY_MS(10);
        }
        if (i >= 5) {
            HPM_ENET_PHY_ELOG("PHY address scan failed\n");
            goto err;
        }
    }

    hpm_enet_phy_event_notify(phydev, HPM_ENET_PHY_EVENT_PRE_ID_PROBE);
    for (i = 0; i < CONFIG_HPM_ENET_PHY_PHY_ID_TIMEOUT_MS; i++) {
        HPM_ENET_PHY_DELAY_MS(1);

        ret = hpm_enet_phy_reg_read(phydev, HPM_ENET_GENPHY_PHYSID1, &id1);
        if (ret < 0)
            continue;
        ret = hpm_enet_phy_reg_read(phydev, HPM_ENET_GENPHY_PHYSID2, &id2);
        if (ret < 0)
            continue;

        phy_id = ((uint32_t)id1 << 16) | id2;
        if (phy_id != 0 && phy_id != 0xffffffff)
            break;
    }
    if (i >= CONFIG_HPM_ENET_PHY_PHY_ID_TIMEOUT_MS) {
        HPM_ENET_PHY_ELOG("phy addr=%d: ID read timeout\n", phydev->bd_info.phy_addr);
        goto err;
    }

    phydev->phy_id = phy_id;
    HPM_ENET_PHY_DLOG("phy addr=%d: id=0x%08x\n", phydev->bd_info.phy_addr, phy_id);

    for (i = 0; i < HPM_ENET_PHY_ARRAY_SIZE(phy_drvs); i++) {
        drv = phy_drvs[i];
        if ((phy_id & drv->phy_id_mask) == (drv->phy_id & drv->phy_id_mask)) {
            phydev->phy_drv = drv;
            HPM_ENET_PHY_DLOG("phy addr=%d: matched drv=%s\n", phydev->bd_info.phy_addr, drv->name);
            break;
        }
    }
    if (!phydev->phy_drv) {
        phydev->phy_drv = &hpm_enet_genphy_drv;
        HPM_ENET_PHY_DLOG("phy addr=%d: no match, fallback to %s\n",
                    phydev->bd_info.phy_addr, hpm_enet_genphy_drv.name);
    }

    hpm_enet_phy_event_notify(phydev, HPM_ENET_PHY_EVENT_POST_ID_PROBE);

    ret = hpm_enet_phy_soft_reset(phydev);
    if (ret < 0) {
        HPM_ENET_PHY_ELOG("phy addr=%d: soft reset failed\n", phydev->bd_info.phy_addr);
        goto err;
    }

    ret = hpm_enet_phy_config_init(phydev);
    if (ret < 0) {
        HPM_ENET_PHY_ELOG("phy addr=%d: config init failed\n", phydev->bd_info.phy_addr);
        goto err;
    }

    phydev->state = HPM_ENET_PHY_STATE_CREATED;

    HPM_ENET_PHY_DLOG("phy addr=%d: created, id=0x%08x drv=%s supported=0x%x\n",
                phydev->bd_info.phy_addr, phy_id, phydev->phy_drv->name,
                phydev->supported);

    return phydev;

err:
    hpm_enet_phy_dev_clear(phydev);
    return NULL;
}

int hpm_enet_phy_register_adjust_link(hpm_enet_phy_dev_t *phydev,
                                     hpm_enet_phy_adjust_link_t link_cb, void *priv)
{
    hpm_enet_phy_notifier_t *n;
    int i;

    if (!link_cb)
        return -1;

    HPM_ENET_PHY_LOCK();

    for (n = phydev->link_notifier_list; n; n = n->next) {
        if (n->link_cb == link_cb) {
            HPM_ENET_PHY_UNLOCK();
            return 0;
        }
    }

    for (i = 0; i < CONFIG_HPM_ENET_PHY_MAX_NOTIFIER_NUM; i++) {
        if (!phy_notifiers[i].link_cb) {
            n = &phy_notifiers[i];
            n->link_cb = link_cb;
            n->priv    = priv;
            n->next    = phydev->link_notifier_list;
            phydev->link_notifier_list = n;
            HPM_ENET_PHY_UNLOCK();
            return 0;
        }
    }

    HPM_ENET_PHY_UNLOCK();
    return -1;
}

int hpm_enet_phy_unregister_adjust_link(hpm_enet_phy_dev_t *phydev,
                                       hpm_enet_phy_adjust_link_t link_cb)
{
    hpm_enet_phy_notifier_t **pp = &phydev->link_notifier_list;

    if (!link_cb)
        return -1;

    HPM_ENET_PHY_LOCK();

    while (*pp) {
        if ((*pp)->link_cb == link_cb) {
            (*pp)->link_cb = NULL;
            *pp = (*pp)->next;
            HPM_ENET_PHY_UNLOCK();
            return 0;
        }
        pp = &(*pp)->next;
    }

    HPM_ENET_PHY_UNLOCK();
    return -1;
}

int hpm_enet_phy_register_event(hpm_enet_phy_dev_t *phydev,
                               hpm_enet_phy_event_hook_t event_cb, void *priv)
{
    hpm_enet_phy_notifier_t *n;
    int i;

    if (!event_cb)
        return -1;

    HPM_ENET_PHY_LOCK();

    for (n = phydev->event_notifier_list; n; n = n->next) {
        if (n->event_cb == event_cb) {
            HPM_ENET_PHY_UNLOCK();
            return 0;
        }
    }

    for (i = 0; i < CONFIG_HPM_ENET_PHY_MAX_NOTIFIER_NUM; i++) {
        if (!phy_notifiers[i].event_cb) {
            n = &phy_notifiers[i];
            n->event_cb = event_cb;
            n->priv     = priv;
            n->next     = phydev->event_notifier_list;
            phydev->event_notifier_list = n;
            HPM_ENET_PHY_UNLOCK();
            return 0;
        }
    }

    HPM_ENET_PHY_UNLOCK();
    return -1;
}

int hpm_enet_phy_unregister_event(hpm_enet_phy_dev_t *phydev,
                                 hpm_enet_phy_event_hook_t event_cb)
{
    hpm_enet_phy_notifier_t **pp = &phydev->event_notifier_list;

    if (!event_cb)
        return -1;

    HPM_ENET_PHY_LOCK();

    while (*pp) {
        if ((*pp)->event_cb == event_cb) {
            (*pp)->event_cb = NULL;
            *pp = (*pp)->next;
            HPM_ENET_PHY_UNLOCK();
            return 0;
        }
        pp = &(*pp)->next;
    }

    HPM_ENET_PHY_UNLOCK();
    return -1;
}

int hpm_enet_phy_destroy(hpm_enet_phy_dev_t *phydev)
{
    hpm_enet_phy_poll_stop(phydev);

    hpm_enet_phy_dev_clear(phydev);
    return 0;
}

int hpm_enet_phy_poll_start(hpm_enet_phy_dev_t *phydev)
{
    if (phydev->state == HPM_ENET_PHY_STATE_AN ||
        phydev->state == HPM_ENET_PHY_STATE_FORCING ||
        phydev->state == HPM_ENET_PHY_STATE_RUNNING ||
        phydev->state == HPM_ENET_PHY_STATE_NOLINK)
        return 0;

    HPM_ENET_PHY_DLOG("phy addr=%d: %s, poll start\n",
                phydev->bd_info.phy_addr, hpm_enet_phy_state_str(phydev->state));
    return __hpm_enet_phy_start_aneg(phydev);
}

int hpm_enet_phy_poll_stop(hpm_enet_phy_dev_t *phydev)
{
    if (phydev->state == HPM_ENET_PHY_STATE_HALTED)
        return 0;

    HPM_ENET_PHY_DLOG("phy addr=%d: %s, poll stop\n",
                phydev->bd_info.phy_addr, hpm_enet_phy_state_str(phydev->state));
    HPM_ENET_PHY_ATOMIC_SET(phydev->state, HPM_ENET_PHY_STATE_HALTED);
    return 0;
}

int hpm_enet_phy_set(hpm_enet_phy_dev_t *phydev, hpm_enet_phy_autoneg_t autoneg,
                   uint32_t advertising, hpm_enet_phy_speed_t speed, hpm_enet_phy_duplex_t duplex)
{
    bool aneg = (autoneg == HPM_ENET_PHY_AUTONEG_ENABLE);
    int ret;

    if (aneg) {
        if (advertising == 0)
            advertising = phydev->supported;
        else {
            advertising &= phydev->supported;
            if (advertising == 0) {
                HPM_ENET_PHY_ELOG("phy addr=%d: no common capability\n",
                            phydev->bd_info.phy_addr);
                return -1;
            }
        }
        phydev->advertising = advertising;
    } else {
        if (speed == HPM_ENET_PHY_SPEED_1000M) {
            HPM_ENET_PHY_ELOG("phy addr=%d: forced 1000M not supported\n",
                        phydev->bd_info.phy_addr);
            return -1;
        }
        if (speed == HPM_ENET_PHY_SPEED_10M && duplex == HPM_ENET_PHY_DUPLEX_FULL &&
            !(phydev->supported & HPM_ENET_PHY_FEATURE_10BASET_FULL))
            goto unsupported;
        if (speed == HPM_ENET_PHY_SPEED_10M && duplex == HPM_ENET_PHY_DUPLEX_HALF &&
            !(phydev->supported & HPM_ENET_PHY_FEATURE_10BASET_HALF))
            goto unsupported;
        if (speed == HPM_ENET_PHY_SPEED_100M && duplex == HPM_ENET_PHY_DUPLEX_FULL &&
            !(phydev->supported & HPM_ENET_PHY_FEATURE_100BASET_FULL))
            goto unsupported;
        if (speed == HPM_ENET_PHY_SPEED_100M && duplex == HPM_ENET_PHY_DUPLEX_HALF &&
            !(phydev->supported & HPM_ENET_PHY_FEATURE_100BASET_HALF))
            goto unsupported;

        phydev->speed = speed;
        phydev->duplex = duplex;
    }

    phydev->autoneg = autoneg;

    HPM_ENET_PHY_DLOG("phy addr=%d: set autoneg=%d advertising=0x%x speed=%d duplex=%d\n",
                phydev->bd_info.phy_addr, autoneg, phydev->advertising, speed, duplex);

    if (phydev->state == HPM_ENET_PHY_STATE_CREATED ||
        phydev->state == HPM_ENET_PHY_STATE_HALTED)
        return 0;

    ret = hpm_enet_genphy_config_aneg(phydev);
    if (ret < 0)
        return ret;

    HPM_ENET_PHY_ATOMIC_SET(phydev->state, aneg ? HPM_ENET_PHY_STATE_AN : HPM_ENET_PHY_STATE_FORCING);
    phydev->link_timeout = CONFIG_HPM_ENET_PHY_PHY_AN_TIMEOUT_S;
    HPM_ENET_PHY_DLOG("phy addr=%d: %s, set\n",
                phydev->bd_info.phy_addr, hpm_enet_phy_state_str(phydev->state));
    return 0;

unsupported:
    HPM_ENET_PHY_ELOG("phy addr=%d: speed=%d duplex=%d not in supported=0x%x\n",
                phydev->bd_info.phy_addr, speed, duplex, phydev->supported);
    return -1;
}

int hpm_enet_phy_get(hpm_enet_phy_dev_t *phydev, bool *link,
                   hpm_enet_phy_autoneg_t *autoneg, uint32_t *advertising,
                   hpm_enet_phy_speed_t *speed, hpm_enet_phy_duplex_t *duplex)
{
    *link = (phydev->state == HPM_ENET_PHY_STATE_RUNNING);
    *autoneg = phydev->autoneg;
    *advertising = phydev->advertising;
    *speed = phydev->speed;
    *duplex = phydev->duplex;
    return 0;
}

int hpm_enet_phy_get_features(hpm_enet_phy_dev_t *phydev, uint32_t *features)
{
    *features = phydev->supported;
    return 0;
}

const char *hpm_enet_phy_get_name(hpm_enet_phy_dev_t *phydev)
{
    if (phydev == NULL || phydev->phy_drv == NULL) {
        return "unknown";
    }
    return phydev->phy_drv->name;
}

void hpm_enet_phy_delay_ms(uint32_t ms)
{
    volatile uint32_t count = ms * 200000;
    while (count--)
        __asm volatile("nop");
}

int hpm_enet_phy_soft_reset(hpm_enet_phy_dev_t *phydev)
{
    int ret;

    hpm_enet_phy_event_notify(phydev, HPM_ENET_PHY_EVENT_PRE_SOFT_RESET);

    if (phydev->phy_drv && phydev->phy_drv->soft_reset)
        ret = phydev->phy_drv->soft_reset(phydev);
    else
        ret = hpm_enet_genphy_soft_reset(phydev);

    hpm_enet_phy_event_notify(phydev, HPM_ENET_PHY_EVENT_POST_SOFT_RESET);
    return ret;
}

int hpm_enet_phy_set_loopback(hpm_enet_phy_dev_t *phydev, bool enable)
{
    if (phydev->phy_drv && phydev->phy_drv->set_loopback)
        return phydev->phy_drv->set_loopback(phydev, enable);
    else
        return hpm_enet_genphy_set_loopback(phydev, enable);
}

int hpm_enet_phy_config_init(hpm_enet_phy_dev_t *phydev)
{
    int ret;

    hpm_enet_phy_event_notify(phydev, HPM_ENET_PHY_EVENT_PRE_CONFIG_INIT);

    if (phydev->phy_drv && phydev->phy_drv->config_init)
        ret = phydev->phy_drv->config_init(phydev);
    else
        ret = hpm_enet_genphy_config_init(phydev);

    hpm_enet_phy_event_notify(phydev, HPM_ENET_PHY_EVENT_POST_CONFIG_INIT);
    return ret;
}

void hpm_enet_phy_dev_poll_per_sec(void)
{
    for (int i = 0; i < CONFIG_HPM_ENET_PHY_MAX_PHY_NUM; i++) {
        if (phy_devs[i].used && phy_devs[i].state != HPM_ENET_PHY_STATE_HALTED)
            __hpm_enet_phy_poll_one(&phy_devs[i]);
    }
}

int hpm_enet_phy_reg_read(hpm_enet_phy_dev_t *phydev, uint16_t reg, uint16_t *val)
{
    HPM_ENET_PHY_LOCK();
    int ret = phydev->bd_info.ops.read(&phydev->bd_info,
                                        phydev->bd_info.phy_addr, reg, val);
    HPM_ENET_PHY_UNLOCK();
    return ret;
}

int hpm_enet_phy_reg_write(hpm_enet_phy_dev_t *phydev, uint16_t reg, uint16_t val)
{
    HPM_ENET_PHY_LOCK();
    int ret = phydev->bd_info.ops.write(&phydev->bd_info,
                                         phydev->bd_info.phy_addr, reg, val);
    HPM_ENET_PHY_UNLOCK();
    return ret;
}

int hpm_enet_phy_add_reg_read(hpm_enet_phy_dev_t *phydev, int addr,
                              uint16_t reg, uint16_t *val)
{
    int ret;

    if ((phydev == NULL) || (val == NULL) || (addr < 0))
        return -1;

    HPM_ENET_PHY_LOCK();
    ret = phydev->bd_info.ops.read(&phydev->bd_info, addr, reg, val);
    HPM_ENET_PHY_UNLOCK();
    return ret;
}

int hpm_enet_phy_add_reg_write(hpm_enet_phy_dev_t *phydev, int addr,
                               uint16_t reg, uint16_t val)
{
    int ret;

    if ((phydev == NULL) || (addr < 0))
        return -1;

    HPM_ENET_PHY_LOCK();
    ret = phydev->bd_info.ops.write(&phydev->bd_info, addr, reg, val);
    HPM_ENET_PHY_UNLOCK();
    return ret;
}

int hpm_enet_phy_select_page(hpm_enet_phy_dev_t *phydev, int page)
{
    int oldpage, ret;

    if (!phydev->phy_drv || !phydev->phy_drv->read_page)
        return 0;

    ret = phydev->phy_drv->read_page(phydev, &oldpage);
    if (ret < 0)
        return ret;

    if (oldpage != page) {
        ret = phydev->phy_drv->write_page(phydev, page);
        if (ret < 0)
            return ret;
    }

    return oldpage;
}

void hpm_enet_phy_restore_page(hpm_enet_phy_dev_t *phydev, int oldpage)
{
    if (phydev->phy_drv && phydev->phy_drv->write_page)
        phydev->phy_drv->write_page(phydev, oldpage);
}

int hpm_enet_phy_page_reg_read(hpm_enet_phy_dev_t *phydev, uint16_t page,
                          uint16_t reg, uint16_t *val)
{
    int oldpage = hpm_enet_phy_select_page(phydev, (int)page);
    if (oldpage < 0)
        return oldpage;

    int ret = hpm_enet_phy_reg_read(phydev, reg, val);
    hpm_enet_phy_restore_page(phydev, oldpage);
    return ret;
}

int hpm_enet_phy_page_reg_write(hpm_enet_phy_dev_t *phydev, uint16_t page,
                           uint16_t reg, uint16_t val)
{
    int oldpage = hpm_enet_phy_select_page(phydev, (int)page);
    if (oldpage < 0)
        return oldpage;

    int ret = hpm_enet_phy_reg_write(phydev, reg, val);
    hpm_enet_phy_restore_page(phydev, oldpage);
    return ret;
}

int hpm_enet_phy_reg_modify(hpm_enet_phy_dev_t *phydev, uint16_t reg,
                       uint16_t clr_mask, uint16_t set_mask)
{
    uint16_t val;
    int ret;

    HPM_ENET_PHY_LOCK();
    ret = phydev->bd_info.ops.read(&phydev->bd_info,
                                    phydev->bd_info.phy_addr, reg, &val);
    if (ret == 0) {
        val &= ~clr_mask;
        val |= set_mask;
        ret = phydev->bd_info.ops.write(&phydev->bd_info,
                                         phydev->bd_info.phy_addr, reg, val);
    }
    HPM_ENET_PHY_UNLOCK();
    return ret;
}

/*
 * Static helpers below.
 */

static int __hpm_enet_phy_start_aneg(hpm_enet_phy_dev_t *phydev)
{
    int ret;

    ret = hpm_enet_genphy_config_aneg(phydev);
    if (ret < 0)
        return ret;

    phydev->state = (phydev->autoneg == HPM_ENET_PHY_AUTONEG_ENABLE)
                    ? HPM_ENET_PHY_STATE_AN : HPM_ENET_PHY_STATE_FORCING;
    phydev->link_timeout = CONFIG_HPM_ENET_PHY_PHY_AN_TIMEOUT_S;
    HPM_ENET_PHY_DLOG("phy addr=%d: %s, start AN, timeout=%d\n",
                phydev->bd_info.phy_addr, hpm_enet_phy_state_str(phydev->state),
                phydev->link_timeout);
    return 0;
}

/*
 * Per-tick state machine for a single PHY.  Design constraints:
 *
 * - Independent if-blocks (not else-if) permit intra-tick cascade:
 *   a state transition in one block (e.g. AN → NOLINK) is re-evaluated
 *   by downstream blocks within the same tick, eliminating the 1 s
 *   latency that a chained if-else would introduce.
 *
 * - NOLINK is evaluated last so a freshly-dropped link reaches the
 *   re-read path immediately — AN may have transitioned to NOLINK
 *   earlier in this tick, and NOLINK can recover back to RUNNING
 *   without waiting for the next cycle.
 *
 * - Notifications are edge-triggered: was_running snapshots state before
 *   processing; LINK_UP fires when state enters RUNNING, LINK_DOWN when
 *   it leaves RUNNING.
 */
static void __hpm_enet_phy_poll_one(hpm_enet_phy_dev_t *phydev)
{
    bool was_running = (phydev->state == HPM_ENET_PHY_STATE_RUNNING);
    bool done;

    if (phydev->state == HPM_ENET_PHY_STATE_AN) {
        hpm_enet_genphy_read_status(phydev);

        if (!phydev->link) {
            HPM_ENET_PHY_DLOG("phy addr=%d: AN, link lost\n",
                        phydev->bd_info.phy_addr);
            HPM_ENET_PHY_ATOMIC_SET(phydev->state, HPM_ENET_PHY_STATE_NOLINK);
        } else {
            done = false;
            hpm_enet_genphy_aneg_is_done(phydev, &done);
            if (done) {
                HPM_ENET_PHY_DLOG("phy addr=%d: AN, complete speed=%d duplex=%d\n",
                            phydev->bd_info.phy_addr, phydev->speed, phydev->duplex);
                HPM_ENET_PHY_ATOMIC_SET(phydev->state, HPM_ENET_PHY_STATE_RUNNING);
            } else if (phydev->link_timeout > 0) {
                phydev->link_timeout--;
            } else {
                HPM_ENET_PHY_WLOG("phy addr=%d: AN, timeout, restarting\n",
                            phydev->bd_info.phy_addr);
                phydev->link_timeout = CONFIG_HPM_ENET_PHY_PHY_AN_TIMEOUT_S;
                __hpm_enet_phy_start_aneg(phydev);
            }
        }
    }

    if (phydev->state == HPM_ENET_PHY_STATE_FORCING) {
        hpm_enet_genphy_read_status(phydev);

        if (phydev->link) {
            HPM_ENET_PHY_DLOG("phy addr=%d: FORCING, link up\n",
                        phydev->bd_info.phy_addr);
            HPM_ENET_PHY_ATOMIC_SET(phydev->state, HPM_ENET_PHY_STATE_RUNNING);
        } else if (phydev->link_timeout > 0) {
            phydev->link_timeout--;
        } else {
            HPM_ENET_PHY_WLOG("phy addr=%d: FORCING, timeout, reconfig\n",
                        phydev->bd_info.phy_addr);
            phydev->link_timeout = CONFIG_HPM_ENET_PHY_PHY_AN_TIMEOUT_S;
            hpm_enet_genphy_config_aneg(phydev);
        }
    }

    if (phydev->state == HPM_ENET_PHY_STATE_RUNNING) {
        int ps = phydev->speed, pd = phydev->duplex;

        hpm_enet_genphy_read_status(phydev);

        if (!phydev->link) {
            HPM_ENET_PHY_DLOG("phy addr=%d: RUNNING, link lost\n",
                        phydev->bd_info.phy_addr);
            HPM_ENET_PHY_ATOMIC_SET(phydev->state, HPM_ENET_PHY_STATE_NOLINK);
        } else if (phydev->speed != ps || phydev->duplex != pd) {
            HPM_ENET_PHY_DLOG("phy addr=%d: RUNNING, speed/duplex %d→%d\n",
                        phydev->bd_info.phy_addr, ps, phydev->speed);
            hpm_enet_phy_link_notify(phydev, HPM_ENET_PHY_LINK_UP_CHANGE,
                                    phydev->speed, phydev->duplex);
            hpm_enet_phy_event_notify(phydev, HPM_ENET_PHY_EVENT_LINK_UP_CHANGE);
        }
    }

    /* Evaluated last — handles cascaded transitions from AN/FORCING/RUNNING
     * within the same tick.
     */
    if (phydev->state == HPM_ENET_PHY_STATE_NOLINK) {
        hpm_enet_genphy_read_status(phydev);

        if (phydev->link) {
            if (phydev->autoneg == HPM_ENET_PHY_AUTONEG_ENABLE) {
                done = false;
                hpm_enet_genphy_aneg_is_done(phydev, &done);
                if (!done) {
                    HPM_ENET_PHY_DLOG("phy addr=%d: NOLINK, link up, AN not done\n",
                                phydev->bd_info.phy_addr);
                    HPM_ENET_PHY_ATOMIC_SET(phydev->state, HPM_ENET_PHY_STATE_AN);
                    phydev->link_timeout = CONFIG_HPM_ENET_PHY_PHY_AN_TIMEOUT_S;
                } else {
                    HPM_ENET_PHY_DLOG("phy addr=%d: NOLINK, link up, AN done, speed=%d duplex=%d\n",
                                phydev->bd_info.phy_addr, phydev->speed, phydev->duplex);
                    HPM_ENET_PHY_ATOMIC_SET(phydev->state, HPM_ENET_PHY_STATE_RUNNING);
                }
            } else {
                HPM_ENET_PHY_DLOG("phy addr=%d: NOLINK, link up, forced\n",
                            phydev->bd_info.phy_addr);
                HPM_ENET_PHY_ATOMIC_SET(phydev->state, HPM_ENET_PHY_STATE_RUNNING);
            }
        }
    }

    bool is_running = (phydev->state == HPM_ENET_PHY_STATE_RUNNING);

    if (is_running && !was_running) {
        hpm_enet_phy_link_notify(phydev, HPM_ENET_PHY_LINK_UP,
                                phydev->speed, phydev->duplex);
        hpm_enet_phy_event_notify(phydev, HPM_ENET_PHY_EVENT_LINK_UP);
    } else if (!is_running && was_running) {
        hpm_enet_phy_link_notify(phydev, HPM_ENET_PHY_LINK_DOWN,
                                HPM_ENET_PHY_SPEED_UNKNOWN, HPM_ENET_PHY_DUPLEX_UNKNOWN);
        hpm_enet_phy_event_notify(phydev, HPM_ENET_PHY_EVENT_LINK_DOWN);
    }
}

const char *hpm_enet_phy_speed_str(hpm_enet_phy_speed_t speed)
{
    switch (speed) {
    case HPM_ENET_PHY_SPEED_10M:   return "10M";
    case HPM_ENET_PHY_SPEED_100M:  return "100M";
    case HPM_ENET_PHY_SPEED_1000M: return "1000M";
    default:                       return "unknown";
    }
}

const char *hpm_enet_phy_duplex_str(hpm_enet_phy_duplex_t duplex)
{
    switch (duplex) {
    case HPM_ENET_PHY_DUPLEX_HALF: return "half";
    case HPM_ENET_PHY_DUPLEX_FULL: return "full";
    default:                       return "unknown";
    }
}

const char *hpm_enet_phy_state_str(hpm_enet_phy_state_t s)
{
    switch (s) {
    case HPM_ENET_PHY_STATE_CREATED: return "CREATED";
    case HPM_ENET_PHY_STATE_AN:      return "AN";
    case HPM_ENET_PHY_STATE_FORCING: return "FORCING";
    case HPM_ENET_PHY_STATE_RUNNING: return "RUNNING";
    case HPM_ENET_PHY_STATE_NOLINK:  return "NOLINK";
    case HPM_ENET_PHY_STATE_HALTED:  return "HALTED";
    default: return "?";
    }
}

const char *hpm_enet_phy_event_str(hpm_enet_phy_event_t e)
{
    switch (e) {
    case HPM_ENET_PHY_EVENT_PRE_HW_RESET:    return "PRE_HW_RESET";
    case HPM_ENET_PHY_EVENT_POST_HW_RESET:   return "POST_HW_RESET";
    case HPM_ENET_PHY_EVENT_PRE_ID_PROBE:    return "PRE_ID_PROBE";
    case HPM_ENET_PHY_EVENT_POST_ID_PROBE:   return "POST_ID_PROBE";
    case HPM_ENET_PHY_EVENT_PRE_SOFT_RESET:  return "PRE_SOFT_RESET";
    case HPM_ENET_PHY_EVENT_POST_SOFT_RESET: return "POST_SOFT_RESET";
    case HPM_ENET_PHY_EVENT_PRE_CONFIG_INIT:  return "PRE_CONFIG_INIT";
    case HPM_ENET_PHY_EVENT_POST_CONFIG_INIT: return "POST_CONFIG_INIT";
    case HPM_ENET_PHY_EVENT_LINK_DOWN:       return "LINK_DOWN";
    case HPM_ENET_PHY_EVENT_LINK_UP:         return "LINK_UP";
    case HPM_ENET_PHY_EVENT_LINK_UP_CHANGE:  return "LINK_UP_CHANGE";
    default: return "?";
    }
}

const char *hpm_enet_phy_link_event_str(hpm_enet_phy_link_event_t event)
{
    switch (event) {
    case HPM_ENET_PHY_LINK_DOWN:      return "DOWN";
    case HPM_ENET_PHY_LINK_UP:        return "UP";
    case HPM_ENET_PHY_LINK_UP_CHANGE: return "UP_CHANGE";
    default: return "?";
    }
}

static void hpm_enet_phy_event_notify(hpm_enet_phy_dev_t *phydev, hpm_enet_phy_event_t event)
{
    HPM_ENET_PHY_DLOG("phy addr=%d: event=%s\n", phydev->bd_info.phy_addr, hpm_enet_phy_event_str(event));
    hpm_enet_phy_notifier_t *n = phydev->event_notifier_list;

    while (n) {
        if (n->event_cb)
            n->event_cb(phydev, n->priv, event);
        n = n->next;
    }
}

static void hpm_enet_phy_link_notify(hpm_enet_phy_dev_t *phydev,
                                    hpm_enet_phy_link_event_t event,
                                    hpm_enet_phy_speed_t speed, hpm_enet_phy_duplex_t duplex)
{
    HPM_ENET_PHY_DLOG("phy addr=%d: LINK_%s speed=%s duplex=%s\n",
                phydev->bd_info.phy_addr,
                hpm_enet_phy_link_event_str(event),
                hpm_enet_phy_speed_str(speed), hpm_enet_phy_duplex_str(duplex));
    hpm_enet_phy_notifier_t *n = phydev->link_notifier_list;

    while (n) {
        if (n->link_cb)
            n->link_cb(phydev, n->priv, event, speed, duplex);
        n = n->next;
    }
}

/* Detach and return all notifier nodes to the pool under one lock.  A node
 * lives on exactly one chain (event or link), so the two walks never touch
 * the same slot. */
static void hpm_enet_phy_notifier_release(hpm_enet_phy_dev_t *phydev)
{
    hpm_enet_phy_notifier_t *n, *tmp;

    HPM_ENET_PHY_LOCK();

    n = phydev->event_notifier_list;
    while (n) {
        tmp = n->next;
        n->event_cb = NULL;
        n = tmp;
    }
    phydev->event_notifier_list = NULL;

    n = phydev->link_notifier_list;
    while (n) {
        tmp = n->next;
        n->link_cb = NULL;
        n = tmp;
    }
    phydev->link_notifier_list = NULL;

    HPM_ENET_PHY_UNLOCK();
}

/* Release notifier nodes, then zero the whole device (used=0).  Shared by
 * destroy() and the create() failure path so a released device never leaks
 * callback slots nor carries stale state into a reused slot. */
static void hpm_enet_phy_dev_clear(hpm_enet_phy_dev_t *phydev)
{
    hpm_enet_phy_notifier_release(phydev);
    HPM_ENET_PHY_LOCK();
    memset(phydev, 0, sizeof(*phydev));
    HPM_ENET_PHY_UNLOCK();
}

/* Locked MDIO read used by the bus scan.  The scan runs before the PHY
 * address is resolved, so hpm_enet_phy_reg_read() (which uses
 * phydev->bd_info.phy_addr) cannot be used here — lock manually per
 * transaction to keep the same granularity as reg_read(). */
static int phy_scan_read_locked(hpm_enet_phy_bd_info_t *bd_info, int addr,
                                uint16_t reg, uint16_t *val)
{
    int ret;

    HPM_ENET_PHY_LOCK();
    ret = bd_info->ops.read(bd_info, addr, reg, val);
    HPM_ENET_PHY_UNLOCK();
    return ret;
}

static int hpm_enet_phy_mdio_scan_phy(hpm_enet_phy_bd_info_t *bd_info, int *phy_addr)
{
    uint16_t id1, id2, id1r, id2r;
    uint32_t phy_id, phy_idr;
    int addr, ret;

    /*
     * Scan in descending order (31 → 0).  Some PHYs respond to address 0
     * regardless of their assigned address, causing bus contention when
     * multiple PHYs are present.  Probing higher addresses first allows
     * bus-level fixups in PRE_ID_PROBE (e.g. disabling the broadcast
     * response on non-zero PHYs) before address 0 is reached.
     */
    for (addr = 31 - bd_info->offset; addr >= 0; addr--) {
        ret = phy_scan_read_locked(bd_info, addr, HPM_ENET_GENPHY_PHYSID1, &id1);
        if (ret < 0)
            continue;
        ret = phy_scan_read_locked(bd_info, addr, HPM_ENET_GENPHY_PHYSID2, &id2);
        if (ret < 0)
            continue;

        phy_id = ((uint32_t)id1 << 16) | id2;
        if (phy_id == 0 || phy_id == 0xffffffff)
            continue;

        ret = phy_scan_read_locked(bd_info, addr, HPM_ENET_GENPHY_PHYSID1, &id1r);
        if (ret < 0)
            continue;
        ret = phy_scan_read_locked(bd_info, addr, HPM_ENET_GENPHY_PHYSID2, &id2r);
        if (ret < 0)
            continue;

        phy_idr = ((uint32_t)id1r << 16) | id2r;
        if (phy_id != phy_idr)
            continue;

        *phy_addr = addr;
        return 0;
    }

    return -1;
}
