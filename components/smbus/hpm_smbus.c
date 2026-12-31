/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include "hpm_smbus.h"
#include "hpm_clock_drv.h"
#include "hpm_csr_drv.h"

#ifndef HPM_SMBUS_TRANSFER_COUNT_MAX
#define HPM_SMBUS_TRANSFER_COUNT_MAX    (300U)
#endif

#ifndef HPM_SMBUS_RESET_SCL_CLK_COUNT
#define HPM_SMBUS_RESET_SCL_CLK_COUNT    (9U)
#endif

static uint8_t hpm_smbus_pec_crc8(uint8_t *data, uint32_t len);


hpm_stat_t hpm_smbus_master_write_byte(I2C_Type *ptr, uint8_t slave_address, uint8_t data)
{
    hpm_stat_t stat;
    uint8_t buf[3];
    /* addr + rw bit*/
    buf[0] = (slave_address << 1);
    buf[1] = data;
    buf[2] = hpm_smbus_pec_crc8(buf, 2);
    stat = i2c_master_transfer(ptr, (const uint16_t)slave_address, &buf[1], sizeof(buf) - 1, I2C_WR | I2C_WRITE_CHECK_ACK);
    return stat;
}

hpm_stat_t hpm_smbus_master_read_byte(I2C_Type *ptr, uint8_t slave_address, uint8_t *data)
{
    uint8_t buf[3];
    hpm_stat_t stat;
    uint8_t pec;
    /* addr + rw bit*/
    buf[0] = (slave_address << 1) + 1;
    stat = i2c_master_read(ptr, (const uint16_t)slave_address, &buf[1], sizeof(buf) - 1);
    if (stat == status_success) {
        pec = hpm_smbus_pec_crc8(buf, sizeof(buf) - 1);
        if (pec == buf[2]) {
            *data = buf[1];
        } else {
            stat = status_fail;
        }
    }
    return stat;
}

hpm_stat_t hpm_smbus_master_write_byte_in_command(I2C_Type *ptr, uint8_t slave_address, uint8_t command, uint8_t data)
{
    hpm_stat_t stat;
    uint8_t buf[4];
    /* addr + rw bit*/
    buf[0] = (slave_address << 1);
    buf[1] = command;
    buf[2] = data;
    buf[3] = hpm_smbus_pec_crc8(buf, sizeof(buf) - 1);
    stat = i2c_master_transfer(ptr, (const uint16_t)slave_address, &buf[1], sizeof(buf) - 1, I2C_WR | I2C_WRITE_CHECK_ACK);
    return stat;
}

hpm_stat_t hpm_smbus_master_write_word_in_command(I2C_Type *ptr, uint8_t slave_address, uint8_t command, uint16_t data)
{
    hpm_stat_t stat;
    uint8_t buf[5];
    /* addr + rw bit*/
    buf[0] = (slave_address << 1);
    buf[1] = command;
    *(uint16_t *)(&buf[2]) = data;
    buf[4] = hpm_smbus_pec_crc8(buf, sizeof(buf) - 1);
    stat = i2c_master_transfer(ptr, (const uint16_t)slave_address, &buf[1], sizeof(buf) - 1, I2C_WR | I2C_WRITE_CHECK_ACK);
    return stat;
}

hpm_stat_t hpm_smbus_master_read_byte_in_command(I2C_Type *ptr, uint8_t slave_address, uint8_t command, uint8_t *data)
{
    hpm_stat_t stat;
    uint8_t pec;
    uint8_t buf[5];
    /* addr + rw bit*/
    buf[0] = (slave_address << 1);
    buf[1] = command;
    /* write command code in smbus spec*/
    stat = i2c_master_seq_transmit_check_ack(ptr, (const uint16_t)slave_address, &command, sizeof(uint8_t), i2c_frist_frame, true);
    if (stat == status_success) {
        /* read */
        buf[2] = (slave_address << 1) | 0x01;
        /* now change dir,restart, read the byte */
        HPM_CHECK_RET(i2c_master_seq_receive(ptr, (const uint16_t)slave_address, &buf[3], 1, i2c_frist_frame));
        /* read the pec */
        HPM_CHECK_RET(i2c_master_seq_receive(ptr, (const uint16_t)slave_address, &buf[4], 1, i2c_last_frame));
        if (stat == status_success) {
            pec = hpm_smbus_pec_crc8(buf, sizeof(buf) - 1);
            if (pec == buf[4]) {
                *data = buf[3];
            } else {
                stat = status_fail;
            }
        }
    }
    return stat;
}

