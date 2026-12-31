/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef LWSHELL_UART_H
#define LWSHELL_UART_H

/*
 * Fifo size, must be a power of two. Bytes arriving while it is full are
 * dropped. 10ms at 115200 baud is roughly 115 bytes, so 256 leaves headroom
 * for bursts.
 */
#ifndef CONFIG_LWSHELL_UART_FIFO_SIZE
#define CONFIG_LWSHELL_UART_FIFO_SIZE   (256U)
#endif

/*
 * Period of the lwIP timer that drains the fifo, in milliseconds. Only used
 * when NO_SYS is set; on RTOS the application drains it from its own task.
 */
#ifndef CONFIG_LWSHELL_UART_POLL_MS
#define CONFIG_LWSHELL_UART_POLL_MS     (10U)
#endif

/**
 * @brief Submit the console input to lwshell through a UART RX interrupt.
 *
 * Initialises lwshell (and its console output callback), installs the UART RX
 * interrupt and, when NO_SYS is set, starts the lwIP timer that drains the
 * fifo. Call it after the stack is up (lwip_init() or tcpip_init()); register
 * the commands afterwards with lwshell_register_cmd().
 */
void lwshell_uart_init(void);

/**
 * @brief Drain the fifo completely and hand the bytes to lwshell_input().
 *
 * Never blocks. With NO_SYS the lwIP timer calls it, on RTOS the application
 * calls it from its shell task, so the commands run in that context.
 */
void lwshell_uart_poll(void);

#endif /* LWSHELL_UART_H */
