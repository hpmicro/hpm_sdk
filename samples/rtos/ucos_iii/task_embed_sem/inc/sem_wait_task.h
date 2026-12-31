/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef _SEM_WAIT_TASK_H_
#define _SEM_WAIT_TASK_H_

#include "includes.h"

#define SEM_WAIT_TASK_PRIO 4u
#define SEM_WAIT_STK_SIZE 4096u
extern OS_TCB SemWaitTaskTCB;
extern CPU_STK SEM_WAIT_TASK_STK[SEM_WAIT_STK_SIZE];

void sem_wait_task(void *p_arg);
#endif