.. _bissc_control_component:

BiSS-C Control Communication Component
======================================

Overview
--------

The BiSS-C control communication component implements the BiSS-C CDM/CDS protocol on
the HPM SEI peripheral while cyclic position data continues to use the normal
BiSS frame.

The component supports:

- Addressed command frames and broadcast command frames.
- Single and sequential register read access.
- Single and sequential register write access.
- Rejection responses for non-implemented or protected registers.
- Application-defined slave register contents and per-address access
  permissions.
- A mandatory 14-consecutive-zero CDM recovery sequence before returning to
  idle.

SEI DATA Register Use
---------------------

The component requires one 32-bit SEI DATA register in each direction. The
application selects these registers through two macros:

.. code-block:: c

   #define BISSC_CONTROL_CDM_DATA_IDX SEI_DAT_6
   #define BISSC_CONTROL_CDS_DATA_IDX SEI_DAT_7

- ``BISSC_CONTROL_CDM_DATA_IDX`` selects the CDM register: master transmit and
  slave receive.
- ``BISSC_CONTROL_CDS_DATA_IDX`` selects the CDS register: master receive and
  slave transmit.

``SEI_DAT_6`` and ``SEI_DAT_7`` are only the sample assignments. Select two
different DATA registers that are available in the application and are not
used by other data channels. All SEI and BiSS-C component configuration below
uses these macros, so changing the definitions updates the assignment
consistently.

The DATA registers operate as circular bit buffers. The component reads
``DAT[STS].BIT_IDX`` to identify the physical bit used by the next BiSS cycle
and updates that slot through ``DAT.SET`` or ``DAT.CLR``. Sequential accesses
therefore reuse the same DATA registers when crossing a 32-bit boundary.

Before initializing the component, configure both DATA registers for data
mode, MSB first, non-reversed word order, and a 32-bit word. Set first_bit
and max_bit to 31, and last_bit and min_bit to 0. The control initialization
functions initialize data values and bit pointers. The application configures
the DATA format, transceiver, SEI instructions, and latch events.

Enable the Component
--------------------

Enable the component before calling ``find_package`` in the application
``CMakeLists.txt``:

.. code-block:: cmake

   set(CONFIG_HPM_BISSC_CONTROL 1)

Then include the public header:

.. code-block:: c

   #include "hpm_bissc_control.h"

Concurrent Calls and Application Scheduling
-------------------------------------------

Context Scheduling
^^^^^^^^^^^^^^^^^^

The application arranges serialized access to each protocol context for request
submission, abort, error reports, frame service, and result copying, together
with related SEI engine and DATA resets. The application owns scheduling and
synchronization.

A recommended design assigns protocol operations to one execution context.
Other tasks or ISRs send requests and errors through shared buffers or event queues,
and the protocol owner publishes result snapshots. Depending on the application,
the owner can be a dedicated task, a protocol ISR, or a group of ISRs that do
not preempt one another. Applications with all callers in task context can
also serialize access with a mutex. Each arrangement must complete frame
service after CDS reception and before CDM transmission during the same
frame's timeout.

Request and Result Exchange
^^^^^^^^^^^^^^^^^^^^^^^^^^^

The master sample uses shared request/result buffers and processes one request
at a time. ``control_request`` holds the pending request, ``control_result``
holds the completed result, and ``control_mailbox_state`` tracks buffer use.

1. The main loop fills ``control_request`` and the data buffer, then sets
   ``control_mailbox_request`` to indicate a pending request.
2. LATCH3 calls ``bissc_master_submit()`` when the component is idle, sets
   ``control_mailbox_active`` on acceptance, and calls
   ``bissc_master_service_frame()`` for each frame.
3. On completion, the ISR copies the result to ``control_result`` and sets
   ``control_mailbox_result`` to indicate a result awaiting consumption.
4. The main loop reads and prints the result and data, then sets
   ``control_mailbox_empty`` before accepting another request.

SEI and the disconnect timer share ``BISSC_CONTROL_IRQ_PRIORITY`` so their
ISRs execute sequentially. Under this scheduling arrangement, the disconnect
ISR resets SEI, reports link loss, and publishes the result.

The samples declare shared state, requests, and results as ``volatile``.
The sender fills the structure before assigning its state. The receiver
observes that state and copies the data. This arrangement targets one core
with a main loop and non-preempting ISRs. After reading and printing the
result, the main loop marks the buffers as idle for the next request.

