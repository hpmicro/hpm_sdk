.. _enet_ptpd_v1_slave:

enet_ptpd_v1_slave
==================================

Overview
----------

This example runs the ptpd v1 (IEEE 1588-2002) slave on the ENET port adapter.

- The slave follows Sync / Follow_Up from the master and steers the local PTP clock
- Delay_Req / Delay_Resp measure the link delay
- RX / TX timestamps are taken by the ENET hardware and carried in the pbuf,
  see `unit_test/lwip/ptpd_slave_v1`

Three projects are provided: `baremetal`, `rtos/freertos` and `rtos/rtthread`.

Board Settings
----------------

* Connect the PC USB port to the PWR DEBUG port with a USB Type-C cable
* Connect the board RGMII port to the L2 network of the master
* The master must send IEEE 1588-2002 Sync (multicast 224.0.1.129, UDP 319/320)
* The switch must forward that multicast group, or connect the slave directly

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

Run Example
--------------

* Build and flash the application

* The console shows:

  .. code-block:: console

     enet_ptpd_v1_slave baremetal
     [lwip_conf] en0 IPv4 192.168.100.208/255.255.255.0 gw 192.168.100.1
     [lwip_enet] [I: hpm_lwip_enet_phy_adjust_link:1739]: en0(RTL8211F@2): link up speed=1000M duplex=full
     (D 1651074125.015119720) event POWER UP
     (D 1651074125.021918000) state PTP_INITIALIZING
     (D 1651074125.105389440) state PTP_LISTENING
     (D 1651074125.112587600) state PTP_SLAVE
     enet_ptpd_v1_slave: slave started
     (D 1651074125.140887080) state PTP_UNCALIBRATED
     (D 1651074127.161448640) one-way delay:           0s          0ns
     (D 1651074127.167319480) offset from master:      -1s -101476720ns
     (D 1651074128.150802200) one-way delay:           0s          0ns
     (D 1651074128.156675120) offset from master:      0s     -93260ns
     ...
     (D 1651074265.157992060) offset from master:      0s         15ns
     (D 1651074266.152210660) one-way delay:           0s       4051ns
     (D 1651074266.158081780) offset from master:      0s         32ns
