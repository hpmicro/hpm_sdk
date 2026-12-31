/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef HPM_ENET_PHY_H
#define HPM_ENET_PHY_H

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "hpm_enet_genphy.h"

#ifndef HPM_ENET_PHY_LOG_LEVEL
#define HPM_ENET_PHY_LOG_LEVEL HPM_ENET_PHY_LOG_LEVEL_WARN
#endif

#define HPM_ENET_PHY_LOG_LEVEL_DEBUG 4
#define HPM_ENET_PHY_LOG_LEVEL_INFO  3
#define HPM_ENET_PHY_LOG_LEVEL_WARN  2
#define HPM_ENET_PHY_LOG_LEVEL_ERR   1

#define HPM_ENET_PHY_PRINTF(fmt, ...) printf(fmt, ##__VA_ARGS__)

#if HPM_ENET_PHY_LOG_LEVEL >= HPM_ENET_PHY_LOG_LEVEL_DEBUG
#define HPM_ENET_PHY_DLOG(fmt, ...) ({\
    printf("HPM_NP: [D: %s:%u]: ", __func__, __LINE__);\
    printf(fmt, ##__VA_ARGS__);\
})
#else
#define HPM_ENET_PHY_DLOG(fmt, ...)
#endif

#if HPM_ENET_PHY_LOG_LEVEL >= HPM_ENET_PHY_LOG_LEVEL_INFO
#define HPM_ENET_PHY_ILOG(fmt, ...) ({\
    printf("HPM_NP: [I: %s:%u]: ", __func__, __LINE__);\
    printf(fmt, ##__VA_ARGS__);\
})
#else
#define HPM_ENET_PHY_ILOG(fmt, ...)
#endif

#if HPM_ENET_PHY_LOG_LEVEL >= HPM_ENET_PHY_LOG_LEVEL_WARN
#define HPM_ENET_PHY_WLOG(fmt, ...) ({\
    printf("HPM_NP: [W: %s:%u]: ", __func__, __LINE__);\
    printf(fmt, ##__VA_ARGS__);\
})
#else
#define HPM_ENET_PHY_WLOG(fmt, ...)
#endif

#if HPM_ENET_PHY_LOG_LEVEL >= HPM_ENET_PHY_LOG_LEVEL_ERR
#define HPM_ENET_PHY_ELOG(fmt, ...) ({\
    printf("HPM_NP: [E: %s:%u]: ", __func__, __LINE__);\
    printf(fmt, ##__VA_ARGS__);\
})
#else
#define HPM_ENET_PHY_ELOG(fmt, ...)
#endif

#ifndef CONFIG_HPM_ENET_PHY_MAX_NOTIFIER_NUM
#define CONFIG_HPM_ENET_PHY_MAX_NOTIFIER_NUM  10
#endif

#ifndef CONFIG_HPM_ENET_PHY_MAX_PHY_NUM
#define CONFIG_HPM_ENET_PHY_MAX_PHY_NUM  4
#endif

#ifndef CONFIG_HPM_ENET_PHY_SOFT_RESET_TIMEOUT_MS
#define CONFIG_HPM_ENET_PHY_SOFT_RESET_TIMEOUT_MS   500
#endif

#ifndef CONFIG_HPM_ENET_PHY_PHY_ID_TIMEOUT_MS
#define CONFIG_HPM_ENET_PHY_PHY_ID_TIMEOUT_MS       50
#endif

#ifndef CONFIG_HPM_ENET_PHY_PHY_AN_TIMEOUT_S
#define CONFIG_HPM_ENET_PHY_PHY_AN_TIMEOUT_S        4
#endif

#ifndef CONFIG_HPM_ENET_PHY_SUPPORT_OS
#define CONFIG_HPM_ENET_PHY_SUPPORT_OS 0
#endif

/*
 * Lock primitives.  Framework-internal — PHY driver code MUST NOT call
 * HPM_ENET_PHY_LOCK / HPM_ENET_PHY_UNLOCK / HPM_ENET_PHY_ATOMIC_SET directly.  Doing so
 * would nest inside a lock already held by the framework caller (e.g.
 * reg_read/reg_write/reg_modify/read_mmd/write_mmd), causing a deadlock
 * when CONFIG_HPM_ENET_PHY_SUPPORT_OS is 1.  Use hpm_enet_phy_reg_read / hpm_enet_phy_reg_write
 * / hpm_enet_phy_reg_modify instead — they already include the lock.
 */
#if CONFIG_HPM_ENET_PHY_SUPPORT_OS
/*
 * When OS support is enabled, the user must define the following before
 * including this header:
 *
 *   HPM_ENET_PHY_LOCK()           Enter critical section
 *   HPM_ENET_PHY_UNLOCK()         Leave critical section
 *   HPM_ENET_PHY_DELAY_MS(ms)     Millisecond delay, e.g. vTaskDelay(pdMS_TO_TICKS(ms))
 *
 * May disable preemption or take a mutex/spinlock.
 * Functions using LOCK/UNLOCK must NOT be called from ISR context.
 * If HPM_ENET_PHY_DELAY_MS is not defined, busy-wait is used as fallback.
 */
