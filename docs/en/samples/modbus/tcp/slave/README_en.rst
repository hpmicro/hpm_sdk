.. _modbus_tcp_slave:

modbus tcp slave
================================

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

.. code-block:: console

   LwIP Version: 2.1.2
   IPv4 Address: 192.168.100.10
   IPv4 Netmask: 255.255.255.0
   IPv4 Gateway: 192.168.100.1
   modbus tcp slave example
   [lwip_enet] [I: hpm_lwip_enet_phy_adjust_link:1739]: en0(RTL8211F@2): link up speed=1000M duplex=full
   server litened
   parse ok, recv master msg len:12
   parse ok, recv master msg len:12
   parse ok, recv master msg len:12
   parse ok, recv master msg len:12
