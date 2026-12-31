/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef WORKER_TASK_H_
#define WORKER_TASK_H_

#include "includes.h"

#define WORKER_TASK_PRIO 4u
#define WORKER_STK_SIZE 4096u
extern OS_TCB WorkerTaskTCB;
extern CPU_STK WORKER_TASK_STK[WORKER_STK_SIZE];

void worker_task(void *p_arg);

#endif