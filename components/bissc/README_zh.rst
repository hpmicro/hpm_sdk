.. _bissc_control_component_zh:

BiSS-C 控制通讯组件
===================

概述
----

BiSS-C 控制通讯组件基于 HPM SEI 外设实现 BiSS-C 的 CDM/CDS 协议，同时保留常规 BiSS
帧中的周期位置数据传输。

组件支持：

- 寻址命令帧和广播命令帧。
- 单寄存器和连续寄存器读访问。
- 单寄存器和连续寄存器写访问。
- 未实现寄存器或受保护寄存器的拒绝响应。
- 支持由应用定义 slave 寄存器内容及逐地址访问权限。
- 返回 idle 前必须完成连续 14 个 ``CDM=0`` 的恢复序列。

SEI DATA 寄存器使用
-------------------

组件在每个方向使用一个 32 位 SEI DATA 寄存器。应用通过以下两个宏选择寄存器：

.. code-block:: c

   #define BISSC_CONTROL_CDM_DATA_IDX SEI_DAT_6
   #define BISSC_CONTROL_CDS_DATA_IDX SEI_DAT_7

- ``BISSC_CONTROL_CDM_DATA_IDX`` 指定 CDM 寄存器：master 发送，slave 接收。
- ``BISSC_CONTROL_CDS_DATA_IDX`` 指定 CDS 寄存器：master 接收，slave 发送。

``SEI_DAT_6`` 和 ``SEI_DAT_7`` 只是示例分配。用户应根据应用中 SEI DATA 寄存器的
占用情况配置这两个宏，并确保它们指向两个不同且未被其他数据通道使用的 DATA
寄存器。下文所有 SEI 和 BiSS-C 组件配置均使用这两个宏，修改宏定义即可统一调整
寄存器分配。

DATA 寄存器作为循环 bit 缓冲区使用。组件读取 ``DAT[STS].BIT_IDX``，确定下一个
BiSS 周期使用的物理 bit，并通过 ``DAT.SET`` 或 ``DAT.CLR`` 更新该位置。因此连续
访问跨越 32 bit 边界时仍复用同一个 DATA 寄存器。

应用在初始化组件前，将这两个 DATA 寄存器配置为 data mode、MSB first、
word non-reverse、32-bit word，设置 first_bit/max_bit=31、last_bit/min_bit=0。
``bissc_master_control_init()`` 和 ``bissc_slave_control_init()`` 初始化数据值及
bit 指针；DATA 格式、收发器、SEI 指令和 latch 事件由应用配置。

使能组件
--------

在应用 ``CMakeLists.txt`` 调用 ``find_package`` 前使能组件：

.. code-block:: cmake

   set(CONFIG_HPM_BISSC_CONTROL 1)

应用包含公共头文件：

.. code-block:: c

   #include "hpm_bissc_control.h"

并发调用与应用调度
------------------

上下文调度
^^^^^^^^^^

应用为每个协议上下文安排串行执行的调用顺序，统一调度请求提交、中止、错误报告、
帧处理和结果拷贝，以及相关 SEI engine 和 DATA 重置。组件将调度与同步交由应用管理。

推荐由一个执行上下文处理协议操作。其他任务或 ISR 通过共享缓冲区或事件队列传递请求和
错误事件，由协议处理方发布结果快照。应用可按场景选择专用任务、协议 ISR，或一组
互不抢占的 ISR。所有调用均位于任务上下文时，也可使用互斥锁串行访问上下文。
上述调度方式均需满足 CDS 接收后、同帧 timeout 发送 CDM 前完成帧处理的时间要求。

请求与结果交互
^^^^^^^^^^^^^^

Master 示例使用共享请求/结果缓冲区，一次处理一个请求。
``control_request`` 保存待提交请求，``control_result`` 保存完成结果，
``control_mailbox_state`` 标识缓冲区的使用状态。

1. 主循环填写 ``control_request`` 及数据缓冲区，将状态置为
   ``control_mailbox_request``，表示请求待处理。
