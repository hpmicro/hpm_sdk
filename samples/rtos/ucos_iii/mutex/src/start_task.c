/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "start_task.h"
#include "mutex_writer_2_task.h"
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

    OSTaskCreate((OS_TCB *)&MutexWriter2TaskTCB,
        (CPU_CHAR *)"mutex writer 2",
        (OS_TASK_PTR)mutex_writer_2_task,
        (void *)0,
        (OS_PRIO)MUTEX_WRITER_2_TASK_PRIO,
        (CPU_STK *)&MUTEX_WRITER_2_TASK_STK[0],
        (CPU_STK_SIZE)MUTEX_WRITER_2_STK_SIZE / 10,
        (CPU_STK_SIZE)MUTEX_WRITER_2_STK_SIZE,
        (OS_MSG_QTY)0,
        (OS_TICK)0,
        (void *)0,
        (OS_OPT)OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR,
        (OS_ERR *)&err);

    OSTaskCreate((OS_TCB *)&MutexWriter1TaskTCB,
        (CPU_CHAR *)"mutex writer 1",
        (OS_TASK_PTR)mutex_writer_1_task,
        (void *)0,
        (OS_PRIO)MUTEX_WRITER_1_TASK_PRIO,
        (CPU_STK *)&MUTEX_WRITER_1_TASK_STK[0],
        (CPU_STK_SIZE)MUTEX_WRITER_1_STK_SIZE / 10,
        (CPU_STK_SIZE)MUTEX_WRITER_1_STK_SIZE,
        (OS_MSG_QTY)0,
        (OS_TICK)0,
        (void *)0,
        (OS_OPT)OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR,
        (OS_ERR *)&err);

    OSTaskSuspend((OS_TCB *)&StartTaskTCB, &err);
    CPU_CRITICAL_EXIT();
}