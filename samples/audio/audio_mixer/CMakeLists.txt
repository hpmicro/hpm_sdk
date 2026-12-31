# Copyright (c) 2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.13)

if("${HPM_BUILD_TYPE}" STREQUAL "")
    set(HPM_BUILD_TYPE flash_xip)
endif()

set(RV_ARCH "rv32imafc")
set(RV_ABI "ilp32f")

set(CONFIG_CODEC 1)
set(CONFIG_HPM_AUDIO_CORE 1)

find_package(hpm-sdk REQUIRED HINTS $ENV{HPM_SDK_BASE})
project(audio_mixer)

sdk_compile_options(-O2)

sdk_app_inc(src ../audio_codec/common/inc)
sdk_app_src(../audio_codec/common/src/audio_loopback.c src/main.c)
generate_ide_projects()
