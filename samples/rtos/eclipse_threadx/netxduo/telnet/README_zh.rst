.. _netx_duo_telnet:

Netx Duo Telnet Server
============================================

概述
------

这个例程演示了netx的telnet服务器功能。它实现了一个telnet服务器。

硬件设置
------------

用网线连接开发板和电脑/路由器/交换机

工程配置
------------

- 以太网连接：用网线连接开发板的 ENET 端口与 PC / 交换机

- PHY 无需在 sample 中配置：组件在初始化时通过 MDIO 读取 PHY ID，与驱动表匹配后自动加载
  （`hpm_enet_phy_create()`），未匹配到时回退到通用 PHY

- 新增 PHY 支持：在 `components/enet_phy/phy/` 下实现 `hpm_enet_phy_drv_t`
  （`phy_id` / `phy_id_mask` / `config_init` 等），在 `hpm_enet_phy.c` 的 `phy_drvs[]`
  中注册，并在 `components/enet_phy/CMakeLists.txt` 里加上 `sdk_src(phy/<name>.c)`；
  board 的 CMakeLists.txt 用 `set(ENV{CONFIG_HPM_ENET_PHY_<NAME>} 1)` 选中本板需要的驱动

运行现象
------------

当工程正确运行后,链接状态会被周期性的打印到终端上,直到链接状态为Up。以下消息会被打印到终端上:

.. code-block:: console

   Enet phy init passed !
   Enet link up: RTL8211F@2, speed 1000M, full duplex

当telnet客户端连接到服务器后,输入一个字符,这个字符会被回显到客户端中,特别的,输入 **q** 会导致服务端关闭链接。输入 **回车** 会换行。