Master Usage
------------

Initialization
^^^^^^^^^^^^^^

After configuring the two DATA registers, initialize the SEI engine and master
context before enabling the engine:

.. code-block:: c

   static bissc_master_context_t control;
   sei_engine_config_t engine_config = { 0 };

   /* CTRL[ENGINE][PTR_CFG].DAT_CDM selects the DATA register used by CDM. */
   engine_config.arming_mode = sei_arming_wait_trigger;
   engine_config.data_cdm_idx = BISSC_CONTROL_CDM_DATA_IDX;
   engine_config.data_base_idx = SEI_DAT_0;
   engine_config.init_instr_idx = 0;
   engine_config.wdg_enable = false;
   sei_engine_config_init(BOARD_SEI, BOARD_SEI_CTRL, &engine_config);

   bissc_master_control_init(&control,
                             BOARD_SEI,
                             BOARD_SEI_CTRL,
                             BISSC_CONTROL_CDM_DATA_IDX,
                             BISSC_CONTROL_CDS_DATA_IDX);

``engine_config.data_cdm_idx`` and the CDM argument passed to
``bissc_master_control_init`` must both use
``BISSC_CONTROL_CDM_DATA_IDX``. The ``DAT_CDM`` field does not select CDS; its
register is selected by the SEI receive instruction and the CDS argument to
``bissc_master_control_init``.

Submitting a Request
^^^^^^^^^^^^^^^^^^^^

Submit commands or register accesses through ``bissc_master_request_t``. The
following example reads six consecutive registers:

.. code-block:: c

   static uint8_t read_data[6];
   bissc_master_request_t request = {
       .type = bissc_master_request_register_read,
       .operation.register_read = {
           .slave_id = 0,
           .register_address = 0x42,
           .register_count = sizeof(read_data),
           .data = read_data,
       },
   };

   bissc_master_submit(&control, &request);

The request structure is copied by ``bissc_master_submit``. Read and write data
buffers must remain valid until the request completes. Keep write buffer
contents stable during the request. A read buffer holds at least
``register_count`` bytes; each validated byte is written to its position.

Register requests use slave IDs 0..7, addresses ``0x00..0x7f``, and counts 1..64.
A count of one selects single-byte access; larger counts select sequential
access. The complete address range of a request lies within either
``0x00..0x3f`` or ``0x40..0x7f``. The data pointer refers to valid storage.

``bissc_master_submit()`` returns ``status_success`` when it accepts a request.
Obtain the transaction result after frame processing completes.
Invalid arguments return ``status_invalid_argument``; a busy context returns
``status_fail``. Submit the next request when the context is idle.

Command Codes
^^^^^^^^^^^^^

``bissc_master_command_request_t.command`` has type ``bissc_command_code_t``
and represents the two-bit CMD field. Its meaning depends on addressing mode.
Choose the corresponding enumeration constant when filling ``operation.command``.

``slave_mask`` represents the 8-bit IDS field. Zero selects broadcast. A nonzero
mask selects an addressed command, with bit n selecting slave ID n. For example,
``0x05`` selects IDs 0 and 2. A mask of ``0xff`` addresses IDs 0..7 and requires
IDA acknowledgment.

.. list-table:: BiSS commands
   :header-rows: 1
   :widths: 10 45 45

   * - CMD
     - Addressed
     - Broadcast
   * - 00
     - Activate Process Data channels of selected slaves
     - Deactivate Process Data channels of all slaves
   * - 01
     - Deactivate control communication of selected slaves
     - Activate control communication of all slaves
   * - 10
     - Standard Operation for a bus coupler, or a device-defined function
     - Feedback Operation for bus couplers; reserved for other devices
   * - 11
     - Device-defined function
     - Reserved

For example, activate the Process Data channel of slave ID 0.

.. code-block:: c

   bissc_master_request_t request = {
       .type = bissc_master_request_command,
       .operation.command = {
           .slave_mask = 1U,
           .command = bissc_command_addressed_activate_process_data,
       },
   };

   bissc_master_submit(&control, &request);

Broadcast requests use ``slave_mask=0`` and the
corresponding ``bissc_command_broadcast_*`` constant. The component handles
command frame transport and receive callbacks. The application implements the
device action. CMD=00 affects Process Data channels and frame length; CMD=01
affects control communication and ID assignment. Select commands according to
the device's supported functions.

