/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef ENET_SOCKET_MAIN_TASK_H
#define ENET_SOCKET_MAIN_TASK_H

/* ------------------------------------------------------------------ */
/* Defaults; override with -DCONFIG_MAIN_TASK_... from the build.      */
/* ------------------------------------------------------------------ */

/* Worker thread stack size (bytes) and priority. The priority defaults to the
 * stack's own to avoid priority inversion.
 */
#ifndef CONFIG_MAIN_TASK_STACK
#define CONFIG_MAIN_TASK_STACK      (2048)
#endif
#ifndef CONFIG_MAIN_TASK_PRIO
#define CONFIG_MAIN_TASK_PRIO       TCPIP_THREAD_PRIO
#endif

/**
 * @brief Start the shared socket (BSD API) worker.
 *
 * The worker brings up lwIP, the netifs and the TCP echo server, then serves
 * the shell. It is spawned through the lwIP thread API (sys_thread_new), so the
 * FreeRTOS and RT-Thread builds call this identically.
 */
void main_task_start(void);

#endif /* ENET_SOCKET_MAIN_TASK_H */
