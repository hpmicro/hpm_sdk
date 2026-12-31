.. _tsn_ptp_freertos_slave:

tsn_ptp_freertos_slave
============================================

Overview
--------

This example shows a functionality of TSN PTP slave

- Master communicates with slave via the gPTP protocol.

Board Settings
--------------

- Connect a USB port on PC to the PWR DEBUG port on the development board with a USB Type-C cable

- Connect a TSN RGMII port on a development board with a TSN RGMII port on another development board

Project Configurations
----------------------

- Optional ``-DPTP4TSYNC_BOOT_VERBOSE=1`` prints boot lines such as ``add domain``, ``add port`` and ``set prio``. Default is off

Run Example
-----------

- Compiling and Downloading

- Running log is shown in the serial terminal as follows:


.. code-block:: console

     This is a TSW demo: PTP Slave
     TSW phy init passed !
     starting task 'syn eth0' ... done
     PTP4TSYNC | SYNC INTERVAL TIMER : 125 ms
     PTP4TSYNC | ANNOUNCE INTERVAL TIMER : 1000 ms
     PTP4TSYNC | PDELAY INTERVAL TIMER : 1000 ms
     PTP4TSYNC | logSync=-3 logAnnc=0 logPdelay=0
     PTP4TSYNC | defer tx pdreq=1 annc=1
     PTP4TSYNC | syncReceiptTimeout=3 announceReceiptTimeout=3
     PTP4TSYNC | prio1=254 prio2=255 clockClass=248
     Link Status: Down
     Link Status: Up
     Link Speed:  1000Mbps
     Link Duplex: Full duplex
     PTP4TSYNC | assign sync source to domain 0
     domain 0 slave t=1726133427.100366719 gmOffset=-5ns delay=18904ns ppb=-6924 skip=0 last=ch


