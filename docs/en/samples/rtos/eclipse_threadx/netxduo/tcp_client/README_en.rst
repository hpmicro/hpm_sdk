.. _netx_duo_tcp_client:

Netx Duo Tcp Client
======================================

Overview
--------

The netx duo tcp client example shows netx tcp client functions.

Board Setting
-------------

- Connect an Ethernet port on PC to a RGMII port or a RMII port on the development board with an Ethernet cable and ensure that 'SERVER-IPV4-ADDRESS' is accessible.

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

- When DHCP is enabled, make sure the tcp server `SERVER_IPV4_ADDRESS` is reachable.

Running the example
-------------------

When the example runs successfully, it will try to connect **SERVER_IPV4_ADDRESS : ECHO_SERVER_PORT** (192.168.1.2:7777). Once connected, it will send message **"ABCDEFGHIJKLMNOPQRSTUVWXYZ "**  to the host. Then waiting for receive message from the host forever until it really receive one or server close the connection. It will print phy link status periodically until its status becomes **Up** . If received message, it will also print it to the console. If server close the connection, the receive function will return immediately. Following message is displayed in the terminal:

.. code-block:: console

   NetXDuo is running
   IPv4 address: 192.168.1.223
   Mask: 255.255.255.0
   Enet phy init passed !
   Enet link up: RTL8211F@2, speed 1000M, full duplex
   Connecting to server: Connected
   Receive response: abcdefg
   Receive response: abcdefg
   Receive response: abcdefg
   Receive response: abcdefg
   No response from server