#ifndef HPM_ENET_PHY_LOCK
#warning "CONFIG_HPM_ENET_PHY_SUPPORT_OS=1 but HPM_ENET_PHY_LOCK is not defined"
#define HPM_ENET_PHY_LOCK()
#endif
#ifndef HPM_ENET_PHY_UNLOCK
#define HPM_ENET_PHY_UNLOCK()
#endif
#ifndef HPM_ENET_PHY_DELAY_MS
#warning "CONFIG_HPM_ENET_PHY_SUPPORT_OS=1: HPM_ENET_PHY_DELAY_MS not defined, fallback to busy-wait"
#define HPM_ENET_PHY_DELAY_MS(ms)  hpm_enet_phy_delay_ms(ms)
#endif

#define HPM_ENET_PHY_ATOMIC_SET(a, val) do { \
    HPM_ENET_PHY_LOCK();                      \
    (a) = (val);                        \
    HPM_ENET_PHY_UNLOCK();                    \
} while (0)

#else

#define HPM_ENET_PHY_LOCK()
#define HPM_ENET_PHY_UNLOCK()
#define HPM_ENET_PHY_ATOMIC_SET(a, val) ((a) = (val))
#define HPM_ENET_PHY_DELAY_MS(ms)  hpm_enet_phy_delay_ms(ms)

#endif

/** @addtogroup enet_genphy
 *  @{
 */

/**
 * @brief PHY link speed.
 */
typedef enum {
    HPM_ENET_PHY_SPEED_UNKNOWN = 0,  /**< Unknown speed           */
    HPM_ENET_PHY_SPEED_10M,          /**< 10 Mbps                 */
    HPM_ENET_PHY_SPEED_100M,         /**< 100 Mbps                */
    HPM_ENET_PHY_SPEED_1000M,        /**< 1000 Mbps               */
} hpm_enet_phy_speed_t;

/**
 * @brief PHY link duplex.
 */
typedef enum {
    HPM_ENET_PHY_DUPLEX_UNKNOWN = 0, /**< Unknown duplex          */
    HPM_ENET_PHY_DUPLEX_HALF,        /**< Half duplex             */
    HPM_ENET_PHY_DUPLEX_FULL,        /**< Full duplex             */
} hpm_enet_phy_duplex_t;

/**
 * @brief MAC-PHY interface type.
 */
typedef enum {
    HPM_ENET_PHY_INTERFACE_MII = 0,  /**< MII interface           */
    HPM_ENET_PHY_INTERFACE_RMII,     /**< RMII interface          */
    HPM_ENET_PHY_INTERFACE_RGMII,    /**< RGMII interface         */
} hpm_enet_phy_interface_t;

/**
 * @brief Auto-negotiation mode.
 */
typedef enum {
    HPM_ENET_PHY_AUTONEG_DISABLE = 0, /**< Auto-negotiation disabled */
    HPM_ENET_PHY_AUTONEG_ENABLE = 1,  /**< Auto-negotiation enabled  */
} hpm_enet_phy_autoneg_t;

/**
 * @brief PHY device state.
 */
typedef enum {
    HPM_ENET_PHY_STATE_CREATED = 0,  /**< PHY device created and initialized */
    HPM_ENET_PHY_STATE_AN,           /**< Auto-negotiation in progress */
    HPM_ENET_PHY_STATE_FORCING,      /**< Forced speed/duplex mode */
    HPM_ENET_PHY_STATE_RUNNING,      /**< Link is up */
    HPM_ENET_PHY_STATE_NOLINK,       /**< Link is down, retrying */
    HPM_ENET_PHY_STATE_HALTED,       /**< PHY stopped by user */
} hpm_enet_phy_state_t;

/** @name Link Mode Capability Feature Bits */
/**@{*/
#define HPM_ENET_PHY_FEATURE_10BASET_HALF   0x0001  /**< 10Mbps half-duplex                   */
#define HPM_ENET_PHY_FEATURE_10BASET_FULL   0x0002  /**< 10Mbps full-duplex                   */
#define HPM_ENET_PHY_FEATURE_100BASET_HALF  0x0004  /**< 100Mbps half-duplex                  */
#define HPM_ENET_PHY_FEATURE_100BASET_FULL  0x0008  /**< 100Mbps full-duplex                  */
#define HPM_ENET_PHY_FEATURE_1000BASET_HALF 0x0010  /**< 1000Mbps half-duplex                 */
#define HPM_ENET_PHY_FEATURE_1000BASET_FULL 0x0020  /**< 1000Mbps full-duplex                 */
#define HPM_ENET_PHY_FEATURE_AUTONEG        0x0040  /**< Auto-negotiation supported           */
#define HPM_ENET_PHY_FEATURE_TP             0x0080  /**< Twisted pair                         */
#define HPM_ENET_PHY_FEATURE_MII            0x0100  /**< MII interface supported              */
#define HPM_ENET_PHY_FEATURE_FIBRE          0x0200  /**< Fibre interface supported            */
#define HPM_ENET_PHY_FEATURE_BNC            0x0400  /**< BNC interface supported              */
#define HPM_ENET_PHY_FEATURE_PAUSE          0x0800  /**< Symmetric pause supported            */
#define HPM_ENET_PHY_FEATURE_ASYM_PAUSE     0x1000  /**< Asymmetric pause supported           */
#define HPM_ENET_PHY_FEATURE_BACKPLANE      0x2000  /**< Backplane                            */
/**@}*/

