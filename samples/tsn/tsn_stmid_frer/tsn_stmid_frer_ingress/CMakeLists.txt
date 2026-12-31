# Copyright (c) 2024-2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.13)

set(CONFIG_HPM_ENET_PHY 1)
include(${CMAKE_CURRENT_LIST_DIR}/../common/stmid_frer_cb_ports.cmake)

find_package(hpm-sdk REQUIRED HINTS $ENV{HPM_SDK_BASE})
sdk_compile_definitions(-D__DISABLE_AUTO_NEGO=0)
include(${CMAKE_CURRENT_LIST_DIR}/../common/stmid_frer_cb_dest_mac.cmake)

# ACTCTL
if(DEFINED APP_TSN_CB_ACTCTL)
    sdk_compile_definitions(-DAPP_TSN_CB_ACTCTL=${APP_TSN_CB_ACTCTL})
endif()
if(DEFINED APP_TSN_CB_ACT_VID)
    sdk_compile_definitions(-DAPP_TSN_CB_ACT_VID=${APP_TSN_CB_ACT_VID})
endif()
if(DEFINED APP_TSN_CB_ACT_PCP)
    sdk_compile_definitions(-DAPP_TSN_CB_ACT_PCP=${APP_TSN_CB_ACT_PCP})
endif()
if(DEFINED APP_TSN_CB_ACT_MAC)
    sdk_compile_definitions(-DAPP_TSN_CB_ACT_MAC=${APP_TSN_CB_ACT_MAC})
endif()

# SRC
if(DEFINED APP_TSN_CB_VLAN_SRC_VID)
    sdk_compile_definitions(-DAPP_TSN_CB_VLAN_SRC_VID=${APP_TSN_CB_VLAN_SRC_VID})
endif()

# CAM
if(DEFINED APP_TSN_CB_TALKER_CAM_VID)
    sdk_compile_definitions(-DAPP_TSN_CB_TALKER_CAM_VID=${APP_TSN_CB_TALKER_CAM_VID})
endif()
if(DEFINED APP_TSN_CB_LISTENER_CAM_VID)
    sdk_compile_definitions(-DAPP_TSN_CB_LISTENER_CAM_VID=${APP_TSN_CB_LISTENER_CAM_VID})
endif()

# PVID
if(DEFINED APP_TSN_CB_PORT_PVID)
    sdk_compile_definitions(-DAPP_TSN_CB_PORT_PVID=${APP_TSN_CB_PORT_PVID})
endif()

project(tsn_stmid_frer_ingress_example)
sdk_inc(../../common)
sdk_app_src(../../common/tsw_phy_common.c)
sdk_inc(../common)
sdk_inc(inc)
sdk_inc(inc/app)
sdk_app_src(src/stmid_frer_ingress.c)
sdk_app_src(../common/stmid_frer_actctl.c)
generate_ide_projects()
