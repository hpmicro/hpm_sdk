# Copyright (c) 2021-2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

set(ENV{CONFIG_PANEL_RGB_TM070RDH13} 1)
set(ENV{CONFIG_HPM_ENET_PHY_RTL8211} 1)
set(ENV{CONFIG_HPM_ENET_PHY_RTL8201} 1)
sdk_compile_definitions_ifdef(BUILD_FOR_SECONDARY_CORE BOARD_RUNNING_CORE=HPM_CORE1)

sdk_inc(.)
sdk_src(pinmux.c)
sdk_src(clock.c)
sdk_src(board.c)
