/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "lwip/opt.h"
#include "lwip/ip_addr.h"
#include "lwip/sys.h"
#include "lwip/timeouts.h"
#include "lwip/apps/lwiperf.h"
#include "lwip/ip4.h"
#include "lwip/netif.h"
#if !NO_SYS
#include "lwip/tcpip.h"
#endif

#include "hpm_ethernetif.h"
#include "hpm_enet_phy.h"

#include "iperf.h"

/*
 * iperf2 over the raw API (lwiperf). One session at a time; a new command
 * aborts the previous one. Servers keep running until reboot/abort; a client
 * runs one test (no looping) and is released by lwiperf when the report fires.
 */
static void    *s_session;
static bool     s_session_is_client;
static bool     s_udp_poll;     /* a UDP client is active: keep polling */

static void iperf_report(void *arg, enum lwiperf_report_type report_type,
                         const ip_addr_t *local_addr, u16_t local_port,
                         const ip_addr_t *remote_addr, u16_t remote_port,
                         u32_t bytes_transferred, u32_t ms_duration,
                         u32_t bandwidth_kbitpsec)
{
    (void)arg;
    (void)local_addr;
    (void)local_port;
    (void)remote_addr;
    (void)remote_port;

    /* Printed with integer math on purpose: not every variant's printf has
     * floating point support (rtthread-nano's does not). */
    printf("iperf: type=%d bytes=%lu duration=%lu ms  %lu.%03lu Mbit/s\n",
           (int)report_type, (unsigned long)bytes_transferred,
           (unsigned long)ms_duration,
           (unsigned long)(bandwidth_kbitpsec / 1000U),
           (unsigned long)(bandwidth_kbitpsec % 1000U));

    if (s_session_is_client) {
        /* lwiperf released the client session; nothing left to abort. */
        s_session = NULL;
        s_session_is_client = false;
    }
    s_udp_poll = false;
}

/*
 * lwiperf_poll_udp_client() must be called continuously while a UDP client is
 * active. lwiperf's own gate limits the rate to one burst per millisecond; a
 * timer only adds latency after a burst that already took longer than a
 * millisecond (the case on a gigabit link), leaving the wire idle. So NO_SYS
 * polls from the main loop and only RTOS uses an lwIP timer.
 */
#if NO_SYS
void iperf_poll(void)
{
    if (s_udp_poll) {
        lwiperf_poll_udp_client();
    }
}
#else
static void iperf_poll_cb(void *arg)
{
    (void)arg;

    if (!s_udp_poll) {
        return;
    }
    lwiperf_poll_udp_client();
    sys_timeout(CONFIG_IPERF_POLL_MS, iperf_poll_cb, NULL);
}
#endif

static void iperf_abort_current(void)
{
    void *s = s_session;

    s_session = NULL;
    s_session_is_client = false;
    s_udp_poll = false;

    if (s != NULL) {
        printf("iperf: aborting previous session\n");
        lwiperf_abort(s);
    }
}

/* ------------------------------------------------------------------ */
/* UDP client rate                                                     */
/* ------------------------------------------------------------------ */

/*
 * UDP client rate = the egress link's negotiated rate, in bit/s. lwiperf sends
 * a whole number of frames per millisecond, so the payload rate lands on the
 * nearest step:
 *   10M   -> 1 frame/ms   (11.76 Mbit/s, one frame is the minimum step)
 *   100M  -> 8 frames/ms  (94.08 Mbit/s, 96.8% of the wire)
 *   1000M -> 90 frames/ms (1058 Mbit/s, the PHY drops the excess)
 * Deriving it per link also keeps a fast link's burst off a slow one, where
 * low_level_output() would wait for descriptors and stall the stack.
 */
#define IPERF_UDP_RATE_10M      (10000000U)
#define IPERF_UDP_RATE_100M     (100000000U)
#define IPERF_UDP_RATE_1000M    (1000000000U)

/*
 * Turn the egress link's negotiated speed into the UDP client rate. The netif
 * is resolved by the caller (ip4_route() needs the core lock on RTOS), the PHY
 * state is a plain struct read.
 */
static int iperf_client_link_rate(struct netif *netif, uint32_t *rate)
{
    hpm_enet_phy_dev_t *phy;
    hpm_enet_phy_autoneg_t autoneg;
    hpm_enet_phy_speed_t speed;
    hpm_enet_phy_duplex_t duplex;
    uint32_t advertising;
    char name[NETIF_NAMESIZE];
    const char *ifname;
    bool link;

    ifname = netif_index_to_name(netif_get_index(netif), name);
    if (ifname == NULL) {
        ifname = "?";
    }

    phy = hpm_lwip_enet_get_phy(netif);
    if (phy == NULL) {
        printf("iperf: no PHY bound to %s\n", ifname);
        return -1;
    }

    hpm_enet_phy_get(phy, &link, &autoneg, &advertising, &speed, &duplex);
    if (!link) {
        printf("iperf: link down on %s\n", ifname);
        return -1;
    }

    switch (speed) {
    case HPM_ENET_PHY_SPEED_10M:
        *rate = IPERF_UDP_RATE_10M;
        break;
    case HPM_ENET_PHY_SPEED_100M:
        *rate = IPERF_UDP_RATE_100M;
        break;
    case HPM_ENET_PHY_SPEED_1000M:
        *rate = IPERF_UDP_RATE_1000M;
        break;
    default:
        printf("iperf: unknown link speed on %s\n", ifname);
        return -1;
    }

    printf("iperf: %s link %s %s, udp rate %lu Mbit/s\n", ifname,
           hpm_enet_phy_speed_str(speed), hpm_enet_phy_duplex_str(duplex),
           (unsigned long)(*rate / 1000000U));
    return 0;
}

