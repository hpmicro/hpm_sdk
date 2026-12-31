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
#include "lwip/udp.h"
#include "lwip/ip_addr.h"
#include "lwip/netif.h"
#include "lwip/mem.h"
#include "lwip/timeouts.h"
#if LWIP_NETCONN || LWIP_SOCKET
#include "lwip/sys.h"
#endif
#if LWIP_NETCONN
#include "lwip/api.h"
#endif
#if LWIP_SOCKET
#include "lwip/sockets.h"
#endif

#include "udp_client.h"

typedef struct {
    struct netif *netif;      /* NULL = let the stack pick the egress netif and source address */
    uint16_t      len;        /* payload length (<= TCP_MSS) */
    uint8_t       byte;       /* payload byte */
    uint16_t      timeout_s;  /* max wait for a reply */
    uint16_t      port;
    ip_addr_t     addr;
} udp_client_cfg_t;

/* Only one client at a time. */
static volatile bool s_busy;

/* ------------------------------------------------------------------ */
/* helpers                                                             */
/* ------------------------------------------------------------------ */

static bool udp_client_is_number(const char *str)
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

static struct netif *udp_client_find_netif(const char *spec)
{
    return udp_client_is_number(spec) ? netif_get_by_index((u8_t)atoi(spec)) : netif_find(spec);
}

static bool udp_client_parse_byte(const char *str, uint8_t *out)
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

static void udp_client_hex_dump(const uint8_t *data, uint16_t len)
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