hpm_stat_t hpm_smbus_master_read_word_in_command(I2C_Type *ptr, uint8_t slave_address, uint8_t command, uint16_t *data)
{
    hpm_stat_t stat;
    uint8_t pec;
    uint8_t buf[6];
    /* addr + rw bit*/
    buf[0] = (slave_address << 1);
    buf[1] = command;
    /* write command code in smbus spec*/
    stat = i2c_master_seq_transmit_check_ack(ptr, (const uint16_t)slave_address, &command, sizeof(uint8_t), i2c_frist_frame, true);
    if (stat == status_success) {
        /* read */
        buf[2] = (slave_address << 1) | 0x01;
        /* now change dir,restart, read the word (16 bits)*/
        HPM_CHECK_RET(i2c_master_seq_receive(ptr, (const uint16_t)slave_address, &buf[3], 2, i2c_frist_frame));
        /* read the pec */
        HPM_CHECK_RET(i2c_master_seq_receive(ptr, (const uint16_t)slave_address, &buf[5], 1, i2c_last_frame));
        pec = hpm_smbus_pec_crc8(buf, sizeof(buf) - 1);
        if (pec == buf[5]) {
            *data = *(uint16_t *)(&buf[3]);
        } else {
            stat = status_fail;
        }
    }
    return stat;
}

hpm_stat_t hpm_smbus_master_write_block_in_command(I2C_Type *ptr, uint8_t slave_address, uint8_t command, uint8_t *data, uint32_t size)
{
    hpm_stat_t stat;
    uint8_t buf[HPM_SMBUS_TRANSFER_COUNT_MAX];
    uint16_t buf_size;
    /* frame included addr, command, data, and pec */
    assert(size > 0 && size <= HPM_SMBUS_TRANSFER_COUNT_MAX);
    /* addr + rw bit*/
    buf[0] = slave_address << 1;
    buf[1] = command;
    buf[2] = size;
    memcpy(&buf[3], data, size);
    buf[size + 3] = hpm_smbus_pec_crc8(buf, size + 3);
    buf_size = size + 3;
    stat = i2c_master_transfer(ptr, (const uint16_t)slave_address, &buf[1], buf_size, I2C_WR | I2C_WRITE_CHECK_ACK);
    return stat;
}

hpm_stat_t hpm_smbus_master_read_block_in_command(I2C_Type *ptr, uint8_t slave_address, uint8_t command, uint8_t *data, uint32_t size, uint32_t *actual_len)
{
    hpm_stat_t stat = status_success;
    uint8_t pec = 0;
    uint32_t _size = 0;
    uint32_t buf_size = 0;
    uint8_t buf[HPM_SMBUS_TRANSFER_COUNT_MAX];
    /* buf layout: addr(1) + cmd(1) + data(size) + pec(1)*/
    assert(size > 0 && size <= HPM_SMBUS_TRANSFER_COUNT_MAX);
    /* addr + rw bit*/
    buf[0] = (slave_address << 1);
    buf[1] = command;
    /* write command code in smbus spec*/
    stat = i2c_master_seq_transmit_check_ack(ptr, (const uint16_t)slave_address, &command, sizeof(uint8_t), i2c_frist_frame, true);
    if (stat == status_success) {
        /* buf[2]: store slave address with read bit set (bit0=1) for PEC calculation */
        buf[2] = (slave_address << 1) | 0x01;
        /* now change dir,restart, read the block count*/
        HPM_CHECK_RET(i2c_master_seq_receive(ptr, (const uint16_t)slave_address, &buf[3], 1, i2c_frist_frame));
        _size = buf[3];
        /* check if _size exceeds internal buf capacity, send STOP to release bus before return */
        if ((_size + 3) > HPM_SMBUS_TRANSFER_COUNT_MAX) {
            /* the address misses, a stop needs to be added to prevent the bus from being busy. */
            i2c_clear_status(ptr, I2C_STATUS_CMPL_MASK);
            i2c_master_enable_stop_phase(ptr);
            i2c_master_issue_data_transmission(ptr);
            return status_invalid_argument;
        }
        /* read data*/
        HPM_CHECK_RET(i2c_master_seq_receive(ptr, (const uint16_t)slave_address, &buf[4], _size, i2c_next_frame));
        /* read pec */
        HPM_CHECK_RET(i2c_master_seq_receive(ptr, (const uint16_t)slave_address, &buf[_size + 4], 1, i2c_last_frame));
        /* check actual size before reading data to prevent buffer overflow */
        if (_size > size) {
            return status_invalid_argument;
        }
        buf_size = _size + 4;
        pec = hpm_smbus_pec_crc8(buf, buf_size);
        if (pec == buf[buf_size]) {
            memcpy(data, &buf[4], _size);
            if (actual_len) {
                *actual_len = _size;
            }
        } else {
            stat = status_fail;
        }
    }
    return stat;
}

