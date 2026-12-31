/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef STMID_FRER_CB_PORTS_H
#define STMID_FRER_CB_PORTS_H

#include <stdint.h>
#include "hpm_tsw_drv.h"

#ifndef APP_TSW_PORT_MASK
#error APP_TSW_PORT_MASK is required (set by CMake from APP_USE_TSW_PORT1/2/3)
#endif

#if ((APP_TSW_PORT_MASK) & ~(BOARD_TSW_PORT_CAP_MASK)) != 0
#error APP_TSW_PORT_MASK selects TSW ports this board does not have
#endif

#define APP_TSW_PORT_ENABLED(port) (((uint32_t)(APP_TSW_PORT_MASK) & (1u << (uint32_t)(port))) != 0u)

#define APP_TSN_CB_SEL_P1 (((APP_TSW_PORT_MASK) & 1) != 0)
#define APP_TSN_CB_SEL_P2 (((APP_TSW_PORT_MASK) & 2) != 0)
#define APP_TSN_CB_SEL_P3 (((APP_TSW_PORT_MASK) & 4) != 0)
#define APP_TSN_CB_PORT_COUNT ((APP_TSN_CB_SEL_P1 ? 1 : 0) + (APP_TSN_CB_SEL_P2 ? 1 : 0) + (APP_TSN_CB_SEL_P3 ? 1 : 0))

#if (APP_TSN_CB_PORT_COUNT < 2) || (APP_TSN_CB_PORT_COUNT > 3)
#error tsn_stmid_frer requires two or three APP_USE_TSW_PORT1/2/3
#endif

#define APP_TSN_CB_DST_BIT(port) (1u << ((uint32_t)(port) + 1u))
#define APP_TSN_CB_DST_PORTS ((APP_TSN_CB_SEL_P1 ? APP_TSN_CB_DST_BIT(TSW_TSNPORT_PORT1) : 0u) | (APP_TSN_CB_SEL_P2 ? APP_TSN_CB_DST_BIT(TSW_TSNPORT_PORT2) : 0u) | (APP_TSN_CB_SEL_P3 ? APP_TSN_CB_DST_BIT(TSW_TSNPORT_PORT3) : 0u))
#define APP_TSN_CB_PATHS (APP_TSN_CB_PORT_COUNT)

#if APP_TSN_CB_PORT_COUNT == 3
#define APP_TSN_CB_PORT1 TSW_TSNPORT_PORT1
#define APP_TSN_CB_PORT2 TSW_TSNPORT_PORT2
#define APP_TSN_CB_PORT3 TSW_TSNPORT_PORT3
#elif APP_TSN_CB_SEL_P1
#define APP_TSN_CB_PORT1 TSW_TSNPORT_PORT1
#if APP_TSN_CB_SEL_P2
#define APP_TSN_CB_PORT2 TSW_TSNPORT_PORT2
#else
#define APP_TSN_CB_PORT2 TSW_TSNPORT_PORT3
#endif
#else
#define APP_TSN_CB_PORT1 TSW_TSNPORT_PORT2
#define APP_TSN_CB_PORT2 TSW_TSNPORT_PORT3
#endif

#ifdef TSW_SOC_SYS_CLK_NAME
#define APP_TSN_CB_SYS_CLK_NAME TSW_SOC_SYS_CLK_NAME
#else
#error Please define APP_TSN_CB_SYS_CLK_NAME!
#endif

#ifndef APP_TSN_CB_DEST_MAC
#define APP_TSN_CB_DEST_MAC (0x381428149078ULL)
#endif

#define APP_TSN_CB_DEST_MAC_B(n) ((uint8_t)(((APP_TSN_CB_DEST_MAC) >> (8u * (5u - (uint32_t)(n)))) & 0xffu))

#ifndef APP_TSN_CB_ACT_MAC
#define APP_TSN_CB_ACT_MAC (0x381428149079ULL)
#endif

#define APP_TSN_CB_ACT_MAC_B(n) ((uint8_t)(((APP_TSN_CB_ACT_MAC) >> (8u * (5u - (uint32_t)(n)))) & 0xffu))

/* ACTCTL: -DAPP_TSN_CB_ACTCTL=0|1|3. 0 keeps the frame. 1 removes a tag. 3 inserts or replaces a tag. */
#ifndef APP_TSN_CB_ACTCTL
#define APP_TSN_CB_ACTCTL 0
#endif

#if (APP_TSN_CB_ACTCTL != 0) && (APP_TSN_CB_ACTCTL != 1) && (APP_TSN_CB_ACTCTL != 3)
#error APP_TSN_CB_ACTCTL must be 0, 1, or 3
#endif

#ifndef APP_TSN_CB_ACT_VID
#define APP_TSN_CB_ACT_VID 2
#endif

#if (APP_TSN_CB_ACTCTL == 3) && ((APP_TSN_CB_ACT_VID == 0) || (APP_TSN_CB_ACT_VID >= 4095))
#error APP_TSN_CB_ACT_VID must be 1..4094 when ACTCTL is 3
#endif

#ifndef APP_TSN_CB_ACT_PCP
#define APP_TSN_CB_ACT_PCP 0
#endif

#if APP_TSN_CB_ACT_PCP > 7
#error APP_TSN_CB_ACT_PCP must be 0..7
#endif

