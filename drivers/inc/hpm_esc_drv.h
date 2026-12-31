/*
 * Copyright (c) 2024,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */


#ifndef HPM_ESC_DRV_H
#define HPM_ESC_DRV_H

#include "hpm_common.h"
#include "hpm_esc_regs.h"
#include "hpm_soc_ip_feature.h"

/**
 *
 * @brief ESC driver APIs
 * @defgroup esc_interface ESC driver APIs
 * @ingroup esc_interfaces
 * @{
 */

 /**
 * @brief ESC error codes
 */
enum {
    status_esc_eeprom_ack_error      = MAKE_STATUS(status_group_esc, 0),           /**< ESC EEPROM ack error */
    status_esc_eeprom_checksum_error = MAKE_STATUS(status_group_esc, 1),           /**< ESC EEPROM checksum error */
};


typedef enum {
    latch_source_from_ntm = 0,
    latch_source_from_trigger_mux = 1,
} esc_latch_source_t;

typedef enum {
    esc_eeprom_idle_cmd = 0, /* clear error bits */
    esc_eeprom_read_cmd = 1,
    esc_eeprom_write_cmd = 2,
    esc_eeprom_reload_cmd = 4,
} esc_eeprom_cmd_t;

typedef enum  {
    esc_ctrl_signal_func_alt_nmii_link0 = 0,
    esc_ctrl_signal_func_alt_nmii_link1 = 1,
    esc_ctrl_signal_func_alt_nmii_link2 = 2,
    esc_ctrl_signal_func_alt_link_act0  = 3,
    esc_ctrl_signal_func_alt_link_act1  = 4,
    esc_ctrl_signal_func_alt_link_act2  = 5,
    esc_ctrl_signal_func_alt_led_run    = 6,
    esc_ctrl_signal_func_alt_led_err    = 7,
    esc_ctrl_signal_func_alt_reset_out  = 8,
} esc_ctrl_signal_function_t;

/*
 * @brief ESC IRQ mask
 *
 * @note The ESC(PDI) IRQ is always enabled, and this enum is only used to control sync0/sync1 and reset irq.
 */
typedef enum {
    esc_irq_mask_none = 0,
    esc_sync0_irq_mask = ESC_GPR_CFG1_SYNC0_IRQ_EN_MASK,
    esc_sync1_irq_mask = ESC_GPR_CFG1_SYNC1_IRQ_EN_MASK,
    esc_reset_irq_mask = ESC_GPR_CFG1_RSTO_IRQ_EN_MASK,
    esc_irq_mask_all = ESC_GPR_CFG1_SYNC0_IRQ_EN_MASK | ESC_GPR_CFG1_SYNC1_IRQ_EN_MASK | ESC_GPR_CFG1_RSTO_IRQ_EN_MASK,
} esc_irq_mask_t;


typedef struct {
    bool eeprom_emulation;
    bool eeprom_size_over_16kbit;
    bool core_clock_en;
    bool phy_refclk_en;
} esc_eeprom_clock_config_t;

/**
 * @brief ESC RMII configuration of each PHY port
 */
typedef enum {
    esc_phy_rmii_disabled = 0, /**< MII mode */
    esc_phy_rmii_clk_in_rxck,  /**< RMII: 50M refclk input from the RXCK pad */
    esc_phy_rmii_clk_in_txck,  /**< RMII: 50M refclk input from the TXCK pad */
    esc_phy_rmii_clk_out_rxck, /**< RMII: ESC outputs the 50M refclk on the RXCK pad,
                                     and the clock is looped back from the same pad as the refclk input */
    esc_phy_rmii_clk_out_txck, /**< RMII: ESC outputs the 50M refclk on the TXCK pad,
                                     and the clock is looped back from the same pad as the refclk input */
} esc_phy_rmii_cfg_t;


#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief ESC peripheral clock
 *
 * @param[in] ptr ESC base address
 * @param[in] enable Set true to enable or false to disable
 */
static inline void esc_core_enable_clock(ESC_Type *ptr, bool enable)
{
    if (enable) {
        ptr->GPR_CFG0 |= ESC_GPR_CFG0_CLK100_EN_MASK;
    } else {
        ptr->GPR_CFG0 &= ~ESC_GPR_CFG0_CLK100_EN_MASK;
    }
}

