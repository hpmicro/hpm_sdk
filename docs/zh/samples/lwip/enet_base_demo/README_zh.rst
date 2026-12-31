.. _enet_base_demo:

enet_base_demo
==============

概述
----

基于 `hpm_ethernetif` + `lwip_conf` + lwshell 的命令行网络例程。例程初始化
一到两个 ENET 端口，把网络功能做成 shell 命令，可以在串口终端里直接验证协议栈，
不需要反复烧写。

板子在调试串口（115200 8N1）上跑一个命令 shell，每条命令都会回显参数并打印结果，
既方便评估，也方便测试同事做回归。

本文所有串口日志均在 **hpm6750evk2** 上抓取：

- ENET0：RTL8211F，RGMII，1000M
- ENET1：RTL8201F，RMII，100M
- 板端地址：en0 `192.168.100.208/24`，en1 `192.168.200.208/24`
- 对端 PC 地址：`192.168.100.78`、`192.168.200.78`

PC 侧两个平台都给出：Linux 用 `nc` （netcat），Windows 用 NetAssist（网络调试
助手），它的使用手册见
https://free.cmsoft.cn/assistcenter/help/NetAssist_UserManual.pdf 。

功能一览
--------

.. list-table::
   :header-rows: 1
   :widths: 20 40 40

   * - 命令
     - 功能
     - 说明
   * - `ifconfig`
     - 查看/修改接口地址与链路状态
     - IPv4 地址、掩码、网关、up/down
   * - `ethtool`
     - 查看 PHY 状态，强制速率/双工/自协商
     - 需要端口绑定了 PHY 驱动
   * - `ping`
     - ICMP 回环测试
     - 次数、间隔、载荷长度、出口网卡
   * - `tcpserver` / `udpserver`
     - 板端起回显服务器
     - 默认端口 5002，PC 当客户端
   * - `tcpclient` / `udpclient`
     - 板端作为客户端连接 PC 服务器
     - 载荷长度与填充字节可配
   * - `listcmd`
     - 列出已注册命令及用法
     - 无参数

板子有两个端口时两路都会初始化（见“工程配置”）；单端口板只有 en0。

变体
----

- `raw/baremetal`      ：raw lwIP API，无 OS
- `conn/freertos`      ：netconn API，FreeRTOS
- `conn/rtthread`      ：netconn API，RT-Thread Nano
- `socket/freertos`    ：socket API，FreeRTOS
- `socket/rtthread`    ：socket API，RT-Thread Nano

五个变体的命令集与输出格式完全一致。

测试环境
--------

硬件连接
~~~~~~~~

- USB 线连接 PC 与板子的调试口（串口控制台）
- 网线连接 PC 与待测网口；双口板可以两个口同时接

地址规划
~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 18 40 42

   * - 端口
     - 板端
     - PC（建议）
   * - en0
     - `192.168.100.208/24`，网关 `192.168.100.1`
     - `192.168.100.78/24`
   * - en1
     - `192.168.200.208/24`，网关 `192.168.200.1`
     - `192.168.200.78/24`

地址来自 `samples/lwip/apps/lwip_conf.h`，可以改这个文件，也可以运行时用
`ifconfig` 修改。两个口接到同一台 PC 时，PC 需要每个网段各有一个地址
（两张网卡，或一张网卡配两个地址）。

PC 侧工具
~~~~~~~~~

- Linux：`nc`（netcat）、`socat`、`python3`，本文所有 TCP/UDP 用例都能
  用命令行完成
- Windows：NetAssist（网络调试助手），字段对照见“NetAssist 字段对照”，
  使用手册见 https://free.cmsoft.cn/assistcenter/help/NetAssist_UserManual.pdf
- 可选：Wireshark / tcpdump，用来确认帧从哪个端口发出

快速开始
--------

上电后观察串口：

.. code-block:: console

   [lwip_conf] en0 IPv4 192.168.100.208/255.255.255.0 gw 192.168.100.1
   [lwip_conf] en1 IPv4 192.168.200.208/255.255.255.0 gw 192.168.200.1

   enet_base_demo raw/baremetal: commands: ifconfig, ethtool, tcpclient,
   udpclient, tcpserver, udpserver, ping, listcmd

   [lwip_enet] [I: hpm_lwip_enet_phy_adjust_link:1739]: en1(RTL8201F@2):
   link up speed=100M duplex=full
   [lwip_enet] [I: hpm_lwip_enet_phy_adjust_link:1739]: en0(RTL8211F@2):
   link up speed=1000M duplex=full

