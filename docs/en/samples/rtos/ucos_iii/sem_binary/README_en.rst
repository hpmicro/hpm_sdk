.. _uc_os_iii_sem_binary:

uC/OS-III Sem Binary
========================================

Overview
--------

The example shows how to use uC/OS-III's sem as mutex.

Board Setting
-------------

No special settings are required

Running the example
-------------------

There are two tasks. An OS_SEM is created to protect resource shared by the two tasks. Using mutex instead of the OS_SEM has the same phenomenon.
shared data 1 should print "task 1 data", shared data 2 should print "task 2 data"
When the example runs successfully, following message is displayed in the terminal:

.. code-block:: console

   shared data 1 use share_data, prio : 4
   shared data 1 : task 1 data
   shared data 2 use share_data, prio : 4
   shared data 2 : task 2 data
   shared data 1 use share_data, prio : 4
   shared data 1 : task 1 data
   shared data 2 use share_data, prio : 4
   shared data 2 : task 2 data
   shared data 1 use share_data, prio : 4
   shared data 1 : task 1 data
   shared data 2 use share_data, prio : 4
   shared data 2 : task 2 data
   shared data 1 use share_data, prio : 4
   shared data 1 : task 1 data
   shared data 2 use share_data, prio : 4

