# Copyright (c) 2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

if (CONFIG_FREERTOS)
    add_subdirectory(freertos)
elseif(CONFIG_RTTHREAD_NANO)
    add_subdirectory(rtthread-nano)
else()
    add_subdirectory(baremetal)
endif()
