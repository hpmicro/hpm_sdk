.. _hpm_kws_readme_en:

HPM KWS Keyword and Phrase Recognition
======================================

Overview
--------

HPM KWS is an offline speech recognition middleware for HPMicro microcontrollers.
It recognizes registered keywords, phrases and short spoken commands for voice
control and device interaction. The application supplies an audio segment. The
middleware extracts features, runs neural network inference and matches commands,
then returns a command ID and matching scores.

Features
--------

* **Offline recognition**: inference runs on the device without a network connection.
* **Three language models**: Mandarin, Cantonese and Sichuanese, selected at build time.
* **Custom commands**: register commands as syllable labels without retraining for each command.
* **Streaming processing**: the application can supply 10 ms audio blocks as it captures them.
* **Static memory**: the application provides the memory for the recognition context.
* **Board independence**: PCM input supports integration with different audio capture peripherals.
* **Configurable rejection**: score and candidate-margin thresholds control acceptance.

Model selection
---------------

.. list-table:: Bundled models
   :header-rows: 1
   :widths: 35 65

   * - Language
     - ``CONFIG_HPM_KWS_MODEL``
   * - Mandarin
     - ``mandarin`` (default)
   * - Cantonese
     - ``cantonese``
   * - Sichuanese
     - ``sichuanese``

Enabling the middleware
-----------------------

In the application's ``CMakeLists.txt``, enable HPM KWS and select the language
before loading the HPM SDK.

.. code-block:: cmake

   set(CONFIG_HPM_KWS 1)
   set(CONFIG_HPM_KWS_MODEL "mandarin")

The application accesses the recognition API through ``hpm_kws.h``. The build
includes the selected model and inference code.

``CONFIG_HPM_KWS_COMMAND_CAPACITY`` sets the number of command slots in each
recognition context. The default is 32. Set it to suit the application's command
list. Each additional slot uses 204 bytes of RAM.

Audio input
-----------

.. list-table:: Input requirements
   :header-rows: 1
   :widths: 35 65

   * - Parameter
     - Requirement
   * - Sample rate
     - 16 kHz
   * - Channels
     - Mono
   * - Sample format
     - Signed 16-bit PCM in native CPU byte order
   * - Input block
     - 160 samples, or 10 ms
   * - Recognition segment
     - Set by ``CONFIG_HPM_KWS_MAX_AUDIO_MS``. The default is 2000 ms, including trailing silence.

Set the limit in 10 ms increments in the application's ``CMakeLists.txt``. For example,
a value of ``5000`` allows segments up to 5 seconds long.
Each segment includes at least 60 ms of trailing silence. The application
zero-pads the final block if it contains fewer than 160 samples.

Usage
-----

1. Initialize the recognition context and set the matching score and margin thresholds.
2. Register each command with a unique nonnegative integer ID and a sequence of 1 to 16 syllable labels in pronunciation order.
3. Start recognition for a speech segment and supply its audio blocks in capture order.
4. At the end of the segment, read the command ID and matching score. The next segment uses the same registered commands.

Results and rejection
---------------------

A nonnegative ``result.cmd_id`` identifies the recognized command. A value of
``-1`` indicates rejection. Recordings of target commands and other sounds from
the operating environment can be used to calibrate the two thresholds.

* ``min_score`` is the minimum matching score. The score is the log probability divided by the number of syllables in the command. The threshold is a finite value at or below zero.
* ``min_margin`` is the minimum score difference between the top two candidates. It takes a finite, nonnegative value and applies when two or more commands are registered.

.. list-table:: Main return values
   :header-rows: 1

   * - Value
     - Meaning
   * - ``HPM_KWS_OK``
     - Successful operation
   * - ``HPM_KWS_INVALID_ARGUMENT``
     - Invalid parameter, audio block length or label
   * - ``HPM_KWS_INVALID_STATE``
     - Incorrect call sequence or no registered commands
   * - ``HPM_KWS_CAPACITY_EXCEEDED``
     - The command table is full or the next audio block would exceed the configured duration
