.. _hpm_enet_phy_readme:

HPM ENET PHY Framework
======================

Overview
--------

The HPM ENET PHY framework provides a lightweight, event-driven abstraction for
Ethernet PHY management on resource-constrained embedded systems.  Key features:

- **Auto-detection**: PHY ID probing and automatic driver matching
- **Auto-address scan**: MDIO bus scan when the PHY address is unknown
- **Event notification**: Lifecycle event hooks and link-change callbacks — inject
  custom register operations and monitor link state without modifying framework or
  driver code
- **Optional link polling**: Link monitoring via a 1 Hz tick; can be omitted entirely
  for deterministic workloads where the link is static after power-up
- **Page register support**: Built-in page select/restore for PHYs with multi-page
  register maps
- **MMD access**: Clause 22 indirect MMD read/write for extended register access
- **8 built-in drivers**: RTL8211F, RTL8201F, JL1111, LAN8720A, DP83826, DP83848, DP83867, VSC8541
- **Generic fallback**: Any IEEE 802.3 Clause 22 compliant PHY works out of the box
- **Static allocation**: No dynamic memory — device and notifier pools sized at
  compile time
- **OS-ready**: Optional locking primitives for RTOS integration

Architecture
------------

The framework uses a two-layer model:

.. code-block:: none

   +----------------------------+
   |        Application         |
   +-------------+--------------+
                 |
   +-------------v--------------+
   |    hpm_enet_phy_dev          |  PHY device instance (state, speed, duplex ...)
   |    hpm_enet_phy_drv          |  PHY chip driver  (RTL8211, DP83867 ...)
   +-------------+--------------+
                 |
   +-------------v--------------+
   |    hpm_enet_phy_bd_info      |  Board-level info (interface type, MDIO ops ...)
   |    hpm_enet_phy_bd_ops       |  Board-level callbacks (read, write, init, reset)
   +-------------+--------------+
                 |
   +-------------v--------------+
   |    MDIO bus (ENET/TSW)     |
   +----------------------------+

- **``hpm_enet_phy_bd_info``** — describes the physical wiring: MDIO address,
  interface type (MII / RMII / RGMII), hardware callbacks, and
  interface-specific parameters (REF_CLK source, RGMII delay).
- **``hpm_enet_phy_drv``** — per-chip driver identified by PHY ID + mask.
  Provides custom ``soft_reset``, ``config_init``, ``set_loopback``, and
  page register access.  Falls back to the generic IEEE 802.3 driver when
  no specific match is found.

Data Types
----------

Interface Type
~~~~~~~~~~~~~~

.. code-block:: c

   typedef enum {
       HPM_ENET_PHY_INTERFACE_MII = 0,
       HPM_ENET_PHY_INTERFACE_RMII,
       HPM_ENET_PHY_INTERFACE_RGMII,
   } hpm_enet_phy_interface_t;

Link Speed and Duplex
~~~~~~~~~~~~~~~~~~~~~

.. code-block:: c

   typedef enum {
       HPM_ENET_PHY_SPEED_UNKNOWN = 0,
       HPM_ENET_PHY_SPEED_10M,
       HPM_ENET_PHY_SPEED_100M,
       HPM_ENET_PHY_SPEED_1000M,
   } hpm_enet_phy_speed_t;

   typedef enum {
       HPM_ENET_PHY_DUPLEX_UNKNOWN = 0,
       HPM_ENET_PHY_DUPLEX_HALF,
       HPM_ENET_PHY_DUPLEX_FULL,
   } hpm_enet_phy_duplex_t;

Feature Capability Bitmap
~~~~~~~~~~~~~~~~~~~~~~~~~