2. LATCH3 ISR 在组件空闲时调用 ``bissc_master_submit()``，提交成功后将状态置为
   ``control_mailbox_active``，并逐帧调用 ``bissc_master_service_frame()``。
3. 请求完成后，ISR 将结果复制到 ``control_result``，将状态置为
   ``control_mailbox_result``，表示结果待读取。
4. 主循环读取结果和数据，打印后将状态置为 ``control_mailbox_empty``，再接受下一请求。

SEI 和断链定时器使用相同的 ``BISSC_CONTROL_IRQ_PRIORITY``，使两个 ISR 依次执行。
断链 ISR 在这一调度约定下完成 SEI 重置、错误报告及结果发布。

示例的共享状态、请求和结果声明为 ``volatile``。发送方先填写结构体，再更新状态，
接收方读取状态后复制数据。此调度针对单核主循环和互不抢占的 ISR。
结果读取和打印完成后，主循环将缓冲区标记为空闲，下一请求再更新相应内容。

Master 使用方法
---------------

初始化
^^^^^^

配置两个 DATA 寄存器后、使能 SEI engine 前初始化 SEI engine 和 master 上下文：

.. code-block:: c

   static bissc_master_context_t control;
   sei_engine_config_t engine_config = { 0 };

   /* CTRL[ENGINE][PTR_CFG].DAT_CDM selects the DATA register used by CDM. */
   engine_config.arming_mode = sei_arming_wait_trigger;
   engine_config.data_cdm_idx = BISSC_CONTROL_CDM_DATA_IDX;
   engine_config.data_base_idx = SEI_DAT_0;
   engine_config.init_instr_idx = 0;
   engine_config.wdg_enable = false;
   sei_engine_config_init(BOARD_SEI, BOARD_SEI_CTRL, &engine_config);

   bissc_master_control_init(&control,
                             BOARD_SEI,
                             BOARD_SEI_CTRL,
                             BISSC_CONTROL_CDM_DATA_IDX,
                             BISSC_CONTROL_CDS_DATA_IDX);

``engine_config.data_cdm_idx`` 和 ``bissc_master_control_init`` 的 CDM 参数必须使用
同一个 ``BISSC_CONTROL_CDM_DATA_IDX``。CDS 寄存器不由 ``DAT_CDM`` 字段选择，而是
由 SEI 接收指令和 ``bissc_master_control_init`` 的 CDS 参数共同指定。

提交请求
^^^^^^^^

上层通过 ``bissc_master_request_t`` 提交命令或寄存器访问。以下示例连续读取 6 个
寄存器：

.. code-block:: c

   static uint8_t read_data[6];
   bissc_master_request_t request = {
       .type = bissc_master_request_register_read,
       .operation.register_read = {
           .slave_id = 0,
           .register_address = 0x42,
           .register_count = sizeof(read_data),
           .data = read_data,
       },
   };

   bissc_master_submit(&control, &request);

``bissc_master_submit`` 会复制请求结构，但不会复制读写数据缓冲区。缓冲区必须保持
有效，直到请求完成。写缓冲区的内容在此期间保持稳定；读缓冲区至少容纳
``register_count`` 字节，组件在每字节校验通过后写入对应位置。

寄存器请求的 ``slave_id`` 范围为 0..7，``register_address`` 范围为
``0x00..0x7f``，``register_count`` 范围为 1..64。数量为 1 时访问单个寄存器，
大于 1 时连续访问。一次请求的地址范围应完整落在 ``0x00..0x3f`` 或
``0x40..0x7f`` 内；读写缓冲区的 ``data`` 指向有效存储。

``bissc_master_submit()`` 返回 ``status_success`` 表示请求已受理，事务结果在帧处理
完成后取得。参数无效时返回 ``status_invalid_argument``，上下文忙碌时返回
``status_fail``。应用在空闲时提交下一请求。

命令编码
^^^^^^^^

``bissc_master_command_request_t.command`` 使用 ``bissc_command_code_t`` 类型，
表示 2-bit CMD。同一编码的含义由寻址模式决定，填写 ``operation.command`` 时选择
对应的枚举常量。

