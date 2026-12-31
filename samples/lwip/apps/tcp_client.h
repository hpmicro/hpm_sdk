/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef TCP_CLIENT_H
#define TCP_CLIENT_H

#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Defaults; override with -DCONFIG_TCP_CLIENT_... from the build.     */
/* ------------------------------------------------------------------ */

/* Maximum wait for the peer, in seconds (also bounds the connect phase). */
#ifndef CONFIG_TCP_CLIENT_TIMEOUT_S
#define CONFIG_TCP_CLIENT_TIMEOUT_S         (2U)
#endif

/* Payload byte, and payload length in bytes, used when -d / -l are omitted.
 * The length is clamped to TCP_MSS. */
#ifndef CONFIG_TCP_CLIENT_DEFAULT_BYTE
#define CONFIG_TCP_CLIENT_DEFAULT_BYTE      (0x00U)
#endif
#ifndef CONFIG_TCP_CLIENT_DEFAULT_LEN
#define CONFIG_TCP_CLIENT_DEFAULT_LEN       (64U)
#endif

/* Worker thread stack/priority for the netconn and socket engines. The priority
 * defaults to the stack's own to avoid priority inversion. */
#ifndef CONFIG_TCP_CLIENT_THREAD_STACKSIZE
#define CONFIG_TCP_CLIENT_THREAD_STACKSIZE  (2048U)
#endif
#ifndef CONFIG_TCP_CLIENT_THREAD_PRIO
#define CONFIG_TCP_CLIENT_THREAD_PRIO       TCPIP_THREAD_PRIO
#endif

#if defined(__cplusplus)
extern "C" {
#endif /* __cplusplus */

/**
 * @brief Command usage string (no command name), for shell help/description.
 */
const char *tcp_client_cmd_helper(void);

/**
 * @brief "tcpclient [-I <if>] [-t <sec>] [-d <HH>] [-l <n>] <ip> <port>"
 *
 * Connect to <ip>:<port>, send <n> bytes all valued <HH>, print the payload,
 * then wait up to <sec> seconds for a reply and print it. Everything is shown
 * in hex. Nothing blocks the shell: the raw engine uses tcp_poll(), the
 * netconn/socket engines run the transfer in their own thread.
 *
 * @return 0 once started, -1 on error (bad arguments / busy / out of memory).
 */
int32_t tcp_client_cmd_raw(int32_t argc, char **argv);

#if LWIP_NETCONN
int32_t tcp_client_cmd_conn(int32_t argc, char **argv);
#endif /* LWIP_NETCONN */

#if LWIP_SOCKET
int32_t tcp_client_cmd_socket(int32_t argc, char **argv);
#endif /* LWIP_SOCKET */

#if defined(__cplusplus)
}
#endif /* __cplusplus */

#endif /* TCP_CLIENT_H */
