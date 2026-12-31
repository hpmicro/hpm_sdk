/*
 * Copyright (c) 2025-2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "e2p_emulation.h"
#include "hpm_nor_flash.h"

#define SIZEOF_EMULATION_HEADER (12)
#define SIZEOF_EMULATION_BLOCK (16)
#define SIZEOF_EMULATION_PING_PONG (2)

/* eeprom emulation handle */
static e2p_t hpm_e2p_emulation;
static nor_flash_config_t hpm_nor_cfg;
static uint32_t hpm_e2p_user_size;      /* user-requested emulated eeprom capacity in bytes
                                          (= config->eeprom_size); bound check for data_addr
                                          and data_addr + len in read/write */

/* Internal mirror of e2p_emu_xpi_attribute_config_t.block_size. Synced from
 * the attribute config by e2p_emulation_xpi_register_param() and consumed
 * by the read/write paths. Extern-declared in e2p_emulation.h — application
 * code should configure the block size via emu_config.block_size, not by
 * writing this variable directly. */
e2p_block_size_t hpm_e2p_block_size = E2P_BLOCK_SIZE_32;

/**
 * @brief eeprom xpi emulation device operations structure
 */
static e2p_device_ops_t hpm_e2p_xpi_device_ops = {
    .init = e2p_emulation_xpi_init,
    .deinit = NULL,
    .read = e2p_emulation_xpi_read,
    .write = e2p_emulation_xpi_write,
};

/**
 * @brief Flash read function for eeprom emulation
 * @param [in] buf Pointer to buffer to store read data
 * @param [in] addr Address to read from
 * @param [in] size Size of data to read
 * @retval status_success
 */
static hpm_stat_t flash_read(uint8_t *buf, uint32_t addr, uint32_t size)
{
    return nor_flash_read(&hpm_nor_cfg, buf, addr, size);
}

/**
 * @brief Flash write function for eeprom emulation
 * @param [in] buf Pointer to buffer containing data to write
 * @param [in] addr Address to write to
 * @param [in] size Size of data to write
 * @retval status_success
 */
static hpm_stat_t flash_write(const uint8_t *buf, uint32_t addr, uint32_t size)
{
    return nor_flash_write(&hpm_nor_cfg, buf, addr, size);
}

/**
 * @brief Flash erase function for eeprom emulation
 * @param [in] start_addr Start address to erase
 * @param [in] size Size of data to erase
 */
static hpm_stat_t flash_erase(uint32_t start_addr, uint32_t size)
{
    return nor_flash_erase(&hpm_nor_cfg, start_addr, size);
}

/**
 * @brief Enter critical section by disabling global interrupts
 */
static uint32_t eeprom_enter_critical(void)
{
    return disable_global_irq(CSR_MSTATUS_MIE_MASK);
}

/**
 * @brief Exit critical section by restoring global interrupts
 */
static void eeprom_exit_critical(uint32_t level)
{
    restore_global_irq(level);
}

/*
 * Validate parameters and bind eeprom xpi emulation ops to the device.
 *
 * Workflow:
 *   1. Validate input pointers (device, host_config, config).
 *   2. Fill nor_flash_config_t from host/attribute config and initialize the
 *      flash with interrupts disabled.
 *   3. Query total flash size from ROM API.
 *   4. Validate flash geometry: sector_size / flash_size non-zero,
 *      [start_sector, start_sector + sector_cnt) within flash,
 *      sector_cnt is even (ping-pong halves).
 *   5. Compute required_block_count and max_block_count (both measured in
 *      info-table entries per half-area) and validate that the requested
 *      eeprom size fits.
 *   6. Bind runtime context: fill hpm_e2p_emulation.config, set hpm_e2p_user_size,
 *      and attach device->ops.
 *
 * On any failure returns status_invalid_argument or status_fail before
 * mutating hpm_e2p_emulation / hpm_e2p_user_size / device->ops.
 */
