/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef PING_H
#define PING_H

#include <stdint.h>
#include "lwip/ip_addr.h"
#include "lwip/netif.h"

/* ------------------------------------------------------------------ */
/* Defaults; override with -DCONFIG_PING_... from the build.           */
/* ------------------------------------------------------------------ */

/* ICMP payload size in bytes, used when the caller passes 0. */
#ifndef CONFIG_PING_DATA_SIZE
#define CONFIG_PING_DATA_SIZE           (32U)
#endif

/* Default request interval, and the reply wait window, in milliseconds. */
#ifndef CONFIG_PING_INTERVAL_MS
#define CONFIG_PING_INTERVAL_MS         (1000U)
#endif

/* Shell command defaults: -i interval (seconds) and -c request count. */
#ifndef CONFIG_PING_CLI_INTERVAL_S
#define CONFIG_PING_CLI_INTERVAL_S      (1U)
#endif
#ifndef CONFIG_PING_CLI_REPEAT
#define CONFIG_PING_CLI_REPEAT          (4U)
#endif

/* Thread stack size and priority used by the netconn/socket engines. The
 * priority defaults to the stack's own to avoid priority inversion. */
#ifndef CONFIG_PING_THREAD_STACKSIZE
#define CONFIG_PING_THREAD_STACKSIZE    (2048U)
#endif
#ifndef CONFIG_PING_THREAD_PRIO
#define CONFIG_PING_THREAD_PRIO         TCPIP_THREAD_PRIO
#endif

/**
 * Opaque ping session handle. The structure is defined in ping.c; the caller
 * only ever holds a pointer, so its members stay private.
 */
typedef struct ping_session ping_session_t;

/** Per-request outcome delivered to the callback. */
typedef enum {
    PING_EVENT_REPLY = 0,   /**< echo reply received (rtt_ms valid) */
    PING_EVENT_TIMEOUT,     /**< no reply within the wait window */
    PING_EVENT_SEND_ERROR,  /**< the request could not be sent */
    PING_EVENT_FINISHED,    /**< the whole sequence is done (summary) */
} ping_event_t;

typedef struct {
    ping_event_t event;
    uint16_t     seq;        /**< 1-based request sequence */
    ip_addr_t    addr;       /**< target address */
    uint16_t     data_len;   /**< ICMP payload size of this session (bytes) */
    uint32_t     rtt_ms;     /**< round-trip time, valid on PING_EVENT_REPLY */
    uint8_t      ttl;        /**< TTL of the reply, valid on PING_EVENT_REPLY */
    uint32_t     sent;       /**< requests sent so far */
    uint32_t     received;   /**< replies received so far */
    uint32_t     lost;       /**< requests without a reply so far */
    uint32_t     rtt_min;    /**< cumulative RTT statistics (ms) */
    uint32_t     rtt_avg;
    uint32_t     rtt_max;
    uint32_t     rtt_mdev;
    uint32_t     elapsed_ms; /**< session duration, valid on PING_EVENT_FINISHED */
} ping_result_t;

/**
 * @brief Result callback. Called once per event from the ping engine context
 *        (a lwIP timer for the raw engine, a dedicated thread otherwise).
 *        The module itself never prints per-request results; do all output here.
 */
typedef void (*ping_cb_t)(const ping_result_t *result, void *arg);

/**
 * @brief Built-in default callback: prints one line per reply plus a final
 *        summary, in the style of the Linux "ping" utility.
 *
 * Pass it as the @p cb of ping_start_*(). @p arg is unused (pass NULL).
 */
void ping_print_cb(const ping_result_t *result, void *arg);

/**
 * @brief Start a raw-API ping session.
 *
 * @param netif       Interface to send from; when NULL, bind to any address
 *                    (IP_ADDR_ANY) and let the stack route. Not required.
 * @param target      IPv4 destination address.
 * @param data_len    ICMP payload size in bytes; 0 = default. Clamped to the
 *                    MTU-derived maximum (MTU - 20 - 8) when too large.
 * @param interval_ms Gap between requests, and the reply wait window. 0 = default.
 * @param repeat      Number of requests to send; 0 = run until ping_stop().
 * @param cb          Result callback (required).
 * @param arg         Opaque pointer passed back to @p cb.
 *
 * @return Session handle, or NULL on failure (bad arguments / out of memory).
 */
ping_session_t *ping_start_raw(struct netif *netif, const ip_addr_t *target,
                               uint16_t data_len,
                               uint32_t interval_ms, uint32_t repeat,
                               ping_cb_t cb, void *arg);

#if LWIP_NETCONN
/**
 * @brief Start a netconn-API ping session. Same parameters and semantics as
 *        ping_start_raw().
 */
ping_session_t *ping_start_conn(struct netif *netif, const ip_addr_t *target,
                                uint16_t data_len,
                                uint32_t interval_ms, uint32_t repeat,
                                ping_cb_t cb, void *arg);
#endif /* LWIP_NETCONN */

#if LWIP_SOCKET
/**
 * @brief Start a socket (BSD)-API ping session. Same parameters and semantics
 *        as ping_start_raw().
 */
ping_session_t *ping_start_socket(struct netif *netif, const ip_addr_t *target,
                                  uint16_t data_len,
                                  uint32_t interval_ms, uint32_t repeat,
                                  ping_cb_t cb, void *arg);
#endif /* LWIP_SOCKET */

/**
 * @brief Stop a ping session.
 *
 * @param session  Handle returned by one of the ping_start_*() functions.
 * @return 0 on success, negative on error (NULL or stale handle).
 */
int ping_stop(ping_session_t *session);

/* ------------------------------------------------------------------ */
/* shell command entry points                                          */
/*                                                                     */
/* Plain (argc, argv) functions with no dependency on any shell library.*/
/* Register them with lwshell (or any other shell), or call them        */
/* directly with a hand-built argument list.                            */
/* ------------------------------------------------------------------ */

/**
 * @brief Command usage string (no command name), for shell help/description.
 */
const char *ping_cmd_helper(void);

/**
 * @brief "ping [-c count] [-i interval_s] [-s size] [-I iface] <host>"
 *        Start a session; results are printed through ping_print_cb().
 *
 * @return 0 on success, -1 on error (bad arguments / resolve failure).
 */
int32_t ping_cmd_raw(int32_t argc, char **argv);

#if LWIP_NETCONN
int32_t ping_cmd_conn(int32_t argc, char **argv);
#endif /* LWIP_NETCONN */

#if LWIP_SOCKET
int32_t ping_cmd_socket(int32_t argc, char **argv);
#endif /* LWIP_SOCKET */

#endif /* PING_H */
