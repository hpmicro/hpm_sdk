# Copyright (c) 2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

sdk_inc(.)
sdk_src(sys_arch.c)
sdk_compile_definitions(-DNO_SYS=0)
sdk_compile_definitions(-DLWIP_COMPAT_MUTEX=0)
