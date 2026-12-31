/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef COMMAND_CONSOLE_H
#define COMMAND_CONSOLE_H

#include "hpm_kws.h"

void command_console_init(void);
/* Returns when a recording has been requested and the command table is ready. */
void command_console_wait_for_record(hpm_kws_context_t *ctx);
const char *command_console_name(int id);

#endif /* COMMAND_CONSOLE_H */
