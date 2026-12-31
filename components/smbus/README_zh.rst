.. _smbus:

SMBus
=======

概述
-----

- SMBus（System Management Bus）组件基于I2C总线协议扩展，提供系统管理总线规范兼容的通信接口。主要特性包括：

  - 协议兼容性

    - 支持SMBus 2.0规范定义的标准协议格式
    - 自动生成/校验数据包CRC（PEC）
    - SMBus API使用7位从机地址

  - 传输模式支持

    - 主机模式和从机模式下的单字节/双字节读写操作
    - 主机模式带命令码的字节/字/块传输（Block Write/Read）
    - 支持正常模式（100kHz），快速模式（400kHz）和快速增强模式（1MHz）

  - 数据完整性保障

    - 通过软件CRC-8计算和校验PEC
    - 提供端到端的数据保护机制
    - 支持多字节传输的CRC校验

关键API功能
---------------------

- 基础传输接口

  - ``hpm_smbus_master_write_byte``: 主机单字节写入（无命令码）
  - ``hpm_smbus_master_read_byte``: 主机单字节读取（无命令码）
  - ``hpm_smbus_master_write``: 主机多字节写入（无命令码）
  - ``hpm_smbus_master_read``: 主机多字节读取（无命令码）
  - ``hpm_smbus_slave_write``: 从机多字节写入（无命令码）
  - ``hpm_smbus_slave_read``: 从机多字节读取（无命令码）

- Quick Command 接口

  - ``hpm_smbus_master_quick_command``: 主机 Quick Command（仅地址+R/W#，无数据无 PEC）
  - ``hpm_smbus_slave_quick_command``: 从机 Quick Command（等待地址命中并返回 R/W# 方向）

- 增强型传输接口

  - ``hpm_smbus_master_write_byte_in_command``: 主机带命令码的字节写入
  - ``hpm_smbus_master_read_byte_in_command``: 主机带命令码的字节读取
  - ``hpm_smbus_master_write_word_in_command``: 主机带命令码的双字节写入
  - ``hpm_smbus_master_read_word_in_command``: 主机带命令码的双字节读取
  - ``hpm_smbus_master_write_block_in_command``: 主机带命令码的块写入操作
  - ``hpm_smbus_master_read_block_in_command``: 主机带命令码的块读取操作

- Process Call 接口

  - ``hpm_smbus_master_process_call``: 主机 Process Call（写命令+数据后立即读回结果，单事务）
  - ``hpm_smbus_slave_process_call``: 从机 Process Call（接收命令+数据后返回处理结果）

- 底层协议支持

  - ``hpm_smbus_pec_crc8``: PEC校验码生成算法（CRC-8）

- 总线管理与故障恢复

  - ``hpm_smbus_master_scl_timeout_reset``: SCL低电平超时检测与总线复位（需 ``HPM_IP_FEATURE_I2C_SUPPORT_RESET`` 支持）

- ARP Master（地址解析协议 — 主机端）

  - ``hpm_smbus_arp_master_init``: 初始化 ARP 主机上下文和地址池
  - ``hpm_smbus_arp_master_prepare_to_arp``: 广播 Prepare to ARP 命令
  - ``hpm_smbus_arp_master_get_udid``: Get UDID (General) — 仲裁获取一个设备的 UDID
  - ``hpm_smbus_arp_master_assign_address``: 为指定 UDID 的设备分配新地址
  - ``hpm_smbus_arp_master_enumerate``: 一键枚举总线上的所有 ARP 设备
  - ``hpm_smbus_arp_master_is_addr_used``: 查询地址是否已被占用
  - ``hpm_smbus_arp_master_alloc_address``: 从地址池分配一个空闲地址

API调用流程介绍
----------------

I2C初始化
^^^^^^^^^

主机模式
""""""""""""""

- 调用 ``i2c_init_master`` API 来初始化 I2C为主机模式。该API在 ``hpm_i2c_drv`` 驱动中定义。

    - ``i2c_init_master`` API原型：

        .. code-block:: c

                hpm_stat_t i2c_init_master(I2C_Type *ptr, uint32_t src_clk_in_hz, i2c_config_t *config);

        - 参数说明：

            .. list-table::
                :header-rows: 1

                * - 参数名
                  - 类型
                  - 描述
                * - ptr
                  - I2C_Type*
                  - 指向I2C控制器基地址的指针
                * - src_clk_in_hz
                  - uint32_t
                  - I2C时钟源频率
                * - config
                  - i2c_config_t*
                  - 指向I2C配置结构体的指针

        - 返回值：

            - ``status_success``: 成功
            - ``status_invalid_argument``: 无效参数


- **举例**: 实例化I2C0，设置I2C0为主机模式，100kHz速度，7bit地址模式。

    .. code-block:: c

            #define TEST_SMBUS                HPM_I2C0
            #define TEST_SMBUS_CLOCK_NAME     clock_i2c0

            i2c_config_t config;    /* 定义I2C配置结构体 */
            board_init_i2c_clock(TEST_SMBUS);
            init_i2c_pins(TEST_SMBUS);

            config.i2c_mode = i2c_mode_normal;
            config.is_10bit_addressing = false;
            uint32_t freq = clock_get_frequency(TEST_SMBUS_CLOCK_NAME);
            hpm_stat_t stat = i2c_init_master(TEST_SMBUS, freq, &config);
            if (stat != status_success) {
                return stat;
            }

