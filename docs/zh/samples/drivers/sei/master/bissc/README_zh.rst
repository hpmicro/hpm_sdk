.. _sei_master_connect_bissc_encoder_zh:

SEI Master：连接 BiSS-C 编码器
==============================

概述
----

本示例使用 SEI 接收 BiSS-C 过程数据（Process Data），并实现控制通讯的寻址命令、
广播命令、单字节及连续寄存器读写。配套 Slave 使用固定 ID=0 和普通 BiSS 帧。

控制通讯使用两个 32 位循环 DATA 寄存器。通过
``BISSC_CONTROL_CDM_DATA_IDX`` 选择 CDM 发送寄存器，通过
``BISSC_CONTROL_CDS_DATA_IDX`` 选择 CDS 接收寄存器。默认分别为
``SEI_DAT_6``、``SEI_DAT_7``，可根据寄存器分配情况配置。
软件按 ``DAT[STS].BIT_IDX`` 更新 bit，连续访问跨越 32 bit 边界时复用原寄存器。

应用接口与时序
--------------

应用使用 ``bissc_master_request_t`` 提交 command、register_read 或 register_write。
本例主循环填写共享请求缓冲区并标记为待处理，LATCH3 ISR 在空闲时调用
``bissc_master_submit()``。
组件复制请求，数据缓冲区需保持有效直到完成。LATCH3 在 CDS 接收指令结束时调用
``bissc_master_service_frame()``，为当前帧 timeout 准备 CDM。ISR 只处理协议和保存
诊断事件，打印在主循环执行。默认时钟为 1 MHz，帧周期为 1 ms。

应用通过共享请求/结果缓冲区串行调度组件接口。SEI 和断链定时器使用相同的
``BISSC_CONTROL_IRQ_PRIORITY``，两个 ISR 依次执行。
ISR 填写共享结果缓冲区并标记为就绪，主循环打印完成后将缓冲区标记为空闲，再接受
下一请求。``control_mailbox_state`` 标识待处理、执行中、结果就绪和空闲等状态。
共享状态、请求和结果使用 ``volatile`` 变量，先填写数据再更新状态。
本例按单核主循环与互不抢占的协议 ISR 调度。

读的每个字节、连续写的后续字节支持延迟 CDS 起始位。每帧未收到起始位时计数，
上限由编译宏 ``BISSC_REGISTER_START_BUSY_MAX_CNT`` 配置，默认 20 帧。
连续第 20 帧仍收到 CDS=0 时结束请求并进入恢复。收到起始位后清零，每个字节独立计数。
普通事务完成前实际发送 14 个零 CDM bit。断链使用
``bissc_master_report_link_loss()`` 立即发布失败结果，恢复期间 busy 保持为 true，
连续完成 14 个零周期后才接受新请求。

每个 BiSS 帧接收一个 CDS bit，并发送一个 CDM bit，控制事务跨多个帧完成。
过程数据包含 12-bit 多圈值、12-bit 单圈值、2-bit 状态和 6-bit CRC。
位置快照每 200 帧发布一次，在默认帧周期下约每 200 ms 打印一次。

位置快照和采样延迟诊断各使用一份共享缓冲区，通过 volatile ready flag 交接数据。
主循环将数据复制到局部变量后再清除 ready flag，供 ISR 填写下一份数据。
占用期间 ISR 保留原数据并跳过新诊断快照的发布。
采样点调整、TRX 错误及断链通知使用 ``volatile bool`` flag。ISR 置位，主循环
观察 flag 后清零并打印诊断。同一 flag 置位期间发生的重复事件允许合并为一次通知。

硬件连接
--------

- 两块开发板分别运行 Master 和 ``samples/drivers/sei/slave/bissc``。
- DATA_P/DATA_N 对接，Master CLKO_P/CLKO_N 接 Slave CLKI_P/CLKI_N。
- 两块开发板 GND 相连。

具体引脚及收发器连接按开发板 SEI 接口配置。两端过程数据长度、位序及 CRC 参数
应匹配；调整 ``BISSC_FRAME_PERIOD_US`` 可设置帧周期。

运行现象
--------

先启动 Slave，再启动 Master。串口配置为 115200，输入下列单个按键。
上电后进入菜单，按键选择操作。等待当前请求结果打印完毕后，再输入下一操作。

