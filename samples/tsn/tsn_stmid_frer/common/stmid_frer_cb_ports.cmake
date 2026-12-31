# Copyright (c) 2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

# Include before find_package(hpm-sdk).
# Two or three ports; talker and listener must enable the same set.
# Default Port1+Port2. Other pairs, e.g. -DAPP_USE_TSW_PORT1=1 -DAPP_USE_TSW_PORT2=0 -DAPP_USE_TSW_PORT3=1
if(NOT DEFINED APP_USE_TSW_PORT1)
    set(APP_USE_TSW_PORT1 1)
endif()
if(NOT DEFINED APP_USE_TSW_PORT2)
    set(APP_USE_TSW_PORT2 1)
endif()
if(NOT DEFINED APP_USE_TSW_PORT3)
    set(APP_USE_TSW_PORT3 0)
endif()
set(_cb_n 0)
if(APP_USE_TSW_PORT1)
    math(EXPR _cb_n "${_cb_n} + 1")
endif()
if(APP_USE_TSW_PORT2)
    math(EXPR _cb_n "${_cb_n} + 1")
endif()
if(APP_USE_TSW_PORT3)
    math(EXPR _cb_n "${_cb_n} + 1")
endif()
if(_cb_n LESS 2 OR _cb_n GREATER 3)
    message(FATAL_ERROR "tsn_stmid_frer requires two or three of APP_USE_TSW_PORT1/2/3")
endif()
unset(_cb_n)
