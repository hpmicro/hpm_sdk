.. _sei_master_connect_bissc_encoder:

SEI Master: Connect BiSS-C Encoder
===================================

Overview
--------

This sample receives BiSS-C Process Data and implements control communication
for addressed/broadcast commands and single-byte/sequential register accesses.
The demonstration uses the companion slave with fixed ID 0 and normal BiSS frames.

Control communication uses two 32-bit circular DATA registers.
``BISSC_CONTROL_CDM_DATA_IDX`` selects CDM transmit storage and
``BISSC_CONTROL_CDS_DATA_IDX`` selects CDS receive storage. The defaults are
``SEI_DAT_6`` and ``SEI_DAT_7``. Configure them according to register availability.
Software updates bits using ``DAT[STS].BIT_IDX``, reusing these registers across
32-bit boundaries.

Application Interface and Timing
--------------------------------

Submit command, register_read, or register_write requests using
``bissc_master_request_t``. The main loop fills a shared request buffer and
marks it as pending. LATCH3 calls ``bissc_master_submit()`` when idle.
The component copies the request. Its buffers must
remain valid until completion. LATCH3 calls ``bissc_master_service_frame()``
after CDS reception to prepare CDM for the current frame's timeout.
The ISR services the protocol and saves diagnostic events. Printing occurs in
the main loop. Default baud rate is 1 MHz with a 1 ms frame period.

The application serializes component calls through shared request/result buffers.
SEI and the disconnect timer share ``BISSC_CONTROL_IRQ_PRIORITY``
so their ISRs do not preempt each other. The ISR publishes a result snapshot
to the shared result buffer. The main loop prints it and marks the buffers as
idle before accepting another request. ``control_mailbox_state`` tracks pending,
active, result-ready, and idle states. Shared state, requests, and results use
``volatile`` variables. The sender fills the payload before assigning its state;
the receiver copies it before releasing the slot. This sample uses one core
with a main loop and protocol ISRs that do not preempt one another.

Each read byte and subsequent sequential write bytes support delayed CDS start.
The build macro ``BISSC_REGISTER_START_BUSY_MAX_CNT`` sets the missing-start limit
(default 20 frames). Each CDS=0 response increments the counter. The 20th
consecutive missing start ends the request and begins recovery. CDS=1 resets
the counter, independently for each byte.
Normal completion follows 14 transmitted zero CDM bits.
On disconnection, ``bissc_master_report_link_loss()`` immediately publishes
failure. Busy remains true until 14 zero cycles complete on the recovered link.

Each BiSS frame receives one CDS bit and transmits one CDM bit, so a control
transaction spans multiple frames. Process Data contains a 12-bit multi-turn
value, a 12-bit single-turn value, two status bits, and a 6-bit CRC.
A position snapshot is published every 200 frames, approximately every 200 ms
at the default frame period.

Position snapshots and sampling-delay diagnostics each use a shared
buffer using volatile ready flags. The main loop copies data locally
before clearing ready for the next update. While occupied, the ISR retains the pending payload
and skips publication of a new diagnostic snapshot. Sampling-point changes,
TRX errors, and disconnections use ``volatile bool`` flags. The ISR sets the
flag, and the main loop clears an observed flag before printing diagnostics.
Repeated events while a flag is set may share one notification.

Hardware Connections
--------------------

- Use two boards running this sample and ``samples/drivers/sei/slave/bissc``.
- Connect DATA_P/DATA_N and master CLKO_P/CLKO_N to slave CLKI_P/CLKI_N.
- Connect both grounds.

Use the board's SEI pin and transceiver configuration. Match Process Data
lengths, bit order, and CRC settings on both ends. Set the frame period through
``BISSC_FRAME_PERIOD_US``.

Running the Sample
------------------

Start the slave before the master. Use 115200 baud and enter a single key.
The sample starts at the menu. Select an operation and wait for its result
to print before entering the next operation.