hpm_stat_t hpm_smbus_master_write(I2C_Type *ptr, uint8_t slave_address, uint8_t *data, uint32_t size)
{
    hpm_stat_t stat;
    uint8_t buf[HPM_SMBUS_TRANSFER_COUNT_MAX];
    uint16_t buf_size;
    /* frame included addr, data, and pec */
    assert(size > 0 && size <= HPM_SMBUS_TRANSFER_COUNT_MAX);
    /* addr + rw bit*/
    buf[0] = (slave_address << 1) | 0x01;
    memcpy(&buf[1], data, size);
    buf[size + 1] = hpm_smbus_pec_crc8(buf, size + 1);
    buf_size = size + 1;
    stat = i2c_master_transfer(ptr, (const uint16_t)slave_address, &buf[1], buf_size, I2C_WR | I2C_WRITE_CHECK_ACK);
    return stat;
}

hpm_stat_t hpm_smbus_master_read(I2C_Type *ptr, uint8_t slave_address, uint8_t *data, uint32_t size)
{
    hpm_stat_t stat;
    uint8_t pec;
    uint8_t buf[HPM_SMBUS_TRANSFER_COUNT_MAX];
    /* frame included addr, data, and pec */
    assert(size > 0 && size <= HPM_SMBUS_TRANSFER_COUNT_MAX);
    buf[0] = (slave_address << 1);
    stat = i2c_master_read(ptr, slave_address, &buf[1], size + 1);
    if (stat == status_success) {
        pec = hpm_smbus_pec_crc8(buf, size + 1);
        if (pec == buf[size + 1]) {
            memcpy(data, &buf[1], size);
        } else {
            stat = status_fail;
        }
    }
    return stat;
}

hpm_stat_t hpm_smbus_slave_write(I2C_Type *ptr, uint8_t *data, uint32_t size)
{
    hpm_stat_t stat;
    uint8_t buf[HPM_SMBUS_TRANSFER_COUNT_MAX];
    uint16_t buf_size;
    uint8_t slave_address;
    /* frame included addr, data, and pec */
    assert(size > 0 && size <= HPM_SMBUS_TRANSFER_COUNT_MAX);
    slave_address = ptr->ADDR;
    /* addr + rw bit*/
    buf[0] = (slave_address << 1);
    memcpy(&buf[1], data, size);
    buf[size + 1] = hpm_smbus_pec_crc8(buf, size + 1);
    buf_size = size + 1;
    stat = i2c_slave_write(ptr, &buf[1], buf_size);
    return stat;
}

hpm_stat_t hpm_smbus_slave_read(I2C_Type *ptr, uint8_t *data, uint32_t size)
{
    hpm_stat_t stat;
    uint8_t pec;
    uint8_t buf[HPM_SMBUS_TRANSFER_COUNT_MAX];
    uint8_t slave_address;
    /* frame included addr, data, and pec */
    assert(size > 0 && size <= HPM_SMBUS_TRANSFER_COUNT_MAX);
    /* addr + rw bit*/
    slave_address = ptr->ADDR;
    buf[0] = (slave_address << 1) | 0x01;
    stat = i2c_slave_read(ptr, &buf[1], size + 1);
    if (stat == status_success) {
        pec = hpm_smbus_pec_crc8(buf, size + 1);
        if (pec == buf[size + 1]) {
            memcpy(data, &buf[1], size);
        } else {
            stat = status_fail;
        }
    }
    return stat;
}