从机模式
""""""""""""""

- 调用 ``i2c_init_slave`` API 来初始化 I2C为从机模式。该API在 ``hpm_i2c_drv`` 驱动中定义。

    - ``i2c_init_slave`` API原型：

        .. code-block:: c

            hpm_stat_t i2c_init_slave(I2C_Type *ptr, uint32_t src_clk_in_hz, i2c_config_t *config, uint16_t slave_address);

        - 参数说明：

           .. list-table::
                :header-rows: 1

                * - 参数名
                  - 类型
                  - 描述
                * - ptr
                  - I2C_Type*
                  - 指向I2C控制器基地址的指针
                * - src_clk_in_hz
                  - uint32_t
                  - I2C时钟源频率
                * - config
                  - i2c_config_t*
                  - 指向I2C配置结构体的指针
                * - slave_address
                  - uint16_t
                  - I2C从机设备地址

        - 返回值：

          - ``status_success``: 成功
          - ``status_invalid_argument``: 无效参数

- **举例**: 实例化I2C0，设置I2C0为从机模式，100kHz速度，7bit地址模式，从机设备地址为0x16。

   .. code-block:: c

        #define TEST_SMBUS                HPM_I2C0
        #define TEST_SMBUS_CLOCK_NAME     clock_i2c0

        i2c_config_t config;    /* 定义I2C配置结构体 */
        board_init_i2c_clock(TEST_SMBUS);
        init_i2c_pins(TEST_SMBUS);
        config.i2c_mode = i2c_mode_normal;
        config.is_10bit_addressing = false;
        uint32_t freq = clock_get_frequency(TEST_SMBUS_CLOCK_NAME);
        hpm_stat_t stat = i2c_init_slave(TEST_SMBUS, freq, &config, 0x16);
        if (stat!= status_success) {
            return stat;
        }

读写操作
^^^^^^^^

基础传输接口
""""""""""""""

- 仅支持主机模式单字节读写操作（无命令码）

  - 主机模式

    - 主机单字节写入

      - 调用 ``hpm_smbus_master_write_byte`` API 来实现主机模式下的单字节写入操作。

        - ``hpm_smbus_master_write_byte`` API原型：

            .. code-block:: c

                hpm_stat_t hpm_smbus_master_write_byte(I2C_Type *ptr, uint8_t slave_address, uint8_t data);

            - 参数说明：

                .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ptr
                      - I2C_Type*
                      - 指向I2C控制器基地址的指针
                    * - slave_address
                      - uint8_t
                      - 从设备地址
                    * - data
                      - uint8_t
                      - 要写入的数据

            - 返回值：

              - ``status_success``: 成功
              - ``status_invalid_argument``: 无效参数
              - ``status_timeout``: 超时
              - ``status_fail``: 失败

        - **举例**: 主机模式下，通过I2C总线向从设备0x16写入数据0x55。

            .. code-block:: c

                /* 初始化I2C，不做举例... */
                hpm_stat_t stat;
                stat = hpm_smbus_master_write_byte(TEST_SMBUS, 0x16, 0x55);
                if (stat!= status_success) {
                    printf("hpm_smbus_master_write_byte failed.\n");
                }

    - 主机单字节读取

      - 调用 ``hpm_smbus_master_read_byte`` API 来实现主机模式下的单字节读取操作。

        - ``hpm_smbus_master_read_byte`` API原型：

            .. code-block:: c

                hpm_stat_t hpm_smbus_master_read_byte(I2C_Type *ptr, uint8_t slave_address, uint8_t *data);

            - 参数说明：

                .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ptr
                      - I2C_Type*
                      - 指向I2C控制器基地址的指针
                    * - slave_address
                      - uint8_t
                      - 从设备地址
                    * - data
                      - uint8_t*
                      - 读取到的数据

            - 返回值：

              - ``status_success``: 成功
              - ``status_invalid_argument``: 无效参数

        - **举例**: 主机模式下，通过I2C总线从从设备0x16读取数据。

            .. code-block:: c

                hpm_stat_t stat;
                uint8_t data;
                /* 初始化I2C，不做举例... */
                stat = hpm_smbus_master_read_byte(TEST_SMBUS, 0x16, &data);
                if (stat!= status_success) {
                    printf("hpm_smbus_master_read_byte failed.\n");
                }

