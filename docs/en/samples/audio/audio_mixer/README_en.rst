.. _audio_mixer:

Audio Mixer
===========

Overview
--------

This example processes live 48 kHz stereo audio. The board debug console selects one of eight presets.

Board Setting
-------------

Use the onboard microphone or connect an external audio source to the board's line input (LINE_IN). Plug headphones into the onboard audio codec's headphone output.

Running the example
-------------------

Build the example with ``flash_xip`` and flash it to the board. The headphones play the clean input at startup. Open the debug console at 115200 baud, 8N1. Send a lowercase letter to switch presets. The console echoes the key. No Enter key is required.

* ``a`` Clean (default). Use the input as a listening reference.
* ``b`` Bass. Emphasizes kick drums and bass lines.
* ``c`` Telephone. Narrows the voice bandwidth.
* ``d`` Reverb. Use a short phrase or handclap to hear the stereo tail.
* ``e`` Clear voice. Reduces rumble, lowers background noise during pauses and brings out consonants.
* ``f`` Warm voice. Boosts the low midrange for a fuller sound.
* ``g`` Bright voice. Reduces low frequencies and emphasizes consonants for a sharper tone.
* ``h`` Auto volume. Raises quiet passages and turns down loud ones.
