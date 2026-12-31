/*
 * Copyright (c) 2025, 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include <stdio.h>
#include "board.h"
#include "eeprom_hal.h"
#include "e2p_emulation.h"

#define BOARD_APP_EEPROM_SIZE         2048 /* emulated eeprom capacity in bytes */

/*
 * eeprom emulation area placement in flash.
 *   total sectors  = 1 MB / 4 KB = 256
 *   half of flash  = 256 / 2     = 128
 *   reserved area  = 32 sectors  * 4 KB = 128 KB
 *
 * IMPORTANT: The default start (sector 128, halfway) assumes the application
 * code lives in the lower half of flash. If your code is XIP from the SAME
 * flash that backs this emulation area, you MUST recompute
 * BOARD_APP_START_SECTOR yourself:
 *   1. Inspect the linker map (.map file) for the highest address used by
 *      .text / .rodata / .data (and the .nor_cfg_option / .isr_vector if
 *      applicable).
 *   2. Add at least 1 sector of padding.
 * The eeprom emulation will erase sectors on flush — overlapping with the
 * running image will brick the firmware.
 */
#define BOARD_APP_START_SECTOR    (128)  /* halfway through 1 MB flash */
#define BOARD_APP_SECTOR_CNT      (32)   /* 32 * 4 KB = 128 KB reserved */

#define BUFFER_SIZE 256

#define RUN_EXAMPLE(example_func, example_name) \
    do { \
        printf("\n--- Running Example: %s ---\n", example_name); \
        if (example_func(device)) { \
            printf("--- [PASS] %s ---\n", example_name); \
        } else { \
            printf("--- [FAIL] %s ---\n", example_name); \
            all_tests_passed = false; \
        } \
    } while (0)

static void fill_random_data(uint8_t *buffer, uint32_t len)
{
    for (uint32_t i = 0; i < len; i++) {
        buffer[i] = rand() % 256;
    }
}

static bool verify_data(hpm_eeprom_device_t *device, uint32_t addr, const uint8_t *expected_data, uint32_t len, const char *sub_example_name)
{
    uint8_t read_buf[BUFFER_SIZE];
    if (len > BUFFER_SIZE) {
        printf("ERROR: Verification length %u exceeds buffer size %d\n", len, BUFFER_SIZE);
        return false;
    }

    memset(read_buf, 0, len);
    hpm_stat_t status = hpm_eeprom_read_block(device, addr, len, read_buf);
    if (status != status_success) {
        printf("[FAIL] %s: Read operation failed.\n", sub_example_name);
        return false;
    }

    if (memcmp(expected_data, read_buf, len) != 0) {
        printf("[FAIL] %s: Data mismatch!\n", sub_example_name);
        return false;
    }

    printf("[PASS] %s: Data verified successfully.\n", sub_example_name);
    return true;
}

bool basic_io_example(hpm_eeprom_device_t *device)
{
    uint8_t write_buf[32];

    printf("Testing single byte write at a known-good address (e.g., 0x42)...\n");
    write_buf[0] = rand() % 256;
    hpm_eeprom_write_block(device, 0x42, 1, &write_buf[0]);
    if (!verify_data(device, 0x42, &write_buf[0], 1, "Single Byte I/O")) {
        return false;
    }

    printf("Testing a small, non-aligned write...\n");
    fill_random_data(write_buf, 7);
    hpm_eeprom_write_block(device, 5, 7, write_buf);
    if (!verify_data(device, 5, write_buf, 7, "Small Non-aligned Write")) {
        return false;
    }

    return true;
}

bool large_block_io_example(hpm_eeprom_device_t *device)
{
    uint8_t write_buf[BUFFER_SIZE];
    uint32_t write_len = 150;
    uint32_t test_addr = 10;

    fill_random_data(write_buf, write_len);
    printf("Writing a large block (%u bytes) from a non-aligned address (0x%X)...\n", write_len, test_addr);

    hpm_stat_t status = hpm_eeprom_write_block(device, test_addr, write_len, write_buf);
    if (status != status_success) {
        printf("[FAIL] Large block write operation failed.\n");
        return false;
    }

    return verify_data(device, test_addr, write_buf, write_len, "Large Block Verification");
}

