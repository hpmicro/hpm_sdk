/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef HPM_ENET_GENPHY_H
#define HPM_ENET_GENPHY_H

/** @defgroup enet_genphy Generic PHY Register and Bit Definitions
 *  @{
 */

/** @name Generic MII Register Addresses */
/**@{*/
#define HPM_ENET_GENPHY_BMCR              0x00    /**< Basic mode control register          */
#define HPM_ENET_GENPHY_BMSR              0x01    /**< Basic mode status register           */
#define HPM_ENET_GENPHY_PHYSID1           0x02    /**< PHYS ID 1                            */
#define HPM_ENET_GENPHY_PHYSID2           0x03    /**< PHYS ID 2                            */
#define HPM_ENET_GENPHY_ADVERTISE         0x04    /**< Advertisement control register       */
#define HPM_ENET_GENPHY_LPA               0x05    /**< Link partner ability register        */
#define HPM_ENET_GENPHY_EXPANSION         0x06    /**< Expansion register                   */
#define HPM_ENET_GENPHY_CTRL1000          0x09    /**< 1000BASE-T control register          */
#define HPM_ENET_GENPHY_STAT1000          0x0a    /**< 1000BASE-T status register           */
#define HPM_ENET_GENPHY_MMD_CTRL          0x0d    /**< MMD Access Control Register          */
#define HPM_ENET_GENPHY_MMD_DATA          0x0e    /**< MMD Access Data Register             */
#define HPM_ENET_GENPHY_ESTATUS           0x0f    /**< Extended Status register             */
#define HPM_ENET_GENPHY_DCOUNTER          0x12    /**< Disconnect counter                   */
#define HPM_ENET_GENPHY_FCSCOUNTER        0x13    /**< False carrier counter                */
#define HPM_ENET_GENPHY_NWAYTEST          0x14    /**< N-way auto-neg test register         */
#define HPM_ENET_GENPHY_RERRCOUNTER       0x15    /**< Receive error counter                */
#define HPM_ENET_GENPHY_SREVISION         0x16    /**< Silicon revision                     */
#define HPM_ENET_GENPHY_RESV1             0x17    /**< Reserved                             */
#define HPM_ENET_GENPHY_LBRERROR          0x18    /**< Lpback, rx, bypass error             */
#define HPM_ENET_GENPHY_PHYADDR           0x19    /**< PHY address                          */
#define HPM_ENET_GENPHY_RESV2             0x1a    /**< Reserved                             */
#define HPM_ENET_GENPHY_TPISTATUS         0x1b    /**< TPI status for 10mbps               */
#define HPM_ENET_GENPHY_NCONFIG           0x1c    /**< Network interface config             */
/**@}*/

/** @name BMCR: Basic Mode Control Register (0x00) */
/**@{*/
#define HPM_ENET_GENPHY_BMCR_RESV         0x003f  /**< Reserved                             */
#define HPM_ENET_GENPHY_BMCR_SPEED1000    0x0040  /**< MSB of Speed (1000)                  */
#define HPM_ENET_GENPHY_BMCR_CTST         0x0080  /**< Collision test                       */
#define HPM_ENET_GENPHY_BMCR_FULLDPLX     0x0100  /**< Full duplex                          */
#define HPM_ENET_GENPHY_BMCR_ANRESTART    0x0200  /**< Auto negotiation restart             */
#define HPM_ENET_GENPHY_BMCR_ISOLATE      0x0400  /**< Isolate data paths from MII          */
#define HPM_ENET_GENPHY_BMCR_PDOWN        0x0800  /**< Enable low power state               */
#define HPM_ENET_GENPHY_BMCR_ANENABLE     0x1000  /**< Enable auto negotiation              */
#define HPM_ENET_GENPHY_BMCR_SPEED100     0x2000  /**< Select 100Mbps                       */
#define HPM_ENET_GENPHY_BMCR_LOOPBACK     0x4000  /**< TXD loopback bits                    */
#define HPM_ENET_GENPHY_BMCR_RESET        0x8000  /**< Reset to default state               */
#define HPM_ENET_GENPHY_BMCR_SPEED10      0x0000  /**< Select 10Mbps                        */
/**@}*/

