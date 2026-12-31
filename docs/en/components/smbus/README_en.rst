.. _smbus:

SMBus
=======

Overview
-----------

- The SMBus (System Management Bus) component extends the I2C bus protocol, providing system management bus specification-compliant communication interfaces. Key features include:

  - Protocol Compatibility

    - Supports standard protocol formats defined in SMBus 2.0 specification
    - Automatic generation/verification of packet CRC (PEC)
    - SMBus APIs use 7-bit slave addresses

  - Transfer Mode Support

    - Single/dual-byte read/write operations in master/slave modes
    - Command-code based byte/word/block transfers (Block Write/Read) in master mode
    - Supports Normal mode (100kHz), Fast mode (400kHz) and Fast-mode Plus (1MHz)

  - Data Integrity Assurance

    - Software CRC-8 calculation and verification of PEC
    - End-to-end data protection mechanism
    - CRC verification for multi-byte transfers

Key API Functions
---------------------

- Basic Transfer Interfaces

  - ``hpm_smbus_master_write_byte``: Master single-byte write (no command code)
  - ``hpm_smbus_master_read_byte``: Master single-byte read (no command code)
  - ``hpm_smbus_master_write``: Master multi-byte write (no command code)
  - ``hpm_smbus_master_read``: Master multi-byte read (no command code)
  - ``hpm_smbus_slave_write``: Slave multi-byte write (no command code)
  - ``hpm_smbus_slave_read``: Slave multi-byte read (no command code)