两个口都要看到 `link up` 之后再做流量测试。然后：

.. code-block:: console

   > ifconfig
   en1: index=2 flags=UP,LINK mtu=1500
       inet 192.168.200.208 netmask 255.255.255.0 gw 192.168.200.1
       ether 90:40:35:5e:d0:0c
   en0: index=1 flags=UP,LINK mtu=1500 (default)
       inet 192.168.100.208 netmask 255.255.255.0 gw 192.168.100.1
       ether 90:40:35:5e:d0:3e

   > ping -c 3 192.168.100.78

   PING 192.168.100.78 (192.168.100.78) 32(40) bytes of data.
   40 bytes from 192.168.100.78: icmp_seq=1 ttl=64 time<1 ms
   40 bytes from 192.168.100.78: icmp_seq=2 ttl=64 time<1 ms
   40 bytes from 192.168.100.78: icmp_seq=3 ttl=64 time<1 ms
   --- 192.168.100.78 ping statistics ---
   3 packets transmitted, 3 received, 0% packet loss, time 2060ms

出现 `Request timed out` 时，先查：链路是否 down、PC 地址是否同网段、PC 防火墙
是否放行。

命令说明
--------

shell 会先回显命令行，再打印结果。下面所有输出都取自 hpm6750evk2。

listcmd
~~~~~~~

::

   listcmd [-h]

列出所有已注册命令及用法。

.. code-block:: console

   > listcmd
   List of registered commands
   ifconfig            [<if> [<ip> [netmask <m>] [gw <g>] | up|down|linkup|linkdown]]
   ping                [-c count] [-i interval_s] [-s size] [-I iface] <host>
   ethtool             [<if> | -s <if> [autoneg on|off] [speed 10|100|1000] [duplex half|full]]
   tcpclient           [-I <if>] [-t <sec>] [-d <HH>] [-l <n>] <ip> <port>
   udpclient           [-I <if>] [-t <sec>] [-d <HH>] [-l <n>] <ip> <port>
   tcpserver           [<port>]
   udpserver           [<port>]

ifconfig
~~~~~~~~

::

   ifconfig [<if> [<ip> [netmask <m>] [gw <g>] | up|down|linkup|linkdown]]

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - 参数
     - 含义
   * - 无参数
     - 打印所有接口
   * - `<if>`
     - 接口名（`en0`/`en1`）或索引（`1`/`2`）
   * - `<ip>`
     - 新的 IPv4 地址，只接受点分十进制（**不支持** `/24` 后缀）
   * - `netmask <m>` / `gw <g>`
     - 可选，与 `<ip>` 一起生效
   * - `up` / `down`
     - 管理层面启用/关闭接口
   * - `linkup` / `linkdown`
     - 强制上报的链路状态

修改地址会打印生效的配置：

.. code-block:: console

   > ifconfig en0 192.168.100.209
   [lwip_conf] en0 IPv4 192.168.100.209/255.255.255.0 gw 192.168.100.1
   success

   > ifconfig en0
   en0: index=1 flags=UP,LINK mtu=1500 (default)
       inet 192.168.100.209 netmask 255.255.255.0 gw 192.168.100.1
       ether 90:40:35:5e:d0:3e

关闭接口只清 UP 标志，地址保留：

.. code-block:: console

   > ifconfig en0 down
   success
   > ifconfig en0
   en0: index=1 flags=DOWN,LINK mtu=1500 (default)
       inet 192.168.100.208 netmask 255.255.255.0 gw 192.168.100.1
       ether 90:40:35:5e:d0:3e
   > ifconfig en0 up
   success
   [lwip_enet] [I: hpm_lwip_enet_phy_adjust_link:1739]: en0(RTL8211F@2):
   link up speed=1000M duplex=full

地址格式错误会被拒绝：

.. code-block:: console

   > ifconfig en0 192.168.100.209/24
   ifconfig: bad address "192.168.100.209/24"

ethtool
~~~~~~~

::

   ethtool [<if> | -s <if> [autoneg on|off] [speed 10|100|1000] [duplex half|full]]

不带 `-s` 打印 PHY 状态；`-s` 写 PHY，关闭自协商并配合 `speed`/`duplex`
即为强制模式。

