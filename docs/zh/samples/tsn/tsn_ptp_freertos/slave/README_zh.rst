.. _tsn_ptp_freertos_slave:

tsn_ptp_freertos_slave
============================================

概述
------

本示例展示了TSN PTP Master的功能

- Master与Slave通过gPTP协议通讯，从而实现Slave端的时钟同步

硬件设置
------------

* 使用USB Type-C线缆连接PC USB端口和PWR DEBUG端口

* 使用以太网线缆连接开发板TSN RGMII端口另一个块开发板的TSN RGMII端口

工程配置
------------

- 可选 ``-DPTP4TSYNC_BOOT_VERBOSE=1``，打印 ``add domain`` 、 ``add port`` 、 ``set prio`` 等启动流水。默认关闭

运行示例
------------

* 编译下载程序

* 串口终端显示如下信息：


.. code-block:: console

   This is a TSW demo: PTP Slave
   TSW phy init passed !
   starting task 'syn eth0' ... done
   PTP4TSYNC | SYNC INTERVAL TIMER : 125 ms
   PTP4TSYNC | ANNOUNCE INTERVAL TIMER : 1000 ms
   PTP4TSYNC | PDELAY INTERVAL TIMER : 1000 ms
   PTP4TSYNC | logSync=-3 logAnnc=0 logPdelay=0
   PTP4TSYNC | defer tx pdreq=1 annc=1
   PTP4TSYNC | syncReceiptTimeout=3 announceReceiptTimeout=3
   PTP4TSYNC | prio1=254 prio2=255 clockClass=248
   Link Status: Down
   Link Status: Up
   Link Speed:  1000Mbps
   Link Duplex: Full duplex
   PTP4TSYNC | assign sync source to domain 0
   domain 0 slave t=1726133427.100366719 gmOffset=-5ns delay=18904ns ppb=-6924 skip=0 last=ch

