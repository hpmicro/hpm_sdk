/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */


#ifndef HPM_DHC_H
#define HPM_DHC_H

typedef struct {
    HPM_REG_RW uint32_t GLB_CFG0;                    /* 0x0: glb_cfg0 */
    HPM_REG_RO uint8_t  RESERVED0[4];                /* 0x4 - 0x7: Reserved */
    HPM_REG_RW uint32_t DATA_CFG;                    /* 0x8: data_cfg */
    HPM_REG_RW uint32_t DATA_EN;                     /* 0xC: data_en */
    HPM_REG_RW uint32_t DATA_OE;                     /* 0x10: data_oe */
    HPM_REG_RW uint32_t DATA_POL;                    /* 0x14: data_pol */
    HPM_REG_RW uint32_t TIME_CFG;                    /* 0x18: time_cfg */
    HPM_REG_RW uint32_t CLK_CFG;                     /* 0x1C: clk_cfg */
    HPM_REG_RW uint32_t CS_CFG;                      /* 0x20: cs_cfg */
    HPM_REG_RW uint32_t CS_SEL;                      /* 0x24: cs_sel */
    HPM_REG_RW uint32_t TRANS_CFG;                   /* 0x28:  */
    HPM_REG_RO uint8_t  RESERVED1[20];               /* 0x2C - 0x3F: Reserved */
    HPM_REG_WO uint32_t IRQ_STS;                     /* 0x40: irq_sts */
    HPM_REG_RW uint32_t IRQ_EN;                      /* 0x44: irq_en */
    HPM_REG_RO uint8_t  RESERVED2[8];                /* 0x48 - 0x4F: Reserved */
    HPM_REG_RW uint32_t TXDATA;                      /* 0x50: txdata */
    HPM_REG_RW uint32_t RXDATA;                      /* 0x54: rxdata */
} DHC_Type;


/* Bitfield definition for register: GLB_CFG0 */
/*
 * TRANS_RESET (WO)
 *
 * set to reset the transfer, clear dma_req/internal fifo/counter, auto clear
 */
#define DHC_GLB_CFG0_TRANS_RESET_MASK (0x80000000UL)
#define DHC_GLB_CFG0_TRANS_RESET_SHIFT (31U)
#define DHC_GLB_CFG0_TRANS_RESET_SET(x) (((uint32_t)(x) << DHC_GLB_CFG0_TRANS_RESET_SHIFT) & DHC_GLB_CFG0_TRANS_RESET_MASK)
#define DHC_GLB_CFG0_TRANS_RESET_GET(x) (((uint32_t)(x) & DHC_GLB_CFG0_TRANS_RESET_MASK) >> DHC_GLB_CFG0_TRANS_RESET_SHIFT)

/*
 * TX_DMA_EN (RW)
 *
 */
#define DHC_GLB_CFG0_TX_DMA_EN_MASK (0x20U)
#define DHC_GLB_CFG0_TX_DMA_EN_SHIFT (5U)
#define DHC_GLB_CFG0_TX_DMA_EN_SET(x) (((uint32_t)(x) << DHC_GLB_CFG0_TX_DMA_EN_SHIFT) & DHC_GLB_CFG0_TX_DMA_EN_MASK)
#define DHC_GLB_CFG0_TX_DMA_EN_GET(x) (((uint32_t)(x) & DHC_GLB_CFG0_TX_DMA_EN_MASK) >> DHC_GLB_CFG0_TX_DMA_EN_SHIFT)

/*
 * RX_DMA_EN (RW)
 *
 */
#define DHC_GLB_CFG0_RX_DMA_EN_MASK (0x10U)
#define DHC_GLB_CFG0_RX_DMA_EN_SHIFT (4U)
#define DHC_GLB_CFG0_RX_DMA_EN_SET(x) (((uint32_t)(x) << DHC_GLB_CFG0_RX_DMA_EN_SHIFT) & DHC_GLB_CFG0_RX_DMA_EN_MASK)
#define DHC_GLB_CFG0_RX_DMA_EN_GET(x) (((uint32_t)(x) & DHC_GLB_CFG0_RX_DMA_EN_MASK) >> DHC_GLB_CFG0_RX_DMA_EN_SHIFT)