Frame Service Timing
^^^^^^^^^^^^^^^^^^^^

Call ``bissc_master_service_frame`` once per BiSS frame, as soon as the CDS bit
of the current frame has been received. The function processes that CDS bit
and prepares the CDM bit transmitted in the same cycle. The SEI then continues
receiving Process Data (position and status in this sample) and its CRC,
providing time to update CDM before timeout.

The master sample configures LATCH3 to trigger when the SEI instruction pointer
leaves the CDS receive instruction. The LATCH3 ISR calls ``bissc_master_service_frame``.

.. code-block:: c

   void isr_sei(void)
   {
       if ((irq_flag & sei_irq_latch3_event) != 0U) {
           bissc_master_service_frame(&control);
       }
   }

Keep the interrupt path short. Store diagnostic events in the ISR and print
them from the main loop.

CDM Bit Transmission
^^^^^^^^^^^^^^^^^^^^

When the SEI operates as a BiSS-C master, the following two instructions
together transmit one CDM bit:

.. code-block:: c

   sei_set_instr(BOARD_SEI, instr_idx++, SEI_INSTR_OP_WAIT,
                 SEI_INSTR_M_CK_HIGH, SEI_DATA_CONST_1,
                 SEI_DATA_CONST_1, 0);
   sei_set_instr(BOARD_SEI, instr_idx++, SEI_INSTR_OP_RECV,
                 SEI_INSTR_M_CK_HIGH, SEI_DATA_CONST_0,
                 SEI_DATA_CONST_1, 0);

The first ``WAIT`` instruction drives the current CDM bit onto the CLK line
while CLK remains high during the timeout. After transmission, the second
``RECV`` instruction advances the bit pointer of the CDM DATA register selected
by ``engine_config.data_cdm_idx`` so that it points to the bit for the next
cycle.

The physical CDM level transmitted by BiSS-C is the inverse of the logical CDM
bit. A DATA register cannot apply this inversion automatically. The master
component therefore inverts each logical CDM bit in software before writing it
to the CDM DATA register. Logical idle ``CDM=0`` is stored as a physical one,
so the CDM circular buffer is initialized to ``0xffffffff``.

Register Start Handshake
^^^^^^^^^^^^^^^^^^^^^^^^

Each register data byte begins with start bit S. After the master sends CDM
S=1, the slave returns CDS S=1 when it is ready to transfer that byte.

For reads, both the first and subsequent bytes allow a delayed CDS start.
While preparing data, the slave returns CDS=0 and the master repeats CDM S=1
in each BiSS frame. After receiving CDS S=1, the master receives that byte's
data and CRC in subsequent frames. During data reception the master sends
zero. The slave ignores the 13 CDM bits following S when parsing that byte,
while continuing to detect the 14-consecutive-zero CDM recovery sequence.

For writes, the first byte requires an immediate CDS S=1. A missing start
produces ``bissc_master_result_transfer_error`` and enters recovery.
Subsequent bytes of a sequential write allow a delayed CDS start. While the
slave returns CDS=0, the master repeats CDM S=1 in each frame. Upon receiving
CDS S=1, the master prepares and transmits the data MSB in that same BiSS
frame, followed by the remaining data bits and CRC.

Each CDS=0 wait response increments the busy counter. CDS S=1 resets it.
The build macro ``BISSC_REGISTER_START_BUSY_MAX_CNT`` sets the limit, with a
default of 20. On the 20th consecutive CDS=0 response the master ends the
access with ``bissc_master_result_timeout`` and enters recovery. Each byte
has an independent counter. Elapsed time depends on the BiSS frame period.

Set this macro for the component sources after ``find_package``, for example
with ``sdk_compile_definitions(BISSC_REGISTER_START_BUSY_MAX_CNT=20)``.

Sequential Register Access Acknowledgment
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

After each data byte and its CRC, the slave sends stop bit P through CDS to
indicate whether the next register address accepts the current access mode.
The master validates the current byte and CRC before processing P.

- ``P=0`` means the next address accepts the access. The current byte counts
  as completed. If the request has more bytes, the master sends another CDM
  start S and the slave processes the next byte at the incremented address.
- ``P=1`` means the next address rejects the access, for example because it
  is unimplemented, protected, or at a sequential access boundary. The valid
  current byte still counts as completed. If more bytes were requested, the
  master enters recovery with ``bissc_master_result_sequence_terminated``
  and reports the next address as the failed address.

