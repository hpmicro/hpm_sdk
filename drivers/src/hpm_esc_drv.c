/*
 * Copyright (c) 2024,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include "hpm_esc_drv.h"

#ifndef HPM_ESC_DRV_DEFAULT_RETRY_COUNT
#define HPM_ESC_DRV_DEFAULT_RETRY_COUNT (0xA0000000U)
#endif

hpm_stat_t esc_mdio_read(ESC_Type *ptr, uint8_t phy_addr, uint8_t reg_addr, uint16_t *data)
{
    uint32_t retry;

    ptr->MIIM_PDI_ACC_STAT = 1; /* PDI access MII management interface */

    /* wait for MII idle */
    retry = 0;
    while ((ptr->MII_MNG_CS & ESC_MII_MNG_CS_BUSY_MASK) != 0) {
        if (retry > HPM_ESC_DRV_DEFAULT_RETRY_COUNT) {
            break;
        }
        retry++;
    }
    if (retry > HPM_ESC_DRV_DEFAULT_RETRY_COUNT) {
        return status_timeout;
    }

    /* set PHY address and register address */
    ptr->PHY_ADDR = phy_addr;
    ptr->PHY_REG_ADDR = reg_addr;

    /* read command */
    ptr->MII_MNG_CS = (ptr->MII_MNG_CS & ~ESC_MII_MNG_CS_CMD_MASK) | ESC_MII_MNG_CS_CMD_SET(1);

    /* wait command done */
    retry = 0;
    while ((ptr->MII_MNG_CS & ESC_MII_MNG_CS_BUSY_MASK) != 0) {
        if (retry > HPM_ESC_DRV_DEFAULT_RETRY_COUNT) {
            break;
        }
        retry++;
    }
    if (retry > HPM_ESC_DRV_DEFAULT_RETRY_COUNT) {
        return status_timeout;
    }

    /* check command status */
    if ((ptr->MII_MNG_CS & ESC_MII_MNG_CS_CMD_ERR_MASK) != 0) {
        return status_fail;
    }

    /* check read status */
    if ((ptr->MII_MNG_CS & ESC_MII_MNG_CS_RD_ERR_MASK) != 0) {
        return status_fail;
    }

    *data = ptr->PHY_DATA;

    return status_success;
}

hpm_stat_t esc_mdio_write(ESC_Type *ptr, uint8_t phy_addr, uint8_t reg_addr, uint16_t data)
{
    uint32_t retry;

    ptr->MIIM_PDI_ACC_STAT = 1; /* PDI access MII management interface */

    /* wait for MII idle */
    retry = 0;
    while ((ptr->MII_MNG_CS & ESC_MII_MNG_CS_BUSY_MASK) != 0) {
        if (retry > HPM_ESC_DRV_DEFAULT_RETRY_COUNT) {
            break;
        }
        retry++;
    }
    if (retry > HPM_ESC_DRV_DEFAULT_RETRY_COUNT) {
        return status_timeout;
    }


    /* set PHY address, register address and register value */
    ptr->PHY_ADDR = phy_addr;
    ptr->PHY_REG_ADDR = reg_addr;
    ptr->PHY_DATA = data;

    /* write command */
    ptr->MII_MNG_CS = (ptr->MII_MNG_CS & ~ESC_MII_MNG_CS_CMD_MASK) | ESC_MII_MNG_CS_WEN_MASK | ESC_MII_MNG_CS_CMD_SET(2);

    /* wait command done */
    retry = 0;
    while ((ptr->MII_MNG_CS & ESC_MII_MNG_CS_BUSY_MASK) != 0) {
        if (retry > HPM_ESC_DRV_DEFAULT_RETRY_COUNT) {
            break;
        }
        retry++;
    }
    if (retry > HPM_ESC_DRV_DEFAULT_RETRY_COUNT) {
        return status_timeout;
    }

    /* check command status */
    if ((ptr->MII_MNG_CS & ESC_MII_MNG_CS_CMD_ERR_MASK) != 0) {
        return status_fail;
    }

    return status_success;
}

/* Loding ESC EEPROM, EtherCAT communication is possible even if the EEPROM is blank */
hpm_stat_t esc_check_eeprom_loading(ESC_Type *ptr)
{
    hpm_stat_t stat = status_success;
    uint32_t retry = 0;

    while (1) {
        /* 0x110 bit0 eeprom load correctly */
        if ((ptr->ESC_DL_STAT & ESC_ESC_DL_STAT_EPLC_MASK) == ESC_ESC_DL_STAT_EPLC_MASK) {
            stat = status_success; /* Loading successful, PDI operations */
            break;
        }

        /* 0x502 bit13 ack or cmd error */
        if ((ptr->EEPROM_CTRL_STAT & ESC_EEPROM_CTRL_STAT_ERR_ACK_CMD_MASK) == ESC_EEPROM_CTRL_STAT_ERR_ACK_CMD_MASK) { /* ACMDERR = 1 */
            stat = status_esc_eeprom_ack_error; /* I2C bus error */
            break;
        } else {
            if ((ptr->EEPROM_CTRL_STAT & ESC_EEPROM_CTRL_STAT_CKSM_ERR_MASK) == ESC_EEPROM_CTRL_STAT_CKSM_ERR_MASK) {   /* ACMDERR,CKSUMERR = 01 */
                stat = status_esc_eeprom_checksum_error; /* EEPROM is loaded, but it is blank and cause checksum error  */
                break;
            }
        }

        if (retry > HPM_ESC_DRV_DEFAULT_RETRY_COUNT) {
            stat = status_timeout;
            break;
        }
        retry++;
    }

    return stat;
}

