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

#include "ping.h"

#include "lwip/opt.h"
#include "lwip/mem.h"
#include "lwip/pbuf.h"
#include "lwip/raw.h"
#include "lwip/icmp.h"
#include "lwip/sys.h"
#include "lwip/timeouts.h"
#include "lwip/prot/ip.h"
#include "lwip/prot/ip4.h"

#if LWIP_NETCONN
#include "lwip/api.h"
#endif
#if LWIP_SOCKET
#include "lwip/sockets.h"
#include "lwip/inet.h"
#if LWIP_DNS
#include "lwip/netdb.h"
#endif
#endif
#if LWIP_DNS
#include "lwip/dns.h"
#endif

#define PING_ID_BASE              (0x5A00U)               /* + a rotating index */
#define PING_ICMP_HDR_SIZE        ((u16_t)sizeof(struct icmp_echo_hdr))
#define PING_TICK_MS              (20U)                    /* raw engine poll period */

/* Critical-error logging only; per-request results go to the callback. */
#define PING_ELOG(fmt, ...)       printf("ping: " fmt, ##__VA_ARGS__)

typedef enum {
    PING_STATE_WAIT_DUE = 0,   /* nothing outstanding, waiting to send the next */
    PING_STATE_WAIT_REPLY,     /* request sent, waiting for the reply / timeout */
} ping_state_t;

/* Private: only a pointer to this is ever exposed through ping_session_t. */
struct ping_session {
    struct ping_session *next;

    /* configuration */
    struct netif *netif;               /* NULL = bind any / let the stack route */
    ip_addr_t     target;
    uint32_t      interval_ms;
    uint32_t      repeat;              /* 0 = until ping_stop() */
    ping_cb_t     cb;
    void         *arg;

    /* shared runtime */
    uint16_t      id;
    uint16_t      payload_size;        /* ICMP payload bytes, MTU-clamped */
    uint32_t      seq;                 /* requests sent so far */
    uint32_t      sent;
    uint32_t      received;
    uint32_t      lost;
    uint32_t      start_ms;            /* session start, for the summary */
    uint32_t      rtt_sum;             /* cumulative RTT statistics */
    uint64_t      rtt_sum2;
    uint32_t      rtt_min;
    uint32_t      rtt_max;
    volatile bool stop;

    /* raw engine */
    struct raw_pcb *raw_pcb;
    ping_state_t   state;
    uint32_t       send_ms;
    uint32_t       reply_ms;
    uint8_t        reply_ttl;
    uint16_t       seq_inflight;
    volatile bool  reply_ok;

    /* conn / socket engines */
    struct netconn *conn;
    int             fd;
};

static struct ping_session *s_ping_list;
static uint16_t             s_ping_id;

int ping_stop(ping_session_t *session);

/* ------------------------------------------------------------------ */
/* shared helpers                                                     */
/* ------------------------------------------------------------------ */

/* Fill an ICMP echo request. chksum stays 0: the enet TX checksum offload
 * inserts it (see hpm_ethernetif.c CIC = IP_PSEUDOHEADER). */
static void ping_build_echo(uint8_t *buf, u16_t len, uint16_t id, uint16_t seq)
{
    struct icmp_echo_hdr *iecho = (struct icmp_echo_hdr *)buf;
    uint8_t *data = buf + sizeof(struct icmp_echo_hdr);
    u16_t data_len = (u16_t)(len - sizeof(struct icmp_echo_hdr));
    u16_t i;

    iecho->type   = ICMP_ECHO;
    iecho->code   = 0;
    iecho->chksum = 0;
    iecho->id     = lwip_htons(id);
    iecho->seqno  = lwip_htons(seq);

    for (i = 0; i < data_len; i++) {
        data[i] = (uint8_t)i;
    }
}

/* Does this packet start with an IP header followed by our echo reply?
 * Both the raw socket and the netconn raw path deliver the IP header too.
 * On a match, *ttl_out gets the reply's TTL. */
