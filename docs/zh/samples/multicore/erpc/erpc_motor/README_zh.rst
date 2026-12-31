.. _opener_erpc_motor:

OpENer Erpc Motor
==================================

1. 概述
---------

OpENer Erpc Motor双核例程用于演示使用OpENer通过Ethernet/IP(EIP)协议实现远程控制电机转速的功能。其中core0运行FreeRTOS+Lwip+OpENer，core1用于控制电机转动，core0和core1之间通过erpc协议进行通信。

Erpc的使用参考 `middleware/samples/multicore/erpc/erpc_matrix_multiply_rpmsg_bm/README_zh.md`

2. 准备
---------

2.1 硬件
~~~~~~~~~~

  - 带Ethernet的开发板，请参考具体开发板  :ref:`引脚描述 <board_resource>`  查看Ethernet硬件

    - **ENET 接口（RMII/RGMII）和 PHY 芯片由 board 配置自动选择，无需修改 CMakeLists.txt。**

  - 带网口的PC

      - TwinCAT3软件对PC网卡有适配问题, `部分支持的Intel网卡 <https://infosys.beckhoff.com/english.php?content=../content/1033/tc3_overview/9309844363.html&id=1489698440745036069>`_

  - 本例程电机使用的是雷赛智能的 **BLM57050-1000**  无刷电机，电机具体参数请参考`雷赛智能官网 <https://leisai.com/>`_。

  - 板子设置参考开发板文档 :ref:`Motor Pin <board_resource>` 相关内容

  - 完成上述过程后，给驱动板上电观察电流无异常后，给核心板上电，再次确认电流无异常后，就可以烧录程序，观察运行现象。

  - 对于无板载SDRAM的开发板，需要注意build type为flash_sdram_xip时，需要先插入SDRAM卡

2.2 软件
~~~~~~~~~~

  - TwinCAT3.1(Build 4024.56)

3. TwinCAT工程设置
----------------------

3.1 创建工程
~~~~~~~~~~~~~~~~

  1. 打开TwinCAT软件，选择 **File->New->Project**

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/Twincat_new_project_1.png
       :alt:

  2. 选择 **TwinCAT Project** , 命名后点击 **OK**

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/Twincat_new_project_2.png
       :alt:

3.2 软件配置
~~~~~~~~~~~~~~~~

  1. 更新网卡驱动(第一次使用时需要)

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/Twincat_ethernet_driver.png
       :alt:

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/Twincat_ethernet_driver_2.png
       :alt:

  2. 时钟设置

    软件运行时可能遇到如下报错： 需要以管理员权限运行C：\TwinCAT\3.1\System\win8settick.bat
      - - -

      *Init4\RTime：Start Interrupt：Ticker started >> AdsWarning4115 （0x1013,RTIME：system clock setup failed）*
      - - -

      .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/Twincat_set_tick.png
         :alt:

3.3 添加EIP Scaner
~~~~~~~~~~~~~~~~~~~~

  1. 点击Device, 右键添加新项

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/add_new_interface.png
       :alt:

  2. 选择EIP Scaner

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/seclet_new_interface.png
       :alt:

  3. 选择前边更新驱动后的网卡

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/seclet_local_interface.png
       :alt:

  4. 配置ip地址

     注意此处的ip地址需要与开发板的ip地址在同一网段，且不能和PC本身的网卡地址一样。即pc,开发板和twincat软件中的三个ip地址需要都不一样。

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/set_ip_address.png
       :alt:

  5. 重新进入配置模式，使上一步的ip配置生效

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/reenter_config_mode.png
       :alt:

3.4. 添加EDS文件
~~~~~~~~~~~~~~~~~~~~

  右键EIP Scaner，选择import EDS file，选择opener/opener_blinky_app.eds

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/import_eds_file.png
       :alt:

3.5. 扫描设备
~~~~~~~~~~~~~~~~~

  1. 右键EIP Scaner, 然后扫描

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/scan.png
       :alt:

  2. 添加设备

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/found_new_device.png
       :alt:

3.6 添加IO链接
~~~~~~~~~~~~~~~~~~

  .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/add_io_connection.png
     :alt:

  如果此时列表中没有找到Exclusive Owner，那么可以手动指定一下eds文件。

  .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/load_from_eds.png
     :alt:

3.7 IO操作
~~~~~~~~~~~~

  1. 输入IO, 按动评估板上的按键KEYA, Input/Key State数值发生变化

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/keystate.png
       :alt:

  2. 输出IO,右键Led State, 选择Online, 点击Write写入数值。 写入1开发板LED亮起，写入0开发板LED熄灭。

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/ledstate.png
       :alt:

  3. 输出IO,右键Motor Target Speed, 选择Online, 点击Write写入数值。电机按照输入的数值进行转动。注意电机转速的上限为35。

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/set_motor_speed.png
       :alt:

  4. 输入IO,观察Inputs/Motor Current Speed, 显示为实时的电机转速。

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/current_motor_speed.png
       :alt:

  5. 输入IO,右键Break，选择Online, 电机Write写入数值。输入1电机停止转动，输入0电机恢复停止之前的转动状态。

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/break.png
       :alt:

6. 运行现象
---------------

当工程正确运行后, 串口终端会输出如下信息, 输入输出IO状态与TwinCAT工程配置相对应：

.. code-block:: console

   This is an Ethernet/IP demo.
   LwIP Version: 2.1.2
   IPv4 Address: 192.168.100.10

   Primary core started

   Copying secondary core image to destination memory: 0x80003178
   Starting secondary core...

   Secondary core started...
   [lwip_enet] [I: hpm_lwip_enet_phy_adjust_link:1739]: en0(RTL8211F@2): link up speed=1000M duplex=full

   target speed change to 0.000000

   target speed change to 5.000000

