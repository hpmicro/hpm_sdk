/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include "tsw_phy_common.h"
#include "board.h"
#include "hpm_tsw_drv.h"

#ifndef TSW_PHY_MAX_PORTS
#define TSW_PHY_MAX_PORTS (3U)
#endif

static hpm_enet_phy_dev_t *tsw_phys[TSW_PHY_MAX_PORTS];
static volatile bool tsw_phy_poll_pending;

static tsw_port_speed_t tsw_speed_map(hpm_enet_phy_speed_t speed)
{
    switch (speed) {
    case HPM_ENET_PHY_SPEED_10M:  return tsw_port_speed_10mbps;
    case HPM_ENET_PHY_SPEED_100M: return tsw_port_speed_100mbps;
    default:                      return tsw_port_speed_1000mbps;
    }
}

static const char *tsw_speed_str(hpm_enet_phy_speed_t speed)
{
    switch (speed) {
    case HPM_ENET_PHY_SPEED_10M:  return "10Mbps";
    case HPM_ENET_PHY_SPEED_100M: return "100Mbps";
    default:                      return "1000Mbps";
    }
}

static void tsw_phy_link_cb(hpm_enet_phy_dev_t *phydev, void *priv,
                            hpm_enet_phy_link_event_t event,
                            hpm_enet_phy_speed_t speed,
                            hpm_enet_phy_duplex_t duplex)
{
    uint8_t port = phydev->bd_info.port;

    (void)priv;

    if (event == HPM_ENET_PHY_LINK_DOWN) {
        printf("Link Status: Down (Port%u)\n", port + 1U);
        return;
    }
    if (duplex != HPM_ENET_PHY_DUPLEX_FULL) {
        printf("Error: PHY is in half duplex now, but TSW MAC supports only full duplex mode!\n");
        return;
    }

    tsw_set_port_speed(BOARD_TSW, port, tsw_speed_map(speed));
    printf("Link Status: Up (Port%u)\n", port + 1U);
    printf("Link Speed:  %s\n", tsw_speed_str(speed));
    printf("Link Duplex: Full duplex\n");
}

hpm_enet_phy_dev_t *tsw_phy_init_port(uint8_t port)
{
    hpm_enet_phy_bd_info_t bd_info;
    hpm_enet_phy_dev_t *phy;

    if (port >= TSW_PHY_MAX_PORTS) {
        return NULL;
    }
    if (board_tsw_phy_get_bd_info_by_idx(port, &bd_info) != status_success) {
        return NULL;
    }
    phy = hpm_enet_phy_create(&bd_info);
    if (phy == NULL) {
        return NULL;
    }
    hpm_enet_phy_register_adjust_link(phy, tsw_phy_link_cb, NULL);
    if (hpm_enet_phy_poll_start(phy) != 0) {
        hpm_enet_phy_destroy(phy);
        return NULL;
    }
    tsw_phys[port] = phy;
    return phy;
}

hpm_enet_phy_dev_t *tsw_phy_init(void)
{
    return tsw_phy_init_port(BOARD_TSW_PORT);
}

void tsw_phy_timer_isr(void)
{
    tsw_phy_poll_pending = true;
}

void tsw_phy_poll(void)
{
    if (tsw_phy_poll_pending) {
        tsw_phy_poll_pending = false;
        hpm_enet_phy_dev_poll_per_sec();
    }
}

bool tsw_phy_link_up_port(uint8_t port)
{
    bool link = false;
    hpm_enet_phy_autoneg_t autoneg;
    uint32_t advertising;
    hpm_enet_phy_speed_t speed;
    hpm_enet_phy_duplex_t duplex;

    if ((port < TSW_PHY_MAX_PORTS) && (tsw_phys[port] != NULL)) {
        hpm_enet_phy_get(tsw_phys[port], &link, &autoneg, &advertising, &speed, &duplex);
    }
    return link;
}

bool tsw_phy_link_up(void)
{
    return tsw_phy_link_up_port(BOARD_TSW_PORT);
}
