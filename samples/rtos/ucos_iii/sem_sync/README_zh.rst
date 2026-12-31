.. _uc_os_iii_sem_sync:

uC/OS-III 信号量用作同步例程
======================================

概述
------

该工程演示了使用uC/OS-III信号量用作任务间同步。

硬件设置
------------

无特殊设置

运行现象
------------

例程构建了两个任务，使用OS_SEM信号量来实现同步的功能。
semaphore wait会阻塞，直到semaphore post释放信号量。
当工程正确运行后，串口终端会输出如下信息：

.. code-block:: console

   semaphore wait: waiting for semaphore.
   semaphore wait: semaphore received.
   semaphore wait: waiting for semaphore.
   semaphore post: posting semaphore.
   semaphore wait: semaphore received.
   semaphore wait: waiting for semaphore.
   semaphore post: posting semaphore.
   semaphore wait: semaphore received.
   semaphore wait: waiting for semaphore.
   semaphore post: posting semaphore.
   semaphore wait: semaphore received.
   semaphore wait: waiting for semaphore.
   semaphore post: posting semaphore.
   semaphore wait: semaphore received.
   semaphore wait: waiting for semaphore.
   semaphore post: posting semaphore.
   semaphore wait: semaphore received.
   semaphore wait: waiting for semaphore.