/*
 * MODE_CFG (RW)
 *
 * 0: level encoding mode
 * 1: pulse width encoding mode
 */
#define DHC_GLB_CFG0_MODE_CFG_MASK (0x1U)
#define DHC_GLB_CFG0_MODE_CFG_SHIFT (0U)
#define DHC_GLB_CFG0_MODE_CFG_SET(x) (((uint32_t)(x) << DHC_GLB_CFG0_MODE_CFG_SHIFT) & DHC_GLB_CFG0_MODE_CFG_MASK)
#define DHC_GLB_CFG0_MODE_CFG_GET(x) (((uint32_t)(x) & DHC_GLB_CFG0_MODE_CFG_MASK) >> DHC_GLB_CFG0_MODE_CFG_SHIFT)

/* Bitfield definition for register: DATA_CFG */
/*
 * TXBIGENDIAN (RW)
 *
 * default big endian(bit7 first); clr to use little endian(bit 0 first)
 */
#define DHC_DATA_CFG_TXBIGENDIAN_MASK (0x400U)
#define DHC_DATA_CFG_TXBIGENDIAN_SHIFT (10U)
#define DHC_DATA_CFG_TXBIGENDIAN_SET(x) (((uint32_t)(x) << DHC_DATA_CFG_TXBIGENDIAN_SHIFT) & DHC_DATA_CFG_TXBIGENDIAN_MASK)
#define DHC_DATA_CFG_TXBIGENDIAN_GET(x) (((uint32_t)(x) & DHC_DATA_CFG_TXBIGENDIAN_MASK) >> DHC_DATA_CFG_TXBIGENDIAN_SHIFT)

/*
 * TXD_FORMAT (RW)
 *
 * define the byte number in each 32bit txdata, 0 for 1byte; 1 for 2byte; 3 for 4byte;  2 is reserved
 */
#define DHC_DATA_CFG_TXD_FORMAT_MASK (0x300U)
#define DHC_DATA_CFG_TXD_FORMAT_SHIFT (8U)
#define DHC_DATA_CFG_TXD_FORMAT_SET(x) (((uint32_t)(x) << DHC_DATA_CFG_TXD_FORMAT_SHIFT) & DHC_DATA_CFG_TXD_FORMAT_MASK)
#define DHC_DATA_CFG_TXD_FORMAT_GET(x) (((uint32_t)(x) & DHC_DATA_CFG_TXD_FORMAT_MASK) >> DHC_DATA_CFG_TXD_FORMAT_SHIFT)

/*
 * RXBIGENDIAN (RW)
 *
 * default big endian(bit7 first); clr to use little endian(bit 0 first)
 */
#define DHC_DATA_CFG_RXBIGENDIAN_MASK (0x4U)
#define DHC_DATA_CFG_RXBIGENDIAN_SHIFT (2U)
#define DHC_DATA_CFG_RXBIGENDIAN_SET(x) (((uint32_t)(x) << DHC_DATA_CFG_RXBIGENDIAN_SHIFT) & DHC_DATA_CFG_RXBIGENDIAN_MASK)
#define DHC_DATA_CFG_RXBIGENDIAN_GET(x) (((uint32_t)(x) & DHC_DATA_CFG_RXBIGENDIAN_MASK) >> DHC_DATA_CFG_RXBIGENDIAN_SHIFT)

/*
 * RXD_FORMAT (RW)
 *
 * define the byte number in each 32bit rxdata, 0 for 1byte; 1 for 2byte; 3 for 4byte;  2 is reserved
 */
