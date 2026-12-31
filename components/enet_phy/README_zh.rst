.. _hpm_enet_phy_readme_zh:

HPM ENET PHY 框架
=================

概述
----

HPM ENET PHY 框架是一个面向资源受限嵌入式系统的轻量级、事件驱动的
以太网 PHY 管理抽象层。主要特性：

- **自动识别**：PHY ID 探测与驱动自动匹配
- **地址自动扫描**：未知 PHY 地址时自动扫描 MDIO 总线
- **事件通知**：生命周期事件钩子和链路变化回调 —— 无需修改框架或驱动代码
  即可注入自定义寄存器操作、监控链路状态
- **链路轮询可选**：通过 1 Hz 滴答驱动链路监控；对于链路在启动后保持静态的
  确定性负载，可完全省略轮询
- **分页寄存器支持**：内置 page select/restore，支持多页寄存器映射的 PHY
- **MMD 访问**：通过 Clause 22 间接访问 MMD 寄存器
- **8 款内置驱动**：RTL8211F、RTL8201F、JL1111、LAN8720A、DP83826、DP83848、DP83867、VSC8541
- **通用兜底驱动**：任何符合 IEEE 802.3 Clause 22 的 PHY 均可直接使用
- **静态分配**：无动态内存 —— 设备和通知器池大小在编译时确定
- **OS 就绪**：可选的锁原语，支持 RTOS 集成

架构
----

框架采用两层模型：

.. code-block:: none

   +----------------------------+
   |          应用层            |
   |  (板级初始化、回调注册)    |
   +-------------+--------------+
                 |
   +-------------v--------------+
   |    hpm_enet_phy_dev          |  PHY 设备实例 (状态、速率、双工...)
   |    hpm_enet_phy_drv          |  PHY 芯片驱动 (RTL8211, DP83867 ...)
   +-------------+--------------+
                 |
   +-------------v--------------+
   |    hpm_enet_phy_bd_info      |  板级信息 (接口类型、MDIO 操作...)
   |    hpm_enet_phy_bd_ops       |  板级回调 (read, write, init, reset)
   +-------------+--------------+
                 |
   +-------------v--------------+
   |    MDIO 总线 (ENET/TSW)    |
   +----------------------------+

- **``hpm_enet_phy_bd_info``** — 描述物理连线：MDIO 地址、接口类型
  (MII / RMII / RGMII)、硬件回调及接口相关参数（REF_CLK 源、RGMII 延迟）。
- **``hpm_enet_phy_drv``** — 通过 PHY ID + 掩码标识的芯片驱动。
  提供自定义 ``soft_reset``、``config_init``、``set_loopback`` 和分页寄存器访问。
  未匹配到专用驱动时回退至通用 IEEE 802.3 驱动。

数据类型
--------

接口类型
~~~~~~~~

.. code-block:: c

   typedef enum {
       HPM_ENET_PHY_INTERFACE_MII = 0,
       HPM_ENET_PHY_INTERFACE_RMII,
       HPM_ENET_PHY_INTERFACE_RGMII,
   } hpm_enet_phy_interface_t;

链路速率与双工
~~~~~~~~~~~~~~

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

能力特性位图
~~~~~~~~~~~~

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

   /* 组合特性集 */
   #define HPM_ENET_PHY_FEATURE_BASIC  (HPM_ENET_PHY_FEATURE_10BT | HPM_ENET_PHY_FEATURE_100BT | HPM_ENET_PHY_FEATURE_DEFAULT)
   #define HPM_ENET_PHY_FEATURE_GBIT   (HPM_ENET_PHY_FEATURE_BASIC | HPM_ENET_PHY_FEATURE_1000BT)

板级操作
~~~~~~~~

.. code-block:: c

   typedef struct hpm_enet_phy_bd_ops {
       int (*read)(hpm_enet_phy_bd_info_t *bd, int phy_addr, uint16_t reg, uint16_t *val);
       int (*write)(hpm_enet_phy_bd_info_t *bd, int phy_addr, uint16_t reg, uint16_t val);
       void (*init)(hpm_enet_phy_dev_t *phydev);
       void (*reset)(hpm_enet_phy_dev_t *phydev);
   } hpm_enet_phy_bd_ops_t;

