/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include <stdio.h>
#include "board.h"
#include "main_task.h"

int main(void)
{
    board_init();

    printf("\nenet_base_demo socket/rtthread: commands: ifconfig, ethtool, tcpclient, udpclient, tcpserver, udpserver, ping, listcmd\n");

    main_task_start();
    return 0;
}
