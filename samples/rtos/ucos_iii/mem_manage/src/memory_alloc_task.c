/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "memory_alloc_task.h"
#include "board.h"
#include "task.h"

OS_TCB MemoryAllocTaskTCB;
CPU_STK MEMORY_ALLOC_TASK_STK[MEMORY_ALLOC_STK_SIZE];

void memory_alloc_task(void *p_arg)
{
    OS_ERR err;
    CPU_INT08U *buf;
    (void)p_arg;
    while (1) {
        buf = OSMemGet((OS_MEM *)&my_mem,
            (OS_ERR *)&err);
        if (err == OS_ERR_NONE) {
            printf("memory allocator get mem\r\n");
        }

        if (err == OS_ERR_MEM_NO_FREE_BLKS) {
            printf("No Free Mem\r\n");
        }

        OSTimeDlyHMSM(0, 0, 1, 0, OS_OPT_TIME_HMSM_STRICT, &err);
        OSMemPut((OS_MEM *)&my_mem,
            (void *)buf,
            (OS_ERR *)&err);
        printf("buf:%#x\r\n", (uint32_t)(buf));
        OSTimeDlyHMSM(0, 0, 0, 500, OS_OPT_TIME_HMSM_STRICT, &err);
    }
}