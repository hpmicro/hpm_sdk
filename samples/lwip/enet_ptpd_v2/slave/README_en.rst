.. _enet_ptpd_v2_slave:

enet_ptpd_v2_slave
==================================

Overview
----------

This example runs the ptpd v2 (IEEE 1588-2008) slave on the ENET port adapter.

- The slave follows Sync / Follow_Up from the master and steers the local PTP clock
- Pdelay_Req / Pdelay_Resp measure the link delay (P2P)
- RX / TX timestamps are taken by the ENET hardware and carried in the pbuf

Three projects are provided: `baremetal`, `rtos/freertos` and `rtos/rtthread`.

Board Settings
----------------

* Connect the PC USB port to the PWR DEBUG port with a USB Type-C cable
* Connect the board to the L2 network of the master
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
- ptpd: `SLAVE_ONLY=TRUE`, slave only, no BMC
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

     enet_ptpd_v2_slave baremetal
     [lwip_conf] en0 IPv4 192.168.100.208/255.255.255.0 gw 192.168.100.1
     [lwip_enet] [I: hpm_lwip_enet_phy_adjust_link:1739]: en0(RTL8211F@2): link up speed=1000M duplex=full
     (D 1651074125.015135580) event POWER UP
     (D 1651074125.018740660) state PTP_INITIALIZING
     (D 1651074125.044157460) state PTP_SLAVE
     (D 1651074125.047849780) state PTP_SLAVE
     enet_ptpd_v2_slave: slave started
     (D 1651074126.747913740) event MASTER_CLOCK_CHANGED
     (D 1651074126.752589900) state PTP_UNCALIBRATED
     (D 1651074141.112989780) updateClock: one-way delay averaged (P2P):           0s           0ns
     (D 1651074141.121401060) updateClock: offset from master:             -14s  -335431060ns
     (D 1651074142.096353340) updateClock: one-way delay averaged (P2P):           0s           0ns
     (D 1651074142.104777340) updateClock: offset from master:               0s      -92080ns
     ...
     (D 1651074257.109141320) updateClock: offset from master:               0s          13ns
     (D 1651074258.092814240) updateClock: one-way delay averaged (P2P):           0s        3329ns
     (D 1651074258.101243260) updateClock: offset from master:               0s           2ns
