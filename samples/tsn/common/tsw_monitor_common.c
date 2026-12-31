/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include <stdio.h>
#include <string.h>
#include "tsw_monitor_common.h"

static void tsw_monitor_counters_sub(const tsw_monitor_counters_t *before, const tsw_monitor_counters_t *after, tsw_monitor_counters_t *delta)
{
    delta->tx_fgood = after->tx_fgood - before->tx_fgood;
    delta->tx_ferror = after->tx_ferror - before->tx_ferror;
    delta->tx_drop_ovfl = after->tx_drop_ovfl - before->tx_drop_ovfl;
    delta->rx_fgood = after->rx_fgood - before->rx_fgood;
    delta->rx_ferror = after->rx_ferror - before->rx_ferror;
    delta->rx_known = after->rx_known - before->rx_known;
    delta->rx_unknown = after->rx_unknown - before->rx_unknown;
    delta->rx_uc = after->rx_uc - before->rx_uc;
    delta->rx_intern = after->rx_intern - before->rx_intern;
    delta->rx_bc = after->rx_bc - before->rx_bc;
    delta->rx_multi = after->rx_multi - before->rx_multi;
    delta->rx_vlan = after->rx_vlan - before->rx_vlan;
    delta->rx_drop_ovfl = after->rx_drop_ovfl - before->rx_drop_ovfl;
    delta->rx_drop_lu = after->rx_drop_lu - before->rx_drop_lu;
    delta->rx_drop_err = after->rx_drop_err - before->rx_drop_err;
    delta->rx_drop_vlan = after->rx_drop_vlan - before->rx_drop_vlan;
    delta->rx_fpe_fgood = after->rx_fpe_fgood - before->rx_fpe_fgood;
}

static void tsw_monitor_print_counters(const char *name, const tsw_monitor_counters_t *c)
{
    printf("%s TX: good %u err %u drop_ovfl %u\n",
           name, c->tx_fgood, c->tx_ferror, c->tx_drop_ovfl);
    printf("%s RX: good %u err %u known %u unknown %u uc %u intern %u bc %u multi %u vlan %u fpe %u\n",
           name, c->rx_fgood, c->rx_ferror, c->rx_known, c->rx_unknown, c->rx_uc, c->rx_intern,
           c->rx_bc, c->rx_multi, c->rx_vlan, c->rx_fpe_fgood);
    printf("%s RX drop: ovfl %u lu %u err %u vlan %u\n",
           name, c->rx_drop_ovfl, c->rx_drop_lu, c->rx_drop_err, c->rx_drop_vlan);
}

hpm_stat_t tsw_monitor_snapshot(TSW_Type *ptr, uint8_t port_mask, tsw_monitor_snapshot_t *snapshot)
{
    uint8_t i;

    if ((ptr == NULL) || (snapshot == NULL)) {
        return status_invalid_argument;
    }
    memset(snapshot, 0, sizeof(*snapshot));
    snapshot->port_mask = port_mask;
    if ((port_mask & (uint8_t)tsw_dst_port_cpu) != 0U) {
        tsw_get_cpu_port_monitor_counters(ptr, &snapshot->cpu);
    }
    for (i = 0; i < TSW_SOC_TSNPORT_NUM; i++) {
        if ((port_mask & (uint8_t)(tsw_dst_port_1 << i)) != 0U) {
            if (tsw_get_port_monitor_counters(ptr, i, &snapshot->port[i]) != status_success) {
                return status_invalid_argument;
            }
        }
    }
    return status_success;
}

void tsw_monitor_delta(const tsw_monitor_snapshot_t *before, const tsw_monitor_snapshot_t *after, tsw_monitor_snapshot_t *delta)
{
    uint8_t i;

    if ((before == NULL) || (after == NULL) || (delta == NULL)) {
        return;
    }
    memset(delta, 0, sizeof(*delta));
    delta->port_mask = after->port_mask;
    if ((delta->port_mask & (uint8_t)tsw_dst_port_cpu) != 0U) {
        tsw_monitor_counters_sub(&before->cpu, &after->cpu, &delta->cpu);
    }
    for (i = 0; i < TSW_SOC_TSNPORT_NUM; i++) {
        if ((delta->port_mask & (uint8_t)(tsw_dst_port_1 << i)) != 0U) {
            tsw_monitor_counters_sub(&before->port[i], &after->port[i], &delta->port[i]);
        }
    }
}

void tsw_monitor_print(const tsw_monitor_snapshot_t *snapshot)
{
    uint8_t i;
    char name[8];

    if (snapshot == NULL) {
        return;
    }
    if ((snapshot->port_mask & (uint8_t)tsw_dst_port_cpu) != 0U) {
        tsw_monitor_print_counters("CPU", &snapshot->cpu);
    }
    for (i = 0; i < TSW_SOC_TSNPORT_NUM; i++) {
        if ((snapshot->port_mask & (uint8_t)(tsw_dst_port_1 << i)) != 0U) {
            snprintf(name, sizeof(name), "P%u", (unsigned int)(i + 1U));
            tsw_monitor_print_counters(name, &snapshot->port[i]);
        }
    }
}
