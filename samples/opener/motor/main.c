/*
 * Copyright (c) 2024-2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include <stdio.h>
#include "cmsis_os.h"

/*  HPM example includes. */
#include "lwip/init.h"
#include "lwip/tcpip.h"
#include "network.h"
#include "opener.h"
#include "bldc_foc.h"

/*--------------- Tasks Priority -------------*/
#define MAIN_TASK_PRIO      osPriorityLow

void Main_task(void *pvParameters);

static void netif_link_callback(struct netif *netif)
{
    if (netif_is_link_up(netif)) {
        opener_init(netif);
    }
}

void bsp_init(void)
{
    /* Initialize BSP */
    board_init();

    board_init_gpio_pins();

    board_init_led_pins();

    printf("This is an Ethernet/IP demo.\n");
    printf("LwIP Version: %s\n", LWIP_VERSION_STRING);
}

int main(void)
{
    /* Initialize bsp */
    bsp_init();

    osKernelInitialize();
    {
        const osThreadAttr_t main_attr = {
            .name = "Main",
            .stack_size = configMINIMAL_STACK_SIZE * 2U * 4U,
            .priority = MAIN_TASK_PRIO,
        };
        (void)osThreadNew(Main_task, NULL, &main_attr);
    }

    /* Start scheduler */
    osKernelStart();

    /* We should never get here as control is now taken by the scheduler */
    for ( ;; ) {

    }
}

void Main_task(void *pvParameters)
{
    (void)pvParameters;

    setup_moter();

    /* Initialize LwIP stack */
    tcpip_init(NULL, NULL);

    if (network_init(netif_link_callback) != status_success) {
        printf("network init fail\n");
    }

    osThreadExit();
}
