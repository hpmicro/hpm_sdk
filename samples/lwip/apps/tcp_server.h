/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef TCP_SERVER_H
#define TCP_SERVER_H

#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Defaults; override with -DCONFIG_TCP_SERVER_... from the build.     */
/* ------------------------------------------------------------------ */

/* Port used when the command is given without one. */
#ifndef CONFIG_TCP_SERVER_LOCAL_PORT
#define CONFIG_TCP_SERVER_LOCAL_PORT      (5002U)
#endif

/* Per-connection echo buffer, allocated from the lwIP heap. */
#ifndef CONFIG_TCP_SERVER_BUF_SIZE
#define CONFIG_TCP_SERVER_BUF_SIZE        (1460U)
#endif

/* listen() backlog. */
#ifndef CONFIG_TCP_SERVER_LISTEN_BACKLOG
#define CONFIG_TCP_SERVER_LISTEN_BACKLOG  (5)
#endif

/* Thread stacks and priority for the netconn/socket engines. The priority
 * defaults to the stack's own to avoid priority inversion. */
#ifndef CONFIG_TCP_SERVER_STACKSIZE
#define CONFIG_TCP_SERVER_STACKSIZE       (2048U)
#endif
#ifndef CONFIG_TCP_SERVER_CLIENT_STACKSIZE
#define CONFIG_TCP_SERVER_CLIENT_STACKSIZE (2048U)
#endif
#ifndef CONFIG_TCP_SERVER_THREAD_PRIO
#define CONFIG_TCP_SERVER_THREAD_PRIO     TCPIP_THREAD_PRIO
#endif

#if defined(__cplusplus)
extern "C" {
#endif /* __cplusplus */

/**
 * @brief Start the TCP echo server (single instance), bound to IP_ADDR_ANY so
 *        it serves every interface / subnet.
 *
 * @param port Listening port.
 * @return 0 on success, -1 on error (already running / bind failed).
 */
int tcp_server_echo_start(uint16_t port);

/**
 * @brief Command usage string (no command name), for shell help/description.
 */
const char *tcp_server_echo_cmd_helper(void);

/**
 * @brief "tcpserver [<port>]"
 *
 * <port>  start the echo server on that port (default when omitted). It runs
 *         until reboot; only one instance can run at a time.
 *
 * The server binds to IP_ADDR_ANY: it answers on whichever interface the
 * connection arrives on.
 *
 * @return 0 on success, -1 on error (already running / bad port / bind failed).
 */
int32_t tcp_server_echo_cmd(int32_t argc, char **argv);

#if defined(__cplusplus)
}
#endif /* __cplusplus */

#endif /* TCP_SERVER_H */
