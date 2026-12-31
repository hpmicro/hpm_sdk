/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef SEM_POST_TASK_H_
#define SEM_POST_TASK_H_

#include "includes.h"

#define SEM_POST_TASK_PRIO 4u
#define SEM_POST_STK_SIZE 4096u
extern OS_TCB SemPostTaskTCB;
extern CPU_STK SEM_POST_TASK_STK[SEM_POST_STK_SIZE];

void sem_post_task(void *p_arg);

#endif