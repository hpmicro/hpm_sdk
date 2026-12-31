.. _enet_base_demo:

enet_base_demo
==============

Overview
--------

Command-line network demo built on `hpm_ethernetif` + `lwip_conf` +
lwshell. It brings up one or two ENET ports and exposes the network features
as shell commands, so the protocol stack can be exercised from a serial
terminal without re-flashing.

The board runs a command shell on the debug UART (115200 8N1); every command
echoes its arguments and prints a result, which makes the demo usable both for
evaluation and for regression testing.

All console samples below were captured on **hpm6750evk2**:

- ENET0: RTL8211F, RGMII, 1000M
- ENET1: RTL8201F, RMII, 100M
- board addresses: en0 `192.168.100.208/24`, en1 `192.168.200.208/24`
- PC addresses used as the peer: `192.168.100.78`, `192.168.200.78`

The PC side is shown for both platforms: Linux uses `nc` (netcat), Windows
uses NetAssist (网络调试助手), whose user manual is at
https://free.cmsoft.cn/assistcenter/help/NetAssist_UserManual.pdf .

What can be exercised
---------------------

.. list-table::
   :header-rows: 1
   :widths: 20 40 40

   * - Command
     - Function
     - Notes
   * - `ifconfig`
     - Show or change the interface address and link state
     - IPv4 address, netmask, gateway, up/down
   * - `ethtool`
     - Show the PHY status, force speed/duplex/autoneg
     - Requires a PHY driver bound to the port
   * - `ping`
     - ICMP echo request/reply
     - Count, interval, payload size, egress port
   * - `tcpserver` / `udpserver`
     - Echo server running on the board
     - Default port 5002, the PC acts as client
   * - `tcpclient` / `udpclient`
     - Client connected to a PC-side echo server
     - Payload length and fill byte are configurable
   * - `listcmd`
     - List the registered commands with their usage
     - No arguments