#define DHC_DATA_CFG_RXD_FORMAT_MASK (0x3U)
#define DHC_DATA_CFG_RXD_FORMAT_SHIFT (0U)
#define DHC_DATA_CFG_RXD_FORMAT_SET(x) (((uint32_t)(x) << DHC_DATA_CFG_RXD_FORMAT_SHIFT) & DHC_DATA_CFG_RXD_FORMAT_MASK)
#define DHC_DATA_CFG_RXD_FORMAT_GET(x) (((uint32_t)(x) & DHC_DATA_CFG_RXD_FORMAT_MASK) >> DHC_DATA_CFG_RXD_FORMAT_SHIFT)

/* Bitfield definition for register: DATA_EN */
/*
 * DATA_EN (RW)
 *
 * set to enable related pad as input or output
 */
#define DHC_DATA_EN_DATA_EN_MASK (0xFFFFFFFFUL)
#define DHC_DATA_EN_DATA_EN_SHIFT (0U)
#define DHC_DATA_EN_DATA_EN_SET(x) (((uint32_t)(x) << DHC_DATA_EN_DATA_EN_SHIFT) & DHC_DATA_EN_DATA_EN_MASK)
#define DHC_DATA_EN_DATA_EN_GET(x) (((uint32_t)(x) & DHC_DATA_EN_DATA_EN_MASK) >> DHC_DATA_EN_DATA_EN_SHIFT)

/* Bitfield definition for register: DATA_OE */
/*
 * DATA_OE (RW)
 *
 * set to enable related pad output
 */
#define DHC_DATA_OE_DATA_OE_MASK (0xFFFFFFFFUL)
#define DHC_DATA_OE_DATA_OE_SHIFT (0U)
#define DHC_DATA_OE_DATA_OE_SET(x) (((uint32_t)(x) << DHC_DATA_OE_DATA_OE_SHIFT) & DHC_DATA_OE_DATA_OE_MASK)
#define DHC_DATA_OE_DATA_OE_GET(x) (((uint32_t)(x) & DHC_DATA_OE_DATA_OE_MASK) >> DHC_DATA_OE_DATA_OE_SHIFT)

/* Bitfield definition for register: DATA_POL */
/*
 * DATA_POL (RW)
 *
 * set to invert input or output data
 */
#define DHC_DATA_POL_DATA_POL_MASK (0xFFFFFFFFUL)
#define DHC_DATA_POL_DATA_POL_SHIFT (0U)
#define DHC_DATA_POL_DATA_POL_SET(x) (((uint32_t)(x) << DHC_DATA_POL_DATA_POL_SHIFT) & DHC_DATA_POL_DATA_POL_MASK)
#define DHC_DATA_POL_DATA_POL_GET(x) (((uint32_t)(x) & DHC_DATA_POL_DATA_POL_MASK) >> DHC_DATA_POL_DATA_POL_SHIFT)

/* Bitfield definition for register: TIME_CFG */
/*
 * CS2CK (RW)
 *
 * initial value of clk_cnt, in unit of prediv, can control negedge of cs to posedge of clock, which delay time is (255 - cs2ck + clk_low ) clk_cnt.
 * Note: cs2ck shoud greater than (clk_low + clk_high), default 0 for clk_low time.
 */
#define DHC_TIME_CFG_CS2CK_MASK (0xFF000000UL)
#define DHC_TIME_CFG_CS2CK_SHIFT (24U)
#define DHC_TIME_CFG_CS2CK_SET(x) (((uint32_t)(x) << DHC_TIME_CFG_CS2CK_SHIFT) & DHC_TIME_CFG_CS2CK_MASK)
#define DHC_TIME_CFG_CS2CK_GET(x) (((uint32_t)(x) & DHC_TIME_CFG_CS2CK_MASK) >> DHC_TIME_CFG_CS2CK_SHIFT)

/*
 * CK2CS (RW)
 *
 * posedge of cs to end of last clock negedge, in unit of prediv
 */
