.. _tsn_cqf:

tsn_cqf
==================================================

概述
------

本示例展示 TSN 周期排队转发（IEEE802.1 Qch）在一个 QCH 通道上的输出。

- CQF 流进入 TQ0，存放在 TQ0/TQ1 这一对队列。每条 TAS entry 打开其中一条队列，时长 10 ms。
- 参考流留在 TQ2。两条 entry 都打开 TQ2，因此这路流不进入 QCH 缓存对。
- 在 PC 上用网络抓包工具观察这两路流。

硬件设置
------------

* 使用USB Type-C线缆连接PC USB端口和PWR DEBUG端口

* 使用以太网线缆连接PC以太网端口和开发板RGMII端口

工程配置
------------

- 无额外工程选项。默认两条 TAS entry 各 10 ms，周期 20 ms，base time 为 3 s。
- 每 1 ms 在 TQ0 和 TQ2 各发送一帧 60 字节 ARP。
- 通道、队列和 TAS 间隔由 ``inc/cqf.h`` 中的 ``APP_CQF_*`` 宏给出，可在编译前覆盖。

运行示例
------------

* 编译下载程序

* 串口终端显示如下信息：


.. code-block:: console

     This is a TSW demo: Cyclic Queuing and Forwarding
     TSW phy init passed !
     Link Status: Down (Port3)
     Link Status: Up (Port3)
     Link Speed:  1000Mbps
     Link Duplex: Full duplex
     CQF stream TQ0, reference stream TQ2, store pair TQ0/TQ1
     TAS cycle 20000000 ns, ARP frame 60 bytes
     QCH0: queue_mask 0x01, phase_line 0, buffer_num 0
     TAS entry0: state 0x05, tas_gpio 0x01, interval 10000000 ns
     TAS entry1: state 0x06, tas_gpio 0x00, interval 10000000 ns
     seq 1000


* 网线连上时，链路状态在等待 TAS 配置生效期间打印，位于 QCH 和 TAS 配置行之前。每发送 1000 对帧打印一次 ``seq``。

* 打开以太网抓包工具

  - 设置过滤规则：eth.src == 98:2c:bc:b1:9f:17 and arp

    注：若修改了示例 MAC，过滤规则里的 eth.src 要一起修改。

  - 帧填充里 ``CQF`` 标记的后一字节是 stream id。stream 0 是 CQF 流，大约每 10 ms 成批输出。stream 2 是参考流。
