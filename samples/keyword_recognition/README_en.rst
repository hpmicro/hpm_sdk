.. _keyword_recognition:

Mandarin Command Recognition
============================

This example uses HPM KWS to recognize spoken Mandarin commands. It starts with three commands. Each recording contains two seconds of 16 kHz, mono, 16-bit PCM audio.
DMA delivers a block every 10 ms. The recognizer processes each block while DMA collects the next one and returns the result after 200 blocks.

* 打开麦克风 (dǎ kāi mài kè fēng) — turn on the microphone
* 音量加 (yīn liàng jiā) — increase the volume
* 查询电量 (chá xún diàn liàng) — check the battery level

.. note::

   Build this example in Release mode. The recognizer must extract features and run neural network inference in real time during recording.
   Without compiler optimization, processing may fall behind audio capture, causing the audio queue to overflow and recognition to stop early.

Audio input
-----------

The example uses the codec specified by the board configuration. Other boards with audio input use the PDM digital microphone.

* For an onboard microphone, speak directly into it. On boards with both a codec and a PDM microphone, select the PDM microphone with the CMake option ``-DCONFIG_CODEC=0``.
* For a wired input, use the input connector shown in the board schematic. The SGTL5000 captures the left LINE_IN channel. The WM8960 captures the microphone input and can be used with a compatible headset microphone. The ES8389 captures the left ADC channel.

Running the example
-------------------

1. Open the board's debug serial port in a UTF-8 terminal.
2. Send a lowercase ``b``. Recording starts immediately without Enter. At the recording prompt, speak one command and leave at least 60 ms of silence at the end of the two-second recording.
3. The terminal prints the command ID and text, for example ``Recognized [1]: 音量加``. If no command matches, it prints ``No command recognized``.
   The terminal also prints the time from starting capture to obtaining the result, including the two seconds of audio.
4. Send ``b`` again to start another recording.

Serial commands
---------------

Press Enter to submit a command. Pressing ``b`` starts recording immediately.

* ``add 打开台灯 da kai tai deng`` adds “turn on the desk lamp”. Use a name without spaces and supply 1 to 16 space-separated syllables in toneless pinyin, in pronunciation order.
* ``list`` or ``ls`` shows the ID, name and pronunciation of each command. Each new command takes the lowest available ID.
* ``del 打开台灯`` deletes by name and ``del 3`` deletes by ID. The alias ``rm`` accepts the same arguments.
* ``clear`` empties the command table. ``rec`` starts a recording. ``help`` or ``?`` displays help.

Edits take effect on the next recording. Resetting the board restores the startup command table.

Choosing voice commands
-----------------------

Background noise, the speaker's voice timbre and the coverage of the training data affect recognition accuracy.
Choose natural phrases of 3 to 5 syllables that name an action and its object, such as “turn on the desk lamp” (打开台灯) or “check the battery level” (查询电量).
Avoid very short phrases and repeated adjacent syllables. Choose commands that sound distinct from one another.
