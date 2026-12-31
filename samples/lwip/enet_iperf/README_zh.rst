.. _enet_iperf:

enet_iperf
==========

概述
----

基于 `hpm_ethernetif` + `lwip_conf` 的 iperf 吞吐测试例程，只提供裸机
（NO_SYS）变体。

支持四种模式，全部由串口 shell 驱动：

- MCU 当 TCP 服务器 / PC 当 TCP 客户端
- MCU 当 TCP 客户端 / PC 当 TCP 服务器
- MCU 当 UDP 服务器 / PC 当 UDP 客户端
- MCU 当 UDP 客户端 / PC 当 UDP 服务器

PC 侧必须使用 **iperf 2.x** （`iperf -v` 显示 2.0.x、2.1.x 或 2.2.x）。
iperf 3.x 协议不同，无法与本例程对接。

板级设置
--------

- USB 线连接 PC 与板子的 PWR DEBUG 口
- 网线连接 PC 与板子的 RGMII/RMII 口
- 下文参考数据是板口与 PC 口都工作在 1000M 时测得的；测 100M 口之前先看
  “UDP 注意事项”

命令
----

- `iperf -s [-u] [-p <port>]`：作为服务器运行（默认 TCP，`-u` 为 UDP）
- `iperf -c <ip> [-u] [-p <port>]`：作为客户端运行
- `ifconfig`：查看或修改接口地址
- `listcmd`：列出已注册命令

默认端口 5001。服务器一直运行到板子复位；客户端在传输结束后返回 shell。

Windows 版本下载
----------------

iperf 2.2.1 的 Windows 版本由 iperf2 项目发布：

- 下载页面：https://sourceforge.net/projects/iperf2/files/
- 文件名：`iperf-2.2.1-win64.exe`

解压后在所在目录运行，或复制到 `PATH` 中的目录。

为什么 Windows 要用 -l
-----------------------

Windows 上的 iperf2 瓶颈通常在主机侧而不是链路侧：客户端按固定大小的块写
socket，每块都要一次系统调用和一次调度唤醒；用默认的小块时，即使板子完全空闲，
Windows 主机也可能跑不到线速。显式指定 `-l` 可以减少每字节的发送次数：

- TCP：依次试 `-l 8k`、`16k`、`32k`、`64k`，取这台 PC 上最稳定的最大值；
  下文参考数据用的是 `-l 8k`
- 板子当客户端、PC 当服务器时同理：服务器用 `-s -i 1 -l 8k` 启动
- UDP：不要加 `-l`，速率用 `-b` 控制（见“UDP 注意事项”）

测试方法
--------

下面的数据在 hpm6750evk2（RTL8211F，RGMII，1000M，`192.168.100.208`）与
Windows 主机 `192.168.100.66` 之间测得，两端直连且都工作在 1000M。

板子当服务器，PC 当客户端（TCP）
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

1. 板端：

.. code-block:: console

   > iperf -s
   iperf: server tcp on port 5001 started

2. PC 端（Windows，发送块 8 KB）：

.. code-block:: console

   C:\> iperf-2.2.1-win64.exe -c 192.168.100.208 -i 1 -t 10 -l 8k
   ------------------------------------------------------------
   Client connecting to 192.168.100.208, TCP port 5001
   TCP window size: 64.0 KByte (default)
   ------------------------------------------------------------
   [  1] local 192.168.100.66 port 60163 connected with 192.168.100.208 port 5001
   [ ID] Interval       Transfer     Bandwidth
   [  1] 0.00-1.00 sec   113 MBytes   950 Mbits/sec
   [  1] 1.00-2.00 sec   113 MBytes   949 Mbits/sec
   ...
   [  1] 0.00-10.01 sec  1.10 GBytes   948 Mbits/sec

3. 板端结果：

.. code-block:: console

   iperf: type=0 bytes=1186384024 duration=10001 ms  949.008 Mbit/s

Linux 下把命令换成 `iperf -c 192.168.100.208 -i 1 -t 10 -l 8k` 即可。

板子当服务器，PC 当客户端（UDP）
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

UDP 用 `-b` 限速，**不要加数据报长度参数** （原因见“UDP 注意事项”）。

.. code-block:: console

   C:\> iperf-2.2.1-win64.exe -c 192.168.100.208 -i 1 -t 10 -u -b 1000M
   ...
   [  1] 0.00-10.00 sec  1.11 GBytes   957 Mbits/sec
   [  1] Sent 813864 datagrams
   [  1] Server Report:
   [  1] 0.00-10.00 sec  1.11 GBytes   957 Mbits/sec   0.000 ms 268/813593 (0.033%)

板端：

.. code-block:: console

   > iperf -s -u
   iperf: aborting previous session
   iperf: server udp on port 5001 started
   New UDP client (settings flags 0x480100a0)
   Sending report back to client (0xa0000148).
   Jitter 0.000, Lost 268/813593 datagrams, OoO 2
   iperf: type=6 bytes=1195981710 duration=10014 ms  955.447 Mbit/s

板子当客户端，PC 当服务器（TCP）
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

PC 端：