hpm_stat_t e2p_emulation_xpi_register_param(hpm_eeprom_device_t *device)
{
    if (device == NULL) {
        return status_invalid_argument;
    }
    e2p_emu_xpi_host_config_t *host_config = device->host;
    e2p_emu_xpi_attribute_config_t *config = device->config;
    if ((host_config == NULL) || (config == NULL)) {
        return status_invalid_argument;
    }

    hpm_nor_cfg.xpi_base = host_config->base;
    hpm_nor_cfg.base_addr = config->flash_base_addr;
    hpm_nor_cfg.opt_header = config->opt_header;
    hpm_nor_cfg.opt0 = config->opt0;
    hpm_nor_cfg.opt1 = config->opt1;

    uint32_t level = eeprom_enter_critical();
    hpm_stat_t stat = nor_flash_init(&hpm_nor_cfg);
    eeprom_exit_critical(level);
    if (status_success != stat) {
        return status_fail;
    }

    uint32_t flash_size;
    rom_xpi_nor_get_property(host_config->base, &hpm_nor_cfg.nor_config, xpi_nor_property_total_size, &flash_size);
    if ((hpm_nor_cfg.sector_size == 0) || (flash_size == 0)) {
        return status_invalid_argument;
    }

    uint32_t total_sectors = flash_size / hpm_nor_cfg.sector_size;
    if ((config->start_sector >= total_sectors) ||
        (config->sector_cnt == 0) ||
        (config->start_sector + config->sector_cnt > total_sectors)) {
        return status_invalid_argument;
    }
    if ((config->sector_cnt % SIZEOF_EMULATION_PING_PONG) != 0) {
        return status_invalid_argument;
    }

    if (config->block_size == 0) {
        return status_invalid_argument;
    }

    uint32_t required_block_count = config->eeprom_size / config->block_size;
    uint32_t emulation_flash_size = config->sector_cnt * hpm_nor_cfg.sector_size;
    uint32_t emulation_max_block_count = (emulation_flash_size / SIZEOF_EMULATION_PING_PONG - SIZEOF_EMULATION_HEADER - SIZEOF_EMULATION_BLOCK) / (config->block_size + SIZEOF_EMULATION_BLOCK);
    if ((required_block_count == 0) ||
        (required_block_count > emulation_max_block_count)) {
        return status_invalid_argument;
    }

    hpm_e2p_emulation.config.erase_size = hpm_nor_cfg.sector_size;
    hpm_e2p_emulation.config.sector_cnt = config->sector_cnt;
    hpm_e2p_emulation.config.start_addr = config->start_sector * hpm_nor_cfg.sector_size + config->flash_base_addr;
    hpm_e2p_emulation.config.version = config->version; /* 'E' 'S' */
    hpm_e2p_emulation.config.flash_read = flash_read;
    hpm_e2p_emulation.config.flash_write = flash_write;
    hpm_e2p_emulation.config.flash_erase = flash_erase;

    hpm_e2p_user_size = config->eeprom_size;
    hpm_e2p_block_size = (e2p_block_size_t)config->block_size; /* sync global for read/write path */
    device->ops = &hpm_e2p_xpi_device_ops;

    return status_success;
}

/**
 * @brief Initialize eeprom xpi emulation device
 * @param [in] device Pointer to eeprom device structure
 * @retval status_success or status_fail if initialization fails
 */
hpm_stat_t e2p_emulation_xpi_init(hpm_eeprom_device_t *device)
{
    ARG_UNUSED(device);
    hpm_stat_t stat;

    uint32_t level = eeprom_enter_critical();
    stat = e2p_config(&hpm_e2p_emulation);
    eeprom_exit_critical(level);
    if (E2P_STATUS_OK != stat) {
        return status_fail;
    }

    return status_success;
}

/**
 * @brief Read data from eeprom xpi emulation device
 * @param [in] device Pointer to eeprom device structure
 * @param [in] data_addr Data address to read from
 * @param [in] len Length of data to read
 * @param [in] data Pointer to buffer to store read data
 * @retval status_success or status_fail if read fails
 */