- **read / write** — 必选。MDIO 寄存器访问，通常封装 ENET 或 TSW
  外设的 PHY 读写函数。
- **init** — 可选。在任何硬件访问之前调用。在此配置引脚复用、使能时钟，
  以及——关键——注册需要在 create 过程中触发的事件回调（参考 :ref:`event_system_zh`）。
- **reset** — 可选。基于 GPIO 的硬件复位：拉低 → 保持 → 释放 → 等待稳定。

板级信息
~~~~~~~~

.. code-block:: c

   typedef struct hpm_enet_phy_bd_info {
       hpm_enet_phy_interface_t if_type;
       int phy_addr;             /* PHY 地址，HPM_ENET_PHY_PHY_ADDR_AUTO (-1) 为自动探测 */
       uint8_t port;             /* 端口索引（ESC/TSW 等），未使用填 0 */
       uint8_t offset;           /* 总线硬件叠加的地址偏移（ESC 等），未使用填 0 */
       hpm_enet_phy_bd_ops_t ops;  /* 值嵌入，与调用者栈解耦 */
       void *priv;               /* 必须指向静态/堆/全局内存 */
       union {
           hpm_enet_phy_bd_info_rmii_t rmii;
           hpm_enet_phy_bd_info_rgmii_t rgmii;
           hpm_enet_phy_bd_info_mii_t mii;
       };
   } hpm_enet_phy_bd_info_t;

.. note::

   ``priv`` 必须指向静态、堆或全局内存 —— 栈或临时指针将在 create 返回后失效。

``phy_addr`` 以及 ``ops.read`` / ``ops.write`` 的 ``phy_addr`` 参数都是
**逻辑地址**；``mdio_bus_addr = phy_addr + offset``，偏移由总线硬件（如 ESC
的 PDI MDIO）自动叠加。

填充字段前使用 ``hpm_enet_phy_bd_info_init()`` 初始化 ``bd_info``。

快速上手
--------

第一步：实现板级 MDIO 回调
~~~~~~~~~~~~~~~~~~~~~~~~~~

框架将 MDIO 传输与 PHY 驱动解耦。提供封装 MCU 以太网外设的
``read`` / ``write`` 函数：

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

第二步：填充 bd_info
~~~~~~~~~~~~~~~~~~~~

.. code-block:: c

   hpm_enet_phy_bd_info_t bd;
   hpm_enet_phy_bd_info_init(&bd);

   bd.ops.read  = board_mdio_read;
   bd.ops.write = board_mdio_write;
   bd.ops.init  = board_phy_init;   /* 可选 — 见第四步 */
   bd.ops.reset = board_phy_reset;  /* 可选 */
   bd.if_type   = HPM_ENET_PHY_INTERFACE_RGMII;
   bd.phy_addr  = 2;                /* 或 HPM_ENET_PHY_PHY_ADDR_AUTO */
   bd.priv      = HPM_ENET0;

第三步：创建 PHY 设备
~~~~~~~~~~~~~~~~~~~~~

.. code-block:: c

   phydev = hpm_enet_phy_create(&bd);
   if (!phydev) {
       printf("PHY create failed\n");
       return -1;
   }
   printf("PHY: id=0x%08lx drv=%s\n", phydev->phy_id, phydev->phy_drv->name);

此时 PHY 已完全初始化：硬件复位、ID 探测、驱动匹配、软复位、配置初始化
均已完成。链路已可正常工作 —— 无需任何额外调用。

第四步（可选）：启动链路监控
~~~~~~~~~~~~~~~~~~~~~~~~~~~~

如果应用需要在运行时检测链路变化（插拔网线、速率重协商），启动轮询
并周期调用处理函数（典型频率 1 Hz）：

.. code-block:: c

   hpm_enet_phy_poll_start(phydev);

   /* 在主循环或 OS 线程中调用： */
   hpm_enet_phy_dev_poll_per_sec();

