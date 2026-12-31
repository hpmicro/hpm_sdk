# Copyright 2023-2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

# The board has a single RTL8211 on ENET0; the new ENET port component picks
# its PHY driver from this environment variable.
set(ENV{CONFIG_HPM_ENET_PHY_RTL8211} 1)
# Two JL1111 PHYs sit on the TSW ports (reached through the ENET0 SMI bus).
set(ENV{CONFIG_HPM_ENET_PHY_JL1111} 1)

sdk_compile_definitions_ifdef(BUILD_FOR_SECONDARY_CORE BOARD_RUNNING_CORE=HPM_CORE1)

sdk_inc(.)
sdk_src(pinmux.c)
sdk_src(board.c)
sdk_src(clock.c)

# App select APP_TSW_PORT_MASK (subset of BOARD_TSW_PORT_CAP_MASK). bit0=Port1 bit1=Port2 bit2=Port3.
set(_tsw_port_mask 0)
if(APP_USE_TSW_PORT1)
    math(EXPR _tsw_port_mask "${_tsw_port_mask} + 1")
endif()
if(APP_USE_TSW_PORT2)
    math(EXPR _tsw_port_mask "${_tsw_port_mask} + 2")
endif()
if(APP_USE_TSW_PORT3)
    math(EXPR _tsw_port_mask "${_tsw_port_mask} + 4")
endif()
if(_tsw_port_mask)
    sdk_compile_definitions(-DAPP_TSW_PORT_MASK=${_tsw_port_mask})
endif()