Once all requested bytes are complete, the master enters recovery and returns
success. The availability of the next address indicated by P does not affect
that result.

For example, if 0x1f is readable and 0x20 is unimplemented, the slave returns
P=1 after the data and CRC for 0x1f. A two-byte read from 0x1f completes one
byte and reports failed address 0x20. A single-byte read from 0x1f succeeds.

Reading the Result
^^^^^^^^^^^^^^^^^^

Poll ``bissc_master_is_complete`` and obtain the result through
``bissc_master_get_result``. Normal transactions publish their result after
14 zero CDM bits have been transmitted and the master has returned to idle.
See “Return to Idle” for link-loss notification and recovery.

In ``bissc_master_result_t``, ``code`` identifies the transaction outcome.
For register requests, ``requested_count`` and ``completed_count`` identify
the requested and completed byte counts. The first ``completed_count`` bytes
of a read buffer are available to the application. Completed writes remain
committed if a later byte fails. ``failed_address`` identifies the relevant
address for rejection, busy-count exhaustion, CRC error, or sequence
termination. Interpret other outcomes through ``code``.

Addressed commands record the selected and acknowledged ID masks through
``selected_ids`` and ``acknowledged_ids``. Broadcast commands omit IDA, so a
successful result indicates completion of the transmission sequence.
``bissc_master_get_result()`` preserves the completion flag. The next accepted
request clears it.

After calling ``bissc_master_abort()``, continue frame service until recovery
finishes with ``bissc_master_result_aborted``, then reuse the data buffer.

Slave Usage
-----------

Register RAM Shadow
^^^^^^^^^^^^^^^^^^^

BiSS slaves use a 7-bit register address in the range ``0x00..0x7f``. The
component provides ``bissc_slave_register_memory_t`` as a RAM shadow type, but
the application owns its instance and defines the register contents and the
implemented, readable, and writable attributes for each address:

.. code-block:: c

   static bissc_slave_register_memory_t registers;

   bissc_slave_register_memory_init(&registers);
   /* Register values may be copied from EEPROM to registers.memory here. */
   bissc_slave_register_set_access(&registers, 0x10, true, true, true);
   bissc_slave_register_set_access(&registers, 0x42, true, true, false);
   registers.memory[0x10] = 0x5a;
   registers.memory[0x42] = 0x12;

``bissc_slave_register_memory_init`` clears the RAM shadow and all access
attributes. Applications using EEPROM should copy the initial values into
``registers.memory`` after calling it.

Use ``bissc_slave_register_set_access()`` to configure implemented, readable,
and writable attributes per address. The RAM backend prepares its response
immediately after a start bit and processes each byte in memory.

The protocol accesses register RAM in the context calling
``bissc_slave_service_frame()``. With SEI ISR service, perform register reads
and writes in RAM. For persistent registers, update the RAM shadow first and
write changes to EEPROM later from the main loop or an application task.

Initialization
^^^^^^^^^^^^^^

Initialize the SEI engine and slave context before enabling the engine:

.. code-block:: c

   static bissc_slave_context_t control;
   sei_engine_config_t engine_config = { 0 };

   /* CTRL[ENGINE][PTR_CFG].DAT_CDM selects the DATA register used by CDM. */
   engine_config.arming_mode = sei_arming_direct_exec;
   engine_config.data_cdm_idx = BISSC_CONTROL_CDM_DATA_IDX;
   engine_config.data_base_idx = SEI_DAT_0;
   engine_config.init_instr_idx = 0;
   engine_config.wdg_enable = true;
   engine_config.wdg_action = sei_wdg_exec_exception_instr;
   engine_config.wdg_instr_idx = 0;
   engine_config.wdg_time = 5000;
   sei_engine_config_init(BOARD_SEI, BOARD_SEI_CTRL, &engine_config);

   bissc_slave_control_init(&control,
                            BOARD_SEI,
                            BOARD_SEI_CTRL,
                            BISSC_CONTROL_CDM_DATA_IDX,
                            BISSC_CONTROL_CDS_DATA_IDX,
                            0,
                            &registers);

``engine_config.data_cdm_idx`` and the CDM argument passed to
``bissc_slave_control_init`` must both use
``BISSC_CONTROL_CDM_DATA_IDX``. The slave SEI send instruction and component
initialization select ``BISSC_CONTROL_CDS_DATA_IDX`` for CDS.