第五步（可选）：运行时调整链路参数
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. code-block:: c

   /* 限制自协商仅通告 100M 全双工 */
   hpm_enet_phy_set(phydev, HPM_ENET_PHY_AUTONEG_ENABLE,
                  HPM_ENET_PHY_FEATURE_100BASET_FULL,
                  HPM_ENET_PHY_SPEED_UNKNOWN, HPM_ENET_PHY_DUPLEX_UNKNOWN);

第六步：销毁设备
~~~~~~~~~~~~~~~~

.. code-block:: c

   hpm_enet_phy_destroy(phydev);

.. _event_system_zh:

事件回调系统
------------

设计意图
~~~~~~~~

各 PHY 芯片在厂商特定寄存器上差异显著 —— LED 配置、RGMII 偏斜控制、
广播响应行为、扩展能力寄存器、私有调试特性均为芯片特定。在框架或驱动中
固化每一种可能的配置既不现实也不可维护。

事件系统通过在设备生命周期的精确时刻暴露**钩子点**来解决这一问题。
用户注册的回调在框架调用时接收事件和 PHY 设备指针，在恰当时机注入
任意的寄存器读写操作 —— **不需要修改框架或驱动的任何一行代码**。

框架提供两条独立的通知链：

- **事件通知器** — 在生命周期里程碑（复位、探测、配置初始化）和
  链路状态迁移时触发。
- **链路通知器** — 在链路 up / down / change 时触发，携带已解析的
  速率和双工信息。

事件类型与触发时机
~~~~~~~~~~~~~~~~~~

======================= ====================================================== ==========================================
事件                     触发时机                                               典型用途
======================= ====================================================== ==========================================
``PRE_HW_RESET``         调用 ``bd_ops->reset()`` 之前                          GPIO 复位前保存 PHY 状态快照
``POST_HW_RESET``        ``bd_ops->reset()`` 返回后                             恢复扩展寄存器默认值
``PRE_ID_PROBE``         首次 MDIO 读取 PHYSID1 之前                            解决多 PHY 总线冲突
``POST_ID_PROBE``        驱动匹配完成后                                         验证驱动绑定是否正确
``PRE_SOFT_RESET``       写入 BMCR_RESET 位之前                                 保存即将丢失的扩展寄存器
``POST_SOFT_RESET``      BMCR_RESET 位自行清除后                                恢复已保存的扩展寄存器
``PRE_CONFIG_INIT``      读取 BMSR/ESTATUS 能力之前                             预先调整 advertising 掩码
``POST_CONFIG_INIT``     ``supported`` / ``advertising`` 填充完成               写扩展寄存器、覆盖能力声明
``LINK_DOWN``            状态机离开 RUNNING 态                                  通知协议栈链路断开
``LINK_UP``              状态机进入 RUNNING 态                                  通知协议栈链路就绪
``LINK_UP_CHANGE``       RUNNING 态内速率或双工发生变化                          通知 MAC 重新配置
======================= ====================================================== ==========================================

4 对共 8 个 PRE/POST 事件在 ``hpm_enet_phy_create()`` 中按以下顺序触发（硬件复位这一对仅在提供 ``bd_ops->reset`` 时才触发）：

.. code-block:: none

   PRE_HW_RESET  →  ops->reset()  →  POST_HW_RESET
   PRE_ID_PROBE   →  read PHYID    →  POST_ID_PROBE
   PRE_SOFT_RESET →  soft_reset()  →  POST_SOFT_RESET
   PRE_CONFIG_INIT → config_init() → POST_CONFIG_INIT

注册与注销回调
~~~~~~~~~~~~~~

.. code-block:: c

   /* 事件回调签名 */
   void my_event_cb(hpm_enet_phy_dev_t *phydev, void *priv, hpm_enet_phy_event_t event);

   /* 链路变化回调签名 */
   void my_link_cb(hpm_enet_phy_dev_t *phydev, void *priv,
                   hpm_enet_phy_link_event_t event,
                   hpm_enet_phy_speed_t speed, hpm_enet_phy_duplex_t duplex);

在 ``bd_ops->init()`` 内部注册回调，以捕获 ``create()`` 期间触发的事件：

