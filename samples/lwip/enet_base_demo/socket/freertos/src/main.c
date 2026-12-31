/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include <stdio.h>
#include "board.h"
#include "FreeRTOS.h"
#include "task.h"
#include "main_task.h"

void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask;
    printf("STACK OVERFLOW: %s\n", pcTaskName);
    for (;;) {
    }
}

int main(void)
{
    board_init();

    printf("\nenet_base_demo socket/freertos: commands: ifconfig, ethtool, tcpclient, udpclient, tcpserver, udpserver, ping, listcmd\n");

    main_task_start();
    vTaskStartScheduler();

    for (;;) {
    }
    return 0;
}
