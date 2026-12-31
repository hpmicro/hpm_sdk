.. _tsn_stmid_frer_ingress:

tsn_stmid_frer_ingress
==========================================

概述
------

本示例展示了TSN帧识别和冗余消除(IEEE 802.1CB)

- 观察帧信息

  - 所观察到的帧为经过冗余消除算法后的帧

  - 帧序号与原始帧一致

  - "Presendted Frames"表示当前已恢复的帧数量

- CMake所选端口均可收流

  - 拔断任一路网线后，其余路径上的帧仍被恢复，Presented Frames继续递增

硬件设置
------------

* 使用USB Type-C线缆连接PC USB端口和PWR DEBUG端口

* 与tsn_stmid_frer_egress对称对接CMake所选的同一组端口

  .. code-block:: text

     EVK-A (egress)                     EVK-B (ingress)
       Port1 --------------------------> Port1   (default)
       Port2 --------------------------> Port2   (default)
       Port3 可选作成员，须在两端同时打开

工程配置
------------

- 在CMakeLists.txt中打开两口或三口：APP_USE_TSW_PORT1 / APP_USE_TSW_PORT2 / APP_USE_TSW_PORT3

- 默认Port1 + Port2；也可改为Port1 + Port3、Port2 + Port3，或同时打开三口

- ACTCTL：与 egress 传入同一个 ``-DAPP_TSN_CB_ACTCTL``。``=0`` 不改目的 MAC 和 VLAN。``=1`` 按去掉 TAG 后的目的 MAC 查表并还原成 ``APP_TSN_CB_DEST_MAC``。``=3`` 按插入 TAG 后的目的 MAC 查表并还原成 ``APP_TSN_CB_DEST_MAC``

- SRC：与 egress 传入同一个 ``-DAPP_TSN_CB_VLAN_SRC_VID=<原VID>``。ACTCTL 为 0 时 listener 成员口为 trunk，并按该 VID 查表

- CAM：与 egress 传入同一个 ``-DAPP_TSN_CB_TALKER_CAM_VID`` 和 ``-DAPP_TSN_CB_LISTENER_CAM_VID``，只和 ACTCTL 为 0 或 1 一起用。ACTCTL 为 0 且定义了 SRC，以及 ACTCTL 为 3 时不要传入

- PVID：与 egress 传入同一个 ``-DAPP_TSN_CB_PORT_PVID``。ACTCTL 为 0、1、3 都使用该值

运行示例
------------

* 编译下载程序

* 串口终端显示如下信息：


.. code-block:: console

     This is a TSW demo: CB Stmid Frer Ingress
     CB multipath: Port1 + Port2
     TSW phy init passed !
     Port1 Link Status: Up
     Link Speed:  100Mbps
     Link Duplex: Full duplex
     Port2 Link Status: Up
     Link Speed:  100Mbps
     Link Duplex: Full duplex
     Valid: 1, SID: 1, SeqNo: 0
     RX-Time: 20.295925680
     RX Frame Length: 54
     38 14 28 14 90 78 98 2c bc b1 9f 17 08 06 00 01 08 00 06 04 00 01 98 2c bc b1 9f 17 c0 a8 64 0a 00 00 00 00 00 00 c0 a8 64 05 00 00 00 00 00 00 00 00 00 00 00 00
     Presented Frames: 1

     Valid: 1, SID: 1, SeqNo: 1
     RX-Time: 20.799703960
     RX Frame Length: 54
     38 14 28 14 90 78 98 2c bc b1 9f 17 08 06 00 01 08 00 06 04 00 01 98 2c bc b1 9f 17 c0 a8 64 0a 00 00 00 00 00 00 c0 a8 64 05 00 00 00 00 00 00 00 00 00 00 00 00
     Presented Frames: 2

     Valid: 1, SID: 1, SeqNo: 2
     RX-Time: 21.303476990
     RX Frame Length: 54
     38 14 28 14 90 78 98 2c bc b1 9f 17 08 06 00 01 08 00 06 04 00 01 98 2c bc b1 9f 17 c0 a8 64 0a 00 00 00 00 00 00 c0 a8 64 05 00 00 00 00 00 00 00 00 00 00 00 00
     Presented Frames: 3

     Valid: 1, SID: 1, SeqNo: 3
     RX-Time: 21.807250010
     RX Frame Length: 54
     38 14 28 14 90 78 98 2c bc b1 9f 17 08 06 00 01 08 00 06 04 00 01 98 2c bc b1 9f 17 c0 a8 64 0a 00 00 00 00 00 00 c0 a8 64 05 00 00 00 00 00 00 00 00 00 00 00 00
     Presented Frames: 4

     Valid: 1, SID: 1, SeqNo: 4
     RX-Time: 22.311024700
     RX Frame Length: 54
     38 14 28 14 90 78 98 2c bc b1 9f 17 08 06 00 01 08 00 06 04 00 01 98 2c bc b1 9f 17 c0 a8 64 0a 00 00 00 00 00 00 c0 a8 64 05 00 00 00 00 00 00 00 00 00 00 00 00
     Presented Frames: 5

     Valid: 1, SID: 1, SeqNo: 5
     RX-Time: 22.814797840
     RX Frame Length: 54
     38 14 28 14 90 78 98 2c bc b1 9f 17 08 06 00 01 08 00 06 04 00 01 98 2c bc b1 9f 17 c0 a8 64 0a 00 00 00 00 00 00 c0 a8 64 05 00 00 00 00 00 00 00 00 00 00 00 00
     Presented Frames: 6