/** @name Composite Feature Sets */
/**@{*/
#define HPM_ENET_PHY_FEATURE_DEFAULT  (HPM_ENET_PHY_FEATURE_AUTONEG | HPM_ENET_PHY_FEATURE_TP | HPM_ENET_PHY_FEATURE_MII)
#define HPM_ENET_PHY_FEATURE_10BT     (HPM_ENET_PHY_FEATURE_10BASET_HALF | HPM_ENET_PHY_FEATURE_10BASET_FULL)
#define HPM_ENET_PHY_FEATURE_100BT    (HPM_ENET_PHY_FEATURE_100BASET_HALF | HPM_ENET_PHY_FEATURE_100BASET_FULL)
#define HPM_ENET_PHY_FEATURE_1000BT   (HPM_ENET_PHY_FEATURE_1000BASET_HALF | HPM_ENET_PHY_FEATURE_1000BASET_FULL)
#define HPM_ENET_PHY_FEATURE_BASIC    (HPM_ENET_PHY_FEATURE_10BT | HPM_ENET_PHY_FEATURE_100BT | HPM_ENET_PHY_FEATURE_DEFAULT)
#define HPM_ENET_PHY_FEATURE_GBIT     (HPM_ENET_PHY_FEATURE_BASIC | HPM_ENET_PHY_FEATURE_1000BT)
/**@}*/

/** @name Board Info Feature Bits, see @ref hpm_enet_phy_bd_info_t::feature */
/**@{*/
#define HPM_ENET_PHY_BD_FEATURE_ECAT_FUNCTION  (1U << 0)  /**< Support the ECAT function */
/**@}*/

/**
 * @brief Link state change event types.
 *
 * @em LINK_DOWN and @em LINK_UP are edge-triggered transitions.
 * @em LINK_UP_CHANGE indicates speed or duplex changed while link remains up.
 */
typedef enum {
    HPM_ENET_PHY_LINK_DOWN = 0,     /**< Link transition: up -> down */
    HPM_ENET_PHY_LINK_UP,           /**< Link transition: down -> up */
    HPM_ENET_PHY_LINK_UP_CHANGE,    /**< Speed or duplex changed, link remained up */
} hpm_enet_phy_link_event_t;

/**
 * @brief PHY lifecycle event types, emitted in order of occurrence.
 *
 * Each PRE/POST pair brackets a framework operation.  Callbacks receive
 * the PHY device pointer and may read or write registers, adjust
 * advertisement, or apply board-specific configuration at the precise
 * moment the event fires.
 *
 * To observe events that fire during @ref hpm_enet_phy_create (i.e.
 * PRE/POST_HW_RESET, PRE/POST_SOFT_RESET, and PRE/POST_CONFIG_INIT),
 * register callbacks inside @ref hpm_enet_phy_bd_ops.init() — the
 * framework calls init() after allocation, before any hardware access.
 */
typedef enum {
    HPM_ENET_PHY_EVENT_PRE_HW_RESET = 0,   /**< Before bd_ops->reset(), PHY in reset             */
    HPM_ENET_PHY_EVENT_POST_HW_RESET,      /**< After bd_ops->reset(), MDIO operational           */
    HPM_ENET_PHY_EVENT_PRE_ID_PROBE,       /**< Before reading PHY ID registers                   */
    HPM_ENET_PHY_EVENT_POST_ID_PROBE,      /**< After PHY ID read and driver matched              */
    HPM_ENET_PHY_EVENT_PRE_SOFT_RESET,     /**< Before BMCR reset bit write                       */
    HPM_ENET_PHY_EVENT_POST_SOFT_RESET,    /**< After BMCR reset bit self-cleared                 */
    HPM_ENET_PHY_EVENT_PRE_CONFIG_INIT,    /**< Before reading BMSR/ESTATUS for capabilities       */
    HPM_ENET_PHY_EVENT_POST_CONFIG_INIT,   /**< After supported/advertising populated             */

    HPM_ENET_PHY_EVENT_LINK_DOWN,          /**< State machine exited RUNNING (link lost)          */
    HPM_ENET_PHY_EVENT_LINK_UP,            /**< Entered RUNNING: link established                 */
    HPM_ENET_PHY_EVENT_LINK_UP_CHANGE,     /**< Speed or duplex changed while link remained up    */
} hpm_enet_phy_event_t;

typedef struct hpm_enet_phy_drv hpm_enet_phy_drv_t;
typedef struct hpm_enet_phy_bd_info hpm_enet_phy_bd_info_t;
typedef struct hpm_enet_phy_dev hpm_enet_phy_dev_t;
typedef struct hpm_enet_phy_notifier hpm_enet_phy_notifier_t;
typedef void (*hpm_enet_phy_adjust_link_t)(hpm_enet_phy_dev_t *phydev, void *priv,
                                      hpm_enet_phy_link_event_t event,
                                      hpm_enet_phy_speed_t speed,
                                      hpm_enet_phy_duplex_t duplex);
typedef void (*hpm_enet_phy_event_hook_t)(hpm_enet_phy_dev_t *phydev, void *priv,
                                     hpm_enet_phy_event_t event);


/**
 * @brief Reference clock source for RMII interface.
 */
