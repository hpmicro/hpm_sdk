HPM Audio Core
==============

HPM Audio Core processes mono and stereo interleaved S16, S32 (Q1.31) and F32 PCM. Applications can use the pipeline or call individual modules for equalization, dynamics, spatial effects, crossover, spectrum analysis and tone generation.

Configuration
-------------

Enable the middleware in the application CMakeLists.txt. F32 is the default processing backend. To select Q31, configure with ``-DCONFIG_HPM_AUDIO_CORE_FORMAT=q31``. Both backends accept all three PCM formats. Some detectors and effects use floating-point arithmetic in the Q31 backend.

.. code-block:: cmake

   set(CONFIG_HPM_AUDIO_CORE 1)
   find_package(hpm-sdk REQUIRED HINTS $ENV{HPM_SDK_BASE})

Processing audio
----------------

#. Include ``hpm_audio.h`` and ``hpm_audio_pipeline.h``. Set the sample rate, channel count, PCM format and maximum frames per block. To use reverb, set ``HPM_AUDIO_FEATURE_REVERB`` in ``enabled_features`` to reserve delay storage.
#. Call ``hpm_audio_get_memory_requirements()``, allocate persistent and scratch memory with the returned sizes and alignment, then call ``hpm_audio_init()``.
#. Initialize parameters with ``hpm_audio_params_default()`` and enable the desired modules. Apply changes between blocks with ``hpm_audio_set_params()``.
#. Process blocks with ``hpm_audio_process_interleaved()``. When crossover is enabled, use ``hpm_audio_process_interleaved_bands()`` for separate low and high outputs.

Individual module headers are under ``src/dsp/``.
