/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef _PRINT_TASK_H_
#define _PRINT_TASK_H_

#include "includes.h"

#define PRINT_TASK_PRIO 4u
#define PRINT_STK_SIZE 4096u
extern OS_TCB PrintTaskTCB;
extern CPU_STK PRINT_TASK_STK[PRINT_STK_SIZE];

void print_task(void *p_arg);
#endif