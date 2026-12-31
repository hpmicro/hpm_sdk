.. _opener_erpc_motor:

OpENer Erpc Motor
==================================

1. Overview
-----------

The OpENer Erpc Motor dual core example is used to demonstrate the function of realizing remote motor speed control through the Ethernet/IP (EIP) protocol using OpENer. Core0 runs FreeRTOS, Lwip and OpENer, core1 runs motor controlling mothod, while erpc is used between two cores.

For how to use erpc, see `middleware/samples/multicore/erpc/erpc_matrix_multiply_rpmsg_bm/README_en.md`

2. Preparation
--------------

2.1 Hardware
~~~~~~~~~~~~

  - A development board with Ethernet. Refer to the {ref}pin description <board_resource> of the specific development board to view the Ethernet hardware.

    - **The ENET interface (RMII/RGMII) and PHY are selected by the board configuration; no CMakeLists.txt change is needed.**

  - A PC with a network port.

    - The TwinCAT3 software has adaptation issues with PC network cards. Some supported Intel network cards.

  - This program uses the **BLM57050-1000**  brushless motor of "Leisai Intelligence", please refer to the `Leisai Intelligence <https://leisai.com/>`_ website for the specific parameters of the motor.

  - Board settings refer to the development board documentation  :ref:`Motor Pin <board_resource>`  related content

  - For development boards without onboard SDRAM, note that when the build type is flash_sdram_xip, the SDRAM card must be inserted first.

2.2 Software
~~~~~~~~~~~~

  - TwinCAT3.1(Build 4024.56)

3. TwinCAT project settings
---------------------------

3.1 Create a project
~~~~~~~~~~~~~~~~~~~~

  1. Open the TwinCAT software and select File -> New -> Project.

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/Twincat_new_project_1.png
       :alt:

  2. Select TwinCAT Project, name it and click OK.

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/Twincat_new_project_2.png
       :alt:

3.2 Software configuration
~~~~~~~~~~~~~~~~~~~~~~~~~~

  1. Update the network card driver (required when using for the first time).

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/Twincat_ethernet_driver.png
       :alt:

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/Twincat_ethernet_driver_2.png
       :alt:

  2. Clock setting

    When the software is running, the following error may be encountered: It is necessary to run C:\TwinCAT\3.1\System\win8settick.bat with administrator privileges.
      - - -

      *Init4\RTime: Start Interrupt: Ticker started >> AdsWarning4115 (0x1013, RTIME: system clock setup failed)*
      - - -

      .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/Twincat_set_tick.png
         :alt:

3.3 Add EIP Scanner
~~~~~~~~~~~~~~~~~~~

  1. Click on Device, right-click to add a new item.

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/add_new_interface.png
       :alt:

  2. Select EIP Scanner.

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/seclet_new_interface.png
       :alt:

  3. Select the network card after the driver is updated.

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/seclet_local_interface.png
       :alt:

  4. Configure the IP address.

    Note that the IP address must be in the same network segment as the PC. The ip address of the PC, the development board and the one in the TwinCAT software must be different.

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/set_ip_address.png
       :alt:

  5. Re-enter the configuration mode to make the IP configuration in the previous step take effect.

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/reenter_config_mode.png
       :alt:

3.4. Add EDS file
~~~~~~~~~~~~~~~~~

  Right-click on EIP Scanner and select import EDS file. Select opener/opener_blinky_app.eds.

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/import_eds_file.png
       :alt:

3.5. Scan devices
~~~~~~~~~~~~~~~~~

  1. Right-click on EIP Scanner and then scan.

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/scan.png
       :alt:

  2. Add a device.

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/found_new_device.png
       :alt:

3.6 Add IO connection
~~~~~~~~~~~~~~~~~~~~~

  .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/add_io_connection.png
     :alt:

  If there is no `Exclusive Owner` is the combox, specify the eds file manually.

  .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/load_from_eds.png
     :alt:

3.7 IO operation
~~~~~~~~~~~~~~~~

  1. For input IO, press the button KEYA on the evaluation board, and the value of Input/Key State changes.

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/keystate.png
       :alt:

  2. For output IO, right-click on Led State, select Online, and click Write to write a value. When writing 1, the LED on the development board lights up. When writing 0, the LED on the development board turns off.

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/ledstate.png
       :alt:

  3. For output IO. Right-click "Motor Target Speed", select "Online", and click "Write" to enter a value. The motor rotates according to the input value. Note that the upper limit of the motor speed is 35.

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/set_motor_speed.png
       :alt:

  4. For input IO. Observe "Inputs/Motor Current Speed", which shows the real-time motor speed.

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/current_motor_speed.png
       :alt:

  5. For input IO, right-click Break, select Online, and write values by motor Write. When inputting 1, the motor stops rotating. When inputting 0, the motor resumes the rotating state before stopping.

    .. image:: ../../../../../../samples/multicore/erpc/erpc_motor/doc/break.png
       :alt:

6. Operation phenomenon
-----------------------

After the project runs correctly, the serial terminal will output the following information. The input and output IO states correspond to the TwinCAT project configuration:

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

