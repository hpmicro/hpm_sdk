# Copyright (c) 2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.13)

set(CONFIG_HPM_ENET_PHY 1)

find_package(hpm-sdk REQUIRED HINTS $ENV{HPM_SDK_BASE})
sdk_compile_definitions(-D__DISABLE_AUTO_NEGO=0)

project(tsn_cqf_example)
sdk_inc(../common)
sdk_app_src(../common/tsw_phy_common.c)
sdk_inc(inc)
sdk_app_src(src/cqf.c)
generate_ide_projects()
