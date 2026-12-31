/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * LwSHELL application options.
 *
 * lwshell_opt.h unconditionally includes "lwshell_opts.h", and the upstream
 * library ships only lwshell_opts_template.h, so every application must provide
 * this file. See middleware/lwshell/README.md.
 */

#ifndef LWSHELL_HDR_OPTS_H
#define LWSHELL_HDR_OPTS_H

/*
 * lwshell.h and lwshell.c test __DOXYGEN__ in #if expressions to expose members
 * that exist only for the generated documentation, but never define it. The SDK
 * builds with -Wundef, so it is reported at every use site. Doxygen itself
 * defines the macro, hence the value does not matter, only that it exists.
 *
 * lwshell_opt.h includes this file before those tests, so defining it here is
 * enough. Defining LWSHELL_IGNORE_USER_OPTS would skip this include and bring
 * the warnings back.
 */
#ifndef __DOXYGEN__
#define __DOXYGEN__ 0
#endif

/*!< Library echoes characters and command output through the output function */
#ifndef LWSHELL_CFG_USE_OUTPUT
#define LWSHELL_CFG_USE_OUTPUT 1
#endif

/*!< Enable the built-in "listcmd" command */
#ifndef LWSHELL_CFG_USE_LIST_CMD
#define LWSHELL_CFG_USE_LIST_CMD 1
#endif

/*!< Commands registered at runtime with lwshell_register_cmd() */
#ifndef LWSHELL_CFG_USE_DYNAMIC_COMMANDS
#define LWSHELL_CFG_USE_DYNAMIC_COMMANDS 1
#endif

/*!< Commands registered from a const array with lwshell_register_static_cmds() */
#ifndef LWSHELL_CFG_USE_STATIC_COMMANDS
#define LWSHELL_CFG_USE_STATIC_COMMANDS 0
#endif

#ifndef LWSHELL_CFG_MAX_DYNAMIC_CMDS
#define LWSHELL_CFG_MAX_DYNAMIC_CMDS 16
#endif

#ifndef LWSHELL_CFG_MAX_INPUT_LEN
#define LWSHELL_CFG_MAX_INPUT_LEN 128
#endif

/*!< Number of arguments, command name included */
#ifndef LWSHELL_CFG_MAX_CMD_ARGS
#define LWSHELL_CFG_MAX_CMD_ARGS 12
#endif

#endif /* LWSHELL_HDR_OPTS_H */