typedef enum {
    HPM_ENET_PHY_REF_CLK_SRC_STRAP = 0,    /**< Hardware strapping, driver does not configure */
    HPM_ENET_PHY_REF_CLK_SRC_EXTERNAL,     /**< External oscillator or crystal */
    HPM_ENET_PHY_REF_CLK_SRC_PHY,          /**< PHY generates and outputs the clock */
    HPM_ENET_PHY_REF_CLK_SRC_MAC,          /**< MAC generates and outputs the clock */
} hpm_enet_phy_ref_clk_src_t;

/**
 * @brief RGMII delay configuration type.
 */
typedef enum {
    HPM_ENET_PHY_RGMII_DELAY_MAC = 0,   /**< Delay applied by MAC, PHY bypasses */
    HPM_ENET_PHY_RGMII_DELAY_PHY,       /**< Delay applied by PHY internal circuit */
    HPM_ENET_PHY_RGMII_DELAY_STRAP,     /**< Delay configured by resistor strapping */
} hpm_enet_phy_rgmii_delay_type_t;

typedef struct hpm_enet_phy_bd_info_rmii {
    hpm_enet_phy_ref_clk_src_t clk_src;   /**< REF_CLK source */
} hpm_enet_phy_bd_info_rmii_t;

typedef struct hpm_enet_phy_bd_info_rgmii {
    hpm_enet_phy_rgmii_delay_type_t tx_delay_type; /**< TX clock delay source */
    uint32_t tx_delay_val;                   /**< TX delay in picoseconds, valid for PHY type */
    hpm_enet_phy_rgmii_delay_type_t rx_delay_type; /**< RX clock delay source */
    uint32_t rx_delay_val;                   /**< RX delay in picoseconds, valid for PHY type */
} hpm_enet_phy_bd_info_rgmii_t;

typedef struct hpm_enet_phy_bd_info_mii {
    uint32_t reserved;              /**< Reserved */
} hpm_enet_phy_bd_info_mii_t;

/**
 * @brief Board-level operations for PHY hardware access.
 *
 * Embedded by value in @ref hpm_enet_phy_bd_info_t to avoid lifetime
 * issues with caller-allocated stack structures.
 *
 * Call sequence during @ref hpm_enet_phy_create
 *   init() -> reset() -> (scan PHY address) -> read PHY ID -> match
 *   driver -> soft_reset -> config_init
 *
 * The init() callback receives the fully allocated @ref hpm_enet_phy_dev_t
 * pointer and may register event hooks via @ref hpm_enet_phy_register_event
 * before any hardware operation runs — this is the recommended way to
 * listen to PRE/POST_HW_RESET, PRE/POST_SOFT_RESET, and
 * PRE/POST_CONFIG_INIT for board-specific register configuration.
 */
typedef struct hpm_enet_phy_bd_ops {
    /** @brief MDIO register read. @em Mandatory. */
    int (*read)(hpm_enet_phy_bd_info_t *bd_info, int phy_addr, uint16_t reg, uint16_t *val);
    /** @brief MDIO register write. @em Mandatory. */
    int (*write)(hpm_enet_phy_bd_info_t *bd_info, int phy_addr, uint16_t reg, uint16_t val);

    /**
     * @brief Board-level hardware initialization. @em Optional.
     *
     * Called first in create(), after phy_dev allocation, before any
     * PHY register access.  The @ref hpm_enet_phy_dev_t pointer is passed
     * so the callback may register event hooks to observe subsequent
     * hardware-level operations (reset, soft_reset, config_init).
     *
     * Typical usage: pinmux, clock enable, and event registration.
     */
    void (*init)(hpm_enet_phy_dev_t *phydev);
    /**
     * @brief Execute PHY hardware reset. @em Optional.
     *
     * Called after init(), before the first MDIO transaction.
     *
     * The implementation must perform the full reset sequence:
     *   assert reset -> hold for t_hold -> de-assert -> wait for t_settle
     * where t_hold and t_settle are determined by the PHY datasheet
     * (e.g. a typical gigabit PHY may require 10ms hold, 30ms settling).
     * Upon return the PHY must be fully operational and responsive on the
     * MDIO bus.
     */
    void (*reset)(hpm_enet_phy_dev_t *phydev);
} hpm_enet_phy_bd_ops_t;

/** @brief Special value: auto-detect the PHY address by scanning the MDIO bus. */
#define HPM_ENET_PHY_PHY_ADDR_AUTO  (-1)

/**
 * @brief PHY board-level information.
 *
 * Describes the physical wiring, interface parameters, and hardware
 * callbacks needed by the framework. Interface-specific parameters
 * (rmii / rgmii / mii) are selected by @ref if_type; PHY drivers read
 * the corresponding union member during config_init.
 *
 * For configurations beyond what the union members cover, register a
 * PHY event hook (@ref hpm_enet_phy_register_event) to inject custom
 * register operations at specific lifecycle points.
 *
 * @warning @ref priv must reference static, heap, or global memory.
 *          A stack or temporary pointer will dangle after create returns.
 */
struct hpm_enet_phy_bd_info {
    hpm_enet_phy_interface_t if_type; /**< MAC-PHY interface type */
    int phy_addr;               /**< Logical PHY address (mdio_bus_addr = phy_addr + offset), HPM_ENET_PHY_PHY_ADDR_AUTO to auto-detect */
    uint8_t port;               /**< @em Optional. Port index, used by ESC, TSW, etc. Keep 0 if unused */
    uint8_t offset;             /**< @em Optional. Address offset added by the bus hardware(ESC etc). Keep 0 if unused */
    uint32_t feature;           /**< @em Optional. Board feature bitmap, see HPM_ENET_PHY_BD_FEATURE_* */
    hpm_enet_phy_bd_ops_t ops;    /**< Embedded by value to decouple lifetime from caller stack */

