.. _sei_master_connect_nikon_encoder:

SEI Master: Connect NIKON Encoder
==================================================================

概述
------

该工程主要演示通过SEI接口获取NIKON编码器（型号为MAR-MC42AHN00）位置数据，自动计算采样/更新延时，并通过串口将信息打印出来。

配置
------

- 需要两块开发板，一块板子作为Master，一块板子作为Slave。

- Slave的sample的路径为：samples/drivers/sei/slave/nikon，master即为本示例。

- 将Master的SEI接口信号DATA_P/DATA_N与Slave的SEI接口信号DATA_P/DATA_N相连接。

- 将Master的GND与Slave的GND相连接。

运行现象
------------

- 看门狗超时后，示例停止周期触发和 SEI engine，在主循环中等待 1 s，再复位通信状态并重新尝试通信。
  发生传输错误时，示例打印 ``TRX Error!`` 并跳过本次中断的位置输出。
  正常通信周期为 20 ms。

- 验证断线重连时，保持连接设备的供电，断开 DATA_P/DATA_N 后重新连接。
  串口打印 ``WDG Active!`` 后，经过重试等待时间会打印 ``Restarting sei communication!``。
  应检查重连后位置数据是否恢复输出；若通信仍不可用，后续看门狗超时会再次触发延时重试。

- 通过串口终端查看到的log如下，ST数值每次加1。


.. code-block:: console

   ----------------------------------------------------------------------
   $$\   $$\ $$$$$$$\  $$\      $$\ $$\
   $$ |  $$ |$$  __$$\ $$$\    $$$ |\__|
   $$ |  $$ |$$ |  $$ |$$$$\  $$$$ |$$\  $$$$$$$\  $$$$$$\   $$$$$$\
   $$$$$$$$ |$$$$$$$  |$$\$$\$$ $$ |$$ |$$  _____|$$  __$$\ $$  __$$\
   $$  __$$ |$$  ____/ $$ \$$$  $$ |$$ |$$ /      $$ |  \__|$$ /  $$ |
   $$ |  $$ |$$ |      $$ |\$  /$$ |$$ |$$ |      $$ |      $$ |  $$ |
   $$ |  $$ |$$ |      $$ | \_/ $$ |$$ |\$$$$$$$\ $$ |      \$$$$$$  |
   \__|  \__|\__|      \__|     \__|\__| \_______|\__|       \______/
   ----------------------------------------------------------------------
   SEI master nikon sample
   Started sei engine!
   ST:0xfffa5, MT:0x8888, CRC:0x63, TimeDelta:307*0.1us
   ST:0xfffa6, MT:0x8888, CRC:0x5e, TimeDelta:307*0.1us
   ST:0xfffa7, MT:0x8888, CRC:0x9a, TimeDelta:307*0.1us
   ST:0xfffa8, MT:0x8888, CRC:0x53, TimeDelta:307*0.1us
   ST:0xfffa9, MT:0x8888, CRC:0x97, TimeDelta:307*0.1us
   ST:0xfffaa, MT:0x8888, CRC:0xaa, TimeDelta:307*0.1us
   ST:0xfffab, MT:0x8888, CRC:0x6e, TimeDelta:307*0.1us
   ST:0xfffac, MT:0x8888, CRC:0xd0, TimeDelta:307*0.1us
   ST:0xfffad, MT:0x8888, CRC:0x14, TimeDelta:307*0.1us
   ST:0xfffae, MT:0x8888, CRC:0x29, TimeDelta:307*0.1us
   ST:0xfffaf, MT:0x8888, CRC:0xed, TimeDelta:307*0.1us
   ST:0xfffb0, MT:0x8888, CRC:0xca, TimeDelta:307*0.1us
   ST:0xfffb1, MT:0x8888, CRC:0xe, TimeDelta:307*0.1us
   ST:0xfffb2, MT:0x8888, CRC:0x33, TimeDelta:307*0.1us
   ST:0xfffb3, MT:0x8888, CRC:0xf7, TimeDelta:307*0.1us
   ST:0xfffb4, MT:0x8888, CRC:0x49, TimeDelta:307*0.1us

