# Copyright (c) 2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

if(NOT DEFINED CONFIG_HPM_KWS_MODEL)
    set(CONFIG_HPM_KWS_MODEL "mandarin")
endif()
set(hpm_kws_models mandarin cantonese sichuanese)
if(NOT CONFIG_HPM_KWS_MODEL IN_LIST hpm_kws_models)
    message(FATAL_ERROR "CONFIG_HPM_KWS_MODEL must be mandarin, cantonese or sichuanese")
endif()

if(DEFINED CONFIG_HPM_KWS_COMMAND_CAPACITY)
    sdk_compile_definitions(CONFIG_HPM_KWS_COMMAND_CAPACITY=${CONFIG_HPM_KWS_COMMAND_CAPACITY})
endif()

if(DEFINED CONFIG_HPM_KWS_MAX_AUDIO_MS)
    sdk_compile_definitions(CONFIG_HPM_KWS_MAX_AUDIO_MS=${CONFIG_HPM_KWS_MAX_AUDIO_MS})
endif()

sdk_inc(include)
sdk_inc(models/${CONFIG_HPM_KWS_MODEL}/include)
sdk_src(src/hpm_kws.c
        src/hpm_kws_vocab.c
        src/hpm_kws_fft.c
        src/hpm_kws_feature.c
        src/hpm_kws_ops.c
        src/hpm_kws_ctc.c
        src/hpm_kws_cmd.c
        src/hpm_kws_model.c
        src/hpm_kws_cnn_stream.c
        models/${CONFIG_HPM_KWS_MODEL}/generated/hpm_kws_weights.c
        models/${CONFIG_HPM_KWS_MODEL}/generated/hpm_kws_weights_t.c)
sdk_ld_options("-lm")
