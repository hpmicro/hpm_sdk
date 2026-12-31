/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include <stdbool.h>
#include <stdio.h>

#include "lwip/tcpip.h"
#include "lwip/netif.h"
#include "lwip/sys.h"
#include "lwip/timeouts.h"

#include "main_task.h"
#include "lwip_conf.h"
#include "ptpd.h"

#define PTPD_PERIOD_MS 10

static void ptpd_timer(void *arg)
{
    static bool started;

    (void)arg;

    if (started) {
        if (netif_is_link_up(netif_default)) {
            ptpd_periodic_handle(sys_now());
        }
    } else if ((netif_default != NULL) && netif_is_link_up(netif_default) &&
               !ip4_addr_isany(netif_ip4_addr(netif_default))) {
        /* ptpd_Init() joins the PTP multicast group: the port must be up and addressed */
        if (ptpd_Init() == 0) {
            started = true;
            printf("enet_ptpd_v2_master: master started\n");
        }
    }

    sys_timeout(PTPD_PERIOD_MS, ptpd_timer, NULL);
}

/* Runs in the tcpip thread: ptpd uses the raw API and its receive queues are
 * filled from that same thread, so the tick must not run in a thread of its own. */
static void ptpd_start(void *arg)
{
    (void)arg;

    sys_timeout(PTPD_PERIOD_MS, ptpd_timer, NULL);
}

static void main_task(void *arg)
{
    (void)arg;

    tcpip_init(NULL, NULL);

    lwip_conf_status_register();
    if (lwip_conf_init_all() != 0) {
        printf("enet_ptpd_v2_master: netif init failed\n");
    }

    tcpip_callback(ptpd_start, NULL);

    for (;;) {
        sys_msleep(1000);
    }
}

void main_task_start(void)
{
    sys_thread_new("ptpd", main_task, NULL, CONFIG_MAIN_TASK_STACK, CONFIG_MAIN_TASK_PRIO);
}
