/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef _QUEUE_RECEIVE_TASK_H_
#define _QUEUE_RECEIVE_TASK_H_

#include "includes.h"

#define QUEUE_RECEIVE_TASK_PRIO 4u
#define QUEUE_RECEIVE_STK_SIZE 4096u
extern OS_TCB QueueReceiveTaskTCB;
extern CPU_STK QUEUE_RECEIVE_TASK_STK[QUEUE_RECEIVE_STK_SIZE];

void queue_receive_task(void *p_arg);
#endif