static bool ping_parse_reply(const uint8_t *pkt, u16_t len, uint16_t id, uint16_t seq,
                             uint8_t *ttl_out)
{
    const struct ip_hdr *iph;
    const struct icmp_echo_hdr *iecho;
    uint16_t hl;

    if (len < (u16_t)(sizeof(struct ip_hdr) + sizeof(struct icmp_echo_hdr))) {
        return false;
    }
    iph = (const struct ip_hdr *)pkt;
    hl = (uint16_t)(IPH_HL(iph) * 4U);
    if (((uint32_t)hl + sizeof(struct icmp_echo_hdr)) > len) {
        return false;
    }
    iecho = (const struct icmp_echo_hdr *)(pkt + hl);

    if ((ICMPH_TYPE(iecho) != ICMP_ER) ||
        (iecho->id != lwip_htons(id)) ||
        (iecho->seqno != lwip_htons(seq))) {
        return false;
    }
    if (ttl_out != NULL) {
        *ttl_out = IPH_TTL(iph);
    }
    return true;
}

/* Integer square root, for the mdev statistic. */
static uint32_t ping_isqrt(uint64_t v)
{
    uint64_t x = v;
    uint64_t y = (x + 1U) / 2U;

    if (v == 0U) {
        return 0U;
    }
    while (y < x) {
        x = y;
        y = (x + v / x) / 2U;
    }
    return (uint32_t)x;
}

static void ping_report(struct ping_session *s, ping_event_t event, uint32_t rtt_ms)
{
    ping_result_t r;

    if (s->cb == NULL) {
        return;
    }

    if (event == PING_EVENT_REPLY) {
        if ((s->received <= 1U) || (rtt_ms < s->rtt_min)) {
            s->rtt_min = rtt_ms;
        }
        if (rtt_ms > s->rtt_max) {
            s->rtt_max = rtt_ms;
        }
        s->rtt_sum += rtt_ms;
        s->rtt_sum2 += (uint64_t)rtt_ms * (uint64_t)rtt_ms;
    }

    r.event    = event;
    r.seq      = (uint16_t)s->seq;
    ip_addr_copy(r.addr, s->target);
    r.data_len = s->payload_size;
    r.rtt_ms   = rtt_ms;
    r.ttl      = s->reply_ttl;
    r.sent     = s->sent;
    r.received = s->received;
    r.lost     = s->lost;
    r.rtt_min  = s->rtt_min;
    r.rtt_max  = s->rtt_max;
    if (s->received > 0U) {
        uint64_t avg = s->rtt_sum / s->received;
        uint64_t mean2 = s->rtt_sum2 / s->received;
        uint64_t var = (mean2 > avg * avg) ? (mean2 - avg * avg) : 0U;
        r.rtt_avg  = (uint32_t)avg;
        r.rtt_mdev = ping_isqrt(var);
    } else {
        r.rtt_avg  = 0U;
        r.rtt_mdev = 0U;
    }
    r.elapsed_ms = (event == PING_EVENT_FINISHED) ? (sys_now() - s->start_ms) : 0U;

    s->cb(&r, s->arg);
}

static void ping_free(struct ping_session *s)
{
    struct ping_session **pp;
    SYS_ARCH_DECL_PROTECT(lev);

    SYS_ARCH_PROTECT(lev);
    for (pp = &s_ping_list; *pp != NULL; pp = &(*pp)->next) {
        if (*pp == s) {
            *pp = s->next;
            break;
        }
    }
    SYS_ARCH_UNPROTECT(lev);

    /* Raw engine: release the raw PCB (only this engine allocates one). */
    if (s->raw_pcb != NULL) {
        raw_remove(s->raw_pcb);
        s->raw_pcb = NULL;
    }

    mem_free(s);
}

/* Common start path: validate, allocate and initialise a fresh session.
 * netif may be NULL (bind any). Payload size is clamped to what the MTU allows. */
