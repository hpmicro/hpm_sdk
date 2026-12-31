/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef MUTEX_WRITER_2_TASK_H_
#define MUTEX_WRITER_2_TASK_H_

#include "includes.h"

#define MUTEX_WRITER_2_TASK_PRIO 4u
#define MUTEX_WRITER_2_STK_SIZE 4096u
extern OS_TCB MutexWriter2TaskTCB;
extern CPU_STK MUTEX_WRITER_2_TASK_STK[MUTEX_WRITER_2_STK_SIZE];

void mutex_writer_2_task(void *p_arg);

#endif