# Copyright (c) 2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.13)

set(HEAP_SIZE 0x40000)
set(STACK_SIZE 0x10000)

if("${HPM_BUILD_TYPE}" STREQUAL "")
    set(HPM_BUILD_TYPE flash_sdram_xip)
endif()

set(CONFIG_LWIP 1)
set(CONFIG_LWIP_ENET_PORT 1)
set(CONFIG_HPM_ENET_PHY 1)
set(CONFIG_LWIP_HTTPD_MBEDTLS 1)
set(CONFIG_LWIP_HTTPSSRV 1)

set(CONFIG_MBEDTLS 1)
set(CONFIG_MBEDTLS_USE_HPM_SDP 1)

find_package(hpm-sdk REQUIRED HINTS $ENV{HPM_SDK_BASE})

project(enet_https_server)

sdk_compile_definitions(-DCONFIG_HPM_ENET_PHY=1)
sdk_compile_definitions(-DCONFIG_ENET0_EN=1)
sdk_compile_definitions(-DCONFIG_ENET1_EN=0)
sdk_compile_definitions(-DCONFIG_ENET0_DHCP_EN=0)
sdk_compile_definitions(-DCONFIG_ENET1_DHCP_EN=0)
sdk_compile_definitions(-DLWIP_HTTPD_MAX_REQ_LENGTH=1460)
sdk_compile_definitions(-DMBEDTLS_CONFIG_FILE="hpm_sdk_mbedtls_config.h")

sdk_inc(inc)
sdk_inc(../apps)
sdk_inc(inc/lwip_httpd_mbedtls)
sdk_app_src(src/main.c)
sdk_app_src(src/lwip_httpd_mbedtls/httpd_mbedtls.c)
sdk_app_src(../apps/lwip_conf.c)
generate_ide_projects()
