.. _netx_duo_ping:

Netx Duo Ping
==========================

Overview
--------

The netx duo ping example shows netx arp and icmp functions. This example enables ping response function.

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

When the example runs successfully, it will print phy link status periodically until its status becomes Up, and it will print ICMP packets received count periodically. Following message is displayed in the terminal:

.. code-block:: console

   NetXDuo is running
   IP address: 192.168.1.223
   Mask: 255.255.255.0
   received 0 ICMP packets
   Enet phy init passed !
   received 0 ICMP packets
   received 0 ICMP packets
   received 0 ICMP packets
   Enet link up: RTL8211F@2, speed 1000M, full duplex
   received 0 ICMP packets
   received 0 ICMP packets
   received 0 ICMP packets
   received 0 ICMP packets
   received 0 ICMP packets
   received 0 ICMP packets
   received 1 ICMP packets
   received 2 ICMP packets
   received 3 ICMP packets
   received 4 ICMP packets

