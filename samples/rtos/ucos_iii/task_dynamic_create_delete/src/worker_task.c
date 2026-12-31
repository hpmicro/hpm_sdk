/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "worker_task.h"

OS_TCB WorkerTaskTCB;
CPU_STK WORKER_TASK_STK[WORKER_STK_SIZE];

void worker_task(void *p_arg)
{
    unsigned int task_loop = 0;
    OS_ERR err;
    (void)p_arg;
    while (1) {
        task_loop++;
        printf("%s loop for %d times\n", __func__, task_loop);
        OSTimeDlyHMSM(0, 0, 1, 0, OS_OPT_TIME_HMSM_STRICT, &err);
    }
}