``slave_mask`` 对应协议中的 8-bit IDS。值为 0 时发送广播命令；值为非零时发送
寻址命令，bit n 选择 ID=n 的 Slave。例如 ``0x05`` 选择 ID=0 和 ID=2。
``0xff`` 表示寻址选择 ID=0..7，仍需接收 IDA 确认。

.. list-table:: BiSS 命令
   :header-rows: 1
   :widths: 10 45 45

   * - CMD
     - 寻址模式
     - 广播模式
   * - 00
     - 激活选中 Slave 的过程数据通道
     - 关闭全部 Slave 的过程数据通道
   * - 01
     - 关闭选中 Slave 的控制通信
     - 激活全部 Slave 的控制通信
   * - 10
     - 总线耦合器进入 Standard Operation，或设备自定义功能
     - 总线耦合器进入 Feedback Operation，其他设备保留
   * - 11
     - 设备自定义功能
     - 保留

例如，向 ID=0 的 Slave 发送激活过程数据通道命令。

.. code-block:: c

   bissc_master_request_t request = {
       .type = bissc_master_request_command,
       .operation.command = {
           .slave_mask = 1U,
           .command = bissc_command_addressed_activate_process_data,
       },
   };

   bissc_master_submit(&control, &request);

广播命令使用 ``slave_mask=0`` 和对应的
``bissc_command_broadcast_*`` 常量。组件负责命令帧传输及接收回调，设备动作由应用
执行。例如 CMD=00 涉及过程数据通道及帧长度配置，CMD=01 涉及控制通信和 ID 分配。
应用应按设备实际支持的功能选择命令。

帧处理时序
^^^^^^^^^^

每个 BiSS 帧调用一次 ``bissc_master_service_frame``。该函数应在当前 BiSS frame 的
CDS 接收完成后尽快调用，以解析本帧 CDS 并准备本周期将发送的 CDM bit。此后 SEI
继续接收过程数据（Process Data，本例为位置数据和状态位）及其 CRC，
为软件在 timeout 前更新 CDM 留出处理时间。

Master 示例将 LATCH3 配置为在 SEI 指令指针离开 CDS 接收指令时触发。LATCH3 ISR 调用 ``bissc_master_service_frame``。

.. code-block:: c

   void isr_sei(void)
   {
       if ((irq_flag & sei_irq_latch3_event) != 0U) {
           bissc_master_service_frame(&control);
       }
   }

中断路径必须保持简短。ISR 中只保存诊断事件，所有打印放到主循环执行。

CDM bit 发送
^^^^^^^^^^^^

SEI 作为 BiSS-C master 时，以下两条指令共同完成一个 CDM bit 的发送：

.. code-block:: c

   sei_set_instr(BOARD_SEI, instr_idx++, SEI_INSTR_OP_WAIT,
                 SEI_INSTR_M_CK_HIGH, SEI_DATA_CONST_1,
                 SEI_DATA_CONST_1, 0);
   sei_set_instr(BOARD_SEI, instr_idx++, SEI_INSTR_OP_RECV,
                 SEI_INSTR_M_CK_HIGH, SEI_DATA_CONST_0,
                 SEI_DATA_CONST_1, 0);

第一条 ``WAIT`` 指令在 CLK 保持高电平的 timeout 阶段将当前 CDM bit 驱动到 CLK
线上。第二条 ``RECV`` 指令在发送完成后推进 ``engine_config.data_cdm_idx`` 指定的
CDM DATA 寄存器 bit 指针，使其指向下一周期要发送的 bit。

BiSS-C 在线路上传输的 CDM 电平与逻辑 CDM bit 取反。DATA 寄存器不能自动完成这种
反相。因此 master 组件在把逻辑 CDM bit 写入 CDM DATA 寄存器前，由软件对其取反。逻辑空闲值
``CDM=0`` 在 DATA 寄存器中对应物理值 1，所以初始化 CDM 循环缓冲区时使用
``0xffffffff``。

寄存器起始位握手
^^^^^^^^^^^^^^^^

每个寄存器数据字节以起始位 S 开始。Master 发送 CDM S=1 后，Slave 通过 CDS S=1
确认已准备好本字节的数据传输。