.. code-block:: console

   BiSS-C control demo:
     1 - addressed command (slave 0, command 0)
     2 - broadcast command (command 1, activate control communication)
     3 - read Profile ID + serial (0x42..0x47)
     4 - write single register (0x10, incrementing value)
     5 - read several registers (0x78..0x7F)
     6 - write several registers (0x10..0x12)
     7 - read back registers (0x10..0x12)
     8 - read unimplemented register (0x20)
     9 - read across rejected address (0x1F..0x20)
     h - show this menu

Test Conditions and Sequence
^^^^^^^^^^^^^^^^^^^^^^^^^^^^

These expected results use the companion slave's default register configuration.
Restart both boards, start the slave first, and enter keys ``1`` through ``9``
once in that order, waiting for each result. Registers ``0x10..0x12`` and
``0x1f`` initially contain zero. The first ``4`` after master restart writes
``5a``; subsequent uses write ``5b``, ``5c``, and so on.

All register reads use ``submit_control_register_read()`` to clear the entire
``demo_data`` array before submission, covering keys ``3``, ``5``, ``7``, ``8``,
and ``9``. Each validated read byte updates ``demo_data``. The first
``completed_count`` bytes reported in the result are valid for that request;
the remaining positions retain the zero value set before the read.
Key ``6`` has an independent sequence: ``11 22 33`` on
the first use, ``12 23 34`` on the second, then ``13 24 35``. Each byte wraps
as an 8-bit value. Key ``7`` should read back the most recent completed write.
The output below shows the first use of ``6``.

Key ``7`` reads current register contents. Complete the first ``6`` write and keep the
slave running to verify ``11 22 33``. To check ``4`` separately, enter
``7`` after the first ``4`` and before ``6``. With default initial values,
expect ``Read data: 5a 00 00``.

Expected Output
^^^^^^^^^^^^^^^

With the sequence above, the master control results should match the following
output. The first line of each group is the echoed input key. ``Queued``
indicates a pending request in the shared request buffer, followed by the transaction result.
Periodic ``MT/ST/EW/CRC``, timestamp, and ``delta`` diagnostics can appear
between these lines. Position data and timestamps vary during execution.
Compare the ``Control result``, ``Read data``, and ``Write data`` lines
for each control communication test.

.. code-block:: console

   1
   Queued, waiting for result...
   Control result:0, completed:0/0

   2
   Queued, waiting for result...
   Control result:0, completed:0/0

   3
   Queued, waiting for result...
   Control result:0, completed:6/6
   Read data: 12 34 01 02 03 04

   4
   Queued, waiting for result...
   Control result:0, completed:1/1
   Write data: 5a

   5
   Queued, waiting for result...
   Control result:0, completed:8/8
   Read data: 10 20 30 40 50 60 01 a5

   6
   Queued, waiting for result...
   Control result:0, completed:3/3
   Write data: 11 22 33

   7
   Queued, waiting for result...
   Control result:0, completed:3/3
   Read data: 11 22 33

   8
   Queued, waiting for result...
   Control result:7, completed:0/1, failed address:0x20

   9
   Queued, waiting for result...
   Control result:8, completed:1/2, failed address:0x20
   Read data: 00

Keys ``8`` and ``9`` test register rejection. Results 7 and 8 with the
completed counts shown above are expected. For ``9``, ``Read data: 00``
comes from completed address ``0x1f``; address ``0x20`` is rejected.

``Control result`` is the result enumeration value. Zero means success, 7 means
register_rejected, and 8 means sequence_terminated. ``completed`` reports
completed/requested bytes. Failed requests also print ``failed address``;
interpret it according to the result code. Command requests display byte counts
of ``0/0``. Partially completed
accesses also print their completed data.

The companion slave records a command in its callback and prints the command
and broadcast flag in its main loop. For keys ``1`` and ``2``, check the slave
console for ``Control command:0, broadcast:0`` and
``Control command:1, broadcast:1``, respectively. The master's ``0/0`` is the
command byte count. Broadcast omits IDA, so the slave notification confirms
reception. Key ``1`` uses ``slave_mask=1``; key ``2`` uses ``slave_mask=0``.
For these commands, the companion slave performs notification and printing while
Process Data transmission continues.
