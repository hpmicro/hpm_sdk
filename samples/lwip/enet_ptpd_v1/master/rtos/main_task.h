/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef ENET_PTPD_V1_SLAVE_MAIN_TASK_H
#define ENET_PTPD_V1_SLAVE_MAIN_TASK_H

#ifndef CONFIG_MAIN_TASK_STACK
#define CONFIG_MAIN_TASK_STACK      (4096)
#endif
#ifndef CONFIG_MAIN_TASK_PRIO
#define CONFIG_MAIN_TASK_PRIO       TCPIP_THREAD_PRIO
#endif

void main_task_start(void);

#endif /* ENET_PTPD_V1_SLAVE_MAIN_TASK_H */
