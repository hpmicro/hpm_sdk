/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "mutex_writer_1_task.h"
#include "mutex_writer_2_task.h"
#include "task.h"

OS_TCB MutexWriter1TaskTCB;
CPU_STK MUTEX_WRITER_1_TASK_STK[MUTEX_WRITER_1_STK_SIZE];

void mutex_writer_1_task(void *p_arg)
{
    OS_ERR err;
    (void)p_arg;

    OSTimeDlyHMSM(0, 0, 2, 0, OS_OPT_TIME_HMSM_STRICT, &err);

    printf("This thread will print 1 without mutex protection, and will print 2 within mutex protection.\n");

    while (1) {
        OSTimeDlyHMSM(0, 0, 0, 400, OS_OPT_TIME_HMSM_STRICT, &err);
        printf("\r\n11111111111111111111111111111\r\n");
        OSMutexPend(&Mutex_Sem, 0, OS_OPT_PEND_BLOCKING, 0, &err);
        printf("\r\n22222222222222222222222222222\r\n");
        OSMutexPost(&Mutex_Sem, OS_OPT_POST_NO_SCHED, &err);
        OSTimeDlyHMSM(0, 0, 0, 100, OS_OPT_TIME_HMSM_STRICT, &err);
    }
}