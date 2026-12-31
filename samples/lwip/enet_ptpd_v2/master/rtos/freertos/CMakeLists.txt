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
set(CONFIG_FREERTOS 1)
set(CONFIG_LWIP_NETCONN_API 1)
set(CONFIG_PTPD_V2 1)

find_package(hpm-sdk REQUIRED HINTS $ENV{HPM_SDK_BASE})

project(enet_ptpd_v2_master_freertos)

sdk_compile_definitions(-DUSE_NONVECTOR_MODE=1)
sdk_compile_definitions(-DDISABLE_IRQ_PREEMPTIVE=1)
sdk_compile_definitions(-DCONFIG_HPM_ENET_PHY=1)
sdk_compile_definitions(-DCONFIG_HPM_ENET_LWIP_PTP_ENABLE=1)
sdk_compile_definitions(-DCONFIG_ENET0_EN=1)
sdk_compile_definitions(-DCONFIG_ENET1_EN=0)
sdk_compile_definitions(-DCONFIG_ENET0_DHCP_EN=0)
sdk_compile_definitions(-DCONFIG_ENET1_DHCP_EN=0)
sdk_compile_definitions(-DLWIP_CONF_IP0=192.168.100.209)
sdk_compile_definitions(-DDEFAULT_DELAY_MECHANISM=P2P)
sdk_inc(inc)
sdk_inc(..)
sdk_inc(../../../../apps)
sdk_app_src(src/main.c)
sdk_app_src(../main_task.c)
sdk_app_src(../../../../apps/lwip_conf.c)
generate_ide_projects()
