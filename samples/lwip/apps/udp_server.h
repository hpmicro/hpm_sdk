/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef UDP_SERVER_H
#define UDP_SERVER_H

#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Defaults; override with -DCONFIG_UDP_SERVER_... from the build.     */
/* ------------------------------------------------------------------ */

/* Port used when the command is given without one. */
#ifndef CONFIG_UDP_SERVER_LOCAL_PORT
#define CONFIG_UDP_SERVER_LOCAL_PORT      (5002U)
#endif

/* Datagram buffer, allocated from the lwIP heap by the socket engine. */
#ifndef CONFIG_UDP_SERVER_BUF_SIZE
#define CONFIG_UDP_SERVER_BUF_SIZE        (1472U)
#endif

/* Server thread stack and priority for the netconn/socket engines. The priority
 * defaults to the stack's own to avoid priority inversion. */
#ifndef CONFIG_UDP_SERVER_STACKSIZE
#define CONFIG_UDP_SERVER_STACKSIZE       (2048U)
#endif
#ifndef CONFIG_UDP_SERVER_THREAD_PRIO
#define CONFIG_UDP_SERVER_THREAD_PRIO     TCPIP_THREAD_PRIO
#endif

#if defined(__cplusplus)
extern "C" {
#endif /* __cplusplus */

/**
 * @brief Start the UDP echo server (single instance), bound to IP_ADDR_ANY so
 *        it serves every interface / subnet.
 *
 * @param port Listening port.
 * @return 0 on success, -1 on error (already running / bind failed).
 */
int udp_server_echo_start(uint16_t port);

/**
 * @brief Command usage string (no command name), for shell help/description.
 */
const char *udp_server_echo_cmd_helper(void);

/**
 * @brief "udpserver [<port>]"
 *
 * <port>  start the echo server on that port (default when omitted). It runs
 *         until reboot; only one instance can run at a time.
 *
 * The server binds to IP_ADDR_ANY: it answers on whichever interface the
 * datagram arrives on, and echoes back to the sender.
 *
 * @return 0 on success, -1 on error (already running / bad port / bind failed).
 */
int32_t udp_server_echo_cmd(int32_t argc, char **argv);

#if defined(__cplusplus)
}
#endif /* __cplusplus */

#endif /* UDP_SERVER_H */