#define DHC_TIME_CFG_CK2CS_MASK (0xFF0000UL)
#define DHC_TIME_CFG_CK2CS_SHIFT (16U)
#define DHC_TIME_CFG_CK2CS_SET(x) (((uint32_t)(x) << DHC_TIME_CFG_CK2CS_SHIFT) & DHC_TIME_CFG_CK2CS_MASK)
#define DHC_TIME_CFG_CK2CS_GET(x) (((uint32_t)(x) & DHC_TIME_CFG_CK2CS_MASK) >> DHC_TIME_CFG_CK2CS_SHIFT)

/*
 * D0EDGE (RW)
 *
 * 0 for negedge, 1 for posedge
 * level encoding mode:
 *   data output (tx) edge base point.
 * pulse width encoding mode:
 *   data 0 edge base point.
 */
#define DHC_TIME_CFG_D0EDGE_MASK (0x8000U)
#define DHC_TIME_CFG_D0EDGE_SHIFT (15U)
#define DHC_TIME_CFG_D0EDGE_SET(x) (((uint32_t)(x) << DHC_TIME_CFG_D0EDGE_SHIFT) & DHC_TIME_CFG_D0EDGE_MASK)
#define DHC_TIME_CFG_D0EDGE_GET(x) (((uint32_t)(x) & DHC_TIME_CFG_D0EDGE_MASK) >> DHC_TIME_CFG_D0EDGE_SHIFT)

/*
 * CK2D0 (RW)
 *
 * level encoding mode:
 *   edge of clock to data output, in unit of prediv
 * pulse width encoding mode:
 *   edge of clock to data 0 negedge point
 * NOTE, this value should less than the next half clock cycle(clk_low or clk_high)
 */
#define DHC_TIME_CFG_CK2D0_MASK (0x7F00U)
#define DHC_TIME_CFG_CK2D0_SHIFT (8U)
#define DHC_TIME_CFG_CK2D0_SET(x) (((uint32_t)(x) << DHC_TIME_CFG_CK2D0_SHIFT) & DHC_TIME_CFG_CK2D0_MASK)
#define DHC_TIME_CFG_CK2D0_GET(x) (((uint32_t)(x) & DHC_TIME_CFG_CK2D0_MASK) >> DHC_TIME_CFG_CK2D0_SHIFT)

/*
 * D1EDGE (RW)
 *
 * 0 for negedge, 1 for posedge
 * level encoding mode:
 *   data input (rx) edge base point.
 * pulse width encoding mode
 *   data 1 edge base point.
 */
#define DHC_TIME_CFG_D1EDGE_MASK (0x80U)
#define DHC_TIME_CFG_D1EDGE_SHIFT (7U)
#define DHC_TIME_CFG_D1EDGE_SET(x) (((uint32_t)(x) << DHC_TIME_CFG_D1EDGE_SHIFT) & DHC_TIME_CFG_D1EDGE_MASK)
#define DHC_TIME_CFG_D1EDGE_GET(x) (((uint32_t)(x) & DHC_TIME_CFG_D1EDGE_MASK) >> DHC_TIME_CFG_D1EDGE_SHIFT)

/*
 * CK2D1 (RW)
 *
 * level encoding mode:
 *   edge of clock to data input latch point
 * pulse width encoding mode:
 *   edge of clock to data 1 negedge point
 * NOTE, this value should less than the next half clock cycle(clk_low or clk_high)
 */
#define DHC_TIME_CFG_CK2D1_MASK (0x7FU)
#define DHC_TIME_CFG_CK2D1_SHIFT (0U)
#define DHC_TIME_CFG_CK2D1_SET(x) (((uint32_t)(x) << DHC_TIME_CFG_CK2D1_SHIFT) & DHC_TIME_CFG_CK2D1_MASK)
#define DHC_TIME_CFG_CK2D1_GET(x) (((uint32_t)(x) & DHC_TIME_CFG_CK2D1_MASK) >> DHC_TIME_CFG_CK2D1_SHIFT)

/* Bitfield definition for register: CLK_CFG */
/*
 * PAD_OE_CLK (RW)
 *
 */
