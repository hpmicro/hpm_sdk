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
#include "lwip/tcp.h"
#include "lwip/ip_addr.h"
#include "lwip/netif.h"
#include "lwip/mem.h"
#if LWIP_NETCONN || LWIP_SOCKET
#include "lwip/sys.h"
#endif
#if LWIP_NETCONN
#include "lwip/api.h"
#endif
#if LWIP_SOCKET
#include "lwip/sockets.h"
#endif

#include "tcp_client.h"

typedef struct {
    struct netif *netif;      /* NULL = let the stack pick the egress netif and source address */
    uint16_t      len;        /* payload length (<= TCP_MSS) */
    uint8_t       byte;       /* payload byte */
    uint16_t      timeout_s;  /* max wait for the peer */
    uint16_t      port;
    ip_addr_t     addr;
} tcp_client_cfg_t;

/* Only one client at a time (a session owns the static raw state / a thread). */
static volatile bool s_busy;

/* ------------------------------------------------------------------ */
/* helpers                                                             */
/* ------------------------------------------------------------------ */

static bool tcp_client_is_number(const char *str)
{
    if (*str == '\0') {
        return false;
    }
    for (; *str != '\0'; str++) {
        if (*str < '0' || *str > '9') {
            return false;
        }
    }
    return true;
}

static struct netif *tcp_client_find_netif(const char *spec)
{
    return tcp_client_is_number(spec) ? netif_get_by_index((u8_t)atoi(spec)) : netif_find(spec);
}

/* One or two hex digits. */
static bool tcp_client_parse_byte(const char *str, uint8_t *out)
{
    char *end;
    long v;

    if ((str == NULL) || (*str == '\0')) {
        return false;
    }
    v = strtol(str, &end, 16);
    if ((*end != '\0') || (v < 0) || (v > 0xFF)) {
        return false;
    }
    *out = (uint8_t)v;
    return true;
}

static void tcp_client_hex_dump(const uint8_t *data, uint16_t len)
{
    uint16_t i;

    if (len == 0U) {
        printf("  (empty)\n");
        return;
    }
    for (i = 0; i < len; i++) {
        if ((i % 16U) == 0U) {
            printf("  ");
        }
        printf("%02X", data[i]);
        if (((i % 16U) == 15U) || (i == (uint16_t)(len - 1U))) {
            printf("\n");
        } else {
            printf(" ");
        }
    }
}

static int tcp_client_parse(int32_t argc, char **argv, tcp_client_cfg_t *cfg)
{
    const char *ipstr = NULL;
    const char *portstr = NULL;
    int32_t i;

    cfg->netif = NULL;
    cfg->len = CONFIG_TCP_CLIENT_DEFAULT_LEN;
    cfg->byte = CONFIG_TCP_CLIENT_DEFAULT_BYTE;
    cfg->timeout_s = CONFIG_TCP_CLIENT_TIMEOUT_S;

    for (i = 1; i < argc; i++) {
        const char *arg = argv[i];
        const char *val = ((i + 1) < argc) ? argv[i + 1] : NULL;

        if (strcmp(arg, "-I") == 0) {
            if (val == NULL) {
                goto usage;
            }
            cfg->netif = tcp_client_find_netif(val);
            if (cfg->netif == NULL) {
                printf("tcpclient: no such interface \"%s\"\n", val);
                return -1;
            }
            i++;
        } else if (strcmp(arg, "-t") == 0) {
            int n;
            if (val == NULL) {
                goto usage;
            }
            n = atoi(val);
            if ((n < 1) || (n > 3600)) {
                goto usage;
            }
            cfg->timeout_s = (uint16_t)n;
            i++;
        } else if (strcmp(arg, "-d") == 0) {
            if ((val == NULL) || !tcp_client_parse_byte(val, &cfg->byte)) {
                goto usage;
            }
            i++;
        } else if (strcmp(arg, "-l") == 0) {
            int n;
            if (val == NULL) {
                goto usage;
            }
            n = atoi(val);
            if (n < 1) {
                goto usage;
            }
            if ((uint32_t)n > TCP_MSS) {
                n = TCP_MSS;
                printf("tcpclient: length truncated to %u\n", (unsigned)TCP_MSS);
            }
            cfg->len = (uint16_t)n;
            i++;
        } else if (arg[0] == '-') {
            goto usage;
        } else if (ipstr == NULL) {
            ipstr = arg;
        } else if (portstr == NULL) {
            portstr = arg;
        } else {
            goto usage;
        }
    }

    if (cfg->len > TCP_MSS) {
        cfg->len = TCP_MSS;
    }

    if ((ipstr == NULL) || (portstr == NULL)) {
        goto usage;
    }
    if (ipaddr_aton(ipstr, &cfg->addr) == 0) {
        printf("tcpclient: bad address \"%s\"\n", ipstr);
        return -1;
    }
    {
        int p = atoi(portstr);
        if ((p < 1) || (p > 65535)) {
            printf("tcpclient: bad port \"%s\"\n", portstr);
            return -1;
        }
        cfg->port = (uint16_t)p;
    }
    return 0;

usage:
    printf("usage: tcpclient %s\n", tcp_client_cmd_helper());
    return -1;
}