/** @name BMSR: Basic Mode Status Register (0x01) */
/**@{*/
#define HPM_ENET_GENPHY_BMSR_ERCAP        0x0001  /**< Ext-reg capability                   */
#define HPM_ENET_GENPHY_BMSR_JCD          0x0002  /**< Jabber detected                      */
#define HPM_ENET_GENPHY_BMSR_LSTATUS      0x0004  /**< Link status                          */
#define HPM_ENET_GENPHY_BMSR_ANEGCAPABLE  0x0008  /**< Able to do auto-negotiation          */
#define HPM_ENET_GENPHY_BMSR_RFAULT       0x0010  /**< Remote fault detected                */
#define HPM_ENET_GENPHY_BMSR_ANEGCOMPLETE 0x0020  /**< Auto-negotiation complete            */
#define HPM_ENET_GENPHY_BMSR_RESV         0x00c0  /**< Reserved                             */
#define HPM_ENET_GENPHY_BMSR_ESTATEN      0x0100  /**< Extended Status in R15               */
#define HPM_ENET_GENPHY_BMSR_100HALF2     0x0200  /**< Can do 100BASE-T2 HDX                */
#define HPM_ENET_GENPHY_BMSR_100FULL2     0x0400  /**< Can do 100BASE-T2 FDX                */
#define HPM_ENET_GENPHY_BMSR_10HALF       0x0800  /**< Can do 10mbps, half-duplex           */
#define HPM_ENET_GENPHY_BMSR_10FULL       0x1000  /**< Can do 10mbps, full-duplex           */
#define HPM_ENET_GENPHY_BMSR_100HALF      0x2000  /**< Can do 100mbps, half-duplex          */
#define HPM_ENET_GENPHY_BMSR_100FULL      0x4000  /**< Can do 100mbps, full-duplex          */
#define HPM_ENET_GENPHY_BMSR_100BASE4     0x8000  /**< Can do 100mbps, 4k packets           */
/**@}*/

/** @name ADVERTISE: Advertisement Control Register (0x04) */
/**@{*/
#define HPM_ENET_GENPHY_ADVERTISE_SLCT          0x001f  /**< Selector bits                       */
#define HPM_ENET_GENPHY_ADVERTISE_CSMA          0x0001  /**< Only selector supported             */
#define HPM_ENET_GENPHY_ADVERTISE_10HALF        0x0020  /**< Try for 10mbps half-duplex          */
#define HPM_ENET_GENPHY_ADVERTISE_10FULL        0x0040  /**< Try for 10mbps full-duplex          */
#define HPM_ENET_GENPHY_ADVERTISE_100HALF       0x0080  /**< Try for 100mbps half-duplex         */
#define HPM_ENET_GENPHY_ADVERTISE_100FULL       0x0100  /**< Try for 100mbps full-duplex         */
#define HPM_ENET_GENPHY_ADVERTISE_100BASE4      0x0200  /**< Try for 100mbps 4k packets          */
#define HPM_ENET_GENPHY_ADVERTISE_PAUSE_CAP     0x0400  /**< Try for pause                       */
#define HPM_ENET_GENPHY_ADVERTISE_PAUSE_ASYM    0x0800  /**< Try for asymmetric pause            */
#define HPM_ENET_GENPHY_ADVERTISE_RESV          0x1000  /**< Reserved                             */
#define HPM_ENET_GENPHY_ADVERTISE_RFAULT        0x2000  /**< Say we can detect faults            */
#define HPM_ENET_GENPHY_ADVERTISE_LPACK         0x4000  /**< Ack link partners response          */
#define HPM_ENET_GENPHY_ADVERTISE_NPAGE         0x8000  /**< Next page bit                       */

#define HPM_ENET_GENPHY_ADVERTISE_FULL \
    (HPM_ENET_GENPHY_ADVERTISE_100FULL | HPM_ENET_GENPHY_ADVERTISE_10FULL | HPM_ENET_GENPHY_ADVERTISE_CSMA)
#define HPM_ENET_GENPHY_ADVERTISE_ALL \
    (HPM_ENET_GENPHY_ADVERTISE_10HALF | HPM_ENET_GENPHY_ADVERTISE_10FULL | \
     HPM_ENET_GENPHY_ADVERTISE_100HALF | HPM_ENET_GENPHY_ADVERTISE_100FULL)
/**@}*/

/** @name LPA: Link Partner Ability Register (0x05) */
/**@{*/
#define HPM_ENET_GENPHY_LPA_SLCT         0x001f  /**< Same as advertise selector          */
#define HPM_ENET_GENPHY_LPA_10HALF       0x0020  /**< Can do 10mbps half-duplex           */
#define HPM_ENET_GENPHY_LPA_10FULL       0x0040  /**< Can do 10mbps full-duplex           */
#define HPM_ENET_GENPHY_LPA_100HALF      0x0080  /**< Can do 100mbps half-duplex          */
#define HPM_ENET_GENPHY_LPA_100FULL      0x0100  /**< Can do 100mbps full-duplex          */
#define HPM_ENET_GENPHY_LPA_100BASE4     0x0200  /**< Can do 100mbps 4k packets           */
#define HPM_ENET_GENPHY_LPA_PAUSE_CAP    0x0400  /**< Can pause                           */
#define HPM_ENET_GENPHY_LPA_PAUSE_ASYM   0x0800  /**< Can pause asymetrically             */
#define HPM_ENET_GENPHY_LPA_RESV         0x1000  /**< Reserved                             */
#define HPM_ENET_GENPHY_LPA_RFAULT       0x2000  /**< Link partner faulted                */
#define HPM_ENET_GENPHY_LPA_LPACK        0x4000  /**< Link partner acked us               */
#define HPM_ENET_GENPHY_LPA_NPAGE        0x8000  /**< Next page bit                       */