/**
 * @brief ESC PHY clock
 *
 * @param[in] ptr ESC base address
 * @param[in] enable Set true to enable or false to disable
 */
static inline void esc_phy_enable_clock(ESC_Type *ptr, bool enable)
{
    if (enable) {
        ptr->PHY_CFG1 |= ESC_PHY_CFG1_REFCK_25M_OE_MASK;   /*!< enable PHY 25M refck */
    } else {
        ptr->PHY_CFG1 &= ~ESC_PHY_CFG1_REFCK_25M_OE_MASK;   /*!< disable PHY 25M refck */
    }
}

/**
 * @brief ESC config eeprom attributes(emulation and size) and peripheral clock
 *
 * @param[in] ptr ESC base address
 * @param[in] config esc_eeprom_clock_config_t
 */
static inline void esc_config_eeprom_and_clock(ESC_Type *ptr, esc_eeprom_clock_config_t *config)
{
    uint32_t gpr_cfg0 = ptr->GPR_CFG0;

    if (config->eeprom_emulation) {
        gpr_cfg0 |= ESC_GPR_CFG0_EEPROM_EMU_MASK;
        gpr_cfg0 &= ~(ESC_GPR_CFG0_PROM_SIZE_MASK | ESC_GPR_CFG0_I2C_SCLK_EN_MASK);
    } else {
        gpr_cfg0 &= ~ESC_GPR_CFG0_EEPROM_EMU_MASK;
        gpr_cfg0 |= ESC_GPR_CFG0_I2C_SCLK_EN_MASK;
        if (config->eeprom_size_over_16kbit) {
            gpr_cfg0 |= ESC_GPR_CFG0_PROM_SIZE_MASK;
        } else {
            gpr_cfg0 &= ~ESC_GPR_CFG0_PROM_SIZE_MASK;
        }
    }
    ptr->GPR_CFG0 = gpr_cfg0;
    esc_core_enable_clock(ptr, config->core_clock_en);
    esc_phy_enable_clock(ptr, config->phy_refclk_en);
}

#if !defined(HPM_IP_FEATURE_ESC_NO_IO_CFG) || (HPM_IP_FEATURE_ESC_NO_IO_CFG == 0)
/**
 * @brief ESC assign specific function to CTRL signal
 *
 * @param[in] ptr ESC base address
 * @param[in] index CTRL signal index(0-8)
 * @param[in] func specific function
 * @param[in] invert invert signal
 */
static inline void esc_config_ctrl_signal_function(ESC_Type *ptr, uint8_t index, esc_ctrl_signal_function_t func, bool invert)
{
    ptr->IO_CFG[index] = ESC_IO_CFG_FUNC_ALT_SET(func) | ESC_IO_CFG_INVERT_SET(invert);
}
#endif

/**
 * @brief ESC config nmii_link signal source
 *
 * @param[in] ptr ESC base address
 * @param[in] link0_from_io true for signal from configured IO; false for signal from register(GPR_CFG2) value
 * @param[in] link1_from_io true for signal from configured IO; false for signal from register(GPR_CFG2) value
 * @param[in] link2_from_io true for signal from configured IO; false for signal from register(GPR_CFG2) value
 */
static inline void esc_config_nmii_link_source(ESC_Type *ptr, bool link0_from_io, bool link1_from_io, bool link2_from_io)
{
    if (link0_from_io) {
        ptr->GPR_CFG2 |= ESC_GPR_CFG2_NMII_LINK0_FROM_IO_MASK;
    } else {
        ptr->GPR_CFG2 &= ~ESC_GPR_CFG2_NMII_LINK0_FROM_IO_MASK;
        ptr->GPR_CFG2 |= ESC_GPR_CFG2_NMII_LINK0_GPR_MASK; /* config GRP to indicate LINK0 is invalid by default */
    }

    if (link1_from_io) {
        ptr->GPR_CFG2 |= ESC_GPR_CFG2_NMII_LINK1_FROM_IO_MASK;
    } else {
        ptr->GPR_CFG2 &= ~ESC_GPR_CFG2_NMII_LINK1_FROM_IO_MASK;
        ptr->GPR_CFG2 |= ESC_GPR_CFG2_NMII_LINK1_GPR_MASK; /* config GRP to indicate LINK1 is invalid by default */
    }

    if (link2_from_io) {
        ptr->GPR_CFG2 |= ESC_GPR_CFG2_NMII_LINK2_FROM_IO_MASK;
    } else {
        ptr->GPR_CFG2 &= ~ESC_GPR_CFG2_NMII_LINK2_FROM_IO_MASK;
        ptr->GPR_CFG2 |= ESC_GPR_CFG2_NMII_LINK2_GPR_MASK; /* config GRP to indicate LINK2 is invalid by default */
    }
}