#define APP_TSN_CB_ACT_TCI_HI(vid) ((uint8_t)((((APP_TSN_CB_ACT_PCP) & 7u) << 5) | ((((uint32_t)(vid)) >> 8) & 0x0fu)))
#define APP_TSN_CB_ACT_TCI_LO(vid) ((uint8_t)((uint32_t)(vid) & 0xffu))
#define APP_TSN_CB_ACT_APCP ((uint8_t)(((APP_TSN_CB_ACT_PCP) & 7u) << 1))

#if (APP_TSN_CB_ACTCTL == 0) && defined(APP_TSN_CB_VLAN_SRC_VID)
#if defined(APP_TSN_CB_TALKER_CAM_VID) || defined(APP_TSN_CB_LISTENER_CAM_VID)
#error do not define CAM VID when ACTCTL is 0 and SRC_VID is set; the lookup VID is SRC_VID
#endif

#define APP_TSN_CB_TALKER_CAM_VID APP_TSN_CB_VLAN_SRC_VID
#define APP_TSN_CB_LISTENER_CAM_VID APP_TSN_CB_TALKER_CAM_VID
#elif (APP_TSN_CB_ACTCTL == 0) || (APP_TSN_CB_ACTCTL == 1)
#ifndef APP_TSN_CB_TALKER_CAM_VID
#define APP_TSN_CB_TALKER_CAM_VID 1
#endif
#ifndef APP_TSN_CB_LISTENER_CAM_VID
#define APP_TSN_CB_LISTENER_CAM_VID 1
#endif
#if (APP_TSN_CB_TALKER_CAM_VID == 0) || (APP_TSN_CB_TALKER_CAM_VID >= 4095)
#error APP_TSN_CB_TALKER_CAM_VID must be 1..4094
#endif
#if (APP_TSN_CB_LISTENER_CAM_VID == 0) || (APP_TSN_CB_LISTENER_CAM_VID >= 4095)
#error APP_TSN_CB_LISTENER_CAM_VID must be 1..4094
#endif
#endif

#if APP_TSN_CB_ACTCTL == 3
#if defined(APP_TSN_CB_TALKER_CAM_VID) || defined(APP_TSN_CB_LISTENER_CAM_VID)
#error do not define CAM VID when ACTCTL is 3; LISTENER_CAM_VID follows the talker ACT_VID
#endif
#define APP_TSN_CB_TALKER_CAM_VID APP_TSN_CB_ACT_VID
#define APP_TSN_CB_LISTENER_CAM_VID APP_TSN_CB_TALKER_CAM_VID
#endif

#if (APP_TSN_CB_ACTCTL == 3) || ((APP_TSN_CB_ACTCTL == 0) && defined(APP_TSN_CB_VLAN_SRC_VID))
#ifndef APP_TSN_CB_PORT_PVID
#define APP_TSN_CB_PORT_PVID 1
#endif
#endif

#ifdef APP_TSN_CB_PORT_PVID
#if (APP_TSN_CB_PORT_PVID == 0) || (APP_TSN_CB_PORT_PVID >= 4095)
#error APP_TSN_CB_PORT_PVID must be 1..4094
#endif

#if ((APP_TSN_CB_ACTCTL == 1) || ((APP_TSN_CB_ACTCTL == 0) && !defined(APP_TSN_CB_VLAN_SRC_VID))) && ((APP_TSN_CB_PORT_PVID != APP_TSN_CB_TALKER_CAM_VID) || (APP_TSN_CB_PORT_PVID != APP_TSN_CB_LISTENER_CAM_VID))
#error APP_TSN_CB_PORT_PVID must match CAM VID when ACTCTL is 1 or ACTCTL is 0 without SRC_VID
#endif

#if (APP_TSN_CB_ACTCTL == 3) && (APP_TSN_CB_PORT_PVID == APP_TSN_CB_ACT_VID)
#error APP_TSN_CB_PORT_PVID must differ from ACT_VID when ACTCTL is 3
#endif
#endif

#ifdef APP_TSN_CB_VLAN_SRC_VID
#if (APP_TSN_CB_VLAN_SRC_VID == 0) || (APP_TSN_CB_VLAN_SRC_VID >= 4095)
#error APP_TSN_CB_VLAN_SRC_VID must be 1..4094
#endif

#if (APP_TSN_CB_ACTCTL == 0) && (APP_TSN_CB_VLAN_SRC_VID == APP_TSN_CB_PORT_PVID)
#error APP_TSN_CB_VLAN_SRC_VID must differ from the port PVID when ACTCTL is 0
#endif

#if (APP_TSN_CB_ACTCTL == 3) && (APP_TSN_CB_VLAN_SRC_VID != APP_TSN_CB_ACT_VID)
#error APP_TSN_CB_VLAN_SRC_VID must match ACT_VID when ACTCTL is 3
#endif
#endif

void app_tsn_cb_apply_actctl(tsw_cb_stmid_entry_t *entry, bool talker);
void app_tsn_cb_set_stmid_entry(tsw_cb_stmid_entry_t *entry, uint8_t *dest_mac, bool talker);
void app_tsn_cb_set_lookup(TSW_Type *ptr, uint8_t dest_port, uint8_t talker);

#endif /* STMID_FRER_CB_PORTS_H */
