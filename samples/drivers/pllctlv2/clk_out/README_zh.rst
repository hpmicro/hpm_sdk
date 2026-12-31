.. _pllctlv2_clk_out:

PLLCTLV2 时钟输出
=================

概述
----

本示例展示了如何配置 PLL 频率，并通过 REF 引脚输出时钟。

**时钟输出配置**

- 通过 **TEST_PLL_FREQ** 宏配置 PLL 频率。
- 通过 **TEST_PLL_DIV** 宏配置 REF 时钟分频系数。
- 使用示波器观察配置的输出时钟。

硬件设置
--------

- 配置的 PLL 时钟可以通过示波器在板级 clk_ref 引脚观察，请参考板卡说明中的引脚描述获取具体引脚信息。

运行现象
--------

当工程正确运行后，串口终端会输出如下信息。尖括号内容表示当前配置和运行结果。

.. code-block:: console

   PLLCTLV2 clock output example
   PLL<pll>CLK<output> / <divider>: <frequency_hz>Hz on <pin>
