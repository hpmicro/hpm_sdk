.. _netx_duo_dual_port:

Netx Duo Dual Port
==========================

Overview
----------

This example demonstrates the dual network interface functionality of NetX. It enables responses to ping commands, starts a TCP client on network interface 0, and starts a TCP server on network interface 1.

Hardware Setup
-----------------

Connect the development board and PC/router/switch with an Ethernet cable

Project Configuration
------------------------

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

- This project only supports static IP address configuration. If DHCP is required, please refer to other netxduo examples to add DHCP-related code.

Running Behavior
------------------

When the project runs correctly, the link status will be periodically printed to the terminal until the link status is Up, and the number of received ICMP packets will also be periodically printed to the terminal.
For network interface 0, the program will attempt to connect to **SERVER_IPV4_ADDRESS : ECHO_SERVER_PORT** (192.168.100.3:7777). Once connected to the server, the program will send the message **"ABCDEFGHIJKLMNOPQRSTUVWXYZ "** to the server, then wait for the server to return data until data is actually received or the server closes the connection.
For network interface 1, the program will listen on port **ECHO_SERVER_PORT** (7777). Once a client connects to the server, the program will wait for the client to send data until data is received, 10 seconds pass without receiving data, or the client closes the connection. If data is received from the client, the program will return the same data to the client and then close the connection.
The following messages will be printed to the terminal.

.. code-block:: console

Enet1 Reference Clock: Internal Clock
NetXDuo is running
ETH0 IP address: 192.168.100.223
ETH0 Mask: 255.255.255.0
ETH1 IP address: 192.168.99.223
ETH1 Mask: 255.255.255.0
ETH0 received 0 ICMP packets, ETH1 received 0 ICMP packets
Enet phy init passed !
Enet phy init passed !
ETH0 received 0 ICMP packets, ETH1 received 0 ICMP packets
ETH0 received 0 ICMP packets, ETH1 received 0 ICMP packets
ETH0 received 0 ICMP packets, ETH1 received 0 ICMP packets
Enet link up: RTL8201F@2, speed 100M, full duplex
Enet link up: RTL8211F@2, speed 1000M, full duplex
ETH0 received 41 ICMP packets, ETH1 received 0 ICMP packets
ETH0 received 61 ICMP packets, ETH1 received 0 ICMP packets
ETH0 received 81 ICMP packets, ETH1 received 0 ICMP packets

