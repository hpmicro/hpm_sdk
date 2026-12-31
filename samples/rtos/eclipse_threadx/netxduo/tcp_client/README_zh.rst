.. _netx_duo_tcp_client:

Netx Duo Tcp客户端
==============================

概述
------

这个例程演示了netx的tcp客户端功能。

硬件设置
------------

用网线连接开发板和电脑/路由器/交换机,并确保 `SERVER_IPV4_ADDRESS` 是可访问的。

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

当工程正确运行后,程序会尝试链接到 **SERVER_IPV4_ADDRESS : ECHO_SERVER_PORT** (192.168.1.2:7777)。一旦连接到了服务端，程序会发送消息 **"ABCDEFGHIJKLMNOPQRSTUVWXYZ "**  到服务端,然后会等待服务端返回数据直到真正收到数据或者服务端关闭了链接。 物理链接状态会被周期性的打印到终端上,直到链接状态为 **Up** 。如果接收到了消息,那么这个消息也会被打印到终端上;如果服务端主动关闭了链接,那么tcp接收函数会立即返回。以下消息会被打印到终端上:

.. code-block:: console

   NetXDuo is running
   IPv4 address: 192.168.1.223
   Mask: 255.255.255.0
   Enet phy init passed !
   Enet link up: RTL8211F@2, speed 1000M, full duplex
   Connecting to server: Connected
   Receive response: abcdefg
   Receive response: abcdefg
   Receive response: abcdefg
   Receive response: abcdefg
   No response from server