bool single_byte_write_batch_read_example(hpm_eeprom_device_t *device)
{
    uint8_t write_buf[16];
    uint8_t read_buf[16];
    uint32_t test_addr = 0;
    uint32_t write_cnt = 8;

    fill_random_data(write_buf, write_cnt);
    printf("Writing %u bytes one byte at a time to 0x%02X..0x%02X...\n",
           write_cnt, test_addr, test_addr + write_cnt - 1);

    for (uint32_t i = 0; i < write_cnt; i++) {
        hpm_stat_t status = hpm_eeprom_write_block(device, test_addr + i, 1, &write_buf[i]);
        if (status != status_success) {
            printf("[FAIL] Single-byte write at address 0x%02X failed.\n", test_addr + i);
            return false;
        }
    }

    printf("Reading back all %u bytes in one batch read...\n", write_cnt);
    memset(read_buf, 0, sizeof(read_buf));
    hpm_stat_t status = hpm_eeprom_read_block(device, test_addr, write_cnt, read_buf);
    if (status != status_success) {
        printf("[FAIL] Batch read operation failed.\n");
        return false;
    }

    for (uint32_t i = 0; i < write_cnt; i++) {
        if (read_buf[i] != write_buf[i]) {
            printf("[FAIL] Byte at 0x%02X: expected 0x%02X, got 0x%02X\n",
                   test_addr + i, write_buf[i], read_buf[i]);
            return false;
        }
    }

    printf("[PASS] Single-byte sequential write + batch read verified successfully.\n");
    return true;
}

int main(void)
{
    board_init();
    hpm_stat_t status;
    bool all_tests_passed = true;

    e2p_emu_xpi_host_config_t emu_host = {
        .base = BOARD_APP_XPI_NOR_XPI_BASE,
    };

    e2p_emu_xpi_attribute_config_t emu_config = {
        .flash_base_addr = BOARD_FLASH_BASE_ADDRESS,
        .version = 0x4553,
        .opt_header = BOARD_APP_XPI_NOR_CFG_OPT_HDR,
        .opt0 = BOARD_APP_XPI_NOR_CFG_OPT_OPT0,
        .opt1 = BOARD_APP_XPI_NOR_CFG_OPT_OPT1,
        .start_sector = BOARD_APP_START_SECTOR,
        .sector_cnt = BOARD_APP_SECTOR_CNT,
        .block_size = E2P_BLOCK_SIZE_32,
        .eeprom_size = BOARD_APP_EEPROM_SIZE,
    };

    hpm_eeprom_device_t e2p_temp = {
        .host = &emu_host,
        .flag = EEPROM_FLAG_EMULATION_XPI,
        .config = &emu_config,
    };

    status = e2p_emulation_xpi_register_param(&e2p_temp);
    if (status != status_success) {
        printf("eeprom emulation get config failed!\n");
        return 0;
    }

    printf("EEPROM HAL sample test start.\n");

    char device_name[] = {"e2p_test"};

    status = hpm_eeprom_register(&e2p_temp, device_name);
    if (status != status_success) {
        printf("eeprom device register failed!\n");
        while (1) {
        }
    }

    hpm_eeprom_device_t *device = hpm_eeprom_find(device_name);
    hpm_eeprom_init(device);

    RUN_EXAMPLE(basic_io_example, "Basic I/O (Small Writes)");
    RUN_EXAMPLE(large_block_io_example, "Large Block, Multi-Page, Non-Aligned I/O");
    RUN_EXAMPLE(single_byte_write_batch_read_example, "Single-Byte Write + Batch Read");

    if (all_tests_passed) {
        printf("Result: ALL TESTS PASSED!\n");
    } else {
        printf("Result: SOME TESTS FAILED!\n");
    }

    printf("EEPROM HAL sample test done.\n");

    while (1) {
    }
}
