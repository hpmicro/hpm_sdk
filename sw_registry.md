# Software Registry (Third-Party Components)

This registry lists the third-party software shipped in this SDK for
downstream CRA (Regulation (EU) 2024/2847) due diligence. It is a
transparency listing, not a legal SBOM attestation; the machine-readable
SPDX 2.3 projection is `sw_registry.spdx.json`.

Only code that ships in end-product firmware is listed; build tooling
is not. HPMicro-authored code is covered by the SDK release version,
not per-component entries. Components with an independent upstream
identity (repo, release history, or CVE record) get their own entry;
single-file derivations fold into their host. All entries are vendored
and may contain HPMicro adaptations unless noted below.

CRA applicability: the SDK is free of charge and not monetized as such,
so under Recital 18 it is not placed on the market as a product. That
assessment must be revisited if the SDK ever becomes monetized or tied
to chargeable support beyond cost recovery.

Contents correspond to SDK version 1.12.0.

Exceptions: TensorFlow Lite Micro — vendored with HPMicro porting changes (__HPMICRO__, see PORTING_NOTES); mquickjs — renamed fork of quickjs (quickjs_* -> mquickjs_*).

| Component | Version | License | Originator | Upstream | Path in SDK |
|---|---|---|---|---|---|
| Ampak mhd_wifi | 1.0.11 B006 | BSD-3-Clause | Ampak | NOASSERTION | middleware/wifi |
| Andes DSP library (nds_dsp) | 2023-01-06_nds32le-elf-newlib-v5x-62c1f3633 | Apache-2.0 | Arm Limited AND Andes Technology Corporation | NOASSERTION | middleware/hpm_math/nds_dsp |
| Andes NN library (nds_nn) | NOASSERTION | Apache-2.0 | Arm Limited AND Andes Technology Corporation | NOASSERTION | middleware/hpm_math/nds_nn |
| Azure RTOS GUIX | 6.4.0 | MIT | Microsoft Corporation | <https://github.com/eclipse-threadx/guix> | middleware/eclipse_threadx/guix |
| CANopenNode | 4.0 | Apache-2.0 | Janez Paternoster | <https://github.com/CANopenNode/CANopenNode> | middleware/CANopenNode |
| CMSIS-RTOS2 API | 2.2.0 | Apache-2.0 | Arm Limited | <https://github.com/ARM-software/CMSIS_5> | middleware/CMSIS/RTOS2 |
| CMSIS-RTOS2 FreeRTOS wrapper | NOASSERTION | Apache-2.0 | Arm Limited | <https://github.com/ARM-software/CMSIS-FreeRTOS> | middleware/CMSIS/RTOS2/FreeRTOS |
| CMSIS-RTOS2 MicriumOS wrapper | 4.4.0 | LicenseRef-silabs-msla AND Apache-2.0 AND Zlib | Silicon Labs | <https://github.com/SiliconLabs/gecko_sdk> | middleware/CMSIS/RTOS2/MicriumOS |
| CMSIS-RTOS2 RT-Thread wrapper | NOASSERTION | Apache-2.0 | RT-Thread Development Team | NOASSERTION | middleware/CMSIS/RTOS2/RTThread |
| CMSIS-RTOS2 ThreadX wrapper | NOASSERTION | Apache-2.0 | STMicroelectronics | NOASSERTION | middleware/CMSIS/RTOS2/ThreadX |
| CherryRL | 1.0.0 | Apache-2.0 | Egahp | <https://github.com/cherry-embedded/CherrySH> | middleware/cherrysh/CherryRL |
| CherryUSB | 1.6.1.0 | Apache-2.0 | sakumisu | <https://github.com/cherry-embedded/CherryUSB> | middleware/cherryusb |
| CoreMark | NOASSERTION | Apache-2.0 | EEMBC | <https://github.com/eembc/coremark> | middleware/coremark |
| FatFs | R0.14b | LicenseRef-fatfs-chan | ChaN | <https://elm-chan.org/fsw/ff/> | middleware/fatfs |
| FileX | 6.4.1 | MIT | Microsoft Corporation | <https://github.com/eclipse-threadx/filex> | middleware/eclipse_threadx/filex |
| FreeRTOS-Kernel | V10.5.1 | MIT | Amazon.com, Inc. | <https://github.com/FreeRTOS/FreeRTOS-Kernel> | middleware/FreeRTOS |
| FreeRTOS-Plus-POSIX | NOASSERTION | MIT | Amazon.com, Inc. or its affiliates | <https://github.com/FreeRTOS/Lab-Project-FreeRTOS-POSIX> | middleware/microros/lib/FreeRTOS-Plus-POSIX |
| LVGL | 9.5.0 | MIT | LVGL Kft | <https://github.com/lvgl/lvgl> | middleware/lvgl |
| Mbed TLS | 2.27.0 | Apache-2.0 OR GPL-2.0-or-later | Arm Limited | <https://github.com/Mbed-TLS/mbedtls> | middleware/mbedtls |
| NetX Duo | 6.4.0 | MIT | Microsoft Corporation | <https://github.com/eclipse-threadx/netxduo> | middleware/eclipse_threadx/netxduo |
| OpENer | d5ee6b1daf42cac5d36ebb05a16bf2b91cd86211 | LicenseRef-opener-odva | Rockwell Automation, Inc. | <https://github.com/EIPStackGroup/OpENer> | middleware/opener |
| RPMsg-Lite | 1.10.0 | BSD-3-Clause | NXP Semiconductors AND Freescale Semiconductor AND Mentor Graphics AND Xilinx | <https://github.com/NXPmicro/rpmsg-lite> | middleware/erpc/rpmsg_lite |
| RT-Thread Nano | 4.1.1 | Apache-2.0 | RT-Thread Development Team | <https://github.com/RT-Thread/rtthread-nano> | middleware/rtthread-nano |
| SEGGER RTT | 25842 | LicenseRef-segger-rtt-friendly | SEGGER Microcontroller GmbH | NOASSERTION | middleware/segger_rtt |
| SEGGER SystemView | 28768 | LicenseRef-segger-sysview-friendly | SEGGER Microcontroller GmbH | NOASSERTION | middleware/segger_sysview |
| SGTL5000 codec driver | NOASSERTION | BSD-3-Clause | Freescale Semiconductor AND NXP | NOASSERTION | components/codec/sgtl5000 |
| TSN stack (Fraunhofer IPMS) | v0.3.0 | NOASSERTION | Fraunhofer Institute for Photonic Microsystems (IPMS) | NOASSERTION | middleware/tsn |
| TensorFlow Lite Micro | f2b2b3f51cdf97fe190ef8bd6d1839013c9c179e | Apache-2.0 | Google | <https://github.com/tensorflow/tflite-micro> | middleware/tflm |
| ThreadX | 6.4.0 | MIT | Microsoft Corporation | <https://github.com/eclipse-threadx/threadx> | middleware/eclipse_threadx/threadx |
| TinyCrypt | 0.2.8 | BSD-3-Clause | Intel Corporation | <https://github.com/intel/tinycrypt> | middleware/tinycrypt |
| TinyEngine | 2b4342a3a699837bc10f0b4b58c7fb4b60b16478 | MIT | MIT HAN Lab | <https://github.com/mit-han-lab/tinyengine> | middleware/tinyengine |
| TinyUSB | 0.20.0 | MIT | hathach (tinyusb.org) | <https://github.com/hathach/tinyusb> | middleware/tinyusb |
| Trace Recorder | 4.9.2 | Apache-2.0 | Percepio AB | <https://github.com/percepio/TraceRecorderSource> | middleware/trace_recorder |
| USBX | 6.4.0 | MIT | Microsoft Corporation | <https://github.com/eclipse-threadx/usbx> | middleware/eclipse_threadx/usbx |
| VGLite | 3.0 | MIT | Vivante Corporation | NOASSERTION | middleware/vglite |
| WM8960 codec driver | NOASSERTION | BSD-3-Clause | Freescale Semiconductor AND NXP | NOASSERTION | components/codec/wm8960 |
| agile_modbus | 1.1.4 | Apache-2.0 | Ma Longwei | <https://github.com/loogg/agile_modbus> | middleware/agile_modbus |
| cherryrb | 1.0.0 | Apache-2.0 | Egahp | <https://github.com/cherry-embedded/CherryRB> | middleware/cherryrb |
| cherrysh | 1.0.0 | Apache-2.0 | Egahp | <https://github.com/cherry-embedded/CherrySH> | middleware/cherrysh |
| eRPC | 1.10.0 | BSD-3-Clause | Freescale Semiconductor AND NXP | <https://github.com/EmbeddedRPC/erpc> | middleware/erpc/erpc |
| embedded-cli | NOASSERTION | MIT | Sviatoslav Kokurin (funbiscuit) | <https://github.com/funbiscuit/embedded-cli> | middleware/tinyusb/lib/embedded-cli |
| esp-hosted-mcu | NOASSERTION | Apache-2.0 | Espressif Systems | <https://github.com/espressif/esp-hosted-mcu> | middleware/esp_hosted_mcu |
| flatbuffers (headers) | NOASSERTION | Apache-2.0 | Google Inc. | <https://github.com/google/flatbuffers> | middleware/tflm/third_party/flatbuffers |
| gemmlowp | NOASSERTION | Apache-2.0 | Google | <https://github.com/google/gemmlowp> | middleware/tflm/third_party/gemmlowp |
| kissfft | NOASSERTION | BSD-3-Clause | Mark Borgerding | <https://github.com/mborgerding/kissfft> | middleware/tflm/third_party/kissfft |
| libjpeg-turbo | 2.1.2 | BSD-3-Clause AND IJG AND Zlib | D. R. Commander | <https://github.com/libjpeg-turbo/libjpeg-turbo> | middleware/libjpeg-turbo |
| lodepng | 20230410 | Zlib | Lode Vandevenne | <https://github.com/lvandeve/lodepng> | middleware/lodepng |
| lwIP | 2.1.2 | BSD-3-Clause | Swedish Institute of Computer Science (Adam Dunkels) | <https://github.com/lwip-tcpip/lwip> | middleware/lwip |
| micro-ROS (libmicroros) | kilted | Apache-2.0 | NOASSERTION | NOASSERTION | middleware/microros |
| minimp3 | afb604c06bc8beb145fecd42c0ceb5bda8795144 | CC0-1.0 | lieff | <https://github.com/lieff/minimp3> | middleware/minimp3 |
| mquickjs | 2025-12-22 | MIT | Fabrice Bellard AND Charlie Gordon | <https://bellard.org/quickjs/> | middleware/mquickjs |
| protobuf-c | 1.4.1 | BSD-2-Clause | Dave Benson and the protobuf-c authors | <https://github.com/protobuf-c/protobuf-c> | middleware/esp_hosted_mcu/common/protobuf-c |
| ptpd v1 | 1.0.0 | ISC | Kendall Correll AND Aidan Williams AND Jan Breuer | <https://github.com/ptpd/ptpd> | middleware/ptpd/v1 |
| ptpd v2 | v2rc1 | ISC | Kendall Correll AND Aidan Williams AND Gael Mace AND Alexandre Van Kempen AND Jan Breuer | <https://github.com/ptpd/ptpd> | middleware/ptpd/v2 |
| ruy | NOASSERTION | Apache-2.0 | Google LLC | <https://github.com/google/ruy> | middleware/tflm/third_party/ruy |
| rvbacktrace | 1.0.1 | Apache-2.0 | RT-Thread Development Team | NOASSERTION | middleware/rvbacktrace |
| uC-CPU | 1.32.01 | Apache-2.0 | Weston Embedded | <https://github.com/weston-embedded/uC-CPU> | middleware/ucos_iii/uC-CPU |
| uC-LIB | 1.39.01 | Apache-2.0 | Weston Embedded | <https://github.com/weston-embedded/uC-LIB> | middleware/ucos_iii/uC-LIB |
| uC-OS3 | 3.08.02 | Apache-2.0 | Weston Embedded | <https://github.com/weston-embedded/uC-OS3> | middleware/ucos_iii/uC-OS3 |
