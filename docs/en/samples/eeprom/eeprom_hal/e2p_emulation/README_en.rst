.. _eeprom_hal_emulation:

EEPROM HAL EMULLATION Functional Test
======================================

Overview
--------

This sample demonstrates using the EEPROM HAL driver interface to access EEPROM storage.
By default it uses the **e2p_emulation** component (Flash-based EEPROM emulation) so that
no physical EEPROM hardware is required. The same HAL API can be used with a physical
EEPROM device by registering a different driver.

Board Setup
-----------

- No special hardware setup is required when using the emulation backend (NOR Flash is used).

Configuration
-------------

Emulation parameters are defined in `main.c`:

.. list-table::
   :widths: 32 60
   :header-rows: 1

   * - Macro / Variable
     - Description
   * - BOARD_APP_START_SECTOR
     - Start sector index of the emulation region
   * - BOARD_APP_SECTOR_CNT
     - Number of sectors reserved for emulation, must be even (default 32, gives 128 KB)
   * - BOARD_APP_EEPROM_SIZE
     - Requested emulated eeprom capacity in bytes (default 2048)
   * - ``block_size`` (in attribute config)
     - Logical block size in bytes, one of ``E2P_BLOCK_SIZE_1`` / ``8`` / ``16`` / ``32`` / ``64``. Set this in the attribute config; ``e2p_emulation_xpi_register_param()`` syncs it internally.

The emulation region is split into two equal half-areas (ping-pong) for power-loss protection. Each half is sized ``sector_cnt / 2 * sector_size``. If the firmware itself is XIP from the same flash, choose ``BOARD_APP_START_SECTOR`` so it does NOT overlap with the code's load region — see the comment next to the macro for the calculation.

Test Content
-------------

The sample runs three test suites:

1. **Basic I/O (Small Writes)**

   - Single-byte write and read at a fixed address (e.g. 0x42)
   - Small non-aligned write (7 bytes at address 5) and read-back verification

2. **Large Block, Multi-Page, Non-Aligned I/O**

   - Write 150 bytes from a non-aligned address (0xA)
   - Verifies cross-page and anti-wraparound behavior
   - Read-back and compare

3. **Single-Byte Write + Batch Read**

   - Sequentially write 8 bytes one byte at a time from address 0x00..0x07
   - Read all 8 bytes back in a single ``hpm_eeprom_read_block`` call
   - Verify each byte matches what was written (catches "block boundaries
     lost a byte" regressions when the configured ``block_size`` > 1)

All tests use the HAL API: `hpm_eeprom_write_block()` and `hpm_eeprom_read_block()`.

Usage Steps
-----------

1. Register emulation parameters with the device structure:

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
          .block_size       = E2P_BLOCK_SIZE_32,  /* logical block size, see enum e2p_block_size_t */
          .eeprom_size      = BOARD_APP_EEPROM_SIZE,
      };
      hpm_eeprom_device_t dev = {
          .host   = &emu_host,
          .flag   = EEPROM_FLAG_EMULATION_XPI,
          .config = &emu_config,
      };
      e2p_emulation_xpi_register_param(&dev);

2. Register the device with the HAL and open it:

   .. code-block:: c

      hpm_eeprom_register(&dev, "e2p_test");
      hpm_eeprom_device_t *device = hpm_eeprom_find("e2p_test");
      hpm_eeprom_init(device);

3. Use HAL read/write API:

   .. code-block:: c

      hpm_eeprom_write_block(device, addr, len, data);
      hpm_eeprom_read_block(device, addr, len, buf);

Running the Example
-------------------

After the project runs, the serial console shows init and test results. When using the
e2p_emulation component, init output looks like:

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

Then the test output:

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