.. code-block:: console

   C:\> iperf-2.2.1-win64.exe -s -i 1 -l 8k
   ...
   [  1] 0.00-10.01 sec  1.10 GBytes   944 Mbits/sec

板端：

.. code-block:: console

   > iperf -c 192.168.100.66
   iperf: client tcp on port 5001 started
   iperf: type=1 bytes=1180929784 duration=10000 ms  944.736 Mbit/s

板子当客户端，PC 当服务器（UDP）
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

PC 端：

.. code-block:: console

   C:\> iperf-2.2.1-win64.exe -s -u -i 1
   ...
   [  1] 0.00-9.99 sec  1.01 GBytes   872 Mbits/sec   0.027 ms 178/741150 (0.024%)

板端：

.. code-block:: console

   > iperf -c 192.168.100.66 -u
   iperf: en0 link 1000M full, udp rate 1000 Mbit/s
   Ideal frame delay: 11 us
   Send 90 frame(s) once per 1000 us
   iperf: client udp on port 5001 started
   Received report from server (0x88000000).
   Jitter 0.026, Lost 0/738270 datagrams, OoO 0
   iperf: type=7 bytes=1085256900 duration=10037 ms  865.005 Mbit/s

UDP 注意事项
~~~~~~~~~~~~

- **UDP 模式不要加 -l** 。`-l` 改变的是数据报大小，超过 MTU 的取值（例如
  `-l 16k`）会被 IP 分片，分片越多越容易被丢弃，测出来的丢包率没有意义。
  UDP 模式只用 `-b` 设定速率，数据报大小保持默认（1470 字节，低于 1500 MTU）。
- **两端必须工作在相同链路速率**。UDP 发生器只整形平均速率，驱动仍然按发送端
  自己的链路速率把帧连续压上线；如果板口是 100M、PC 口是 1000M（例如中间经过
  千兆交换机或路由器），面向板子的那个交换机端口会被这些突发打爆而丢包，
  即便加了 `-b 100` 也一样。此时测到的丢包反映的是两端速率不匹配，不是板子的
  问题。记录 UDP 丢包前请把板子与 PC 直连，或把两端强制到同一速率。

如何获得更高带宽
----------------

上面的数字只是起点，不是端口的极限。需要更高吞吐时，按下面的顺序调整：

- **编译类型**：一定用 release 构建（`-c release`）测量，debug 构建大约只有一半。
- **描述符**：`CMakeLists.txt` 里的 `CONFIG_ENET0_RX_DESC_NUM` 与
  `CONFIG_ENET0_TX_DESC_NUM`（默认 50/32）。加大环形缓冲可以吸收长传输的突发；
  RX 描述符数量必须小于 `PBUF_POOL_SIZE`。
- **TCP 窗口**：`inc/lwipopts.h` 的 `TCP_WND` 与 `TCP_SND_BUF`，默认都是
  `40*TCP_MSS`（约 58 KB）。两者要一起加，窗口决定了在途数据量，也就是能否
  持续占满链路；`TCP_SND_QUEUELEN` 会随 `TCP_SND_BUF` 自动放大。
- **pbuf 池**：`inc/lwipopts.h` 的 `PBUF_POOL_SIZE`（64）。它必须大于 RX 描述符
  数量，因为 port 在初始化时给每个 RX 描述符分配一个 pbuf；窗口变大时同步加大
  `MEM_SIZE` 与 `MEMP_NUM_TCP_SEG`。
- **主机侧** ：虚拟机通常受虚拟网卡限制，需要参考数据时用物理机；Windows 下按
  “为什么 Windows 要用 -l”调整 `-l` （8k / 16k / 32k / 64k）。
- **串口日志**：ENET/PHY 日志级别保持默认；115200 的串口每帧打印一行本身就会限制
  吞吐。

工程配置
--------

- 网口：单口，`CMakeLists.txt` 中 `CONFIG_ENET0_EN=1`、`CONFIG_ENET1_EN=0`

- IPv4：默认静态地址 `192.168.100.208/24`，网关 `192.168.100.1`（见
  `samples/lwip/apps/lwip_conf.h`）。把 `inc/lwipopts.h` 的 `LWIP_DHCP` 与
  `CMakeLists.txt` 的 `CONFIG_ENET0_DHCP_EN` 置 1 可改用 DHCP。

- 描述符数量：`CMakeLists.txt` 中的 `CONFIG_ENET0_RX_DESC_NUM=50`、
  `CONFIG_ENET0_TX_DESC_NUM=32` 会覆盖 `board.c` 的默认值，由
  `samples/lwip/apps/lwip_conf.c` 在 `board_enet_get_bd_info_by_idx()` 之后应用。

- pbuf 池：`inc/lwipopts.h` 中 `PBUF_POOL_SIZE` 为 64、`MEM_SIZE` 为 20K。
  池大小必须大于 RX 描述符数量：ethernetif 初始化时会为每个 RX 描述符分配一个
  pbuf 交给 DMA。

- lwIP 静态内存（heap 与各 memp 池）默认放 `.bss`（中间件 port 的
  `LWIP_MEM_SECTION` 为空），不占用 DLM。

- 吞吐数字必须来自 release 构建（`-c release`）。