const char *tcp_client_cmd_helper(void)
{
    return "[-I <if>] [-t <sec>] [-d <HH>] [-l <n>] <ip> <port>";
}

/* ------------------------------------------------------------------ */
/* raw API (NO_SYS): a state machine driven by tcp_poll()              */
/* ------------------------------------------------------------------ */

typedef struct {
    tcp_client_cfg_t cfg;
    uint8_t         *buf;        /* TCP_MSS, used for the payload and RX */
    struct tcp_pcb  *pcb;
    bool             connected;
    bool             got_data;
    const char      *reason;     /* message printed by the err callback */
} tcp_client_raw_t;

static tcp_client_raw_t *s_raw;

static void tcp_client_raw_release(void)
{
    tcp_client_raw_t *r = s_raw;

    if (r == NULL) {
        return;
    }
    s_raw = NULL;
    if (r->buf != NULL) {
        mem_free(r->buf);
    }
    mem_free(r);
    s_busy = false;
}

/* Close the pcb and free the session, detaching every callback first so no
 * later event can reach the freed state. */
static void tcp_client_raw_finish(struct tcp_pcb *pcb)
{
    tcp_poll(pcb, NULL, 0);
    tcp_recv(pcb, NULL);
    tcp_arg(pcb, NULL);
    tcp_err(pcb, NULL);
    tcp_close(pcb);
    tcp_client_raw_release();
}

static err_t tcp_client_raw_connected(void *arg, struct tcp_pcb *pcb, err_t err)
{
    tcp_client_raw_t *r = (tcp_client_raw_t *)arg;
    (void)err;

    printf("connected\n");
    r->connected = true;

    if (tcp_write(pcb, r->buf, r->cfg.len, TCP_WRITE_FLAG_COPY) != ERR_OK) {
        printf("tcpclient: send failed\n");
        tcp_client_raw_finish(pcb);
        return ERR_OK;
    }
    tcp_output(pcb);
    printf("send %u bytes:\n", (unsigned)r->cfg.len);
    tcp_client_hex_dump(r->buf, r->cfg.len);
    return ERR_OK;
}

static err_t tcp_client_raw_recv(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err)
{
    tcp_client_raw_t *r = (tcp_client_raw_t *)arg;
    (void)err;

    if (p == NULL) {
        printf("peer closed\n");
        tcp_client_raw_finish(pcb);
        return ERR_OK;
    }

    {
        u16_t total = p->tot_len;
        if (total > TCP_MSS) {
            total = TCP_MSS;
        }
        pbuf_copy_partial(p, r->buf, total, 0);
        r->got_data = true;
        printf("recv %u bytes:\n", (unsigned)total);
        tcp_client_hex_dump(r->buf, total);
    }
    tcp_recved(pcb, p->tot_len);
    pbuf_free(p);
    return ERR_OK;
}

