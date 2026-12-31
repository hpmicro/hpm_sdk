# Copyright (c) 2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.13)

if("${HPM_BUILD_TYPE}" STREQUAL "")
    set(HPM_BUILD_TYPE flash_xip)
endif()

if("${CMAKE_BUILD_TYPE}" STREQUAL "")
    set(CMAKE_BUILD_TYPE release)
endif()

set(CONFIG_LWIP 1)

# 6P's flash_xip layout reserves 128 KB of AXI SRAM for the non-cacheable region
# by default, which leaves 112 KB cacheable and is not enough for this sample.
# Nothing here needs the non-cacheable region, so 16 KB is plenty.
set(NONCACHEABLE_RAM_SIZE 16K)
set(CONFIG_LWIP_ENET_PORT 1)
set(CONFIG_HPM_ENET_PHY 1)
set(CONFIG_LWSHELL 1)
set(CONFIG_LWIP_IPERF 1)

find_package(hpm-sdk REQUIRED HINTS $ENV{HPM_SDK_BASE})

project(enet_iperf_baremetal)

sdk_compile_definitions(-DCONFIG_HPM_ENET_PHY=1)
sdk_compile_definitions(-DCONFIG_HPM_ENET_LWIP_DESC_POOL_NUM=128)
sdk_compile_definitions(-DCONFIG_ENET0_EN=1)
sdk_compile_definitions(-DCONFIG_ENET1_EN=0)
sdk_compile_definitions(-DCONFIG_ENET0_DHCP_EN=0)
sdk_compile_definitions(-DCONFIG_ENET0_RX_DESC_NUM=50 -DCONFIG_ENET0_TX_DESC_NUM=40)
sdk_compile_definitions(-DCONFIG_ENET1_RX_DESC_NUM=32 -DCONFIG_ENET1_TX_DESC_NUM=16)

sdk_inc(inc)
sdk_inc(../../apps)
sdk_app_src(src/main.c)
sdk_app_src(../../apps/lwip_conf.c)
sdk_app_src(../../apps/ifconfig.c)
sdk_app_src(../../apps/iperf.c)
sdk_app_src(../../apps/lwshell_uart.c)
generate_ide_projects()