static struct ping_session *ping_prepare(struct netif *netif, const ip_addr_t *target,
                                         uint16_t data_len,
                                         uint32_t interval_ms, uint32_t repeat,
                                         ping_cb_t cb, void *arg)
{
    struct ping_session *s;
    uint32_t mtu = 1500U;
    uint32_t max_len;
    uint32_t want;

    if ((target == NULL) || (cb == NULL)) {
        return NULL;
    }

    if (netif != NULL) {
        mtu = netif->mtu;
    } else if (netif_default != NULL) {
        mtu = netif_default->mtu;
    }
    if (mtu <= (IP_HLEN + PING_ICMP_HDR_SIZE)) {
        return NULL;   /* MTU too small to carry even the headers */
    }
    max_len = mtu - IP_HLEN - PING_ICMP_HDR_SIZE;
    want = (data_len != 0U) ? data_len : (uint32_t)CONFIG_PING_DATA_SIZE;
    if (want > max_len) {
        want = max_len;   /* too large: fall back to the maximum */
    }

    s = (struct ping_session *)mem_malloc(sizeof(*s));
    if (s == NULL) {
        return NULL;
    }
    memset(s, 0, sizeof(*s));

    s->netif        = netif;
    ip_addr_copy(s->target, *target);
    s->payload_size = (uint16_t)want;
    s->interval_ms  = (interval_ms != 0U) ? interval_ms : CONFIG_PING_INTERVAL_MS;
    s->repeat       = repeat;
    s->cb           = cb;
    s->arg          = arg;
    s->start_ms     = sys_now();

    /* Publish into the session list under protection: the engines unlink from
     * their own threads/timers, so this must be serialised with them. */
    SYS_ARCH_DECL_PROTECT(lev);
    SYS_ARCH_PROTECT(lev);
    s->id       = (uint16_t)(PING_ID_BASE + (s_ping_id++ & 0xFFU));
    s->next     = s_ping_list;
    s_ping_list = s;
    SYS_ARCH_UNPROTECT(lev);

    return s;
}

/* ------------------------------------------------------------------ */
/* raw API engine (lwIP timer driven)                                 */
/* ------------------------------------------------------------------ */

static u8_t ping_raw_recv(void *arg, struct raw_pcb *pcb, struct pbuf *p, const ip_addr_t *addr)
{
    struct ping_session *s = (struct ping_session *)arg;

    (void)pcb;
    (void)addr;

    /* p->payload sits on the IP header; latch only, the state machine acts. */
    if (ping_parse_reply((const uint8_t *)p->payload, p->len, s->id, s->seq_inflight, &s->reply_ttl)) {
        s->reply_ms = sys_now();
        s->reply_ok = true;
        pbuf_free(p);
        return 1;   /* ate the packet */
    }
    return 0;       /* not ours, keep it */
}

static int ping_raw_send(struct ping_session *s)
{
    u16_t icmp_len = (u16_t)(s->payload_size + PING_ICMP_HDR_SIZE);
    struct pbuf *p = pbuf_alloc(PBUF_IP, icmp_len, PBUF_RAM);
    err_t err;

    if (p == NULL) {
        return -1;
    }
    if ((p->len != p->tot_len) || (p->next != NULL)) {
        pbuf_free(p);
        return -1;
    }
    ping_build_echo((uint8_t *)p->payload, icmp_len, s->id, (uint16_t)s->seq);

    err = raw_sendto(s->raw_pcb, p, &s->target);
    pbuf_free(p);   /* raw_sendto does not free the caller's pbuf */

    if (err != ERR_OK) {
        return -1;
    }
    s->seq_inflight = (uint16_t)s->seq;
    s->reply_ok     = false;
    return 0;
}

static void ping_raw_tick(void *arg)
{
    struct ping_session *s = (struct ping_session *)arg;
    uint32_t now;
    uint32_t due;

    if (s->stop) {
        ping_free(s);
        return;
    }
    now = sys_now();

    if (s->state == PING_STATE_WAIT_REPLY) {
        if (s->reply_ok) {
            s->received++;
            ping_report(s, PING_EVENT_REPLY, s->reply_ms - s->send_ms);
            s->state = PING_STATE_WAIT_DUE;
        } else if ((now - s->send_ms) >= s->interval_ms) {
            s->lost++;
            ping_report(s, PING_EVENT_TIMEOUT, 0);
            s->state = PING_STATE_WAIT_DUE;
        } else {
            sys_timeout(PING_TICK_MS, ping_raw_tick, s);
            return;
        }
    }

    if ((s->repeat != 0U) && (s->seq >= s->repeat)) {
        ping_report(s, PING_EVENT_FINISHED, 0);
        ping_free(s);
        return;
    }

    due = (s->sent == 0U) ? now : (s->send_ms + s->interval_ms);
    if ((int32_t)(now - due) < 0) {
        sys_timeout(due - now, ping_raw_tick, s);
        return;
    }

    s->seq++;
    s->sent++;
    s->send_ms = now;
    if (ping_raw_send(s) != 0) {
        s->lost++;
        ping_report(s, PING_EVENT_SEND_ERROR, 0);
        s->state = PING_STATE_WAIT_DUE;
    } else {
        s->state = PING_STATE_WAIT_REPLY;
    }
    sys_timeout(PING_TICK_MS, ping_raw_tick, s);
}

