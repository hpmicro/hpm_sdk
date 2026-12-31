.. _dhc_4lines_dshot1200_en:

DHC 4-line DShot1200
====================

Transmit a 16-bit DShot1200 test pattern on four data outputs at a target bit rate of 1.2 Mbit/s.
The example rounds the full bit period to the nearest source clock cycle before splitting it
into low and high phases. With a 200 MHz source clock, the internal clock uses 83 low cycles
and 84 high cycles for a bit rate of approximately 1.1976 Mbit/s.

Data layout
-----------

The four TX outputs are four rows. Each row sends 16 bits per frame, arranged as two byte columns. A U32 TX DMA access transfers one byte from each of the four rows. Each frame uses two accesses.

Connections
-----------

TX0 through TX3 are logical signal names used by the example. Refer to the selected board's DHC pin description for the corresponding hardware signals and pin locations.

Capture TX0 through TX3 with a logic analyzer and use SCLK as the timing reference. Share ground with the development board.

.. image:: ../../../../../../samples/drivers/dhc/dhc_4lines_dshot1200/doc/4lines_dshot.png
   :alt: Example waveforms for four DShot outputs
