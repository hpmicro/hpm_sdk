.. _uc_os_iii_sem_sync:

uC/OS-III Sem Sync
====================================

Overview
--------

The example shows how to use uC/OS-III's sem to sync tasks。

Board Setting
-------------

No special settings are required

Running the example
-------------------

There are two tasks using OS_SEM to realize the synchronization.
The semaphore wait task blocks until the semaphore post task posts the OS_SEM.
When the example runs successfully, following message is displayed in the terminal:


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

