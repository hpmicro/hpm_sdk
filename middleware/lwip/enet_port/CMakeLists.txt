# Copyright (c) 2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

sdk_inc(.)
sdk_src(hpm_ethernetif.c)

sdk_compile_definitions(-DCONFIG_LWIP_ENET_PORT=1)

#TODO: temporarily add for test,  this file should be removed after the hpm_enet_ll_drv.c is moved to the driver layer.
sdk_src(hpm_enet_ll_drv.c)
