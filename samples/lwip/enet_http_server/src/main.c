/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include <stdio.h>

#include "board.h"
#include "hpm_ethernetif.h"
#include "lwip/init.h"
#include "lwip/apps/httpd.h"

#include "lwip_conf.h"

int main(void)
{
    board_init();
    lwip_init();

    lwip_conf_status_register();
    if (lwip_conf_init_all() != 0) {
        printf("enet_http_server: netif init failed\n");
        for (;;) {
        }
    }

    httpd_init();
    printf("enet_http_server: http server started\n");

    /* NO_SYS: poll the ENET event loop, which also runs the lwIP timers. */
    for (;;) {
        hpm_lwip_enet_event_handle_loop();
    }
}
