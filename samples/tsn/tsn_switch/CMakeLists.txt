# Copyright (c) 2024-2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.13)

set(CONFIG_HPM_ENET_PHY 1)
set(APP_USE_TSW_PORT_COUNT 3)

find_package(hpm-sdk REQUIRED HINTS $ENV{HPM_SDK_BASE})

project(tsn_switch_example)
sdk_inc(../common)
sdk_app_src(../common/tsw_phy_common.c)
# three PHYs are managed by the ENET PHY component
sdk_compile_definitions(-DCONFIG_HPM_ENET_PHY=1)
sdk_app_src(src/tsn_switch.c)
generate_ide_projects()
