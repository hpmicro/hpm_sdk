.. _sei_master_connect_hiperface_encoder:

SEI Master: Connect HIPERFACE Encoder
==========================================================================

概述
------

该工程主要演示通过SEI接口获取HIPERFACE编码器位置数据，自动计算采样/更新延时，并通过串口将信息打印出来。

配置
------

- HIPERFACE编码器的型号为SKM36-HFA0-K02。

- 将SEI接口信号DATA_P/DATA_N与编码器的数据信号相连接，编码器通过外接电源+9V供电。

运行现象
------------

- 看门狗超时后，示例停止周期触发和 SEI engine，在主循环中等待 1 s，再复位通信状态并重新尝试通信。
  发生传输错误时，示例打印 ``TRX Error!`` 并跳过本次中断的位置输出。
  正常通信周期为 200 ms。

- 验证断线重连时，保持编码器 +9V 供电，断开 DATA_P/DATA_N 后重新连接。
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
   SEI master hiperface sample
   Started sei engine!
   rev:0xa, pos:0x5a500000, addr:0x40, CRC:0x2, TimeDelta:7760 us
   rev:0xa, pos:0x5a600000, addr:0x40, CRC:0x1, TimeDelta:7760 us
   rev:0xa, pos:0x5a700000, addr:0x40, CRC:0x0, TimeDelta:7760 us
   rev:0xa, pos:0x5a800000, addr:0x40, CRC:0xf, TimeDelta:7760 us
   rev:0xa, pos:0x5a900000, addr:0x40, CRC:0xe, TimeDelta:7760 us
   rev:0xa, pos:0x5aa00000, addr:0x40, CRC:0xd, TimeDelta:7760 us
   rev:0xa, pos:0x5ab00000, addr:0x40, CRC:0xc, TimeDelta:7760 us
   rev:0xa, pos:0x5ac00000, addr:0x40, CRC:0xb, TimeDelta:7760 us
   rev:0xa, pos:0x5ad00000, addr:0x40, CRC:0xa, TimeDelta:7760 us
   rev:0xa, pos:0x5ae00000, addr:0x40, CRC:0x9, TimeDelta:7760 us
   rev:0xa, pos:0x5af00000, addr:0x40, CRC:0x8, TimeDelta:7760 us
   rev:0xa, pos:0x5b000000, addr:0x40, CRC:0x17, TimeDelta:7760 us
   rev:0xa, pos:0x5b100000, addr:0x40, CRC:0x16, TimeDelta:7760 us
   rev:0xa, pos:0x5b200000, addr:0x40, CRC:0x15, TimeDelta:7760 us
   rev:0xa, pos:0x5b300000, addr:0x40, CRC:0x14, TimeDelta:7760 us
   rev:0xa, pos:0x5b400000, addr:0x40, CRC:0x13, TimeDelta:7760 us
