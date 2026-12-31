.. _sei_master_connect_tamagawa_encoder:

SEI Master: Connect TAMAGAWA Encoder
========================================================================

概述
------

该工程主要演示通过SEI接口获取多摩川编码器位置数据，自动计算采样/更新延时，并通过串口将信息打印出来。

配置
------

- 多摩川编码器的型号为TS5700N8401。

- 将SEI接口信号DATA_P/DATA_N与编码器的数据信号相连接，编码器通过开发板+5V供电。

运行现象
------------

- 看门狗超时后，示例停止周期触发和 SEI engine，在主循环中等待 1 s，再复位通信状态并重新尝试通信。
  发生传输错误时，示例打印 ``TRX Error!`` 并跳过本次中断的位置输出。
  正常通信周期为 20 ms。

- 验证断线重连时，保持连接设备的供电，断开 DATA_P/DATA_N 后重新连接。
  串口打印 ``WDG Active!`` 后，经过重试等待时间会打印 ``Restarting sei communication!``。
  应检查重连后位置数据是否恢复输出；若通信仍不可用，后续看门狗超时会再次触发延时重试。

- 通过串口终端查看到的log如下，旋转编码器，相应的数值会变化。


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
   SEI master tamagawa sample
   Started sei engine!
   MT:0x8888, ST:0xa5a5, ALMC:0, CRC:0xd, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5a6, ALMC:0, CRC:0xe, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5a7, ALMC:0, CRC:0xf, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5a8, ALMC:0, CRC:0, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5a9, ALMC:0, CRC:0x1, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5aa, ALMC:0, CRC:0x2, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5ab, ALMC:0, CRC:0x3, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5ac, ALMC:0, CRC:0x4, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5ad, ALMC:0, CRC:0x5, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5ae, ALMC:0, CRC:0x6, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5af, ALMC:0, CRC:0x7, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5b0, ALMC:0, CRC:0x18, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5b1, ALMC:0, CRC:0x19, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5b2, ALMC:0, CRC:0x1a, TimeDelta:462*0.1us
   MT:0x8888, ST:0xa5b3, ALMC:0, CRC:0x1b, TimeDelta:462*0.1us

