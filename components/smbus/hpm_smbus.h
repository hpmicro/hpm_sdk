/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#ifndef HPM_SMBUS_H
#define HPM_SMBUS_H

#include "hpm_common.h"
#include "hpm_soc_feature.h"
#include "hpm_i2c_drv.h"

/**
 * @brief SMBUS status
 */
enum {
    status_smbus_arp_no_device = MAKE_STATUS(status_group_smbus, 1),
};

/**
 * @brief SMBus AC specification timing constants (per SMBus 2.0 spec Table 1)
 *
 * @note These are defined in microseconds for use with cycle-counter-based timeout detection.
 *       The host should convert to CPU cycles using the core frequency.
 *
 * @defgroup smbus_ac_timing SMBus AC timing constants
 * @{
 */
#define HPM_SMBUS_T_TIMEOUT_MIN_US    (25000U)  /**< T_TIMEOUT min  = 25 ms, per SMBus 2.0 spec Note 2 */
#define HPM_SMBUS_T_TIMEOUT_MAX_US    (35000U)  /**< T_TIMEOUT max  = 35 ms, per SMBus 2.0 spec Note 2 */
#define HPM_SMBUS_T_LOW_SEXT_MAX_US   (25000U)  /**< T_LOW:SEXT max = 25 ms, slave cumulative clock low extend */
#define HPM_SMBUS_T_LOW_MEXT_MAX_US   (10000U)  /**< T_LOW:MEXT max = 10 ms, master cumulative clock low extend */
/** @} */

#ifndef HPM_SMBUS_DEFAULT_RETRY_COUNT
#define HPM_SMBUS_DEFAULT_RETRY_COUNT (5000U)    /**< Default poll retry count for SMBus slave operations */
#endif

/** @brief SMBus ARP default address per SMBus 2.0 spec */
#define HPM_SMBUS_ARP_ADDRESS (0x61U)

/** @brief ARP command codes (general commands, to ARP address 0x61) */
#define HPM_SMBUS_ARP_CMD_PREPARE_TO_ARP    (0x01U)
#define HPM_SMBUS_ARP_CMD_RESET_DEVICE      (0x02U)
#define HPM_SMBUS_ARP_CMD_GET_UDID          (0x03U)
#define HPM_SMBUS_ARP_CMD_ASSIGN_ADDRESS    (0x04U)

/** @brief ARP directed command codes — target slave address encoded in command byte */
#define HPM_SMBUS_ARP_CMD_DIR_GET_UDID(addr)   ((uint8_t)(((addr) << 1) | 0x01U))
#define HPM_SMBUS_ARP_CMD_DIR_RESET(addr)      ((uint8_t)((addr) << 1))

/** @brief Get UDID (general) returns 17 bytes (16B UDID + 1B address) */
#define HPM_SMBUS_ARP_UDID_BLOCK_SIZE       (17U)

/** @brief 128-bit Unique Device Identifier */
typedef struct {
    uint8_t data[16];          /**< UDID bytes, MSB first (data[0]=Byte 15, data[15]=Byte 0) */
} hpm_smbus_udid_t;

/** @brief Address pool: 128-bit bitmap, bit[i]=1 means address i is used */
typedef struct {
    uint32_t bitmap[4];
} hpm_smbus_addr_pool_t;

/** @brief ARP Master context (state and Used Address Pool) */
typedef struct {
    hpm_smbus_addr_pool_t used_pool;  /**< Tracks which slave addresses are already in use */
} hpm_smbus_arp_master_ctx_t;

/** @brief Callback for reporting each discovered device during enumeration */
typedef void (*hpm_smbus_arp_callback_t)(const hpm_smbus_udid_t *udid,
                                          uint8_t old_addr, uint8_t new_addr,
                                          void *user_data);


#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief SMbus master write data
 *
 * @details write data at slave mode
 *
 * @param [in] ptr I2C base address
 * @param [in] slave_address SMbus slave address
 * @param [in] data byte to be written
 * @retval hpm_stat_t: status_success if writing is completed without any error
 */
hpm_stat_t hpm_smbus_master_write_byte(I2C_Type *ptr, uint8_t slave_address,
                                       uint8_t data);

/**
 * @brief SMbus master read byte from certain slave device
 *
 * @details Read byte from SMbus device
 *
 * @param [in] ptr I2C base address
 * @param [in] slave_address SMbus slave address
 * @param [out] data pointer of the byte read from device
 * @retval hpm_stat_t: status_success if reading is completed without any error
 */
hpm_stat_t hpm_smbus_master_read_byte(I2C_Type *ptr, uint8_t slave_address,
                                      uint8_t *data);

