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

#include "lwip/udp.h"

#include "udp_server.h"

#if LWIP_SOCKET
#include "lwip/sockets.h"
#include "lwip/mem.h"
#include "lwip/sys.h"
#elif LWIP_NETCONN
#include "lwip/api.h"
#include "lwip/sys.h"
#else
#include "lwip/ip_addr.h"
#endif

/* Single instance, bound to IP_ADDR_ANY so it serves every subnet. UDP is
 * connectionless: one worker handles every sender. Once started it runs until
 * reboot (there is no stop). */
static bool     s_running;
static uint16_t s_port;

/* =============================== socket =============================== */
#if LWIP_SOCKET

static void udp_server_echo_socket_server(void *arg)
{
    int fd = (int)(intptr_t)arg;
    struct sockaddr_in from;
    char *buf;

    /* Keep the buffer off the thread stack: allocate it from the lwIP heap. */
    buf = (char *)mem_malloc(CONFIG_UDP_SERVER_BUF_SIZE);
    if (buf == NULL) {
        closesocket(fd);
        return;
    }

    for (;;) {
        socklen_t fromlen = sizeof(from);
        int n = recvfrom(fd, buf, CONFIG_UDP_SERVER_BUF_SIZE, 0,
                         (struct sockaddr *)&from, &fromlen);

        if (n > 0) {
            if (sendto(fd, buf, n, 0, (struct sockaddr *)&from, fromlen) < 0) {
                printf("udp server: sendto failed\n");
            }
        }
    }
}

int udp_server_echo_start(uint16_t port)
{
    struct sockaddr_in addr;
    int fd;

    if (s_running) {
        printf("udp server already running on port %u\n", (unsigned)s_port);
        return -1;
    }

    fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        printf("udp server: socket failed\n");
        return -1;
    }

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        printf("udp server: listening on port %u failed\n", (unsigned)port);
        closesocket(fd);
        return -1;
    }

    s_port = port;
    s_running = true;
    sys_thread_new("udpsrv", udp_server_echo_socket_server, (void *)(intptr_t)fd,
                         CONFIG_UDP_SERVER_STACKSIZE, CONFIG_UDP_SERVER_THREAD_PRIO);
    printf("udp server started on port %u\n", (unsigned)port);
    return 0;
}

/* =============================== netconn ============================== */
#elif LWIP_NETCONN

static void udp_server_echo_conn_server(void *arg)
{
    struct netconn *server = (struct netconn *)arg;
    struct netbuf *buf;

    for (;;) {
        if (netconn_recv(server, &buf) != ERR_OK) {
            continue;
        }
        /* No netconn_connect needed: the netbuf carries the sender address. */
        netconn_send(server, buf);
        netbuf_delete(buf);
    }
}

int udp_server_echo_start(uint16_t port)
{
    struct netconn *server;

    if (s_running) {
        printf("udp server already running on port %u\n", (unsigned)s_port);
        return -1;
    }

    server = netconn_new(NETCONN_UDP);
    if (server == NULL) {
        printf("udp server: netconn_new failed\n");
        return -1;
    }
    if (netconn_bind(server, IP_ADDR_ANY, port) != ERR_OK) {
        printf("udp server: listening on port %u failed\n", (unsigned)port);
        netconn_delete(server);
        return -1;
    }

    s_port = port;
    s_running = true;
    sys_thread_new("udpsrv", udp_server_echo_conn_server, server,
                         CONFIG_UDP_SERVER_STACKSIZE, CONFIG_UDP_SERVER_THREAD_PRIO);
    printf("udp server started on port %u\n", (unsigned)port);
    return 0;
}

/* ================================ raw ================================= */
#else

static void udp_server_echo_recv(void *arg, struct udp_pcb *pcb, struct pbuf *p,
                                 const ip_addr_t *addr, u16_t port)
{
    (void)arg;

    if (p != NULL) {
        /* Echo the datagram back to its source. */
        udp_sendto(pcb, p, addr, port);
        pbuf_free(p);
    }
}

int udp_server_echo_start(uint16_t port)
{
    struct udp_pcb *pcb;

    if (s_running) {
        printf("udp server already running on port %u\n", (unsigned)s_port);
        return -1;
    }

    pcb = udp_new();
    if (pcb == NULL) {
        printf("udp server: udp_new failed\n");
        return -1;
    }
    if (udp_bind(pcb, IP_ADDR_ANY, port) != ERR_OK) {
        printf("udp server: listening on port %u failed\n", (unsigned)port);
        udp_remove(pcb);
        return -1;
    }
    udp_recv(pcb, udp_server_echo_recv, NULL);

    s_port = port;
    s_running = true;
    printf("udp server started on port %u\n", (unsigned)port);
    return 0;
}

#endif /* engines */

/* ============================== common =============================== */

const char *udp_server_echo_cmd_helper(void)
{
    return "[<port>]";
}

int32_t udp_server_echo_cmd(int32_t argc, char **argv)
{
    if (argc == 2) {
        int p = atoi(argv[1]);
        if ((p < 1) || (p > 65535)) {
            printf("udp server: bad port \"%s\"\n", argv[1]);
            return -1;
        }
        return udp_server_echo_start((uint16_t)p);
    }

    if (argc == 1) {
        return udp_server_echo_start(CONFIG_UDP_SERVER_LOCAL_PORT);
    }

    printf("usage: udpserver %s\n", udp_server_echo_cmd_helper());
    return -1;
}