- 支持主机模式和从机模式下的多字节读写操作（无命令码）

  - 主机模式

    - 主机多字节写入

      - 调用 ``hpm_smbus_master_write`` API 来实现主机模式下的多字节写入操作。

        - ``hpm_smbus_master_write`` API原型：

            .. code-block:: c

                hpm_stat_t hpm_smbus_master_write(I2C_Type *ptr, uint8_t slave_address, uint8_t *data, uint32_t size);

            - 参数说明：

               .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ptr
                      - I2C_Type*
                      - 指向I2C控制器基地址的指针
                    * - slave_address
                      - uint8_t
                      - 从设备地址
                    * - data
                      - uint8_t*
                      - 要写入的数据
                    * - size
                      - uint32_t
                      - 数据长度（字节）

            - 返回值：

              - ``status_success``: 成功
              - ``status_invalid_argument``: 无效参数
              - ``status_timeout``: 超时
              - ``status_fail``: 失败

        - **举例**: 主机模式下，通过I2C总线向从设备0x16写入多个数据。

            .. code-block:: c

                hpm_stat_t stat;
                uint8_t data[3] = {0x11, 0x22, 0x33};
                /* 初始化I2C，不做举例... */
                stat = hpm_smbus_master_write(TEST_SMBUS, 0x16, data, 3);
                if (stat!= status_success) {
                    printf("hpm_smbus_master_write failed.\n");
                }

    - 主机多字节读取

      - 调用 ``hpm_smbus_master_read`` API 来实现主机模式下的多字节读取操作。

        - ``hpm_smbus_master_read`` API原型：

            .. code-block:: c

                hpm_stat_t hpm_smbus_master_read(I2C_Type *ptr, uint8_t slave_address, uint8_t *data, uint32_t size);

            - 参数说明：

              .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ptr
                      - I2C_Type*
                      - 指向I2C控制器基地址的指针
                    * - slave_address
                      - uint8_t
                      - 从设备地址
                    * - data
                      - uint8_t*
                      - 读取到的数据
                    * - size
                      - uint32_t
                      - 数据长度（字节）

            - 返回值：

              - ``status_success``: 成功
              - ``status_invalid_argument``: 无效参数
              - ``status_timeout``: 超时
              - ``status_fail``: 失败

        - **举例**: 主机模式下，通过I2C总线从从设备0x16读取多个数据。

            .. code-block:: c

                hpm_stat_t stat;
                uint8_t data[3];
                /* 初始化I2C，不做举例... */
                stat = hpm_smbus_master_read(TEST_SMBUS, 0x16, data, 3);
                if (stat!= status_success) {
                    printf("hpm_smbus_master_read failed.\n");
                }

  - 从机模式

    - 从机多字节写入

      - 调用 ``hpm_smbus_slave_write`` API 来实现从机模式下的单字节写入操作。

        - ``hpm_smbus_slave_write`` API原型：

            .. code-block:: c

                hpm_stat_t hpm_smbus_slave_write(I2C_Type *ptr, uint8_t *data, uint32_t size);

            - 参数说明：

              .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ptr
                      - I2C_Type*
                      - 指向I2C控制器基地址的指针
                    * - data
                      - uint8_t
                      - 要写入的数据
                    * - size
                      - uint32_t
                      - 数据长度（字节）

            - 返回值：

              - ``status_success``: 成功
              - ``status_invalid_argument``: 无效参数
              - ``status_timeout``: 超时
              - ``status_fail``: 失败

        - **举例**: 从机模式下，如果总线主机下发的地址设备是该从机地址，写入数据。

            .. code-block:: c

                hpm_stat_t stat;
                uint8_t data[3];
                /* 初始化I2C，不做举例... */
                /* 等待地址命中 */
                do {
                    stat = hpm_smbus_slave_write(TEST_SMBUS, data, sizeof(data));
                } while (stat == status_fail);

    - 从机多字节读取

      - 调用 ``hpm_smbus_slave_read`` API 来实现从机模式下的单字节读取操作。

        - ``hpm_smbus_slave_read`` API原型：

            .. code-block:: c

                hpm_stat_t hpm_smbus_slave_read(I2C_Type *ptr, uint8_t *data, uint32_t size);

            - 参数说明：

              .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ptr
                      - I2C_Type*
                      - 指向I2C控制器基地址的指针
                    * - data
                      - uint8_t*
                      - 读取到的数据
                    * - size
                      - uint32_t
                      - 数据长度（字节）

            - 返回值：

              - ``status_success``: 成功
              - ``status_invalid_argument``: 无效参数
              - ``status_timeout``: 超时
              - ``status_fail``: 失败

        - **举例**: 从机模式下，如果总线主机下发的地址设备是该从机地址，读取数据。

            .. code-block:: c

                    hpm_stat_t stat;
                    uint8_t data[3];
                    /* 初始化I2C，不做举例... */
                    /* 等待地址命中 */
                    do {
                        stat = hpm_smbus_slave_read(TEST_SMBUS, data, sizeof(data));
                    } while (stat == status_fail);


增强型传输接口
""""""""""""""

