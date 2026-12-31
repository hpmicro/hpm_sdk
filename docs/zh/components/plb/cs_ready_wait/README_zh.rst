.. _plb_cs_ready_wait_component:

PLB CS/READY WAIT逻辑组件
=========================

概述
----

一些并口器件工作于FEMC ASYNC SRAM wait模式，当CS低电平有效时，器件收到FEMC的OE或WE的下降沿后，会将其Ready信号拉低，待其数据准备好之后（时间不定），会将ready信号拉高。

但该ready信号并不满足femc对wait信号的时序要求：在OE/WE下降沿之前，wait信号必须为低电平。因此，需要重新生成一个wait信号，以供FEMC使用。

.. image:: ../../../../../components/plb/cs_ready_wait/doc/femc_async_sram_wait_mode.png

该组件使用一个PLB Type-B通道，根据CS和READY的边沿生成一个满足FEMC时序要求的WAIT信号。

* CS下降沿或READY下降沿将WAIT清零；
* READY上升沿或CS上升沿将WAIT置一；
* 没有相关边沿时，WAIT保持当前状态。

波形如下：

.. image:: ../../../../../components/plb/cs_ready_wait/doc/cs_ready_wait.png


该设计将边沿检测放在TRGMUX，将状态保存和状态输出放在PLB Type-B中。事件到达PLB后，
WAIT在下一个PLB时钟周期更新。

设计原理
--------

TRGMUX边沿输入
~~~~~~~~~~~~~~~~

PLB Type-B每个通道有4个TRGM输入，组件将它们配置为以下信号：

.. list-table:: Type-B输入分配
   :header-rows: 1

   * - Type-B输入
     - 信号
     - TRGM输出配置
   * - IN0
     - CS下降沿
     - ``trgm_output_pulse_at_input_falling_edge``
   * - IN1
     - READY上升沿
     - ``trgm_output_pulse_at_input_rising_edge``
   * - IN2
     - READY下降沿
     - ``trgm_output_pulse_at_input_falling_edge``
   * - IN3
     - CS上升沿
     - ``trgm_output_pulse_at_input_rising_edge``

Type-B LUT索引由 ``IN3 IN2 IN1 IN0`` 组成，索引值为：

.. code-block:: text

   slice = (IN3 << 3) | (IN2 << 2) | (IN1 << 1) | IN0

状态值和输出
~~~~~~~~~~~~

Type-B数据单元只使用0和1两个状态值：

* CMP0 = 1，作为WAIT置一的状态值；
* CMP1 = 0，作为WAIT清零的状态值；
* OUT0比较模式为 ``plb_cmp_mode_ge``，因此状态值为1时OUT0为高电平，状态值为0时OUT0为低电平。

OUT0通过TRGMUX连接到 ``wait_output_trgmux``，作为WAIT输出。

LUT状态转移
~~~~~~~~~~~~

没有边沿时，LUT操作为 ``plb_slice_opt_keep``。READY上升沿或CS上升沿出现时，操作为
``plb_slice_opt_get_cmp0_val``；CS下降沿或READY下降沿出现时，操作为
``plb_slice_opt_get_cmp1_val``。

下表列出完整的16项LUT。置一事件具有优先级，因此同一PLB时钟内如果上升沿与下降沿同时出现，WAIT被置一。

.. list-table:: Type-B LUT
   :header-rows: 1

   * - IN3
     - IN2
     - IN1
     - IN0
     - slice
     - 下一状态
   * - 0
     - 0
     - 0
     - 0
     - 0
     - 保持
   * - 0
     - 0
     - 0
     - 1
     - 1
     - 0
   * - 0
     - 0
     - 1
     - 0
     - 2
     - 1
   * - 0
     - 0
     - 1
     - 1
     - 3
     - 1
   * - 0
     - 1
     - 0
     - 0
     - 4
     - 0
   * - 0
     - 1
     - 0
     - 1
     - 5
     - 0
   * - 0
     - 1
     - 1
     - 0
     - 6
     - 1
   * - 0
     - 1
     - 1
     - 1
     - 7
     - 1
   * - 1
     - 0
     - 0
     - 0
     - 8
     - 1
   * - 1
     - 0
     - 0
     - 1
     - 9
     - 1
   * - 1
     - 0
     - 1
     - 0
     - 10
     - 1
   * - 1
     - 0
     - 1
     - 1
     - 11
     - 1
   * - 1
     - 1
     - 0
     - 0
     - 12
     - 1
   * - 1
     - 1
     - 0
     - 1
     - 13
     - 1
   * - 1
     - 1
     - 1
     - 0
     - 14
     - 1
   * - 1
     - 1
     - 1
     - 1
     - 15
     - 1

使用方法
--------

在应用的 ``CMakeLists.txt`` 中启用组件：

.. code-block:: cmake

   set(CONFIG_HPM_PLB_CS_READY_WAIT 1)

在应用代码中配置PLB和TRGMUX：

.. code-block:: c

   #include "hpm_cs_ready_wait.h"

   plb_cs_ready_wait_config_t cfg = {
       .plb = HPM_PLB,
       .trgm = HPM_TRGM0,
       .plb_chn = plb_chn0,
       .cs_input_trgmux = HPM_TRGM0_INPUT_SRC_TRGM0_P10,
       .ready_input_trgmux = HPM_TRGM0_INPUT_SRC_TRGM0_P08,
       .wait_output_trgmux = HPM_TRGM0_OUTPUT_SRC_TRGM0_P12,
       .initial_wait = true,
   };

   plb_cs_ready_wait_init(&cfg);

``cs_input_trgmux`` 和 ``ready_input_trgmux`` 必须连接到实际的CS和READY输入信号，
``wait_output_trgmux`` 连接到WAIT目标引脚。示例中的P08、P10和P12只是TRGMUX选择示例，
实际引脚复用必须根据HPM6P00 EVK和外部器件的原理图配置。输入引脚需要配置为TRGM输入，
输出引脚需要配置为TRGM输出，并根据需要调用 ``trgm_enable_io_output``。

时序和使用注意事项
------------------

* PLB时钟必须已经开启；应用应确保 ``clock_plb0`` 的频率满足外部总线的WAIT时序要求。
* WAIT的边沿响应延迟约为一个PLB时钟周期，另加TRGMUX和IO路径延迟。
* ``initial_wait`` 只决定初始化时的状态，不会读取CS当前电平。上电时CS为空闲高电平时设置为 ``true``。
* 该组件占用指定PLB通道的Type-B单元及其4个TRGM输入，使用同一通道的其他PLB逻辑会覆盖本配置。