.. code-block:: c

   static void board_phy_init(hpm_enet_phy_dev_t *phydev)
   {
       /* 引脚复用、时钟使能 ... */

       hpm_enet_phy_register_event(phydev, my_event_cb, NULL);
       hpm_enet_phy_register_adjust_link(phydev, my_link_cb, NULL);
   }

在 ``create()`` 返回后注册的回调只能收到 ``LINK_DOWN``、``LINK_UP``
和 ``LINK_UP_CHANGE`` 事件 —— PRE/POST 事件均已触发完毕。

.. note::

   - 同一回调可注册到多个 PHY 设备上。
   - 每个设备上同一回调函数指针自动去重 —— 重复注册同一函数指针为无操作。
   - 通过 ``hpm_enet_phy_unregister_event(phydev, cb)`` 或
     ``hpm_enet_phy_unregister_adjust_link(phydev, cb)`` 注销。

实战案例：多 PHY 总线冲突
~~~~~~~~~~~~~~~~~~~~~~~~~

某些 PHY（如 JL1111）在非零 MDIO 地址上仍响应广播地址 0。
当两个此类 PHY 共享同一 MDIO 总线时，探测地址 0 会触发两个 PHY
同时应答，造成总线冲突。

解决方案：利用 ``PRE_ID_PROBE`` 在框架探测第二个 PHY *之前*
禁用第一个 PHY 的广播响应。

.. note::

   该方案要求 PHY 地址已知。使用 ``HPM_ENET_PHY_PHY_ADDR_AUTO`` 时，MDIO 扫描在
   首次 ``PRE_ID_PROBE`` 之前完成，因此依赖此方案时应在 ``bd_info.phy_addr``
   中显式指定地址。

   扫描范围为 ``0 ~ 31 - offset``，逻辑地址与 ``offset`` 之和不允许越过 5 位
   总线地址上限（``hpm_enet_phy_create()`` 会拒绝越界配置）；``offset`` 非 0 时
   物理广播地址 0 无法访问，因此本节的地址 0 冲突只在 ``offset`` 为 0 时出现。

.. code-block:: c

   static void phy_event_cb(hpm_enet_phy_dev_t *phydev, void *priv,
                             hpm_enet_phy_event_t event)
   {
       if (event == HPM_ENET_PHY_EVENT_PRE_ID_PROBE) {
           /* 禁用 PHY1 的广播响应，使 PHY0 可被安全探测 */
           int oldpage = hpm_enet_phy_select_page(phydev, 31);
           hpm_enet_phy_reg_write(phydev, 16, 0x0000);  /* 清除广播使能位 */
           hpm_enet_phy_restore_page(phydev, oldpage);
       }
   }

   /* 先创建 PHY1 —— 其 PRE_ID_PROBE 将触发，禁用广播响应 */
   hpm_enet_phy_dev_t *phy1 = hpm_enet_phy_create(&bd1);

   /* 此时可安全探测 PHY0 —— PHY1 不再响应广播地址 */
   hpm_enet_phy_dev_t *phy0 = hpm_enet_phy_create(&bd0);

这是事件钩子的主要应用模式 —— 框架无法预见的板级或总线级特殊性，
无需任何框架修改即可解决。

链路状态监控（轮询）
--------------------

轮询是**可选的**。``hpm_enet_phy_create()`` 已完成硬件初始化和自协商
配置；链路正常运行不需要任何周期性服务 —— 状态机是变化检测机制，
而非功能前提。

仅在应用需要检测运行时链路变化（插拔网线、速率重协商）时才启动轮询：

.. code-block:: c

   hpm_enet_phy_poll_start(phydev);   /* 进入 AN 态，开始链路监控 */

   void timer_1hz_task(void) {
       hpm_enet_phy_dev_poll_per_sec();  /* 驱动状态机 */
   }

   hpm_enet_phy_poll_stop(phydev);    /* 迁移至 HALTED 态，轮询跳过该设备 */

每次 ``poll_per_sec`` 调用会为每个活跃 PHY 读取多个 MDIO 寄存器 ——
在典型的 MDIO 总线速率下，每次滴答的开销在数十微秒量级。对延迟
敏感的应用应评估此开销；不需要运行时链路变化感知的应用可完全省略
此调用。

