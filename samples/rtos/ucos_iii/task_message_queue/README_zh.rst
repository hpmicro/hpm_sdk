.. _uc_os_iii_task_message_queue:

uC/OS-III 任务内嵌消息队列
====================================

概述
------

该工程演示了uC/OS-III的任务内嵌消息队列功能。

硬件设置
------------

无特殊设置

运行现象
------------

当工程正确运行后，串口终端会输出如下信息：

.. code-block:: console

   que remain 0.
   task queue sender send que.
   task queue receiver get que.
   que: msg 0.
   que remain 0.
   task queue sender send que.
   task queue receiver get que.
   que: msg 1.
   que remain 0.
   task queue sender send que.
   task queue receiver get que.
   que: msg 2.
   que remain 0.
   task queue sender send que.
   task queue receiver get que.
   que: msg 3.

