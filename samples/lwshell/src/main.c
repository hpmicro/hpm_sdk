/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "hpm_debug_console.h"
#include "lwshell/lwshell.h"

/*!< LwSHELL emits every character it echoes through this callback */
static void lwsh_output(const char *str, struct lwshell *lwobj)
{
    (void)lwobj;
    while (*str != '\0') {
        console_send_byte((uint8_t)*str++);
    }
}

static int32_t cmd_hello(int32_t argc, char **argv)
{
    printf("hello, argc=%d\n", (int)argc);
    for (int32_t i = 0; i < argc; i++) {
        printf("  argv[%d] = %s\n", (int)i, argv[i]);
    }
    return 0;
}

static int32_t cmd_echo(int32_t argc, char **argv)
{
    for (int32_t i = 1; i < argc; i++) {
        printf("%s%s", (i > 1) ? " " : "", argv[i]);
    }
    printf("\n");
    return 0;
}

static int32_t cmd_led(int32_t argc, char **argv)
{
    if (argc != 2) {
        printf("usage: led toggle\n");
        return -1;
    }

    if (strcmp(argv[1], "toggle") != 0) {
        printf("led: unknown argument '%s'\n", argv[1]);
        printf("usage: led toggle\n");
        return -1;
    }

    board_led_toggle();
    printf("led: toggle\n");
    return 0;
}

int main(void)
{
    uint8_t ch;

    board_init();
    board_init_led_pins();

    lwshell_init();
    lwshell_set_output_fn(lwsh_output);

    lwshell_register_cmd("hello", cmd_hello, "print argument list: hello <arg1> [arg2 ...]");
    lwshell_register_cmd("echo", cmd_echo, "echo arguments back: echo <arg1> [arg2 ...]");
    lwshell_register_cmd("led", cmd_led, "control the on-board LED: led toggle");

    printf("\ntype \"listcmd\" for commands, \"led toggle\" to blink\n");

    while (1) {
        ch = console_try_receive_byte();
        if (ch == 0U) {
            continue;
        }

        lwshell_input(&ch, 1);
    }

    return 0;
}
