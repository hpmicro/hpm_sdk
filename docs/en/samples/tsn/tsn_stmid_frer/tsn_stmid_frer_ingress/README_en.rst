.. _tsn_stmid_frer_ingress:

tsn_stmid_frer_ingress
==========================================

Overview
--------

This example shows TSN frame identification and redundancy elimination (IEEE 802.1CB)

- Observe information of frames

  - The observed frames are the frame after redundancy elimination algorithms.

  - The sequence number of frame is the same as the original frame

  - "Presented Frames" indicates the number of frames that have been recovered.

- Both CMake-selected ports can receive

  - After any one cable is unplugged, frames on the remaining paths are still recovered and Presented Frames continues to increase.

Board Settings
--------------

- Connect a USB port on PC to the PWR DEBUG port on the development board with a USB Type-C cable

- Connect the same CMake-selected ports to the board running tsn_stmid_frer_egress

  .. code-block:: text

     EVK-A (egress)                     EVK-B (ingress)
       Port1 --------------------------> Port1   (default)
       Port2 --------------------------> Port2   (default)
       Port3 optional CB member if enabled on both ends

Project Configurations
----------------------

- Enable two or three of APP_USE_TSW_PORT1 / APP_USE_TSW_PORT2 / APP_USE_TSW_PORT3 in CMakeLists.txt

- Default is Port1 + Port2; Port1 + Port3, Port2 + Port3, or all three ports are also valid

- ACTCTL: pass the same ``-DAPP_TSN_CB_ACTCTL`` as egress. ``=0`` keeps the destination MAC and VLAN tag. ``=1`` matches the destination MAC after the tag is removed and restores ``APP_TSN_CB_DEST_MAC``. ``=3`` matches the destination MAC after the tag is inserted and restores ``APP_TSN_CB_DEST_MAC``

- SRC: pass the same ``-DAPP_TSN_CB_VLAN_SRC_VID=<vid>`` as egress. With ACTCTL 0 the listener member ports are trunk and match that VID

- CAM: pass the same ``-DAPP_TSN_CB_TALKER_CAM_VID`` and ``-DAPP_TSN_CB_LISTENER_CAM_VID`` as egress, together with ACTCTL 0 or 1. Do not pass them when ACTCTL is 0 and SRC is set, or when ACTCTL is 3

- PVID: pass the same ``-DAPP_TSN_CB_PORT_PVID`` as egress. ACTCTL 0, 1, and 3 all use this value

Run Example
-----------

- Compiling and Downloading

- Running log is shown in the serial terminal as follows:


.. code-block:: console

     This is a TSW demo: CB Stmid Frer Ingress
     CB multipath: Port1 + Port2
     TSW phy init passed !
     Port1 Link Status: Up
     Link Speed:  100Mbps
     Link Duplex: Full duplex
     Port2 Link Status: Up
     Link Speed:  100Mbps
     Link Duplex: Full duplex
     Valid: 1, SID: 1, SeqNo: 0
     RX-Time: 20.295925680
     RX Frame Length: 54
     38 14 28 14 90 78 98 2c bc b1 9f 17 08 06 00 01 08 00 06 04 00 01 98 2c bc b1 9f 17 c0 a8 64 0a 00 00 00 00 00 00 c0 a8 64 05 00 00 00 00 00 00 00 00 00 00 00 00
     Presented Frames: 1

     Valid: 1, SID: 1, SeqNo: 1
     RX-Time: 20.799703960
     RX Frame Length: 54
     38 14 28 14 90 78 98 2c bc b1 9f 17 08 06 00 01 08 00 06 04 00 01 98 2c bc b1 9f 17 c0 a8 64 0a 00 00 00 00 00 00 c0 a8 64 05 00 00 00 00 00 00 00 00 00 00 00 00
     Presented Frames: 2

     Valid: 1, SID: 1, SeqNo: 2
     RX-Time: 21.303476990
     RX Frame Length: 54
     38 14 28 14 90 78 98 2c bc b1 9f 17 08 06 00 01 08 00 06 04 00 01 98 2c bc b1 9f 17 c0 a8 64 0a 00 00 00 00 00 00 c0 a8 64 05 00 00 00 00 00 00 00 00 00 00 00 00
     Presented Frames: 3

     Valid: 1, SID: 1, SeqNo: 3
     RX-Time: 21.807250010
     RX Frame Length: 54
     38 14 28 14 90 78 98 2c bc b1 9f 17 08 06 00 01 08 00 06 04 00 01 98 2c bc b1 9f 17 c0 a8 64 0a 00 00 00 00 00 00 c0 a8 64 05 00 00 00 00 00 00 00 00 00 00 00 00
     Presented Frames: 4

     Valid: 1, SID: 1, SeqNo: 4
     RX-Time: 22.311024700
     RX Frame Length: 54
     38 14 28 14 90 78 98 2c bc b1 9f 17 08 06 00 01 08 00 06 04 00 01 98 2c bc b1 9f 17 c0 a8 64 0a 00 00 00 00 00 00 c0 a8 64 05 00 00 00 00 00 00 00 00 00 00 00 00
     Presented Frames: 5

     Valid: 1, SID: 1, SeqNo: 5
     RX-Time: 22.814797840
     RX Frame Length: 54
     38 14 28 14 90 78 98 2c bc b1 9f 17 08 06 00 01 08 00 06 04 00 01 98 2c bc b1 9f 17 c0 a8 64 0a 00 00 00 00 00 00 c0 a8 64 05 00 00 00 00 00 00 00 00 00 00 00 00
     Presented Frames: 6
