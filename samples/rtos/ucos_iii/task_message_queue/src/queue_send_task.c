/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "queue_send_task.h"
#include "board.h"
#include "task.h"

OS_TCB QueueSendTaskTCB;
CPU_STK QUEUE_SEND_TASK_STK[QUEUE_SEND_STK_SIZE];

void queue_send_task(void *p_arg)
{
    OS_ERR err;
    uint8_t test[20];
    uint8_t times = 0;
    CPU_SR_ALLOC();
    uint8_t temp;
    (void)p_arg;
    while (1) {
        CPU_CRITICAL_ENTER();
        temp = QueueReceiveTaskTCB.MsgQ.NbrEntriesSize - QueueReceiveTaskTCB.MsgQ.NbrEntries;
        printf("que remain %d.\r\n", temp);
        CPU_CRITICAL_EXIT();
        sprintf((char *)test, "msg %d", times++);
        printf("task queue sender send que.\r\n");
        OSTaskQPost((OS_TCB *)&QueueReceiveTaskTCB,
            (void *)test,
            (OS_MSG_SIZE)20,
            (OS_OPT)OS_OPT_POST_FIFO,
            (OS_ERR *)&err);

        OSTimeDlyHMSM(0, 0, 1, 0, OS_OPT_TIME_HMSM_STRICT, &err);
    }
}