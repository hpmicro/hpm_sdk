/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "start_task.h"
#include "worker_task.h"

OS_TCB StartTaskTCB;
CPU_STK START_TASK_STK[START_STK_SIZE];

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

    OSTaskCreate((OS_TCB *)&WorkerTaskTCB,
        (CPU_CHAR *)"worker task",
        (OS_TASK_PTR)worker_task,
        (void *)0,
        (OS_PRIO)WORKER_TASK_PRIO,
        (CPU_STK *)&WORKER_TASK_STK[0],
        (CPU_STK_SIZE)WORKER_STK_SIZE / 10,
        (CPU_STK_SIZE)WORKER_STK_SIZE,
        (OS_MSG_QTY)0,
        (OS_TICK)0,
        (void *)0,
        (OS_OPT)OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR,
        (OS_ERR *)&err);

    OSTaskCreate((OS_TCB *)&ControlTaskTCB,
        (CPU_CHAR *)"control task",
        (OS_TASK_PTR)control_task,
        (void *)0,
        (OS_PRIO)CONTROL_TASK_PRIO,
        (CPU_STK *)&CONTROL_TASK_STK[0],
        (CPU_STK_SIZE)CONTROL_STK_SIZE / 10,
        (CPU_STK_SIZE)CONTROL_STK_SIZE,
        (OS_MSG_QTY)0,
        (OS_TICK)0,
        (void *)0,
        (OS_OPT)OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR,
        (OS_ERR *)&err);

    OSTaskSuspend((OS_TCB *)&StartTaskTCB, &err);
    CPU_CRITICAL_EXIT();
}