/**
 * @brief SMbus master write byte to certain slave device in command code
 *
 * @details write byte to SMbus device in command code
 *
 * @param [in] ptr I2C base address
 * @param [in] slave_address SMbus slave address
 * @param [in] command command code
 * @param [in] data byte to be written
 * @retval hpm_stat_t: status_success if writing is completed without any error
 */
hpm_stat_t hpm_smbus_master_write_byte_in_command(I2C_Type *ptr, uint8_t slave_address,
                                                  uint8_t command, uint8_t data);

/**
 * @brief SMbus master write word(16bits) to certain slave device in command code
 *
 * @details write word(16bits) to SMbus device in command code
 *
 * @param [in] ptr I2C base address
 * @param [in] slave_address SMbus slave address
 * @param [in] command command code
 * @param [in] data word to be written
 * @retval hpm_stat_t: status_success if writing is completed without any error
 */
hpm_stat_t hpm_smbus_master_write_word_in_command(I2C_Type *ptr, uint8_t slave_address,
                                                  uint8_t command,  uint16_t data);

/**
 * @brief SMbus master read byte from certain slave device in command code
 *
 * @details read byte from SMbus device in command code
 *
 * @param [in] ptr I2C base address
 * @param [in] slave_address SMbus slave address
 * @param [in] command command code
 * @param [out] data byte to be read
 * @retval hpm_stat_t: status_success if reading is completed without any error
 */
hpm_stat_t hpm_smbus_master_read_byte_in_command(I2C_Type *ptr, uint8_t slave_address,
                                                 uint8_t command, uint8_t *data);

/**
 * @brief SMbus master read word(16bits) from certain slave device in command code
 *
 * @details read word from SMbus device in command code
 *
 * @param [in] ptr I2C base address
 * @param [in] slave_address SMbus slave address
 * @param [in] command command code
 * @param [out] data word to be read
 * @retval hpm_stat_t: status_success if reading is completed without any error
 */
hpm_stat_t hpm_smbus_master_read_word_in_command(I2C_Type *ptr, uint8_t slave_address,
                                                 uint8_t command, uint16_t *data);

/**
 * @brief SMbus master block write to certain slave device in command code
 *
 * @details block write to SMbus device in command code
 * @note size must not exceed I2C_SOC_TRANSFER_COUNT_MAX
 *
 * @param [in] ptr I2C base address
 * @param [in] slave_address SMbus slave address
 * @param [in] command command code
 * @param [in] data pointer to the data buffer to transmit to the device
 * @param [in] size size of data to be sent in bytes
 * @retval hpm_stat_t: status_success if writing is completed without any error
 */
hpm_stat_t hpm_smbus_master_write_block_in_command(I2C_Type *ptr, uint8_t slave_address,
                                                   uint8_t command, uint8_t *data, uint32_t size);

/**
 * @brief SMbus master block read from certain slave device in command code
 *
 * @details block read from SMbus device in command code.
 *          The actual data length is determined by the first byte returned by the slave device.
 *          This is especially useful for variable-length responses such as MFR_ID, MFR_MODEL, etc.
 * @note size is the capacity of the data buffer, not the expected data length.
 *       The actual number of bytes read will be returned via actual_len.
 *       size should not be greater than (I2C_SOC_TRANSFER_COUNT_MAX - 5)
 *
 * @param [in] ptr I2C base address
 * @param [in] slave_address SMbus slave address
 * @param [in] command command code
 * @param [out] data pointer of the buffer to store data read from device
 * @param [in] size capacity of the data buffer in bytes
 * @param [out] actual_len pointer to store the actual number of bytes read from slave,
 *                         can be NULL if not needed
 * @retval hpm_stat_t: status_success if reading is completed without any error
 */
hpm_stat_t hpm_smbus_master_read_block_in_command(I2C_Type *ptr, uint8_t slave_address,
                                                  uint8_t command, uint8_t *data,
                                                  uint32_t size, uint32_t *actual_len);

/**
 * @brief SMbus master write data to certain slave device
 *
 * @details Write data to SMbus device
 * @note size must not exceed I2C_SOC_TRANSFER_COUNT_MAX
 *
 * @param [in] ptr I2C base address
 * @param [in] slave_address SMbus slave address
 * @param [in] data pointer of the data to be sent
 * @param [in] size size of data to be sent in bytes
 * @retval hpm_stat_t: status_success if writing is completed without any error
 */
hpm_stat_t hpm_smbus_master_write(I2C_Type *ptr, uint8_t slave_address,
                                  uint8_t *data, uint32_t size);

/**
 * @brief SMbus master read data from certain slave device
 *
 * @details Read data from SMbus device
 * @note size must not exceed I2C_SOC_TRANSFER_COUNT_MAX
 *
 * @param [in] ptr I2C base address
 * @param [in] slave_address SMbus slave address
 * @param [out] data pointer of the buffer to store data read from device
 * @param [in] size size of data to be read in bytes
 * @retval hpm_stat_t: status_success if reading is completed without any error
 */