/* config ESC reset request source: ESC core or GRP_REG value */
/**
 * @brief ESC config reset signal source
 *
 * @param[in] ptr ESC base address
 * @param[in] reset_from_ecat_core true for reset signal from ecat core; false for reset signal from register(GPR_CFG1) value
 */
static inline void esc_config_reset_source(ESC_Type *ptr, bool reset_from_ecat_core)
{
    if (reset_from_ecat_core) {
        ptr->GPR_CFG1 |= ESC_GPR_CFG1_RSTO_OVRD_ENJ_MASK;
    } else {
        ptr->GPR_CFG1 &= ~ESC_GPR_CFG1_RSTO_OVRD_ENJ_MASK;
    }
}

/**
 * @brief ESC generate reset signal to ESC_RESET interrupt and RESET_OUT pin
 * @note the reset signal source should be configured in esc_config_reset_source before
 *
 * @param[in] ptr ESC base address
 */
static inline void esc_pdi_reset(ESC_Type *ptr)
{
    ptr->ESC_RST_PDI = 0x52; /* R */
    ptr->ESC_RST_PDI = 0x45; /* E */
    ptr->ESC_RST_PDI = 0x53; /* S */
}

/**
 * @brief ESC set phy offset
 *
 * @param[in] ptr ESC base address
 * @param[in] offset PHY register offset
 */
static inline void esc_set_phy_offset(ESC_Type *ptr, uint8_t offset)
{
    ptr->PHY_CFG0 = (ptr->PHY_CFG0 & ~ESC_PHY_CFG0_PHY_OFFSET_VAL_MASK) | (offset << ESC_PHY_CFG0_PHY_OFFSET_VAL_SHIFT);
}

/**
 * @brief ESC configure the PHY port  RMII interface mode and the RMII 50M reference clock
 *
 * @param[in] ptr ESC base address
 * @param[in] port0 port0 configuration(esc_phy_rmii_cfg_t)
 * @param[in] port1 port1 configuration(esc_phy_rmii_cfg_t)
 * @param[in] port2 port2 configuration(esc_phy_rmii_cfg_t)
 */
void esc_config_phy_rmii(ESC_Type *ptr, esc_phy_rmii_cfg_t port0, esc_phy_rmii_cfg_t port1, esc_phy_rmii_cfg_t port2);

/**
 * @brief ESC enable PDI to access MII management
 *
 * @param[in] ptr ESC base address
 */
static inline void esc_enable_pdi_access_mii_management(ESC_Type *ptr)
{
    ptr->MIIM_PDI_ACC_STAT |= ESC_MIIM_PDI_ACC_STAT_ACC_MASK;
}

/**
 * @brief ESC disable PDI to access MII management
 *
 * @param[in] ptr ESC base address
 */
static inline void esc_disable_pdi_access_mii_management(ESC_Type *ptr)
{
    ptr->MIIM_PDI_ACC_STAT &= ~ESC_MIIM_PDI_ACC_STAT_ACC_MASK;
}

/*!
 * @brief ESC read PHY register via ESC MII Management Interface
 *
 * @param[in] ptr ESC base address
 * @param[in] phy_addr PHY address.
 * @param[in] reg_addr Register address.
 * @param[in] data PHY data returned.
 */
hpm_stat_t esc_mdio_read(ESC_Type *ptr, uint8_t phy_addr, uint8_t reg_addr, uint16_t *data);

/*!
 * @brief ESc write PHY register via ESC MII Management Interface
 *
 * @param[in] ptr ESC base address
 * @param[in] phy_addr PHY address.
 * @param[in] reg_addr Register address.
 * @param[in] data Write to PHY register.
 */
hpm_stat_t esc_mdio_write(ESC_Type *ptr, uint8_t phy_addr, uint8_t reg_addr, uint16_t data);

