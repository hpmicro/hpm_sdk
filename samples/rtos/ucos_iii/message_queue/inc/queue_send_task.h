/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef QUEUE_SEND_TASK_H_
#define QUEUE_SEND_TASK_H_

#include "includes.h"

#define QUEUE_SEND_TASK_PRIO 4u
#define QUEUE_SEND_STK_SIZE 4096u
extern OS_TCB QueueSendTaskTCB;
extern CPU_STK QUEUE_SEND_TASK_STK[QUEUE_SEND_STK_SIZE];

void queue_send_task(void *p_arg);

#endif