#define DHC_CLK_CFG_PAD_OE_CLK_MASK (0x40000000UL)
#define DHC_CLK_CFG_PAD_OE_CLK_SHIFT (30U)
#define DHC_CLK_CFG_PAD_OE_CLK_SET(x) (((uint32_t)(x) << DHC_CLK_CFG_PAD_OE_CLK_SHIFT) & DHC_CLK_CFG_PAD_OE_CLK_MASK)
#define DHC_CLK_CFG_PAD_OE_CLK_GET(x) (((uint32_t)(x) & DHC_CLK_CFG_PAD_OE_CLK_MASK) >> DHC_CLK_CFG_PAD_OE_CLK_SHIFT)

/*
 * CLK_VALUE (RW)
 *
 */
#define DHC_CLK_CFG_CLK_VALUE_MASK (0x20000000UL)
#define DHC_CLK_CFG_CLK_VALUE_SHIFT (29U)
#define DHC_CLK_CFG_CLK_VALUE_SET(x) (((uint32_t)(x) << DHC_CLK_CFG_CLK_VALUE_SHIFT) & DHC_CLK_CFG_CLK_VALUE_MASK)
#define DHC_CLK_CFG_CLK_VALUE_GET(x) (((uint32_t)(x) & DHC_CLK_CFG_CLK_VALUE_MASK) >> DHC_CLK_CFG_CLK_VALUE_SHIFT)

/*
 * FORCE_CLK (RW)
 *
 * set to force clk to clk_value
 */
#define DHC_CLK_CFG_FORCE_CLK_MASK (0x10000000UL)
#define DHC_CLK_CFG_FORCE_CLK_SHIFT (28U)
#define DHC_CLK_CFG_FORCE_CLK_SET(x) (((uint32_t)(x) << DHC_CLK_CFG_FORCE_CLK_SHIFT) & DHC_CLK_CFG_FORCE_CLK_MASK)
#define DHC_CLK_CFG_FORCE_CLK_GET(x) (((uint32_t)(x) & DHC_CLK_CFG_FORCE_CLK_MASK) >> DHC_CLK_CFG_FORCE_CLK_SHIFT)

/*
 * CLKO_POL (RW)
 *
 * set to invert clock output
 */
#define DHC_CLK_CFG_CLKO_POL_MASK (0x2000000UL)
#define DHC_CLK_CFG_CLKO_POL_SHIFT (25U)
#define DHC_CLK_CFG_CLKO_POL_SET(x) (((uint32_t)(x) << DHC_CLK_CFG_CLKO_POL_SHIFT) & DHC_CLK_CFG_CLKO_POL_MASK)
#define DHC_CLK_CFG_CLKO_POL_GET(x) (((uint32_t)(x) & DHC_CLK_CFG_CLKO_POL_MASK) >> DHC_CLK_CFG_CLKO_POL_SHIFT)

/*
 * PREDIV (RW)
 *
 * 0 to use bus clock; 1 for div2;
 */
#define DHC_CLK_CFG_PREDIV_MASK (0xFF0000UL)
#define DHC_CLK_CFG_PREDIV_SHIFT (16U)
#define DHC_CLK_CFG_PREDIV_SET(x) (((uint32_t)(x) << DHC_CLK_CFG_PREDIV_SHIFT) & DHC_CLK_CFG_PREDIV_MASK)
#define DHC_CLK_CFG_PREDIV_GET(x) (((uint32_t)(x) & DHC_CLK_CFG_PREDIV_MASK) >> DHC_CLK_CFG_PREDIV_SHIFT)

/*
 * CLK_LOW (RW)
 *
 * 0 for 1 clock cycle(in unit of prediv), 1 for 2 clock cycle
 */
#define DHC_CLK_CFG_CLK_LOW_MASK (0xFF00U)
#define DHC_CLK_CFG_CLK_LOW_SHIFT (8U)
#define DHC_CLK_CFG_CLK_LOW_SET(x) (((uint32_t)(x) << DHC_CLK_CFG_CLK_LOW_SHIFT) & DHC_CLK_CFG_CLK_LOW_MASK)
#define DHC_CLK_CFG_CLK_LOW_GET(x) (((uint32_t)(x) & DHC_CLK_CFG_CLK_LOW_MASK) >> DHC_CLK_CFG_CLK_LOW_SHIFT)