/*!
 * @brief ESC check eeprom loading data status
 * @note EtherCAT communication is possible even if the EEPROM is blank
 *
 * @param[in] ptr ESC base address.
 * @retval status_success: loding data successfully and correctlly.
 * @retval status_esc_eeprom_ack_error: loding  data checksum error(eeprom blank).
 * @retval status_esc_eeprom_checksum_error: no ack error.
 * @retval status_timeout: loding data timeout.
 */
hpm_stat_t esc_check_eeprom_loading(ESC_Type *ptr);

/*!
 * @brief ESC get eeprom cmd, this using in eeprom emulation function
 *
 * @param[in] ptr ESC base address
 * @return uint8_t esc_eeprom_cmd_t.
 */
static inline uint8_t esc_get_eeprom_cmd(ESC_Type *ptr)
{
    return ESC_EEPROM_CTRL_STAT_CMD_GET(ptr->EEPROM_CTRL_STAT);
}

/*!
 * @brief ESC ack eeprom cmd in eeprom emualtion function
 *
 * @param[in] ptr ESC base address
 * @param[in] cmd esc_eeprom_cmd_t
 * @param[in] ack_err eeprom ack error occurrred
 * @param[in] crc_err eeprom checksum error occurrred
 */
static inline void esc_eeprom_emulation_ack(ESC_Type *ptr, esc_eeprom_cmd_t cmd, bool ack_err, bool crc_err)
{
    uint16_t temp = ESC_EEPROM_CTRL_STAT_CMD_SET(cmd);
    if (ack_err) {
        temp |= ESC_EEPROM_CTRL_STAT_ERR_ACK_CMD_MASK;
    }
    if (crc_err) {
        temp |= ESC_EEPROM_CTRL_STAT_CKSM_ERR_MASK;
    }

    ptr->EEPROM_CTRL_STAT = temp;
}

/*!
 * @brief ESC get eeprom byte address
 *
 * @param[in] ptr ESC base address
 * @return byte address
 */
static inline uint32_t esc_get_eeprom_byte_address(ESC_Type *ptr)
{
    return (ptr->EEPROM_ADDR) << 1U;
}

/*!
 * @brief ESC get eeprom word(2 bytes) address
 *
 * @param[in] ptr ESC base address
 * @return word address
 */
static inline uint32_t esc_get_eeprom_word_address(ESC_Type *ptr)
{
    return ptr->EEPROM_ADDR;
}

/*!
 * @brief ESC read eeprom data from register, this function is using in eeprom emulation function
 *
 * @param[in] ptr ESC base address
 * @return eeprom data
 */
static inline uint64_t esc_read_eeprom_data(ESC_Type *ptr)
{
    return ptr->EEPROM_DATA;
}

/*!
 * @brief ESC write eeprom data to register, this function is using in eeprom emulation function
 *
 * @param[in] ptr ESC base address
 * @param[in] data eeprom data
 */
static inline void esc_write_eeprom_data(ESC_Type *ptr, uint64_t data)
{
    ptr->EEPROM_DATA = data;
}

/*!
 * @brief ESC config latch0 signal source
 *
 * @param[in] ptr ESC base address
 * @param[in] latch0_from_ntm true for signal from ntm system, false for signal from IO
 */
static inline void esc_config_latch0_source(ESC_Type *ptr, bool latch0_from_ntm)
{
    if (latch0_from_ntm) {
        ptr->GPR_CFG1 &= ~ESC_GPR_CFG1_LATCH0_FROM_IO_MASK;
    } else {
        ptr->GPR_CFG1 |= ESC_GPR_CFG1_LATCH0_FROM_IO_MASK;
    }
}

/*!
 * @brief ESC config latch1 signal source
 *
 * @param[in] ptr ESC base address
 * @param[in] latch0_from_trigmux true for signal from trigmux system, false for signal from IO
 */
static inline void esc_config_latch1_source(ESC_Type *ptr, bool latch0_from_trigmux)
{
    if (latch0_from_trigmux) {
        ptr->GPR_CFG1 &= ~ESC_GPR_CFG1_LATCH1_FROM_IO_MASK;
    } else {
        ptr->GPR_CFG1 |= ESC_GPR_CFG1_LATCH1_FROM_IO_MASK;
    }
}

