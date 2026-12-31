.. _tsn_stmid_frer_egress:

tsn_stmid_frer_egress
============================================

概述
------

本示例展示了TSN 帧识别以及帧冗余传输(IEEE 802.1CB)

- 观察帧识别结果

  - 帧成功识别后，由STMID模块生成递增的序列号，并传递给FRER模块添加R-Tag

- 冗余传输将同一帧转发到所选端口

  - TSW外设不具备数据帧分裂功能

- 在接收端， 需要另外一块开发板运行tsn_stmid_frer_ingress,  观察数据帧的恢复

硬件设置
------------

* 使用USB Type-C线缆连接PC USB端口和PWR DEBUG端口

* 双板对称对接CMake所选端口（收发两端必须同一组）

  .. code-block:: text

     EVK-A (egress)                     EVK-B (ingress)
       Port1 --------------------------> Port1   (default)
       Port2 --------------------------> Port2   (default)
       Port3 可选作成员，须在两端同时打开

工程配置
------------

- 在CMakeLists.txt中打开两口或三口：APP_USE_TSW_PORT1 / APP_USE_TSW_PORT2 / APP_USE_TSW_PORT3

- 默认Port1 + Port2；也可改为Port1 + Port3、Port2 + Port3，或同时打开三口

- ACTCTL：``-DAPP_TSN_CB_ACTCTL=0`` 不改目的 MAC 和 VLAN。``=1`` 去掉 TAG 并把目的 MAC 改成 ``APP_TSN_CB_ACT_MAC``。``=3`` 打上 ``APP_TSN_CB_ACT_VID``（默认 2）和 ``APP_TSN_CB_ACT_PCP`` 并改目的 MAC。ingress 传入同一个值，为 1 或 3 时把目的 MAC 还原成 ``APP_TSN_CB_DEST_MAC``

- SRC：``-DAPP_TSN_CB_VLAN_SRC_VID=<原VID>``。Talker 按该原 VID 匹配。ACTCTL 为 0 时该 TAG 留在线上，成员口为 trunk，查表 VID 就是该原 VID，端口 PVID 不能等于该原 VID。``=1`` 去掉该 TAG，该 VID 只用于剥标签前的流识别。``=3`` 换成 ``APP_TSN_CB_ACT_VID``，且该 VID 必须等于它

- CAM：``-DAPP_TSN_CB_TALKER_CAM_VID=<vid>`` 与 ``-DAPP_TSN_CB_LISTENER_CAM_VID=<vid>`` 只和 ACTCTL 为 0 或 1 一起用，作为查表 VID。ACTCTL 为 1，或 ACTCTL 为 0 且没有 SRC 时，不定义则为 1。ACTCTL 为 0 且定义了 SRC，以及 ACTCTL 为 3 时，不要传入这两个宏

- PVID：``-DAPP_TSN_CB_PORT_PVID=<vid>``，ACTCTL 为 0、1、3 都可以传入。不传时，ACTCTL 为 0 且定义了 SRC、以及 ACTCTL 为 3，端口 PVID 为 1；ACTCTL 为 1，或 ACTCTL 为 0 且没有 SRC，端口 PVID 等于查表 VID，若传入则须与两端查表 VID 相同。ACTCTL 为 3 时不能等于 ``APP_TSN_CB_ACT_VID``

运行示例
------------

* 编译下载程序

* 串口终端显示如下信息：


.. code-block:: console

     This is a TSW demo: CB Stmid Frer Egress
     CB multipath: Port1 + Port2
     TSW phy init passed !
     Port1 Link Status: Up
     Link Speed:  100Mbps
     Link Duplex: Full duplex
     Port2 Link Status: Up
     Link Speed:  100Mbps
     Link Duplex: Full duplex
     Stream Match Count: 1,  SeqNo: 1
     Stream Match Count: 2,  SeqNo: 2
     Stream Match Count: 3,  SeqNo: 3
     Stream Match Count: 4,  SeqNo: 4
     Stream Match Count: 5,  SeqNo: 5
     Stream Match Count: 6,  SeqNo: 6
