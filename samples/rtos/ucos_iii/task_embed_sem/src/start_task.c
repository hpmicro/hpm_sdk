/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "start_task.h"
#include "sem_post_task.h"
#include "stdint.h"

OS_TCB StartTaskTCB;
OS_MUTEX Mutex_Sem;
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
    OSMutexCreate((OS_MUTEX *)&Mutex_Sem,
        (CPU_CHAR *)"Mutex_Sem",
        &err);

    OSTaskCreate((OS_TCB *)&SemPostTaskTCB,
        (CPU_CHAR *)"task sem post",
        (OS_TASK_PTR)sem_post_task,
        (void *)0,
        (OS_PRIO)SEM_POST_TASK_PRIO,
        (CPU_STK *)&SEM_POST_TASK_STK[0],
        (CPU_STK_SIZE)SEM_POST_STK_SIZE / 10,
        (CPU_STK_SIZE)SEM_POST_STK_SIZE,
        (OS_MSG_QTY)0,
        (OS_TICK)0,
        (void *)0,
        (OS_OPT)OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR,
        (OS_ERR *)&err);

    OSTaskCreate((OS_TCB *)&SemWaitTaskTCB,
        (CPU_CHAR *)"task sem wait",
        (OS_TASK_PTR)sem_wait_task,
        (void *)0,
        (OS_PRIO)SEM_WAIT_TASK_PRIO,
        (CPU_STK *)&SEM_WAIT_TASK_STK[0],
        (CPU_STK_SIZE)SEM_WAIT_STK_SIZE / 10,
        (CPU_STK_SIZE)SEM_WAIT_STK_SIZE,
        (OS_MSG_QTY)0,
        (OS_TICK)0,
        (void *)0,
        (OS_OPT)OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR,
        (OS_ERR *)&err);

    OSTaskSuspend((OS_TCB *)&StartTaskTCB, &err);
    CPU_CRITICAL_EXIT();
}