/*
 * CLK_HIG (RW)
 *
 */
#define DHC_CLK_CFG_CLK_HIG_MASK (0xFFU)
#define DHC_CLK_CFG_CLK_HIG_SHIFT (0U)
#define DHC_CLK_CFG_CLK_HIG_SET(x) (((uint32_t)(x) << DHC_CLK_CFG_CLK_HIG_SHIFT) & DHC_CLK_CFG_CLK_HIG_MASK)
#define DHC_CLK_CFG_CLK_HIG_GET(x) (((uint32_t)(x) & DHC_CLK_CFG_CLK_HIG_MASK) >> DHC_CLK_CFG_CLK_HIG_SHIFT)

/* Bitfield definition for register: CS_CFG */
/*
 * LINK_NUM (RW)
 *
 * Number of devices on each data line. CS output is automatically re-enabled after link_num*8 output clock cycles. This field is typically used together with oe_dis_point.
 */
#define DHC_CS_CFG_LINK_NUM_MASK (0x1F0000UL)
#define DHC_CS_CFG_LINK_NUM_SHIFT (16U)
#define DHC_CS_CFG_LINK_NUM_SET(x) (((uint32_t)(x) << DHC_CS_CFG_LINK_NUM_SHIFT) & DHC_CS_CFG_LINK_NUM_MASK)
#define DHC_CS_CFG_LINK_NUM_GET(x) (((uint32_t)(x) & DHC_CS_CFG_LINK_NUM_MASK) >> DHC_CS_CFG_LINK_NUM_SHIFT)

/*
 * WAKEUP_LEN (RW)
 *
 * When CS is configured as an input, a low level on CS can be used for wakeup detection. A wakeup interrupt is generated when CS remains low for more than wakeup_len output clock cycles.
 * Set to 0 to disable wakeup detection.
 * To detect the CS wakeup signal, clear pad_oe_cs to disable CS output and enable the pull-up on the CS pin.
 */
#define DHC_CS_CFG_WAKEUP_LEN_MASK (0xFF00U)
#define DHC_CS_CFG_WAKEUP_LEN_SHIFT (8U)
#define DHC_CS_CFG_WAKEUP_LEN_SET(x) (((uint32_t)(x) << DHC_CS_CFG_WAKEUP_LEN_SHIFT) & DHC_CS_CFG_WAKEUP_LEN_MASK)
#define DHC_CS_CFG_WAKEUP_LEN_GET(x) (((uint32_t)(x) & DHC_CS_CFG_WAKEUP_LEN_MASK) >> DHC_CS_CFG_WAKEUP_LEN_SHIFT)

/*
 * PAD_OE_CS (RW)
 *
 * CS pin output enable.
 */
#define DHC_CS_CFG_PAD_OE_CS_MASK (0x10U)
#define DHC_CS_CFG_PAD_OE_CS_SHIFT (4U)
#define DHC_CS_CFG_PAD_OE_CS_SET(x) (((uint32_t)(x) << DHC_CS_CFG_PAD_OE_CS_SHIFT) & DHC_CS_CFG_PAD_OE_CS_MASK)
#define DHC_CS_CFG_PAD_OE_CS_GET(x) (((uint32_t)(x) & DHC_CS_CFG_PAD_OE_CS_MASK) >> DHC_CS_CFG_PAD_OE_CS_SHIFT)

/*
 * OE_DIS_POINT (RW)
 *
 * CS output will disable after oe_dis_point output clock cycles. CS output is automatically re-enabled after link_num*8 output clock cycles.
 * To receive data on CS, enable the loopback function on the CS pin.
 */
