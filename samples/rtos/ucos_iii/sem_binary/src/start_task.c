/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "start_task.h"
#include "shared_data_1_task.h"
#include "stdint.h"

OS_TCB StartTaskTCB;
CPU_STK START_TASK_STK[START_STK_SIZE];
int8_t share_data[20];

OS_SEM sem_share_data;
void start_task(void *p_arg)
{
    OS_ERR err;
    CPU_SR_ALLOC();
    (void)p_arg;

    CPU_Init();

#if OS_CFG_STAT_TASK_EN > 0u
    OSStatTaskCPUUsageInit(&err);
#endif

#ifdef CPU_CFG_INT_DIS_MEAS_EN
    CPU_IntDisMeasMaxCurReset();
#endif

#if OS_CFG_SCHED_ROUND_ROBIN_EN
    OSSchedRoundRobinCfg(DEF_ENABLED, 1, &err);
#endif

    CPU_CRITICAL_ENTER();
    OSSemCreate((OS_SEM *)&sem_share_data,
        (CPU_CHAR *)"sem_share_data",
        (OS_SEM_CTR)1,
        (OS_ERR *)&err);

    OSTaskCreate((OS_TCB *)&SharedData1TaskTCB,
        (CPU_CHAR *)"shared data 1",
        (OS_TASK_PTR)shared_data_1_task,
        (void *)0,
        (OS_PRIO)SHARED_DATA_1_TASK_PRIO,
        (CPU_STK *)&SHARED_DATA_1_TASK_STK[0],
        (CPU_STK_SIZE)SHARED_DATA_1_STK_SIZE / 10,
        (CPU_STK_SIZE)SHARED_DATA_1_STK_SIZE,
        (OS_MSG_QTY)0,
        (OS_TICK)0,
        (void *)0,
        (OS_OPT)OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR,
        (OS_ERR *)&err);

    OSTaskCreate((OS_TCB *)&SharedData2TaskTCB,
        (CPU_CHAR *)"shared data 2",
        (OS_TASK_PTR)shared_data_2_task,
        (void *)0,
        (OS_PRIO)SHARED_DATA_2_TASK_PRIO,
        (CPU_STK *)&SHARED_DATA_2_TASK_STK[0],
        (CPU_STK_SIZE)SHARED_DATA_2_STK_SIZE / 10,
        (CPU_STK_SIZE)SHARED_DATA_2_STK_SIZE,
        (OS_MSG_QTY)0,
        (OS_TICK)0,
        (void *)0,
        (OS_OPT)OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR,
        (OS_ERR *)&err);

    OSTaskSuspend((OS_TCB *)&StartTaskTCB, &err);
    CPU_CRITICAL_EXIT();
}