/* tcp_poll() fires every (interval x 500ms): used as the overall deadline for
 * connect + send + receive, without spending a sys_timeout. */
static err_t tcp_client_raw_poll(void *arg, struct tcp_pcb *pcb)
{
    tcp_client_raw_t *r = (tcp_client_raw_t *)arg;

    if (!r->connected) {
        r->reason = "connect timeout";
        tcp_abort(pcb);           /* frees the pcb, calls raw_err */
        return ERR_ABRT;
    }

    if (r->got_data) {
        printf("done\n");
    } else {
        printf("recv timeout (%us)\n", (unsigned)r->cfg.timeout_s);
    }
    tcp_client_raw_finish(pcb);
    return ERR_OK;
}

static void tcp_client_raw_err(void *arg, err_t err)
{
    tcp_client_raw_t *r = (tcp_client_raw_t *)arg;
    (void)err;

    printf("tcpclient: %s\n",
           ((r != NULL) && (r->reason != NULL)) ? r->reason : "connect failed");
    tcp_client_raw_release();
}

int32_t tcp_client_cmd_raw(int32_t argc, char **argv)
{
    tcp_client_raw_t *r;
    struct tcp_pcb *pcb;
    uint16_t i;
    u8_t interval;

    if (s_busy) {
        printf("tcpclient: busy\n");
        return -1;
    }

    r = (tcp_client_raw_t *)mem_malloc(sizeof(*r));
    if (r == NULL) {
        printf("tcpclient: out of memory\n");
        return -1;
    }
    memset(r, 0, sizeof(*r));

    if (tcp_client_parse(argc, argv, &r->cfg) != 0) {
        mem_free(r);
        return -1;
    }

    r->buf = (uint8_t *)mem_malloc(TCP_MSS);
    if (r->buf == NULL) {
        printf("tcpclient: out of memory\n");
        mem_free(r);
        return -1;
    }
    for (i = 0; i < r->cfg.len; i++) {
        r->buf[i] = r->cfg.byte;
    }

    pcb = tcp_new();
    if (pcb == NULL) {
        printf("tcpclient: tcp_new failed\n");
        mem_free(r->buf);
        mem_free(r);
        return -1;
    }
    r->pcb = pcb;

    /* Pin the egress netif; the source address is taken from it. */
    if (r->cfg.netif != NULL) {
        tcp_bind_netif(pcb, r->cfg.netif);
    }

    s_raw = r;
    tcp_arg(pcb, r);
    tcp_recv(pcb, tcp_client_raw_recv);
    tcp_err(pcb, tcp_client_raw_err);

    /* tcp_poll() interval is in units of TCP_SLOW_INTERVAL (500ms). */
    interval = (u8_t)((r->cfg.timeout_s > 127U) ? 255U : (r->cfg.timeout_s * 2U));
    tcp_poll(pcb, tcp_client_raw_poll, interval);

    printf("tcpclient: connecting %s %u ...\n",
           ipaddr_ntoa(&r->cfg.addr), (unsigned)r->cfg.port);

    s_busy = true;
    if (tcp_connect(pcb, &r->cfg.addr, r->cfg.port, tcp_client_raw_connected) != ERR_OK) {
        /* tcp_abort() frees the pcb and invokes tcp_client_raw_err(), which
         * prints the failure and releases the session. */
        tcp_abort(pcb);
        return -1;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* netconn API: the transfer runs in its own thread                    */
/* ------------------------------------------------------------------ */

#if LWIP_NETCONN
static void tcp_client_conn_thread(void *arg)
{
    tcp_client_cfg_t *cfg = (tcp_client_cfg_t *)arg;
    struct netconn *conn;
    struct netbuf *buf;
    uint8_t *tx = NULL;
    uint8_t *rx = NULL;
    err_t err;
    uint16_t i;
    bool got_data = false;

    conn = netconn_new(NETCONN_TCP);
    if (conn == NULL) {
        printf("tcpclient: netconn_new failed\n");
        goto out;
    }

    /* Pin the egress netif; the source address is taken from it. */
    if ((cfg->netif != NULL) &&
        (netconn_bind_if(conn, netif_get_index(cfg->netif)) != ERR_OK)) {
        printf("tcpclient: bind to device failed\n");
        goto out_del;
    }

    if (netconn_connect(conn, &cfg->addr, cfg->port) != ERR_OK) {
        printf("tcpclient: connect failed\n");
        goto out_del;
    }
    printf("connected\n");

    tx = (uint8_t *)mem_malloc(cfg->len);
    rx = (uint8_t *)mem_malloc(TCP_MSS);
    if ((tx == NULL) || (rx == NULL)) {
        printf("tcpclient: out of memory\n");
        goto out_del;
    }
    for (i = 0; i < cfg->len; i++) {
        tx[i] = cfg->byte;
    }

    if (netconn_write(conn, tx, cfg->len, NETCONN_COPY) != ERR_OK) {
        printf("tcpclient: send failed\n");
        goto out_del;
    }
    printf("send %u bytes:\n", (unsigned)cfg->len);
    tcp_client_hex_dump(tx, cfg->len);

    netconn_set_recvtimeout(conn, (int)cfg->timeout_s * 1000);
    for (;;) {
        err = netconn_recv(conn, &buf);
        if (err == ERR_OK) {
            u16_t n = netbuf_copy(buf, rx, TCP_MSS);
            got_data = true;
            printf("recv %u bytes:\n", (unsigned)n);
            tcp_client_hex_dump(rx, n);
            netbuf_delete(buf);
        } else if (err == ERR_TIMEOUT) {
            if (got_data) {
                printf("done\n");
            } else {
                printf("recv timeout (%us)\n", (unsigned)cfg->timeout_s);
            }
            break;
        } else {
            printf("peer closed\n");
            break;
        }
    }

out_del:
    netconn_close(conn);
    netconn_delete(conn);
out:
    if (tx != NULL) {
        mem_free(tx);
    }
    if (rx != NULL) {
        mem_free(rx);
    }
    mem_free(cfg);
    s_busy = false;
}

int32_t tcp_client_cmd_conn(int32_t argc, char **argv)
{
    tcp_client_cfg_t *cfg;

    if (s_busy) {
        printf("tcpclient: busy\n");
        return -1;
    }
    cfg = (tcp_client_cfg_t *)mem_malloc(sizeof(*cfg));
    if (cfg == NULL) {
        printf("tcpclient: out of memory\n");
        return -1;
    }
    if (tcp_client_parse(argc, argv, cfg) != 0) {
        mem_free(cfg);
        return -1;
    }

    s_busy = true;
    printf("tcpclient: connecting %s %u ...\n",
           ipaddr_ntoa(&cfg->addr), (unsigned)cfg->port);
    sys_thread_new("tcpcli", tcp_client_conn_thread, cfg,
                         CONFIG_TCP_CLIENT_THREAD_STACKSIZE, CONFIG_TCP_CLIENT_THREAD_PRIO);
    return 0;
}
#endif /* LWIP_NETCONN */

/* ------------------------------------------------------------------ */
/* socket API: the transfer runs in its own thread                     */
/* ------------------------------------------------------------------ */

#if LWIP_SOCKET
/* SO_BINDTODEVICE pins the egress netif: binding the source address alone
 * leaves ip4_route() free to pick another netif for the destination. */
static bool tcp_client_bind_device(int fd, const struct netif *netif)
{
    struct ifreq ifr;
    char name[NETIF_NAMESIZE];

    if (netif == NULL) {
        return true;
    }
    if (netif_index_to_name(netif_get_index(netif), name) == NULL) {
        return false;
    }
    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, name, sizeof(ifr.ifr_name) - 1U);
    return setsockopt(fd, SOL_SOCKET, SO_BINDTODEVICE, &ifr, sizeof(ifr)) == 0;
}

static void tcp_client_socket_thread(void *arg)
{
    tcp_client_cfg_t *cfg = (tcp_client_cfg_t *)arg;
    struct sockaddr_in dst;
    struct timeval tv;
    uint8_t *tx = NULL;
    uint8_t *rx = NULL;
    int fd = -1;
    int i;
    int n;
    int sent;
    bool got_data = false;

    fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        printf("tcpclient: socket failed\n");
        goto out;
    }

    /* Pin the egress netif; the source address is taken from it. */
    if (!tcp_client_bind_device(fd, cfg->netif)) {
        printf("tcpclient: bind to device failed\n");
        goto out;
    }

    memset(&dst, 0, sizeof(dst));
    dst.sin_family = AF_INET;
    dst.sin_port = htons(cfg->port);
    dst.sin_addr.s_addr = ip_2_ip4(&cfg->addr)->addr;

    if (connect(fd, (struct sockaddr *)&dst, sizeof(dst)) < 0) {
        printf("tcpclient: connect failed\n");
        goto out;
    }
    printf("connected\n");

    tx = (uint8_t *)mem_malloc(cfg->len);
    rx = (uint8_t *)mem_malloc(TCP_MSS);
    if ((tx == NULL) || (rx == NULL)) {
        printf("tcpclient: out of memory\n");
        goto out;
    }
    for (i = 0; i < (int)cfg->len; i++) {
        tx[i] = cfg->byte;
    }

    sent = 0;
    while (sent < (int)cfg->len) {
        n = send(fd, tx + sent, (int)cfg->len - sent, 0);
        if (n <= 0) {
            break;
        }
        sent += n;
    }
    printf("send %u bytes:\n", (unsigned)cfg->len);
    tcp_client_hex_dump(tx, cfg->len);

    tv.tv_sec = (time_t)cfg->timeout_s;
    tv.tv_usec = 0;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    for (;;) {
        n = recv(fd, rx, TCP_MSS, 0);
        if (n > 0) {
            got_data = true;
            printf("recv %d bytes:\n", n);
            tcp_client_hex_dump(rx, (uint16_t)n);
        } else if (n == 0) {
            printf("peer closed\n");
            break;
        } else {
            if (got_data) {
                printf("done\n");
            } else {
                printf("recv timeout (%us)\n", (unsigned)cfg->timeout_s);
            }
            break;
        }
    }

out:
    if (fd >= 0) {
        closesocket(fd);
    }
    if (tx != NULL) {
        mem_free(tx);
    }
    if (rx != NULL) {
        mem_free(rx);
    }
    mem_free(cfg);
    s_busy = false;
}

int32_t tcp_client_cmd_socket(int32_t argc, char **argv)
{
    tcp_client_cfg_t *cfg;

    if (s_busy) {
        printf("tcpclient: busy\n");
        return -1;
    }
    cfg = (tcp_client_cfg_t *)mem_malloc(sizeof(*cfg));
    if (cfg == NULL) {
        printf("tcpclient: out of memory\n");
        return -1;
    }
    if (tcp_client_parse(argc, argv, cfg) != 0) {
        mem_free(cfg);
        return -1;
    }

    s_busy = true;
    printf("tcpclient: connecting %s %u ...\n",
           ipaddr_ntoa(&cfg->addr), (unsigned)cfg->port);
    sys_thread_new("tcpcli", tcp_client_socket_thread, cfg,
                         CONFIG_TCP_CLIENT_THREAD_STACKSIZE, CONFIG_TCP_CLIENT_THREAD_PRIO);
    return 0;
}
#endif /* LWIP_SOCKET */
