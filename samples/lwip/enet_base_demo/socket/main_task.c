/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "lwip/tcpip.h"
#include "lwip/sys.h"
#include "lwshell/lwshell.h"

#include "main_task.h"
#include "lwip_conf.h"
#include "tcp_server.h"
#include "udp_server.h"
#include "ping.h"
#include "ifconfig.h"
#include "ethtool.h"
#include "tcp_client.h"
#include "udp_client.h"
#include "lwshell_uart.h"

static void main_task(void *arg)
{
    (void)arg;

    tcpip_init(NULL, NULL);

    lwip_conf_status_register();
    lwip_conf_init_all();

    lwshell_uart_init();
    lwshell_register_cmd("ifconfig", ifconfig_cmd, ifconfig_cmd_helper());
    lwshell_register_cmd("ping", ping_cmd_socket, ping_cmd_helper());
    lwshell_register_cmd("ethtool", ethtool_cmd, ethtool_cmd_helper());
    lwshell_register_cmd("tcpclient", tcp_client_cmd_socket, tcp_client_cmd_helper());
    lwshell_register_cmd("udpclient", udp_client_cmd_socket, udp_client_cmd_helper());
    lwshell_register_cmd("tcpserver", tcp_server_echo_cmd, tcp_server_echo_cmd_helper());
    lwshell_register_cmd("udpserver", udp_server_echo_cmd, udp_server_echo_cmd_helper());

    /* The shell runs in this task: drain the RX fifo every cycle, idle in
     * between.
     */
    for (;;) {
        lwshell_uart_poll();
        sys_msleep(10);
    }
}

void main_task_start(void)
{
    sys_thread_new("enet", main_task, NULL, CONFIG_MAIN_TASK_STACK, CONFIG_MAIN_TASK_PRIO);
}