    /**
     * @brief Opaque context for ops callbacks.
     *
     * Typically the peripheral base address or bus-private state.
     * Must reference static, heap, or global memory.
     */
    void *priv;

    union {
        hpm_enet_phy_bd_info_rmii_t rmii;     /**< RMII-specific parameters */
        hpm_enet_phy_bd_info_rgmii_t rgmii;   /**< RGMII-specific parameters */
        hpm_enet_phy_bd_info_mii_t mii;       /**< MII-specific parameters */
    };
};

/**
 * @brief PHY device instance.
 */
struct hpm_enet_phy_dev {
    struct hpm_enet_phy_dev *next;    /**< Next device in linked list          */
    uint32_t phy_id;                /**< PHY ID read from hardware            */
    hpm_enet_phy_drv_t *phy_drv;      /**< Bound PHY driver                    */
    hpm_enet_phy_bd_info_t bd_info;   /**< Board-level info                    */
    void *priv;                     /**< Driver private data                 */

    hpm_enet_phy_state_t state;           /**< Current state of the PHY device     */
    hpm_enet_phy_speed_t speed;           /**< Current link speed                  */
    hpm_enet_phy_duplex_t duplex;         /**< Current duplex                      */
    uint32_t supported;             /**< Supported capability bitmap         */
    uint32_t advertising;           /**< Advertised capability bitmap        */
    uint32_t lp_advertising;        /**< Link partner capability bitmap      */

    hpm_enet_phy_autoneg_t autoneg;       /**< Auto-negotiation mode               */
    /**
     * Raw BMSR LSTATUS, read by genphy_read_status.
     * Indicates physical connection only; does NOT imply
     * speed/duplex are resolved.  For the framework-confirmed
     * link-up state, use @ref hpm_enet_phy_get (RUNNING state).
     */
    bool link;
    uint32_t link_timeout;          /**< Retry counter for AN/FORCING states */
    bool used;                      /**< The dev has been used               */

    hpm_enet_phy_notifier_t *link_notifier_list;  /**< List of registered link change notifiers */
    hpm_enet_phy_notifier_t *event_notifier_list;  /**< List of registered event notifiers */
};

/**
 * @brief PHY device driver.
 */
struct hpm_enet_phy_drv {
    uint32_t phy_id;
    uint32_t phy_id_mask;
    const char *name;
    uint32_t features;                                 /**< Capability bitmap, see @ref HPM_ENET_PHY_FEATURE_BASIC */
    int (*soft_reset)(hpm_enet_phy_dev_t *phydev);        /**< Issue a PHY software reset                        */
    int (*config_init)(hpm_enet_phy_dev_t *phydev);       /**< Initialize the PHY, including after a reset       */
    /**
     * @brief Read the current PHY register page. @em Optional.
     *
     * Required for PHYs with paged register maps.  Reads the page-select
     * register and stores the current page in @p *page.  Return 0 on
     * success, negative on error.
     */
    int (*read_page)(hpm_enet_phy_dev_t *phydev, int *page);
    /**
     * @brief Write a PHY register page. @em Optional.
     *
     * Required for PHYs with paged register maps.  Writes @p page to
     * the page-select register.  Return 0 on success, negative on error.
     */
    int (*write_page)(hpm_enet_phy_dev_t *phydev, int page);
    int (*set_loopback)(hpm_enet_phy_dev_t *phydev, bool enable); /**< Enable or disable loopback               */
};

/**
 * @brief Zero-initialize a board info structure.
 *
 * Sets all fields to zero or NULL. The caller must populate at least
 * @ref hpm_enet_phy_bd_ops.read and @ref hpm_enet_phy_bd_ops.write before
 * passing the structure to @ref hpm_enet_phy_create.
 *
 * @param bd_info    Board info to initialize
 */
static inline void hpm_enet_phy_bd_info_init(hpm_enet_phy_bd_info_t *bd_info)
{
    memset(bd_info, 0, sizeof(*bd_info));
}

/**
 * @brief Create a PHY device instance.
 *
 * The PHY is left in CREATED state; auto-negotiation is started by
 * @ref hpm_enet_phy_poll_start.
 *
 * @param bd_info   Board-level PHY information
 * @return Pointer to created PHY device, or NULL on failure
 */
hpm_enet_phy_dev_t *hpm_enet_phy_create(hpm_enet_phy_bd_info_t *bd_info);

/**
 * @brief Register a link change notifier callback.
 *
 * Registering the same callback again is ignored.
 *
 * @param phydev        PHY device
 * @param link_cb       Callback invoked on link change
 * @param priv          Private data passed to callback
 * @return 0 on success, negative on error
 */
int hpm_enet_phy_register_adjust_link(hpm_enet_phy_dev_t *phydev, hpm_enet_phy_adjust_link_t link_cb, void *priv);

/**
 * @brief Unregister a link change notifier callback.
 *
 * @param phydev        PHY device
 * @param link_cb       Callback to unregister
 * @return 0 on success, negative on error
 */