.. code-block:: console

   > ethtool en0
   Settings for en0 (default):
       Link detected: yes
       Speed: 1000M
       Duplex: full
       Auto-negotiation: on
       Supported link modes: 10baseT/Half 10baseT/Full 100baseT/Half
       100baseT/Full 1000baseT/Half 1000baseT/Full

   > ethtool en1
   Settings for en1:
       Link detected: yes
       Speed: 100M
       Duplex: full
       Auto-negotiation: on
       Supported link modes: 10baseT/Half 10baseT/Full 100baseT/Half
       100baseT/Full

强制模式只有在对端也支持时才通；对端是千兆时强制 100M 全双工会掉链：

.. code-block:: console

   > ethtool -s en0 speed 100 duplex full
   success
   > ethtool en0
   Settings for en0 (default):
       Link detected: no
       Speed: 100M
       Duplex: full
       Auto-negotiation: off

   > ethtool -s en0 autoneg on
   success
   > ethtool en0
   Settings for en0 (default):
       Link detected: yes
       Speed: 1000M
       Duplex: full
       Auto-negotiation: on

ping
~~~~

::

   ping [-c count] [-i interval_s] [-s size] [-I iface] <host>

.. list-table::
   :header-rows: 1
   :widths: 22 78

   * - 选项
     - 含义
   * - `-c count`
     - 发送次数（默认 4）
   * - `-i interval_s`
     - 发送间隔，单位秒（默认 1）
   * - `-s size`
     - ICMP 载荷长度，单位字节（默认 32，即 40 字节 ICMP 报文）
   * - `-I iface`
     - 出口网卡，名字或索引（见“用 -I 指定出口网卡”）

大包：

.. code-block:: console

   > ping -c 3 -s 1000 192.168.100.78
   PING 192.168.100.78 (192.168.100.78) 1000(1008) bytes of data.
   1008 bytes from 192.168.100.78: icmp_seq=1 ttl=64 time<1 ms
   1008 bytes from 192.168.100.78: icmp_seq=2 ttl=64 time<1 ms
   1008 bytes from 192.168.100.78: icmp_seq=3 ttl=64 time<1 ms
   --- 192.168.100.78 ping statistics ---
   3 packets transmitted, 3 received, 0% packet loss, time 2060ms

错误用例：

.. code-block:: console

   > ping -c 1 10.0.0.1
   PING 10.0.0.1 (10.0.0.1) 32(40) bytes of data.
   Request timed out.
   --- 10.0.0.1 ping statistics ---
   1 packets transmitted, 0 received, 100% packet loss, time 1025ms

   > ping -I en9 192.168.100.78
   ping: no such interface "en9"

   > ping -c 1 192.168.100.78 extra
   usage: ping [-c count] [-i interval_s] [-s size] [-I iface] <host>

tcpserver / udpserver
~~~~~~~~~~~~~~~~~~~~~

::

   tcpserver [<port>]
   udpserver [<port>]

在板端启动回显服务器，默认端口 5002。命令立即返回，服务器一直运行到复位；
回显内容在 PC 侧看，串口只打印启动结果（重复启动会被拒绝）。

.. code-block:: console

   > tcpserver
   tcp server started on port 5002

   > tcpserver
   tcp server already running on port 5002

   > udpserver
   udp server started on port 5002

tcpclient / udpclient
~~~~~~~~~~~~~~~~~~~~~

::

   tcpclient [-I <if>] [-t <sec>] [-d <HH>] [-l <n>] <ip> <port>
   udpclient [-I <if>] [-t <sec>] [-d <HH>] [-l <n>] <ip> <port>

.. list-table::
   :header-rows: 1
   :widths: 22 78

   * - 选项
     - 含义
   * - `-I <if>`
     - 出口网卡，名字或索引
   * - `-t <sec>`
     - 接收超时，单位秒（默认 2）
   * - `-d <HH>`
     - 载荷填充字节，十六进制（默认 `00`）
   * - `-l <n>`
     - 载荷长度，单位字节（默认 64，超过 MSS 会被截断）

客户端发送后打印载荷十六进制，收到回显后再打印一次：

.. code-block:: console

   > tcpclient -I en0 -l 16 -d 41 192.168.100.78 5003
   tcpclient: connecting 192.168.100.78 5003 ...

   connected
   send 16 bytes:
     41 41 41 41 41 41 41 41 41 41 41 41 41 41 41 41
   recv 16 bytes:
     41 41 41 41 41 41 41 41 41 41 41 41 41 41 41 41
   peer closed

