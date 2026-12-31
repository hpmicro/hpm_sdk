.. _lwshell:

LwSHELL
====================================================

Overview
--------

This example demonstrates the `LwSHELL <https://github.com/MaJerle/lwshell>`__ command
line shell, imported into the SDK as the ``middleware/lwshell`` component and driven
over the console UART.

Three commands are registered by this example:

============  ==================================================
Command       Description
============  ==================================================
``hello``     print the parsed argument list
``echo``      echo the arguments back
``led``       control the on-board LED (``toggle``)
============  ==================================================

LwSHELL also provides the built-in ``listcmd`` command, which lists every registered
command with its description. Any command accepts ``-h`` as its only argument, which
prints that command's description instead of running it.

``board_init()`` brings up the console UART, so the main loop only polls
``console_try_receive_byte()`` and feeds each byte to ``lwshell_input()``. LwSHELL has
no notion of a prompt, and it echoes every character you type itself.

Board Setting
-------------

No special settings. Connect the on-board debug UART (``/dev/ttyUSB1`` on Linux) at
115200 baud, 8N1, no flow control.

Running the example
-------------------

- After the project runs successfully, the serial terminal will output the following
  information:

.. code-block:: console

   type "listcmd" for commands, "led toggle" to blink

- Type ``listcmd`` and press Enter to list the registered commands:

.. code-block:: console

   listcmd
   List of registered commands
   hello                 print argument list: hello <arg1> [arg2 ...]
   echo                  echo arguments back: echo <arg1> [arg2 ...]
   led                   control the on-board LED: led toggle

- Quoted arguments are kept together as one token:

.. code-block:: console

   hello a "two words" b
   hello, argc=4
     argv[0] = hello
     argv[1] = a
     argv[2] = two words
     argv[3] = b

- Backspace can be used to correct a mistyped command:

.. code-block:: console

   led togglex<BS><BS>e
   led: toggle

- ``-h`` prints the command description:

.. code-block:: console

   led -h
   control the on-board LED: led toggle

- An unknown command is reported:

.. code-block:: console

   nosuchcmd
   Unknown command, use listcmd to list available commands
