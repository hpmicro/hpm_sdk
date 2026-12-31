/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef TSW_PHY_COMMON_H
#define TSW_PHY_COMMON_H

#include "hpm_enet_phy.h"

hpm_enet_phy_dev_t *tsw_phy_init(void);
hpm_enet_phy_dev_t *tsw_phy_init_port(uint8_t port);
bool tsw_phy_link_up(void);
bool tsw_phy_link_up_port(uint8_t port);
void tsw_phy_timer_isr(void);
void tsw_phy_poll(void);

#endif /* TSW_PHY_COMMON_H */