hpm_stat_t hpm_smbus_master_read(I2C_Type *ptr, uint8_t slave_address,
                                 uint8_t *data, uint32_t size);

/**
 * @brief SMbus slave write data
 *
 * @details Write data at SMbus slave mode.
 * @note size must not exceed I2C_SOC_TRANSFER_COUNT_MAX
 *
 * @param [in] ptr I2C base address
 * @param [in] data pointer of the buffer to store data sent from device
 * @param [in] size size of data to be sent in bytes
 * @retval hpm_stat_t status_success if writing is completed without any error
 */
hpm_stat_t hpm_smbus_slave_write(I2C_Type *ptr, uint8_t *data, uint32_t size);

/**
 * @brief SMbus slave read data
 *
 * @details Read data at SMbus slave mode
 * @note size must not exceed I2C_SOC_TRANSFER_COUNT_MAX
 *
 * @param [in] ptr I2C base address
 * @param [out] data pointer of the buffer to store data read from device
 * @param [in] size size of data to be read in bytes
 * @retval hpm_stat_t: status_success if reading is completed without any error
 */
hpm_stat_t hpm_smbus_slave_read(I2C_Type *ptr, uint8_t *data, uint32_t size);

/**
 * @brief SMBus master Quick Command (no data, no PEC)
 *
 * @details Quick Command is the simplest SMBus protocol — only the slave address
 *          and R/W# bit are transmitted. The R/W# bit itself is the command.
 *          Typical usage: R/W#=0 to turn a device on / exit low-power,
 *          R/W#=1 to turn a device off / enter standby.
 *          Per SMBus 2.0 spec section 5.5.1.
 *
 * @param [in] ptr I2C base address
 * @param [in] slave_address SMbus slave address
 * @param [in] read true = read direction (R/W#=1), false = write direction (R/W#=0)
 * @retval status_success if slave ACKed the address
 * @retval status_i2c_no_addr_hit if no slave responded
 */
hpm_stat_t hpm_smbus_master_quick_command(I2C_Type *ptr, uint8_t slave_address, bool read);

/**
 * @brief SMBus slave wait for Quick Command
 *
 * @details Blocks until the slave's address is hit on the bus, then reports
 *          the R/W# direction. Intended for slave devices responding to
 *          Quick Command (no data bytes follow).
 *          Per SMBus 2.0 spec section 5.5.1.
 *
 * @param [in] ptr I2C base address (already initialized in slave mode)
 * @param [out] read pointer to receive R/W# direction (true=Rd, false=Wr),
 *                  can be NULL if direction is not needed
 * @retval status_success address hit and direction captured
 * @retval status_timeout no address hit within reasonable time
 */
hpm_stat_t hpm_smbus_slave_quick_command(I2C_Type *ptr, bool *read);

#if defined(HPM_IP_FEATURE_I2C_SUPPORT_RESET) && (HPM_IP_FEATURE_I2C_SUPPORT_RESET == 1)
/**
 * @brief SMBus master SCL low timeout detection and bus reset
 *
 * @details Monitors the SCL line state using the CPU mcycle counter for precise timing.
 *          If SCL remains low longer than T_LOW:SEXT (25 ms per SMBus 2.0 spec Table 1),
 *          the master issues a STOP condition to abort the transaction and release the bus,
 *          per SMBus 2.0 spec section 3.1.1.3.
 *
 *          Internally uses clock_get_core_clock_ticks_per_us() and hpm_csr_get_core_mcycle()
 *          for hardware-accurate cycle-based timeout measurement.
 *
 * @param [in] ptr I2C base address
 * @retval status_success SCL is not stuck low (no timeout).
 * @retval status_timeout SCL held low > 25 ms — bus has been reset via STOP.
 */
hpm_stat_t hpm_smbus_master_scl_timeout_reset(I2C_Type *ptr);
#endif


/**
 * @brief SMBus master Process Call
 *
 * @details SMBus Process Call protocol — sends command + 2-byte data (Write Word),
 *          then issues a Repeated START and reads back 2-byte data (Read Word)
 *          in a single transaction without an intervening STOP.
 *          PEC is calculated across all bytes: address+W, command, tx_data[2],
 *          address+R, rx_data[2].
 *
 *          Frame (with PEC):
 *          S | Addr+W | A | Cmd | A | DataLow | A | DataHigh | A |
 *          Sr | Addr+R | A | DataLow | A | DataHigh | A | PEC | NA | P
 *
 * @param [in] ptr I2C base address
 * @param [in] slave_address SMbus slave address
 * @param [in] command command code
 * @param [in] tx_data 16-bit data to send to slave
 * @param [out] rx_data pointer to store 16-bit data received from slave
 * @retval status_success if Process Call is completed without any error
 * @retval status_fail PEC mismatch or communication error
 */
