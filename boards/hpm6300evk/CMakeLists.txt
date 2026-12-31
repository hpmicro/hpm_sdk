# Copyright (c) 2022-2024,2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

# The ENET PHY component selects its driver from this environment variable.
set(ENV{CONFIG_HPM_ENET_PHY_RTL8201} 1)

sdk_inc(.)
sdk_src(pinmux.c)
sdk_src(clock.c)
sdk_src(board.c)
