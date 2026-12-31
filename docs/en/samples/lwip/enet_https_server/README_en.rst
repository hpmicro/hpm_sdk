.. _enet_https_server:

enet_https_server
==================================

Overview
--------

This example shows how to run an HTTPS server with lwIP and mbedTLS on the new
ENET port framework (`hpm_ethernetif` + `lwip_conf`). Only the bare-metal
(NO_SYS) variant is provided.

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

- TLS: the mbedTLS test certificate/key are linked in. Replace them with a real
  certificate and key for production.

Run Example
-----------

- Compiling and Downloading

- Running log is shown in the serial terminal as follows:

  .. code-block:: console

   [lwip_conf] en0 IPv4 192.168.100.208/255.255.255.0 gw 192.168.100.1

   ***********************************************
    mbedTLS HTTPS Server example
   ***********************************************

- Open a browser on the PC and enter https://192.168.100.208 (accept the
  certificate warning of the test certificate), or use:

  .. code-block:: console

   curl -k https://192.168.100.208/

  .. image:: ../../../../../samples/lwip/enet_https_server/doc/lwip_mbedtls_https_server.png
     :alt: https_server