/*!
 * @brief ESC enable specific IRQ sources
 *
 * Note: The ESC(PDI) IRQ is always enabled, and this API is only used to enable sync0/sync1 and reset irq.
 * Use esc_irq_mask_t enum values or combine them with | operator.
 *
 * @param[in] ptr ESC base address
 * @param[in] irq_mask IRQ mask to enable (esc_irq_mask_t enum values)
 */
static inline void esc_enable_irq(ESC_Type *ptr, esc_irq_mask_t irq_mask)
{
    ptr->GPR_CFG1 |= (irq_mask & esc_irq_mask_all);
}

/*!
 * @brief ESC disable specific IRQ sources
 *
 * Note: The ESC(PDI) IRQ is always enabled, and this API is only used to disable sync0/sync1 and reset irq.
 * Use esc_irq_mask_t enum values or combine them with | operator.
 *
 * @param[in] ptr ESC base address
 * @param[in] irq_mask IRQ mask to disable (esc_irq_mask_t enum values)
 */
static inline void esc_disable_irq(ESC_Type *ptr, esc_irq_mask_t irq_mask)
{
    ptr->GPR_CFG1 &= ~(irq_mask & esc_irq_mask_all);
}

#if defined(HPM_IP_FEATURE_ESC_SYNC_IRQ_MASK) && HPM_IP_FEATURE_ESC_SYNC_IRQ_MASK
/*!
 * @brief ESC map sync irq to pdi irq
 *
 * Note: this API will change bit3 and bit7 value of 0x151 register
 *
 * @param[in] ptr ESC base address
 * @param[in] sync0_irq true: map sync0 irq to pdi irq in 0x151 register
 * @param[in] sync1_irq true: map sync1 irq to pdi irq in 0x151 register
 */
static inline void esc_enable_sync_irq_to_pdi_irq(ESC_Type *ptr, bool sync0_irq, bool sync1_irq)
{
    ptr->GPR_CFG0 = (ptr->GPR_CFG0 & ~(ESC_GPR_CFG0_SYNC0_PDI_IRQEN_MASK | ESC_GPR_CFG0_SYNC1_PDI_IRQEN_MASK))
                     | (ESC_GPR_CFG0_SYNC0_PDI_IRQEN_SET(sync0_irq))
                     | (ESC_GPR_CFG0_SYNC1_PDI_IRQEN_SET(sync1_irq));
}
#endif

#if defined(HPM_IP_FEATURE_ESC_PORT_DIS) && HPM_IP_FEATURE_ESC_PORT_DIS
/*!
 * @brief ESC change port implementation description
 *
 * Note: this API will change the value of 0x7 register to change port implementation description
 *
 * @param[in] ptr ESC base address
 * @param[in] port0 true: change port0 to not implemented in port description register
 * @param[in] port1 true: change port1 to not implemented in port description register
 * @param[in] port2 true: change port2 to not implemented in port description register
 */
static inline void esc_change_port_description(ESC_Type *ptr, bool port0, bool port1, bool port2)
{
    ptr->GPR_CFG0 = (ptr->GPR_CFG0 & ~(ESC_GPR_CFG0_PORT0_DIS_MASK | ESC_GPR_CFG0_PORT1_DIS_MASK | ESC_GPR_CFG0_PORT2_DIS_MASK))
                     | (ESC_GPR_CFG0_PORT0_DIS_SET(port0))
                     | (ESC_GPR_CFG0_PORT1_DIS_SET(port1))
                     | (ESC_GPR_CFG0_PORT2_DIS_SET(port2));
}
#endif

#if defined(HPM_IP_FEATURE_ESC_SYNC_LENGTH_CONFIG) && HPM_IP_FEATURE_ESC_SYNC_LENGTH_CONFIG
/*!
 * @brief ESC config sync signal pulse length
 *
 * @param[in] ptr ESC base address
 * @param[in] length_in_ns sync signal pulse length in nanoseconds
 */
static inline void esc_config_sync_signal_length(ESC_Type *ptr, uint16_t length_in_ns)
{
    ptr->GPR_CFG2 = (ptr->GPR_CFG2 & ~ESC_GPR_CFG2_SYNC_LENGTH_MASK) | ESC_GPR_CFG2_SYNC_LENGTH_SET(length_in_ns / 10);
}
#endif

