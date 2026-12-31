/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef IPERF_H
#define IPERF_H

#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Defaults; override with -DCONFIG_IPERF_... from the build.         */
/* ------------------------------------------------------------------ */

/* Default port (the iperf2 default). */
#ifndef CONFIG_IPERF_PORT
#define CONFIG_IPERF_PORT           (5001U)
#endif

/* UDP client amount: negative = duration in units of 10 ms, so -1000 = 10 s. */
#ifndef CONFIG_IPERF_CLIENT_AMOUNT
#define CONFIG_IPERF_CLIENT_AMOUNT  (-1000)
#endif

/* Period of the lwIP timer that drives the UDP client on RTOS, in milliseconds.
 * lwiperf paces its UDP client in whole frames per millisecond, so polling
 * slower caps the rate. NO_SYS has no tcpip thread and polls from the main loop
 * instead (iperf_poll()), which also avoids the idle millisecond a timer adds
 * after a burst that already overran.
 */
#ifndef CONFIG_IPERF_POLL_MS
#define CONFIG_IPERF_POLL_MS        (1U)
#endif

#if defined(__cplusplus)
extern "C" {
#endif /* __cplusplus */

/**
 * @brief Command usage string (no command name), for shell help/description.
 */
const char *iperf_cmd_helper(void);

/**
 * @brief "iperf -s [-u] [-p <port>] | iperf -c <ip> [-u] [-p <port>]"
 *
 * iperf2 over the raw API (lwiperf). -s runs a server (until reboot or the next
 * iperf command), -c runs one client test (no looping; TCP ends after ~10 s
 * idle, UDP after CONFIG_IPERF_CLIENT_AMOUNT). -u selects UDP, -p the port.
 *
 * The UDP client rate is the egress link's negotiated PHY speed (10M, 100M or
 * 1000M). lwiperf paces in whole frames per millisecond, so the payload rate is
 * the nearest step: 100M -> 8 frames/ms (94.08 Mbit/s, 96.8% of the wire),
 * 1000M -> 90 frames/ms. A link that is down, has no PHY bound, or reports an
 * unknown speed refuses to start.
 *
 * @return 0 once started, -1 on error (bad arguments / start failed).
 */
int32_t iperf_cmd(int32_t argc, char **argv);

#if NO_SYS
/**
 * @brief Drive the UDP client from the bare-metal main loop.
 *
 * Must be called every main-loop iteration while a UDP client runs. lwiperf
 * gates itself to one burst per millisecond, so a sys_timeout() would insert an
 * extra idle millisecond after every burst that overran (gigabit links) and
 * drop the wire utilisation.
 */
void iperf_poll(void);
#endif

#if defined(__cplusplus)
}
#endif /* __cplusplus */

#endif /* IPERF_H */
