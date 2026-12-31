.. _tsn_cqf:

tsn_cqf
==================================================

Overview
--------

This example shows TSN cyclic queuing and forwarding (IEEE802.1 Qch) on one QCH channel.

- One CQF stream enters TQ0 and is stored in the TQ0/TQ1 pair. Each TAS entry opens one queue of the pair for 10 ms.
- One reference stream stays on TQ2. TQ2 stays open in both entries, so this stream is not held by the QCH pair.
- Watch both streams with an Ethernet packet capture tool on a PC.

Board Settings
--------------

- Connect a USB port on PC to the PWR DEBUG port on the development board with a USB Type-C cable

- Connect an Ethernet port on PC to a RGMII port on the development board with an Ethernet cable

Project Configurations
----------------------

- None. The default schedule is two TAS entries of 10 ms, a 20 ms cycle, and a 3 s base time.
- The sample sends one 60-byte ARP frame on TQ0 and one on TQ2 every 1 ms.
- The channel, queues, and TAS intervals come from the ``APP_CQF_*`` macros in ``inc/cqf.h``. Override those macros to change them.

Run Example
-----------

- Compiling and Downloading

- Running log is shown in the serial terminal as follows:


.. code-block:: console

     This is a TSW demo: Cyclic Queuing and Forwarding
     TSW phy init passed !
     Link Status: Down (Port3)
     Link Status: Up (Port3)
     Link Speed:  1000Mbps
     Link Duplex: Full duplex
     CQF stream TQ0, reference stream TQ2, store pair TQ0/TQ1
     TAS cycle 20000000 ns, ARP frame 60 bytes
     QCH0: queue_mask 0x01, phase_line 0, buffer_num 0
     TAS entry0: state 0x05, tas_gpio 0x01, interval 10000000 ns
     TAS entry1: state 0x06, tas_gpio 0x00, interval 10000000 ns
     seq 1000


- With the cable connected, the link lines are printed while the sample waits for the TAS configuration, before the QCH and TAS lines. ``seq`` is printed every 1000 frame pairs.

- Run an Ethernet packet capture tool

  - set a filter rule: eth.src == 98:2c:bc:b1:9f:17 and arp

    **Note: There is a necessary adjustment for "eth.src" according to the actual TSN mac**

  - The byte after the ``CQF`` marker in the frame padding is the stream id. Stream 0 is the CQF stream and leaves in about 10 ms bursts. Stream 2 is the reference stream.
