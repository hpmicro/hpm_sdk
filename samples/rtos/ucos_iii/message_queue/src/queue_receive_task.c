/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "queue_receive_task.h"
#include "queue_send_task.h"
#include "task.h"

OS_TCB QueueReceiveTaskTCB;
CPU_STK QUEUE_RECEIVE_TASK_STK[QUEUE_RECEIVE_STK_SIZE];

void queue_receive_task(void *p_arg)
{
    OS_ERR err;
    OS_MSG_SIZE size;
    char *p;
    (void)p_arg;
    while (1) {
        p = OSQPend((OS_Q *)&isr_que,
            (OS_TICK)0,
            (OS_OPT)OS_OPT_PEND_BLOCKING,
            (OS_MSG_SIZE *)&size,
            (CPU_TS *)0,
            (OS_ERR *)&err);

        printf("queue receiver get que.\r\n");
        printf("que: %s.\r\n", p);

        OSTimeDlyHMSM(0, 0, 0, 800, OS_OPT_TIME_HMSM_STRICT, &err);
    }
}