hpm_stat_t hpm_smbus_master_process_call(I2C_Type *ptr, uint8_t slave_address,
                                          uint8_t command, uint16_t tx_data, uint16_t *rx_data);

/**
 * @brief SMBus slave Process Call
 *
 * @details Handles the slave side of the SMBus Process Call protocol.
 *          Blocks waiting for the master's write phase (Addr+W + Command + 2 data bytes),
 *          then blocks waiting for the master's read phase (Repeated START + Addr+R)
 *          and transmits 2 data bytes + PEC back to the master.
 *
 *          Slave-side frame (with PEC):
 *          S | Addr+W | A | Cmd | A | DataLow | A | DataHigh | A |
 *          Sr | Addr+R | A | DataLow | A | DataHigh | A | PEC | NA | P
 *
 * @param [in] ptr I2C base address (already initialized in slave mode)
 * @param [out] command pointer to store the command code received from master
 * @param [out] in_data pointer to store the 16-bit data received from master
 * @param [in] out_data 16-bit data to send back to master as the Process Call result
 * @retval status_success Process Call completed successfully
 * @retval status_fail PEC mismatch or communication error
 * @retval status_timeout master did not address this slave within timeout
 */
hpm_stat_t hpm_smbus_slave_process_call(I2C_Type *ptr, uint8_t *command,
                                         uint16_t *in_data, uint16_t out_data);


/**
 * @brief Initialize ARP Master context and address pool
 *
 * @param [in,out] ctx ARP Master context
 * @param [in] fixed_addrs array of known fixed slave addresses on the bus
 * @param [in] fixed_count number of addresses in fixed_addrs array
 */
void hpm_smbus_arp_master_init(hpm_smbus_arp_master_ctx_t *ctx,
                                const uint8_t *fixed_addrs, uint8_t fixed_count);

/**
 * @brief Send Prepare to ARP command (broadcast to 0x61)
 *
 * @param [in] ptr I2C base address
 * @retval status_success at least one ARP-capable device ACKed
 * @retval other no ARP-capable device detected
 */
hpm_stat_t hpm_smbus_arp_master_prepare_to_arp(I2C_Type *ptr);

/**
 * @brief Get UDID (General) — arbitrate one device's UDID from the bus
 *
 * @param [in] ptr I2C base address
 * @param [out] udid 16-byte UDID of the arbitrated device
 * @param [out] device_addr current slave address of the device (0xFF if invalid)
 * @retval status_success one device's UDID captured
 * @retval other no device with AR=0 responded
 */
hpm_stat_t hpm_smbus_arp_master_get_udid(I2C_Type *ptr,
                                          hpm_smbus_udid_t *udid, uint8_t *device_addr);

/**
 * @brief Assign Address — assign a new slave address to a specific device
 *
 * @param [in] ptr I2C base address
 * @param [in] udid 16-byte UDID of the target device
 * @param [in] new_address new 7-bit slave address to assign
 * @retval status_success device accepted the new address (ACKed PEC)
 * @retval other device not present or communication error
 */
hpm_stat_t hpm_smbus_arp_master_assign_address(I2C_Type *ptr,
                                                const hpm_smbus_udid_t *udid, uint8_t new_address);

/**
 * @brief Convenience: full ARP enumeration
 *
 * @details Runs Prepare to ARP → loop Get UDID + Assign Address → complete.
 *          Calls @p callback for each device successfully assigned an address.
 *          Stops early if @p timeout_ms is exceeded.
 *
 * @param [in] ptr I2C base address
 * @param [in,out] ctx ARP Master context
 * @param [in] callback called for each enumerated device, can be NULL
 * @param [in] user_data opaque pointer passed to callback
 * @param [in] timeout_ms timeout in milliseconds, 0 = no timeout
 * @retval status_success enumeration completed
 * @retval status_timeout timeout expired before enumeration finished
 */
hpm_stat_t hpm_smbus_arp_master_enumerate(I2C_Type *ptr,
                                           hpm_smbus_arp_master_ctx_t *ctx,
                                           hpm_smbus_arp_callback_t callback,
                                           void *user_data,
                                           uint32_t timeout_ms);

/**
 * @brief Check if an address is already in the Used Address Pool
 */
bool hpm_smbus_arp_master_is_addr_used(hpm_smbus_arp_master_ctx_t *ctx, uint8_t addr);

/**
 * @brief Allocate a free address not in the Used Address Pool
 *
 * @retval status_success a free address was found and written to @p addr
 * @retval status_fail all addresses are exhausted
 */
hpm_stat_t hpm_smbus_arp_master_alloc_address(hpm_smbus_arp_master_ctx_t *ctx, uint8_t *addr);

/** @} */

#ifdef __cplusplus
}
#endif

#endif


