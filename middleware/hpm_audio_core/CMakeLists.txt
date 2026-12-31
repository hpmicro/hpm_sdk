# Copyright (c) 2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

if(NOT DEFINED CONFIG_HPM_AUDIO_CORE_FORMAT)
    set(CONFIG_HPM_AUDIO_CORE_FORMAT "f32")
endif()

if(CONFIG_HPM_AUDIO_CORE_FORMAT STREQUAL "f32")
    sdk_compile_definitions(-DHPM_AUDIO_NUM=HPM_NUM_F32)
elseif(CONFIG_HPM_AUDIO_CORE_FORMAT STREQUAL "q31")
    sdk_compile_definitions(-DHPM_AUDIO_NUM=HPM_NUM_Q31)
else()
    message(FATAL_ERROR "CONFIG_HPM_AUDIO_CORE_FORMAT must be f32 or q31")
endif()

sdk_inc(src)
sdk_src(
    src/core/params.c
    src/core/pipeline.c
    src/dsp/avl.c
    src/dsp/cs.c
    src/dsp/dbe.c
    src/dsp/eqnb.c
    src/dsp/hdrm.c
    src/dsp/limp.c
    src/dsp/limr.c
    src/dsp/lm.c
    src/dsp/mbc.c
    src/dsp/psa.c
    src/dsp/rev.c
    src/dsp/sat.c
    src/dsp/te.c
    src/dsp/tg.c
    src/dsp/vc.c
    src/dsp/ve.c
    src/dsp/xo.c
    src/hpm_audio_core.c
    src/kernel/biquad.c
    src/kernel/biquad_wide.c
    src/kernel/envelope.c
    src/kernel/fft.c
    src/kernel/fir.c
    src/kernel/gain.c
)
sdk_ld_options("-lm")