ping_session_t *ping_start_raw(struct netif *netif, const ip_addr_t *target,
                               uint16_t data_len,
                               uint32_t interval_ms, uint32_t repeat,
                               ping_cb_t cb, void *arg)
{
    struct ping_session *s = ping_prepare(netif, target, data_len, interval_ms, repeat, cb, arg);

    if (s == NULL) {
        return NULL;
    }

    s->raw_pcb = raw_new(IP_PROTO_ICMP);
    if (s->raw_pcb == NULL) {
        PING_ELOG("raw_new(ICMP) failed\n");
        ping_free(s);
        return NULL;
    }
    raw_recv(s->raw_pcb, ping_raw_recv, s);
    /* Pin the egress netif; the source address is taken from it. */
    raw_bind_netif(s->raw_pcb, netif);

    s->state = PING_STATE_WAIT_DUE;
    sys_timeout(PING_TICK_MS, ping_raw_tick, s);
    return (ping_session_t *)s;
}

/* ------------------------------------------------------------------ */
/* netconn API engine (thread)                                        */
/* ------------------------------------------------------------------ */

#if LWIP_NETCONN || LWIP_SOCKET
/* Space consecutive requests by interval_ms (the reply window is the same). */
static void ping_wait_next(struct ping_session *s)
{
    uint32_t now;
    uint32_t due;

    if (s->sent == 0U) {
        return;
    }
    due = s->send_ms + s->interval_ms;
    now = sys_now();
    if ((int32_t)(now - due) < 0) {
        sys_msleep(due - now);
    }
}
#endif

#if LWIP_NETCONN
static void ping_conn_thread(void *arg)
{
    struct ping_session *s = (struct ping_session *)arg;
    u16_t icmp_len = (u16_t)(s->payload_size + PING_ICMP_HDR_SIZE);

    s->conn = netconn_new_with_proto_and_callback(NETCONN_RAW, IP_PROTO_ICMP, NULL);
    if (s->conn == NULL) {
        PING_ELOG("netconn_new(RAW) failed\n");
        ping_free(s);
        return;
    }
    /* Pin the egress netif; the source address is taken from it. */
    if ((s->netif != NULL) &&
        (netconn_bind_if(s->conn, netif_get_index(s->netif)) != ERR_OK)) {
        PING_ELOG("bind to device failed\n");
        netconn_delete(s->conn);
        ping_free(s);
        return;
    }

    while (!s->stop) {
        struct netbuf *nb;
        void *data;
        u16_t len;
        uint32_t t0;
        bool done = false;

        if ((s->repeat != 0U) && (s->seq >= s->repeat)) {
            break;
        }

        ping_wait_next(s);

        nb = netbuf_new();
        if ((nb == NULL) || (netbuf_alloc(nb, icmp_len) == NULL)) {
            PING_ELOG("netbuf alloc failed\n");
            if (nb != NULL) {
                netbuf_delete(nb);
            }
            break;
        }
        netbuf_data(nb, &data, &len);
        s->seq++;
        s->sent++;
        ping_build_echo((uint8_t *)data, icmp_len, s->id, (uint16_t)s->seq);
        t0 = sys_now();
        s->send_ms = t0;
        s->seq_inflight = (uint16_t)s->seq;

        if (netconn_sendto(s->conn, nb, &s->target, 0) != ERR_OK) {
            netbuf_delete(nb);
            s->lost++;
            ping_report(s, PING_EVENT_SEND_ERROR, 0);
            continue;
        }
        netbuf_delete(nb);

        /* Wait for our reply within the interval window. */
        while (!s->stop) {
            struct netbuf *rb = NULL;
            uint32_t now = sys_now();
            int remaining = (int)(s->send_ms + s->interval_ms) - (int)now;

            if (remaining <= 0) {
                break;
            }
            netconn_set_recvtimeout(s->conn, remaining);
            if (netconn_recv(s->conn, &rb) != ERR_OK) {
                break;
            }
            if (ping_parse_reply((const uint8_t *)rb->p->payload, rb->p->len, s->id, s->seq_inflight, &s->reply_ttl)) {
                s->received++;
                ping_report(s, PING_EVENT_REPLY, sys_now() - t0);
                done = true;
                netbuf_delete(rb);
                break;
            }
            netbuf_delete(rb);
        }
        if (!done && !s->stop) {
            s->lost++;
            ping_report(s, PING_EVENT_TIMEOUT, 0);
        }
    }

    netconn_close(s->conn);
    netconn_delete(s->conn);
    if (!s->stop) {
        ping_report(s, PING_EVENT_FINISHED, 0);
    }
    ping_free(s);
}

