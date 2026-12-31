HPM Audio Core
==============

HPM Audio Core 提供单声道和双声道音频处理，支持 S16、S32（Q1.31）和 F32 交错 PCM。应用可以使用整条管线，也可以单独调用均衡、动态处理、空间效果、分频、频谱分析和信号生成模块。

配置
----

在应用的 CMakeLists.txt 中启用中间件。默认运算后端为 F32，使用 Q31 时可在配置命令中加入 ``-DCONFIG_HPM_AUDIO_CORE_FORMAT=q31``。两种后端都支持三种 PCM 格式。Q31 后端的部分检测和效果运算使用浮点数。

.. code-block:: cmake

   set(CONFIG_HPM_AUDIO_CORE 1)
   find_package(hpm-sdk REQUIRED HINTS $ENV{HPM_SDK_BASE})

处理音频
--------

#. 包含 ``hpm_audio.h`` 和 ``hpm_audio_pipeline.h``，设置采样率、声道数、PCM 格式和最大块长。使用混响时，在 ``enabled_features`` 中设置 ``HPM_AUDIO_FEATURE_REVERB`` 以预留延迟缓冲区。
#. 调用 ``hpm_audio_get_memory_requirements()``，按返回的大小和对齐要求准备持久内存及工作区，然后调用 ``hpm_audio_init()``。
#. 调用 ``hpm_audio_params_default()`` 初始化参数，启用所需模块。在音频块之间调用 ``hpm_audio_set_params()`` 更新参数。
#. 调用 ``hpm_audio_process_interleaved()`` 处理每个音频块。启用分频时，使用 ``hpm_audio_process_interleaved_bands()`` 分别输出低频和高频。

独立模块的接口位于 ``src/dsp/``。
