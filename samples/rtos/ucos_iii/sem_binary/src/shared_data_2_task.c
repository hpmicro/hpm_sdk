/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "shared_data_2_task.h"
#include "shared_data_1_task.h"
#include "task.h"

OS_TCB SharedData2TaskTCB;
CPU_STK SHARED_DATA_2_TASK_STK[SHARED_DATA_2_STK_SIZE];

void shared_data_2_task(void *p_arg)
{
    OS_ERR err;
    (void)p_arg;
    while (1) {
        OSSemPend(&sem_share_data, 0, OS_OPT_PEND_BLOCKING, 0, &err);
        printf("shared data 2 use share_data, prio : %d\r\n", SHARED_DATA_2_TASK_PRIO);

        sprintf((char *)share_data, "task 2 data\r\n");
        OSTimeDlyHMSM(0, 0, 0, 500, OS_OPT_TIME_HMSM_STRICT, &err);

        printf("shared data 2 : %s", share_data);
        OSSemPost(&sem_share_data, OS_OPT_POST_1, &err);
        OSTimeDlyHMSM(0, 0, 0, 500, OS_OPT_TIME_HMSM_STRICT, &err);
    }
}