static uint8_t hpm_smbus_pec_crc8(uint8_t *data, uint32_t len)
{
    /* The PEC is a CRC-8 error-checking byte, calculated on all the message bytes (including addresses and read/write bits) */
    uint32_t i;
    uint8_t crc = 0x00;
    while (len--) {
        crc ^= *data++;
        for (i = 0; i < 8; i++) {
            if (crc & 0x80) {
                crc = (crc << 1) ^ 0x07;
            } else {
                crc <<= 1;
            }
        }
    }
    return crc;
}

#if defined(HPM_IP_FEATURE_I2C_SUPPORT_RESET) && (HPM_IP_FEATURE_I2C_SUPPORT_RESET == 1)

hpm_stat_t hpm_smbus_master_scl_timeout_reset(I2C_Type *ptr)
{
    uint64_t expected_ticks;

    expected_ticks = hpm_csr_get_core_mcycle() + (uint64_t)clock_get_core_clock_ticks_per_us() * HPM_SMBUS_T_LOW_SEXT_MAX_US;

    /* Poll SCL until it goes high (released) or T_LOW:SEXT timeout (25 ms) expires */
    while (!i2c_get_line_scl_status(ptr)) {
        if (hpm_csr_get_core_mcycle() > expected_ticks) {
            /*
             * SCL held low beyond T_LOW:SEXT — per SMBus 2.0 spec section 3.1.1.3:
             * "Devices that have detected this condition must reset their communication
             *  and be able to receive a new START condition in no later than T_TIMEOUT,MAX."
             *
             * Issue STOP condition to force bus release.
             */
            i2c_clear_status(ptr, I2C_STATUS_CMPL_MASK);
            i2c_master_enable_stop_phase(ptr);
            i2c_master_issue_data_transmission(ptr);

            /*
             * Additionally generate up to 9 SCL clock pulses to force the stuck slave
             * to release SDA and reset its state machine.
             */
            i2c_gen_reset_signal(ptr, HPM_SMBUS_RESET_SCL_CLK_COUNT);
            return status_timeout;
        }
    }

    return status_success;
}

#endif /* HPM_IP_FEATURE_I2C_SUPPORT_RESET */

hpm_stat_t hpm_smbus_master_quick_command(I2C_Type *ptr, uint8_t slave_address, bool read)
{
    /* Quick Command: only START + address(R/W#) + ACK + STOP, no data, no PEC */
    if (read) {
        return i2c_master_read(ptr, (const uint16_t)slave_address, NULL, 0);
    } else {
        return i2c_master_write(ptr, (const uint16_t)slave_address, NULL, 0);
    }
}

hpm_stat_t hpm_smbus_slave_quick_command(I2C_Type *ptr, bool *read)
{
    uint32_t retry = 0;

    /* Wait for address hit */
    while (!i2c_is_addrhit(ptr)) {
        retry++;
        if (retry > HPM_SMBUS_DEFAULT_RETRY_COUNT) {
            return status_timeout;
        }
    }

    if (read != NULL) {
        *read = i2c_is_reading(ptr);
    }

    i2c_clear_status(ptr, I2C_STATUS_ADDRHIT_MASK);

    return status_success;
}

hpm_stat_t hpm_smbus_slave_process_call(I2C_Type *ptr, uint8_t *command,
                                         uint16_t *in_data, uint16_t out_data)
{
    hpm_stat_t stat;
    uint8_t slave_address;
    uint8_t rx_buf[3];  /* command + in_data_low + in_data_high */
    uint8_t tx_buf[3];  /* out_data_low + out_data_high + PEC */
    uint8_t pec_buf[7]; /* PEC calculation buffer: Addr+W, Cmd, InData[2], Addr+R, OutData[2] */
    uint8_t pec;

    slave_address = ptr->ADDR;

    /* Phase 1: Receive command + 2 data bytes from master (Write Word phase) */
    stat = i2c_slave_read(ptr, rx_buf, sizeof(rx_buf));
    if (stat != status_success) {
        return stat;
    }

    *command = rx_buf[0];
    *in_data = (uint16_t)(rx_buf[1] | ((uint16_t)rx_buf[2] << 8));

    /* Prepare PEC calculation buffer per SMBus 2.0 spec:
     * PEC covers: address+W, command, in_data[2], address+R, out_data[2]
     */
    pec_buf[0] = (uint8_t)(slave_address << 1);          /* Addr+W */
    pec_buf[1] = rx_buf[0];                               /* command */
    pec_buf[2] = rx_buf[1];                               /* in_data low byte */
    pec_buf[3] = rx_buf[2];                               /* in_data high byte */
    pec_buf[4] = (uint8_t)((slave_address << 1) | 0x01);  /* Addr+R */
    pec_buf[5] = (uint8_t)(out_data & 0xFF);              /* out_data low byte */
    pec_buf[6] = (uint8_t)((out_data >> 8) & 0xFF);       /* out_data high byte */

    pec = hpm_smbus_pec_crc8(pec_buf, sizeof(pec_buf));

    tx_buf[0] = (uint8_t)(out_data & 0xFF);
    tx_buf[1] = (uint8_t)((out_data >> 8) & 0xFF);
    tx_buf[2] = pec;

    /* Phase 2: Send 2 data bytes + PEC back to master (Read Word phase) */
    stat = i2c_slave_write(ptr, tx_buf, sizeof(tx_buf));

    return stat;
}