.. code-block:: c

   #define HPM_ENET_PHY_FEATURE_10BASET_HALF   0x0001
   #define HPM_ENET_PHY_FEATURE_10BASET_FULL   0x0002
   #define HPM_ENET_PHY_FEATURE_100BASET_HALF  0x0004
   #define HPM_ENET_PHY_FEATURE_100BASET_FULL  0x0008
   #define HPM_ENET_PHY_FEATURE_1000BASET_HALF 0x0010
   #define HPM_ENET_PHY_FEATURE_1000BASET_FULL 0x0020
   #define HPM_ENET_PHY_FEATURE_AUTONEG        0x0040
   #define HPM_ENET_PHY_FEATURE_TP             0x0080
   #define HPM_ENET_PHY_FEATURE_MII            0x0100
   #define HPM_ENET_PHY_FEATURE_PAUSE          0x0800
   #define HPM_ENET_PHY_FEATURE_ASYM_PAUSE     0x1000

   /* Composite sets */
   #define HPM_ENET_PHY_FEATURE_BASIC  (HPM_ENET_PHY_FEATURE_10BT | HPM_ENET_PHY_FEATURE_100BT | HPM_ENET_PHY_FEATURE_DEFAULT)
   #define HPM_ENET_PHY_FEATURE_GBIT   (HPM_ENET_PHY_FEATURE_BASIC | HPM_ENET_PHY_FEATURE_1000BT)

Board-Level Operations
~~~~~~~~~~~~~~~~~~~~~~

.. code-block:: c

   typedef struct hpm_enet_phy_bd_ops {
       int (*read)(hpm_enet_phy_bd_info_t *bd, int phy_addr, uint16_t reg, uint16_t *val);
       int (*write)(hpm_enet_phy_bd_info_t *bd, int phy_addr, uint16_t reg, uint16_t val);
       void (*init)(hpm_enet_phy_dev_t *phydev);
       void (*reset)(hpm_enet_phy_dev_t *phydev);
   } hpm_enet_phy_bd_ops_t;

- **read / write** — Mandatory.  MDIO register access, typically wraps the
  ENET or TSW peripheral's PHY read/write functions.
- **init** — Optional.  Called before any hardware access.  Use this to
  configure pinmux, enable clocks, and — critically — register event
  callbacks that need to fire during the create sequence (see
  :ref:`event_system`).
- **reset** — Optional.  GPIO-based hardware reset: assert → hold →
  de-assert → settle.

Board-Level Info
~~~~~~~~~~~~~~~~

.. code-block:: c

   typedef struct hpm_enet_phy_bd_info {
       hpm_enet_phy_interface_t if_type;
       int phy_addr;             /* PHY address, HPM_ENET_PHY_PHY_ADDR_AUTO (-1) to auto-detect */
       uint8_t port;             /* port index (ESC, TSW, ...), 0 if unused */
       uint8_t offset;           /* address offset added by the bus hardware
                                    (ESC, ...), 0 if unused */
       hpm_enet_phy_bd_ops_t ops;  /* embedded by value */
       void *priv;               /* must be static/heap/global memory */
       union {
           hpm_enet_phy_bd_info_rmii_t rmii;
           hpm_enet_phy_bd_info_rgmii_t rgmii;
           hpm_enet_phy_bd_info_mii_t mii;
       };
   } hpm_enet_phy_bd_info_t;

.. note::

   ``priv`` must reference static, heap, or global memory — a stack or
   temporary pointer will dangle after the create call returns.

``phy_addr`` and the ``phy_addr`` argument of ``ops.read`` / ``ops.write``
are **logical** addresses; ``mdio_bus_addr = phy_addr + offset``, where
``offset`` is added by the bus hardware (e.g. the ESC PDI MDIO)
automatically.

Initialize ``bd_info`` with ``hpm_enet_phy_bd_info_init()`` before populating
the fields.

Quick Start
-----------

Step 1: Implement Board-Level MDIO Callbacks
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

The framework decouples MDIO transport from the PHY driver.  Provide
``read`` and ``write`` wrappers around the MCU's Ethernet peripheral:

.. code-block:: c

   static int board_mdio_read(hpm_enet_phy_bd_info_t *bd, int phy_addr,
                               uint16_t reg, uint16_t *val)
   {
       return enet_read_phy(HPM_ENET0, phy_addr, reg, val)
              == status_success ? 0 : -1;
   }

   static int board_mdio_write(hpm_enet_phy_bd_info_t *bd, int phy_addr,
                                uint16_t reg, uint16_t val)
   {
       return enet_write_phy(HPM_ENET0, phy_addr, reg, val)
              == status_success ? 0 : -1;
   }

Step 2: Populate bd_info
~~~~~~~~~~~~~~~~~~~~~~~~

