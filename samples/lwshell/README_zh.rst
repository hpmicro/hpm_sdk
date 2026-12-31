.. _lwshell:

LwSHELL
====================================================

概述
--------

本例程演示 `LwSHELL <https://github.com/MaJerle/lwshell>`__ 命令行 shell。该库以
``middleware/lwshell`` 组件的形式引入 SDK，并通过控制台串口驱动。

本例程注册了三条命令：

============  ==================================================
命令          说明
============  ==================================================
``hello``     打印解析后的参数列表
``echo``      原样回显参数
``led``       控制板载 LED（``toggle``）
============  ==================================================

LwSHELL 还提供了内置的 ``listcmd`` 命令，可以列出所有已注册的命令及其说明。任意命令
单独带 ``-h`` 参数时不会执行命令，而是打印该命令的说明。

``board_init()`` 已经初始化好控制台串口，主循环只需轮询 ``console_try_receive_byte()``，
把每个字节喂给 ``lwshell_input()``。LwSHELL 自身没有提示符（prompt）的概念，输入的每个
字符都由它自己回显。

板级配置
-------------

无需特殊设置。连接板载调试串口（Linux 下为 ``/dev/ttyUSB1``），配置为 115200 波特率、
8N1、无流控。

运行例程
-------------------

- 例程运行成功后，串口终端输出如下信息：

.. code-block:: console

   type "listcmd" for commands, "led toggle" to blink

- 输入 ``listcmd`` 并回车，列出所有已注册的命令：

.. code-block:: console

   listcmd
   List of registered commands
   hello                 print argument list: hello <arg1> [arg2 ...]
   echo                  echo arguments back: echo <arg1> [arg2 ...]
   led                   control the on-board LED: led toggle

- 带引号的参数会被当作一个整体：

.. code-block:: console

   hello a "two words" b
   hello, argc=4
     argv[0] = hello
     argv[1] = a
     argv[2] = two words
     argv[3] = b

- 可以用退格键修正输错的命令：

.. code-block:: console

   led togglex<BS><BS>e
   led: toggle

- ``-h`` 会打印命令说明：

.. code-block:: console

   led -h
   control the on-board LED: led toggle

- 输入不存在的命令会给出提示：

.. code-block:: console

   nosuchcmd
   Unknown command, use listcmd to list available commands