hpm_stat_t hpm_smbus_master_process_call(I2C_Type *ptr, uint8_t slave_address,
                                          uint8_t command, uint16_t tx_data, uint16_t *rx_data)
{
    hpm_stat_t stat;
    uint8_t pec;
    uint8_t buf[8];
    uint8_t tx_buf[3];

    /* PEC calculation buffer:
     * buf[0] = address + W
     * buf[1] = command
     * buf[2] = tx_data low byte
     * buf[3] = tx_data high byte
     * buf[4] = address + R
     * buf[5] = rx_data low byte
     * buf[6] = rx_data high byte
     * buf[7] = PEC (appended by slave)
     */
    buf[0] = (slave_address << 1);
    buf[1] = command;
    buf[2] = (uint8_t)(tx_data & 0xFF);
    buf[3] = (uint8_t)((tx_data >> 8) & 0xFF);

    /* Write phase: START + Addr+W + Command + DataLow + DataHigh */
    tx_buf[0] = command;
    tx_buf[1] = (uint8_t)(tx_data & 0xFF);
    tx_buf[2] = (uint8_t)((tx_data >> 8) & 0xFF);
    stat = i2c_master_seq_transmit_check_ack(ptr, (const uint16_t)slave_address,
                                              tx_buf, sizeof(tx_buf), i2c_frist_frame, true);
    if (stat == status_success) {
        /* Read phase: Repeated START + Addr+R + DataLow + DataHigh + PEC */
        buf[4] = (slave_address << 1) | 0x01;
        /* read 2 data bytes */
        HPM_CHECK_RET(i2c_master_seq_receive(ptr, (const uint16_t)slave_address, &buf[5], 2, i2c_frist_frame));
        /* read PEC */
        HPM_CHECK_RET(i2c_master_seq_receive(ptr, (const uint16_t)slave_address, &buf[7], 1, i2c_last_frame));

        pec = hpm_smbus_pec_crc8(buf, sizeof(buf) - 1);
        if (pec == buf[7]) {
            *rx_data = (uint16_t)(buf[5] | ((uint16_t)buf[6] << 8));
        } else {
            stat = status_fail;
        }
    }

    return stat;
}

/*==============================================================================
 * SMBus ARP (Address Resolution Protocol) Master
 * Per SMBus 2.0 spec section 5.6
 *==============================================================================
 */

void hpm_smbus_arp_master_init(hpm_smbus_arp_master_ctx_t *ctx,
                                const uint8_t *fixed_addrs, uint8_t fixed_count)
{
    uint8_t i, addr;

    memset(&ctx->used_pool, 0, sizeof(ctx->used_pool));

    /* Mark reserved addresses (per SMBus 2.0 Appendix C) */
    for (i = 0x00; i <= 0x07; i++) {
        ctx->used_pool.bitmap[i >> 5] |= (1UL << (i & 0x1F));
    }
    for (i = 0x78; i <= 0x7F; i++) {
        ctx->used_pool.bitmap[i >> 5] |= (1UL << (i & 0x1F));
    }
    /* Mark ARP address itself as reserved */
    ctx->used_pool.bitmap[HPM_SMBUS_ARP_ADDRESS >> 5] |= (1UL << (HPM_SMBUS_ARP_ADDRESS & 0x1F));

    /* Mark user-provided fixed addresses */
    for (i = 0; i < fixed_count; i++) {
        addr = fixed_addrs[i];
        ctx->used_pool.bitmap[addr >> 5] |= (1UL << (addr & 0x1F));
    }
}