.. code-block:: console

   > udpclient -I en0 -l 16 -d 41 192.168.100.78 5003
   udpclient: sending 16 bytes to 192.168.100.78 5003 ...
   send 16 bytes:
     41 41 41 41 41 41 41 41 41 41 41 41 41 41 41 41

   recv 16 bytes:
     41 41 41 41 41 41 41 41 41 41 41 41 41 41 41 41
   done

错误用例：

.. code-block:: console

   > tcpclient -I en0 192.168.100.78 59999
   tcpclient: connecting 192.168.100.78 59999 ...
   tcpclient: connect failed

   > tcpclient -I en0 1.2.3.4 5003
   tcpclient: connecting 1.2.3.4 5003 ...
   tcpclient: connect timeout

两个命令都是后台执行：传输过程中 shell 仍可输入，结束后打印结果。

用 -I 指定出口网卡
------------------

`-I` 只决定**出口网卡**，不是绑定源地址；源地址由协议栈从该网卡上取，
所以帧会以该口自己的 IP 和 MAC 发出。

.. list-table::
   :header-rows: 1
   :widths: 16 20 64

   * - 写法
     - 例子
     - 取值
   * - 名字
     - `-I en0`
     - `ifconfig` 打印的接口名
   * - 索引
     - `-I 1`
     - `ifconfig` 打印的 `index=` 值（从 1 开始）
   * - 省略
     - -
     - 由协议栈按目的地址选路

两种写法等价，索引就是 `ifconfig` 里显示的数字（`en0` 是 1，`en1` 是 2），
索引 0 不存在：

.. code-block:: console

   > ping -c 2 -I en1 192.168.200.78
   PING 192.168.200.78 (192.168.200.78) 32(40) bytes of data.
   40 bytes from 192.168.200.78: icmp_seq=1 ttl=64 time<1 ms
   40 bytes from 192.168.200.78: icmp_seq=2 ttl=64 time<1 ms
   --- 192.168.200.78 ping statistics ---
   2 packets transmitted, 2 received, 0% packet loss, time 1055ms

   > ping -c 2 -I 2 192.168.200.78
   （结果与上面一致）

目的地址不在该口网段时，会走该口的网关；该网段没有网关就没有回应：

.. code-block:: console

   > ping -c 2 -I en0 192.168.200.78
   PING 192.168.200.78 (192.168.200.78) 32(40) bytes of data.
   Request timed out.
   Request timed out.
   --- 192.168.200.78 ping statistics ---
   2 packets transmitted, 0 received, 100% packet loss, time 2028ms

TCP / UDP 测试
--------------

TCP 和 UDP 都用回显验证：对端发什么，板子回什么，字节必须一致。两个方向都要测，
因为它们在例程里走的是不同的代码路径。

板子当服务器（PC 主动连接）
~~~~~~~~~~~~~~~~~~~~~~~~~~~

1. 板端启动服务器：

.. code-block:: console

   > tcpserver
   tcp server started on port 5002

2. PC 侧连接并输入内容，板子原样回显。Linux 下：

.. code-block:: console

   $ nc 192.168.100.208 5002
   hello board
   hello board

   $ nc -u 192.168.100.208 5002      # UDP 用这一条

Windows 下用 NetAssist：协议类型选 “TCP Client”（UDP 选 “UDP”），远程主机
`192.168.100.208`、远程端口 `5002`，点连接（UDP 直接发送），在发送区输入后
看接收区。

板子当客户端（板子主动连接）
~~~~~~~~~~~~~~~~~~~~~~~~~~~~

1. PC 侧先起回显服务器。Linux 下：

.. code-block:: console

   $ nc -l -p 5003          # TCP
   $ nc -u -l -p 5003       # UDP

Windows 下用 NetAssist 选 “TCP Server”（UDP 选 “UDP”），本地端口填 `5003`，
打开监听。

2. 板端执行客户端命令，串口会打印发送和接收的内容：

.. code-block:: console

   > tcpclient -I en0 -l 16 -d 41 192.168.100.78 5003
   tcpclient: connecting 192.168.100.78 5003 ...
   connected
   send 16 bytes:
     41 41 41 41 41 41 41 41 41 41 41 41 41 41 41 41
   recv 16 bytes:
     41 41 41 41 41 41 41 41 41 41 41 41 41 41 41 41
   peer closed

PC 侧收到同样的 16 字节并回发：`41 41 41 41 41 41 41 41 41 41 41 41 41 41 41 41`。