.. code-block:: console

   BiSS-C control demo:
     1 - addressed command (slave 0, command 0)
     2 - broadcast command (command 1, activate control communication)
     3 - read Profile ID + serial (0x42..0x47)
     4 - write single register (0x10, incrementing value)
     5 - read several registers (0x78..0x7F)
     6 - write several registers (0x10..0x12)
     7 - read back registers (0x10..0x12)
     8 - read unimplemented register (0x20)
     9 - read across rejected address (0x1F..0x20)
     h - show this menu

测试条件与顺序
^^^^^^^^^^^^^^

以下预期结果适用于配套 Slave 的默认寄存器配置。重新启动 Master 和 Slave，
先启动 Slave，再按 ``1`` 至 ``9`` 的顺序各输入一次，等待每次结果输出后再继续。
此时 ``0x10..0x12`` 和 ``0x1f`` 的初始值为零，Master 首次按 ``4`` 写入 ``5a``。
再次按 ``4`` 时，写入值依次递增为 ``5b``、``5c`` 等。

所有寄存器读请求均通过 ``submit_control_register_read()`` 统一清零整个
``demo_data`` 数组后提交，覆盖按键 ``3``、``5``、``7``、``8``、``9``。
读请求在每个字节校验通过后更新 ``demo_data``，以结果中 ``completed_count`` 指定
的前若干字节作为本次有效数据。部分完成时，其余位置保持为本次读前清零的值。
按 ``6`` 的写入值独立递增，第一次为 ``11 22 33``，第二次为 ``12 23 34``，
第三次为 ``13 24 35``，每个字节按 8 位值循环。按 ``7`` 的读回结果应与最近一次
完成的写入一致。以下输出示例按 ``6`` 首次执行的值列出。

``7`` 读取的是寄存器当前内容。为校对 ``11 22 33``，先完成 ``6`` 的首次写入，
并保持 Slave 运行。单独校对 ``4`` 时，可在首次按 ``4`` 后、按 ``6`` 前输入
``7``，默认初值下预期为 ``Read data: 5a 00 00``。

预期输出
^^^^^^^^

按上述顺序测试时，Master 控制结果应与下列输出一致。每段第一行是串口输入的
按键回显，``Queued`` 表示共享请求缓冲区已标记为待处理，随后输出事务结果。
周期性的 ``MT/ST/EW/CRC``、时间戳和 ``delta`` 诊断可穿插在这些行之间，
位置数据与时间戳随运行变化。校对控制通信时，以各项 ``Control result`` 及
``Read data``、``Write data`` 为准。

.. code-block:: console

   1
   Queued, waiting for result...
   Control result:0, completed:0/0

   2
   Queued, waiting for result...
   Control result:0, completed:0/0

   3
   Queued, waiting for result...
   Control result:0, completed:6/6
   Read data: 12 34 01 02 03 04

   4
   Queued, waiting for result...
   Control result:0, completed:1/1
   Write data: 5a

   5
   Queued, waiting for result...
   Control result:0, completed:8/8
   Read data: 10 20 30 40 50 60 01 a5

   6
   Queued, waiting for result...
   Control result:0, completed:3/3
   Write data: 11 22 33

   7
   Queued, waiting for result...
   Control result:0, completed:3/3
   Read data: 11 22 33

   8
   Queued, waiting for result...
   Control result:7, completed:0/1, failed address:0x20

   9
   Queued, waiting for result...
   Control result:8, completed:1/2, failed address:0x20
   Read data: 00

``8`` 和 ``9`` 是寄存器拒绝测试。分别得到 result=7、result=8 及上述完成数量，
即符合预期。``9`` 的 ``Read data: 00`` 来自已完成的 ``0x1f``，而 ``0x20`` 被拒绝。

``Control result`` 为结果枚举值，0 表示成功，7 表示 register_rejected，8 表示
sequence_terminated。``completed`` 表示已完成/请求的字节数。失败时打印
``failed address``，其含义按结果码解读。
命令请求的字节计数显示为 ``0/0``。连续访问部分完成时，Master 也会打印已完成的数据。

配套 Slave 的命令回调记录命令，由 Slave 主循环打印命令和广播标志。
测试 ``1`` 和 ``2`` 时，在 Slave 串口分别校对
``Control command:0, broadcast:0`` 和 ``Control command:1, broadcast:1``。
Master 的 ``0/0`` 是命令请求的字节计数；Broadcast 省略 IDA，Slave 通知用于确认接收。
按键 ``1`` 对应 ``slave_mask=1``，按键 ``2`` 对应 ``slave_mask=0``。
配套 Slave 收到上述命令后执行通知和打印流程，过程数据持续发送。
