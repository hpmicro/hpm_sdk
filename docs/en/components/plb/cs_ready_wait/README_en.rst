.. _plb_cs_ready_wait_component:

PLB CS/READY WAIT Logic
=======================

Overview
--------

Some parallel-interface devices operate in FEMC ASYNC SRAM wait mode. While
CS is active low, a falling edge of OE or WE causes the device to drive its
READY signal low. Once the data is ready, the device drives READY high. The
time required to prepare the data varies.

However, this READY signal does not meet the FEMC WAIT timing requirement:
WAIT must be low before the falling edge of OE/WE. A separate WAIT signal
must therefore be generated for FEMC.

.. image:: ../../../../../components/plb/cs_ready_wait/doc/femc_async_sram_wait_mode.png

This component uses one PLB Type-B channel to generate a WAIT signal that
meets the FEMC timing requirement from CS and READY edges.

* A CS falling edge or READY falling edge clears WAIT.
* A READY rising edge or CS rising edge sets WAIT.
* With no relevant edge, WAIT keeps its current state.

The waveform is shown below:

.. image:: ../../../../../components/plb/cs_ready_wait/doc/cs_ready_wait.png

TRGMUX performs edge detection, while PLB Type-B stores the state and produces
the output. WAIT is updated on the next PLB clock after an event reaches PLB.

Design
------

TRGMUX edge inputs
~~~~~~~~~~~~~~~~~~

Each PLB Type-B channel has four TRGM inputs. The component configures them as
follows:

.. list-table:: Type-B input assignment
   :header-rows: 1

   * - Type-B input
     - Signal
     - TRGM output configuration
   * - IN0
     - CS falling edge
     - ``trgm_output_pulse_at_input_falling_edge``
   * - IN1
     - READY rising edge
     - ``trgm_output_pulse_at_input_rising_edge``
   * - IN2
     - READY falling edge
     - ``trgm_output_pulse_at_input_falling_edge``
   * - IN3
     - CS rising edge
     - ``trgm_output_pulse_at_input_rising_edge``

The Type-B LUT index is formed from ``IN3 IN2 IN1 IN0``:

.. code-block:: text

   slice = (IN3 << 3) | (IN2 << 2) | (IN1 << 1) | IN0

State values and output
~~~~~~~~~~~~~~~~~~~~~~~

The Type-B data cell uses only two state values:

* CMP0 = 1, the asserted WAIT state;
* CMP1 = 0, the cleared WAIT state;
* OUT0 uses ``plb_cmp_mode_ge`` against CMP0, so OUT0 is high for state 1 and low for state 0.

OUT0 is routed through TRGMUX to ``wait_output_trgmux`` as the WAIT output.

LUT state transitions
~~~~~~~~~~~~~~~~~~~~~

With no edge, the LUT operation is ``plb_slice_opt_keep``. A READY rising edge
or CS rising edge selects ``plb_slice_opt_get_cmp0_val``. A CS falling edge or
READY falling edge selects ``plb_slice_opt_get_cmp1_val``.

Set events have priority. If a rising edge and a falling edge arrive in the
same PLB clock, WAIT is set.

.. list-table:: Type-B LUT
   :header-rows: 1

   * - IN3
     - IN2
     - IN1
     - IN0
     - slice
     - Next state
   * - 0
     - 0
     - 0
     - 0
     - 0
     - Keep
   * - 0
     - 0
     - 0
     - 1
     - 1
     - 0
   * - 0
     - 0
     - 1
     - 0
     - 2
     - 1
   * - 0
     - 0
     - 1
     - 1
     - 3
     - 1
   * - 0
     - 1
     - 0
     - 0
     - 4
     - 0
   * - 0
     - 1
     - 0
     - 1
     - 5
     - 0
   * - 0
     - 1
     - 1
     - 0
     - 6
     - 1
   * - 0
     - 1
     - 1
     - 1
     - 7
     - 1
   * - 1
     - 0
     - 0
     - 0
     - 8
     - 1
   * - 1
     - 0
     - 0
     - 1
     - 9
     - 1
   * - 1
     - 0
     - 1
     - 0
     - 10
     - 1
   * - 1
     - 0
     - 1
     - 1
     - 11
     - 1
   * - 1
     - 1
     - 0
     - 0
     - 12
     - 1
   * - 1
     - 1
     - 0
     - 1
     - 13
     - 1
   * - 1
     - 1
     - 1
     - 0
     - 14
     - 1
   * - 1
     - 1
     - 1
     - 1
     - 15
     - 1

Usage
-----

Enable the component in the application's ``CMakeLists.txt``:

.. code-block:: cmake

   set(CONFIG_HPM_PLB_CS_READY_WAIT 1)

Configure PLB and TRGMUX in the application:

.. code-block:: c

   #include "hpm_cs_ready_wait.h"

   plb_cs_ready_wait_config_t cfg = {
       .plb = HPM_PLB,
       .trgm = HPM_TRGM0,
       .plb_chn = plb_chn0,
       .cs_input_trgmux = HPM_TRGM0_INPUT_SRC_TRGM0_P10,
       .ready_input_trgmux = HPM_TRGM0_INPUT_SRC_TRGM0_P08,
       .wait_output_trgmux = HPM_TRGM0_OUTPUT_SRC_TRGM0_P12,
       .initial_wait = true,
   };

   plb_cs_ready_wait_init(&cfg);

Connect ``cs_input_trgmux`` and ``ready_input_trgmux`` to the actual CS and
READY signals, and ``wait_output_trgmux`` to the WAIT destination. P08, P10,
and P12 in this example only demonstrate TRGMUX selectors; actual pin
multiplexing must match the HPM6P00 EVK and external device schematic. Configure
the input pins for TRGM input, configure the output pin for TRGM output, and
call ``trgm_enable_io_output`` when required.

Timing and usage notes
----------------------

* The PLB clock must be enabled. Make sure the ``clock_plb0`` frequency meets
  the external bus WAIT timing requirement.
* Edge response latency is approximately one PLB clock, plus TRGMUX and IO
  path delay.
* ``initial_wait`` only seeds the initial state; it does not read the current
  CS level. Set it to ``true`` when CS is high at startup.
* The selected PLB channel and its four TRGM inputs are dedicated to this
  component. Other PLB logic using the same channel will overwrite this setup.
