.. _uc_os_iii_time_slice:

uC/OS-III Time Slice
========================================

Overview
--------

The example shows uC/OS-III time slice scheduling feature.

Board Setting
-------------

No special settings are required

Running the example
-------------------

When the example runs successfully, the print task will print runtimes and five numbers, led0_task will print runtimes and "LED : 12345".
The dual task are created at same priority, and both of the task does not call sched functions to trigger task switch. So without time slice scheduling method, it will run only one of the tasks. Because of time slice scheduling feature, tasks at same priority will be scheduled.
"run x times" message will be print to console without task schedule because CPU_CRITICAL_ENTER() is called.
Other message maybe interrupted randomly.
following message is displayed in the terminal:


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

