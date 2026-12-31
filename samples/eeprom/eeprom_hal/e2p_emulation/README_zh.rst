.. _eeprom_hal_emulation:

Eeprom hal emulation 功能测试
=============================

概述
----

本示例演示如何使用 EEPROM HAL 驱动接口访问 EEPROM 存储。默认使用 **e2p_emulation** 组件（基于 Flash 的 EEPROM 模拟），因此无需外接物理 EEPROM 硬件。同一套 HAL API 也可通过注册其他驱动用于物理 EEPROM 设备。

板级设置
--------

- 使用模拟后端时无需额外硬件（使用板载 NOR Flash）。

配置说明
--------

模拟相关参数在 `main.c` 中定义：

.. list-table::
   :widths: 32 60
   :header-rows: 1

   * - 宏 / 变量
     - 说明
   * - BOARD_APP_START_SECTOR
     - 模拟区域起始扇区索引
   * - BOARD_APP_SECTOR_CNT
     - 模拟区域占用扇区数，必须为偶数（默认 32，即 128 KB）
   * - BOARD_APP_EEPROM_SIZE
     - 请求的模拟 eeprom 容量（字节，默认 2048）
   * - ``block_size`` （attribute 配置中）
     - 逻辑块大小（字节），取 ``E2P_BLOCK_SIZE_1`` / ``8`` / ``16`` / ``32`` / ``64`` 之一。在 attribute 配置中设置即可，``e2p_emulation_xpi_register_param()`` 内部会同步该值

模拟区域被平均分成两个半区（ping-pong），用于掉电保护。每个半区大小为 ``sector_cnt / 2 * sector_size``。如果固件本身是从同一片 Flash XIP 运行的，请务必让 ``BOARD_APP_START_SECTOR`` 不覆盖代码段，具体计算方法见 main.c 中该宏旁的注释。

测试内容
--------

示例运行三类测试：

1. **基本 I/O（小块写入）**

   - 在固定地址（如 0x42）单字节写入与读取
   - 非对齐小块写入（地址 5 处 7 字节）并读回校验

2. **大块、跨页、非对齐 I/O**

   - 从非对齐地址 0xA 写入 150 字节
   - 验证跨页与防回卷行为
   - 读回并比较数据

3. **单字节写入 + 批量回读**

   - 从地址 0x00..0x07 逐字节顺序写入 8 字节
   - 用一次 ``hpm_eeprom_read_block`` 把 8 字节全部读回
   - 逐字节比对是否与写入值一致（在配置的 ``block_size`` > 1 时，
     可捕获"块边界丢字节"的回归）

测试均通过 HAL API：`hpm_eeprom_write_block()` 与 `hpm_eeprom_read_block()` 完成。

使用步骤
--------

1. 将模拟参数注册到设备结构体：

   .. code-block:: c

      e2p_emu_xpi_host_config_t emu_host = { .base = BOARD_APP_XPI_NOR_XPI_BASE };
      e2p_emu_xpi_attribute_config_t emu_config = {
          .flash_base_addr  = BOARD_FLASH_BASE_ADDRESS,
          .version          = 0x4553,           /* 'E' 'S' */
          .opt_header       = BOARD_APP_XPI_NOR_CFG_OPT_HDR,
          .opt0             = BOARD_APP_XPI_NOR_CFG_OPT_OPT0,
          .opt1             = BOARD_APP_XPI_NOR_CFG_OPT_OPT1,
          .start_sector     = BOARD_APP_START_SECTOR,
          .sector_cnt       = BOARD_APP_SECTOR_CNT,
          .block_size       = E2P_BLOCK_SIZE_32,  /* 逻辑块大小，见枚举 e2p_block_size_t */
          .eeprom_size      = BOARD_APP_EEPROM_SIZE,
      };
      hpm_eeprom_device_t dev = {
          .host   = &emu_host,
          .flag   = EEPROM_FLAG_EMULATION_XPI,
          .config = &emu_config,
      };
      e2p_emulation_xpi_register_param(&dev);

2. 向 HAL 注册设备并打开：

   .. code-block:: c

      hpm_eeprom_register(&dev, "e2p_test");
      hpm_eeprom_device_t *device = hpm_eeprom_find("e2p_test");
      hpm_eeprom_init(device);

3. 使用 HAL 读写 API：

   .. code-block:: c

      hpm_eeprom_write_block(device, addr, len, data);
      hpm_eeprom_read_block(device, addr, len, buf);

运行示例
--------

工程运行后，串口会输出初始化与测试结果。使用 e2p_emulation 组件时，初始化输出类似：

.. code-block:: console

   EEPROM HAL sample test start.

   ------------ flash->eeprom init ok -----------
   start address: 0x80fc0000
   sector count: 16
   flash erase granularity: 4096
   version: 0x4553
   end address: 0x80fd0000
   data write addr = 0x80fc013c, info write addr = 0x80fcff84, remain flash size = 0xfe48
   valid count percent info count( 3 / 6 )
   ----------------------------------------------

随后为测试输出：

.. code-block:: console

   --- Running Test: Basic I/O (Small Writes) ---
   Testing single byte write at a known-good address (e.g., 0x42)...
   [PASS] Single Byte I/O: Data verified successfully.
   Testing a small, non-aligned write...
   [PASS] Small Non-aligned Write: Data verified successfully.
   --- [PASS] Basic I/O (Small Writes) ---

   --- Running Test: Large Block, Multi-Page, Non-Aligned I/O ---
   Writing a large block (150 bytes) from a non-aligned address (0xA)...
   [PASS] Large Block Verification: Data verified successfully.
   --- [PASS] Large Block, Multi-Page, Non-Aligned I/O ---

   --- Running Test: Single-Byte Write + Batch Read ---
   Writing 8 bytes one byte at a time to 0x00..0x07...
   Reading back all 8 bytes in one batch read...
   [PASS] Single-byte sequential write + batch read verified successfully.
   --- [PASS] Single-Byte Write + Batch Read ---

   Result: ALL TESTS PASSED!
   EEPROM HAL sample test done.