- 仅支持主机模式带命令码的字节/字（16bit）/块传输（Block Write/Read）

  - 主机带命令码的字节写入

    - 调用 ``hpm_smbus_master_write_byte_in_command`` API 来实现主机模式下的带命令码的字节写入操作。

      - ``hpm_smbus_master_write_byte_in_command`` API原型：

        .. code-block:: c

              hpm_stat_t hpm_smbus_master_write_byte_in_command(I2C_Type *ptr, uint8_t slave_address, uint8_t command, uint8_t data);

        - 参数说明：

            .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ptr
                      - I2C_Type*
                      - 指向I2C控制器基地址的指针
                    * - slave_address
                      - uint8_t
                      - 从设备地址
                    * - command
                      - uint8_t
                      - 命令码
                    * - data
                      - uint8_t
                      - 要写入的数据

        - 返回值：

          - ``status_success``: 成功
          - ``status_invalid_argument``: 无效参数
          - ``status_timeout``: 超时
          - ``status_fail``: 失败

      - **举例**: 主机模式下，通过I2C总线向从设备0x16写入命令0x01和数据0x55。

         .. code-block:: c

              hpm_stat_t stat;
              /* 初始化I2C，不做举例... */
              stat = hpm_smbus_master_write_byte_in_command(TEST_SMBUS, 0x16, 0x01, 0x55);
              if (stat!= status_success) {
                  printf("hpm_smbus_master_write_byte_in_command failed.\n");
              }

  - 主机带命令码的字节读取

    - 调用 ``hpm_smbus_master_read_byte_in_command`` API 来实现主机模式下的带命令码的字节读取操作。

      - ``hpm_smbus_master_read_byte_in_command`` API原型：

       .. code-block:: c

              hpm_stat_t hpm_smbus_master_read_byte_in_command(I2C_Type *ptr, uint8_t slave_address, uint8_t command, uint8_t *data);

       - 参数说明：

           .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ptr
                      - I2C_Type*
                      - 指向I2C控制器基地址的指针
                    * - slave_address
                      - uint8_t
                      - 从设备地址
                    * - command
                      - uint8_t
                      - 命令码
                    * - data
                      - uint8_t*
                      - 读取到的数据

        - 返回值：

          - ``status_success``: 成功
          - ``status_invalid_argument``: 无效参数
          - ``status_timeout``: 超时
          - ``status_fail``: 失败

      - **举例**: 主机模式下，通过I2C总线从从设备0x16读取命令0x01的数据。

        .. code-block:: c

              hpm_stat_t stat;
              uint8_t data;
              /* 初始化I2C，不做举例... */
              stat = hpm_smbus_master_read_byte_in_command(TEST_SMBUS, 0x16, 0x01, &data);
              if (stat!= status_success) {
                  printf("hpm_smbus_master_read_byte_in_command failed.\n");
              }

  - 主机带命令码的字写入

    - 调用 ``hpm_smbus_master_write_word_in_command`` API 来实现主机模式下的带命令码的字写入操作。

      - ``hpm_smbus_master_write_word_in_command`` API原型：

       .. code-block:: c

              hpm_stat_t hpm_smbus_master_write_word_in_command(I2C_Type *ptr, uint8_t slave_address, uint8_t command, uint16_t data);

       - 参数说明：

          .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ptr
                      - I2C_Type*
                      - 指向I2C控制器基地址的指针
                    * - slave_address
                      - uint8_t
                      - 从设备地址
                    * - command
                      - uint8_t
                      - 命令码
                    * - data
                      - uint16_t
                      - 要写入的数据

        - 返回值：

          - ``status_success``: 成功
          - ``status_invalid_argument``: 无效参数
          - ``status_timeout``: 超时
          - ``status_fail``: 失败

      - **举例**: 主机模式下，通过I2C总线向从设备0x16写入命令0x01和数据0x5555。

       .. code-block:: c

              hpm_stat_t stat;
              /* 初始化I2C，不做举例... */
              stat = hpm_smbus_master_write_word_in_command(TEST_SMBUS, 0x16, 0x01, 0x5555);
              if (stat!= status_success) {
                  printf("hpm_smbus_master_write_word_in_command failed.\n");
              }

  - 主机带命令码的字读取

    - 调用 ``hpm_smbus_master_read_word_in_command`` API 来实现主机模式下的带命令码的字读取操作。

      - ``hpm_smbus_master_read_word_in_command`` API原型：

        .. code-block:: c

              hpm_stat_t hpm_smbus_master_read_word_in_command(I2C_Type *ptr, uint8_t slave_address, uint8_t command, uint16_t *data);

        - 参数说明：

            .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ptr
                      - I2C_Type*
                      - 指向I2C控制器基地址的指针
                    * - slave_address
                      - uint8_t
                      - 从设备地址
                    * - command
                      - uint8_t
                      - 命令码
                    * - data
                      - uint16_t*
                      - 读取到的数据

        - 返回值：

          - ``status_success``: 成功
          - ``status_invalid_argument``: 无效参数
          - ``status_timeout``: 超时
          - ``status_fail``: 失败

      - **举例**: 主机模式下，通过I2C总线从从设备0x16读取命令0x01的数据。

       .. code-block:: c

              hpm_stat_t stat;
              uint16_t data;
              /* 初始化I2C，不做举例... */
              stat = hpm_smbus_master_read_word_in_command(TEST_SMBUS, 0x16, 0x01, &data);
              if (stat!= status_success) {
                  printf("hpm_smbus_master_read_word_in_command failed.\n");
              }

  - 主机带命令码的块写入

    - 调用 ``hpm_smbus_master_write_block_in_command`` API 来实现主机模式下的带命令码的块写入操作。

      - ``hpm_smbus_master_write_block_in_command`` API原型：

        .. code-block:: c

              hpm_stat_t hpm_smbus_master_write_block_in_command(I2C_Type *ptr, uint8_t slave_address, uint8_t command, uint8_t *data, uint32_t size);

        - 参数说明：

            .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ptr
                      - I2C_Type*
                      - 指向I2C控制器基地址的指针
                    * - slave_address
                      - uint8_t
                      - 从设备地址
                    * - command
                      - uint8_t
                      - 命令码
                    * - data
                      - uint8_t*
                      - 要写入的数据
                    * - size
                      - uint32_t
                      - 数据长度（字节）

        - 返回值：

          - ``status_success``: 成功
          - ``status_invalid_argument``: 无效参数
          - ``status_timeout``: 超时
          - ``status_fail``: 失败

      - **举例**: 主机模式下，通过I2C总线向从设备0x16写入命令0x01和多个数据。

      .. code-block:: c

              hpm_stat_t stat;

              uint8_t data[3] = {0x11, 0x22, 0x33};
              /* 初始化I2C，不做举例... */
              stat = hpm_smbus_master_write_block_in_command(TEST_SMBUS, 0x16, 0x01, data, 3);
              if (stat!= status_success) {
                  printf("hpm_smbus_master_write_block_in_command failed.\n");
              }


  - 主机带命令码的块读取

    - 调用 ``hpm_smbus_master_read_block_in_command`` API 来实现主机模式下的带命令码的块读取操作。从设备返回的第一个字节表示实际数据长度，适用于 MFR_ID、MFR_MODEL 等长度不固定的响应。

      - ``hpm_smbus_master_read_block_in_command`` API原型：

        .. code-block:: c

              hpm_stat_t hpm_smbus_master_read_block_in_command(I2C_Type *ptr, uint8_t slave_address, uint8_t command, uint8_t *data, uint32_t size, uint32_t *actual_len);

        - 参数说明：

            .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ptr
                      - I2C_Type*
                      - 指向I2C控制器基地址的指针
                    * - slave_address
                      - uint8_t
                      - 从设备地址
                    * - command
                      - uint8_t
                      - 命令码
                    * - data
                      - uint8_t*
                      - 存储读取数据的缓冲区指针
                    * - size
                      - uint32_t
                      - 缓冲区容量（字节），不大于 (I2C_SOC_TRANSFER_COUNT_MAX - 5)
                    * - actual_len
                      - uint32_t*
                      - 输出参数，用于返回从设备实际读取的数据长度（字节），不关心时可传 NULL

        - 返回值：

          - ``status_success``: 成功
          - ``status_invalid_argument``: 无效参数
          - ``status_timeout``: 超时
          - ``status_fail``: 失败（PEC校验错误）

      - **举例**: 主机模式下，通过I2C总线从从设备0x16读取命令0x01的数据，实际长度由从设备决定。

     .. code-block:: c

              hpm_stat_t stat;
              uint8_t data[32];
              uint32_t actual_len = 0;
              /* 初始化I2C，不做举例... */
              stat = hpm_smbus_master_read_block_in_command(TEST_SMBUS, 0x16, 0x01, data, sizeof(data), &actual_len);
              if (stat != status_success) {
                  printf("hpm_smbus_master_read_block_in_command failed.\n");
              } else {
                  printf("read %lu bytes\n", (unsigned long)actual_len);
              }

