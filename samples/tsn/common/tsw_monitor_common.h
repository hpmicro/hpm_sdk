/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef TSW_MONITOR_COMMON_H
#define TSW_MONITOR_COMMON_H

#include <stdint.h>
#include "hpm_tsw_drv.h"

/**
 * @brief Multi-port monitor snapshot
 *
 * port_mask uses the same bits as @ref tsw_dst_t:
 * bit0 CPU, bit1 Port1, bit2 Port2, bit3 Port3.
 * port[i] stores TSN port index i (TSW_TSNPORT_PORTx) when the matching bit is set.
 */
typedef struct {
    tsw_monitor_counters_t cpu;
    tsw_monitor_counters_t port[TSW_SOC_TSNPORT_NUM];
    uint8_t port_mask;
} tsw_monitor_snapshot_t;

/**
 * @brief Read monitor counters for ports selected by port_mask
 *
 * Does not enable or reset monitors.
 *
 * @param[in]  ptr       TSW base
 * @param[in]  port_mask Bit mask (@ref tsw_dst_t)
 * @param[out] snapshot  Result
 * @retval status_success
 * @retval status_invalid_argument
 */
hpm_stat_t tsw_monitor_snapshot(TSW_Type *ptr, uint8_t port_mask, tsw_monitor_snapshot_t *snapshot);

/**
 * @brief Compute after - before as 32-bit unsigned deltas
 *
 * Each field is (after - before) mod 2^32. If a real increment reaches or exceeds
 * 2^32 between snapshots, whole wraps are lost. Callers must keep each counter
 * increment below 2^32 between adjacent snapshots.
 *
 * @param[in]  before  Earlier snapshot (same port_mask as after)
 * @param[in]  after   Later snapshot
 * @param[out] delta   Interval increments
 */
void tsw_monitor_delta(const tsw_monitor_snapshot_t *before, const tsw_monitor_snapshot_t *after, tsw_monitor_snapshot_t *delta);

/**
 * @brief Print snapshot counters with printf
 *
 * @param[in] snapshot Snapshot or delta to print
 */
void tsw_monitor_print(const tsw_monitor_snapshot_t *snapshot);

#endif /* TSW_MONITOR_COMMON_H */