Frame Service and Callback
^^^^^^^^^^^^^^^^^^^^^^^^^^

Call ``bissc_slave_service_frame`` after the SEI timeout instruction has
captured the current CDM bit. The function prepares CDS for the following BiSS
frame.

Register a command callback through ``bissc_slave_set_command_callback()``.
It receives ``user_data``, the two-bit ``command``, and a ``broadcast`` flag.
The application interprets the command together with the flag. The callback
runs in the context calling ``bissc_slave_service_frame()``. With SEI ISR
service, record events or schedule deferred work in the callback, and perform
lengthy operations and printing in the main loop or a task.

.. note::

   The slave SEI instruction enables timeout detection with
   ``SEI_INSTR_S_CK_TIMEOUT_EN``. At the end of the timeout event, the SEI
   samples the physical CDM level on the CLK line, stores it in the CDM DATA
   register selected by ``engine_config.data_cdm_idx``, and advances that
   register's bit pointer. ``bissc_slave_service_frame`` then inverts the
   sampled physical value in software to recover the logical CDM bit.

Register Rejection
^^^^^^^^^^^^^^^^^^

For the first invalid register, the slave inverts the returned W bit:

- Write request ``RW=01`` returns ``RW=00``.
- Read request ``RW=10`` returns ``RW=11``.

An invalid header CRC or an unmatched ID causes the slave to ignore the
remaining frame without accessing registers. A rejected first address, missing
data start, or invalid data also prevents further accesses until recovery.

A write commits after a valid start, access permission, complete data byte,
CRC, and CDM stop. The slave uses CDS P to acknowledge access to the next
address. See “Sequential Register Access Acknowledgment” under Master Usage
for the corresponding master actions.

Return to Idle
--------------

Every successful, rejected, aborted, or failed master transaction enters the
14-zero recovery state. The slave independently counts consecutive zero CDM
bits and resets its parser after the 14th zero. A new master request is not
accepted during this recovery period.

The master also sends 14 zero CDM bits before the request header to establish
the control frame boundary. Each BiSS frame carries one CDM and one CDS bit,
so control transactions progress over successive BiSS frames.

On link loss, stop and reset the SEI engine and DATA pointers, call
``bissc_master_report_link_loss``, and restart the engine. An active request
immediately reports transfer failure and releases its buffers. Completion may
then be true while busy remains true. New requests are accepted after 14 zero
CDM cycles complete on the recovered link. Use
``bissc_master_report_transfer_error`` for ordinary TRX errors.

After a slave hardware watchdog or transfer error, stop the engine, rewind
instructions and Process Data pointers, call ``bissc_slave_reset()``, and
restart the engine. The function resets the control parser, CDM/CDS values,
and their pointers while retaining the application's register RAM, access
attributes, and command callback.

Component Scope
---------------

The component provides CDM/CDS protocol processing for addressed commands,
broadcast commands, and single-byte and sequential register accesses.
The application specifies the slave ID through the ``slave_id`` argument of
``bissc_slave_control_init()`` and handles commands through a registered callback.

After header CRC validation, the slave checks the second start bit S before
returning IDA for an addressed command and invoking the callback on a valid EX.
An invalid second S stops command processing until 14 zero CDM bits restore
framing. Broadcast commands also validate this start bit.

The component supports control communication with configured slave IDs.
The following protocol features and integration flows are not yet supported.

- Dynamic slave ID assignment at the start of each control frame.
- IDL8 overflow detection and ID management for more than eight slaves.
- CDS forwarding and coordinated processing within multi-slave chains.
- Dedicated Short/Reduced Frame SEI integration and automatic frame switching.

CMD=00/01 support command frame transport and callbacks. The application
implements Process Data channel activation, control communication enablement,
and the associated ID assignment and SEI frame configuration changes. Command
callbacks provide the integration point for these device actions. With real
devices, adjust master and slave frame configurations to match command effects.

An addressed command sends seven zero cycles between the second S and EX,
receives all eight IDA0..7 bits, and prepares EX in the frame receiving IDA7.

Reference Samples
-----------------

The companion samples demonstrate communication with one fixed-ID slave,
including normal BiSS frame configuration, a master serial request menu,
slave RAM registers, and command callbacks.

- ``samples/drivers/sei/master/bissc``
- ``samples/drivers/sei/slave/bissc``
