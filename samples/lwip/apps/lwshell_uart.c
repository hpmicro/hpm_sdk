/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include <stdint.h>

#include "board.h"
#include "hpm_debug_console.h"
#include "hpm_uart_drv.h"

#include "lwip/sys.h"
#include "lwip/timeouts.h"
#include "lwshell/lwshell.h"

#include "lwshell_uart.h"

/* Chunk size handed to lwshell; the fifo is drained to empty every poll, this
 * only bounds the stack usage. */
#define LWSHELL_UART_CHUNK      (32U)

#define LWSHELL_UART_FIFO_MASK  (CONFIG_LWSHELL_UART_FIFO_SIZE - 1U)

/*
 * Single producer / single consumer fifo: the RX interrupt is the only writer
 * of wr and the shell side the only writer of rd, so no protection is
 * needed. One slot stays unused to tell "full" from "empty".
 */
typedef struct {
    uint8_t  buf[CONFIG_LWSHELL_UART_FIFO_SIZE];
    volatile uint32_t wr;   /* producer: next write index */
    volatile uint32_t rd;   /* consumer: next read index */
} lwshell_uart_fifo_t;

static lwshell_uart_fifo_t s_rx_fifo;

static void lwshell_uart_fifo_put(lwshell_uart_fifo_t *fifo, uint8_t ch)
{
    uint32_t wr = fifo->wr;
    uint32_t next = (wr + 1U) & LWSHELL_UART_FIFO_MASK;

    if (next != fifo->rd) {
        fifo->buf[wr] = ch;
        fifo->wr = next;
    }
}

static uint32_t lwshell_uart_fifo_take(lwshell_uart_fifo_t *fifo, uint8_t *dst, uint32_t max)
{
    uint32_t rd = fifo->rd;
    uint32_t n = 0U;

    while ((n < max) && (rd != fifo->wr)) {
        dst[n++] = fifo->buf[rd];
        rd = (rd + 1U) & LWSHELL_UART_FIFO_MASK;
    }
    fifo->rd = rd;

    return n;
}

SDK_DECLARE_EXT_ISR_M(BOARD_CONSOLE_UART_IRQ, lwshell_uart_isr)
void lwshell_uart_isr(void)
{
    uint8_t irq_id = uart_get_irq_id(BOARD_CONSOLE_UART_BASE);

    if (irq_id == uart_intr_id_rx_data_avail) {
        /* Drain the UART fifo; reading it out also clears the interrupt. */
        while (uart_check_status(BOARD_CONSOLE_UART_BASE, uart_stat_data_ready)) {
            lwshell_uart_fifo_put(&s_rx_fifo, uart_read_byte(BOARD_CONSOLE_UART_BASE));
        }
    }
}

/* lwshell output goes straight to the console UART. */
static void lwshell_uart_output(const char *str, struct lwshell *lwobj)
{
    (void)lwobj;
    while (*str != '\0') {
        console_send_byte((uint8_t)*str++);
    }
}

void lwshell_uart_poll(void)
{
    uint8_t buf[LWSHELL_UART_CHUNK];
    uint32_t len;

    for (;;) {
        len = lwshell_uart_fifo_take(&s_rx_fifo, buf, sizeof(buf));
        if (len == 0U) {
            break;
        }
        lwshell_input(buf, len);
    }
}

#if NO_SYS
/* NO_SYS has no shell task: the lwIP timer runs the shell from the main loop,
 * so the commands are in the lwIP context there. */
static void lwshell_uart_timer(void *arg)
{
    lwshell_uart_poll();
    sys_timeout(CONFIG_LWSHELL_UART_POLL_MS, lwshell_uart_timer, arg);
}
#endif

void lwshell_uart_init(void)
{
    s_rx_fifo.wr = 0U;
    s_rx_fifo.rd = 0U;

    lwshell_init();
    lwshell_set_output_fn(lwshell_uart_output);

#if NO_SYS
    sys_timeout(CONFIG_LWSHELL_UART_POLL_MS, lwshell_uart_timer, NULL);
#endif

    uart_enable_irq(BOARD_CONSOLE_UART_BASE, uart_intr_rx_data_avail_or_timeout);
    intc_m_enable_irq_with_priority(BOARD_CONSOLE_UART_IRQ, 1);
}
