.. _enet_ptpd_v1_slave:

enet_ptpd_v1_slave
==================================

概述
------

本示例在 ENET 端口适配层上运行 ptpd v1（IEEE 1588-2002）从钟。

- 从钟从主钟接收 Sync / Follow_Up，计算与主钟的偏差并修正本地 PTP 时钟
- 通过 Delay_Req / Delay_Resp 测量链路延时
- RX / TX 时间戳由 ENET 硬件打戳，随 pbuf 传给 ptpd，参考 `unit_test/lwip/ptpd_slave_v1`

提供三个工程：`baremetal`、`rtos/freertos`、`rtos/rtthread`。

硬件设置
------------

* 使用 USB Type-C 线缆连接 PC USB 端口和 PWR DEBUG 端口
* 使用以太网线缆把开发板的 RGMII 端口接入主钟所在的二层网络
* 主钟需要发送 IEEE 1588-2002 的 Sync（组播 224.0.1.129，UDP 319/320）
* 交换机需要放行该组播组，或从钟与主钟直连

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

运行示例
------------

* 编译下载程序

* 串口终端显示如下信息：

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
