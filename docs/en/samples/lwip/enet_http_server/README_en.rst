.. _enet_http_server:

enet_http_server
================================

Overview
--------

This example shows how to run the lwIP HTTP server on the new ENET port
framework (`hpm_ethernetif` + `lwip_conf`). Only the bare-metal (NO_SYS)
variant is provided.

Board Settings
--------------

- Connect a USB port on PC to the PWR DEBUG port on the development board with a USB Type-C cable

- Connect an Ethernet port on PC to the RGMII port on the development board with an Ethernet cable

Project Configurations
----------------------

- Ethernet port: `CONFIG_ENET0_EN=1` and `CONFIG_ENET1_EN=0` in `CMakeLists.txt`
  (this sample uses the RGMII port only)

- IPv4: static address by default. `LWIP_DHCP` is 0 and
  `CONFIG_ENET0_DHCP_EN` is 0. To use DHCP, set both
  `LWIP_DHCP` (in `inc/lwipopts.h`) and `CONFIG_ENET0_DHCP_EN`
  (in `CMakeLists.txt`) to 1.

Run Example
-----------

- Compiling and Downloading

- Running log is shown in the serial terminal as follows:

  .. code-block:: console

   [lwip_conf] en0 IPv4 192.168.100.208/255.255.255.0 gw 192.168.100.1
   enet_http_server: http server started

- Open a browser on the PC and enter http://192.168.100.208, or use:

  .. code-block:: console

   curl http://192.168.100.208/

  The lwIP default page is served:

  .. image:: ../../../../../samples/lwip/enet_http_server/doc/lwip_httpsrv.png
     :alt:
