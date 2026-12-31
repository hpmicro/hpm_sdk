.. _netx_duo_sntp_client:

Netx Duo Sntp Client
========================================

Overview
--------

The netx duo sntp client example shows netx sntp client functions. This example enables a sntp client. The client will try to get time information from server 192.168.1.2.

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

When the example runs successfully, it will print phy link status periodically until its status becomes Up. Following message is displayed in the terminal:
The program will request time data in a fixed point manner, and when the time is obtained, it will be printed to the terminal. Note: The routine requires that the root partition of the sntp server cannot be greater than 5 seconds.


.. code-block:: console

   Enet phy init passed !
   Enet link up: RTL8211F@2, speed 1000M, full duplex
   year [2023] :month [5]: day [5] :hour  [11]: min  [21]: second  [51]
   SNTP updated
   Time: 3892245711.435 sec.

