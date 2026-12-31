.. _modbus_tcp_master:

modbus tcp master
==================================

Overview
--------

- This project demonstrates the modbus tcp master function

- In this example project, one board serves as tcp master and the other board serves as tcp slave. The master sends a read holding register and waits for the slave to respond to the request data.

Note
----

- When using enet for modbus communication and communicating with an tcp slave, you must reset the slave first and then the host.

- The default addresses are configured in common/network/eth/network.h: master 192.168.100.11, slave 192.168.100.10

Board Setting
-------------

- Connect a USB port on PC to the PWR DEBUG port on the development board with a USB Type-C cable

- Connect the RGMII port or a RMII port of the two boards.

Running the example
-------------------

- Run slave first, then master

- When the project runs correctly, the serial terminal will output the following information:


.. code-block:: console

   LwIP Version: 2.1.2
   IPv4 Address: 192.168.100.11
   IPv4 Netmask: 255.255.255.0
   IPv4 Gateway: 192.168.100.1
   modbus tcp master example
   [lwip_enet] [I: hpm_lwip_enet_phy_adjust_link:1739]: en0(RTL8211F@2): link up speed=1000M duplex=full
   client connected server
   recv slave msg len:29
   Hold Registers[0~9]:0x0000 0x0001 0x0002 0x0003 0x0004 0x0005 0x0006 0x0007 0x0008 0x0009

   recv slave msg len:29
   Hold Registers[0~9]:0x0000 0x0001 0x0002 0x0003 0x0004 0x0005 0x0006 0x0007 0x0008 0x0009

   recv slave msg len:29
   Hold Registers[0~9]:0x0000 0x0001 0x0002 0x0003 0x0004 0x0005 0x0006 0x0007 0x0008 0x0009