bool hpm_smbus_arp_master_is_addr_used(hpm_smbus_arp_master_ctx_t *ctx, uint8_t addr)
{
    return (ctx->used_pool.bitmap[addr >> 5] & (1UL << (addr & 0x1F))) != 0;
}

static void arp_master_add_to_pool(hpm_smbus_arp_master_ctx_t *ctx, uint8_t addr)
{
    ctx->used_pool.bitmap[addr >> 5] |= (1UL << (addr & 0x1F));
}

hpm_stat_t hpm_smbus_arp_master_alloc_address(hpm_smbus_arp_master_ctx_t *ctx, uint8_t *addr)
{
    uint16_t i;
    for (i = 0x08; i <= 0x77; i++) {
        if (hpm_smbus_arp_master_is_addr_used(ctx, (uint8_t)i) == false) {
            *addr = (uint8_t)i;
            return status_success;
        }
    }
    return status_fail;
}

hpm_stat_t hpm_smbus_arp_master_prepare_to_arp(I2C_Type *ptr)
{
    uint8_t buf[3];
    buf[0] = (uint8_t)(HPM_SMBUS_ARP_ADDRESS << 1);
    buf[1] = HPM_SMBUS_ARP_CMD_PREPARE_TO_ARP;
    buf[2] = hpm_smbus_pec_crc8(buf, 2);
    return i2c_master_transfer(ptr, HPM_SMBUS_ARP_ADDRESS,
                               &buf[1], 2, I2C_WR | I2C_WRITE_CHECK_ACK);
}

hpm_stat_t hpm_smbus_arp_master_get_udid(I2C_Type *ptr,
                                          hpm_smbus_udid_t *udid, uint8_t *device_addr)
{
    hpm_stat_t stat;
    uint8_t cmd = HPM_SMBUS_ARP_CMD_GET_UDID;
    uint8_t pec_buf[21];  /* addrW + cmd + addrR + byteCount + UDID[16] + devAddr */
    uint8_t byte_count;
    uint8_t pec_expected, pec_received;
    uint16_t arp_addr = HPM_SMBUS_ARP_ADDRESS;

    pec_buf[0] = (uint8_t)(arp_addr << 1);
    pec_buf[1] = cmd;

    /* Write phase: transmit command */
    stat = i2c_master_seq_transmit_check_ack(ptr, arp_addr, &cmd, 1, i2c_frist_frame, true);
    if (stat != status_success) {
        return stat;
    }

    /* Read phase */
    pec_buf[2] = (uint8_t)((arp_addr << 1) | 0x01);

    /* Read byte count */
    HPM_CHECK_RET(i2c_master_seq_receive(ptr, arp_addr, &byte_count, 1, i2c_frist_frame));
    if (byte_count != HPM_SMBUS_ARP_UDID_BLOCK_SIZE) {
        i2c_clear_status(ptr, I2C_STATUS_CMPL_MASK);
        i2c_master_enable_stop_phase(ptr);
        i2c_master_issue_data_transmission(ptr);
        return status_fail;
    }
    pec_buf[3] = byte_count;

    /* Read 16 UDID bytes */
    HPM_CHECK_RET(i2c_master_seq_receive(ptr, arp_addr, udid->data, 16, i2c_next_frame));
    memcpy(&pec_buf[4], udid->data, 16);

    /* Read Device Slave Address */
    HPM_CHECK_RET(i2c_master_seq_receive(ptr, arp_addr, device_addr, 1, i2c_next_frame));
    pec_buf[20] = *device_addr;

    /* Read PEC (last frame) */
    HPM_CHECK_RET(i2c_master_seq_receive(ptr, arp_addr, &pec_received, 1, i2c_last_frame));

    pec_expected = hpm_smbus_pec_crc8(pec_buf, sizeof(pec_buf));
    if (pec_expected != pec_received) {
        return status_fail;
    }

    return status_success;
}

