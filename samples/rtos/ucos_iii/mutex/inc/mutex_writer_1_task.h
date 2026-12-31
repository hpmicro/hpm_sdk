/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef _MUTEX_WRITER_1_TASK_H_
#define _MUTEX_WRITER_1_TASK_H_

#include "includes.h"

#define MUTEX_WRITER_1_TASK_PRIO 4u
#define MUTEX_WRITER_1_STK_SIZE 4096u
extern OS_TCB MutexWriter1TaskTCB;
extern CPU_STK MUTEX_WRITER_1_TASK_STK[MUTEX_WRITER_1_STK_SIZE];

void mutex_writer_1_task(void *p_arg);
#endif