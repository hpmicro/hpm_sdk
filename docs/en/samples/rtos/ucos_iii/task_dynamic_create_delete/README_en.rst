.. _uc_os_iii_task_dynamic_create_delete:

uC/OS-III Task Dynamic Create Delete
========================================================================

Overview
--------

The example shows uC/OS-III task dynamic create and delete function.

Board Setting
-------------

No special settings are required

Running the example
-------------------

When the example runs successfully, the control task will delete worker_task when the nummer is 0.11, the control task will create worker_task when the number is 0.30, the worker_task's print number will start by 1, following message is displayed in the terminal:

.. code-block:: console

   worker_task loop for 1 times
   float_num: 0.0200
   float_num: 0.0300
   float_num: 0.0400
   float_num: 0.0500
   worker_task loop for 2 times
   float_num: 0.0600
   float_num: 0.0700
   float_num: 0.0800
   worker_task loop for 3 times
   float_num: 0.0900
   float_num: 0.1000
   float_num: 0.1100
   delete worker task
   float_num: 0.1200
   float_num: 0.1300
   float_num: 0.1400
   float_num: 0.1500
   float_num: 0.1600
   float_num: 0.1700
   float_num: 0.1800
   float_num: 0.1900
   float_num: 0.2000
   float_num: 0.2100
   float_num: 0.2200
   float_num: 0.2300
   float_num: 0.2400
   float_num: 0.2500
   float_num: 0.2600
   float_num: 0.2700
   float_num: 0.2800
   float_num: 0.2900
   float_num: 0.3000
   create worker task
   worker_task loop for 1 times
   float_num: 0.0100
   float_num: 0.0200
   float_num: 0.0300
   worker_task loop for 2 times
   float_num: 0.0400
   float_num: 0.0500
   float_num: 0.0600
   worker_task loop for 3 times
   float_num: 0.0700
   float_num: 0.0800
   float_num: 0.0900
   worker_task loop for 4 times
   float_num: 0.1000
   float_num: 0.1100
   delete worker task

