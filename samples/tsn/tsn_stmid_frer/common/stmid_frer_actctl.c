/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include "board.h"
#include "hpm_swap.h"
#include "stmid_frer_cb_ports.h"

void app_tsn_cb_apply_actctl(tsw_cb_stmid_entry_t *entry, bool talker)
{
    uint8_t rewritten[6] = { APP_TSN_CB_ACT_MAC_B(0), APP_TSN_CB_ACT_MAC_B(1), APP_TSN_CB_ACT_MAC_B(2), APP_TSN_CB_ACT_MAC_B(3), APP_TSN_CB_ACT_MAC_B(4), APP_TSN_CB_ACT_MAC_B(5) };
    uint8_t original[6] = { APP_TSN_CB_DEST_MAC_B(0), APP_TSN_CB_DEST_MAC_B(1), APP_TSN_CB_DEST_MAC_B(2), APP_TSN_CB_DEST_MAC_B(3), APP_TSN_CB_DEST_MAC_B(4), APP_TSN_CB_DEST_MAC_B(5) };
    uint8_t *act_mac;

    entry->actctl = APP_TSN_CB_ACTCTL;
    if (entry->actctl != tsw_stmid_actctl_disabled) {
        /* Listener restores the destination MAC the talker wrote. */
        act_mac = (talker == false) ? original : rewritten;
        entry->active_mac.mach = MAC_HI(act_mac);
        entry->active_mac.macl = MAC_LO(act_mac);
        if (entry->actctl == tsw_stmid_actctl_use_amac_with_replaced_or_inserted_vlan_tag) {
            entry->active_mac.pcp = APP_TSN_CB_ACT_APCP;
            entry->active_mac.vid = APP_TSN_CB_ACT_VID;
        }
    }
}

void app_tsn_cb_set_stmid_entry(tsw_cb_stmid_entry_t *entry, uint8_t *dest_mac, bool talker)
{
    uint8_t rewritten[6] = { APP_TSN_CB_ACT_MAC_B(0), APP_TSN_CB_ACT_MAC_B(1), APP_TSN_CB_ACT_MAC_B(2), APP_TSN_CB_ACT_MAC_B(3), APP_TSN_CB_ACT_MAC_B(4), APP_TSN_CB_ACT_MAC_B(5) };
    uint8_t *match_mac;

    entry->idx = 0;
    entry->sid = 1;
    /* This sample generates the sequence on the talker. */
    entry->seqgen = talker;
    entry->smac = tsw_stmid_control_lookup_by_dest_mac;
    if (talker != false) {
#ifdef APP_TSN_CB_VLAN_SRC_VID
        entry->mode = tsw_stmid_lookup_mode_tagged;
        entry->lookup_mac.vid = APP_TSN_CB_VLAN_SRC_VID;
#else
        entry->mode = tsw_stmid_lookup_mode_all;
        entry->lookup_mac.vid = 0;
#endif
    } else {
#if APP_TSN_CB_ACTCTL == 3
        /* The frame carries the VID the talker put on the wire. */
        entry->mode = tsw_stmid_lookup_mode_tagged;
        entry->lookup_mac.vid = APP_TSN_CB_LISTENER_CAM_VID;
#elif (APP_TSN_CB_ACTCTL == 0) && defined(APP_TSN_CB_VLAN_SRC_VID)
        /* ACTCTL 0 leaves the original tag. Tagged frames still compare this VID. */
        entry->mode = tsw_stmid_lookup_mode_all;
        entry->lookup_mac.vid = APP_TSN_CB_VLAN_SRC_VID;
#else
        entry->mode = tsw_stmid_lookup_mode_all;
        entry->lookup_mac.vid = 0;
#endif
    }
    entry->enable = true;
    /* Listener matches the MAC on the wire. Talker matches the MAC it sends. */
    match_mac = ((talker == false) && (APP_TSN_CB_ACTCTL != 0)) ? rewritten : dest_mac;
    entry->lookup_mac.mach = MAC_HI(match_mac);
    entry->lookup_mac.macl = MAC_LO(match_mac);
    app_tsn_cb_apply_actctl(entry, talker);
}

