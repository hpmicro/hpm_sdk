.. _uc_os_iii_time_slice:

uC/OS-III 时间片调度
==============================

概述
------

该工程演示了uC/OS-III的时间片调度功能。

硬件设置
------------

无特殊设置

运行现象
------------

当工程正确运行后，print任务会打印运行次数和5个数字，led0任务会打印运行次数和"LED : 12345"。
这两个任务被赋予了同等的优先级。当没有时间片调度时，应当只有其中一个任务会运行。由于时间片调度的存在，同等优先级的任务可以被调度。
因为打印前进入了临界段，运行次数的消息会被完整地打印到终端中。其他消息有可能被随机的打断。

串口终端会输出如下信息：


.. code-block:: console

   led0_task run 0 times
   LED : 123print task run 0 times
   print : 645
   7890
   LED :prin 12345
   t : 67890
   LED : 12345 print : 678
   90
   LED : 1234print 5
   : 67890
   LED : p12345
   rint : 67890
   led0_task run 1 times
   Lprint task run 1 times
   printED : 12345  : 67890

   LED : 123print : 67845
   90
   LED : print 12345
   : 67890
   LEpD : 12345 rint : 67890

   LED : 123print : 45
   67890
   led0_task run 2 times
   LED print task run 2 times
   print : 6: 12345
   7890
   prinLED : 12345t : 67890

   LED : print : 678912345
   0
   LEprint :D : 12345  67890

