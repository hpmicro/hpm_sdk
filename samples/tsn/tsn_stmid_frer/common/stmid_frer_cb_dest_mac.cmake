# Copyright (c) 2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

# Include after find_package(hpm-sdk).
if(DEFINED APP_TSN_CB_DEST_MAC)
    sdk_compile_definitions(-DAPP_TSN_CB_DEST_MAC=${APP_TSN_CB_DEST_MAC})
endif()