Quick Command
^^^^^^^^^^^^^

- Quick Command 是 SMBus 规范中最简单的协议，仅传输从机地址和 R/W# 位，无数据和 PEC。主机通过 R/W# 位向从设备发送开关/启停等简单指令。

  - 主机 Quick Command

    - 调用 ``hpm_smbus_master_quick_command`` API 来发送 Quick Command。

      - ``hpm_smbus_master_quick_command`` API原型：

        .. code-block:: c

              hpm_stat_t hpm_smbus_master_quick_command(I2C_Type *ptr, uint8_t slave_address, bool read);

        - 参数说明：

            .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ptr
                      - I2C_Type*
                      - 指向I2C控制器基地址的指针
                    * - slave_address
                      - uint8_t
                      - 从设备地址
                    * - read
                      - bool
                      - true=读方向(R/W#=1)，false=写方向(R/W#=0)

        - 返回值：

          - ``status_success``: 从设备 ACK 了地址
          - ``status_i2c_no_addr_hit``: 无从设备响应

      - **举例**: 主机模式下，向从设备0x16发送写方向 Quick Command（如退出低功耗模式）。

        .. code-block:: c

              hpm_stat_t stat;
              /* 初始化I2C，不做举例... */
              stat = hpm_smbus_master_quick_command(TEST_SMBUS, 0x16, false);
              if (stat != status_success) {
                  printf("Quick Command failed.\n");
              }

  - 从机 Quick Command

    - 调用 ``hpm_smbus_slave_quick_command`` API 来等待 Quick Command。

      - ``hpm_smbus_slave_quick_command`` API原型：

        .. code-block:: c

              hpm_stat_t hpm_smbus_slave_quick_command(I2C_Type *ptr, bool *read);

        - 参数说明：

            .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ptr
                      - I2C_Type*
                      - 指向I2C控制器基地址的指针（已初始化为从机模式）
                    * - read
                      - bool*
                      - 输出参数，用于接收R/W#方向（true=读, false=写），不需要时可传 NULL

        - 返回值：

          - ``status_success``: 地址命中，方向已捕获
          - ``status_timeout``: 在合理时间内未检测到地址命中

      - **举例**: 从机模式下，等待主机发来 Quick Command 并获取方向。

        .. code-block:: c

              hpm_stat_t stat;
              bool direction;
              /* 初始化I2C为从机模式，不做举例... */
              stat = hpm_smbus_slave_quick_command(TEST_SMBUS, &direction);
              if (stat == status_success) {
                  if (direction) {
                      /* 主机发出读方向，设备开启 */
                  } else {
                      /* 主机发出写方向，设备关闭/待机 */
                  }
              }

Process Call
^^^^^^^^^^^^^

- Process Call 是 SMBus 规范中的双向数据传输协议，主机先发送命令码 + 2 字节数据（Write Word），紧接着通过 Repeated START（无中间 STOP）读取从机返回的 2 字节数据（Read Word），单事务完成。PEC 自动计算校验。

  - 主机 Process Call

    - 调用 ``hpm_smbus_master_process_call`` API 来执行 Process Call。

      - ``hpm_smbus_master_process_call`` API原型：

        .. code-block:: c

              hpm_stat_t hpm_smbus_master_process_call(I2C_Type *ptr, uint8_t slave_address, uint8_t command, uint16_t tx_data, uint16_t *rx_data);

        - 参数说明：

            .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ptr
                      - I2C_Type*
                      - 指向I2C控制器基地址的指针
                    * - slave_address
                      - uint8_t
                      - 从设备地址
                    * - command
                      - uint8_t
                      - 命令码
                    * - tx_data
                      - uint16_t
                      - 发送给从设备的 16 位数据
                    * - rx_data
                      - uint16_t*
                      - 输出参数，存储从设备返回的 16 位处理结果

        - 返回值：

          - ``status_success``: Process Call 完成，PEC 校验通过
          - ``status_fail``: PEC 校验失败或通信错误
          - ``status_timeout``: 超时

      - **举例**: 主机模式下，向从设备0x16发送命令0x01和输入数据0x5555，读取处理结果。

        .. code-block:: c

              hpm_stat_t stat;
              uint16_t result;
              /* 初始化I2C，不做举例... */
              stat = hpm_smbus_master_process_call(TEST_SMBUS, 0x16, 0x01, 0x5555, &result);
              if (stat != status_success) {
                  printf("Process Call failed.\n");
              } else {
                  printf("Result: 0x%04X\n", result);
              }

  - 从机 Process Call

    - 调用 ``hpm_smbus_slave_process_call`` API 来处理主机发起的 Process Call。

      - ``hpm_smbus_slave_process_call`` API原型：

        .. code-block:: c

              hpm_stat_t hpm_smbus_slave_process_call(I2C_Type *ptr, uint8_t *command, uint16_t *in_data, uint16_t out_data);

        - 参数说明：

            .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ptr
                      - I2C_Type*
                      - 指向I2C控制器基地址的指针（已初始化为从机模式）
                    * - command
                      - uint8_t*
                      - 输出参数，接收主机发来的命令码
                    * - in_data
                      - uint16_t*
                      - 输出参数，接收主机发来的 16 位输入数据
                    * - out_data
                      - uint16_t
                      - 输入参数，返回给主机的 16 位处理结果（需在调用前准备好）

        - 返回值：

          - ``status_success``: Process Call 完成
          - ``status_fail``: 通信错误
          - ``status_timeout``: 主机未在超时内访问本从机

      - **举例**: 从机模式下，等待主机 Process Call，收到命令和数据后返回处理结果。

        .. code-block:: c

              hpm_stat_t stat;
              uint8_t cmd;
              uint16_t in_data, out_data;
              /* 初始化I2C为从机模式，不做举例... */
              out_data = 0xABCD;  /* 调用阻塞式Process Call API前准备好返回结果 */
              stat = hpm_smbus_slave_process_call(TEST_SMBUS, &cmd, &in_data, out_data);
              if (stat == status_success) {
                  printf("Cmd=0x%02X, In=0x%04X, Out=0x%04X\n", cmd, in_data, out_data);
              }

总线管理与故障恢复
^^^^^^^^^^^^^^^^^^^^

- 支持主机模式的 SCL 低电平超时检测与总线复位（需 ``HPM_IP_FEATURE_I2C_SUPPORT_RESET`` 硬件特性支持）。

  - 主机 SCL 超时复位

    - 调用 ``hpm_smbus_master_scl_timeout_reset`` API 来检测 SCL 线是否被从设备长期拉低。
      若 SCL 低电平持续时间超过 SMBus 2.0 规范定义的 T_LOW:SEXT (25 ms)，
      主机将发出 STOP 条件中止当前传输并释放总线，随后发送 9 个 SCL 时钟脉冲强制从设备复位状态机。

      - ``hpm_smbus_master_scl_timeout_reset`` API原型：

        .. code-block:: c

              hpm_stat_t hpm_smbus_master_scl_timeout_reset(I2C_Type *ptr);

        - 参数说明：

            .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ptr
                      - I2C_Type*
                      - 指向I2C控制器基地址的指针

        - 返回值：

          - ``status_success``: SCL 正常（未被拉低超时）
          - ``status_timeout``: SCL 低电平超过 25 ms，总线已复位

      - **举例**: 主机模式下，在 SMBus 事务循环中定期调用此接口，防止故障从设备锁死总线。

        .. code-block:: c

              hpm_stat_t stat;
              /* 初始化I2C，不做举例... */

              /* 在每次 SMBus 读写事务中轮询检查 SCL 状态 */
              if (hpm_smbus_master_scl_timeout_reset(TEST_SMBUS) != status_success) {
                  printf("SCL stuck low > 25ms, bus reset.\n");
                  /* 处理超时异常：重试或报告错误 */
              }

ARP Master（地址解析协议）
^^^^^^^^^^^^^^^^^^^^^^^^^^

- ARP（Address Resolution Protocol）用于动态发现总线上的从设备并为其分配唯一的 SMBus 地址。
  ARP Master 通过 ARP 地址 ``0x61`` 与所有 ARP-capable 从设备通信。

  枚举流程：Prepare to ARP → 循环 Get UDID + Assign Address → 完成。

主机模式初始化
"""""""""""""""""

  - 调用 ``hpm_smbus_arp_master_init`` 初始化 ARP 主机上下文。该函数会标记所有 SMBus 规范保留地址
    （``0x00``-``0x07``、``0x78``-``0x7F``、``0x61``）以及用户提供的已知固定地址，避免在枚举时分配冲突地址。

      - ``hpm_smbus_arp_master_init`` API原型：

        .. code-block:: c

              void hpm_smbus_arp_master_init(hpm_smbus_arp_master_ctx_t *ctx, const uint8_t *fixed_addrs, uint8_t fixed_count);

        - 参数说明：

            .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ctx
                      - hpm_smbus_arp_master_ctx_t*
                      - ARP 主机上下文指针
                    * - fixed_addrs
                      - const uint8_t*
                      - 已知固定地址设备的地址数组，无已知设备时可传 NULL
                    * - fixed_count
                      - uint8_t
                      - fixed_addrs 数组长度

Prepare to ARP
""""""""""""""""

  - 调用 ``hpm_smbus_arp_master_prepare_to_arp`` 广播 Prepare to ARP 命令到 ARP 地址 ``0x61``。
    所有 ARP-capable 设备收到后清除 AR（Address Resolved）标志，进入待枚举状态。
    若任何字节未被 ACK，说明总线上没有 ARP-capable 设备。

      - ``hpm_smbus_arp_master_prepare_to_arp`` API原型：

        .. code-block:: c

              hpm_stat_t hpm_smbus_arp_master_prepare_to_arp(I2C_Type *ptr);

        - 参数说明：

            .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ptr
                      - I2C_Type*
                      - 指向I2C控制器基地址的指针

        - 返回值：

          - ``status_success``: 至少有一个 ARP-capable 设备响应
          - 其它: 总线上没有 ARP-capable 设备

Get UDID (General)
""""""""""""""""""""

  - 调用 ``hpm_smbus_arp_master_get_udid`` 通过 Block Read 协议从总线上仲裁获取一个设备的 UDID。
    若多个设备的 AR 标志均为 0，它们会同时发送 UDID，通过 I²C 总线仲裁（``0`` 胜 ``1``）决出唯一胜者。
    返回的 device_addr 为 ``0xFF`` 表示该设备尚无有效地址。

      - ``hpm_smbus_arp_master_get_udid`` API原型：

        .. code-block:: c

              hpm_stat_t hpm_smbus_arp_master_get_udid(I2C_Type *ptr, hpm_smbus_udid_t *udid, uint8_t *device_addr);

        - 参数说明：

            .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ptr
                      - I2C_Type*
                      - 指向I2C控制器基地址的指针
                    * - udid
                      - hpm_smbus_udid_t*
                      - 输出参数，接收仲裁胜出设备的 16 字节 UDID（MSB 在前）
                    * - device_addr
                      - uint8_t*
                      - 输出参数，接收设备当前从机地址（0xFF 表示无效）

        - 返回值：

          - ``status_success``: 成功获取一个设备的 UDID
          - 其它: 没有 AR=0 的设备响应（枚举完成）或通信错误

Assign Address
"""""""""""""""""

  - 调用 ``hpm_smbus_arp_master_assign_address`` 通过 Block Write 协议为指定 UDID 的设备分配新地址。
    所有 ARP-capable 设备会逐字节比对 UDID，只有完全匹配的设备才会 ACK PEC 并采用新地址。

      - ``hpm_smbus_arp_master_assign_address`` API原型：

        .. code-block:: c

              hpm_stat_t hpm_smbus_arp_master_assign_address(I2C_Type *ptr, const hpm_smbus_udid_t *udid, uint8_t new_address);

        - 参数说明：

            .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ptr
                      - I2C_Type*
                      - 指向I2C控制器基地址的指针
                    * - udid
                      - const hpm_smbus_udid_t*
                      - 目标设备的 16 字节 UDID
                    * - new_address
                      - uint8_t
                      - 要分配的新 7 位从机地址

        - 返回值：

          - ``status_success``: 目标设备接受新地址（ACK 了 PEC）
          - 其它: 设备不存在或通信错误

地址池管理
""""""""""""""

  - ``hpm_smbus_arp_master_is_addr_used`` 查询指定地址是否已在地址池中。
  - ``hpm_smbus_arp_master_alloc_address`` 从地址池中分配一个未被占用的空闲地址。

      - ``hpm_smbus_arp_master_is_addr_used`` API原型：

        .. code-block:: c

              bool hpm_smbus_arp_master_is_addr_used(hpm_smbus_arp_master_ctx_t *ctx, uint8_t addr);

        - 返回值：

          - ``true``: 地址已被占用
          - ``false``: 地址空闲

      - ``hpm_smbus_arp_master_alloc_address`` API原型：

        .. code-block:: c

              hpm_stat_t hpm_smbus_arp_master_alloc_address(hpm_smbus_arp_master_ctx_t *ctx, uint8_t *addr);

        - 参数说明：

            .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ctx
                      - hpm_smbus_arp_master_ctx_t*
                      - ARP 主机上下文指针
                    * - addr
                      - uint8_t*
                      - 输出参数，接收分配到的空闲地址

        - 返回值：

          - ``status_success``: 成功分配到空闲地址
          - ``status_fail``: 地址池已耗尽

一键枚举
""""""""""

  - 调用 ``hpm_smbus_arp_master_enumerate`` 执行完整的 ARP 枚举流程。
    内部自动完成 Prepare to ARP → 循环 Get UDID + Assign Address。
    每发现并分配一个设备，通过回调函数通知上层。

      - ``hpm_smbus_arp_master_enumerate`` API原型：

        .. code-block:: c

              hpm_stat_t hpm_smbus_arp_master_enumerate(I2C_Type *ptr, hpm_smbus_arp_master_ctx_t *ctx, hpm_smbus_arp_callback_t callback, void *user_data, uint32_t timeout_ms);

        - 参数说明：

            .. list-table::
                    :header-rows: 1

                    * - 参数名
                      - 类型
                      - 描述
                    * - ptr
                      - I2C_Type*
                      - 指向I2C控制器基地址的指针
                    * - ctx
                      - hpm_smbus_arp_master_ctx_t*
                      - ARP 主机上下文指针
                    * - callback
                      - hpm_smbus_arp_callback_t
                      - 每发现一个设备时调用的回调函数，不需要时可传 NULL
                    * - user_data
                      - void*
                      - 传递给回调函数的用户数据指针
                    * - timeout_ms
                      - uint32_t
                      - 超时时间（毫秒），0 = 不限时

        - 回调函数原型：

        .. code-block:: c

              void callback(const hpm_smbus_udid_t *udid, uint8_t old_addr, uint8_t new_addr, void *user_data);

        - 返回值：

          - ``status_success``: 枚举完成
          - ``status_fail``: 地址池耗尽
          - ``status_timeout``: 超时时间到达时枚举尚未完成

      - **举例**: 枚举总线上的所有 ARP 设备并打印信息。

        .. code-block:: c

              /* 回调函数：每发现一个设备时调用 */
              void arp_callback(const hpm_smbus_udid_t *udid, uint8_t old_addr, uint8_t new_addr, void *user_data)
              {
                  (void)user_data;
                  printf("Device UDID=%02X%02X..., old=0x%02X -> new=0x%02X\n",
                         udid->data[0], udid->data[1], old_addr, new_addr);
              }

              void arp_example(void)
              {
                  hpm_smbus_arp_master_ctx_t arp_ctx;

                  /* 初始化I2C为主机模式，不做举例... */

                  /* 初始化 ARP 上下文（无已知固定设备） */
                  hpm_smbus_arp_master_init(&arp_ctx, NULL, 0);

                  /* 一键枚举，限定 5 秒超时 */
                  hpm_stat_t stat = hpm_smbus_arp_master_enumerate(TEST_SMBUS, &arp_ctx, arp_callback, NULL, 5000);
                  if (stat == status_timeout) {
                      printf("ARP enumeration timed out.\n");
                  } else if (stat != status_success) {
                      printf("ARP enumeration failed.\n");
                  }
              }

      - **手动枚举示例**: 使用底层 API 逐步控制流程，展示 ``init`` → ``prepare_to_arp`` → ``get_udid`` → ``is_addr_used`` / ``alloc_address`` → ``assign_address`` 的完整调用链。

        .. code-block:: c

              void arp_manual_example(void)
              {
                  hpm_smbus_arp_master_ctx_t arp_ctx;
                  hpm_smbus_udid_t udid;
                  uint8_t old_addr, new_addr;
                  hpm_stat_t stat;

                  /* 1. 初始化地址池 */
                  hpm_smbus_arp_master_init(&arp_ctx, NULL, 0);

                  /* 2. 广播 Prepare to ARP */
                  stat = hpm_smbus_arp_master_prepare_to_arp(TEST_SMBUS);
                  if (stat != status_success) {
                      printf("No ARP-capable devices.\n");
                      return;
                  }

                  /* 3. 循环枚举 */
                  while (1) {
                      /* 3a. 仲裁获取一个设备 */
                      stat = hpm_smbus_arp_master_get_udid(TEST_SMBUS, &udid, &old_addr);
                      if (stat != status_success) break;

                      /* 3b. 决定新地址 */
                      if (old_addr == 0xFF || hpm_smbus_arp_master_is_addr_used(&arp_ctx, old_addr)) {
                          hpm_smbus_arp_master_alloc_address(&arp_ctx, &new_addr);
                      } else {
                          new_addr = old_addr;
                      }

                      /* 3c. 分配地址 */
                      stat = hpm_smbus_arp_master_assign_address(TEST_SMBUS, &udid, new_addr);
                      if (stat != status_success) continue;

                      printf("Assigned: old=0x%02X -> new=0x%02X\n", old_addr, new_addr);
                  }
                  printf("Done.\n");
              }

