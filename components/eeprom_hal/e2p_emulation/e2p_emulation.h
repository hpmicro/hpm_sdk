/*
 * Copyright (c) 2025-2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#ifndef _E2P_EMULATION_H
#define _E2P_EMULATION_H

#ifdef __cplusplus
extern "C" {
#endif

#include "board.h"
#include "hpm_romapi.h"
#include "eeprom_emulation.h"
#include "eeprom_device.h"

/**
 * @brief eeprom emulation block size options
 *
 * Each logical eeprom block occupies hpm_e2p_block_size bytes of data plus
 * one e2p_block_t (16 bytes) of info descriptor in flash. Larger block_size
 * reduces info overhead but increases wasted space on partial writes.
 */
typedef enum {
    E2P_BLOCK_SIZE_1  = 1,
    E2P_BLOCK_SIZE_8  = 8,
    E2P_BLOCK_SIZE_16 = 16,
    E2P_BLOCK_SIZE_32 = 32,
    E2P_BLOCK_SIZE_64 = 64,
} e2p_block_size_t;

/** Largest supported block size, for sizing local scratch buffers. */
#define E2P_BLOCK_SIZE_MAX  E2P_BLOCK_SIZE_64

/**
 * @brief eeprom emulation block size (bytes per block)
 *
 * Internal copy synced from e2p_emu_xpi_attribute_config_t.block_size inside
 * e2p_emulation_xpi_register_param(). Application code should set the block
 * size via the attribute config, not by writing to this variable directly.
 */
extern e2p_block_size_t hpm_e2p_block_size;

/**
 * @brief eeprom emulation xpi board configuration structure
 */
typedef struct {
    XPI_Type *base; /* xpi base */
} e2p_emu_xpi_host_config_t;

/**
 * @brief eeprom emulation xpi flash configuration structure
 */
typedef struct {
    uint32_t flash_base_addr; /* flash base address */
    uint32_t version;        /* version 'E''S' */
    uint32_t opt_header;    /* option header */
    uint32_t opt0;       /* option0 */
    uint32_t opt1;      /* option1 */
    uint32_t start_sector;    /* eeprom emulation start address */
    uint32_t sector_cnt;      /* eeprom emulation sector count */
    uint32_t block_size;      /* eeprom emulation block size */
    uint32_t eeprom_size;     /* eeprom emulation size */
} e2p_emu_xpi_attribute_config_t;

/* Feature macro: enable/disable the no-write-on-value-match on all e2p drivers
 * (e2p emulation + SPI/I2C device). Set to 0 to force every write through
 * (emulation: even if the merged block is byte-identical; SPI/I2C: skip
 * the read-and-compare pre-check). Default 1 (no-write-on-value-match enabled). */
#ifndef E2P_NO_WRITE_IF_VALUE_MATCHES_EN
#define E2P_NO_WRITE_IF_VALUE_MATCHES_EN 1
#endif

/**
 * @brief Register eeprom xpi emulation device parameter to device structure
 * @param [in] device Pointer to eeprom device structure (must not be NULL)
 * @retval status_success Parameters valid, device bound
 * @retval status_fail Flash initialization failed
 * @retval status_invalid_argument Any input pointer NULL or parameter out of range
 */
hpm_stat_t e2p_emulation_xpi_register_param(hpm_eeprom_device_t *device);

/**
 * @brief Initialize eeprom xpi emulation device
 * @param [in] device Pointer to eeprom device structure
 * @retval status_success or status_fail if initialization fails
 */
hpm_stat_t e2p_emulation_xpi_init(hpm_eeprom_device_t *device);

/**
 * @brief Read data from eeprom xpi emulation device
 * @param [in] device Pointer to eeprom device structure
 * @param [in] data_addr Data address to read from
 * @param [in] len Length of data to read
 * @param [in] data Pointer to buffer to store read data
 * @retval status_success or status_fail if read fails
 */
hpm_stat_t e2p_emulation_xpi_read(hpm_eeprom_device_t *device, uint32_t data_addr, uint32_t len, uint8_t *data);

/**
 * @brief Write data to eeprom xpi emulation device
 * @param [in] device Pointer to eeprom device structure
 * @param [in] data_addr Data address to write to
 * @param [in] len Length of data to write
 * @param [in] data Pointer to buffer containing data to write
 * @retval status_success or status_fail if write fails
 */
hpm_stat_t e2p_emulation_xpi_write(hpm_eeprom_device_t *device, uint32_t data_addr, uint32_t len, uint8_t *data);

#ifdef __cplusplus
}
#endif

#endif