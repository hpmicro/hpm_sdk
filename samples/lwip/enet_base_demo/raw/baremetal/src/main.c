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
#include "tcp_server.h"
#include "udp_server.h"
#include "ping.h"
#include "ifconfig.h"
#include "ethtool.h"
#include "tcp_client.h"
#include "udp_client.h"
#include "lwshell_uart.h"

int main(void)
{
    board_init();
    lwip_init();

    lwip_conf_status_register();
    lwip_conf_init_all();

    lwshell_uart_init();
    lwshell_register_cmd("ifconfig", ifconfig_cmd, ifconfig_cmd_helper());
    lwshell_register_cmd("ping", ping_cmd_raw, ping_cmd_helper());
    lwshell_register_cmd("ethtool", ethtool_cmd, ethtool_cmd_helper());
    lwshell_register_cmd("tcpclient", tcp_client_cmd_raw, tcp_client_cmd_helper());
    lwshell_register_cmd("udpclient", udp_client_cmd_raw, udp_client_cmd_helper());
    lwshell_register_cmd("tcpserver", tcp_server_echo_cmd, tcp_server_echo_cmd_helper());
    lwshell_register_cmd("udpserver", udp_server_echo_cmd, udp_server_echo_cmd_helper());

    printf("\nenet_base_demo raw/baremetal: commands: ifconfig, ethtool, tcpclient, udpclient,"
           " tcpserver, udpserver, ping, listcmd\n");

    for (;;) {
        /* Drives the lwIP timers, including the one feeding the shell. */
        hpm_lwip_enet_event_handle_loop();
    }
    return 0;
}
