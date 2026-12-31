.. _netx_duo_tcp_server:

Netx Duo Tcp server
======================================

Overview
--------

The netx duo tcp server example shows netx tcp server functions.

Board Setting
-------------

- Connect an Ethernet port on PC to a RGMII port or a RMII port on the development board with an Ethernet cable

Project Configuration
---------------------

- Ethernet connection: connect the board ENET port to the PC / switch with an
  Ethernet cable

- The PHY is not configured in the sample: the component reads the PHY ID over
  MDIO, matches it against the driver table and loads that driver
  (`hpm_enet_phy_create()`); it falls back to the generic PHY on no match

- Adding a new PHY: implement `hpm_enet_phy_drv_t` (`phy_id`, `phy_id_mask`,
  `config_init`, ...) under `components/enet_phy/phy/`, register it in
  `phy_drvs[]` in `hpm_enet_phy.c`, and add `sdk_src(phy/<name>.c)` to
  `components/enet_phy/CMakeLists.txt`; the board CMakeLists.txt selects the
  drivers it needs with `set(ENV{CONFIG_HPM_ENET_PHY_<NAME>} 1)`

Running the example
-------------------

When the example runs successfully, it will listen to port **ECHO_SERVER_PORT** (7777). Once a client connected, it will wait for receiving message from the client with a timeout 10 seconds. It will send data received from the client back to the client and then close the connection. It will print phy link status periodically until its status becomes **Up** . Following message is displayed in the terminal:

.. code-block:: console

   Reference Clock: Internal Clock
   Enet phy init passed !
   NetXDuo is running

   IP address: 192.168.1.223

   Mask: 255.255.255.0

   Enet link up: RTL8211F@2, speed 1000M, full duplex
   A client is connected to the server.
   Receive data from client.
   Send data back to client success.
   Close the connection
   A client is connected to the server.
   Receive data from client.
   Send data back to client success.
   Close the connection
   A client is connected to the server.
   Failed to receive from the socket, reason 1.
   Close the connection

