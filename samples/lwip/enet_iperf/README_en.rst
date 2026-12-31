.. _enet_iperf:

enet_iperf
==========

Overview
--------

This example runs the iperf throughput test on `hpm_ethernetif` +
`lwip_conf`. Only the bare-metal (NO_SYS) variant is provided.

Four modes are supported, all driven from the serial shell:

- MCU acts as TCP server / PC acts as TCP client
- MCU acts as TCP client / PC acts as TCP server
- MCU acts as UDP server / PC acts as UDP client
- MCU acts as UDP client / PC acts as UDP server

The PC side must run **iperf 2.x** (`iperf -v` prints 2.0.x or 2.1.x/2.2.x).
iperf 3.x uses a different protocol and cannot talk to this example.

Board Settings
--------------

- Connect a USB cable between the PC and the PWR DEBUG port of the board
- Connect an Ethernet cable between the PC and the RGMII/RMII port of the board
- For the reference numbers below the board port and the PC port both run at
  1000M; see "UDP caveats" before testing a 100M port

Commands
--------

- `iperf -s [-u] [-p <port>]` : run as server (TCP by default, `-u` for UDP)
- `iperf -c <ip> [-u] [-p <port>]` : run as client
- `ifconfig` : show or change the interface address
- `listcmd` : list registered commands

The default port is 5001. The board keeps running as server until it is
reset; the client returns to the shell when the transfer is finished.

Windows binary
--------------

iperf 2.2.1 for Windows is published by the iperf2 project:

- download page: https://sourceforge.net/projects/iperf2/files/
- file: `iperf-2.2.1-win64.exe`

Run it from the directory where it was unpacked, or copy it to a directory
that is in `PATH`.

Why -l on Windows
-----------------

iperf2 on Windows is usually limited by the host rather than by the link. The
client writes fixed-size blocks into the socket, and every block costs one
syscall plus one scheduler wake-up; with the small default block a Windows
host can stay well below the line rate even while the board is idle. Passing
`-l` explicitly reduces the number of sends per byte:

- TCP: try `-l 8k`, `16k`, `32k`, `64k` and keep the value that gives the
  highest stable result on that PC; the reference numbers below were taken
  with `-l 8k`
- the same applies to the Windows server when the board is the client:
  start it with `-s -i 1 -l 8k`
- UDP: do **not** pass `-l`, the rate is set with `-b` (see "UDP caveats")

Running the test
----------------

The numbers below were measured on hpm6750evk2 (RTL8211F, RGMII, 1000M,
`192.168.100.208`) against a Windows host at `192.168.100.66`, directly
connected and both ports at 1000M.

Board as server, PC as client (TCP)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

1. Board:

.. code-block:: console

   > iperf -s
   iperf: server tcp on port 5001 started

2. PC (Windows, block length 8 KB):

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

3. Board result:

.. code-block:: console

   iperf: type=0 bytes=1186384024 duration=10001 ms  949.008 Mbit/s

On Linux the same test is run with `iperf -c 192.168.100.208 -i 1 -t 10 -l 8k`.

Board as server, PC as client (UDP)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

UDP is rate limited with `-b`; **do not add a block length (-l)** (see
"UDP caveats").

.. code-block:: console

   C:\> iperf-2.2.1-win64.exe -c 192.168.100.208 -i 1 -t 10 -u -b 1000M
   ...
   [  1] 0.00-10.00 sec  1.11 GBytes   957 Mbits/sec
   [  1] Sent 813864 datagrams
   [  1] Server Report:
   [  1] 0.00-10.00 sec  1.11 GBytes   957 Mbits/sec   0.000 ms 268/813593 (0.033%)

Board side:

.. code-block:: console

   > iperf -s -u
   iperf: aborting previous session
   iperf: server udp on port 5001 started
   New UDP client (settings flags 0x480100a0)
   Sending report back to client (0xa0000148).
   Jitter 0.000, Lost 268/813593 datagrams, OoO 2
   iperf: type=6 bytes=1195981710 duration=10014 ms  955.447 Mbit/s

Board as client, PC as server (TCP)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

PC side:

.. code-block:: console

   C:\> iperf-2.2.1-win64.exe -s -i 1 -l 8k
   ...
   [  1] 0.00-10.01 sec  1.10 GBytes   944 Mbits/sec

Board side:

.. code-block:: console

   > iperf -c 192.168.100.66
   iperf: client tcp on port 5001 started
   iperf: type=1 bytes=1180929784 duration=10000 ms  944.736 Mbit/s

Board as client, PC as server (UDP)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

