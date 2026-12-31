# Copyright 2023-2024,2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

# The ENET PHY component selects its driver from this environment variable.
set(ENV{CONFIG_HPM_ENET_PHY_RTL8211} 1)

sdk_inc(.)
sdk_src(pinmux.c)
sdk_src(board.c)
sdk_src(clock.c)

set(ENV{CONFIG_PANEL_RGB_TM070RDH13} 1)
set(ENV{CONFIG_PANEL_LVDS_CC10128007} 0)
set(ENV{CONFIG_PANEL_MIPI_MC10128007_31B} 0)
set(ENV{CONFIG_PANEL_LVDS_TM103XDGP01} 0)