int hpm_enet_phy_unregister_adjust_link(hpm_enet_phy_dev_t *phydev, hpm_enet_phy_adjust_link_t link_cb);
/**
 * @brief Register a lifecycle event callback.
 *
 * The callback receives @ref hpm_enet_phy_event_t events in lifecycle order.
 * Use it to inspect or modify PHY state (write extension registers,
 * adjust advertisement, etc.) without modifying framework code.
 * Registered callbacks are deduplicated by callback pointer; registering
 * the same callback again is ignored.
 *
 * @param phydev    PHY device
 * @param event_cb  Event callback
 * @param priv      Private context passed to callback
 * @return 0 on success, negative on error
 */
int hpm_enet_phy_register_event(hpm_enet_phy_dev_t *phydev, hpm_enet_phy_event_hook_t event_cb, void *priv);

/**
 * @brief Unregister a lifecycle event callback.
 *
 * @param phydev        PHY device
 * @param event_cb      Callback to unregister
 * @return 0 on success, negative on error
 */
int hpm_enet_phy_unregister_event(hpm_enet_phy_dev_t *phydev, hpm_enet_phy_event_hook_t event_cb);

/**
 * @brief Destroy a PHY device instance.
 *
 * @param phydev    PHY device
 * @return 0 on success, negative on error
 */
int hpm_enet_phy_destroy(hpm_enet_phy_dev_t *phydev);

/**
 * @brief Start auto-negotiation and link state monitoring.
 *
 * @ref hpm_enet_phy_create only probes the PHY and reads its capabilities;
 * it does not start auto-negotiation.  This function writes the
 * advertisement and starts AN (or applies the forced mode), then puts the
 * state machine into AN/FORCING.
 *
 * Until the state machine reaches RUNNING, @ref hpm_enet_phy_get reports
 * the link as down.  Once started, the caller must invoke
 * @ref hpm_enet_phy_dev_poll_per_sec at 1 Hz to drive the state machine.
 *
 * Each poll reads several MDIO registers per active PHY, typically tens of
 * microseconds per tick.  Applications that do not need runtime link-change
 * awareness still need this call to establish the link, but may ignore the
 * link callbacks.
 *
 * @param phydev    PHY device
 * @return 0 on success, negative on error
 */
int hpm_enet_phy_poll_start(hpm_enet_phy_dev_t *phydev);

/**
 * @brief Stop link state monitoring on a PHY device.
 *
 * Transitions the PHY state machine to HALTED.  After this call,
 * @ref hpm_enet_phy_dev_poll_per_sec will skip the device.
 *
 * @param phydev    PHY device
 * @return 0 on success, negative on error
 */
int hpm_enet_phy_poll_stop(hpm_enet_phy_dev_t *phydev);

/**
 * @brief Configure PHY link settings.
 *
 * Updates the cached settings.  If the PHY is still CREATED or is HALTED,
 * the settings are applied when @ref hpm_enet_phy_poll_start is called;
 * otherwise auto-negotiation is restarted immediately.  Forced 1000M is
 * not supported.
 *
 * @param phydev        PHY device
 * @param autoneg       Auto-negotiation mode
 * @param advertising   Advertised capability bitmap; 0 selects all
 *                      supported capabilities
 * @param speed         Forced speed, except 1000M (force mode only)
 * @param duplex        Forced duplex (force mode only)
 * @return 0 on success, negative on error
 */
int hpm_enet_phy_set(hpm_enet_phy_dev_t *phydev, hpm_enet_phy_autoneg_t autoneg,
                   uint32_t advertising, hpm_enet_phy_speed_t speed,
                   hpm_enet_phy_duplex_t duplex);

/**
 * @brief Get current PHY link settings.
 *
 * Returns the state-machine-confirmed link status: @p link is true only
 * when the PHY has entered RUNNING state (speed and duplex are fully
 * resolved).  This differs from @ref hpm_enet_phy_dev::link — the raw
 * BMSR LSTATUS bit — which may read 1 before auto-negotiation completes.
 *
 * All output pointers must be non-NULL; they are written unconditionally.
 *
 * @param phydev        PHY device
 * @param link          Output: link-up status (RUNNING state)
 * @param autoneg       Output: auto-negotiation mode
 * @param advertising   Output: advertised capability bitmap
 * @param speed         Output: current speed
 * @param duplex        Output: current duplex
 * @return 0 on success, negative on error
 */
int hpm_enet_phy_get(hpm_enet_phy_dev_t *phydev, bool *link,
                   hpm_enet_phy_autoneg_t *autoneg, uint32_t *advertising,
                   hpm_enet_phy_speed_t *speed, hpm_enet_phy_duplex_t *duplex);

/**
 * @brief Get PHY supported features.
 *
 * @param phydev    PHY device
 * @param features  Output capability bitmap, must be non-NULL
 * @return 0 on success, negative on error
 */
int hpm_enet_phy_get_features(hpm_enet_phy_dev_t *phydev, uint32_t *features);

/**
 * @brief Bound PHY driver name.
 *
 * @param phydev    PHY device
 * @return the driver name (e.g. "RTL8211F"), or "unknown" when @p phydev is
 *         NULL or no driver is bound
 */
const char *hpm_enet_phy_get_name(hpm_enet_phy_dev_t *phydev);

