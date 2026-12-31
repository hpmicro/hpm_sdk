.. _enet_ptpd_v2_master:

enet_ptpd_v2_master
==================================

Overview
----------

This example runs the ptpd v2 (IEEE 1588-2008) master on the ENET port adapter.

- The master sends Sync / Follow_Up and answers Pdelay_Req (P2P delay mechanism)
- RX / TX timestamps are taken by the ENET hardware and carried in the pbuf

Three projects are provided: `baremetal`, `rtos/freertos` and `rtos/rtthread`.

Board Settings
----------------

* Connect the PC USB port to the PWR DEBUG port with a USB Type-C cable
* Connect the board to the L2 network of the slaves
* The switch must forward the PTP multicast (224.0.1.129, UDP 319/320), or connect the boards directly

Project Configurations
-------------------------

- Ethernet: enable either ENET0 or ENET1 (`CONFIG_ENET0_EN` / `CONFIG_ENET1_EN`);
  the static `LWIP_CONF_IP0` address is used by default (`CONFIG_ENET0_DHCP_EN=0`), set it
  to 1 to get the address from DHCP
- ptpd starts only after the port has an address: the static one is valid from init, a DHCP
  lease has to arrive first
- Timestamps: `CONFIG_HPM_ENET_LWIP_PTP_ENABLE=1`; the board enables the PTP
  reference clock and sets `ptp_enable` in `board_enet_get_bd_info_by_idx()`
- ptpd: `SLAVE_ONLY` is not defined, the BMC decides the role; it becomes master
  when no better master is present
- Scheduling: 10 ms (`PTPD_PERIOD_MS`). In baremetal the tick comes from a `sys_timeout`
  serviced by the main loop; FreeRTOS/RT-Thread move ptpd into the tcpip thread with
  `tcpip_callback` and re-arm the same `sys_timeout` there, so the raw API and the ptpd
  receive queues stay on one thread and need no extra locking
- v2 uses P2P delay by default (`DEFAULT_DELAY_MECHANISM=P2P`), it must match the peer

Run Example
--------------

* Build and flash the application

* The console shows:

  .. code-block:: console

     enet_ptpd_v2_master baremetal
     [lwip_conf] en0 IPv4 192.168.100.209/255.255.255.0 gw 192.168.100.1
     [lwip_enet] [I: hpm_lwip_enet_phy_adjust_link:1739]: en0(RTL8211F@2): link up speed=1000M duplex=full
     (D 1651074125.018113360) state PTP_INITIALIZING
     (D 1651074125.043563960) state PTP_SLAVE
     (D 1651074125.050431240) state PTP_MASTER
     (D 1651074125.054210040) SYNC INTERVAL TIMER : 1000
     enet_ptpd_v2_master: master started