#define DHC_CS_CFG_OE_DIS_POINT_MASK (0xFU)
#define DHC_CS_CFG_OE_DIS_POINT_SHIFT (0U)
#define DHC_CS_CFG_OE_DIS_POINT_SET(x) (((uint32_t)(x) << DHC_CS_CFG_OE_DIS_POINT_SHIFT) & DHC_CS_CFG_OE_DIS_POINT_MASK)
#define DHC_CS_CFG_OE_DIS_POINT_GET(x) (((uint32_t)(x) & DHC_CS_CFG_OE_DIS_POINT_MASK) >> DHC_CS_CFG_OE_DIS_POINT_SHIFT)

/* Bitfield definition for register: CS_SEL */
/*
 * CS_SEL (RW)
 *
 * Set a bit to 1 to use the corresponding data pin as CS.
 * To receive data on CS, set the corresponding data_en bit to 1 and data_oe bit to 0.
 */
#define DHC_CS_SEL_CS_SEL_MASK (0xFFFFFFFFUL)
#define DHC_CS_SEL_CS_SEL_SHIFT (0U)
#define DHC_CS_SEL_CS_SEL_SET(x) (((uint32_t)(x) << DHC_CS_SEL_CS_SEL_SHIFT) & DHC_CS_SEL_CS_SEL_MASK)
#define DHC_CS_SEL_CS_SEL_GET(x) (((uint32_t)(x) & DHC_CS_SEL_CS_SEL_MASK) >> DHC_CS_SEL_CS_SEL_SHIFT)

/* Bitfield definition for register: TRANS_CFG */
/*
 * SW_START (WO)
 *
 */
#define DHC_TRANS_CFG_SW_START_MASK (0x80000000UL)
#define DHC_TRANS_CFG_SW_START_SHIFT (31U)
#define DHC_TRANS_CFG_SW_START_SET(x) (((uint32_t)(x) << DHC_TRANS_CFG_SW_START_SHIFT) & DHC_TRANS_CFG_SW_START_MASK)
#define DHC_TRANS_CFG_SW_START_GET(x) (((uint32_t)(x) & DHC_TRANS_CFG_SW_START_MASK) >> DHC_TRANS_CFG_SW_START_SHIFT)

/*
 * TRIGGER_ENABLE (RW)
 *
 * set to use external trigger signal to start the transfer
 */
#define DHC_TRANS_CFG_TRIGGER_ENABLE_MASK (0x8000000UL)
#define DHC_TRANS_CFG_TRIGGER_ENABLE_SHIFT (27U)
#define DHC_TRANS_CFG_TRIGGER_ENABLE_SET(x) (((uint32_t)(x) << DHC_TRANS_CFG_TRIGGER_ENABLE_SHIFT) & DHC_TRANS_CFG_TRIGGER_ENABLE_MASK)
#define DHC_TRANS_CFG_TRIGGER_ENABLE_GET(x) (((uint32_t)(x) & DHC_TRANS_CFG_TRIGGER_ENABLE_MASK) >> DHC_TRANS_CFG_TRIGGER_ENABLE_SHIFT)

/*
 * BURST_CFG (RW)
 *
 * send configured bursts total bits。
 * set to FFFFFF for continual bursts
 */
#define DHC_TRANS_CFG_BURST_CFG_MASK (0xFFFFFFUL)
#define DHC_TRANS_CFG_BURST_CFG_SHIFT (0U)
#define DHC_TRANS_CFG_BURST_CFG_SET(x) (((uint32_t)(x) << DHC_TRANS_CFG_BURST_CFG_SHIFT) & DHC_TRANS_CFG_BURST_CFG_MASK)
#define DHC_TRANS_CFG_BURST_CFG_GET(x) (((uint32_t)(x) & DHC_TRANS_CFG_BURST_CFG_MASK) >> DHC_TRANS_CFG_BURST_CFG_SHIFT)

/* Bitfield definition for register: IRQ_STS */
/*
 * TRANS_END (W1C)
 *
 */
