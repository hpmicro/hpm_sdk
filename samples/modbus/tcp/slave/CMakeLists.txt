# Copyright (c) 2023-2024,2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.13)

if("${HPM_BUILD_TYPE}" STREQUAL "")
    set(HPM_BUILD_TYPE flash_xip)
endif()

set(CONFIG_AGILE_MODBUS 1)
set(CONFIG_AGILE_MODBUS_TCP 1)
set(CONFIG_AGILE_MODBUS_SLAVE_UTIL 1)
set(CONFIG_LWIP 1)
set(CONFIG_LWIP_ENET_PORT 1)
set(CONFIG_HPM_ENET_PHY 1)

find_package(hpm-sdk REQUIRED HINTS $ENV{HPM_SDK_BASE})
project(modbus_tcp_slave)

sdk_inc(../../common)
sdk_inc(../../common/timer)
sdk_app_src(../../common/timer/timer.c)

sdk_inc(../../common/network)
sdk_inc(../../common/network/eth)
sdk_inc(../../common/network/tcp)

sdk_compile_definitions(-DMODBUS_TCP_SLAVE)

sdk_app_src(../../common/network/eth/network.c)
sdk_app_src(../../common/network/tcp/tcp_server.c)
sdk_app_src(src/main.c)
sdk_app_src(src/hold_registers.c)
generate_ide_projects()
