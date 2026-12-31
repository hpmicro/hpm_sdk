.. _plb_cs_ready_wait:

CS/READY 生成 WAIT
=========================

概述
----

演示了将PLB配置成状态机，根据CS和READY信号生成WAIT信号。CS空闲为高电平时WAIT保持高电平，传输过程中跟随READY握手变化。

该WAIT信号用于FEMC ASYNC SRAM wait模式，以满足FEMC对WAIT信号的时序要求。

更多的设计信息，请参见 :ref:`PLB CS/READY WAIT组件说明 <plb_cs_ready_wait_component>`

硬件设置
--------

- 输入信号和输出信号参见 :ref:`PLB CS/READY WAIT引脚 <board_resource>`

- 连接CS和READY信号，使用示波器或逻辑分析仪观察CS、READY和WAIT。

运行程序
--------

- 编译下载程序，运行程序后串口调试台打印如下信息：

.. code-block:: console

   PLB CS/READY WAIT demo.
   WAIT starts high, rises on CS/READY rising edges, and clears on CS/READY falling edges.


- 翻转CS和READY输入，使用示波器或逻辑分析仪观察WAIT输出。

- CS和READY都没有边沿时，WAIT保持当前状态。
