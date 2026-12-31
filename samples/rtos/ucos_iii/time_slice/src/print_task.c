/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "print_task.h"
#include "led_task.h"
#include "stdint.h"
#include "board.h"

OS_TCB PrintTaskTCB;
CPU_STK PRINT_TASK_STK[PRINT_STK_SIZE];

void print_task(void *p_arg)
{
    uint32_t temp = 0;
    uint8_t i = 0;
    (void)p_arg;
    CPU_SR_ALLOC();
    while (1) {
        CPU_CRITICAL_ENTER();
        printf("print task run %d times\r\n", temp++);
        CPU_CRITICAL_EXIT();
        for (i = 0; i < 5; i++) {
            printf("print : 67890 \r\n");
            board_delay_ms(100);
        }
    }
}