读访问中，首字节及后续字节均允许 Slave 延迟返回 CDS 起始位。准备数据期间，
Slave 返回 CDS=0，Master 在每个 BiSS 帧重复发送 CDM S=1。收到 CDS S=1 后，
Master 从后续帧接收该字节的数据和 CRC。数据接收阶段 Master 发送零，Slave 在
解析当前字节时忽略起始位之后的 13 个 CDM bit，同时继续检测连续 14 个零 CDM bit
组成的恢复序列。

写访问中，首个字节要求 Slave 立即返回 CDS S=1，否则 Master 返回
``bissc_master_result_transfer_error`` 并进入恢复阶段。连续写访问的后续字节允许
Slave 延迟返回 CDS 起始位。等待期间 Slave 返回 CDS=0，Master 逐帧重复发送
CDM S=1；收到 CDS S=1 后，Master 在同一 BiSS 帧准备并发送该字节的数据 MSB，
随后发送其余数据位和 CRC。

每收到一帧等待应答 CDS=0，Master 将 busy 计数加一；收到 CDS S=1 后清零。
编译宏 ``BISSC_REGISTER_START_BUSY_MAX_CNT`` 配置上限，默认值为 20。
连续第 20 帧仍收到 CDS=0 时，Master 以 ``bissc_master_result_timeout`` 结束
当前访问并进入恢复阶段。每个字节独立计数，实际等待时长由 BiSS 帧周期决定。

应用可在 ``find_package`` 之后为组件源文件设置此宏，例如使用
``sdk_compile_definitions(BISSC_REGISTER_START_BUSY_MAX_CNT=20)``。

连续寄存器访问确认
^^^^^^^^^^^^^^^^^^

Slave 在每个数据字节及其 CRC 之后，通过 CDS 发送停止位 P，用于确认下一寄存器
地址能否按当前读写方式继续访问。Master 先校验当前字节的数据和 CRC，再处理 P。

- ``P=0`` 表示下一地址可继续访问。当前字节计入完成数量；若请求还有剩余字节，
  Master 发送下一个 CDM 起始位 S，Slave 按递增后的地址处理下一字节。
- ``P=1`` 表示下一地址不可继续访问，例如该地址未实现、访问权限受限或到达连续
  访问边界。当前有效字节仍计入完成数量；若请求还有剩余字节，Master 进入恢复
  阶段，结果为 ``bissc_master_result_sequence_terminated``，失败地址为下一地址。

当请求数量已经全部完成时，Master 进入恢复阶段并返回成功，P 表示的下一地址
可访问性不影响本次结果。

例如，``0x1f`` 可读而 ``0x20`` 未实现时，Slave 在返回 ``0x1f`` 的数据及 CRC
后发送 P=1。从 ``0x1f`` 读取两字节的请求完成数为 1、失败地址为 ``0x20``；
只读取 ``0x1f`` 一个字节的请求则成功完成。

获取结果
^^^^^^^^

通过 ``bissc_master_is_complete`` 查询完成状态，并通过
``bissc_master_get_result`` 获取结果。普通事务在连续 14 个零 CDM bit 实际发送完成、
Master 回到 idle 后发布结果。链路丢失时的失败通知和恢复流程见“返回 Idle”。

``bissc_master_result_t`` 中，``code`` 表示事务结果；寄存器请求通过
``requested_count`` 和 ``completed_count`` 表示请求及已完成的字节数量。
读请求的前 ``completed_count`` 字节可供应用使用。失败不会回滚此前已完成的写入。
``failed_address`` 在寄存器拒绝、等待次数达到上限、CRC 错误及连续访问终止等路径
中标识相应地址；其他结果应按 ``code`` 解读。

寻址命令通过 ``selected_ids`` 和 ``acknowledged_ids`` 记录选择及应答的 ID 掩码。
广播命令省略 IDA，应以成功结果表示发送流程完成。``bissc_master_get_result()``
读取结果后保留完成标志，下一次成功提交请求时清除该标志。