static int udp_client_parse(int32_t argc, char **argv, udp_client_cfg_t *cfg)
{
    const char *ipstr = NULL;
    const char *portstr = NULL;
    int32_t i;

    cfg->netif = NULL;
    cfg->len = CONFIG_UDP_CLIENT_DEFAULT_LEN;
    cfg->byte = CONFIG_UDP_CLIENT_DEFAULT_BYTE;
    cfg->timeout_s = CONFIG_UDP_CLIENT_TIMEOUT_S;

    for (i = 1; i < argc; i++) {
        const char *arg = argv[i];
        const char *val = ((i + 1) < argc) ? argv[i + 1] : NULL;

        if (strcmp(arg, "-I") == 0) {
            if (val == NULL) {
                goto usage;
            }
            cfg->netif = udp_client_find_netif(val);
            if (cfg->netif == NULL) {
                printf("udpclient: no such interface \"%s\"\n", val);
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
            if ((val == NULL) || !udp_client_parse_byte(val, &cfg->byte)) {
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
                printf("udpclient: length truncated to %u\n", (unsigned)TCP_MSS);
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
        printf("udpclient: bad address \"%s\"\n", ipstr);
        return -1;
    }
    {
        int p = atoi(portstr);
        if ((p < 1) || (p > 65535)) {
            printf("udpclient: bad port \"%s\"\n", portstr);
            return -1;
        }
        cfg->port = (uint16_t)p;
    }
    return 0;

usage:
    printf("usage: udpclient %s\n", udp_client_cmd_helper());
    return -1;
}

const char *udp_client_cmd_helper(void)
{
    return "[-I <if>] [-t <sec>] [-d <HH>] [-l <n>] <ip> <port>";
}

/* ------------------------------------------------------------------ */
/* raw API (NO_SYS): a sys_timeout() bounds the reply wait             */
/* ------------------------------------------------------------------ */

typedef struct {
    udp_client_cfg_t cfg;
    struct udp_pcb  *pcb;
    bool             got_data;
} udp_client_raw_t;

static void udp_client_raw_recv(void *arg, struct udp_pcb *pcb, struct pbuf *p,
                                const ip_addr_t *addr, u16_t port)
{
    udp_client_raw_t *r = (udp_client_raw_t *)arg;
    (void)pcb;
    (void)addr;
    (void)port;

    if (p != NULL) {
        struct pbuf *q;

        r->got_data = true;
        printf("recv %u bytes:\n", (unsigned)p->tot_len);
        for (q = p; q != NULL; q = q->next) {
            udp_client_hex_dump((const uint8_t *)q->payload, q->len);
        }
        /* the receive callback owns the pbuf */
        pbuf_free(p);
    }
}

/* One-shot deadline: UDP has no pcb poll, so a sys_timeout() ends the wait. */
static void udp_client_raw_timeout(void *arg)
{
    udp_client_raw_t *r = (udp_client_raw_t *)arg;

    if (r->got_data) {
        printf("done\n");
    } else {
        printf("recv timeout (%us)\n", (unsigned)r->cfg.timeout_s);
    }

    udp_remove(r->pcb);
    mem_free(r);
    s_busy = false;
}

int32_t udp_client_cmd_raw(int32_t argc, char **argv)
{
    udp_client_raw_t *r;
    struct udp_pcb *pcb;
    struct pbuf *p;
    err_t err;

    if (s_busy) {
        printf("udpclient: busy\n");
        return -1;
    }

    r = (udp_client_raw_t *)mem_malloc(sizeof(*r));
    if (r == NULL) {
        printf("udpclient: out of memory\n");
        return -1;
    }
    memset(r, 0, sizeof(*r));

    if (udp_client_parse(argc, argv, &r->cfg) != 0) {
        mem_free(r);
        return -1;
    }

    pcb = udp_new();
    if (pcb == NULL) {
        printf("udpclient: udp_new failed\n");
        mem_free(r);
        return -1;
    }

    /* Pin the egress netif; the source address is taken from it. */
    udp_bind_netif(pcb, r->cfg.netif);
    udp_recv(pcb, udp_client_raw_recv, r);
    r->pcb = pcb;

    p = pbuf_alloc(PBUF_TRANSPORT, r->cfg.len, PBUF_RAM);
    if (p == NULL) {
        printf("udpclient: out of memory\n");
        udp_remove(pcb);
        mem_free(r);
        return -1;
    }
    memset(p->payload, r->cfg.byte, r->cfg.len);

    printf("udpclient: sending %u bytes to %s %u ...\n",
           (unsigned)r->cfg.len, ipaddr_ntoa(&r->cfg.addr), (unsigned)r->cfg.port);
    printf("send %u bytes:\n", (unsigned)r->cfg.len);
    udp_client_hex_dump((const uint8_t *)p->payload, r->cfg.len);

    s_busy = true;
    err = udp_sendto(pcb, p, &r->cfg.addr, r->cfg.port);
    pbuf_free(p);   /* the caller keeps ownership of the sent pbuf */
    if (err != ERR_OK) {
        printf("udpclient: send failed\n");
        udp_remove(pcb);
        mem_free(r);
        s_busy = false;
        return -1;
    }

    sys_timeout((u32_t)r->cfg.timeout_s * 1000U, udp_client_raw_timeout, r);
    return 0;
}

/* ------------------------------------------------------------------ */
/* netconn API: the transfer runs in its own thread                    */
/* ------------------------------------------------------------------ */

#if LWIP_NETCONN
static void udp_client_conn_thread(void *arg)
{
    udp_client_cfg_t *cfg = (udp_client_cfg_t *)arg;
    struct netconn *conn;
    struct netbuf *nb;
    struct netbuf *buf;
    uint8_t *tx = NULL;
    uint8_t *rx = NULL;
    err_t err;
    uint16_t i;
    bool got_data = false;

    conn = netconn_new(NETCONN_UDP);
    if (conn == NULL) {
        printf("udpclient: netconn_new failed\n");
        goto out;
    }

    /* Pin the egress netif; the source address is taken from it. */
    if ((cfg->netif != NULL) &&
        (netconn_bind_if(conn, netif_get_index(cfg->netif)) != ERR_OK)) {
        printf("udpclient: bind to device failed\n");
        goto out_del;
    }

    tx = (uint8_t *)mem_malloc(cfg->len);
    rx = (uint8_t *)mem_malloc(TCP_MSS);
    if ((tx == NULL) || (rx == NULL)) {
        printf("udpclient: out of memory\n");
        goto out_del;
    }
    for (i = 0; i < cfg->len; i++) {
        tx[i] = cfg->byte;
    }

    nb = netbuf_new();
    if ((nb == NULL) || (netbuf_ref(nb, tx, cfg->len) != ERR_OK)) {
        if (nb != NULL) {
            netbuf_delete(nb);
        }
        printf("udpclient: out of memory\n");
        goto out_del;
    }
    printf("udpclient: sending %u bytes to %s %u ...\n",
           (unsigned)cfg->len, ipaddr_ntoa(&cfg->addr), (unsigned)cfg->port);
    printf("send %u bytes:\n", (unsigned)cfg->len);
    udp_client_hex_dump(tx, cfg->len);
    err = netconn_sendto(conn, nb, &cfg->addr, cfg->port);
    netbuf_delete(nb);
    if (err != ERR_OK) {
        printf("udpclient: send failed\n");
        goto out_del;
    }

    netconn_set_recvtimeout(conn, (int)cfg->timeout_s * 1000);
    for (;;) {
        err = netconn_recv(conn, &buf);
        if (err == ERR_OK) {
            u16_t n = netbuf_copy(buf, rx, TCP_MSS);
            got_data = true;
            printf("recv %u bytes:\n", (unsigned)n);
            udp_client_hex_dump(rx, n);
            netbuf_delete(buf);
        } else if (err == ERR_TIMEOUT) {
            if (got_data) {
                printf("done\n");
            } else {
                printf("recv timeout (%us)\n", (unsigned)cfg->timeout_s);
            }
            break;
        } else {
            printf("udpclient: recv failed (%d)\n", (int)err);
            break;
        }
    }

out_del:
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

int32_t udp_client_cmd_conn(int32_t argc, char **argv)
{
    udp_client_cfg_t *cfg;

    if (s_busy) {
        printf("udpclient: busy\n");
        return -1;
    }
    cfg = (udp_client_cfg_t *)mem_malloc(sizeof(*cfg));
    if (cfg == NULL) {
        printf("udpclient: out of memory\n");
        return -1;
    }
    if (udp_client_parse(argc, argv, cfg) != 0) {
        mem_free(cfg);
        return -1;
    }

    s_busy = true;
    sys_thread_new("udpcli", udp_client_conn_thread, cfg,
                         CONFIG_UDP_CLIENT_THREAD_STACKSIZE, CONFIG_UDP_CLIENT_THREAD_PRIO);
    return 0;
}
#endif /* LWIP_NETCONN */

/* ------------------------------------------------------------------ */
/* socket API: the transfer runs in its own thread                     */
/* ------------------------------------------------------------------ */

#if LWIP_SOCKET
/* SO_BINDTODEVICE pins the egress netif: binding the source address alone
 * leaves ip4_route() free to pick another netif for the destination. */
static bool udp_client_bind_device(int fd, const struct netif *netif)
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

static void udp_client_socket_thread(void *arg)
{
    udp_client_cfg_t *cfg = (udp_client_cfg_t *)arg;
    struct sockaddr_in dst;
    struct timeval tv;
    uint8_t *tx = NULL;
    uint8_t *rx = NULL;
    int fd = -1;
    int i;
    int n;
    bool got_data = false;

    fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        printf("udpclient: socket failed\n");
        goto out;
    }

    /* Pin the egress netif; the source address is taken from it. */
    if (!udp_client_bind_device(fd, cfg->netif)) {
        printf("udpclient: bind to device failed\n");
        goto out;
    }

    memset(&dst, 0, sizeof(dst));
    dst.sin_family = AF_INET;
    dst.sin_port = htons(cfg->port);
    dst.sin_addr.s_addr = ip_2_ip4(&cfg->addr)->addr;

    tx = (uint8_t *)mem_malloc(cfg->len);
    rx = (uint8_t *)mem_malloc(TCP_MSS);
    if ((tx == NULL) || (rx == NULL)) {
        printf("udpclient: out of memory\n");
        goto out;
    }
    for (i = 0; i < (int)cfg->len; i++) {
        tx[i] = cfg->byte;
    }

    printf("udpclient: sending %u bytes to %s %u ...\n",
           (unsigned)cfg->len, ipaddr_ntoa(&cfg->addr), (unsigned)cfg->port);
    printf("send %u bytes:\n", (unsigned)cfg->len);
    udp_client_hex_dump(tx, cfg->len);
    if (sendto(fd, tx, (int)cfg->len, 0, (struct sockaddr *)&dst, sizeof(dst)) < 0) {
        printf("udpclient: send failed\n");
        goto out;
    }

    tv.tv_sec = (time_t)cfg->timeout_s;
    tv.tv_usec = 0;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    for (;;) {
        struct sockaddr_in from;
        socklen_t fromlen = sizeof(from);

        n = recvfrom(fd, rx, TCP_MSS, 0, (struct sockaddr *)&from, &fromlen);
        if (n > 0) {
            got_data = true;
            printf("recv %d bytes:\n", n);
            udp_client_hex_dump(rx, (uint16_t)n);
        } else if (n == 0) {
            continue;   /* zero-length datagram */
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

int32_t udp_client_cmd_socket(int32_t argc, char **argv)
{
    udp_client_cfg_t *cfg;

    if (s_busy) {
        printf("udpclient: busy\n");
        return -1;
    }
    cfg = (udp_client_cfg_t *)mem_malloc(sizeof(*cfg));
    if (cfg == NULL) {
        printf("udpclient: out of memory\n");
        return -1;
    }
    if (udp_client_parse(argc, argv, cfg) != 0) {
        mem_free(cfg);
        return -1;
    }

    s_busy = true;
    sys_thread_new("udpcli", udp_client_socket_thread, cfg,
                         CONFIG_UDP_CLIENT_THREAD_STACKSIZE, CONFIG_UDP_CLIENT_THREAD_PRIO);
    return 0;
}
#endif /* LWIP_SOCKET */
