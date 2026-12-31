.. _netx_duo_ftp_server:

Netx Duo Ftp服务器
==============================

概述
------

这个例程演示了netx的ftp服务器功能。它实现了一个ftp服务器。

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
当访问ftp服务器时,默认的用户名是“name”,默认的密码是“password”,确认后ftp客户端就可以创建、上传、下载、删除服务器端的文件了。需要注意的是，ftp服务器的容量是有限的，默认是128kB。


.. code-block:: console

   FTP Server create success, available storage area is 1310720 bytes
   Enet phy init passed !
   Enet link up: RTL8211F@2, speed 1000M, full duplex
   Server started!
   Logged in!