添加新的 PHY 驱动
-----------------

驱动绑定流程
~~~~~~~~~~~~

1. 框架从寄存器 2、3 读取 PHY ID。
2. 按顺序搜索 ``phy_drvs[]`` 数组，首个满足
   ``(phy_id & drv->phy_id_mask) == (drv->phy_id & drv->phy_id_mask)``
   的驱动被选中。
3. **若未匹配到专用驱动，自动使用 genphy 兜底。**
   通用 IEEE 802.3 驱动 (``hpm_enet_genphy_drv``，ID ``0xffffffff``，
   掩码 ``0xffffffff``) 通过标准寄存器操作任何 Clause 22 兼容的 PHY
   —— 软复位、自协商、链路状态监控均可正常工作，无需芯片特定代码。
   仅当 PHY 需要非标准特性（RGMII 延迟配置、RMII 时钟方向、分页
   寄存器访问等）时才需要编写专用驱动。

注册步骤
~~~~~~~~

**1. 创建** ``components/enet_phy/phy/<chip>.c`` **并定义驱动结构体：**

.. code-block:: c

   #define MYCHIP_PHY_ID      0x00123456
   #define MYCHIP_PHY_ID_MASK 0xFFFFFFF0

   static int mychip_config_init(hpm_enet_phy_dev_t *phydev)
   {
       /* 必须先调用 genphy 填充 supported / advertising */
       int ret = hpm_enet_genphy_config_init(phydev);
       if (ret < 0)
           return ret;

       /* 芯片特定的寄存器写操作在此进行 */

       return 0;
   }

   hpm_enet_phy_drv_t mychip_drv = {
       .phy_id        = MYCHIP_PHY_ID,
       .phy_id_mask   = MYCHIP_PHY_ID_MASK,
       .name          = "MyChip",
       .features      = HPM_ENET_PHY_FEATURE_GBIT,       /* 或 HPM_ENET_PHY_FEATURE_BASIC */
       .soft_reset    = NULL,                       /* NULL → 使用 genphy        */
       .config_init   = mychip_config_init,         /* NULL → 使用 genphy        */
       .read_page     = NULL,                       /* 分页寄存器则设置          */
       .write_page    = NULL,
       .set_loopback  = NULL,                       /* NULL → 使用 genphy        */
   };

**2. 在** ``hpm_enet_phy.c`` **中注册驱动：**

.. code-block:: c

   #if defined(CONFIG_HPM_ENET_PHY_MYCHIP) && CONFIG_HPM_ENET_PHY_MYCHIP
   extern hpm_enet_phy_drv_t mychip_drv;
   #endif

   static hpm_enet_phy_drv_t *phy_drvs[] = {
       &hpm_enet_genphy_drv,
       /* ... 已有驱动 ... */
   #if defined(CONFIG_HPM_ENET_PHY_MYCHIP) && CONFIG_HPM_ENET_PHY_MYCHIP
       &mychip_drv,
   #endif
   };

**3. 把驱动加入构建，并在使用它的板子上打开。**

在 ``components/enet_phy/CMakeLists.txt`` 中按已有驱动的写法增加一段，只有对应的
环境变量被置为非零值时才会编译该驱动：

.. code-block:: cmake

   if(NOT $ENV{CONFIG_HPM_ENET_PHY_MYCHIP} EQUAL 0)
       sdk_compile_definitions(-DCONFIG_HPM_ENET_PHY_MYCHIP=1)
       sdk_src(phy/mychip.c)
   endif()

然后在 ``boards/<board>/CMakeLists.txt``，或应用工程的 ``CMakeLists.txt``
（需写在 ``find_package(hpm-sdk)`` 之前）中打开：

.. code-block:: cmake

   set(ENV{CONFIG_HPM_ENET_PHY_MYCHIP} 1)

``CONFIG_HPM_ENET_PHY_MYCHIP`` 是进程环境变量而不是 cache 变量：板级目录先于组件
加入构建，所以组件 CMakeLists 处理时能读到该值。变量未设置时该驱动完全不参与编译。

