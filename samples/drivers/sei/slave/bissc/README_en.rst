.. _sei_slave_simulate_bissc_encoder:

SEI Slave: Simulate BiSS-C Encoder
==================================

Overview
--------

This sample simulates a BiSS-C encoder and implements the slave control
channel. It supports addressed and broadcast commands, single and sequential
register accesses, CRC checking, invalid-register rejection, and the mandatory
14 consecutive zero CDM cycles before returning to idle.

``BISSC_CONTROL_CDM_DATA_IDX`` selects the 32-bit circular DATA register that
receives CDM, and ``BISSC_CONTROL_CDS_DATA_IDX`` selects the register that
transmits CDS. The sample maps them to ``SEI_DAT_6`` and ``SEI_DAT_7`` by
default; users can change both macros according to DATA register availability.

Slave Register Memory
---------------------

The sample allocates a RAM shadow for the 7-bit slave register address space
``0x00..0x7f`` and configures the implemented, readable, and writable
attributes in the application. Its register map provides:

- Writable registers at ``0x00..0x3f``, except ``0x20``.
- Profile ID ``0x1234`` at ``0x42..0x43``, read-only and big-endian.
- Serial number ``0x01020304`` at ``0x44..0x47``, read-only and big-endian.
- Device and manufacturer identification at ``0x78..0x7f``, read-only.

The remaining addresses (``0x40..0x41`` and ``0x48..0x77``) are unimplemented.
Writable registers start at zero. Device ID at ``0x78..0x7d`` contains
``10 20 30 40 50 60``; manufacturer ID at ``0x7e..0x7f`` contains ``01 a5``.
Writes update RAM. Restarting the sample restores these initial values.

Address ``0x20`` is deliberately not implemented to test the rejection
response. An invalid first access inverts the returned W bit. An invalid later
sequential address returns CDS stop as one after the current byte, without
accessing the next address. The valid current byte still counts as completed.
An invalid header CRC, unmatched ID, missing data start, or rejected first
address prevents further register accesses until 14 zero CDM bits restore framing.

Configuration
-------------

- Use two development boards, one master and one slave.
- Run ``samples/drivers/sei/master/bissc`` on the master board.
- Connect DATA_P/DATA_N, CLKO_P/CLKO_N to CLKI_P/CLKI_N, and GND.

Use the board's SEI pin and transceiver configuration. ``BISSC_SLAVE_ID``
defaults to zero, matching the companion master's register requests.

Frame Service and Recovery
--------------------------

The sample transmits a 12-bit multi-turn value, a 12-bit single-turn value,
two status bits, and a 6-bit CRC. LATCH0 updates the simulated position.
LATCH1 calls ``bissc_slave_service_frame()`` after the timeout instruction to
parse this frame's CDM and prepare the next frame's CDS. The command callback
records events and the main loop prints them. A position snapshot is published
every 200 frames, approximately every 200 ms with the companion master's
default 1 ms frame period.

Command notifications and position snapshots each use a shared buffer.
Shared state and payloads are declared ``volatile``. The ISR checks for an empty
slot, writes the payload, then sets ready. The main loop observes ready, copies
the complete payload into local variables, then clears ready to release the slot.
This sample uses one core with a SEI ISR and main loop. An occupied slot retains its pending
notification and skips publication of a new one while protocol processing and
position updates continue. Console notifications serve demonstration and
diagnostics. Applications recording every command can use an event queue.

Watchdog and transfer errors use ``volatile bool`` flags. The SEI ISR sets the
flag, and the main loop clears an observed flag before printing diagnostics.
Repeated errors while a flag is set may share one notification.

On a watchdog or transfer error, the sample resets SEI and control parsing
while preserving register RAM. A sequence of 14 zero CDM bits restores the
control frame boundary.

Running the Sample
------------------

Start this sample before the master. Use 115200 baud for the console.
Position data continues while control communication is active.
Addressed and broadcast commands are reported by the
console.

Command Notifications
^^^^^^^^^^^^^^^^^^^^^

Pressing ``1`` and ``2`` on the master produces these notifications respectively.

.. code-block:: console

   Control command:0, broadcast:0
   Control command:1, broadcast:1

Key ``1`` selects Addressed CMD=00; key ``2`` selects Broadcast CMD=01.
The sample uses commands to demonstrate callbacks. Process Data transmission
continues after notification. The application implements device actions
according to command semantics.

Register Access
^^^^^^^^^^^^^^^

For master keys ``3`` through ``9``, the slave handles register accesses in
the SEI ISR and returns data or access acknowledgment through CDS. Compare
the corresponding results and data on the master console. The slave console
continues to report periodic position data, command notifications, and errors.

.. list-table:: Register test modes
   :header-rows: 1
   :widths: 10 45 45

   * - Master input
     - Slave action
     - Expected master result
   * - ``3``
     - Read Profile ID and serial number from ``0x42..0x47``
     - result=0, completed=6/6, data ``12 34 01 02 03 04``
   * - ``4``
     - Validate write data and CRC, then store the value at RAM address ``0x10``
     - result=0, completed=1/1; the first write value is ``5a``
   * - ``5``
     - Read device and manufacturer identification from ``0x78..0x7f``
     - result=0, completed=8/8, data ``10 20 30 40 50 60 01 a5``
   * - ``6``
     - Validate each byte and write the three incrementing values to RAM addresses ``0x10..0x12``
     - result=0, completed=3/3; initially ``11 22 33``, then ``12 23 34``
   * - ``7``
     - Read the current contents of RAM addresses ``0x10..0x12``
     - After ``6``, result=0, completed=3/3, reading back the most recent write
   * - ``8``
     - Reject unimplemented first address ``0x20``, returning RW=11 for the read
     - result=7, completed=0/1, failed address=0x20
   * - ``9``
     - Return data and CRC for ``0x1f``, then P=1 to reject next address ``0x20``
     - result=8, completed=1/2, failed address=0x20; default read data ``00``

These initial values assume the slave's default RAM configuration after
restart. The first ``4`` after master restart writes ``5a``; subsequent uses
increment the value. To check that write separately, enter ``7`` after the
first ``4`` and before ``6``, expecting ``5a 00 00``. Keep the slave running
after ``6`` and use ``7`` to verify the sequential write. Each use of ``6``
increments all three write bytes by one. The master's common read-request
function clears its receive buffer before submission. Each validated read byte
updates the buffer, and the first ``completed_count`` bytes are valid for the
current request.

The RAM backend immediately returns CDS start. For EEPROM, load the RAM shadow
in the application and persist changes outside interrupts. The sample uses
fixed ID 0, normal frames, and command callbacks.
