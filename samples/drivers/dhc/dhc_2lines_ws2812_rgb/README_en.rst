.. _dhc_2line_ws2812_grb_en:

DHC 2-line WS2812 GRB
=====================

Drive two 60-LED WS2812 strips with 800 kHz GRB data. The strips cycle through green, red, and blue.

Data layout
-----------

Each strip is a row and each LED is a column, for two rows of 60 columns. Each column sends three bytes in GRB order. A U16 TX DMA access transfers one byte of the same colour component from each of the two rows.

Connections
-----------

TX0 and TX1 are logical signal names used by the example. Refer to the selected board's DHC pin description for the corresponding hardware signals and pin locations.

Connect TX0 and TX1 to the data inputs of the two strips, one output per strip.

Power supply
------------

WS2812 strips draw substantial power. Power both strips from an external 5V/3A DC supply.
Connect the supply positive terminal to the 5V inputs of both strips. Connect the negative terminal to the strip grounds and the development board GND to establish a common ground.