#define HPM_ENET_GENPHY_LPA_DUPLEX \
    (HPM_ENET_GENPHY_LPA_10FULL | HPM_ENET_GENPHY_LPA_100FULL)
#define HPM_ENET_GENPHY_LPA_100 \
    (HPM_ENET_GENPHY_LPA_100FULL | HPM_ENET_GENPHY_LPA_100HALF | HPM_ENET_GENPHY_LPA_100BASE4)
/**@}*/

/** @name EXPANSION: Expansion Register (0x06) */
/**@{*/
#define HPM_ENET_GENPHY_EXPANSION_NWAY        0x0001  /**< Can do N-way auto-nego              */
#define HPM_ENET_GENPHY_EXPANSION_LCWP        0x0002  /**< Got new RX page code word           */
#define HPM_ENET_GENPHY_EXPANSION_ENABLENPAGE 0x0004  /**< This enables npage words            */
#define HPM_ENET_GENPHY_EXPANSION_NPCAPABLE   0x0008  /**< Link partner supports npage         */
#define HPM_ENET_GENPHY_EXPANSION_MFAULTS     0x0010  /**< Multiple faults detected            */
#define HPM_ENET_GENPHY_EXPANSION_RESV        0xffe0  /**< Reserved                             */
/**@}*/

/** @name ESTATUS: Extended Status Register (0x0F) */
/**@{*/
#define HPM_ENET_GENPHY_ESTATUS_1000_TFULL    0x2000  /**< Can do 1000BT Full                  */
#define HPM_ENET_GENPHY_ESTATUS_1000_THALF    0x1000  /**< Can do 1000BT Half                  */
/**@}*/

/** @name NWAYTEST: N-way Auto-negotiation Test Register (0x14) */
/**@{*/
#define HPM_ENET_GENPHY_NWAYTEST_RESV1        0x00ff  /**< Reserved                             */
#define HPM_ENET_GENPHY_NWAYTEST_LOOPBACK     0x0100  /**< Enable loopback for N-way           */
#define HPM_ENET_GENPHY_NWAYTEST_RESV2        0xfe00  /**< Reserved                             */
/**@}*/

/** @name CTRL1000: 1000BASE-T Control Register (0x09) */
/**@{*/
#define HPM_ENET_GENPHY_CTRL1000_ADVERTISE_1000FULL  0x0200  /**< Advertise 1000BASE-T full duplex  */
#define HPM_ENET_GENPHY_CTRL1000_ADVERTISE_1000HALF  0x0100  /**< Advertise 1000BASE-T half duplex  */
#define HPM_ENET_GENPHY_CTRL1000_AS_MASTER           0x0800  /**< As master                         */
#define HPM_ENET_GENPHY_CTRL1000_ENABLE_MASTER       0x1000  /**< Enable master                     */
/**@}*/

/** @name STAT1000: 1000BASE-T Status Register (0x0A) */
/**@{*/
#define HPM_ENET_GENPHY_STAT1000_MSFAIL      0x8000  /**< Master/Slave resolution failure     */
#define HPM_ENET_GENPHY_STAT1000_LOCALRXOK   0x2000  /**< Link partner local receiver status  */
#define HPM_ENET_GENPHY_STAT1000_REMRXOK     0x1000  /**< Link partner remote receiver status */
#define HPM_ENET_GENPHY_STAT1000_FULL        0x0800  /**< Link partner 1000BASE-T full duplex */
#define HPM_ENET_GENPHY_STAT1000_HALF        0x0400  /**< Link partner 1000BASE-T half duplex */
/**@}*/

/** @name Flow Control Flags */
/**@{*/
#define HPM_ENET_GENPHY_FLOW_CTRL_TX         0x01    /**< Flow control tx */
#define HPM_ENET_GENPHY_FLOW_CTRL_RX         0x02    /**< Flow control rx */
/**@}*/

/** @name MMD Access Control Register Fields (MMD_CTRL, 0x0D) */
/**@{*/
#define HPM_ENET_GENPHY_MMD_CTRL_DEVAD_MASK  0x1f    /**< Mask MMD DEVAD                      */
#define HPM_ENET_GENPHY_MMD_CTRL_ADDR        0x0000  /**< Address                             */
#define HPM_ENET_GENPHY_MMD_CTRL_NOINCR      0x4000  /**< No post increment                   */
#define HPM_ENET_GENPHY_MMD_CTRL_INCR_RDWT   0x8000  /**< Post increment on reads & writes    */
#define HPM_ENET_GENPHY_MMD_CTRL_INCR_ON_WT  0xC000  /**< Post increment on writes only       */
/**@}*/

/** @} */ /* end of enet_genphy */

#endif /* HPM_ENET_GENPHY_H */