hpm_stat_t e2p_emulation_xpi_read(hpm_eeprom_device_t *device, uint32_t data_addr, uint32_t len, uint8_t *data)
{
    ARG_UNUSED(device);

    /* eeprom logical address space: [0, hpm_e2p_user_size); the value
     * hpm_e2p_user_size itself acts as the one-past-end address.
     * data_addr must be a valid address and [data_addr, data_addr + len)
     * must lie inside the address space. */
    if ((data_addr >= hpm_e2p_user_size) || (len > hpm_e2p_user_size - data_addr)) {
        return status_fail; /* address out of range */
    }

    /* unwritten blocks are blank, fill 0xFF like a real eeprom */
    memset(data, 0xFF, len);

    uint8_t block_buf[E2P_BLOCK_SIZE_MAX];

    uint32_t off = 0;
    while (off < len) {
        uint32_t addr = data_addr + off;
        uint32_t block_id = addr / hpm_e2p_block_size;
        uint32_t block_off = addr % hpm_e2p_block_size;
        uint32_t chunk = hpm_e2p_block_size - block_off;
        if (chunk > len - off) {
            chunk = len - off;
        }

        memset(block_buf, 0xFF, hpm_e2p_block_size);
        hpm_stat_t stat = e2p_read(block_id, hpm_e2p_block_size, block_buf);
        if ((stat != E2P_STATUS_OK) && (stat != E2P_ERROR_NOT_FOUND)) {
            return status_fail;
        }
        memcpy(data + off, block_buf + block_off, chunk);
        off += chunk;
    }

    return status_success;
}

/**
 * @brief Write data to eeprom xpi emulation device
 * @param [in] device Pointer to eeprom device structure
 * @param [in] data_addr Data address to write to
 * @param [in] len Length of data to write
 * @param [in] data Pointer to buffer containing data to write
 * @retval status_success or status_fail if write fails
 */
hpm_stat_t e2p_emulation_xpi_write(hpm_eeprom_device_t *device, uint32_t data_addr, uint32_t len, uint8_t *data)
{
    ARG_UNUSED(device);

    /* eeprom logical address space: [0, hpm_e2p_user_size); see _read for details. */
    if ((data_addr >= hpm_e2p_user_size) || (len > hpm_e2p_user_size - data_addr)) {
        return status_fail; /* address out of range */
    }

    uint8_t block_buf[E2P_BLOCK_SIZE_MAX];

    uint32_t off = 0;
    while (off < len) {
        uint32_t addr = data_addr + off;
        uint32_t block_id = addr / hpm_e2p_block_size;
        uint32_t block_off = addr % hpm_e2p_block_size;
        uint32_t chunk = hpm_e2p_block_size - block_off;
        if (chunk > len - off) {
            chunk = len - off;
        }

        /* read-modify-write the full block so bytes outside the chunk survive */
        memset(block_buf, 0xFF, hpm_e2p_block_size);
        hpm_stat_t stat = e2p_read(block_id, hpm_e2p_block_size, block_buf);
        if ((stat != E2P_STATUS_OK) && (stat != E2P_ERROR_NOT_FOUND)) {
            return status_fail;
        }

        bool changed = false;
        for (uint32_t i = 0; i < chunk; i++) {
            if (block_buf[block_off + i] != data[off + i]) {
                block_buf[block_off + i] = data[off + i];
                changed = true;
            }
        }

#if E2P_NO_WRITE_IF_VALUE_MATCHES_EN
        /* no-write-on-value-match on (default): skip the flash write when nothing changed.
         * R-M-W still happens (e2p_read + per-byte merge in block_buf);
         * only the trailing e2p_write is skipped when the value already matches. */
        if (changed) {
            if (e2p_write(block_id, hpm_e2p_block_size, block_buf) != E2P_STATUS_OK) {
                return status_fail;
            }
        }
#else
        /* E2P_NO_WRITE_IF_VALUE_MATCHES_EN=0: always write back the merged block. */
        if (e2p_write(block_id, hpm_e2p_block_size, block_buf) != E2P_STATUS_OK) {
            return status_fail;
        }
#endif
        off += chunk;
    }

    return status_success;
}

