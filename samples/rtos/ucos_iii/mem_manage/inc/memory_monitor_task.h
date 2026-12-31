/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef _MEMORY_MONITOR_TASK_H_
#define _MEMORY_MONITOR_TASK_H_

#include "includes.h"

#define MEMORY_MONITOR_TASK_PRIO		6
#define MEMORY_MONITOR_STK_SIZE		4096u
extern OS_TCB	MemoryMonitorTaskTCB;
extern CPU_STK	MEMORY_MONITOR_TASK_STK[MEMORY_MONITOR_STK_SIZE];


void memory_monitor_task(void *p_arg);
#endif
