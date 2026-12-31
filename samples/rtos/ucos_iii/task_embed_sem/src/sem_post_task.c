/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "sem_post_task.h"
#include "board.h"
#include "task.h"

OS_TCB SemPostTaskTCB;
CPU_STK SEM_POST_TASK_STK[SEM_POST_STK_SIZE];

void sem_post_task(void *p_arg)
{
    OS_ERR err;
    (void)p_arg;
    while (1) {
        OSTimeDlyHMSM(0, 0, 1, 0, OS_OPT_TIME_HMSM_STRICT, &err);
        printf("task sem post: posting task semaphore.\r\n");
        OSTaskSemPost(&SemWaitTaskTCB, OS_OPT_POST_NONE, &err);
    }
}