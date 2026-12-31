/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "memory_monitor_task.h"
#include "memory_alloc_task.h"
#include "task.h"

OS_TCB MemoryMonitorTaskTCB;
CPU_STK MEMORY_MONITOR_TASK_STK[MEMORY_MONITOR_STK_SIZE];

void memory_monitor_task(void *p_arg)
{
    OS_ERR err;
    (void)p_arg;
    while (1) {
        printf("mem free block %d\r\n", my_mem.NbrFree);

        OSTimeDlyHMSM(0, 0, 0, 200, OS_OPT_TIME_HMSM_STRICT, &err);
    }
}