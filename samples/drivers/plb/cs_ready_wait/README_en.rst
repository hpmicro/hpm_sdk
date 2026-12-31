.. _plb_cs_ready_wait:

CS/READY to WAIT
=========================

Overview
--------

Demonstrated configuring PLB as a state machine that generates the WAIT signal from the CS and READY signals. WAIT stays high while CS is idle high, and follows the READY handshake during a transfer.

The WAIT signal is used for FEMC ASYNC SRAM wait mode, so that the generated WAIT can meet the FEMC WAIT signal timing requirement.

For more design information, please refer to :ref:`PLB CS/READY WAIT Component Description <plb_cs_ready_wait_component>`

Board Setting
-------------

- Please refer to the :ref:`PLB CS/READY WAIT Pins <board_resource>` for input and output signals

- Connect the CS and READY signals and use an oscilloscope or logic analyzer to observe CS, READY and WAIT.

Running the example
-------------------

- Compile and download the program, the console will output the following information:


.. code-block:: console

   PLB CS/READY WAIT demo.
   WAIT starts high, rises on CS/READY rising edges, and clears on CS/READY falling edges.


- Toggle the CS and READY inputs, and use an oscilloscope or logic analyzer to observe the WAIT output.

- WAIT keeps its current state when neither CS nor READY has an edge.