.. code-block:: c

   hpm_enet_phy_bd_info_t bd;
   hpm_enet_phy_bd_info_init(&bd);

   bd.ops.read  = board_mdio_read;
   bd.ops.write = board_mdio_write;
   bd.ops.init  = board_phy_init;   /* optional — see Step 4 */
   bd.ops.reset = board_phy_reset;  /* optional */
   bd.if_type   = HPM_ENET_PHY_INTERFACE_RGMII;
   bd.phy_addr  = 2;                /* or HPM_ENET_PHY_PHY_ADDR_AUTO */
   bd.priv      = HPM_ENET0;

Step 3: Create the PHY Device
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. code-block:: c

   phydev = hpm_enet_phy_create(&bd);
   if (!phydev) {
       printf("PHY create failed\n");
       return -1;
   }
   printf("PHY: id=0x%08lx drv=%s\n", phydev->phy_id, phydev->phy_drv->name);

At this point the PHY is fully initialized: hardware reset, ID probe,
driver match, soft reset, and config init have all completed.  The link
is operational — no further calls are required for basic operation.

Step 4 (Optional): Start Link Monitoring
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

If the application needs runtime link-state change detection, start
polling and call the handler periodically (typically at 1 Hz):

.. code-block:: c

   hpm_enet_phy_poll_start(phydev);

   /* Call from a main loop or OS thread: */
   hpm_enet_phy_dev_poll_per_sec();

Step 5 (Optional): Adjust Link Settings at Runtime
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. code-block:: c

   /* Restrict auto-negotiation to 100M full-duplex only */
   hpm_enet_phy_set(phydev, HPM_ENET_PHY_AUTONEG_ENABLE,
                  HPM_ENET_PHY_FEATURE_100BASET_FULL,
                  HPM_ENET_PHY_SPEED_UNKNOWN, HPM_ENET_PHY_DUPLEX_UNKNOWN);

Step 6: Tear Down
~~~~~~~~~~~~~~~~~

.. code-block:: c

   hpm_enet_phy_destroy(phydev);

.. _event_system:

Event Callback System
---------------------

Design Intent
~~~~~~~~~~~~~

PHY chips differ widely in their vendor-specific register sets — LED
configuration, RGMII skew, broadcast response behavior, and extended
capability registers are all chip-specific.  Hard-coding every possible
configuration in the framework or driver is neither practical nor
maintainable.

The event system solves this by exposing **hook points** at precise
moments in the device lifecycle.  The user registers callbacks that the
framework invokes at these points, injecting custom register operations
**without modifying a single line of framework or driver code**.

Two independent notifier chains are provided:

- **Event notifiers** — fire on lifecycle milestones (reset, probe,
  config init) and link state transitions.
- **Link notifiers** — fire on link up / down / change, carrying the
  resolved speed and duplex.

Event Types and Trigger Timing
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

======================= ====================================================== ==========================================
Event                    Triggered When                                          Typical Use
======================= ====================================================== ==========================================
``PRE_HW_RESET``         Before ``bd_ops->reset()``                             Snapshot PHY state before GPIO reset
``POST_HW_RESET``        After ``bd_ops->reset()`` returns                      Restore extension register defaults
``PRE_ID_PROBE``         Before MDIO read of PHYID registers                    Resolve multi-PHY bus contention
``POST_ID_PROBE``        After PHY ID read and driver match                     Verify correct driver binding
``PRE_SOFT_RESET``       Before BMCR reset bit write                            Save extension registers about to be lost
``POST_SOFT_RESET``      After BMCR reset bit self-clears                       Restore saved extension registers
``PRE_CONFIG_INIT``      Before reading BMSR/ESTATUS capabilities               Pre-adjust advertising mask
``POST_CONFIG_INIT``     After ``supported`` / ``advertising`` populated        Write extension registers, override caps
``LINK_DOWN``            State machine leaves RUNNING                           Notify protocol stack of link loss
``LINK_UP``              State machine enters RUNNING                           Notify protocol stack link is ready
``LINK_UP_CHANGE``       Speed or duplex changed while link remained up         Reconfigure MAC for new speed/duplex
======================= ====================================================== ==========================================