- Quick Command Interfaces

  - ``hpm_smbus_master_quick_command``: Master Quick Command (address + R/W# only, no data, no PEC)
  - ``hpm_smbus_slave_quick_command``: Slave Quick Command (wait for address hit, return R/W# direction)

- Enhanced Transfer Interfaces

  - ``hpm_smbus_master_write_byte_in_command``: Master byte write with command code
  - ``hpm_smbus_master_read_byte_in_command``: Master byte read with command code
  - ``hpm_smbus_master_write_word_in_command``: Master word write with command code
  - ``hpm_smbus_master_read_word_in_command``: Master word read with command code
  - ``hpm_smbus_master_write_block_in_command``: Master block write with command code
  - ``hpm_smbus_master_read_block_in_command``: Master block read with command code

- Process Call Interfaces

  - ``hpm_smbus_master_process_call``: Master Process Call (write command + data then read result in one transaction)
  - ``hpm_smbus_slave_process_call``: Slave Process Call (receive command + data then return result)

- Low-level Protocol Support

  - ``hpm_smbus_pec_crc8``: PEC checksum generation algorithm (CRC-8)

- Bus Management & Fault Recovery

  - ``hpm_smbus_master_scl_timeout_reset``: SCL low timeout detection and bus reset (requires ``HPM_IP_FEATURE_I2C_SUPPORT_RESET``)

- ARP Master (Address Resolution Protocol)

  - ``hpm_smbus_arp_master_init``: Initialize ARP master context and address pool
  - ``hpm_smbus_arp_master_prepare_to_arp``: Broadcast Prepare to ARP command
  - ``hpm_smbus_arp_master_get_udid``: Get UDID (General) — arbitrate one device's UDID
  - ``hpm_smbus_arp_master_assign_address``: Assign a new address to a device by UDID
  - ``hpm_smbus_arp_master_enumerate``: Full bus enumeration in one call
  - ``hpm_smbus_arp_master_is_addr_used``: Check if an address is already in the pool
  - ``hpm_smbus_arp_master_alloc_address``: Allocate a free address from the pool

API Usage Flow
----------------

I2C Initialization
^^^^^^^^^^^^^^^^^^^^^^^^^^^

Master Mode
""""""""""""""

- Call ``i2c_init_master`` API to initialize I2C in master mode. Defined in ``hpm_i2c_drv`` driver.

    - ``i2c_init_master`` API prototype:

        .. code-block:: c

            hpm_stat_t i2c_init_master(I2C_Type *ptr, uint32_t src_clk_in_hz, i2c_config_t *config);

        - Parameters:

            .. list-table::
                :header-rows: 1

                * - Parameter
                  - Type
                  - Description
                * - ptr
                  - I2C_Type*
                  - Pointer to I2C controller base address
                * - src_clk_in_hz
                  - uint32_t
                  - I2C clock source frequency
                * - config
                  - i2c_config_t*
                  - Pointer to I2C configuration struct

        - Return values:
            - ``status_success``: Success
            - ``status_invalid_argument``: Invalid parameters

- **Example**: Initialize I2C0 as master with 100kHz speed and 7-bit addressing:

    .. code-block:: c

        #define TEST_SMBUS                HPM_I2C0
        #define TEST_SMBUS_CLOCK_NAME     clock_i2c0

        i2c_config_t config;    /* Define I2C config struct */
        board_init_i2c_clock(TEST_SMBUS);
        init_i2c_pins(TEST_SMBUS);

        config.i2c_mode = i2c_mode_normal;
        config.is_10bit_addressing = false;
        uint32_t freq = clock_get_frequency(TEST_SMBUS_CLOCK_NAME);
        hpm_stat_t stat = i2c_init_master(TEST_SMBUS, freq, &config);
        if (stat != status_success) {
            return stat;
        }

Slave Mode
""""""""""""""

- Call ``i2c_init_slave`` API to initialize I2C in slave mode. Defined in ``hpm_i2c_drv`` driver.

    - ``i2c_init_slave`` API prototype:

        .. code-block:: c

            hpm_stat_t i2c_init_slave(I2C_Type *ptr, uint32_t src_clk_in_hz, i2c_config_t *config, uint16_t slave_address);

        - Parameters:

           .. list-table::
                :header-rows: 1

                * - Parameter
                  - Type
                  - Description
                * - ptr
                  - I2C_Type*
                  - Pointer to I2C controller base address
                * - src_clk_in_hz
                  - uint32_t
                  - I2C clock source frequency
                * - config
                  - i2c_config_t*
                  - Pointer to I2C configuration struct
                * - slave_address
                  - uint16_t
                  - I2C slave device address

        - Return values:
            - ``status_success``: Success
            - ``status_invalid_argument``: Invalid parameters

- **Example**: Initialize I2C0 as slave with 100kHz speed, 7-bit addressing, and slave address 0x16:

    .. code-block:: c

        #define TEST_SMBUS                HPM_I2C0
        #define TEST_SMBUS_CLOCK_NAME     clock_i2c0

        i2c_config_t config;    /* Define I2C config struct */
        board_init_i2c_clock(TEST_SMBUS);
        init_i2c_pins(TEST_SMBUS);
        config.i2c_mode = i2c_mode_normal;
        config.is_10bit_addressing = false;
        uint32_t freq = clock_get_frequency(TEST_SMBUS_CLOCK_NAME);
        hpm_stat_t stat = i2c_init_slave(TEST_SMBUS, freq, &config, 0x16);
        if (stat != status_success) {
            return stat;
        }

Basic Transfer Interfaces
"""""""""""""""""""""""""

- Supports single-byte read/write operations in master mode (no command code)

  - Master Mode

    - Master Single-byte Write

      - Call ``hpm_smbus_master_write_byte`` API for single-byte write in master mode.

        - ``hpm_smbus_master_write_byte`` API prototype:

            .. code-block:: c

                hpm_stat_t hpm_smbus_master_write_byte(I2C_Type *ptr, uint8_t slave_address, uint8_t data);

            - Parameters:

                .. list-table::
                    :header-rows: 1

                    * - Parameter
                      - Type
                      - Description
                    * - ptr
                      - I2C_Type*
                      - Pointer to I2C controller base address
                    * - slave_address
                      - uint8_t
                      - Slave device address
                    * - data
                      - uint8_t
                      - Data to write

            - Return values:

              - ``status_success``: Operation successful
              - ``status_invalid_argument``: Invalid parameters
              - ``status_timeout``: Operation timeout
              - ``status_fail``: General failure

        - **Example**: Write 0x55 to slave device 0x16 in master mode:

            .. code-block:: c

                /* Initialize I2C (omitted)... */
                hpm_stat_t stat;
                stat = hpm_smbus_master_write_byte(TEST_SMBUS, 0x16, 0x55);
                if (stat != status_success) {
                    printf("hpm_smbus_master_write_byte failed.\n");
                }

    - Master Single-byte Read

      - Call ``hpm_smbus_master_read_byte`` API for single-byte read in master mode.

        - ``hpm_smbus_master_read_byte`` API prototype:

            .. code-block:: c

                hpm_stat_t hpm_smbus_master_read_byte(I2C_Type *ptr, uint8_t slave_address, uint8_t *data);

            - Parameters:

                .. list-table::
                    :header-rows: 1

                    * - Parameter
                      - Type
                      - Description
                    * - ptr
                      - I2C_Type*
                      - Pointer to I2C controller base address
                    * - slave_address
                      - uint8_t
                      - Slave device address
                    * - data
                      - uint8_t*
                      - Pointer to store read data

            - Return values:

              - ``status_success``: Operation successful
              - ``status_invalid_argument``: Invalid parameters

        - **Example**: Read data from slave device 0x16 in master mode:

            .. code-block:: c

                hpm_stat_t stat;
                uint8_t data;
                /* Initialize I2C (omitted)... */
                stat = hpm_smbus_master_read_byte(TEST_SMBUS, 0x16, &data);
                if (stat != status_success) {
                    printf("hpm_smbus_master_read_byte failed.\n");
                }

- Supports multi-byte read/write operations in both master/slave modes (no command code)

  - Master Mode

    - Master Multi-byte Write

      - Call ``hpm_smbus_master_write`` API for multi-byte write in master mode.

        - ``hpm_smbus_master_write`` API prototype:

            .. code-block:: c

                hpm_stat_t hpm_smbus_master_write(I2C_Type *ptr, uint8_t slave_address, uint8_t *data, uint32_t size);

            - Parameters:

               .. list-table::
                    :header-rows: 1

                    * - Parameter
                      - Type
                      - Description
                    * - ptr
                      - I2C_Type*
                      - Pointer to I2C controller base address
                    * - slave_address
                      - uint8_t
                      - Slave device address
                    * - data
                      - uint8_t*
                      - Data buffer to write
                    * - size
                      - uint32_t
                      - Data length in bytes

            - Return values:

              - ``status_success``: Operation successful
              - ``status_invalid_argument``: Invalid parameters
              - ``status_timeout``: Operation timeout
              - ``status_fail``: General failure

        - **Example**: Write 3 bytes to slave device 0x16:

            .. code-block:: c

                hpm_stat_t stat;
                uint8_t data[3] = {0x11, 0x22, 0x33};
                /* Initialize I2C (omitted)... */
                stat = hpm_smbus_master_write(TEST_SMBUS, 0x16, data, 3);
                if (stat != status_success) {
                    printf("hpm_smbus_master_write failed.\n");
                }

    - Master Multi-byte Read

      - Call ``hpm_smbus_master_read`` API for multi-byte read in master mode.

        - ``hpm_smbus_master_read`` API prototype:

            .. code-block:: c

                hpm_stat_t hpm_smbus_master_read(I2C_Type *ptr, uint8_t slave_address, uint8_t *data, uint32_t size);

            - Parameters:

              .. list-table::
                    :header-rows: 1

                    * - Parameter
                      - Type
                      - Description
                    * - ptr
                      - I2C_Type*
                      - Pointer to I2C controller base address
                    * - slave_address
                      - uint8_t
                      - Slave device address
                    * - data
                      - uint8_t*
                      - Buffer to store read data
                    * - size
                      - uint32_t
                      - Data length in bytes

            - Return values:

              - ``status_success``: Operation successful
              - ``status_invalid_argument``: Invalid parameters
              - ``status_timeout``: Operation timeout
              - ``status_fail``: General failure

        - **Example**: Read 3 bytes from slave device 0x16:

            .. code-block:: c

                hpm_stat_t stat;
                uint8_t data[3];
                /* Initialize I2C (omitted)... */
                stat = hpm_smbus_master_read(TEST_SMBUS, 0x16, data, 3);
                if (stat != status_success) {
                    printf("hpm_smbus_master_read failed.\n");
                }

  - Slave Mode

    - Slave Multi-byte Write

      - Call ``hpm_smbus_slave_write`` API for slave mode multi-byte write

        - ``hpm_smbus_slave_write`` API prototype:

            .. code-block:: c

                hpm_stat_t hpm_smbus_slave_write(I2C_Type *ptr, uint8_t *data, uint32_t size);

            - Parameters:

              .. list-table::
                    :header-rows: 1

                    * - Parameter
                      - Type
                      - Description
                    * - ptr
                      - I2C_Type*
                      - Pointer to I2C controller base address
                    * - data
                      - uint8_t*
                      - Data to write
                    * - size
                      - uint32_t
                      - Data length in bytes

            - Return values:

              - ``status_success``: Success
              - ``status_invalid_argument``: Invalid parameters
              - ``status_timeout``: Timeout
              - ``status_fail``: General failure

        - **Example**: Slave mode write operation when master accesses slave address:

            .. code-block:: c

                hpm_stat_t stat;
                uint8_t data[3];
                /* Initialize I2C (omitted)... */
                /* Wait for address match */
                do {
                    stat = hpm_smbus_slave_write(TEST_SMBUS, data, sizeof(data));
                } while (stat == status_fail);

    - Slave Multi-byte Read

      - Call ``hpm_smbus_slave_read`` API for slave mode multi-byte read

        - ``hpm_smbus_slave_read`` API prototype:

            .. code-block:: c

                hpm_stat_t hpm_smbus_slave_read(I2C_Type *ptr, uint8_t *data, uint32_t size);

            - Parameters:

              .. list-table::
                    :header-rows: 1

                    * - Parameter
                      - Type
                      - Description
                    * - ptr
                      - I2C_Type*
                      - Pointer to I2C controller base address
                    * - data
                      - uint8_t*
                      - Buffer to store received data
                    * - size
                      - uint32_t
                      - Data length in bytes

            - Return values:

              - ``status_success``: Success
              - ``status_invalid_argument``: Invalid parameters
              - ``status_timeout``: Timeout
              - ``status_fail``: General failure

        - **Example**: Slave mode read operation when master accesses slave address:

            .. code-block:: c

                hpm_stat_t stat;
                uint8_t data[3];
                /* Initialize I2C (omitted)... */
                /* Wait for address match */
                do {
                    stat = hpm_smbus_slave_read(TEST_SMBUS, data, sizeof(data));
                } while (stat == status_fail);


Enhanced Transfer Interfaces
""""""""""""""""""""""""""""

- Supports command-code based transfers in master mode (byte/word/block operations)

  - Master Byte Write with Command Code

    - Call ``hpm_smbus_master_write_byte_in_command`` API for byte write with command code.

      - ``hpm_smbus_master_write_byte_in_command`` API prototype:

        .. code-block:: c

            hpm_stat_t hpm_smbus_master_write_byte_in_command(I2C_Type *ptr, uint8_t slave_address, uint8_t command, uint8_t data);

        - Parameters:

            .. list-table::
                :header-rows: 1

                * - Parameter
                  - Type
                  - Description
                * - ptr
                  - I2C_Type*
                  - Pointer to I2C controller base address
                * - slave_address
                  - uint8_t
                  - Slave device address
                * - command
                  - uint8_t
                  - Command code
                * - data
                  - uint8_t
                  - Data to write

        - Return values:

          - ``status_success``: Operation successful
          - ``status_invalid_argument``: Invalid parameters
          - ``status_timeout``: Operation timeout
          - ``status_fail``: General failure

      - **Example**: Write command 0x01 and data 0x55 to slave 0x16:

        .. code-block:: c

            hpm_stat_t stat;
            /* Initialize I2C (omitted)... */
            stat = hpm_smbus_master_write_byte_in_command(TEST_SMBUS, 0x16, 0x01, 0x55);
            if (stat != status_success) {
                printf("hpm_smbus_master_write_byte_in_command failed.\n");
            }

  - Master Byte Read with Command Code

    - Call ``hpm_smbus_master_read_byte_in_command`` API for byte read with command code.

      - ``hpm_smbus_master_read_byte_in_command`` API prototype:

        .. code-block:: c

            hpm_stat_t hpm_smbus_master_read_byte_in_command(I2C_Type *ptr, uint8_t slave_address, uint8_t command, uint8_t *data);

        - Parameters:

            .. list-table::
                :header-rows: 1

                * - Parameter
                  - Type
                  - Description
                * - ptr
                  - I2C_Type*
                  - Pointer to I2C controller base address
                * - slave_address
                  - uint8_t
                  - Slave device address
                * - command
                  - uint8_t
                  - Command code
                * - data
                  - uint8_t*
                  - Pointer to store read data

        - Return values:

          - ``status_success``: Operation successful
          - ``status_invalid_argument``: Invalid parameters
          - ``status_timeout``: Operation timeout
          - ``status_fail``: General failure

      - **Example**: Read data with command 0x01 from slave 0x16:

        .. code-block:: c

            hpm_stat_t stat;
            uint8_t data;
            /* Initialize I2C (omitted)... */
            stat = hpm_smbus_master_read_byte_in_command(TEST_SMBUS, 0x16, 0x01, &data);
            if (stat != status_success) {
                printf("hpm_smbus_master_read_byte_in_command failed.\n");
            }

  - Master Word Write with Command Code

    - Call ``hpm_smbus_master_write_word_in_command`` API for word write with command code.

      - ``hpm_smbus_master_write_word_in_command`` API prototype:

        .. code-block:: c

            hpm_stat_t hpm_smbus_master_write_word_in_command(I2C_Type *ptr, uint8_t slave_address, uint8_t command, uint16_t data);

        - Parameters:

            .. list-table::
                :header-rows: 1

                * - Parameter
                  - Type
                  - Description
                * - ptr
                  - I2C_Type*
                  - Pointer to I2C controller base address
                * - slave_address
                  - uint8_t
                  - Slave device address
                * - command
                  - uint8_t
                  - Command code
                * - data
                  - uint16_t
                  - Data to write

        - Return values:

          - ``status_success``: Operation successful
          - ``status_invalid_argument``: Invalid parameters
          - ``status_timeout``: Operation timeout
          - ``status_fail``: General failure

      - **Example**: Write command 0x01 and data 0x5555 to slave 0x16:

        .. code-block:: c

            hpm_stat_t stat;
            /* Initialize I2C (omitted)... */
            stat = hpm_smbus_master_write_word_in_command(TEST_SMBUS, 0x16, 0x01, 0x5555);
            if (stat != status_success) {
                printf("hpm_smbus_master_write_word_in_command failed.\n");
            }

  - Master Word Read with Command Code

    - Call ``hpm_smbus_master_read_word_in_command`` API for word read with command code.

      - ``hpm_smbus_master_read_word_in_command`` API prototype:

        .. code-block:: c

            hpm_stat_t hpm_smbus_master_read_word_in_command(I2C_Type *ptr, uint8_t slave_address, uint8_t command, uint16_t *data);

        - Parameters:

            .. list-table::
                :header-rows: 1

                * - Parameter
                  - Type
                  - Description
                * - ptr
                  - I2C_Type*
                  - Pointer to I2C controller base address
                * - slave_address
                  - uint8_t
                  - Slave device address
                * - command
                  - uint8_t
                  - Command code
                * - data
                  - uint16_t*
                  - Pointer to store read data

        - Return values:

          - ``status_success``: Operation successful
          - ``status_invalid_argument``: Invalid parameters
          - ``status_timeout``: Operation timeout
          - ``status_fail``: General failure

      - **Example**: Read word data with command 0x01 from slave 0x16:

        .. code-block:: c

            hpm_stat_t stat;
            uint16_t data;
            /* Initialize I2C (omitted)... */
            stat = hpm_smbus_master_read_word_in_command(TEST_SMBUS, 0x16, 0x01, &data);
            if (stat != status_success) {
                printf("hpm_smbus_master_read_word_in_command failed.\n");
            }

  - Master Block Write with Command Code

    - Call ``hpm_smbus_master_write_block_in_command`` API for block write with command code.

      - ``hpm_smbus_master_write_block_in_command`` API prototype:

        .. code-block:: c

            hpm_stat_t hpm_smbus_master_write_block_in_command(I2C_Type *ptr, uint8_t slave_address, uint8_t command, uint8_t *data, uint32_t size);

        - Parameters:

            .. list-table::
                :header-rows: 1

                * - Parameter
                  - Type
                  - Description
                * - ptr
                  - I2C_Type*
                  - Pointer to I2C controller base address
                * - slave_address
                  - uint8_t
                  - Slave device address
                * - command
                  - uint8_t
                  - Command code
                * - data
                  - uint8_t*
                  - Data buffer to write
                * - size
                  - uint32_t
                  - Data length in bytes

        - Return values:

          - ``status_success``: Operation successful
          - ``status_invalid_argument``: Invalid parameters
          - ``status_timeout``: Operation timeout
          - ``status_fail``: General failure

      - **Example**: Write command 0x01 and 3 bytes to slave 0x16:

        .. code-block:: c

            hpm_stat_t stat;
            uint8_t data[3] = {0x11, 0x22, 0x33};
            /* Initialize I2C (omitted)... */
            stat = hpm_smbus_master_write_block_in_command(TEST_SMBUS, 0x16, 0x01, data, 3);
            if (stat != status_success) {
                printf("hpm_smbus_master_write_block_in_command failed.\n");
            }

  - Master Block Read with Command Code

    - Call ``hpm_smbus_master_read_block_in_command`` API for block read with command code.
      The first byte returned by the slave indicates the actual data length, making it suitable
      for variable-length responses such as MFR_ID, MFR_MODEL, etc.

      - ``hpm_smbus_master_read_block_in_command`` API prototype:

        .. code-block:: c

            hpm_stat_t hpm_smbus_master_read_block_in_command(I2C_Type *ptr, uint8_t slave_address, uint8_t command, uint8_t *data, uint32_t size, uint32_t *actual_len);

        - Parameters:

            .. list-table::
                :header-rows: 1

                * - Parameter
                  - Type
                  - Description
                * - ptr
                  - I2C_Type*
                  - Pointer to I2C controller base address
                * - slave_address
                  - uint8_t
                  - Slave device address
                * - command
                  - uint8_t
                  - Command code
                * - data
                  - uint8_t*
                  - Buffer to store read data
                * - size
                  - uint32_t
                  - Capacity of the data buffer in bytes, must not exceed (I2C_SOC_TRANSFER_COUNT_MAX - 5)
                * - actual_len
                  - uint32_t*
                  - Output parameter to receive the actual number of bytes read from slave, can be NULL if not needed

        - Return values:

          - ``status_success``: Operation successful
          - ``status_invalid_argument``: Invalid parameters
          - ``status_timeout``: Operation timeout
          - ``status_fail``: General failure (PEC check error)

      - **Example**: Read data with command 0x01 from slave 0x16, actual length determined by slave:

        .. code-block:: c

            hpm_stat_t stat;
            uint8_t data[32];
            uint32_t actual_len = 0;
            /* Initialize I2C (omitted)... */
            stat = hpm_smbus_master_read_block_in_command(TEST_SMBUS, 0x16, 0x01, data, sizeof(data), &actual_len);
            if (stat != status_success) {
                printf("hpm_smbus_master_read_block_in_command failed.\n");
            } else {
                printf("read %lu bytes\n", (unsigned long)actual_len);
            }

Quick Command
^^^^^^^^^^^^^

- Quick Command is the simplest SMBus protocol — only the slave address and R/W# bit are transmitted with no data and no PEC. The R/W# bit itself conveys the command (e.g., device on/off, enter/exit standby).

  - Master Quick Command

    - Call ``hpm_smbus_master_quick_command`` API to send a Quick Command.

      - ``hpm_smbus_master_quick_command`` API prototype:

        .. code-block:: c

              hpm_stat_t hpm_smbus_master_quick_command(I2C_Type *ptr, uint8_t slave_address, bool read);

        - Parameters:

            .. list-table::
                    :header-rows: 1

                    * - Parameter
                      - Type
                      - Description
                    * - ptr
                      - I2C_Type*
                      - Pointer to I2C controller base address
                    * - slave_address
                      - uint8_t
                      - Slave device address
                    * - read
                      - bool
                      - true = read direction (R/W#=1), false = write direction (R/W#=0)

        - Return values:

          - ``status_success``: Slave ACKed the address
          - ``status_i2c_no_addr_hit``: No slave responded

      - **Example**: Send a write-direction Quick Command to slave 0x16 (e.g., wake-up from low-power mode):

        .. code-block:: c

              hpm_stat_t stat;
              /* Initialize I2C (omitted)... */
              stat = hpm_smbus_master_quick_command(TEST_SMBUS, 0x16, false);
              if (stat != status_success) {
                  printf("Quick Command failed.\n");
              }

  - Slave Quick Command

    - Call ``hpm_smbus_slave_quick_command`` API to wait for a Quick Command.

      - ``hpm_smbus_slave_quick_command`` API prototype:

        .. code-block:: c

              hpm_stat_t hpm_smbus_slave_quick_command(I2C_Type *ptr, bool *read);

        - Parameters:

            .. list-table::
                    :header-rows: 1

                    * - Parameter
                      - Type
                      - Description
                    * - ptr
                      - I2C_Type*
                      - Pointer to I2C controller base address (initialized in slave mode)
                    * - read
                      - bool*
                      - Output parameter to receive R/W# direction (true=Rd, false=Wr), can be NULL if not needed

        - Return values:

          - ``status_success``: Address hit, direction captured
          - ``status_timeout``: No address hit within reasonable time

      - **Example**: Wait for a Quick Command from the master and get the direction:

        .. code-block:: c

              hpm_stat_t stat;
              bool direction;
              /* Initialize I2C as slave (omitted)... */
              stat = hpm_smbus_slave_quick_command(TEST_SMBUS, &direction);
              if (stat == status_success) {
                  if (direction) {
                      /* Master sent read direction: turn on */
                  } else {
                      /* Master sent write direction: turn off / standby */
                  }
              }

Process Call
^^^^^^^^^^^^^

- Process Call is a bidirectional SMBus protocol where the master sends a command code + 2-byte data (Write Word), then immediately issues a Repeated START (no intervening STOP) and reads back 2-byte data (Read Word) from the slave — all in a single transaction. PEC is calculated and verified automatically.

  - Master Process Call

    - Call ``hpm_smbus_master_process_call`` API to execute a Process Call.

      - ``hpm_smbus_master_process_call`` API prototype:

        .. code-block:: c

              hpm_stat_t hpm_smbus_master_process_call(I2C_Type *ptr, uint8_t slave_address, uint8_t command, uint16_t tx_data, uint16_t *rx_data);

        - Parameters:

            .. list-table::
                    :header-rows: 1

                    * - Parameter
                      - Type
                      - Description
                    * - ptr
                      - I2C_Type*
                      - Pointer to I2C controller base address
                    * - slave_address
                      - uint8_t
                      - Slave device address
                    * - command
                      - uint8_t
                      - Command code
                    * - tx_data
                      - uint16_t
                      - 16-bit data to send to slave
                    * - rx_data
                      - uint16_t*
                      - Output parameter to store 16-bit result returned by slave

        - Return values:

          - ``status_success``: Process Call completed, PEC verified
          - ``status_fail``: PEC mismatch or communication error
          - ``status_timeout``: Operation timeout

      - **Example**: Send command 0x01 and input data 0x5555 to slave 0x16, read the result:

        .. code-block:: c

              hpm_stat_t stat;
              uint16_t result;
              /* Initialize I2C (omitted)... */
              stat = hpm_smbus_master_process_call(TEST_SMBUS, 0x16, 0x01, 0x5555, &result);
              if (stat != status_success) {
                  printf("Process Call failed.\n");
              } else {
                  printf("Result: 0x%04X\n", result);
              }

  - Slave Process Call

    - Call ``hpm_smbus_slave_process_call`` API to handle a Process Call initiated by the master.

      - ``hpm_smbus_slave_process_call`` API prototype:

        .. code-block:: c

              hpm_stat_t hpm_smbus_slave_process_call(I2C_Type *ptr, uint8_t *command, uint16_t *in_data, uint16_t out_data);

        - Parameters:

            .. list-table::
                    :header-rows: 1

                    * - Parameter
                      - Type
                      - Description
                    * - ptr
                      - I2C_Type*
                      - Pointer to I2C controller base address (initialized in slave mode)
                    * - command
                      - uint8_t*
                      - Output parameter to receive command code from master
                    * - in_data
                      - uint16_t*
                      - Output parameter to receive 16-bit input data from master
                    * - out_data
                      - uint16_t
                      - Input parameter, 16-bit result to send back to master (must be prepared before calling)

        - Return values:

          - ``status_success``: Process Call completed
          - ``status_fail``: Communication error
          - ``status_timeout``: Master did not address this slave within timeout

      - **Example**: Wait for a Process Call from master, receive command and data, return a result:

        .. code-block:: c

              hpm_stat_t stat;
              uint8_t cmd;
              uint16_t in_data, out_data;
              /* Initialize I2C as slave (omitted)... */
              out_data = 0xABCD;  /* Prepare the response before calling the blocking Process Call API */
              stat = hpm_smbus_slave_process_call(TEST_SMBUS, &cmd, &in_data, out_data);
              if (stat == status_success) {
                  printf("Cmd=0x%02X, In=0x%04X, Out=0x%04X\n", cmd, in_data, out_data);
              }

Bus Management & Fault Recovery
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

- Supports master-side SCL low timeout detection and bus reset (requires ``HPM_IP_FEATURE_I2C_SUPPORT_RESET`` hardware feature).

  - Master SCL Timeout Reset

    - Call ``hpm_smbus_master_scl_timeout_reset`` API to detect if the SCL line is held low by a defective slave device.
      If SCL remains low longer than T_LOW:SEXT (25 ms) as defined in the SMBus 2.0 specification,
      the master issues a STOP condition to abort the current transaction and release the bus,
      then sends 9 SCL clock pulses to force the slave device to reset its state machine.

      - ``hpm_smbus_master_scl_timeout_reset`` API prototype:

        .. code-block:: c

              hpm_stat_t hpm_smbus_master_scl_timeout_reset(I2C_Type *ptr);

        - Parameters:

            .. list-table::
                    :header-rows: 1

                    * - Parameter
                      - Type
                      - Description
                    * - ptr
                      - I2C_Type*
                      - Pointer to I2C controller base address

        - Return values:

          - ``status_success``: SCL is normal (no timeout)
          - ``status_timeout``: SCL held low > 25 ms, bus has been reset

      - **Example**: Periodically call this API during SMBus master transactions to prevent a faulty slave from locking the bus.

        .. code-block:: c

              hpm_stat_t stat;
              /* Initialize I2C (omitted)... */

              /* Poll SCL status during each SMBus read/write transaction */
              if (hpm_smbus_master_scl_timeout_reset(TEST_SMBUS) != status_success) {
                  printf("SCL stuck low > 25ms, bus reset.\n");
                  /* Handle timeout: retry or report error */
              }

ARP Master (Address Resolution Protocol)
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

- ARP dynamically discovers slave devices on the bus and assigns each a unique SMBus address.
  The ARP Master communicates with all ARP-capable slaves via the ARP address ``0x61``.

  Enumeration flow: Prepare to ARP → Loop Get UDID + Assign Address → Complete.

Initialization
""""""""""""""""""

  - Call ``hpm_smbus_arp_master_init`` to initialize the ARP master context.
    This function marks all SMBus-reserved addresses (``0x00``-``0x07``, ``0x78``-``0x7F``, ``0x61``)
    and any user-provided known fixed addresses to prevent conflicts during enumeration.

      - ``hpm_smbus_arp_master_init`` API prototype:

        .. code-block:: c

              void hpm_smbus_arp_master_init(hpm_smbus_arp_master_ctx_t *ctx, const uint8_t *fixed_addrs, uint8_t fixed_count);

        - Parameters:

            .. list-table::
                    :header-rows: 1

                    * - Parameter
                      - Type
                      - Description
                    * - ctx
                      - hpm_smbus_arp_master_ctx_t*
                      - Pointer to ARP master context
                    * - fixed_addrs
                      - const uint8_t*
                      - Array of known fixed slave addresses, can be NULL if none
                    * - fixed_count
                      - uint8_t
                      - Number of entries in fixed_addrs

Prepare to ARP
""""""""""""""""

- Call ``hpm_smbus_arp_master_prepare_to_arp`` to broadcast the Prepare to ARP command
    to ARP address ``0x61``. All ARP-capable devices clear their AR (Address Resolved) flag
    and enter enumeration-ready state. If any byte is NACKed, no ARP-capable devices are present.

      - ``hpm_smbus_arp_master_prepare_to_arp`` API prototype:

        .. code-block:: c

              hpm_stat_t hpm_smbus_arp_master_prepare_to_arp(I2C_Type *ptr);

        - Parameters:

            .. list-table::
                    :header-rows: 1

                    * - Parameter
                      - Type
                      - Description
                    * - ptr
                      - I2C_Type*
                      - Pointer to I2C controller base address

        - Return values:

          - ``status_success``: At least one ARP-capable device responded
          - other: No ARP-capable device on the bus

Get UDID (General)
""""""""""""""""""""

- Call ``hpm_smbus_arp_master_get_udid`` to arbitrate one device's UDID from the bus
    via the Block Read protocol. If multiple devices have AR=0, they transmit their UDIDs
    simultaneously; I²C bus arbitration (``0`` wins over ``1``) determines the unique winner.
    A device_addr of ``0xFF`` means the device has no valid address yet.

      - ``hpm_smbus_arp_master_get_udid`` API prototype:

        .. code-block:: c

              hpm_stat_t hpm_smbus_arp_master_get_udid(I2C_Type *ptr, hpm_smbus_udid_t *udid, uint8_t *device_addr);

        - Parameters:

            .. list-table::
                    :header-rows: 1

                    * - Parameter
                      - Type
                      - Description
                    * - ptr
                      - I2C_Type*
                      - Pointer to I2C controller base address
                    * - udid
                      - hpm_smbus_udid_t*
                      - Output: 16-byte UDID of the arbitrated device (MSB first)
                    * - device_addr
                      - uint8_t*
                      - Output: current slave address of the device (0xFF if invalid)

        - Return values:

          - ``status_success``: One device's UDID captured
          - other: No device with AR=0 responded (enumeration complete) or communication error

Assign Address
"""""""""""""""""

- Call ``hpm_smbus_arp_master_assign_address`` to assign a new slave address to the device
    with the specified UDID via the Block Write protocol. All ARP-capable devices compare
    the UDID byte-by-byte; only the matching device ACKs the PEC and adopts the new address.

      - ``hpm_smbus_arp_master_assign_address`` API prototype:

        .. code-block:: c

              hpm_stat_t hpm_smbus_arp_master_assign_address(I2C_Type *ptr, const hpm_smbus_udid_t *udid, uint8_t new_address);

        - Parameters:

            .. list-table::
                    :header-rows: 1

                    * - Parameter
                      - Type
                      - Description
                    * - ptr
                      - I2C_Type*
                      - Pointer to I2C controller base address
                    * - udid
                      - const hpm_smbus_udid_t*
                      - 16-byte UDID of the target device
                    * - new_address
                      - uint8_t
                      - New 7-bit slave address to assign

        - Return values:

          - ``status_success``: Device accepted the new address (ACKed PEC)
          - other: Device not present or communication error

Address Pool Management
""""""""""""""""""""""""

- ``hpm_smbus_arp_master_is_addr_used`` checks if an address is already in the pool.
  - ``hpm_smbus_arp_master_alloc_address`` allocates a free address from the pool.

      - ``hpm_smbus_arp_master_is_addr_used`` API prototype:

        .. code-block:: c

              bool hpm_smbus_arp_master_is_addr_used(hpm_smbus_arp_master_ctx_t *ctx, uint8_t addr);

        - Return values:

          - ``true``: Address is already in use
          - ``false``: Address is free

      - ``hpm_smbus_arp_master_alloc_address`` API prototype:

        .. code-block:: c

              hpm_stat_t hpm_smbus_arp_master_alloc_address(hpm_smbus_arp_master_ctx_t *ctx, uint8_t *addr);

        - Parameters:

            .. list-table::
                    :header-rows: 1

                    * - Parameter
                      - Type
                      - Description
                    * - ctx
                      - hpm_smbus_arp_master_ctx_t*
                      - Pointer to ARP master context
                    * - addr
                      - uint8_t*
                      - Output: receives the allocated free address

        - Return values:

          - ``status_success``: A free address was allocated
          - ``status_fail``: Address pool exhausted

Full Enumeration
"""""""""""""""""

- Call ``hpm_smbus_arp_master_enumerate`` to run the full ARP enumeration.
    Internally executes Prepare to ARP → loop Get UDID + Assign Address.
    Invokes a callback for each successfully assigned device.

      - ``hpm_smbus_arp_master_enumerate`` API prototype:

        .. code-block:: c

              hpm_stat_t hpm_smbus_arp_master_enumerate(I2C_Type *ptr, hpm_smbus_arp_master_ctx_t *ctx, hpm_smbus_arp_callback_t callback, void *user_data, uint32_t timeout_ms);

        - Parameters:

            .. list-table::
                    :header-rows: 1

                    * - Parameter
                      - Type
                      - Description
                    * - ptr
                      - I2C_Type*
                      - Pointer to I2C controller base address
                    * - ctx
                      - hpm_smbus_arp_master_ctx_t*
                      - Pointer to ARP master context
                    * - callback
                      - hpm_smbus_arp_callback_t
                      - Called for each discovered device, can be NULL
                    * - user_data
                      - void*
                      - Opaque pointer passed to callback
                    * - timeout_ms
                      - uint32_t
                      - Timeout in milliseconds, 0 = no timeout

        - Callback prototype:

        .. code-block:: c

              void callback(const hpm_smbus_udid_t *udid, uint8_t old_addr, uint8_t new_addr, void *user_data);

        - Return values:

          - ``status_success``: Enumeration completed
          - ``status_fail``: Address pool exhausted
          - ``status_timeout``: Timeout expired before enumeration finished

      - **Example**: Enumerate all ARP devices on the bus and print their info:

        .. code-block:: c

              /* Callback: invoked for each discovered device */
              void arp_callback(const hpm_smbus_udid_t *udid, uint8_t old_addr, uint8_t new_addr, void *user_data)
              {
                  (void)user_data;
                  printf("Device UDID=%02X%02X..., old=0x%02X -> new=0x%02X\n",
                         udid->data[0], udid->data[1], old_addr, new_addr);
              }

              void arp_example(void)
              {
                  hpm_smbus_arp_master_ctx_t arp_ctx;

                  /* Initialize I2C as master (omitted)... */

                  /* Initialize ARP context (no known fixed devices) */
                  hpm_smbus_arp_master_init(&arp_ctx, NULL, 0);

                  /* Run full enumeration with 5-second timeout */
                  hpm_stat_t stat = hpm_smbus_arp_master_enumerate(TEST_SMBUS, &arp_ctx, arp_callback, NULL, 5000);
                  if (stat == status_timeout) {
                      printf("ARP enumeration timed out.\n");
                  } else if (stat != status_success) {
                      printf("ARP enumeration failed.\n");
                  }
              }

      - **Manual enumeration example**: using low-level APIs to control the flow step by step, showing the complete call chain: ``init`` → ``prepare_to_arp`` → ``get_udid`` → ``is_addr_used`` / ``alloc_address`` → ``assign_address``.

        .. code-block:: c

              void arp_manual_example(void)
              {
                  hpm_smbus_arp_master_ctx_t arp_ctx;
                  hpm_smbus_udid_t udid;
                  uint8_t old_addr, new_addr;
                  hpm_stat_t stat;

                  /* 1. Initialize address pool */
                  hpm_smbus_arp_master_init(&arp_ctx, NULL, 0);

                  /* 2. Broadcast Prepare to ARP */
                  stat = hpm_smbus_arp_master_prepare_to_arp(TEST_SMBUS);
                  if (stat != status_success) {
                      printf("No ARP-capable devices.\n");
                      return;
                  }

                  /* 3. Loop enumeration */
                  while (1) {
                      /* 3a. Arbitrate one device */
                      stat = hpm_smbus_arp_master_get_udid(TEST_SMBUS, &udid, &old_addr);
                      if (stat != status_success) break;

                      /* 3b. Decide new address */
                      if (old_addr == 0xFF || hpm_smbus_arp_master_is_addr_used(&arp_ctx, old_addr)) {
                          hpm_smbus_arp_master_alloc_address(&arp_ctx, &new_addr);
                      } else {
                          new_addr = old_addr;
                      }

                      /* 3c. Assign address */
                      stat = hpm_smbus_arp_master_assign_address(TEST_SMBUS, &udid, new_addr);
                      if (stat != status_success) continue;

                      printf("Assigned: old=0x%02X -> new=0x%02X\n", old_addr, new_addr);
                  }
                  printf("Done.\n");
              }