static int iperf_start(bool server, bool udp, const ip_addr_t *remote, uint16_t port,
                       uint32_t rate)
{
    iperf_abort_current();

    if (server) {
        if (udp) {
            s_session = lwiperf_start_udp_server(IP_ADDR_ANY, port, iperf_report, NULL);
        } else {
            s_session = lwiperf_start_tcp_server(IP_ADDR_ANY, port, iperf_report, NULL);
        }
        s_session_is_client = false;
    } else {
        if (udp) {
            s_session = lwiperf_start_udp_client(IP_ADDR_ANY, port, remote, port,
                                                 LWIPERF_CLIENT,
                                                 CONFIG_IPERF_CLIENT_AMOUNT,
                                                 (s32_t)rate, 0,
                                                 iperf_report, NULL);
            if (s_session != NULL) {
                s_udp_poll = true;
#if !NO_SYS
                sys_timeout(CONFIG_IPERF_POLL_MS, iperf_poll_cb, NULL);
#endif
            }
        } else {
            s_session = lwiperf_start_tcp_client(remote, port, LWIPERF_CLIENT,
                                                 iperf_report, NULL);
        }
        s_session_is_client = true;
    }

    if (s_session == NULL) {
        printf("iperf: failed to start\n");
        return -1;
    }
    return 0;
}

#if !NO_SYS
/* The raw API must run on the tcpip thread; the command runs in the shell task,
 * so the start is deferred through tcpip_callback(). */
typedef struct {
    bool      server;
    bool      udp;
    ip_addr_t remote;
    uint16_t  port;
    uint32_t  rate;
} iperf_start_args_t;

static iperf_start_args_t s_args;

static void iperf_start_cb(void *arg)
{
    iperf_start_args_t *a = (iperf_start_args_t *)arg;

    iperf_start(a->server, a->udp, &a->remote, a->port, a->rate);
}
#endif

const char *iperf_cmd_helper(void)
{
    return "-s [-u] [-p <port>] | -c <ip> [-u] [-p <port>]";
}

int32_t iperf_cmd(int32_t argc, char **argv)
{
    bool server = false;
    bool client = false;
    bool udp = false;
    uint16_t port = CONFIG_IPERF_PORT;
    uint32_t rate = 0U;
    ip_addr_t remote;
    int32_t i;

    ip_addr_set_zero(&remote);

    for (i = 1; i < argc; i++) {
        const char *arg = argv[i];

        if (strcmp(arg, "-s") == 0) {
            server = true;
        } else if (strcmp(arg, "-c") == 0) {
            if ((i + 1) >= argc) {
                goto usage;
            }
            if (ipaddr_aton(argv[++i], &remote) == 0) {
                printf("iperf: bad address \"%s\"\n", argv[i]);
                return -1;
            }
            client = true;
        } else if (strcmp(arg, "-u") == 0) {
            udp = true;
        } else if (strcmp(arg, "-p") == 0) {
            int p;
            if ((i + 1) >= argc) {
                goto usage;
            }
            p = atoi(argv[++i]);
            if ((p < 1) || (p > 65535)) {
                printf("iperf: bad port \"%s\"\n", argv[i]);
                return -1;
            }
            port = (uint16_t)p;
        } else {
            goto usage;
        }
    }

    if (server == client) {     /* exactly one of -s / -c */
        goto usage;
    }

    /* The UDP client rate follows the egress link's negotiated speed. Resolve
     * the route here, while the command still reports errors synchronously.
     */
    if (!server && udp) {
        struct netif *netif;

#if !NO_SYS
        LOCK_TCPIP_CORE();
        netif = ip4_route(ip_2_ip4(&remote));
        UNLOCK_TCPIP_CORE();
#else
        netif = ip4_route(ip_2_ip4(&remote));
#endif
        if (netif == NULL) {
            printf("iperf: no route to %s\n", ipaddr_ntoa(&remote));
            return -1;
        }
        if (iperf_client_link_rate(netif, &rate) != 0) {
            return -1;
        }
    }

#if NO_SYS
    /* baremetal: the command runs in the polling loop, i.e. the stack core. */
    if (iperf_start(server, udp, &remote, port, rate) != 0) {
        return -1;
    }
#else
    s_args.server = server;
    s_args.udp = udp;
    s_args.remote = remote;
    s_args.port = port;
    s_args.rate = rate;
    if (tcpip_callback(iperf_start_cb, &s_args) != ERR_OK) {
        printf("iperf: tcpip_callback failed\n");
        return -1;
    }
#endif

    printf("iperf: %s %s on port %u started\n",
           server ? "server" : "client", udp ? "udp" : "tcp", (unsigned)port);
    return 0;

usage:
    printf("usage: iperf %s\n", iperf_cmd_helper());
    return -1;
}
