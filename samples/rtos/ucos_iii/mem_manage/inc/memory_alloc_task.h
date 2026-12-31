/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef MEMORY_ALLOC_TASK_H_
#define MEMORY_ALLOC_TASK_H_


#include "includes.h"

#define MEMORY_ALLOC_TASK_PRIO		4u
#define MEMORY_ALLOC_STK_SIZE 4096u
extern OS_TCB MemoryAllocTaskTCB;
extern CPU_STK MEMORY_ALLOC_TASK_STK[MEMORY_ALLOC_STK_SIZE];

void memory_alloc_task(void *p_arg);

#endif