#if (APP_TSN_CB_ACTCTL == 1) || ((APP_TSN_CB_ACTCTL == 0) && !defined(APP_TSN_CB_VLAN_SRC_VID))
static void app_tsn_cb_set_access(TSW_Type *ptr, uint16_t pvid, uint8_t talker)
{
    bool cpu_access;

#ifdef APP_TSN_CB_VLAN_SRC_VID
    cpu_access = (talker == 0U);
#else
    (void)talker;
    cpu_access = true;
#endif

#if APP_TSN_CB_SEL_P1
    tsw_set_port_pvid(ptr, TSW_TSNPORT_PORT1, pvid);
    tsw_set_port_access(ptr, TSW_TSNPORT_PORT1);
#endif

#if APP_TSN_CB_SEL_P2
    tsw_set_port_pvid(ptr, TSW_TSNPORT_PORT2, pvid);
    tsw_set_port_access(ptr, TSW_TSNPORT_PORT2);
#endif

#if APP_TSN_CB_SEL_P3
    tsw_set_port_pvid(ptr, TSW_TSNPORT_PORT3, pvid);
    tsw_set_port_access(ptr, TSW_TSNPORT_PORT3);
#endif

    tsw_set_cpu_port_pvid(ptr, pvid);
    if (cpu_access) {
        tsw_set_cpu_port_access(ptr);
    } else {
        tsw_set_cpu_port_trunk(ptr);
    }
}
#endif

#if ((APP_TSN_CB_ACTCTL == 0) && defined(APP_TSN_CB_VLAN_SRC_VID)) || (APP_TSN_CB_ACTCTL == 3)
static void app_tsn_cb_set_trunk(TSW_Type *ptr, uint16_t pvid)
{
#if APP_TSN_CB_SEL_P1
    tsw_set_port_pvid(ptr, TSW_TSNPORT_PORT1, pvid);
    tsw_set_port_trunk(ptr, TSW_TSNPORT_PORT1);
#endif

#if APP_TSN_CB_SEL_P2
    tsw_set_port_pvid(ptr, TSW_TSNPORT_PORT2, pvid);
    tsw_set_port_trunk(ptr, TSW_TSNPORT_PORT2);
#endif

#if APP_TSN_CB_SEL_P3
    tsw_set_port_pvid(ptr, TSW_TSNPORT_PORT3, pvid);
    tsw_set_port_trunk(ptr, TSW_TSNPORT_PORT3);
#endif

    tsw_set_cpu_port_pvid(ptr, pvid);
    tsw_set_cpu_port_trunk(ptr);
}
#endif

void app_tsn_cb_set_lookup(TSW_Type *ptr, uint8_t dest_port, uint8_t talker)
{
    uint64_t dest_mac;
    uint16_t vid;
    uint16_t pvid;

    dest_mac = (APP_TSN_CB_ACTCTL != 0) ? APP_TSN_CB_ACT_MAC : APP_TSN_CB_DEST_MAC;
#if (APP_TSN_CB_ACTCTL == 0) && defined(APP_TSN_CB_VLAN_SRC_VID)
    vid = APP_TSN_CB_VLAN_SRC_VID;
#else
    vid = (talker != 0U) ? APP_TSN_CB_TALKER_CAM_VID : APP_TSN_CB_LISTENER_CAM_VID;
#endif
#if defined(APP_TSN_CB_PORT_PVID)
    pvid = APP_TSN_CB_PORT_PVID;
#else
    pvid = vid;
#endif
    tsw_set_lookup_table_with_vid(ptr, 0, dest_port, dest_mac, vid);
    tsw_set_cam_vlan_port_entry(ptr, vid, APP_TSN_CB_DST_PORTS | tsw_dst_port_cpu);
#if ((APP_TSN_CB_ACTCTL == 0) && defined(APP_TSN_CB_VLAN_SRC_VID)) || (APP_TSN_CB_ACTCTL == 3)
    app_tsn_cb_set_trunk(ptr, pvid);
#elif (APP_TSN_CB_ACTCTL == 0) || (APP_TSN_CB_ACTCTL == 1)
    app_tsn_cb_set_access(ptr, pvid, talker);
#endif
}
