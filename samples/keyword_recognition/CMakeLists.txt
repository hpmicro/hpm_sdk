# Copyright (c) 2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.13)

set(RV_ARCH "rv32imafc")
set(RV_ABI "ilp32f")
if(NOT HPM_BUILD_TYPE AND NOT CMAKE_BUILD_TYPE)
    set(HPM_BUILD_TYPE flash_xip)
endif()
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE release)
endif()

set(CONFIG_HPM_KWS 1)
set(CONFIG_HPM_KWS_MODEL mandarin)
set(CONFIG_HPM_KWS_MAX_AUDIO_MS 2000)

find_package(hpm-sdk REQUIRED HINTS $ENV{HPM_SDK_BASE})
project(keyword_recognition)

if(CONFIG_CODEC)
    sdk_compile_definitions(-DUSE_CODEC_INPUT=1)
endif()
sdk_app_src(src/main.c)
sdk_app_src(src/command_console.c)
sdk_app_src(src/audio_input.c)
generate_ide_projects()
