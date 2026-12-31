.. _netx_duo_tcp_server:

Netx Duo Tcp服务端
==============================

概述
------

这个例程演示了netx的tcp服务端功能。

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

当工程正确运行后,程序会监听端口 **ECHO_SERVER_PORT** (7777)。一旦有一个客户端连接到了服务端，程序会等待客户端发送数据直到收到数据、10秒没收到数据或者客户端关闭了链接。如果收到了客户端的数据，程序会将同样的数据返回给客户端，随后关闭链接。物理链接状态会被周期性的打印到终端上,直到链接状态为 **Up** 。以下消息会被打印到终端上:

.. code-block:: console

   Reference Clock: Internal Clock
   Enet phy init passed !
   NetXDuo is running

   IP address: 192.168.1.223

   Mask: 255.255.255.0

   Enet link up: RTL8211F@2, speed 1000M, full duplex
   A client is connected to the server.
   Receive data from client.
   Send data back to client success.
   Close the connection
   A client is connected to the server.
   Receive data from client.
   Send data back to client success.
   Close the connection
   A client is connected to the server.
   Failed to receive from the socket, reason 1.
   Close the connection