void esc_config_phy_rmii(ESC_Type *ptr, esc_phy_rmii_cfg_t port0, esc_phy_rmii_cfg_t port1, esc_phy_rmii_cfg_t port2)
{
    esc_phy_rmii_cfg_t port_cfg[3] = {port0, port1, port2};

    /* clear the RMII fields of all the ports first */
    ptr->PHY_CFG0 &= ~(ESC_PHY_CFG0_PORT0_RMII_EN_MASK | ESC_PHY_CFG0_PORT1_RMII_EN_MASK | ESC_PHY_CFG0_PORT2_RMII_EN_MASK);
    ptr->PHY_CFG1 &= ~(ESC_PHY_CFG1_RMII_P0_REFCLK_SEL_MASK | ESC_PHY_CFG1_RMII_P1_REFCLK_SEL_MASK | ESC_PHY_CFG1_RMII_P2_REFCLK_SEL_MASK
                     | ESC_PHY_CFG1_RMII_P0_TXCK_REFCLK_OE_MASK | ESC_PHY_CFG1_RMII_P1_TXCK_REFCLK_OE_MASK | ESC_PHY_CFG1_RMII_P2_TXCK_REFCLK_OE_MASK
                     | ESC_PHY_CFG1_RMII_P0_RXCK_REFCLK_OE_MASK | ESC_PHY_CFG1_RMII_P1_RXCK_REFCLK_OE_MASK | ESC_PHY_CFG1_RMII_P2_RXCK_REFCLK_OE_MASK);

    /* per port n: the PHY_CFG1 fields are the port0 fields shifted by n bits, PORTn_RMII_EN by 8n bits */
    for (uint32_t port = 0U; port < 3U; port++) {
        switch (port_cfg[port]) {
        case esc_phy_rmii_disabled:
            break;
        case esc_phy_rmii_clk_in_rxck:
            /* RMII_P0_REFCLK_SEL keeps 0 after the clear: the refclk input is the RXCK pad */
            ptr->PHY_CFG0 |= (ESC_PHY_CFG0_PORT0_RMII_EN_MASK << (8U * port));
            break;
        case esc_phy_rmii_clk_in_txck:
            ptr->PHY_CFG1 |= (ESC_PHY_CFG1_RMII_P0_REFCLK_SEL_MASK << port);
            ptr->PHY_CFG0 |= (ESC_PHY_CFG0_PORT0_RMII_EN_MASK << (8U * port));
            break;
        case esc_phy_rmii_clk_out_rxck:
            /* the refclk input loops back from the RXCK pad output */
            ptr->PHY_CFG1 |= (ESC_PHY_CFG1_RMII_P0_RXCK_REFCLK_OE_MASK << port);
            ptr->PHY_CFG0 |= (ESC_PHY_CFG0_PORT0_RMII_EN_MASK << (8U * port));
            break;
        case esc_phy_rmii_clk_out_txck:
            /* the refclk input loops back from the TXCK pad output */
            ptr->PHY_CFG1 |= ((ESC_PHY_CFG1_RMII_P0_REFCLK_SEL_MASK | ESC_PHY_CFG1_RMII_P0_TXCK_REFCLK_OE_MASK) << port);
            ptr->PHY_CFG0 |= (ESC_PHY_CFG0_PORT0_RMII_EN_MASK << (8U * port));
            break;
        }
    }
}

#if defined(HPM_IP_FEATURE_ESC_ASYNC_ACCESS) && HPM_IP_FEATURE_ESC_ASYNC_ACCESS
/* AL event requested register offset, fixed by the EtherCAT specification */
#define ESC_AL_EVT_REQ_OFFSET (0x220U)

ATTR_RAMFUNC
void esc_async_read_byte(ESC_Type *ptr, uint32_t offset, uint8_t *data)
{
    while (esc_async_is_busy(ptr)) {
    }

    /* the read value of the async access space is always 0, the actual data is read from the read return space */
    (void) *(volatile uint8_t *) ((uintptr_t) &ptr->CORE_ASYNC_ACCESS + offset);

    while (esc_async_is_busy(ptr)) {
    }

    *data = *(volatile uint8_t *) ((uintptr_t) &ptr->CORE_ASYNC_READ_RETURN + offset);
}

