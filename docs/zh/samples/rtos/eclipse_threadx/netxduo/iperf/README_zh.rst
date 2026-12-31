.. _tcp_udp_throughput_test:

TCP/UDP 吞吐率测试
==========================

概述
------

本示例通过iperf (https://iperf.fr/iperf-download.php) 测试TCP/UDP吞吐性能，共有如下四种模式：

- MCU用作TCP服务端 / PC用作TCP客户端

- MCU用作TCP客户端 / PC用作TCP服务端

- MCU用作UDP服务端 / PC用作UDP客户端

- MCU用作UDP客户端 / PC用作UDP服务端

硬件设置
------------

* 使用USB Type-C线缆连接PC USB端口和PWR DEBUG端口

* 使用以太网线缆连接PC以太网端口和开发板RGMII或RMII端口

工程配置
------------

- 以太网连接：用网线连接开发板的 ENET 端口与 PC / 交换机

- PHY 无需在 sample 中配置：组件在初始化时通过 MDIO 读取 PHY ID，与驱动表匹配后自动加载
  （`hpm_enet_phy_create()`），未匹配到时回退到通用 PHY

- 新增 PHY 支持：在 `components/enet_phy/phy/` 下实现 `hpm_enet_phy_drv_t`
  （`phy_id` / `phy_id_mask` / `config_init` 等），在 `hpm_enet_phy.c` 的 `phy_drvs[]`
  中注册，并在 `components/enet_phy/CMakeLists.txt` 里加上 `sdk_src(phy/<name>.c)`；
  board 的 CMakeLists.txt 用 `set(ENV{CONFIG_HPM_ENET_PHY_<NAME>} 1)` 选中本板需要的驱动

运行示例
------------

* 编译下载程序

* 待Link状态为Up后，使用浏览器访问网址http://192.168.1.223 (和demo中的配置相关，如启用了DHCP功能，请将地址替换为实际申请到的ip地址)，会打开如下iperf测试页面：


.. image:: ../../../../../../../samples/rtos/eclipse_threadx/netxduo/iperf/doc/netx_iperf_web.png
   :alt: Netx Iperf Web Page

* 使用pc端的iperf工具和web页面进行测试。(使用iperf命令行、jperf等gui工具均可)。注意：不支持iperf3。