应用通过 ``bissc_master_abort()`` 中止活动请求后，继续逐帧调用 service 函数，
待恢复完成取得 ``bissc_master_result_aborted``，然后复用数据缓冲区。

Slave 使用方法
--------------

寄存器 RAM 镜像
^^^^^^^^^^^^^^^^

BiSS slave 使用 7-bit 寄存器地址，地址范围为 ``0x00..0x7f``。组件提供
``bissc_slave_register_memory_t`` 作为 RAM 镜像类型，但该类型的实例、寄存器内容
以及每个地址的 implemented、readable、writable 属性均由应用定义：

.. code-block:: c

   static bissc_slave_register_memory_t registers;

   bissc_slave_register_memory_init(&registers);
   /* 此处可将 EEPROM 中的寄存器数据复制到 registers.memory。 */
   bissc_slave_register_set_access(&registers, 0x10, true, true, true);
   bissc_slave_register_set_access(&registers, 0x42, true, true, false);
   registers.memory[0x10] = 0x5a;
   registers.memory[0x42] = 0x12;

``bissc_slave_register_memory_init`` 会清零 RAM 镜像和全部访问属性。EEPROM 中的
初始值应在调用该函数后由应用复制到 ``registers.memory``。

通过 ``bissc_slave_register_set_access()`` 为地址设置 implemented、readable 和
writable 属性。RAM 后端在收到起始位后立即准备应答，每字节读写均在内存中完成。

协议处理函数在调用 ``bissc_slave_service_frame()`` 的执行上下文中访问 RAM 镜像。
采用 SEI ISR 驱动时，寄存器读写使用 RAM 完成；需要持久化的寄存器先更新 RAM
镜像，再由应用在主循环或任务中写回 EEPROM。

初始化
^^^^^^

使能 SEI engine 前初始化 SEI engine 和 slave 上下文：

.. code-block:: c

   static bissc_slave_context_t control;
   sei_engine_config_t engine_config = { 0 };

   /* CTRL[ENGINE][PTR_CFG].DAT_CDM selects the DATA register used by CDM. */
   engine_config.arming_mode = sei_arming_direct_exec;
   engine_config.data_cdm_idx = BISSC_CONTROL_CDM_DATA_IDX;
   engine_config.data_base_idx = SEI_DAT_0;
   engine_config.init_instr_idx = 0;
   engine_config.wdg_enable = true;
   engine_config.wdg_action = sei_wdg_exec_exception_instr;
   engine_config.wdg_instr_idx = 0;
   engine_config.wdg_time = 5000;
   sei_engine_config_init(BOARD_SEI, BOARD_SEI_CTRL, &engine_config);

   bissc_slave_control_init(&control,
                            BOARD_SEI,
                            BOARD_SEI_CTRL,
                            BISSC_CONTROL_CDM_DATA_IDX,
                            BISSC_CONTROL_CDS_DATA_IDX,
                            0,
                            &registers);

``engine_config.data_cdm_idx`` 和 ``bissc_slave_control_init`` 的 CDM 参数同样必须使用
``BISSC_CONTROL_CDM_DATA_IDX``。Slave 的 CDS 寄存器由 SEI 发送指令和组件初始化参数
共同指定为 ``BISSC_CONTROL_CDS_DATA_IDX``。

帧处理与回调
^^^^^^^^^^^^

SEI timeout 指令采集当前 CDM bit 后，调用 ``bissc_slave_service_frame``。该函数
解析当前 CDM，并为下一个 BiSS 帧准备 CDS。

通过 ``bissc_slave_set_command_callback()`` 注册命令回调。回调收到
``user_data``、2-bit ``command`` 以及 ``broadcast`` 标志，由应用结合广播标志解释
命令含义。回调在 ``bissc_slave_service_frame()`` 的调用上下文中执行；采用 SEI ISR
驱动时，只记录事件或安排延后处理，在主循环或任务中执行耗时操作和打印。

