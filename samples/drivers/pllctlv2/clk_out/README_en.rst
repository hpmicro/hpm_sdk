.. _pllctlv2_clk_out:

PLLCTLV2 CLOCK OUTPUT
=====================

Overview
--------

This example demonstrates PLL frequency configuration and clock output through the REF pin.

**Clock Output Configuration**

- Configure the PLL frequency through the **TEST_PLL_FREQ** macro.
- Configure the REF clock divider through the **TEST_PLL_DIV** macro.
- Observe the configured output clock with an oscilloscope.

Board Setting
-------------

- The configured PLL clock can be observed on the board clk_ref pin with an oscilloscope. Refer to the board's Pin Description for the pin information.

Running the example
-------------------

When the project runs correctly, the serial port terminal will output the following information.
Fields in angle brackets represent the current configuration and results.

.. code-block:: console

   PLLCTLV2 clock output example
   PLL<pll>CLK<output> / <divider>: <frequency_hz>Hz on <pin>
