/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef SHARED_DATA_1_TASK_H_
#define SHARED_DATA_1_TASK_H_

#include "includes.h"

#define SHARED_DATA_1_TASK_PRIO 4u
#define SHARED_DATA_1_STK_SIZE 4096u
extern OS_TCB SharedData1TaskTCB;
extern CPU_STK SHARED_DATA_1_TASK_STK[SHARED_DATA_1_STK_SIZE];

void shared_data_1_task(void *p_arg);

#endif