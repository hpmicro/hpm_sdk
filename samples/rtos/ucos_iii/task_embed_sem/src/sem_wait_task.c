/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "sem_wait_task.h"
#include "sem_post_task.h"
#include "task.h"

OS_TCB SemWaitTaskTCB;
CPU_STK SEM_WAIT_TASK_STK[SEM_WAIT_STK_SIZE];

void sem_wait_task(void *p_arg)
{
    OS_ERR err;
    (void)p_arg;
    while (1) {
        printf("task sem wait: waiting for task semaphore.\r\n");
        OSTaskSemPend(0, OS_OPT_PEND_BLOCKING, 0, &err);
        printf("task sem wait: task semaphore received.\r\n");

        OSTimeDlyHMSM(0, 0, 0, 800, OS_OPT_TIME_HMSM_STRICT, &err);
    }
}