/**
 * @brief Link speed as a short string.
 *
 * @param speed  Link speed
 * @return "10M", "100M", "1000M", or "unknown" for an out-of-range value
 */
const char *hpm_enet_phy_speed_str(hpm_enet_phy_speed_t speed);

/**
 * @brief Duplex mode as a string.
 *
 * @param duplex  Duplex mode
 * @return "half", "full", or "unknown" for an out-of-range value
 */
const char *hpm_enet_phy_duplex_str(hpm_enet_phy_duplex_t duplex);

/**
 * @brief PHY state-machine state as a string.
 *
 * @param state  PHY state
 * @return "CREATED", "AN", "FORCING", "RUNNING", "NOLINK", "HALTED", or "?"
 */
const char *hpm_enet_phy_state_str(hpm_enet_phy_state_t state);

/**
 * @brief PHY lifecycle event as a string.
 *
 * @param event  Lifecycle event
 * @return the event name (e.g. "PRE_HW_RESET", "LINK_UP"), or "?"
 */
const char *hpm_enet_phy_event_str(hpm_enet_phy_event_t event);

/**
 * @brief Link transition event as a string.
 *
 * @param event  Link transition event
 * @return "DOWN", "UP", "UP_CHANGE", or "?"
 */
const char *hpm_enet_phy_link_event_str(hpm_enet_phy_link_event_t event);


/**
 * @brief Issue a PHY software reset.
 *
 * Uses the driver-specific soft_reset when provided (for example, the
 * JL1111 address/broadcast sweep), otherwise falls back to the generic
 * BMCR reset.
 *
 * @param phydev    PHY device
 * @return 0 on success, negative on error
 */
int hpm_enet_phy_soft_reset(hpm_enet_phy_dev_t *phydev);

/**
 * @brief Enable or disable PHY loopback mode.
 *
 * If the bound driver provides a set_loopback callback it is used;
 * otherwise falls back to genphy (BMCR LOOPBACK bit).
 *
 * @warning Debug / test helper only.  Call @ref hpm_enet_phy_poll_stop
 * first to halt the link state machine — while loopback is active the
 * PHY status registers no longer reflect a real link, so a running
 * state machine would misreport link events.  Disable loopback (or
 * destroy the device) before resuming polling.
 *
 * @param phydev    PHY device
 * @param enable    True to enable loopback, false to disable
 * @return 0 on success, negative on error
 */
int hpm_enet_phy_set_loopback(hpm_enet_phy_dev_t *phydev, bool enable);

/**
 * @brief Initialize PHY capabilities, using driver callback or genphy default.
 *
 * @param phydev    PHY device
 * @return 0 on success, negative on error
 */
int hpm_enet_phy_config_init(hpm_enet_phy_dev_t *phydev);

/**
 * @brief Drive the link state machine for all active PHY devices.
 *
 * Must be called at 1 Hz only when link monitoring has been enabled via
 * @ref hpm_enet_phy_poll_start on at least one device.  Each invocation
 * reads PHY registers over MDIO to detect link transitions and drive the
 * per-PHY state machine (AN → RUNNING ↔ NOLINK).
 *
 * If no device has started polling, this function is a no-op.  Polling
 * is a change-detection mechanism — the PHY operates correctly after
 * @ref hpm_enet_phy_create without any periodic servicing, regardless
 * of whether this function is called.  Latency-sensitive applications
 * should note that each tick reads multiple MDIO registers per active
 * PHY (tens of microseconds at typical bus speeds).
 */
void hpm_enet_phy_dev_poll_per_sec(void);

/**
 * @brief Issue a software reset via the standard BMCR reset bit.
 *
 * @param phydev    PHY device
 * @return 0 on success, negative on error
 */
int hpm_enet_genphy_soft_reset(hpm_enet_phy_dev_t *phydev);

/**
 * @brief Initialize PHY capabilities by reading BMSR and ESTATUS registers.
 *
 * Populates phydev->supported with the capabilities reported by hardware,
 * then masks phydev->advertising to be a subset of supported.
 *
 * @param phydev    PHY device
 * @return 0 on success, negative on error
 */
int hpm_enet_genphy_config_init(hpm_enet_phy_dev_t *phydev);

/**
 * @brief Configure auto-negotiation via generic PHY registers.
 *
 * @param phydev    PHY device
 * @return 0 on success, negative on error
 */
int hpm_enet_genphy_config_aneg(hpm_enet_phy_dev_t *phydev);

/**
 * @brief Read link status and resolve speed/duplex from the PHY registers.
 *
 * Reads BMSR for link state. In auto-negotiation mode, also reads LPA and
 * STAT1000 to determine negotiated speed, duplex, and pause capability.
 * Updates phydev->link, phydev->speed, phydev->duplex, and
 * phydev->lp_advertising.
 *
 * @param phydev    PHY device
 * @return 0 on success, negative on error
 */
int hpm_enet_genphy_read_status(hpm_enet_phy_dev_t *phydev);

/**
 * @brief Restart auto-negotiation.
 *
 * Sets BMCR_ANENABLE | BMCR_ANRESTART and returns.
 *
 * @param phydev    PHY device
 * @return 0 on success, negative on error
 */
int hpm_enet_genphy_restart_aneg(hpm_enet_phy_dev_t *phydev);

