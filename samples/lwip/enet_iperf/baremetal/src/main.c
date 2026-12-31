/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include <stdio.h>

#include "board.h"
#include "hpm_ethernetif.h"
#include "lwip/init.h"
#include "lwshell/lwshell.h"

#include "lwip_conf.h"
#include "ifconfig.h"
#include "iperf.h"
#include "lwshell_uart.h"

int main(void)
{
    board_init();
    lwip_init();

    lwip_conf_status_register();
    lwip_conf_init_all();

    lwshell_uart_init();
    lwshell_register_cmd("ifconfig", ifconfig_cmd, ifconfig_cmd_helper());
    lwshell_register_cmd("iperf", iperf_cmd, iperf_cmd_helper());

    printf("\nenet_iperf baremetal: commands: ifconfig, iperf, listcmd\n");

    for (;;) {
        /* Drives the lwIP timers, including the one feeding the shell. */
        hpm_lwip_enet_event_handle_loop();
        /* Keeps the iperf UDP client's TX ring fed; a timer would leave the
         * wire idle after every burst that overruns one millisecond.
         */
        iperf_poll();
    }
    return 0;
}