The four PRE/POST pairs (eight events) fire during ``hpm_enet_phy_create()``
in this order (the HW reset pair only fires when ``bd_ops->reset`` is
provided):

.. code-block:: none

   PRE_HW_RESET  →  ops->reset()  →  POST_HW_RESET
   PRE_ID_PROBE   →  read PHYID    →  POST_ID_PROBE
   PRE_SOFT_RESET →  soft_reset()  →  POST_SOFT_RESET
   PRE_CONFIG_INIT → config_init() → POST_CONFIG_INIT

Registering and Unregistering Callbacks
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. code-block:: c

   /* Event callback signature */
   void my_event_cb(hpm_enet_phy_dev_t *phydev, void *priv, hpm_enet_phy_event_t event);

   /* Link-change callback signature */
   void my_link_cb(hpm_enet_phy_dev_t *phydev, void *priv,
                   hpm_enet_phy_link_event_t event,
                   hpm_enet_phy_speed_t speed, hpm_enet_phy_duplex_t duplex);

Register callbacks **inside ``bd_ops->init()``** to catch events that fire
during ``create()``:

.. code-block:: c

   static void board_phy_init(hpm_enet_phy_dev_t *phydev)
   {
       /* Pinmux, clock enable ... */

       hpm_enet_phy_register_event(phydev, my_event_cb, NULL);
       hpm_enet_phy_register_adjust_link(phydev, my_link_cb, NULL);
   }

Callbacks registered after ``create()`` returns will only see
``LINK_DOWN``, ``LINK_UP``, and ``LINK_UP_CHANGE`` events — the
PRE/POST events have already fired.

.. note::

   - The same callback can be registered on multiple PHY devices.
   - A given callback is deduplicated per device — registering the same
     function pointer twice is a no-op.
   - Unregister with ``hpm_enet_phy_unregister_event(phydev, cb)`` or
     ``hpm_enet_phy_unregister_adjust_link(phydev, cb)``.

Case Study: Multi-PHY Bus Contention
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Some PHYs (e.g. JL1111) respond to MDIO broadcast address 0 regardless
of their assigned address.  When two such PHYs share the same MDIO bus,
probing one PHY triggers a response from the other, causing bus
contention.

Solution: use ``PRE_ID_PROBE`` to disable the broadcast response on the
first PHY *before* the framework probes the second one.

.. note::

   This pattern requires a known PHY address.  With
   ``HPM_ENET_PHY_PHY_ADDR_AUTO`` the MDIO scan runs before the first
   ``PRE_ID_PROBE`` fires, so assign ``bd_info.phy_addr`` explicitly when
   relying on it.

   The scan covers ``0 ~ 31 - offset``; the logical address plus ``offset``
   must not exceed the 5-bit bus address limit (``hpm_enet_phy_create()``
   rejects such a configuration).  With a non-zero ``offset`` the physical
   broadcast address 0 is unreachable, so the address-0 contention described
   here only occurs when ``offset`` is 0.

.. code-block:: c

   static void phy_event_cb(hpm_enet_phy_dev_t *phydev, void *priv,
                             hpm_enet_phy_event_t event)
   {
       if (event == HPM_ENET_PHY_EVENT_PRE_ID_PROBE) {
           /* Disable broadcast response on PHY1 so PHY0 can be probed safely */
           int oldpage = hpm_enet_phy_select_page(phydev, 31);
           hpm_enet_phy_reg_write(phydev, 16, 0x0000);  /* clear broadcast enable */
           hpm_enet_phy_restore_page(phydev, oldpage);
       }
   }

   /* Create PHY1 first — its PRE_ID_PROBE will fire, disabling broadcast */
   hpm_enet_phy_dev_t *phy1 = hpm_enet_phy_create(&bd1);

   /* Now PHY0 can be probed safely — PHY1 no longer responds to broadcast */
   hpm_enet_phy_dev_t *phy0 = hpm_enet_phy_create(&bd0);

This pattern is the primary use case for event hooks — board-level or
bus-level quirks that the framework cannot anticipate, resolved without
any framework modification.

Link State Monitoring (Polling)
-------------------------------

Polling is **optional**.  ``hpm_enet_phy_create()`` already completes
hardware initialization and auto-negotiation configuration; the link
operates correctly without any periodic servicing — the state machine
is a change-detection mechanism, not a functional prerequisite.