最小驱动（纯 genphy）
~~~~~~~~~~~~~~~~~~~~~

如果 PHY 无需特殊配置，只需 ``phy_id``、``phy_id_mask``、``name``
和 ``features`` —— 所有回调均可为 ``NULL``。框架自动委托给通用 genphy
实现。参见 ``rtl8211.c``、``lan8720.c``、``dp83848.c``。

自定义 ``config_init``
~~~~~~~~~~~~~~~~~~~~~~

当 PHY 需要芯片特定的寄存器操作时，实现 ``config_init`` 回调。
回调**必须**首先调用 ``hpm_enet_genphy_config_init()``，再施加自定义设置。

自定义 ``config_init`` 的主要职责是将 ``bd_info`` 中的板级接口参数
翻译为 PHY 寄存器写入。驱动通过以下方式读取参数：

.. code-block:: c

   /* 接口类型 — 决定活跃的联合体成员 */
   switch (phydev->bd_info.if_type) {
   case HPM_ENET_PHY_INTERFACE_RMII:
       /* 根据 bd_info.rmii.clk_src 配置 REF_CLK 方向 */
       break;
   case HPM_ENET_PHY_INTERFACE_RGMII:
       /* 使用 bd_info.rgmii.tx_delay_val 等配置 TX/RX 延迟 */
       break;
   default:
       break;
   }

完整示例参见 ``dp83867.c`` （通过 MMD 配置 RGMII 延迟）、
``rtl8201.c`` （通过分页寄存器配置 RMII 时钟方向）和
``jl1111.c`` （通过分页寄存器配置 RMII 模式和 TX/RX 偏斜）。

分页寄存器支持
~~~~~~~~~~~~~~

对于多页寄存器映射的 PHY，提供 ``read_page`` 和 ``write_page`` 回调。
框架通过 ``hpm_enet_phy_select_page()`` / ``hpm_enet_phy_restore_page()``
和 ``hpm_enet_phy_page_reg_read()`` / ``hpm_enet_phy_page_reg_write()`` 实现
分页安全的访问。参见 ``jl1111.c`` 和 ``rtl8201.c``。

注意事项
--------

- **轮询是可选的。** 对于仅需一次性初始化的应用，
  ``hpm_enet_phy_create()`` 已足够 —— 返回后 PHY 即可正常使用。
  不需要运行时链路变化感知的应用可省略轮询，以避免每秒的 MDIO 总线开销。
- **``bd_info.priv`` 生命周期。** 指针必须指向静态、堆或全局内存。
  栈变量在 ``create()`` 返回后将失效。
- **``get`` 返回框架确认的状态。** ``hpm_enet_phy_get()`` 仅当状态机
  处于 RUNNING 时（速率和双工已完全解析）报告 ``link=true``。
  这与 ``phydev->link`` 不同，后者反映原始 BMSR LSTATUS 位。
- **在 ``init()`` 中注册事件回调。** 要在 ``create()`` 期间观察
  PRE/POST 事件，必须在 ``bd_ops->init()`` 内注册回调 ——
  这是硬件操作开始前唯一的注册时机。
- **线程安全与中断安全。** 所有公共 API 默认**非中断安全**。裸机环境下，
  应从主循环或定时任务中调用框架函数，不应直接在 ISR 中调用。如需
  在 ISR 中使用（例如从硬件定时器中断驱动轮询），用户需实现
  ``HPM_ENET_PHY_LOCK`` / ``HPM_ENET_PHY_UNLOCK`` 宏以提供中断
  禁用/恢复保护。
  当 ``CONFIG_HPM_ENET_PHY_SUPPORT_OS=1`` 时，框架使用一个全局锁
  保护所有 MDIO 寄存器访问和通知器状态修改，提供多任务间的线程安全，但
  仍不能依赖该 OS 锁从中断上下文调用。多个 PHY（即使位于不同 MDIO 总线
  上）共享此锁 —— 这是刻意的简化，使实现保持紧凑且临界区极短。在典型的
  PHY 数量（1–2 个）下，逐总线锁只会增加复杂度而无实际收益。