Two ports are initialized when the board has them (see "Project
Configurations"); a single-port board exposes only en0.

Variants
--------

- `raw/baremetal`      : raw lwIP API, no OS
- `conn/freertos`      : netconn API, FreeRTOS
- `conn/rtthread`      : netconn API, RT-Thread Nano
- `socket/freertos`    : socket API, FreeRTOS
- `socket/rtthread`    : socket API, RT-Thread Nano

All five variants expose the same command set and the same output format.

Test setup
----------

Hardware
~~~~~~~~

- USB cable between the PC and the debug port of the board (console)
- Ethernet cable between the PC and the port under test; on a dual-port board
  both ports can be connected at the same time

Address plan
~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 18 40 42

   * - Port
     - Board
     - PC (recommended)
   * - en0
     - `192.168.100.208/24`, gateway `192.168.100.1`
     - `192.168.100.78/24`
   * - en1
     - `192.168.200.208/24`, gateway `192.168.200.1`
     - `192.168.200.78/24`

The addresses come from `samples/lwip/apps/lwip_conf.h`; change them there
or with `ifconfig` at run time. If both ports are connected to the same PC,
give the PC one address per subnet (two NICs, or two addresses on one NIC).

PC-side tools
~~~~~~~~~~~~~

- Linux: `nc` (netcat), `socat`, `python3` - all TCP/UDP tests in this
  document can be done from a shell
- Windows: NetAssist (网络调试助手) - see "NetAssist field mapping"; the
  user manual is
  https://free.cmsoft.cn/assistcenter/help/NetAssist_UserManual.pdf
- optional: Wireshark / tcpdump to verify which port a frame leaves from

Quick start
-----------

Power up the board and watch the console:

.. code-block:: console

   [lwip_conf] en0 IPv4 192.168.100.208/255.255.255.0 gw 192.168.100.1
   [lwip_conf] en1 IPv4 192.168.200.208/255.255.255.0 gw 192.168.200.1

   enet_base_demo raw/baremetal: commands: ifconfig, ethtool, tcpclient,
   udpclient, tcpserver, udpserver, ping, listcmd

   [lwip_enet] [I: hpm_lwip_enet_phy_adjust_link:1739]: en1(RTL8201F@2):
   link up speed=100M duplex=full
   [lwip_enet] [I: hpm_lwip_enet_phy_adjust_link:1739]: en0(RTL8211F@2):
   link up speed=1000M duplex=full

Both ports must report `link up` before any traffic test. Then:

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

A link that is down, a wrong PC address or a firewall on the PC is the usual
reason for "Request timed out".

Commands
--------

The shell echoes the command line, then prints the result. The samples below
are copied verbatim from the hpm6750evk2 console.

listcmd
~~~~~~~

::

   listcmd [-h]

Prints every registered command together with its usage string.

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

   * - Argument
     - Meaning
   * - no argument
     - print all interfaces
   * - `<if>`
     - interface name (`en0`, `en1`) or index (`1`, `2`)
   * - `<ip>`
     - new IPv4 address, dotted decimal only (no `/24` suffix)
   * - `netmask <m>` / `gw <g>`
     - optional, applied together with `<ip>`
   * - `up` / `down`
     - administratively enable / disable the interface
   * - `linkup` / `linkdown`
     - force the link state reported by the driver

Changing the address prints the applied configuration:

.. code-block:: console

   > ifconfig en0 192.168.100.209
   [lwip_conf] en0 IPv4 192.168.100.209/255.255.255.0 gw 192.168.100.1
   success

   > ifconfig en0
   en0: index=1 flags=UP,LINK mtu=1500 (default)
       inet 192.168.100.209 netmask 255.255.255.0 gw 192.168.100.1
       ether 90:40:35:5e:d0:3e

Disabling an interface keeps the address but drops the UP flag:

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

A malformed address is rejected (note: no CIDR suffix is accepted):

.. code-block:: console

   > ifconfig en0 192.168.100.209/24
   ifconfig: bad address "192.168.100.209/24"

ethtool
~~~~~~~

::

   ethtool [<if> | -s <if> [autoneg on|off] [speed 10|100|1000] [duplex half|full]]

Without `-s` it prints the PHY status. `-s` writes the PHY: disabling
autoneg together with `speed`/`duplex` forces the link mode.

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

Forcing a mode only works when the link partner supports it; with a gigabit
partner the link drops while the port is forced to 100M full:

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

   * - Option
     - Meaning
   * - `-c count`
     - number of echo requests (default 4)
   * - `-i interval_s`
     - interval between requests in seconds (default 1)
   * - `-s size`
     - ICMP payload size in bytes (default 32, i.e. a 40-byte ICMP message)
   * - `-I iface`
     - egress interface, name or index (see "Selecting the port with -I")

Large payload:

.. code-block:: console

   > ping -c 3 -s 1000 192.168.100.78
   PING 192.168.100.78 (192.168.100.78) 1000(1008) bytes of data.
   1008 bytes from 192.168.100.78: icmp_seq=1 ttl=64 time<1 ms
   1008 bytes from 192.168.100.78: icmp_seq=2 ttl=64 time<1 ms
   1008 bytes from 192.168.100.78: icmp_seq=3 ttl=64 time<1 ms
   --- 192.168.100.78 ping statistics ---
   3 packets transmitted, 3 received, 0% packet loss, time 2060ms

Error cases:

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

Starts an echo server on the board; the default port is 5002. Both commands
return immediately, the server keeps running until the board is reset. The
echo itself is visible on the PC side, the console only reports the start
(and refuses to start a second server).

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

   * - Option
     - Meaning
   * - `-I <if>`
     - egress interface, name or index
   * - `-t <sec>`
     - receive timeout in seconds (default 2)
   * - `-d <HH>`
     - payload fill byte in hex (default `00`)
   * - `-l <n>`
     - payload length in bytes (default 64, truncated to the MSS above it)

The client sends the payload, prints it as a hex dump, waits for the echo and
prints what came back:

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

Failure cases:

.. code-block:: console

   > tcpclient -I en0 192.168.100.78 59999
   tcpclient: connecting 192.168.100.78 59999 ...
   tcpclient: connect failed

   > tcpclient -I en0 1.2.3.4 5003
   tcpclient: connecting 1.2.3.4 5003 ...
   tcpclient: connect timeout

The commands run in the background: the shell is usable again while the
transfer is in progress, and the result is printed when it finishes.

Selecting the port with -I
--------------------------

`-I` selects the **egress interface**; it does not bind a source address.
The source address is taken from the interface itself, so the frames leave the
chosen port with that port's IP and MAC address.

.. list-table::
   :header-rows: 1
   :widths: 16 20 64

   * - Form
     - Example
     - Value
   * - name
     - `-I en0`
     - the name printed by `ifconfig`
   * - index
     - `-I 1`
     - the `index=` value printed by `ifconfig` (1-based)
   * - omitted
     - -
     - the stack routes by destination address

Both forms are equivalent, and the index is the number shown by `ifconfig`
(`en0` is 1, `en1` is 2); index 0 does not exist:

.. code-block:: console

   > ping -c 2 -I en1 192.168.200.78
   PING 192.168.200.78 (192.168.200.78) 32(40) bytes of data.
   40 bytes from 192.168.200.78: icmp_seq=1 ttl=64 time<1 ms
   40 bytes from 192.168.200.78: icmp_seq=2 ttl=64 time<1 ms
   --- 192.168.200.78 ping statistics ---
   2 packets transmitted, 2 received, 0% packet loss, time 1055ms

   > ping -c 2 -I 2 192.168.200.78
   (same result as above)

When the destination is not on the interface subnet, the packet goes through
that interface's gateway. Without a gateway on that subnet nothing answers:

.. code-block:: console

   > ping -c 2 -I en0 192.168.200.78
   PING 192.168.200.78 (192.168.200.78) 32(40) bytes of data.
   Request timed out.
   Request timed out.
   --- 192.168.200.78 ping statistics ---
   2 packets transmitted, 0 received, 100% packet loss, time 2028ms

TCP and UDP tests
-----------------

TCP and UDP are verified with an echo: whatever the peer sends comes back with
the same bytes. Two directions have to be tested - board as server and board
as client - because they exercise different code paths in the demo.

Board as server (PC connects to the board)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

1. Start the server on the board:

.. code-block:: console

   > tcpserver
   tcp server started on port 5002

2. Connect from the PC and type anything; the board echoes it back. On
   Linux:

.. code-block:: console

   $ nc 192.168.100.208 5002
   hello board
   hello board

   $ nc -u 192.168.100.208 5002      # UDP instead of TCP

On Windows, use NetAssist as a "TCP Client" (or the "UDP" protocol) with the
remote host `192.168.100.208` and the remote port `5002`; press Connect
(UDP: just send), type in the send box and check the receive box.

Board as client (board connects to the PC)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

1. Start an echo server on the PC. On Linux:

.. code-block:: console

   $ nc -l -p 5003          # TCP
   $ nc -u -l -p 5003       # UDP

On Windows, select "TCP Server" (or "UDP") in NetAssist, set the local port
to `5003` and open the listener.

2. Run the client on the board; the console shows the sent and the received
   bytes:

.. code-block:: console

   > tcpclient -I en0 -l 16 -d 41 192.168.100.78 5003
   tcpclient: connecting 192.168.100.78 5003 ...
   connected
   send 16 bytes:
     41 41 41 41 41 41 41 41 41 41 41 41 41 41 41 41
   recv 16 bytes:
     41 41 41 41 41 41 41 41 41 41 41 41 41 41 41 41
   peer closed

The PC side receives the same 16 bytes and sends them back:
`41 41 41 41 41 41 41 41 41 41 41 41 41 41 41 41`.

NetAssist field mapping
~~~~~~~~~~~~~~~~~~~~~~~

NetAssist (网络调试助手) is a common GUI tool on Windows. Map its fields as
follows; the "hexadecimal display" option makes the payload comparable with
the board's hex dump.

.. list-table::
   :header-rows: 1
   :widths: 26 37 37

   * - NetAssist field
     - Board as server (PC is client)
     - Board as client (PC is server)
   * - Protocol
     - TCP Client (or UDP)
     - TCP Server (or UDP)
   * - Local host / port
     - PC address, e.g. `192.168.100.78`, port 5003
     - PC address `192.168.100.78`, port `5003` (must match the board command)
   * - Remote host / port
     - `192.168.100.208`, port `5002`
     - not used
   * - Action
     - Connect, type in the send box, Send
     - Open/listen, wait for the board to connect
   * - Expected
     - the receive box shows the same text
     - the receive box shows `41 41 ...` for `-d 41`

For a UDP server on the PC (board as client) use the "UDP" protocol type and
the same local port; UDP has no connection step, the first datagram from the
board is enough.

Test matrix
-----------

.. list-table::
   :header-rows: 1
   :widths: 12 58 30

   * - Class
     - Case
     - Pass criteria
   * - normal
     - both ports report `link up`; `ping` to the PC on en0 and en1
     - 0% packet loss
   * - normal
     - `tcpserver` + `tcpclient` echo, `udpserver` + `udpclient` echo
     - sent bytes equal received bytes, both directions
   * - normal
     - `ifconfig` address change and restore
     - new address is reported and reachable
   * - boundary
     - `ping -s 1472` and `ping -s 1473`
     - 1472 passes, 1473 is fragmented or rejected per stack settings
   * - boundary
     - `tcpclient -l` above the MSS
     - payload is truncated with a message
   * - boundary
     - `-I` by name and by index
     - identical results
   * - error
     - `ping` to an unreachable host, `-I en9`, unknown option
     - documented error text, no hang
   * - error
     - `tcpserver` twice, client to a closed port
     - `already running` / `connect failed`

Troubleshooting
---------------

- **no link**: check the cable, then `ethtool <if>`; a forced
  speed/duplex that the partner does not support keeps the link down, use
  `ethtool -s <if> autoneg on` to restore it
- **ping timed out**: the PC address must be on the same subnet as the board
  port; check the PC firewall and the ARP entry
- **`-I` works on one port only**: a destination outside the interface
  subnet goes through that interface's gateway, which must exist
- **`connect failed` / `connect timeout`**: no listener on the PC, wrong
  port, or a firewall
- **UDP echo missing**: UDP has no connection, a firewall may drop the
  datagrams in either direction

Board Settings
--------------

- Connect a USB cable between the PC and the PWR DEBUG port of the board
- Connect an Ethernet cable between the PC and the RGMII/RMII port of the board

Project Configurations
----------------------

- Ethernet ports: `CONFIG_ENET0_EN` / `CONFIG_ENET1_EN` in `CMakeLists.txt`
  (the second port is only built for boards that have it)

- IPv4: static address by default (`192.168.100.208/24`, gateway
  `192.168.100.1`, see `samples/lwip/apps/lwip_conf.h`). Set `LWIP_DHCP` in
  `inc/lwipopts.h` and `CONFIG_ENETx_DHCP_EN` in `CMakeLists.txt` to 1 for
  DHCP.

- Descriptor counts come from `board.c`. They can be overridden per port with
  `CONFIG_ENET0_RX_DESC_NUM` / `CONFIG_ENET0_TX_DESC_NUM` (and the ENET1
  equivalents) in `CMakeLists.txt`; `samples/lwip/apps/lwip_conf.c` applies
  them after `board_enet_get_bd_info_by_idx()`.

- lwIP static memory (heap and memp pools) is placed in `.bss` by default
  (`LWIP_MEM_SECTION` is empty in the middleware port), so the DLM is only
  used by the descriptors and the linker heap/stack.

- RTOS variants: FreeRTOS `configTOTAL_HEAP_SIZE` and RT-Thread
  `RT_HEAP_SIZE` are 64 KB.