NetAssist 字段对照
~~~~~~~~~~~~~~~~~~

NetAssist（网络调试助手）是 Windows 上常用的图形工具，按下面的表填即可；
勾选“十六进制显示”后，收发内容可以直接和串口的十六进制 dump 对比。

.. list-table::
   :header-rows: 1
   :widths: 26 37 37

   * - NetAssist 字段
     - 板子当服务器（PC 当客户端）
     - 板子当客户端（PC 当服务器）
   * - 协议类型
     - TCP Client（UDP 选 UDP）
     - TCP Server（UDP 选 UDP）
   * - 本地主机/端口
     - PC 地址，如 `192.168.100.78`，端口 5003
     - PC 地址 `192.168.100.78`，端口 `5003` （必须与板端命令一致）
   * - 远程主机/端口
     - `192.168.100.208`，端口 `5002`
     - 不使用
   * - 操作
     - 连接，发送区输入，点发送
     - 打开监听，等板子连上来
   * - 预期
     - 接收区显示同样的内容
     - `-d 41` 时接收区显示 `41 41 ...`

PC 当 UDP 服务器时，协议类型选 UDP，本地端口与板端命令一致即可；UDP 没有连接
过程，板子发出的第一个数据报就能收到。

测试用例表
----------

.. list-table::
   :header-rows: 1
   :widths: 12 58 30

   * - 类别
     - 用例
     - 判据
   * - 正常
     - 两个口都 `link up`；分别 ping PC
     - 0% 丢包
   * - 正常
     - `tcpserver` + `tcpclient`、`udpserver` + `udpclient` 双向回显
     - 发送字节与接收字节一致
   * - 正常
     - `ifconfig` 改地址并改回
     - 新地址生效且可达
   * - 边界
     - `ping -s 1472` 与 `-s 1473`
     - 1472 正常，1473 按协议栈设置分片或拒绝
   * - 边界
     - `tcpclient -l` 超过 MSS
     - 载荷被截断并提示
   * - 边界
     - `-I` 用名字与用索引
     - 结果一致
   * - 错误
     - ping 不可达地址、`-I en9`、未知选项
     - 输出与文档一致，不卡死
   * - 错误
     - `tcpserver` 重复启动、连接已关闭端口
     - `already running` / `connect failed`

常见问题
--------

- **没有 link**：先查网线，再 `ethtool <if>`；强制了速率/双工而对端不支持会
  一直 down，用 `ethtool -s <if> autoneg on` 恢复
- **ping 超时**：确认 PC 地址与板端同网段；检查 PC 防火墙与 ARP 表
- **`-I` 只有一个口能用**：目的地址不在该口网段时会走该口的网关，网关必须存在
- **`connect failed` / `connect timeout`**：PC 侧没有监听、端口不对或有防火墙
- **UDP 收不到回显**：UDP 无连接，防火墙可能丢弃任一方向的数据报

板级设置
--------

- USB 线连接 PC 与板子的 PWR DEBUG 口
- 网线连接 PC 与板子的 RGMII/RMII 口

工程配置
--------

- 网口使能：`CMakeLists.txt` 中的 `CONFIG_ENET0_EN` / `CONFIG_ENET1_EN`
  （第二个口只在有该口的板子上编译）

- IPv4：默认静态地址（`192.168.100.208/24`，网关 `192.168.100.1`，见
  `samples/lwip/apps/lwip_conf.h`）。把 `inc/lwipopts.h` 的 `LWIP_DHCP`
  与 `CMakeLists.txt` 的 `CONFIG_ENETx_DHCP_EN` 置 1 可改用 DHCP。

- 描述符数量默认来自 `board.c`；可在 `CMakeLists.txt` 中用
  `CONFIG_ENET0_RX_DESC_NUM` / `CONFIG_ENET0_TX_DESC_NUM`（以及 ENET1 的对应宏）
  覆盖，由 `samples/lwip/apps/lwip_conf.c` 在 `board_enet_get_bd_info_by_idx()`
  之后应用。

- lwIP 静态内存（heap 与各 memp 池）默认放 `.bss`（中间件 port 的
  `LWIP_MEM_SECTION` 为空），DLM 只被描述符和链接脚本的 heap/stack 占用。

- RTOS 变体：FreeRTOS `configTOTAL_HEAP_SIZE` 与 RT-Thread `RT_HEAP_SIZE`
  均为 64 KB。