hpm_stat_t hpm_smbus_arp_master_assign_address(I2C_Type *ptr,
                                                const hpm_smbus_udid_t *udid, uint8_t new_address)
{
    uint8_t pec_buf[20];  /* addrW + cmd + byteCount + UDID[16] + newAddr */
    uint8_t tx_buf[20];   /* cmd + byteCount + UDID[16] + newAddr + PEC */
    uint16_t arp_addr = HPM_SMBUS_ARP_ADDRESS;

    pec_buf[0] = (uint8_t)(arp_addr << 1);
    pec_buf[1] = HPM_SMBUS_ARP_CMD_ASSIGN_ADDRESS;
    pec_buf[2] = HPM_SMBUS_ARP_UDID_BLOCK_SIZE;
    memcpy(&pec_buf[3], udid->data, 16);
    pec_buf[19] = new_address;

    tx_buf[0] = HPM_SMBUS_ARP_CMD_ASSIGN_ADDRESS;
    tx_buf[1] = HPM_SMBUS_ARP_UDID_BLOCK_SIZE;
    memcpy(&tx_buf[2], udid->data, 16);
    tx_buf[18] = new_address;
    tx_buf[19] = hpm_smbus_pec_crc8(pec_buf, sizeof(pec_buf));

    return i2c_master_transfer(ptr, arp_addr, tx_buf, sizeof(tx_buf),
                               I2C_WR | I2C_WRITE_CHECK_ACK);
}

hpm_stat_t hpm_smbus_arp_master_enumerate(I2C_Type *ptr,
                                           hpm_smbus_arp_master_ctx_t *ctx,
                                           hpm_smbus_arp_callback_t callback,
                                           void *user_data,
                                           uint32_t timeout_ms)
{
    hpm_stat_t stat;
    hpm_smbus_udid_t udid;
    uint8_t device_addr, new_addr;
    bool is_fixed;
    uint32_t retry;
    uint64_t deadline_ticks;

    if (timeout_ms != 0) {
        deadline_ticks = hpm_csr_get_core_mcycle()
                       + (uint64_t)clock_get_core_clock_ticks_per_us() * 1000UL * timeout_ms;
    }

    /* Step 1: Prepare to ARP */
    stat = hpm_smbus_arp_master_prepare_to_arp(ptr);
    if (stat != status_success) {
        return status_smbus_arp_no_device;  /* no ARP devices — not an error */
    }

    /* Loop Get UDID → Assign Address */
    retry = 0;
    while (1) {
        stat = hpm_smbus_arp_master_get_udid(ptr, &udid, &device_addr);
        if (stat != status_success) {
            retry++;
            if ((timeout_ms != 0) && (hpm_csr_get_core_mcycle() > deadline_ticks)) {
                return stat;
            }
            if (retry > HPM_SMBUS_DEFAULT_RETRY_COUNT) {
                break;
            }
            continue;
        }
        retry = 0;

        /* Check address type from UDID Byte 0 bit[7:6]:
         *   00 = Fixed device    → keep its original address (cannot be changed)
         *   01 = Persistent      → dynamic, reassign if conflict
         *   10 = Volatile        → dynamic, reassign if conflict
         *   11 = Random          → dynamic, reassign if conflict
         */
        is_fixed = ((udid.data[0] & 0xC0) == 0x00);

        if (device_addr == 0xFF) {
            /* AV=0: device has no valid address, assign a new one */
            stat = hpm_smbus_arp_master_alloc_address(ctx, &new_addr);
            if (stat != status_success) {
                return status_fail;
            }
        } else if (is_fixed) {
            /* Fixed-address device: always keep its original address,
             * even if it conflicts with the used pool (hardware cannot change it)
             */
            new_addr = device_addr;
        } else if (hpm_smbus_arp_master_is_addr_used(ctx, device_addr) == true) {
            /* Dynamic device with conflicting address: assign a new one */
            stat = hpm_smbus_arp_master_alloc_address(ctx, &new_addr);
            if (stat != status_success) {
                return status_fail;
            }
        } else {
            /* Dynamic device with non-conflicting address: keep it */
            new_addr = device_addr;
        }

        stat = hpm_smbus_arp_master_assign_address(ptr, &udid, new_addr);
        if (stat != status_success) {
            /* Check timeout even when skipping a disappeared device */
            if ((timeout_ms != 0) && (hpm_csr_get_core_mcycle() > deadline_ticks)) {
                return status_timeout;
            }
            continue;
        }

        arp_master_add_to_pool(ctx, new_addr);

        if (callback != NULL) {
            callback(&udid, device_addr, new_addr, user_data);
        }

        if ((timeout_ms != 0) && (hpm_csr_get_core_mcycle() > deadline_ticks)) {
            return status_timeout;
        }
    }

    return status_success;
}