ping_session_t *ping_start_conn(struct netif *netif, const ip_addr_t *target,
                                uint16_t data_len,
                                uint32_t interval_ms, uint32_t repeat,
                                ping_cb_t cb, void *arg)
{
    struct ping_session *s = ping_prepare(netif, target, data_len, interval_ms, repeat, cb, arg);

    if (s == NULL) {
        return NULL;
    }
    s->send_ms = sys_now();   /* used by the reply window below */
    sys_thread_new("ping_conn", ping_conn_thread, s, CONFIG_PING_THREAD_STACKSIZE, CONFIG_PING_THREAD_PRIO);
    return (ping_session_t *)s;
}
#endif /* LWIP_NETCONN */

/* ------------------------------------------------------------------ */
/* socket API engine (thread)                                         */
/* ------------------------------------------------------------------ */

#if LWIP_SOCKET
/* SO_BINDTODEVICE pins the egress netif: binding the source address alone
 * leaves ip4_route() free to pick another netif for the destination. */
static bool ping_bind_device(int fd, const struct netif *netif)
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
    return lwip_setsockopt(fd, SOL_SOCKET, SO_BINDTODEVICE, &ifr, sizeof(ifr)) == 0;
}

static void ping_socket_thread(void *arg)
{
    struct ping_session *s = (struct ping_session *)arg;
    struct sockaddr_in to;      /* destination, for lwip_sendto() */
    u16_t icmp_len = (u16_t)(s->payload_size + PING_ICMP_HDR_SIZE);
    u16_t buf_len = (u16_t)(IP_HLEN + icmp_len);   /* the reply carries the IP header */
    uint8_t *pkt;

    s->fd = lwip_socket(AF_INET, SOCK_RAW, IP_PROTO_ICMP);
    if (s->fd < 0) {
        PING_ELOG("raw socket open failed\n");
        ping_free(s);
        return;
    }

    /* Keep the (up to MTU-sized) packet buffer on the heap. */
    pkt = (uint8_t *)mem_malloc(buf_len);
    if (pkt == NULL) {
        PING_ELOG("ping buffer alloc failed\n");
        lwip_close(s->fd);
        ping_free(s);
        return;
    }

    /* Pin the egress netif; the source address is taken from it. */
    if (!ping_bind_device(s->fd, s->netif)) {
        PING_ELOG("bind to device failed\n");
        mem_free(pkt);
        lwip_close(s->fd);
        ping_free(s);
        return;
    }

    memset(&to, 0, sizeof(to));
    to.sin_family = AF_INET;
    to.sin_addr.s_addr = ip_2_ip4(&s->target)->addr;

    while (!s->stop) {
        uint32_t t0;
        bool done = false;

        if ((s->repeat != 0U) && (s->seq >= s->repeat)) {
            break;
        }

        ping_wait_next(s);

        ping_build_echo(pkt, icmp_len, s->id, (uint16_t)(s->seq + 1));
        t0 = sys_now();
        s->seq++;
        s->sent++;
        s->send_ms = t0;
        s->seq_inflight = (uint16_t)s->seq;

        if (lwip_sendto(s->fd, pkt, icmp_len, 0,
                        (struct sockaddr *)&to, sizeof(to)) < 0) {
            s->lost++;
            ping_report(s, PING_EVENT_SEND_ERROR, 0);
            continue;
        }

        while (!s->stop) {
            struct sockaddr_in from;
            socklen_t fromlen = sizeof(from);
            uint32_t now = sys_now();
            int remaining = (int)(s->send_ms + s->interval_ms) - (int)now;
            struct timeval tv;
            int n;

            if (remaining <= 0) {
                break;
            }
            tv.tv_sec = remaining / 1000;
            tv.tv_usec = (remaining % 1000) * 1000;
            lwip_setsockopt(s->fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

            n = lwip_recvfrom(s->fd, pkt, buf_len, 0,
                              (struct sockaddr *)&from, &fromlen);
            if (n <= 0) {
                break;
            }
            if (ping_parse_reply(pkt, (u16_t)n, s->id, s->seq_inflight, &s->reply_ttl)) {
                s->received++;
                ping_report(s, PING_EVENT_REPLY, sys_now() - t0);
                done = true;
                break;
            }
        }
        if (!done && !s->stop) {
            s->lost++;
            ping_report(s, PING_EVENT_TIMEOUT, 0);
        }
    }

    mem_free(pkt);
    lwip_close(s->fd);
    if (!s->stop) {
        ping_report(s, PING_EVENT_FINISHED, 0);
    }
    ping_free(s);
}

ping_session_t *ping_start_socket(struct netif *netif, const ip_addr_t *target,
                                  uint16_t data_len,
                                  uint32_t interval_ms, uint32_t repeat,
                                  ping_cb_t cb, void *arg)
{
    struct ping_session *s = ping_prepare(netif, target, data_len, interval_ms, repeat, cb, arg);

    if (s == NULL) {
        return NULL;
    }
    s->send_ms = sys_now();
    sys_thread_new("ping_sock", ping_socket_thread, s, CONFIG_PING_THREAD_STACKSIZE, CONFIG_PING_THREAD_PRIO);
    return (ping_session_t *)s;
}
#endif /* LWIP_SOCKET */

/* ------------------------------------------------------------------ */
/* stop                                                               */
/* ------------------------------------------------------------------ */

int ping_stop(ping_session_t *session)
{
    struct ping_session *s = (struct ping_session *)session;
    struct ping_session *it;
    SYS_ARCH_DECL_PROTECT(lev);
    int found = -1;

    if (s == NULL) {
        return -1;
    }
    /* Serialise with the engines that unlink in ping_free(): either we set
     * stop before the session is freed, or it is already gone (stale handle). */
    SYS_ARCH_PROTECT(lev);
    for (it = s_ping_list; it != NULL; it = it->next) {
        if (it == s) {
            s->stop = true;
            found = 0;
            break;
        }
    }
    SYS_ARCH_UNPROTECT(lev);

    return found;
}

/* ------------------------------------------------------------------ */
/* default print callback (Linux ping style)                          */
/* ------------------------------------------------------------------ */

void ping_print_cb(const ping_result_t *r, void *arg)
{
    (void)arg;

    /* Header once, on the first request outcome (reply, timeout or error):
     * a run that never gets a reply must still print it, like Linux. */
    if ((r->sent == 1U) && (r->event != PING_EVENT_FINISHED)) {
        printf("PING %s (%s) %u(%u) bytes of data.\n",
               ipaddr_ntoa(&r->addr), ipaddr_ntoa(&r->addr),
               (unsigned)r->data_len, (unsigned)(r->data_len + PING_ICMP_HDR_SIZE));
    }

    switch (r->event) {
    case PING_EVENT_REPLY:
        if (r->rtt_ms > 0U) {
            printf("%u bytes from %s: icmp_seq=%u ttl=%u time=%u ms\n",
                   (unsigned)(r->data_len + PING_ICMP_HDR_SIZE), ipaddr_ntoa(&r->addr),
                   (unsigned)r->seq, (unsigned)r->ttl, (unsigned)r->rtt_ms);
        } else {
            printf("%u bytes from %s: icmp_seq=%u ttl=%u time<1 ms\n",
                   (unsigned)(r->data_len + PING_ICMP_HDR_SIZE), ipaddr_ntoa(&r->addr),
                   (unsigned)r->seq, (unsigned)r->ttl);
        }
        break;

    case PING_EVENT_SEND_ERROR:
        printf("ping: send error, icmp_seq=%u\n", (unsigned)r->seq);
        break;

    case PING_EVENT_FINISHED:
        printf("--- %s ping statistics ---\n", ipaddr_ntoa(&r->addr));
        printf("%u packets transmitted, %u received, %u%% packet loss, time %ums\n",
               (unsigned)r->sent, (unsigned)r->received,
               (unsigned)((r->sent > 0U) ? ((r->lost * 100U) / r->sent) : 0U),
               (unsigned)r->elapsed_ms);
        if (r->received > 0U) {   /* no samples -> no rtt line, like Linux */
            printf("rtt min/avg/max/mdev = %u/%u/%u/%u ms\n",
                   (unsigned)r->rtt_min, (unsigned)r->rtt_avg,
                   (unsigned)r->rtt_max, (unsigned)r->rtt_mdev);
        }
        break;

    case PING_EVENT_TIMEOUT:
        /* Explicit line on timeout (like Windows), not Linux's silence. */
        printf("Request timed out.\n");
        break;

    default:
        break;
    }
}

/* ------------------------------------------------------------------ */
/* shell command layer (no shell dependency)                          */
/* ------------------------------------------------------------------ */

#define PING_CLI_USAGE           "[-c count] [-i interval_s] [-s size] [-I iface] <host>"

typedef enum {
    PING_CLI_RAW = 0,
    PING_CLI_CONN,
    PING_CLI_SOCKET,
} ping_cli_kind_t;

typedef struct {
    struct netif *netif;       /* NULL = let the stack pick (default/any) */
    uint16_t      data_len;    /* 0 = engine default */
    uint32_t      interval_ms;
    uint32_t      repeat;
} ping_cli_cfg_t;

static bool ping_cli_is_number(const char *str)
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

/* Start the engine for an already-resolved address. */
static int ping_cli_launch(ping_cli_kind_t kind, const ping_cli_cfg_t *cfg, const ip_addr_t *addr)
{
    ping_session_t *s = NULL;

    switch (kind) {
#if LWIP_NETCONN
    case PING_CLI_CONN:
        s = ping_start_conn(cfg->netif, addr, cfg->data_len, cfg->interval_ms, cfg->repeat,
                            ping_print_cb, NULL);
        break;
#endif
#if LWIP_SOCKET
    case PING_CLI_SOCKET:
        s = ping_start_socket(cfg->netif, addr, cfg->data_len, cfg->interval_ms, cfg->repeat,
                              ping_print_cb, NULL);
        break;
#endif
    case PING_CLI_RAW:
    default:
        s = ping_start_raw(cfg->netif, addr, cfg->data_len, cfg->interval_ms, cfg->repeat,
                           ping_print_cb, NULL);
        break;
    }

    if (s == NULL) {
        printf("ping: failed to start\n");
        return -1;
    }
    return 0;
}

#if LWIP_DNS && NO_SYS
/* NO_SYS: DNS is asynchronous, remember the request until the callback fires. */
static ping_cli_cfg_t  s_pending_cfg;
static ping_cli_kind_t s_pending_kind;
static bool            s_pending_busy;

static void ping_cli_dns_cb(const char *name, const ip_addr_t *addr, void *arg)
{
    (void)arg;
    if (addr != NULL) {
        ping_cli_launch(s_pending_kind, &s_pending_cfg, addr);
    } else {
        printf("ping: cannot resolve \"%s\"\n", name);
    }
    s_pending_busy = false;
}
#endif /* LWIP_DNS && NO_SYS */

/* Accept a numeric IP or a host name; resolve the latter through DNS. */
static int ping_cli_resolve(ping_cli_kind_t kind, const ping_cli_cfg_t *cfg, const char *host)
{
    ip_addr_t addr;

    if (ipaddr_aton(host, &addr) != 0) {
        return ping_cli_launch(kind, cfg, &addr);
    }

#if !LWIP_DNS
    printf("ping: \"%s\" is not an IP address and DNS is disabled\n", host);
    return -1;
#else
    if (ip_addr_isany(dns_getserver(0))) {
        printf("ping: no DNS server configured\n");
        return -1;
    }

#if NO_SYS
    if (s_pending_busy) {
        printf("ping: a name resolution is already in progress\n");
        return -1;
    }
    s_pending_cfg  = *cfg;
    s_pending_kind = kind;
    s_pending_busy = true;
    {
        err_t err = dns_gethostbyname(host, &addr, ping_cli_dns_cb, NULL);
        if (err == ERR_OK) {                 /* already in the cache */
            s_pending_busy = false;
            return ping_cli_launch(kind, cfg, &addr);
        }
        if (err != ERR_INPROGRESS) {
            s_pending_busy = false;
            printf("ping: cannot resolve \"%s\"\n", host);
            return -1;
        }
    }
    return 0;                                /* launched from the callback */
#else /* !NO_SYS */
#if LWIP_NETCONN
    if (netconn_gethostbyname(host, &addr) != ERR_OK) {
        printf("ping: cannot resolve \"%s\"\n", host);
        return -1;
    }
#elif LWIP_SOCKET
    {
        struct hostent *he = lwip_gethostbyname(host);
        if (he == NULL) {
            printf("ping: cannot resolve \"%s\"\n", host);
            return -1;
        }
        memcpy(&addr, he->h_addr, sizeof(addr));
    }
#else
    printf("ping: DNS resolution unavailable\n");
    return -1;
#endif
    return ping_cli_launch(kind, cfg, &addr);
#endif /* NO_SYS */
#endif /* LWIP_DNS */
}

static int ping_cli_parse(int32_t argc, char **argv, ping_cli_cfg_t *cfg, const char **host)
{
    int32_t i;

    cfg->netif       = NULL;                       /* no -I: let the stack route by destination subnet */
    cfg->data_len    = 0;                          /* engine default */
    cfg->interval_ms = CONFIG_PING_CLI_INTERVAL_S * 1000U;
    cfg->repeat      = CONFIG_PING_CLI_REPEAT;
    *host            = NULL;

    for (i = 1; i < argc; i++) {
        const char *arg = argv[i];

        if ((arg[0] == '-') && (arg[1] != '\0')) {
            const char *val = ((i + 1) < argc) ? argv[i + 1] : NULL;
            int n;

            if (val == NULL) {
                goto usage;
            }
            if (strcmp(arg, "-c") == 0) {
                n = atoi(val);
                if (n < 1) {
                    goto usage;
                }
                cfg->repeat = (uint32_t)n;
            } else if (strcmp(arg, "-i") == 0) {
                n = atoi(val);                     /* seconds, like Linux */
                if (n < 1) {
                    goto usage;
                }
                cfg->interval_ms = (uint32_t)n * 1000U;
            } else if (strcmp(arg, "-s") == 0) {
                n = atoi(val);
                if (n < 1) {
                    goto usage;
                }
                cfg->data_len = (uint16_t)n;
            } else if (strcmp(arg, "-I") == 0) {
                cfg->netif = ping_cli_is_number(val) ? netif_get_by_index((u8_t)atoi(val))
                                                     : netif_find(val);
                if (cfg->netif == NULL) {
                    printf("ping: no such interface \"%s\"\n", val);
                    return -1;
                }
            } else {
                goto usage;
            }
            i++;                                   /* skip the consumed value */
        } else if (*host == NULL) {
            *host = arg;
        } else {
            goto usage;
        }
    }

    if (*host == NULL) {
        goto usage;
    }
    return 0;

usage:
    printf("usage: ping %s\n", PING_CLI_USAGE);
    return -1;
}

static int32_t ping_cmd_common(ping_cli_kind_t kind, int32_t argc, char **argv)
{
    ping_cli_cfg_t cfg;
    const char    *host;

    if (ping_cli_parse(argc, argv, &cfg, &host) != 0) {
        return -1;
    }
    return (ping_cli_resolve(kind, &cfg, host) == 0) ? 0 : -1;
}

const char *ping_cmd_helper(void)
{
    return PING_CLI_USAGE;
}

int32_t ping_cmd_raw(int32_t argc, char **argv)
{
    return ping_cmd_common(PING_CLI_RAW, argc, argv);
}

#if LWIP_NETCONN
int32_t ping_cmd_conn(int32_t argc, char **argv)
{
    return ping_cmd_common(PING_CLI_CONN, argc, argv);
}
#endif /* LWIP_NETCONN */

#if LWIP_SOCKET
int32_t ping_cmd_socket(int32_t argc, char **argv)
{
    return ping_cmd_common(PING_CLI_SOCKET, argc, argv);
}
#endif /* LWIP_SOCKET */
