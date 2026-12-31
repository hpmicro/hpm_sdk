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

#include "lwip/tcp.h"

#include "tcp_server.h"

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

/* Single instance, bound to IP_ADDR_ANY so it serves every subnet. Once
 * started it runs until reboot (there is no stop). */
static bool     s_running;
static uint16_t s_port;

/* One thread per connection: opening a connection creates the thread, closing it
 * lets the thread return. Returning reclaims the thread - FreeRTOS via
 * configTASK_RETURN_ADDRESS (vTaskReturnHook), RT-Thread through its built-in
 * _thread_exit. */

/* =============================== socket =============================== */
#if LWIP_SOCKET

static void tcp_server_echo_socket_client(void *arg)
{
    int fd = (int)(intptr_t)arg;
    char *buf;
    int n;

    /* Keep the buffer off the thread stack: allocate it from the lwIP heap. */
    buf = (char *)mem_malloc(CONFIG_TCP_SERVER_BUF_SIZE);
    if (buf == NULL) {
        closesocket(fd);
        return;
    }

    while ((n = recv(fd, buf, CONFIG_TCP_SERVER_BUF_SIZE, 0)) > 0) {
        int sent = 0;

        while (sent < n) {
            int w = send(fd, buf + sent, n - sent, 0);

            if (w <= 0) {
                break;
            }
            sent += w;
        }
        if (sent < n) {
            break;
        }
    }

    mem_free(buf);
    closesocket(fd);
}

static void tcp_server_echo_socket_server(void *arg)
{
    int listen_fd = (int)(intptr_t)arg;

    for (;;) {
        int fd = accept(listen_fd, NULL, NULL);

        if (fd >= 0) {
            sys_thread_new("tcpsrv_cli", tcp_server_echo_socket_client,
                                 (void *)(intptr_t)fd,
                                 CONFIG_TCP_SERVER_CLIENT_STACKSIZE,
                                 CONFIG_TCP_SERVER_THREAD_PRIO);
        }
    }
}

int tcp_server_echo_start(uint16_t port)
{
    struct sockaddr_in addr;
    int fd;

    if (s_running) {
        printf("tcp server already running on port %u\n", (unsigned)s_port);
        return -1;
    }

    fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        printf("tcp server: socket failed\n");
        return -1;
    }

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = INADDR_ANY;

    if ((bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) ||
        (listen(fd, CONFIG_TCP_SERVER_LISTEN_BACKLOG) < 0)) {
        printf("tcp server: listening on port %u failed\n", (unsigned)port);
        closesocket(fd);
        return -1;
    }

    s_port = port;
    s_running = true;
    sys_thread_new("tcpsrv", tcp_server_echo_socket_server, (void *)(intptr_t)fd,
                         CONFIG_TCP_SERVER_STACKSIZE, CONFIG_TCP_SERVER_THREAD_PRIO);
    printf("tcp server started on port %u\n", (unsigned)port);
    return 0;
}

/* =============================== netconn ============================== */
#elif LWIP_NETCONN

static void tcp_server_echo_conn_client(void *arg)
{
    struct netconn *client = (struct netconn *)arg;
    struct netbuf *buf;

    while (netconn_recv(client, &buf) == ERR_OK) {
        struct pbuf *q;

        for (q = buf->p; q != NULL; q = q->next) {
            netconn_write(client, q->payload, q->len, NETCONN_COPY);
        }
        netbuf_delete(buf);
    }
    netconn_close(client);
    netconn_delete(client);
}

static void tcp_server_echo_conn_server(void *arg)
{
    struct netconn *server = (struct netconn *)arg;

    for (;;) {
        struct netconn *client = NULL;

        if (netconn_accept(server, &client) == ERR_OK) {
            sys_thread_new("tcpsrv_cli", tcp_server_echo_conn_client, client,
                                 CONFIG_TCP_SERVER_CLIENT_STACKSIZE,
                                 CONFIG_TCP_SERVER_THREAD_PRIO);
        }
    }
}

int tcp_server_echo_start(uint16_t port)
{
    struct netconn *server;

    if (s_running) {
        printf("tcp server already running on port %u\n", (unsigned)s_port);
        return -1;
    }

    server = netconn_new(NETCONN_TCP);
    if (server == NULL) {
        printf("tcp server: netconn_new failed\n");
        return -1;
    }
    if ((netconn_bind(server, IP_ADDR_ANY, port) != ERR_OK) ||
        (netconn_listen(server) != ERR_OK)) {
        printf("tcp server: listening on port %u failed\n", (unsigned)port);
        netconn_delete(server);
        return -1;
    }

    s_port = port;
    s_running = true;
    sys_thread_new("tcpsrv", tcp_server_echo_conn_server, server,
                         CONFIG_TCP_SERVER_STACKSIZE, CONFIG_TCP_SERVER_THREAD_PRIO);
    printf("tcp server started on port %u\n", (unsigned)port);
    return 0;
}

/* ================================ raw ================================= */
#else

static err_t tcp_server_echo_recv(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err)
{
    (void)arg;

    if (p != NULL) {
        struct pbuf *q;

        tcp_recved(tpcb, p->tot_len);
        /* p is a chain: p->payload only covers the first segment, so write
         * segment by segment instead of copying p->tot_len bytes from the
         * head. */
        for (q = p; q != NULL; q = q->next) {
            if (tcp_write(tpcb, q->payload, q->len, TCP_WRITE_FLAG_COPY) != ERR_OK) {
                break;
            }
        }
        pbuf_free(p);
    } else if (err == ERR_OK) {
        return tcp_close(tpcb);
    }
    return ERR_OK;
}

static err_t tcp_server_echo_accept(void *arg, struct tcp_pcb *newpcb, err_t err)
{
    (void)arg;
    (void)err;

    tcp_recv(newpcb, tcp_server_echo_recv);
    return ERR_OK;
}

int tcp_server_echo_start(uint16_t port)
{
    struct tcp_pcb *pcb;

    if (s_running) {
        printf("tcp server already running on port %u\n", (unsigned)s_port);
        return -1;
    }

    pcb = tcp_new();
    if (pcb == NULL) {
        printf("tcp server: tcp_new failed\n");
        return -1;
    }
    if (tcp_bind(pcb, IP_ADDR_ANY, port) != ERR_OK) {
        printf("tcp server: listening on port %u failed\n", (unsigned)port);
        tcp_close(pcb);
        return -1;
    }

    pcb = tcp_listen(pcb);
    if (pcb == NULL) {
        printf("tcp server: listen failed\n");
        return -1;
    }
    tcp_accept(pcb, tcp_server_echo_accept);

    s_port = port;
    s_running = true;
    printf("tcp server started on port %u\n", (unsigned)port);
    return 0;
}

#endif /* engines */

/* ============================== common =============================== */

const char *tcp_server_echo_cmd_helper(void)
{
    return "[<port>]";
}

int32_t tcp_server_echo_cmd(int32_t argc, char **argv)
{
    if (argc == 2) {
        int p = atoi(argv[1]);
        if ((p < 1) || (p > 65535)) {
            printf("tcp server: bad port \"%s\"\n", argv[1]);
            return -1;
        }
        return tcp_server_echo_start((uint16_t)p);
    }

    if (argc == 1) {
        return tcp_server_echo_start(CONFIG_TCP_SERVER_LOCAL_PORT);
    }

    printf("usage: tcpserver %s\n", tcp_server_echo_cmd_helper());
    return -1;
}
