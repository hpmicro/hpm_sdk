# Copyright (c) 2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

sdk_inc(.)
sdk_src(hpm_enet_phy.c)
sdk_src(hpm_enet_genphy.c)

sdk_compile_definitions(-DCONFIG_HPM_ENET_PHY=1)

if(NOT $ENV{CONFIG_HPM_ENET_PHY_RTL8201} EQUAL 0)
    sdk_compile_definitions(-DCONFIG_HPM_ENET_PHY_RTL8201=1)
    sdk_src(phy/rtl8201.c)
endif()

if(NOT $ENV{CONFIG_HPM_ENET_PHY_RTL8211} EQUAL 0)
    sdk_compile_definitions(-DCONFIG_HPM_ENET_PHY_RTL8211=1)
    sdk_src(phy/rtl8211.c)
endif()

if(NOT $ENV{CONFIG_HPM_ENET_PHY_JL1111} EQUAL 0)
    sdk_compile_definitions(-DCONFIG_HPM_ENET_PHY_JL1111=1)
    sdk_src(phy/jl1111.c)
endif()

if(NOT $ENV{CONFIG_HPM_ENET_PHY_LAN8720} EQUAL 0)
    sdk_compile_definitions(-DCONFIG_HPM_ENET_PHY_LAN8720=1)
    sdk_src(phy/lan8720.c)
endif()

if(NOT $ENV{CONFIG_HPM_ENET_PHY_DP83848} EQUAL 0)
    sdk_compile_definitions(-DCONFIG_HPM_ENET_PHY_DP83848=1)
    sdk_src(phy/dp83848.c)
endif()

if(NOT $ENV{CONFIG_HPM_ENET_PHY_DP83826} EQUAL 0)
    sdk_compile_definitions(-DCONFIG_HPM_ENET_PHY_DP83826=1)
    sdk_src(phy/dp83826.c)
endif()

if(NOT $ENV{CONFIG_HPM_ENET_PHY_DP83867} EQUAL 0)
    sdk_compile_definitions(-DCONFIG_HPM_ENET_PHY_DP83867=1)
    sdk_src(phy/dp83867.c)
endif()

if(NOT $ENV{CONFIG_HPM_ENET_PHY_VSC8541} EQUAL 0)
    sdk_compile_definitions(-DCONFIG_HPM_ENET_PHY_VSC8541=1)
    sdk_src(phy/vsc8541.c)
endif()