/**
 * @brief Check whether auto-negotiation has completed.
 *
 * @param phydev    PHY device
 * @param done      Output true if AN complete
 * @return 0 on success, negative on error
 */
int hpm_enet_genphy_aneg_is_done(hpm_enet_phy_dev_t *phydev, bool *done);

/**
 * @brief Enable or disable PHY loopback mode.
 *
 * @param phydev    PHY device
 * @param enable    True to enable loopback, false to disable
 * @return 0 on success, negative on error
 */
int hpm_enet_genphy_set_loopback(hpm_enet_phy_dev_t *phydev, bool enable);

/**
 * @brief Read an MMD register via Clause 22 indirect access.
 *
 * @param phydev    PHY device
 * @param devad     MMD device address (0-31)
 * @param regnum    Register number within the MMD
 * @param val       Output value
 * @return 0 on success, negative on error
 */
int hpm_enet_genphy_read_mmd(hpm_enet_phy_dev_t *phydev, int devad,
                            uint16_t regnum, uint16_t *val);
/**
 * @brief Write an MMD register via Clause 22 indirect access.
 *
 * @param phydev    PHY device
 * @param devad     MMD device address (0-31)
 * @param regnum    Register number within the MMD
 * @param val       Value to write
 * @return 0 on success, negative on error
 */
int hpm_enet_genphy_write_mmd(hpm_enet_phy_dev_t *phydev, int devad,
                             uint16_t regnum, uint16_t val);

/**
 * @brief Read a PHY register.
 *
 * @param phydev    PHY device
 * @param reg       Register address
 * @param val       Output value
 * @return 0 on success, negative on error
 */
int hpm_enet_phy_reg_read(hpm_enet_phy_dev_t *phydev, uint16_t reg, uint16_t *val);

/**
 * @brief Write a PHY register.
 *
 * @param phydev    PHY device
 * @param reg       Register address
 * @param val       Value to write
 * @return 0 on success, negative on error
 */
int hpm_enet_phy_reg_write(hpm_enet_phy_dev_t *phydev, uint16_t reg, uint16_t val);

/**
 * @brief Read a PHY register at the given MDIO address.
 *
 * @param phydev    PHY device
 * @param addr      MDIO address, must be >= 0
 * @param reg       Register address
 * @param val       Output value
 * @return 0 on success, negative on error
 */
int hpm_enet_phy_add_reg_read(hpm_enet_phy_dev_t *phydev, int addr,
                              uint16_t reg, uint16_t *val);

/**
 * @brief Write a PHY register at the given MDIO address.
 *
 * @param phydev    PHY device
 * @param addr      MDIO address, must be >= 0
 * @param reg       Register address
 * @param val       Value to write
 * @return 0 on success, negative on error
 */
int hpm_enet_phy_add_reg_write(hpm_enet_phy_dev_t *phydev, int addr,
                               uint16_t reg, uint16_t val);

/**
 * @brief Switch to a PHY register page.
 *
 * Saves the current page via drv->read_page(), then switches to @p page
 * if different.  Callers must always pair with @ref hpm_enet_phy_restore_page.
 * When the driver has no page read callback, returns 0 (page 0 assumed).
 *
 * @param phydev    PHY device
 * @param page      Target page number
 * @return Previous page number (>=0) on success, negative on error
 */
int hpm_enet_phy_select_page(hpm_enet_phy_dev_t *phydev, int page);

/**
 * @brief Restore the PHY register page saved by @ref hpm_enet_phy_select_page.
 *
 * @param phydev    PHY device
 * @param oldpage   Page number returned by hpm_enet_phy_select_page()
 */
void hpm_enet_phy_restore_page(hpm_enet_phy_dev_t *phydev, int oldpage);

/**
 * @brief Read a PHY register via page switching.
 *
 * Switches to the requested page, reads the register, then restores the
 * original page.  The sequence is @em not atomic — individual MDIO
 * transactions within select, read, and restore are independently locked,
 * but no lock is held across the entire sequence.  This is a deliberate
 * trade-off to avoid re-entering the per-transaction lock inside driver
 * page callbacks.
 *
 * @param phydev    PHY device
 * @param page      Page number
 * @param reg       Register address
 * @param val       Output value
 * @return 0 on success, negative on error
 */
int hpm_enet_phy_page_reg_read(hpm_enet_phy_dev_t *phydev, uint16_t page, uint16_t reg, uint16_t *val);

/**
 * @brief Write a PHY register via page switching.
 *
 * @copydetails hpm_enet_phy_page_reg_read
 */
int hpm_enet_phy_page_reg_write(hpm_enet_phy_dev_t *phydev, uint16_t page, uint16_t reg, uint16_t val);

/**
 * @brief Modify PHY register bits (read-modify-write).
 *
 * @param phydev    PHY device
 * @param reg       Register address
 * @param clr_mask  Bits to clear
 * @param set_mask  Bits to set
 * @return 0 on success, negative on error
 */
int hpm_enet_phy_reg_modify(hpm_enet_phy_dev_t *phydev, uint16_t reg, uint16_t clr_mask, uint16_t set_mask);

/** @} */ /* end of enet_genphy */

void hpm_enet_phy_delay_ms(uint32_t ms); /**< busy-wait delay, not suitable for OS */

#endif /* HPM_ENET_PHY_H */
