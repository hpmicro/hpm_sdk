/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef _CONTROL_TASK_H_
#define _CONTROL_TASK_H_

#include "includes.h"

#define CONTROL_TASK_PRIO 6
#define CONTROL_STK_SIZE 4096u
extern OS_TCB ControlTaskTCB;
extern CPU_STK CONTROL_TASK_STK[CONTROL_STK_SIZE];

void control_task(void *p_arg);
#endif