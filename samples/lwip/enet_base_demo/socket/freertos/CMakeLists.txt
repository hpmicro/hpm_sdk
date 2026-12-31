# Copyright (c) 2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.13)

if("${HPM_BUILD_TYPE}" STREQUAL "")
    set(HPM_BUILD_TYPE flash_xip)
endif()

set(NONCACHEABLE_RAM_SIZE 64K)

set(CONFIG_LWIP 1)
set(CONFIG_LWIP_ENET_PORT 1)
set(CONFIG_HPM_ENET_PHY 1)
set(CONFIG_LWSHELL 1)
set(CONFIG_LWIP_IPERF 1)
set(CONFIG_FREERTOS 1)
# Compile api/tcpip.c, netifapi, the netconn API and the socket API.
set(CONFIG_LWIP_NETCONN_API 1)
set(CONFIG_LWIP_SOCKET_API 1)
# api/err.c provides err_to_errno(), used by sockets.c.
set(CONFIG_LWIP_STRERR 1)

find_package(hpm-sdk REQUIRED HINTS $ENV{HPM_SDK_BASE})

project(enet_base_demo_socket_freertos)

sdk_compile_definitions(-DUSE_NONVECTOR_MODE=1)
sdk_compile_definitions(-DDISABLE_IRQ_PREEMPTIVE=1)
sdk_compile_definitions(-DCONFIG_HPM_ENET_PHY=1)
sdk_compile_definitions(-DCONFIG_HPM_ENET_LWIP_DESC_POOL_NUM=128)
sdk_compile_definitions(-DCONFIG_ENET0_EN=1)
sdk_compile_definitions(-DCONFIG_ENET1_EN=1)
sdk_compile_definitions(-DCONFIG_ENET0_DHCP_EN=0)
sdk_compile_definitions(-DCONFIG_ENET1_DHCP_EN=0)
sdk_inc(inc)
sdk_inc(..)
sdk_inc(../../../apps)
sdk_app_src(src/main.c)
sdk_app_src(../main_task.c)
sdk_app_src(../../../apps/tcp_server.c)
sdk_app_src(../../../apps/udp_server.c)
sdk_app_src(../../../apps/lwip_conf.c)
sdk_app_src(../../../apps/ifconfig.c)
sdk_app_src(../../../apps/ping.c)
sdk_app_src(../../../apps/ethtool.c)
sdk_app_src(../../../apps/tcp_client.c)
sdk_app_src(../../../apps/udp_client.c)
sdk_app_src(../../../apps/lwshell_uart.c)
generate_ide_projects()
