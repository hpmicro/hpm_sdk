.. _sei_master_connect_tamagawa_encoder:

SEI Master: Connect TAMAGAWA Encoder
========================================================================

Overview
----------

This demo shows SEI interface read TAMAGAWA encoder position data and automatically calculate sampling/update delay time, then print related information by uart console.

configuration
--------------

- HIPERFACE encoder is TS5700N8401.

- Connect master's SEI pins DATA_P/DATA_N to encoder data pins.

- Connect encoder VDD/GND to board +5V/GND.

Running the example
-------------------

- On a watchdog timeout, the example stops periodic triggering and the SEI engine,
  then waits 1 s in the main loop before resetting the communication state and retrying.
  On a transfer error, the example prints ``TRX Error!`` and skips position output for that interrupt.
  The normal communication period is 20 ms.

- To check reconnection, keep the connected devices powered and disconnect DATA_P/DATA_N, then reconnect them.
  After ``WDG Active!``, the console prints ``Restarting sei communication!`` following the retry delay.
  Check that position output resumes after reconnection; further watchdog timeouts cause delayed retries
  if communication is still unavailable.

- When the example runs successfully, the console shows the following log. Rotate the encoder and the ST and MT value will change.


.. code-block:: console

   ----------------------------------------------------------------------
   $$\   $$\ $$$$$$$\  $$\      $$\ $$\
   $$ |  $$ |$$  __$$\ $$$\    $$$ |\__|
   $$ |  $$ |$$ |  $$ |$$$$\  $$$$ |$$\  $$$$$$$\  $$$$$$\   $$$$$$\
   $$$$$$$$ |$$$$$$$  |$$\$$\$$ $$ |$$ |$$  _____|$$  __$$\ $$  __$$\
   $$  __$$ |$$  ____/ $$ \$$$  $$ |$$ |$$ /      $$ |  \__|$$ /  $$ |
   $$ |  $$ |$$ |      $$ |\$  /$$ |$$ |$$ |      $$ |      $$ |  $$ |
   $$ |  $$ |$$ |      $$ | \_/ $$ |$$ |\$$$$$$$\ $$ |      \$$$$$$  |
   \__|  \__|\__|      \__|     \__|\__| \_______|\__|       \______/
   ----------------------------------------------------------------------
   SEI master tamagawa sample
   Started sei engine!
   MT:0x8888, ST:0xa5a5, ALMC:0, CRC:0xd, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5a6, ALMC:0, CRC:0xe, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5a7, ALMC:0, CRC:0xf, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5a8, ALMC:0, CRC:0, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5a9, ALMC:0, CRC:0x1, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5aa, ALMC:0, CRC:0x2, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5ab, ALMC:0, CRC:0x3, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5ac, ALMC:0, CRC:0x4, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5ad, ALMC:0, CRC:0x5, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5ae, ALMC:0, CRC:0x6, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5af, ALMC:0, CRC:0x7, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5b0, ALMC:0, CRC:0x18, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5b1, ALMC:0, CRC:0x19, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5b2, ALMC:0, CRC:0x1a, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5b3, ALMC:0, CRC:0x1b, TimeDelta:462*0.1us