PC side:

.. code-block:: console

   C:\> iperf-2.2.1-win64.exe -s -u -i 1
   ...
   [  1] 0.00-9.99 sec  1.01 GBytes   872 Mbits/sec   0.027 ms 178/741150 (0.024%)

Board side:

.. code-block:: console

   > iperf -c 192.168.100.66 -u
   iperf: en0 link 1000M full, udp rate 1000 Mbit/s
   Ideal frame delay: 11 us
   Send 90 frame(s) once per 1000 us
   iperf: client udp on port 5001 started
   Received report from server (0x88000000).
   Jitter 0.026, Lost 0/738270 datagrams, OoO 0
   iperf: type=7 bytes=1085256900 duration=10037 ms  865.005 Mbit/s

UDP caveats
~~~~~~~~~~~

- **Do not pass a block length in UDP mode.** The `-l` option changes the
  datagram size; values above the MTU (for example `-l 16k`) are
  IP-fragmented, are much more likely to be dropped, and make the loss figure
  meaningless. In UDP mode set the rate with `-b` and leave the datagram size
  at its default (1470 bytes, below the 1500-byte MTU).
- **Both ends must run at the same link speed.** The UDP generator shapes the
  average rate, but the driver still puts the frames on the wire back to
  back at the sender's own link rate. If the board port is 100M and the PC
  port is 1000M (for example when they are joined by a gigabit switch or
  router), the switch port facing the board is overrun by those bursts and
  drops them, even with `-b 100`. The loss then describes the speed
  mismatch, not the board. Connect the board directly to the PC, or force
  both ports to the same speed, before recording UDP loss.

Getting the highest throughput
------------------------------

The numbers above are a starting point, not the limit of the port. When a
higher throughput is needed, tune these in this order:

- **Build type**: always measure with a release build (`-c release`); a debug
  build roughly halves the result.
- **Descriptors**: `CONFIG_ENET0_RX_DESC_NUM` and
  `CONFIG_ENET0_TX_DESC_NUM` in `CMakeLists.txt` (50/32 by default). Larger
  rings absorb the bursts of a long transfer; the RX ring must stay below
  `PBUF_POOL_SIZE`.
- **TCP window**: `TCP_WND` and `TCP_SND_BUF` in `inc/lwipopts.h`, both
  `40*TCP_MSS` (~58 KB) by default. Raise them together - the window decides
  how much data can be in flight, i.e. how much of the link can be kept busy.
  `TCP_SND_QUEUELEN` follows automatically from `TCP_SND_BUF`.
- **pbuf pool**: `PBUF_POOL_SIZE` (64) in `inc/lwipopts.h`; it must stay
  above the RX descriptor count because the port hands one pbuf per RX
  descriptor to the DMA. Raise `MEM_SIZE` and `MEMP_NUM_TCP_SEG` with the
  window, they share the same traffic.
- **Host side**: a virtual machine is usually limited by its virtual NIC, use
  a physical host when you need the reference numbers; on Windows tune `-l`
  (8k / 16k / 32k / 64k) as described in "Why -l on Windows".
- **Console**: keep the ENET/PHY log level at its default; printing one line
  per frame on the 115200 console limits the result by itself.

Project Configurations
----------------------

- Ethernet port: single port, `CONFIG_ENET0_EN=1` and `CONFIG_ENET1_EN=0`
  in `CMakeLists.txt`

- IPv4: static address by default, `192.168.100.208/24` with gateway
  `192.168.100.1` (see `samples/lwip/apps/lwip_conf.h`). Set `LWIP_DHCP`
  in `inc/lwipopts.h` and `CONFIG_ENET0_DHCP_EN` in `CMakeLists.txt` to 1
  to use DHCP.

- Descriptor counts: `CONFIG_ENET0_RX_DESC_NUM=50` and
  `CONFIG_ENET0_TX_DESC_NUM=32` in `CMakeLists.txt` override the values
  from `board.c` (`samples/lwip/apps/lwip_conf.c` applies them after
  `board_enet_get_bd_info_by_idx()`).

- pbuf pool: `PBUF_POOL_SIZE` is 64 and `MEM_SIZE` is 20K in
  `inc/lwipopts.h`. The pool must stay larger than the RX descriptor count:
  the ethernetif hands one pbuf per RX descriptor to the DMA at init.

- lwIP static memory (heap and memp pools) is placed in `.bss` by default
  (`LWIP_MEM_SECTION` is empty in the middleware port), so it does not consume
  the DLM.

- Throughput numbers must be taken from a release build (`-c release`).
