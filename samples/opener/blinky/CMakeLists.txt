# Copyright (c) 2024,2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.13)

set(CONFIG_FREERTOS 1)
set(CONFIG_CMSIS_RTOS2 1)
set(CONFIG_OPENER 1)
set(CONFIG_LWIP 1)
set(CONFIG_LWIP_STRERR 1)
set(CONFIG_LWIP_SOCKET_API 1)

set(CONFIG_LWIP_ENET_PORT 1)
set(CONFIG_HPM_ENET_PHY 1)

if("${HPM_BUILD_TYPE}" STREQUAL "")
    SET(HPM_BUILD_TYPE flash_sdram_xip)
endif()

set(NONCACHEABLE_RAM_SIZE 32K)

if (NOT DEFINED LWIP_DHCP)
    set(LWIP_DHCP 0)
endif()

find_package(hpm-sdk REQUIRED HINTS $ENV{HPM_SDK_BASE})
project(OpEner_blinky)
sdk_inc(.)
## Lwip files

sdk_inc(./lwip)

sdk_app_src(./lwip/network.c)

## OpENer application files
sdk_inc(./opener)
sdk_inc(./opener/sample_application)

sdk_src(./opener/sample_application/ethlinkcbs.c)
sdk_src(./opener/sample_application/sampleapplication.c)
sdk_app_src(./opener/networkconfig.c)
sdk_app_src(./opener/networkhandler.c)
sdk_app_src(./opener/opener_error.c)
sdk_app_src(./opener/opener.c)

sdk_compile_definitions(-DUSE_NONVECTOR_MODE=1)
sdk_compile_definitions(-DDISABLE_IRQ_PREEMPTIVE=1)
sdk_compile_definitions(-DLWIP_RAND=rand)
sdk_compile_definitions(-DLWIP_DHCP=${LWIP_DHCP})
sdk_compile_definitions(-DUSE_SYSCALL_INTERRUPT_PRIORITY=1)

sdk_app_src(src/main.c)
generate_ide_projects()