#if defined(HPM_IP_FEATURE_ESC_ASYNC_ACCESS) && HPM_IP_FEATURE_ESC_ASYNC_ACCESS
/*!
 * @brief ESC check whether the asynchronous access is in progress
 *
 * @param[in] ptr ESC base address
 * @retval true the core is processing an asynchronous access
 * @retval false the asynchronous access is complete
 */
static inline bool esc_async_is_busy(ESC_Type *ptr)
{
    return (ptr->CORE_STATUS & ESC_CORE_STATUS_BUSY_MASK) != 0U;
}

/*!
 * @brief ESC read core register by byte asynchronously
 *
 * Note: unlike a direct read which holds the bus for about 500ns, the asynchronous
 * access returns immediately and the ESC core performs the actual register read
 * in background.
 *
 * @param[in] ptr ESC base address
 * @param[in] offset offset of core register space, from 0x0 to 0xFFFF
 * @param[out] data register value read
 */
void esc_async_read_byte(ESC_Type *ptr, uint32_t offset, uint8_t *data);

/*!
 * @brief ESC read core register by half word asynchronously
 *
 * @param[in] ptr ESC base address
 * @param[in] offset offset of core register space, from 0x0 to 0xFFFE (2-byte aligned)
 * @param[out] data register value read
 */
void esc_async_read_half_word(ESC_Type *ptr, uint32_t offset, uint16_t *data);

/*!
 * @brief ESC read core register by word asynchronously
 *
 * @param[in] ptr ESC base address
 * @param[in] offset offset of core register space, from 0x0 to 0xFFFC (4-byte aligned)
 * @param[out] data register value read
 */
void esc_async_read_word(ESC_Type *ptr, uint32_t offset, uint32_t *data);

/*!
 * @brief ESC read core register space asynchronously with data length
 *
 * Note: the access is split into word, half word and byte accesses for
 * the highest efficiency, e.g. length of 7 is accessed as 4 + 2 + 1 bytes.
 *
 * @param[in] ptr ESC base address
 * @param[in] offset offset of core register space, from 0x0 to 0xFFFF
 * @param[out] buffer buffer to store the data read
 * @param[in] len data length in byte
 */
void esc_async_read(ESC_Type *ptr, uint32_t offset, void *buffer, uint32_t len);

/*!
 * @brief ESC write core register by byte asynchronously
 *
 * Note: this API waits until the previous asynchronous access completes, then triggers
 * the write and waits until this write is taken by the core.
 *
 * @param[in] ptr ESC base address
 * @param[in] offset offset of core register space, from 0x0 to 0xFFFF
 * @param[in] data data to write
 */
void esc_async_write_byte(ESC_Type *ptr, uint32_t offset, uint8_t data);

/*!
 * @brief ESC write core register by half word asynchronously
 *
 * @param[in] ptr ESC base address
 * @param[in] offset offset of core register space, from 0x0 to 0xFFFE (2-byte aligned)
 * @param[in] data data to write
 */
void esc_async_write_half_word(ESC_Type *ptr, uint32_t offset, uint16_t data);

/*!
 * @brief ESC write core register by word asynchronously
 *
 * @param[in] ptr ESC base address
 * @param[in] offset offset of core register space, from 0x0 to 0xFFFC (4-byte aligned)
 * @param[in] data data to write
 */
void esc_async_write_word(ESC_Type *ptr, uint32_t offset, uint32_t data);

/*!
 * @brief ESC write core register space asynchronously with data length
 *
 * Note: the access is split into word, half word and byte accesses for
 * the highest efficiency, e.g. length of 7 is accessed as 4 + 2 + 1 bytes.
 * This API returns after all the data is written to the core register space.
 *
 * @param[in] ptr ESC base address
 * @param[in] offset offset of core register space, from 0x0 to 0xFFFF
 * @param[in] buffer data to write
 * @param[in] len data length in byte
 */
void esc_async_write(ESC_Type *ptr, uint32_t offset, const void *buffer, uint32_t len);

/*!
 * @brief ESC get the AL event requested register(0x220) asynchronously
 *
 * @param[in] ptr ESC base address
 * @return AL event requested register value
 */
uint16_t esc_async_get_al_event(ESC_Type *ptr);
#endif

#ifdef __cplusplus
}
#endif
/**
 * @}
 */
#endif /* HPM_ESC_DRV_H */
