/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef _SHARED_DATA_2_TASK_H_
#define _SHARED_DATA_2_TASK_H_

#include "includes.h"

#define SHARED_DATA_2_TASK_PRIO 4u
#define SHARED_DATA_2_STK_SIZE 4096u
extern OS_TCB SharedData2TaskTCB;
extern CPU_STK SHARED_DATA_2_TASK_STK[SHARED_DATA_2_STK_SIZE];

void shared_data_2_task(void *p_arg);
#endif