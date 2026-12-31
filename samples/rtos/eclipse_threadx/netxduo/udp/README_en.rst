.. _netx_duo_udp:

Netx Duo Udp
========================

Overview
--------

The netx duo udp example shows netx udp send and receive functions.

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

- When enabling DHCP, please note that the IP address represented by macro ECHO_SERVER_ADDRESS should be accessible through the gateway.

Running the example
-------------------

When the example runs successfully, it will send udp message **"ABCDEFGHIJKLMNOPQRSTUVWXYZ "**  to **ECHO_SERVER_ADDRESS : ECHO_SERVER_PORT** (192.168.1.2:7777) through port **ECHO_SEND_PORT** (7777) and then wait for receive udp message with a timeout. It will print phy link status periodically until its status becomes **Up** . If received udp message, it will also print it to the console. Following message is displayed in the terminal:

.. code-block:: console

   NetXDuo is running
   IP address: 192.168.1.223
   Mask: 255.255.255.0
   Enet phy init passed !
   Enet link up: RTL8211F@2, speed 1000M, full duplex
   No response from server 1
   No response from server 2
   No response from server 3
   No response from server 4
   Receive response: abcdefg 5
   Receive response: abcdefg 6
   Receive response: abcdefg 7
   Receive response: abcdefg 8
   Receive response: abcdefg 9
   Receive response: abcdefg 10
   Receive response: abcdefg 11