.. note::

   Slave 的 SEI 指令使用 ``SEI_INSTR_S_CK_TIMEOUT_EN`` 使能 timeout 检测。timeout
   事件结束时，SEI 自动采样 CLK 线上的物理 CDM 电平，并将其写入
   ``engine_config.data_cdm_idx`` 指定的 CDM DATA 寄存器，同时推进该寄存器的 bit
   指针。``bissc_slave_service_frame`` 读取该物理值后由软件取反，得到协议使用的
   逻辑 CDM bit。

寄存器拒绝行为
^^^^^^^^^^^^^^

首个寄存器无效时，slave 反相返回 W bit：

- 写请求 ``RW=01`` 返回 ``RW=00``。
- 读请求 ``RW=10`` 返回 ``RW=11``。

头部 CRC 错误或 ID 不匹配时，Slave 忽略头部之后的帧，不访问寄存器。拒绝首地址、
缺少数据起始位或数据校验失败后，也停止访问并等待恢复序列。

写操作在起始位、目标权限、完整数据字节、CRC 和 CDM stop 均有效后提交到 memory。
后续地址的接受或拒绝通过 CDS P 通知 Master，处理流程见 Master 使用方法中的
“连续寄存器访问确认”。

返回 Idle
---------

Master 的成功、拒绝、中止和错误路径都进入 14-zero 恢复状态。Slave 独立统计连续
零 CDM bit，并在第 14 个零后复位协议解析器。恢复期间 master 不接受新请求。

Master 在请求帧头之前也发送 14 个零 CDM bit，以建立控制帧起始边界。每个 BiSS
帧携带一个 CDM 和一个 CDS bit，控制事务随连续的 BiSS 帧逐步完成。

链路丢失时，应用先停止并重置 SEI engine 和 DATA 指针，再调用
``bissc_master_report_link_loss``，最后重新使能 engine。活动请求立即发布传输失败，
应用可释放缓冲区；此时完成标志可为 true，而 busy 仍为 true。恢复帧连续完成 14 个
零 CDM bit 后才允许提交新请求。普通 TRX 错误使用 ``bissc_master_report_transfer_error``。

Slave 在硬件 watchdog 或收发错误后，由应用停止 engine、重置指令和过程数据指针，
再调用 ``bissc_slave_reset()`` 并重新使能 engine。该函数复位控制解析状态和
CDM/CDS 数据值及指针，保留应用的寄存器 RAM 内容、访问属性和命令回调。

组件支持范围
------------

组件提供寻址命令、广播命令、单字节及连续寄存器访问的 CDM/CDS 协议处理。
Slave ID 由应用通过 ``bissc_slave_control_init()`` 的 ``slave_id`` 参数指定，
收到的命令通过应用注册的回调处理。

Slave 在头部 CRC 校验后确认第二个起始位 S，随后应答 Addressed 命令的 IDA，
并在有效 EX 到达时调用命令回调。第二个 S 无效时，Slave 停止处理该命令并等待
连续 14 个零 CDM bit 恢复；Broadcast 命令同样执行起始位检查。

组件支持固定配置 Slave ID 的控制通信。尚未支持的协议功能和接入流程包括以下内容。

- 每个控制帧重新分配 Slave ID 的动态 ID 分配机制。
- IDL8 溢出检测及超过 8 个 Slave 的 ID 管理。
- 多从站链路中的 CDS 传递和从站协同处理。
- Short/Reduced Frame 的专用 SEI 接入和自动帧格式切换流程。

CMD=00/01 已支持命令帧传输和回调。过程数据通道启停、控制通信使能，以及相应的
ID 分配和 SEI 帧配置调整由应用实现，组件提供的命令回调用于接入这些设备动作。
使用真实设备时，应用应按命令效果同步调整 Master 和 Slave 的帧配置。

寻址命令在第二个 S 与 EX 之间发送 7 个零周期，接收完整的 IDA0..7 后，在收到
IDA7 的同一帧准备 EX。

参考示例
--------

以下配套例程演示固定 ID 的单从站通信，包含 SEI 普通 BiSS 帧配置、Master 串口
请求交互、Slave RAM 寄存器和命令回调。

- ``samples/drivers/sei/master/bissc``
- ``samples/drivers/sei/slave/bissc``
