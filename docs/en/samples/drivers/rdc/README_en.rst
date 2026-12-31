.. _rdc:

RDC
===

Use this example to read the resolver's mechanical angle on the debug serial port.

Hardware setup
--------------

1. Connect the resolver driver board to the development board's motor interface. Follow the board's :ref:`RDC pin description <board_resource>` to connect the excitation signal and both I/Q feedback signals.
2. Connect the four-pole-pair **SG52-4-G12.7** resolver to the driver board and supply the driver board with 14 V.
3. Connect the development board's debug serial port to your computer and open a serial terminal at 115200 baud.

Run the example
---------------

1. Build and download ``samples/drivers/rdc`` for your development board.
2. Hold the rotor still at the desired zero position, reset the development board, and wait for the first ``theta`` reading before moving the rotor.
3. Turn the rotor slowly and watch ``theta``. It shows the mechanical angle in degrees relative to the startup position, in the range [0°, 360°).

Example serial output:

.. code-block:: console

    theta:0.000000.
    theta:20.500000.

If the terminal reports a calibration failure, check the driver board’s 14 V supply, the excitation connection, and both I/Q feedback connections. Hold the rotor still at the same position and reset the board to retry.
