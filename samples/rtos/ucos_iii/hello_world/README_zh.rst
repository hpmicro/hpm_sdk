.. _uc_os_iii_hello_world:

uC/OS-III Hello World
==========================================

概述
------

该工程演示了uC/OS-III的任务调度功能。

硬件设置
------------

无特殊设置

工程配置
-------------------

set(CONFIG_UCOS_III_TIMER_RESOURCE_GPTMR 1)配置使用gptmr作为系统的滴答源。

运行现象
------------

当工程正确运行后，LED会开始闪烁，串口终端会输出如下信息：

.. code-block:: console

   Toggle the led pin level.
   LED is on.
   LED is on.
   LED is on.
   LED is on.
   Toggle the led pin level.
   LED is off.
   LED is off.
   LED is off.
   LED is off.
   Toggle the led pin level.
   LED is on.
   LED is on.
   LED is on.
   LED is on.
