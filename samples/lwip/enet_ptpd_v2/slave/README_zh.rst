.. _enet_ptpd_v2_slave:

enet_ptpd_v2_slave
==================================

概述
------

本示例在 ENET 端口适配层上运行 ptpd v2（IEEE 1588-2008）从钟。

- 从钟从主钟接收 Sync / Follow_Up，计算与主钟的偏差并修正本地 PTP 时钟
- 通过 Pdelay_Req / Pdelay_Resp 测量链路延时（P2P）
- RX / TX 时间戳由 ENET 硬件打戳，随 pbuf 传给 ptpd

提供三个工程：`baremetal`、`rtos/freertos`、`rtos/rtthread`。

硬件设置
------------

* 使用 USB Type-C 线缆连接 PC USB 端口和 PWR DEBUG 端口
* 使用以太网线缆把开发板接入 主钟 所在的二层网络
* 交换机需要放行 PTP 组播（224.0.1.129，UDP 319/320），或两板直连

工程配置
------------

- 以太网端口：使能 ENET0 或 ENET1 其中一个（`CONFIG_ENET0_EN` / `CONFIG_ENET1_EN` 二选一）；
  默认使用 `LWIP_CONF_IP0` 的静态地址（`CONFIG_ENET0_DHCP_EN=0`），改成 1 时由 DHCP 获取地址
- ptpd 在端口拿到地址之后才启动：静态地址在初始化时就已经生效，DHCP 则要等租约到达
- 时间戳：`CONFIG_HPM_ENET_LWIP_PTP_ENABLE=1`，板级在 `board_enet_get_bd_info_by_idx()`
  中打开 PTP 参考时钟并设置 `ptp_enable`
- ptpd：`SLAVE_ONLY=TRUE`，只做从钟，不参与 BMC
- 调度：周期 10 ms（`PTPD_PERIOD_MS`）。baremetal 在主循环里由 `sys_timeout` 驱动；
  FreeRTOS/RT-Thread 先用 `tcpip_callback` 把 ptpd 放进 tcpip 线程，再用 `sys_timeout`
  周期驱动，收发和状态机在同一线程，ptpd 的接收队列不需要额外加锁
- v2 的延时机制默认 P2P（`DEFAULT_DELAY_MECHANISM=P2P`），需要和对端一致

运行示例
------------

* 编译下载程序

* 串口终端显示如下信息：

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
