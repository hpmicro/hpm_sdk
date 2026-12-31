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
        printf("semaphore post: posting semaphore.\r\n");
        OSSemPost(&SYNC_SEM, OS_OPT_POST_1, &err);
        OSTimeDlyHMSM(0, 0, 0, 500, OS_OPT_TIME_HMSM_STRICT, &err);
    }
}