ATTR_RAMFUNC
void esc_async_read_half_word(ESC_Type *ptr, uint32_t offset, uint16_t *data)
{
    while (esc_async_is_busy(ptr)) {
    }

    (void) *(volatile uint16_t *) ((uintptr_t) &ptr->CORE_ASYNC_ACCESS + offset);

    while (esc_async_is_busy(ptr)) {
    }

    *data = *(volatile uint16_t *) ((uintptr_t) &ptr->CORE_ASYNC_READ_RETURN + offset);
}

ATTR_RAMFUNC
void esc_async_read_word(ESC_Type *ptr, uint32_t offset, uint32_t *data)
{
    while (esc_async_is_busy(ptr)) {
    }

    (void) *(volatile uint32_t *) ((uintptr_t) &ptr->CORE_ASYNC_ACCESS + offset);

    while (esc_async_is_busy(ptr)) {
    }

    *data = *(volatile uint32_t *) ((uintptr_t) &ptr->CORE_ASYNC_READ_RETURN + offset);
}

ATTR_RAMFUNC
void esc_async_write_byte(ESC_Type *ptr, uint32_t offset, uint8_t data)
{
    while (esc_async_is_busy(ptr)) {
    }

    *(volatile uint8_t *) ((uintptr_t) &ptr->CORE_ASYNC_ACCESS + offset) = data;

    while (esc_async_is_busy(ptr)) {
    }
}

ATTR_RAMFUNC
void esc_async_write_half_word(ESC_Type *ptr, uint32_t offset, uint16_t data)
{
    while (esc_async_is_busy(ptr)) {
    }

    *(volatile uint16_t *) ((uintptr_t) &ptr->CORE_ASYNC_ACCESS + offset) = data;

    while (esc_async_is_busy(ptr)) {
    }
}

ATTR_RAMFUNC
void esc_async_write_word(ESC_Type *ptr, uint32_t offset, uint32_t data)
{
    while (esc_async_is_busy(ptr)) {
    }

    *(volatile uint32_t *) ((uintptr_t) &ptr->CORE_ASYNC_ACCESS + offset) = data;

    while (esc_async_is_busy(ptr)) {
    }
}

ATTR_RAMFUNC
void esc_async_read(ESC_Type *ptr, uint32_t offset, void *buffer, uint32_t len)
{
    uint8_t *buf = (uint8_t *) buffer;
    uint32_t val;
    uint16_t halfword;

    /* split the access into word, half word and byte for the highest efficiency */
    while (len != 0U) {
        if (((offset & 0x3U) == 0U) && (len >= 4U)) {
            esc_async_read_word(ptr, offset, &val);
            buf[0] = (uint8_t) (val >> 0);
            buf[1] = (uint8_t) (val >> 8);
            buf[2] = (uint8_t) (val >> 16);
            buf[3] = (uint8_t) (val >> 24);
            buf += 4;
            offset += 4;
            len -= 4;
        } else if (((offset & 0x1U) == 0U) && (len >= 2U)) {
            esc_async_read_half_word(ptr, offset, &halfword);
            buf[0] = (uint8_t) (halfword >> 0);
            buf[1] = (uint8_t) (halfword >> 8);
            buf += 2;
            offset += 2;
            len -= 2;
        } else {
            esc_async_read_byte(ptr, offset, buf);
            buf += 1;
            offset += 1;
            len -= 1;
        }
    }
}

ATTR_RAMFUNC
void esc_async_write(ESC_Type *ptr, uint32_t offset, const void *buffer, uint32_t len)
{
    const uint8_t *buf = (const uint8_t *) buffer;
    uint32_t val;

    /* split the access into word, half word and byte for the highest efficiency */
    while (len != 0U) {
        if (((offset & 0x3U) == 0U) && (len >= 4U)) {
            val = ((uint32_t) buf[0] << 0) | ((uint32_t) buf[1] << 8) | ((uint32_t) buf[2] << 16) | ((uint32_t) buf[3] << 24);
            esc_async_write_word(ptr, offset, val);
            buf += 4;
            offset += 4;
            len -= 4;
        } else if (((offset & 0x1U) == 0U) && (len >= 2U)) {
            val = ((uint32_t) buf[0] << 0) | ((uint32_t) buf[1] << 8);
            esc_async_write_half_word(ptr, offset, (uint16_t) val);
            buf += 2;
            offset += 2;
            len -= 2;
        } else {
            esc_async_write_byte(ptr, offset, buf[0]);
            buf += 1;
            offset += 1;
            len -= 1;
        }
    }
}

ATTR_RAMFUNC
uint16_t esc_async_get_al_event(ESC_Type *ptr)
{
    uint16_t value;

    esc_async_read_half_word(ptr, ESC_AL_EVT_REQ_OFFSET, &value);

    return value;
}
#endif