Enable polling only when the application must detect runtime link changes
(cable unplug/replug, speed renegotiation):

.. code-block:: c

   hpm_enet_phy_poll_start(phydev);   /* enter AN state, begin link monitoring */

   void timer_1hz_task(void) {
       hpm_enet_phy_dev_poll_per_sec();  /* drive state machine */
   }

   hpm_enet_phy_poll_stop(phydev);    /* transition to HALTED, polling skips device */

Each ``poll_per_sec`` call reads multiple MDIO registers per active PHY —
at typical MDIO bus speeds this amounts to tens of microseconds per tick.
For latency-sensitive applications, this overhead should be budgeted;
for applications that do not need runtime link-change awareness, the
call can be omitted entirely.

Adding a New PHY Driver
-----------------------

Driver Binding Flow
~~~~~~~~~~~~~~~~~~~

1. The framework reads the PHY ID from registers 2 and 3.
2. ``phy_drvs[]`` is searched in order; the first driver satisfying
   ``(phy_id & drv->phy_id_mask) == (drv->phy_id & drv->phy_id_mask)``
   is selected.
3. **If no driver matches, the genphy fallback is used automatically.**
   The generic IEEE 802.3 driver (``hpm_enet_genphy_drv``, ID ``0xffffffff``,
   mask ``0xffffffff``) operates any Clause 22 compliant PHY through
   standard registers — soft reset, auto-negotiation, and link status
   monitoring all work correctly without any chip-specific code.
   A dedicated driver is only needed for non-standard features such as
   RGMII delay configuration, RMII clock direction, or paged register access.

Registration Steps
~~~~~~~~~~~~~~~~~~

**1. Create** ``components/enet_phy/phy/<chip>.c`` **and define the driver struct:**

.. code-block:: c

   #define MYCHIP_PHY_ID      0x00123456
   #define MYCHIP_PHY_ID_MASK 0xFFFFFFF0

   static int mychip_config_init(hpm_enet_phy_dev_t *phydev)
   {
       /* Always call genphy first to populate supported / advertising */
       int ret = hpm_enet_genphy_config_init(phydev);
       if (ret < 0)
           return ret;

       /* Chip-specific register writes go here */

       return 0;
   }

   hpm_enet_phy_drv_t mychip_drv = {
       .phy_id        = MYCHIP_PHY_ID,
       .phy_id_mask   = MYCHIP_PHY_ID_MASK,
       .name          = "MyChip",
       .features      = HPM_ENET_PHY_FEATURE_GBIT,       /* or HPM_ENET_PHY_FEATURE_BASIC */
       .soft_reset    = NULL,                       /* NULL → use genphy        */
       .config_init   = mychip_config_init,         /* NULL → use genphy        */
       .read_page     = NULL,                       /* set if paged registers   */
       .write_page    = NULL,
       .set_loopback  = NULL,                       /* NULL → use genphy        */
   };

**2. Register the driver** in ``hpm_enet_phy.c``:

.. code-block:: c

   #if defined(CONFIG_HPM_ENET_PHY_MYCHIP) && CONFIG_HPM_ENET_PHY_MYCHIP
   extern hpm_enet_phy_drv_t mychip_drv;
   #endif

   static hpm_enet_phy_drv_t *phy_drvs[] = {
       &hpm_enet_genphy_drv,
       /* ... existing drivers ... */
   #if defined(CONFIG_HPM_ENET_PHY_MYCHIP) && CONFIG_HPM_ENET_PHY_MYCHIP
       &mychip_drv,
   #endif
   };

**3. Add the driver to the build and enable it on the boards that use it.**

Extend ``components/enet_phy/CMakeLists.txt`` the same way as the existing
entries — a driver is compiled only when its environment variable is set to
a non-zero value:

.. code-block:: cmake

   if(NOT $ENV{CONFIG_HPM_ENET_PHY_MYCHIP} EQUAL 0)
       sdk_compile_definitions(-DCONFIG_HPM_ENET_PHY_MYCHIP=1)
       sdk_src(phy/mychip.c)
   endif()

Then switch it on from ``boards/<board>/CMakeLists.txt``, or from the
application ``CMakeLists.txt`` before ``find_package(hpm-sdk)``:

.. code-block:: cmake

   set(ENV{CONFIG_HPM_ENET_PHY_MYCHIP} 1)

``CONFIG_HPM_ENET_PHY_MYCHIP`` is a process environment variable, not a
cache variable: the board is added to the build before the components, so
the value is visible when the component CMakeLists is processed.  A driver
whose variable is unset is not compiled at all.

Minimal Driver (Genphy-Only)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~

If the PHY requires no special configuration, only ``phy_id``,
``phy_id_mask``, ``name``, and ``features`` are needed — all callbacks
can be ``NULL``.  The framework automatically delegates to the generic
genphy implementation.  See ``rtl8211.c``, ``lan8720.c``, or
``dp83848.c`` for examples.

Custom ``config_init``
~~~~~~~~~~~~~~~~~~~~~~

When the PHY needs chip-specific register writes after the standard
init, implement a ``config_init`` callback.  The callback **must** call
``hpm_enet_genphy_config_init()`` first, then apply custom settings.

The primary responsibility of a custom ``config_init`` is translating
the board-level interface parameters from ``bd_info`` into PHY register
writes.  The driver reads the parameters via:

.. code-block:: c

   /* Interface type — selects the active union member */
   switch (phydev->bd_info.if_type) {
   case HPM_ENET_PHY_INTERFACE_RMII:
       /* configure REF_CLK direction from bd_info.rmii.clk_src */
       break;
   case HPM_ENET_PHY_INTERFACE_RGMII:
       /* program TX/RX delay from bd_info.rgmii.tx_delay_val etc. */
       break;
   default:
       break;
   }

See ``dp83867.c`` (RGMII delay via MMD), ``rtl8201.c`` (RMII clock
direction via paged register), and ``jl1111.c`` (RMII mode and TX/RX
skew via paged register) for complete examples.

Page Register Support
~~~~~~~~~~~~~~~~~~~~~

For PHYs with multi-page register maps, provide ``read_page`` and
``write_page`` callbacks.  The framework exposes
``hpm_enet_phy_select_page()`` / ``hpm_enet_phy_restore_page()`` and
``hpm_enet_phy_page_reg_read()`` / ``hpm_enet_phy_page_reg_write()`` for page-safe
access.  See ``jl1111.c`` and ``rtl8201.c`` for examples.

Notes
-----

- **Polling is optional.**  For applications that only need one-time
  initialization, ``hpm_enet_phy_create()`` is sufficient — the PHY is
  operational after it returns.  Applications that do not need runtime link-change awareness can omit
  polling to avoid per-second MDIO bus overhead.
- **``bd_info.priv`` lifetime.**  The pointer must reference static, heap,
  or global memory.  Stack variables will dangle after ``create()`` returns.
- **``get`` returns framework-confirmed state.**  ``hpm_enet_phy_get()``
  reports ``link=true`` only when the state machine is in RUNNING (speed
  and duplex fully resolved).  This differs from ``phydev->link``, which
  reflects the raw BMSR LSTATUS bit.
- **Event callbacks in ``init()``.**  To observe PRE/POST events during
  ``create()``, callbacks must be registered inside ``bd_ops->init()`` —
  it is the only opportunity to register before hardware operations begin.
- **Thread / interrupt safety.**  All public APIs are **non-interrupt-safe**
  by default.  In a bare-metal environment, framework functions should be
  called from the main loop or a timer task — never directly from an ISR.
  To call from ISR context (e.g. driving polling from a hardware timer
  interrupt), the user must implement ``HPM_ENET_PHY_LOCK`` /
  ``HPM_ENET_PHY_UNLOCK`` macros to provide interrupt disable/restore
  protection.
  When ``CONFIG_HPM_ENET_PHY_SUPPORT_OS=1``, the framework uses a single
  global lock for all MDIO register access and notifier state modifications,
  providing thread safety across multiple tasks — but it still cannot be
  relied upon for calling from interrupt context.  Multiple PHYs (even on
  different MDIO buses) share this lock — a deliberate simplification that
  keeps the implementation compact and the critical sections short.  At
  typical PHY counts (1–2 devices), per-bus locking would add complexity
  with no practical benefit.
