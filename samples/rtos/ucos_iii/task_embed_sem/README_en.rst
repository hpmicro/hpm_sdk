.. _uc_os_iii_task_embed_sem:

uC/OS-III Task Embed Sem
================================================

Overview
--------

The example shows how to use uC/OS-III's task embed sem。

Board Setting
-------------

No special settings are required

Running the example
-------------------

There are two tasks using TASK_SEM to realize the synchronization.
The task sem wait task blocks until the task sem post task posts its task semaphore.
When the example runs successfully, following message is displayed in the terminal:


.. code-block:: console

   task sem wait: waiting for task semaphore.
   task sem post: posting task semaphore.
   task sem wait: task semaphore received.
   task sem wait: waiting for task semaphore.
   task sem post: posting task semaphore.
   task sem wait: task semaphore received.
   task sem wait: waiting for task semaphore.
   task sem post: posting task semaphore.
   task sem wait: task semaphore received.
   task sem wait: waiting for task semaphore.
   task sem post: posting task semaphore.
   task sem wait: task semaphore received.
   task sem wait: waiting for task semaphore.

