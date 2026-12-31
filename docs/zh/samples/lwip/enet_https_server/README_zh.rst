.. _enet_https_server:

enet_https_server
==================================

概述
------

本示例演示在新的以太网口框架（`hpm_ethernetif` + `lwip_conf`）上，
使用 lwIP 和 mbedTLS 运行 HTTPS 服务器，仅提供裸机（NO_SYS）版本。

硬件设置
------------

* 使用USB Type-C线缆连接PC USB端口和PWR DEBUG端口

* 使用以太网线缆连接PC以太网端口和开发板RGMII端口

工程配置
------------

- 以太网端口：`CMakeLists.txt` 中 `CONFIG_ENET0_EN=1`、`CONFIG_ENET1_EN=0`
  （本示例只使用 RGMII 口）

- IPv4：默认静态地址。`LWIP_DHCP` 为 0、`CONFIG_ENET0_DHCP_EN` 为 0。
  如需 DHCP，把 `inc/lwipopts.h` 里的 `LWIP_DHCP` 和 `CMakeLists.txt` 里的
  `CONFIG_ENET0_DHCP_EN` 同时改为 1。

- TLS：使用 mbedTLS 自带的测试证书/私钥，量产请替换成正式证书。

运行示例
------------

* 编译下载程序

* 串口终端显示如下信息：

  .. code-block:: console

   [lwip_conf] en0 IPv4 192.168.100.208/255.255.255.0 gw 192.168.100.1

   ***********************************************
    mbedTLS HTTPS Server example
   ***********************************************

* 使用浏览器输入 https://192.168.100.208（测试证书会有告警，选择继续），或使用：

  .. code-block:: console

   curl -k https://192.168.100.208/

  .. image:: ../../../../../samples/lwip/enet_https_server/doc/lwip_mbedtls_https_server.png
     :alt: https_server