#define DHC_IRQ_STS_TRANS_END_MASK (0x2U)
#define DHC_IRQ_STS_TRANS_END_SHIFT (1U)
#define DHC_IRQ_STS_TRANS_END_SET(x) (((uint32_t)(x) << DHC_IRQ_STS_TRANS_END_SHIFT) & DHC_IRQ_STS_TRANS_END_MASK)
#define DHC_IRQ_STS_TRANS_END_GET(x) (((uint32_t)(x) & DHC_IRQ_STS_TRANS_END_MASK) >> DHC_IRQ_STS_TRANS_END_SHIFT)

/*
 * WAKEUP (W1C)
 *
 */
#define DHC_IRQ_STS_WAKEUP_MASK (0x1U)
#define DHC_IRQ_STS_WAKEUP_SHIFT (0U)
#define DHC_IRQ_STS_WAKEUP_SET(x) (((uint32_t)(x) << DHC_IRQ_STS_WAKEUP_SHIFT) & DHC_IRQ_STS_WAKEUP_MASK)
#define DHC_IRQ_STS_WAKEUP_GET(x) (((uint32_t)(x) & DHC_IRQ_STS_WAKEUP_MASK) >> DHC_IRQ_STS_WAKEUP_SHIFT)

/* Bitfield definition for register: IRQ_EN */
/*
 * TRANS_END_EN (RW)
 *
 */
#define DHC_IRQ_EN_TRANS_END_EN_MASK (0x2U)
#define DHC_IRQ_EN_TRANS_END_EN_SHIFT (1U)
#define DHC_IRQ_EN_TRANS_END_EN_SET(x) (((uint32_t)(x) << DHC_IRQ_EN_TRANS_END_EN_SHIFT) & DHC_IRQ_EN_TRANS_END_EN_MASK)
#define DHC_IRQ_EN_TRANS_END_EN_GET(x) (((uint32_t)(x) & DHC_IRQ_EN_TRANS_END_EN_MASK) >> DHC_IRQ_EN_TRANS_END_EN_SHIFT)

/*
 * WAKEUP_EN (RW)
 *
 */
#define DHC_IRQ_EN_WAKEUP_EN_MASK (0x1U)
#define DHC_IRQ_EN_WAKEUP_EN_SHIFT (0U)
#define DHC_IRQ_EN_WAKEUP_EN_SET(x) (((uint32_t)(x) << DHC_IRQ_EN_WAKEUP_EN_SHIFT) & DHC_IRQ_EN_WAKEUP_EN_MASK)
#define DHC_IRQ_EN_WAKEUP_EN_GET(x) (((uint32_t)(x) & DHC_IRQ_EN_WAKEUP_EN_MASK) >> DHC_IRQ_EN_WAKEUP_EN_SHIFT)

/* Bitfield definition for register: TXDATA */
/*
 * TXDATA (RW)
 *
 */
#define DHC_TXDATA_TXDATA_MASK (0xFFFFFFFFUL)
#define DHC_TXDATA_TXDATA_SHIFT (0U)
#define DHC_TXDATA_TXDATA_SET(x) (((uint32_t)(x) << DHC_TXDATA_TXDATA_SHIFT) & DHC_TXDATA_TXDATA_MASK)
#define DHC_TXDATA_TXDATA_GET(x) (((uint32_t)(x) & DHC_TXDATA_TXDATA_MASK) >> DHC_TXDATA_TXDATA_SHIFT)

/* Bitfield definition for register: RXDATA */
/*
 * RXDATA (RW)
 *
 */
#define DHC_RXDATA_RXDATA_MASK (0xFFFFFFFFUL)
#define DHC_RXDATA_RXDATA_SHIFT (0U)
#define DHC_RXDATA_RXDATA_SET(x) (((uint32_t)(x) << DHC_RXDATA_RXDATA_SHIFT) & DHC_RXDATA_RXDATA_MASK)
#define DHC_RXDATA_RXDATA_GET(x) (((uint32_t)(x) & DHC_RXDATA_RXDATA_MASK) >> DHC_RXDATA_RXDATA_SHIFT)




#endif /* HPM_DHC_H */
