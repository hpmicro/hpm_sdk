/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#ifndef HPM_PEI_DRV_H
#define HPM_PEI_DRV_H

#include "hpm_common.h"
#include "hpm_soc_feature.h"
#include "hpm_pei_regs.h"

/**
 * @brief PEI driver APIs
 * @defgroup pei_interface PEI driver APIs
 * @ingroup io_interfaces
 * @{
 *
 */

/*============================================================================*/
/*                     Input Module (ABZ Decoder) Types                        */
/*============================================================================*/

/**
 * @brief Input filter signal selection
 */
typedef enum pei_input_filter_signal {
    pei_input_filter_signal_a = 0,     /**< A signal filter */
    pei_input_filter_signal_b = 1,     /**< B signal filter */
    pei_input_filter_signal_z = 2,     /**< Z signal filter */
    pei_input_filter_signal_h0 = 3,    /**< H0 (Home0) signal filter */
    pei_input_filter_signal_h1 = 4,    /**< H1 (Home1) signal filter */
} pei_input_filter_signal_t;

/**
 * @brief Input filter mode selection
 */
typedef enum pei_input_filter_mode {
    pei_input_filter_mode_bypass = 0,          /**< Bypass mode */
    pei_input_filter_mode_rapid_change = 4,    /**< Rapid change mode */
    pei_input_filter_mode_delay = 5,           /**< Delay filter mode */
    pei_input_filter_mode_stable_low = 6,      /**< Stable low mode */
    pei_input_filter_mode_stable_high = 7,     /**< Stable high mode */
} pei_input_filter_mode_t;

/**
 * @brief Phase counter mode selection
 */
typedef enum pei_input_phcnt_mode {
    pei_input_phcnt_mode_edge_count = 0,      /**< Phase counter changes at AB edge and zero point */
    pei_input_phcnt_mode_ab_state = 1,        /**< Phase counter low 2 bits from AB state, phcnt[1:0] is 0 determined by z_at_ab */
} pei_input_phcnt_mode_t;

/**
 * @brief Z counter mode selection
 */
typedef enum pei_input_zcnt_mode {
    pei_input_zcnt_mode_z_sig_only = 0,              /**< Use Z signal only for Z counter */
    pei_input_zcnt_mode_z_sig_and_phase_total = 1,   /**< Use Z signal and phase_total for Z counter */
} pei_input_zcnt_mode_t;

/**
 * @brief Zero point selection
 */
typedef enum pei_input_z_point_sel {
    pei_input_z_point_sel_inside_zone = 0,  /**< Zero point inside Z==1 and AB==z_at_ab zone */
    pei_input_z_point_sel_at_edge = 1,      /**< Zero point at edge of Z signal */
} pei_input_z_point_sel_t;

/**
 * @brief Z position when Z is 1 and AB is 00/01/10/11
 * @note using for z_point_sel == pei_input_z_point_sel_inside_zone or phcnt_mode == pei_input_phcnt_mode_ab_state
 */
typedef enum pei_input_z_at_ab {
    pei_input_z_at_ab_00 = 0,                 /**< Z position when AB is 00 */
    pei_input_z_at_ab_01 = 1,                 /**< Z position when AB is 01 */
    pei_input_z_at_ab_10 = 2,                 /**< Z position when AB is 10 */
    pei_input_z_at_ab_11 = 3,                 /**< Z position when AB is 11 */
} pei_input_z_at_ab_t;

/**
 * @brief Z signal edge option, only valid when z_point_sel == pei_input_z_point_sel_at_edge
 */
typedef enum pei_input_z_edge_opt {
    pei_input_z_edge_opt_posedge_fwd_negedge_rev = 0,  /**< posedge & ~direction (+1), negedge & direction (-1) */
    pei_input_z_edge_opt_negedge_fwd_posedge_rev = 1,  /**< negedge & ~direction (+1), posedge & direction (-1) */
    pei_input_z_edge_opt_posedge = 2,                  /**< posedge */
    pei_input_z_edge_opt_negedge = 3,                  /**< negedge */
} pei_input_z_edge_opt_t;

/*============================================================================*/
/*                     Input Module Configuration Structures                   */
/*============================================================================*/

/**
 * @brief Input filter configuration structure
 * @note The filter_length is the actual filter length in clock cycles.
 *       The API will automatically calculate the optimal shift and length values.
 *       Maximum supported filter length is 65408 (511 << 7).
 */
typedef struct {
    bool invert;                        /**< Invert filter output */
    bool sync_enable;                   /**< Enable synchronization with TRGM clock */
    pei_input_filter_mode_t mode;       /**< Filter mode */
    uint16_t filter_length;             /**< Actual filter length in clock cycles (max 65408) */
} pei_input_filter_config_t;

/**
 * @brief AB edge configuration for phase counter
 * @note Configures phase counter increment/decrement on A/B signal edges
 *       edge_en: enable bits (bit8-15 of I_CFG1), each bit enables one edge
 *       edge_opt: option bits (bit0-7 of I_CFG1), 0=increment, 1=decrement
 *
 *       Bit mapping (edge_en/edge_opt):
 *       - bit0/8:  A_posedge_B_0 (A positive edge, B=0)
 *       - bit1/9:  A_posedge_B_1 (A positive edge, B=1)
 *       - bit2/10: A_negedge_B_0 (A negative edge, B=0)
 *       - bit3/11: A_negedge_B_1 (A negative edge, B=1)
 *       - bit4/12: B_posedge_A_0 (B positive edge, A=0)
 *       - bit5/13: B_posedge_A_1 (B positive edge, A=1)
 *       - bit6/14: B_negedge_A_0 (B negative edge, A=0)
 *       - bit7/15: B_negedge_A_1 (B negative edge, A=1)
 */
typedef struct {
    uint8_t edge_en;   /**< Edge enable bits (bit8-15 of I_CFG1) */
    uint8_t edge_opt;  /**< Edge option bits (bit0-7 of I_CFG1): 0=inc, 1=dec */
} pei_input_ab_edge_config_t;

/**
 * @brief Z signal configuration for input module
 * @note Configures Z signal detection and zero point settings
 */
typedef struct {
    pei_input_zcnt_mode_t zcnt_mode;      /**< Z counter mode selection */
    pei_input_z_point_sel_t z_point_sel;  /**< Z point selection: inside zone or at Z edge */
    pei_input_z_at_ab_t z_at_ab;          /**< Z position when Z is 1 and AB is 00/01/10/11, valid when z_point_sel == pei_input_z_point_sel_inside_zone or phcnt_mode == pei_input_phcnt_mode_ab_state */
    pei_input_z_edge_opt_t z_edge_opt;    /**< Z edge option, valid when z_point_sel == pei_input_z_point_sel_at_edge */
} pei_input_z_config_t;

/**
 * @brief HOME signal condition selection
 * @note Configures HOME signal trigger condition
 *       The HOME signal triggers when any enabled condition is met:
 *       - posedge_rev: home positive edge (rising) & reverse direction (direction=1)
 *       - posedge_fwd: home positive edge (rising) & forward direction (direction=0)
 *       - negedge_rev: home negative edge (falling) & reverse direction (direction=1)
 *       - negedge_fwd: home negative edge (falling) & forward direction (direction=0)
 */
typedef struct {
    bool posedge_rev;    /**< Enable: home positive edge & reverse direction (bit0) */
    bool posedge_fwd;    /**< Enable: home positive edge & forward direction (bit1) */
    bool negedge_rev;    /**< Enable: home negative edge & reverse direction (bit2) */
    bool negedge_fwd;    /**< Enable: home negative edge & forward direction (bit3) */
} pei_input_home_cond_t;

/**
 * @brief Input H signal configuration structure
 */
typedef struct {
    bool reset_phcnt_enable;           /**< Enable H signal to reset phase counter */
    bool reset_zcnt_enable;            /**< Enable H signal to reset Z counter */
    pei_input_home_cond_t home_cond;   /**< HOME signal condition */
} pei_input_h_config_t;

/**
 * @brief Input module initialization configuration
 * @note Combines all input module configuration for initialization
 */
typedef struct {
    uint32_t phase_total;                          /**< Actual number of phases in one round */
    uint32_t init_zcnt;                            /**< Initial Z counter value */
    uint32_t init_phcnt;                           /**< Initial phase counter value */
    pei_input_phcnt_mode_t phcnt_mode;             /**< Phase counter mode */
    pei_input_ab_edge_config_t *ab_edge_config;    /**< AB edge configuration, required when phcnt_mode is pei_input_phcnt_mode_edge_count, not used when phcnt_mode is pei_input_phcnt_mode_ab_state */
    pei_input_z_config_t *z_config;                /**< Z signal configuration, must not be NULL */
    pei_input_h_config_t *h0_config;               /**< H0 signal configuration, NULL to skip */
    pei_input_h_config_t *h1_config;               /**< H1 signal configuration, NULL to skip */
} pei_input_init_config_t;

/**
 * @brief Input position data structure
 */
typedef struct {
    uint32_t zcnt;      /**< Z counter value */
    uint32_t phcnt;     /**< Phase counter value */
    uint32_t position;  /**< Position value (combined zcnt and phcnt) */
    uint32_t timestamp; /**< Timestamp */
} pei_input_position_data_t;

/*============================================================================*/
/*                        Prediction Module Types                              */
/*============================================================================*/

/**
 * @brief Prediction mode selection
 */
typedef enum pei_prediction_mode {
    pei_prediction_mode_predict_time = 0,      /**< Predict future time based on position delta (ABZ/UD/PD interface) */
    pei_prediction_mode_predict_position = 1,  /**< Predict future position based on time delta (SEI interface) */
} pei_prediction_mode_t;

/**
 * @brief Position matrix source selection
 *
 * The position matrix is an internal block that receives position and timestamp
 * data and routes it to the output generator. This enum selects whether the
 * input decoder's current position or the prediction engine's predicted
 * position is fed into the position matrix.
 */
typedef enum pei_prediction_pos_to_matrix {
    pei_prediction_pos_to_matrix_current = 0,    /**< Route current position to position matrix */
    pei_prediction_pos_to_matrix_predicted = 1,  /**< Route predicted position to position matrix */
} pei_prediction_pos_to_matrix_t;

/**
 * @brief Prediction position source selection
 */
typedef enum pei_prediction_src_sel {
    pei_prediction_src_sel_pei_input = 0,   /**< Position from PEI input */
    pei_prediction_src_sel_pos_matrix = 1,  /**< Position from position matrix */
    pei_prediction_src_sel_sw_input = 2,    /**< Position from software input */
} pei_prediction_src_sel_t;


/*============================================================================*/
/*                Prediction Module Configuration Structures                   */
/*============================================================================*/

/**
 * @brief PEI prediction ultra speed time configuration
 */
typedef struct {
    uint8_t base_shift;        /**< How many phases for each step used to predict in ultra speed area: 0=2, 1=4, 2=8, 3=16 phases (only 2 bits, valid range 0-3) */
    uint16_t ultra_time_u;     /**< Ultra speed time upper threshold */
    uint16_t ultra_time_d;     /**< Ultra speed time lower threshold */
} pei_prediction_pred_ultra_time_config_t;

/**
 * @brief PEI prediction time mode configuration (ABZ/UD/PD interface)
 */
typedef struct {
    uint8_t delta_phase_slow;  /**< Delta phase for prediction (slow speed area), only 3 bits, valid range 0-7 */
    uint8_t delta_phase_fast;  /**< Delta phase for prediction (fast speed area), only 3 bits, valid range 0-7 */
    uint32_t max_latency;      /**< Maximum latency value */
    uint32_t slow_time_u;      /**< Slow time upper threshold */
    uint32_t slow_time_d;      /**< Slow time lower threshold */
    uint32_t fast_time_u;      /**< Fast time upper threshold */
    uint32_t fast_time_d;      /**< Fast time lower threshold */
    pei_prediction_pred_ultra_time_config_t *ultra_time_config;  /**< Ultra speed time config, NULL to use defaults */
} pei_prediction_pred_time_config_t;

/**
 * @brief PEI prediction position mode configuration (SEI interface)
 */
typedef struct {
    uint8_t delta_period;              /**< Delta period for prediction, only 3 bits, valid range 0-7 */
} pei_prediction_pred_position_config_t;

/**
 * @brief PEI prediction configuration structure
 */
typedef struct {
    bool pred_enable;                          /**< Enable prediction block */
    pei_prediction_mode_t pred_mode;           /**< Prediction mode */
    pei_prediction_src_sel_t src_sel;          /**< Position source selection */
    pei_prediction_pred_time_config_t *pred_time_config;           /**< Predict time mode config (ABZ/UD/PD), NULL to use defaults */
    pei_prediction_pred_position_config_t *pred_position_config;   /**< Predict position mode config (SEI), NULL to use default */
} pei_prediction_config_t;

/*============================================================================*/
/*                      Output Module (ABZ Encoder) Types                      */
/*============================================================================*/

/**
 * @brief Output mode selection
 */
typedef enum pei_output_mode {
    pei_output_mode_ab = 0,      /**< AB mode: output AB directly */
    pei_output_mode_pd = 1,      /**< PD mode: output pulse at A, direction at B */
    pei_output_mode_ud = 2,      /**< UD mode: output pulse at A when direction is 0 (UP), output pulse at B when direction is 1 (DOWN) */
} pei_output_mode_t;

/**
 * @brief Output position source selection
 */
typedef enum pei_output_src_sel {
    pei_output_src_sel_pred = 0,        /**< Position from prediction engine */
    pei_output_src_sel_sw_input = 1,    /**< Position from software input */
    pei_output_src_sel_pos_matrix = 2,  /**< Position from position matrix */
    pei_output_src_sel_pei_input = 3,   /**< Position from PEI input */
} pei_output_src_sel_t;

/**
 * @brief Zero signal start position
 */
typedef enum pei_output_z_start {
    pei_output_z_start_a_edge_b_low = 0,     /**< Z at A edge when B is low */
    pei_output_z_start_b_edge_a_high = 1,    /**< Z at B edge when A is high */
    pei_output_z_start_a_edge_b_high = 2,    /**< Z at A edge when B is high */
    pei_output_z_start_b_edge_a_low = 3,     /**< Z at B edge when A is low */
} pei_output_z_start_t;

/**
 * @brief Zero signal length, only for z mode: pei_output_z_mode_phase_length
 */
typedef enum pei_output_z_length {
    pei_output_z_length_one_phase = 0,      /**< One phase after zero_start */
    pei_output_z_length_two_phase = 1,      /**< Two phases after zero_start */
    pei_output_z_length_three_phase = 2,    /**< Three phases after zero_start */
    pei_output_z_length_four_phase = 3,     /**< Four phases after zero_start */
} pei_output_z_length_t;

/**
 * @brief Zero signal mode
 */
typedef enum pei_output_z_mode {
    pei_output_z_mode_phase_length = 0,     /**< Assert at zero_start, in length of z_length(in phase) */
    pei_output_z_mode_clock_cycle = 1,      /**< Assert at zero_start, in length of z_cycle(in system clock) */
    pei_output_z_mode_cross_zero_2 = 2,     /**< Assert for 2 phases cross zero_start (phase -1, 0) */
    pei_output_z_mode_cross_zero_4 = 3,     /**< Assert for 4 phases cross zero_start (phase -2, -1, 0, 1) */
} pei_output_z_mode_t;

/*============================================================================*/
/*               Output Module Configuration Structures                        */
/*============================================================================*/

/**
 * @brief Output signal polarity configuration structure
 */
typedef struct {
    bool a_pol;     /**< A signal polarity */
    bool b_pol;     /**< B signal polarity */
    bool z_pol;     /**< Z signal polarity */
    bool h0_pol;    /**< H0 signal polarity */
    bool h1_pol;    /**< H1 signal polarity */
} pei_output_polarity_config_t;

/**
 * @brief Z output signal configuration structure
 */
typedef struct {
    pei_output_z_mode_t z_mode;     /**< Zero signal mode */
    pei_output_z_start_t z_start;   /**< Zero signal start position */
    pei_output_z_length_t z_length; /**< Zero signal length (only for z_mode: phase_length) */
    uint32_t z_cycle;               /**< Zero signal length in system clock (only for z_mode: clock_cycle) */
} pei_output_z_config_t;

/**
 * @brief H output signal configuration structure
 */
typedef struct {
    uint32_t start_phcnt;   /**< Start phase counter position */
    uint32_t start_zcnt;    /**< Start Z counter position */
    uint8_t length;         /**< H length in phase */
} pei_output_h_config_t;

/**
 * @brief PEI output configuration structure
 */
typedef struct {
    bool output_enable;                         /**< Enable output logic */
    bool sync_first_pos_enable;                 /**< Enable sync output position to first input position */
    pei_output_mode_t output_mode;              /**< Output mode */
    pei_output_src_sel_t src_sel;               /**< Position source selection */
    uint16_t phase_cycle_min;                   /**< Minimum phase length in clock cycle */
    uint32_t phase_total;                       /**< Actual number of phases in one round */
    uint32_t init_position;                     /**< Initial output position value */
    uint32_t init_zcnt;                         /**< Initial output Z counter value */
    uint32_t pos_chg_min;                       /**< Minimum position change value (if position change less than this, do not update output) */
    pei_output_polarity_config_t *pol_config;   /**< Polarity configuration, NULL for default (no inversion) */
    pei_output_z_config_t *z_config;            /**< Z signal configuration, NULL to skip */
    pei_output_h_config_t *h0_config;           /**< H0 signal configuration, NULL to skip */
    pei_output_h_config_t *h1_config;           /**< H1 signal configuration, NULL to skip */
} pei_output_config_t;

/**
 * @brief Output position data structure
 */
typedef struct {
    uint32_t zcnt;      /**< Z counter value */
    uint32_t phcnt;     /**< Phase counter value */
    uint32_t position;  /**< Position value */
    uint32_t timestamp; /**< Timestamp */
} pei_output_position_data_t;

/*============================================================================*/
/*                          Common Module Types                                */
/*============================================================================*/

/**
 * @brief Position selection for input/output module
 */
typedef enum pei_select_io {
    pei_select_io_input = 0,    /**< Select input module position */
    pei_select_io_output = 1,   /**< Select output module position */
} pei_select_io_t;

/**
 * @brief Direction selection
 */
typedef enum pei_direction {
    pei_direction_forward = 0,  /**< Forward direction */
    pei_direction_reverse = 1,  /**< Reverse direction */
} pei_direction_t;

/**
 * @brief Trigger output length selection
 * @note Actual length = 2^n cycles (n is the register value)
 */
typedef enum pei_match_trgo_len {
    pei_match_trgo_len_1_cycle = 0,     /**< 1 cycle */
    pei_match_trgo_len_2_cycle = 1,     /**< 2 cycles */
    pei_match_trgo_len_4_cycle = 2,     /**< 4 cycles */
    pei_match_trgo_len_8_cycle = 3,     /**< 8 cycles */
    pei_match_trgo_len_16_cycle = 4,    /**< 16 cycles */
    pei_match_trgo_len_32_cycle = 5,    /**< 32 cycles */
    pei_match_trgo_len_64_cycle = 6,    /**< 64 cycles */
    pei_match_trgo_len_128_cycle = 7,   /**< 128 cycles */
} pei_match_trgo_len_t;

/**
 * @brief PEI match configuration structure
 */
typedef struct {
    pei_select_io_t select_io;      /**< Select input or output position for match */
    bool zcnt_match_enable;         /**< Enable Z counter match */
    uint32_t zcnt_match;            /**< Z counter match value */
    bool phcnt_match_enable;        /**< Enable phase counter match */
    uint32_t phcnt_match;           /**< Phase counter match value */
    bool dir_match_enable;          /**< Enable direction match */
    pei_direction_t dir_match_value;    /**< Direction match value */
    bool trgo_enable;               /**< Enable trigger output signal */
    pei_match_trgo_len_t trgo_len;  /**< Trigger output length */
} pei_match_config_t;

/**
 * @brief PEI snap data structure
 * @note Snap data is captured when an external trigger signal arrives on the
 *       TRGM input pin. Each snap slot must be enabled via pei_config_snap_trig_input()
 *       before it can respond to the trigger. The captured data can be retrieved
 *       via pei_get_snap_data().
 */
typedef struct {
    uint32_t zcnt;      /**< Z counter value at snap */
    uint32_t phcnt;     /**< Phase counter value at snap */
    uint32_t last_time; /**< Previous timestamp */
    uint32_t cur_time;  /**< Current timestamp */
} pei_snap_data_t;

/**
 * @brief PEI read data structure
 * @note Read data can be latched into read registers in two ways:
 *       - Event-triggered: configure via pei_enable_read_trigger() to latch on
 *         specific PEI events (e.g. match events).
 *       - Software latch: call pei_input_latch_read() or pei_output_latch_read()
 *         to manually latch the current position data.
 *       The latched data can be retrieved via pei_get_read_data().
 */
typedef struct {
    uint32_t zcnt;      /**< Z counter value from read register */
    uint32_t phcnt;     /**< Phase counter value from read register */
    uint32_t last_time; /**< Previous timestamp from read register */
    uint32_t cur_time;  /**< Current timestamp from read register */
} pei_read_data_t;

/*============================================================================*/
/*                          Event Masks                                        */
/*============================================================================*/

/**
 * @brief PEI event/status masks (for IRQ_EN, READ_EN, DMA_EN)
 */
#define PEI_EVENT_I_DIR_CHG_MASK      (0x1U)    /**< Input direction change */
#define PEI_EVENT_I_Z_MASK            (0x2U)    /**< Input Z signal */
#define PEI_EVENT_I_HOME0_MASK        (0x4U)    /**< Input HOME0 signal */
#define PEI_EVENT_I_HOME1_MASK        (0x8U)    /**< Input HOME1 signal */
#define PEI_EVENT_I_WDOG_MASK         (0x10U)   /**< Input watchdog */
#define PEI_EVENT_O_DIR_CHG_MASK      (0x20U)   /**< Output direction change */
#define PEI_EVENT_O_Z_MASK            (0x40U)   /**< Output Z signal */
#define PEI_EVENT_MATCH0_MASK         (0x80U)   /**< Match 0 */
#define PEI_EVENT_MATCH1_MASK         (0x100U)  /**< Match 1 */
#define PEI_EVENT_MATCH2_MASK         (0x200U)  /**< Match 2 */
#define PEI_EVENT_MATCH3_MASK         (0x400U)  /**< Match 3 */
#define PEI_EVENT_MATCH4_MASK         (0x800U)  /**< Match 4 */
#define PEI_EVENT_MATCH5_MASK         (0x1000U) /**< Match 5 */
#define PEI_EVENT_MATCH6_MASK         (0x2000U) /**< Match 6 */
#define PEI_EVENT_MATCH7_MASK         (0x4000U) /**< Match 7 */
#define PEI_EVENT_O_STOP_MASK         (0x8000U)  /**< Output stop */
#define PEI_EVENT_O_POS_READY_MASK    (0x10000U) /**< Output position ready */

#ifdef __cplusplus
extern "C" {
#endif

/*============================================================================*/
/*                     Input Module (ABZ Decoder) APIs                         */
/*============================================================================*/

/**
 * @brief Reset input counters
 * @param[in] pei PEI base address
 */
static inline void pei_input_reset_counter(PEI_Type *pei)
{
    pei->I_CFG0 |= PEI_I_CFG0_RST_CNT_MASK;
}

/**
 * @brief Release input counter reset
 * @param[in] pei PEI base address
 */
static inline void pei_input_release_counter(PEI_Type *pei)
{
    pei->I_CFG0 &= ~PEI_I_CFG0_RST_CNT_MASK;
}

/**
 * @brief Latch input data to read registers
 * @param[in] pei PEI base address
 */
static inline void pei_input_latch_read(PEI_Type *pei)
{
    pei->I_CFG0 |= PEI_I_CFG0_LATCH_READ_MASK;
}

/**
 * @brief Enable pause for phase counter
 * @param[in] pei PEI base address
 * @param[in] enable Enable or disable
 */
static inline void pei_input_enable_pause_phcnt(PEI_Type *pei, bool enable)
{
    if (enable) {
        pei->I_CFG0 |= PEI_I_CFG0_PAUSE_PHCNT_EN_MASK;
    } else {
        pei->I_CFG0 &= ~PEI_I_CFG0_PAUSE_PHCNT_EN_MASK;
    }
}

/**
 * @brief Enable pause for Z counter
 * @param[in] pei PEI base address
 * @param[in] enable Enable or disable
 */
static inline void pei_input_enable_pause_zcnt(PEI_Type *pei, bool enable)
{
    if (enable) {
        pei->I_CFG0 |= PEI_I_CFG0_PAUSE_ZCNT_EN_MASK;
    } else {
        pei->I_CFG0 &= ~PEI_I_CFG0_PAUSE_ZCNT_EN_MASK;
    }
}

/**
 * @brief Enable pause output valid
 * @param[in] pei PEI base address
 * @param[in] enable Enable or disable
 */
static inline void pei_input_enable_pause_output_valid(PEI_Type *pei, bool enable)
{
    if (enable) {
        pei->I_CFG0 |= PEI_I_CFG0_PAUSE_OUT_VALID_EN_MASK;
    } else {
        pei->I_CFG0 &= ~PEI_I_CFG0_PAUSE_OUT_VALID_EN_MASK;
    }
}

/**
 * @brief Configure input phase total and parameter
 * @param[in] pei PEI base address
 * @param[in] total Actual number of phases in one round
 */
static inline void pei_input_config_phase_total(PEI_Type *pei, uint32_t total)
{
    pei->I_PHASE_TOTAL = PEI_I_PHASE_TOTAL_PHASE_TOTAL_SET(total - 1);
    pei->I_PHASE_PARAM = PEI_I_PHASE_PARAM_PHASE_PARAM_SET((0x80000000UL / total) << 1);
}

/**
 * @brief Configure phase counter mode
 * @param[in] pei PEI base address
 * @param[in] mode Phase counter mode selection
 */
static inline void pei_input_config_phcnt_mode(PEI_Type *pei, pei_input_phcnt_mode_t mode)
{
    pei->I_CFG1 = (pei->I_CFG1 & ~PEI_I_CFG1_PHCNT_MODE_MASK) | PEI_I_CFG1_PHCNT_MODE_SET(mode);
}

/**
 * @brief Configure Z counter mode
 * @param[in] pei PEI base address
 * @param[in] mode Z counter mode selection
 */
static inline void pei_input_config_zcnt_mode(PEI_Type *pei, pei_input_zcnt_mode_t mode)
{
    pei->I_CFG1 = (pei->I_CFG1 & ~PEI_I_CFG1_ZCNT_MODE_MASK) | PEI_I_CFG1_ZCNT_MODE_SET(mode);
}

/**
 * @brief Configure Z point selection
 * @param[in] pei PEI base address
 * @param[in] sel Z point selection
 */
static inline void pei_input_config_z_point_sel(PEI_Type *pei, pei_input_z_point_sel_t sel)
{
    pei->I_CFG1 = (pei->I_CFG1 & ~PEI_I_CFG1_Z_POINT_SEL_MASK) | PEI_I_CFG1_Z_POINT_SEL_SET(sel);
}

/**
 * @brief Configure Z position when Z is 1 and AB is 00/01/10/11
 * @param[in] pei PEI base address
 * @param[in] z_at_ab AB value selection
 */
static inline void pei_input_config_z_at_ab(PEI_Type *pei, pei_input_z_at_ab_t z_at_ab)
{
    pei->I_CFG1 = (pei->I_CFG1 & ~PEI_I_CFG1_Z_AT_AB_MASK) | PEI_I_CFG1_Z_AT_AB_SET(z_at_ab);
}

/**
 * @brief Configure Z signal edge option
 * @param[in] pei PEI base address
 * @param[in] opt Z signal edge option
 */
static inline void pei_input_config_z_edge_option(PEI_Type *pei, pei_input_z_edge_opt_t opt)
{
    pei->I_CFG1 = (pei->I_CFG1 & ~PEI_I_CFG1_Z_EDGE_OPT_MASK) | PEI_I_CFG1_Z_EDGE_OPT_SET(opt);
}

/**
 * @brief Configure Z signal for input module
 * @param[in] pei PEI base address
 * @param[in] config Z signal configuration
 */
static inline void pei_input_config_z(PEI_Type *pei, const pei_input_z_config_t *config)
{
    uint32_t cfg1 = pei->I_CFG1;

    cfg1 &= ~(PEI_I_CFG1_ZCNT_MODE_MASK | PEI_I_CFG1_Z_EDGE_OPT_MASK |
              PEI_I_CFG1_Z_POINT_SEL_MASK | PEI_I_CFG1_Z_AT_AB_MASK);
    cfg1 |= PEI_I_CFG1_ZCNT_MODE_SET(config->zcnt_mode) |
            PEI_I_CFG1_Z_EDGE_OPT_SET(config->z_edge_opt) |
            PEI_I_CFG1_Z_POINT_SEL_SET(config->z_point_sel) |
            PEI_I_CFG1_Z_AT_AB_SET(config->z_at_ab);

    pei->I_CFG1 = cfg1;
}

/**
 * @brief Configure AB edge for phase counter
 * @param[in] pei PEI base address
 * @param[in] config AB edge configuration
 */
static inline void pei_input_config_ab_edge(PEI_Type *pei, const pei_input_ab_edge_config_t *config)
{
    pei->I_CFG1 = (pei->I_CFG1 & ~0xFFFFU) | ((uint32_t)config->edge_en << 8) | config->edge_opt;
}

/**
 * @brief Enable HOME0 signal to reset phase counter
 * @param[in] pei PEI base address
 * @param[in] enable Enable or disable
 */
static inline void pei_input_enable_h0_reset_phcnt(PEI_Type *pei, bool enable)
{
    if (enable) {
        pei->I_CFG0 |= PEI_I_CFG0_H0_RST_PHCNT_EN_MASK;
    } else {
        pei->I_CFG0 &= ~PEI_I_CFG0_H0_RST_PHCNT_EN_MASK;
    }
}

/**
 * @brief Enable HOME0 signal to reset Z counter
 * @param[in] pei PEI base address
 * @param[in] enable Enable or disable
 */
static inline void pei_input_enable_h0_reset_zcnt(PEI_Type *pei, bool enable)
{
    if (enable) {
        pei->I_CFG0 |= PEI_I_CFG0_H0_RST_ZCNT_EN_MASK;
    } else {
        pei->I_CFG0 &= ~PEI_I_CFG0_H0_RST_ZCNT_EN_MASK;
    }
}

/**
 * @brief Configure HOME0 signal condition selection
 * @param[in] pei PEI base address
 * @param[in] cond HOME condition configuration
 */
static inline void pei_input_config_h0_condition(PEI_Type *pei, const pei_input_home_cond_t *cond)
{
    uint8_t cond_sel = 0;
    if (cond->posedge_rev) {
        cond_sel |= 0x1U;
    }
    if (cond->posedge_fwd) {
        cond_sel |= 0x2U;
    }
    if (cond->negedge_rev) {
        cond_sel |= 0x4U;
    }
    if (cond->negedge_fwd) {
        cond_sel |= 0x8U;
    }

    pei->I_CFG1 = (pei->I_CFG1 & ~PEI_I_CFG1_H0_COND_SEL_MASK) |
                  PEI_I_CFG1_H0_COND_SEL_SET(cond_sel);
}

/**
 * @brief Enable HOME1 signal to reset phase counter
 * @param[in] pei PEI base address
 * @param[in] enable Enable or disable
 */
static inline void pei_input_enable_h1_reset_phcnt(PEI_Type *pei, bool enable)
{
    if (enable) {
        pei->I_CFG0 |= PEI_I_CFG0_H1_RST_PHCNT_EN_MASK;
    } else {
        pei->I_CFG0 &= ~PEI_I_CFG0_H1_RST_PHCNT_EN_MASK;
    }
}

/**
 * @brief Enable HOME1 signal to reset Z counter
 * @param[in] pei PEI base address
 * @param[in] enable Enable or disable
 */
static inline void pei_input_enable_h1_reset_zcnt(PEI_Type *pei, bool enable)
{
    if (enable) {
        pei->I_CFG0 |= PEI_I_CFG0_H1_RST_ZCNT_EN_MASK;
    } else {
        pei->I_CFG0 &= ~PEI_I_CFG0_H1_RST_ZCNT_EN_MASK;
    }
}

/**
 * @brief Configure HOME1 signal condition selection
 * @param[in] pei PEI base address
 * @param[in] cond HOME condition configuration
 */
static inline void pei_input_config_h1_condition(PEI_Type *pei, const pei_input_home_cond_t *cond)
{
    uint8_t cond_sel = 0;
    if (cond->posedge_rev) {
        cond_sel |= 0x1U;
    }
    if (cond->posedge_fwd) {
        cond_sel |= 0x2U;
    }
    if (cond->negedge_rev) {
        cond_sel |= 0x4U;
    }
    if (cond->negedge_fwd) {
        cond_sel |= 0x8U;
    }

    pei->I_CFG1 = (pei->I_CFG1 & ~PEI_I_CFG1_H1_COND_SEL_MASK) |
                  PEI_I_CFG1_H1_COND_SEL_SET(cond_sel);
}

/**
 * @brief Enable watchdog
 * @param[in] pei PEI base address
 * @param[in] enable Enable or disable
 * @param[in] clear_phase_cnt Number of phase changes required to clear watchdog (0-7, values >7 will be clamped to 7)
 * @param[in] timeout Watchdog timeout value
 */
static inline void pei_input_enable_watchdog(PEI_Type *pei, bool enable, uint8_t clear_phase_cnt, uint32_t timeout)
{
    if (clear_phase_cnt > 7U) {
        clear_phase_cnt = 7U;
    }

    if (enable) {
        pei->I_WDGCFG = PEI_I_WDGCFG_WDGEN_SET(true) |
                        PEI_I_WDGCFG_WDOG_CFG_SET(clear_phase_cnt) |
                        PEI_I_WDGCFG_WDGTO_SET(timeout);
    } else {
        pei->I_WDGCFG = PEI_I_WDGCFG_WDGEN_SET(false);
    }
}

/**
 * @brief Set input position adjustment value
 * @param[in] pei PEI base address
 * @param[in] adjust Position adjustment value (signed)
 */
static inline void pei_input_set_pos_adjust(PEI_Type *pei, int32_t adjust)
{
    pei->I_POS_ADJUST = PEI_I_POS_ADJUST_POS_ADJUST_SET((uint32_t)adjust);
}

/**
 * @brief Set input position output timeout
 * @param[in] pei PEI base address
 * @param[in] timeout Timeout value for position output
 */
static inline void pei_input_set_pos_out_timeout(PEI_Type *pei, uint32_t timeout)
{
    pei->I_POS_OUT_TMOUT = PEI_I_POS_OUT_TMOUT_I_POS_OUT_TMOUT_SET(timeout);
}

/**
 * @brief Get input current Z counter
 * @param[in] pei PEI base address
 * @return Input Z counter value
 */
static inline uint32_t pei_input_get_zcnt(PEI_Type *pei)
{
    return PEI_I_ZCNT_CUR_ZCNT_GET(pei->I_ZCNT_CUR);
}

/**
 * @brief Set input Z counter value
 * @param[in] pei PEI base address
 * @param[in] zcnt Z counter value to set (24-bit, upper bits are preserved)
 */
static inline void pei_input_set_zcnt(PEI_Type *pei, uint32_t zcnt)
{
    pei->I_ZCNT_CUR = (pei->I_ZCNT_CUR & ~PEI_I_ZCNT_CUR_ZCNT_MASK) | PEI_I_ZCNT_CUR_ZCNT_SET(zcnt);
}

/**
 * @brief Get input current phase counter
 * @param[in] pei PEI base address
 * @return Input phase counter value
 */
static inline uint32_t pei_input_get_phcnt(PEI_Type *pei)
{
    return pei->I_PHCNT_CUR;
}

/**
 * @brief Get input current position
 * @param[in] pei PEI base address
 * @return Input position value
 */
static inline uint32_t pei_input_get_position(PEI_Type *pei)
{
    return pei->I_POS_CUR;
}

/**
 * @brief Set input current phcnt and compute/set position
 * @param[in] pei PEI base address
 * @param[in] phcnt Phase counter value to set
 */
static inline void pei_input_set_phcnt_position(PEI_Type *pei, uint32_t phcnt)
{
    uint32_t phase_param = PEI_I_PHASE_PARAM_PHASE_PARAM_GET(pei->I_PHASE_PARAM);
    pei->I_PHCNT_CUR = PEI_I_PHCNT_CUR_PHCNT_SET(phcnt);
    pei->I_POS_CUR = phcnt * phase_param;
}

/**
 * @brief Get input current timestamp
 * @param[in] pei PEI base address
 * @return Input timestamp value
 */
static inline uint32_t pei_input_get_timestamp(PEI_Type *pei)
{
    return pei->I_TIME_CUR;
}

/**
 * @brief Get input position data (all values at once)
 * @param[in] pei PEI base address
 * @param[out] pos Input position data output
 */
static inline void pei_input_get_position_data(PEI_Type *pei, pei_input_position_data_t *pos)
{
    if (pos != NULL) {
        pos->zcnt = PEI_I_ZCNT_CUR_ZCNT_GET(pei->I_ZCNT_CUR);
        pos->phcnt = pei->I_PHCNT_CUR;
        pos->position = pei->I_POS_CUR;
        pos->timestamp = pei->I_TIME_CUR;
    }
}

/**
 * @brief Get input direction
 * @param[in] pei PEI base address
 * @return Direction, use pei_direction_t
 */
static inline pei_direction_t pei_input_get_direction(PEI_Type *pei)
{
    return (pei_direction_t)PEI_I_ZCNT_CUR_DIRECTION_GET(pei->I_ZCNT_CUR);
}

/**
 * @brief Get input signal status (Z, A, B, H0, H1)
 * @param[in] pei PEI base address
 * @return Signal status: bit24=Z, bit25=B, bit26=A, bit27=H0, bit28=H1
 */
static inline uint32_t pei_input_get_signal_status(PEI_Type *pei)
{
    return pei->I_ZCNT_CUR & (PEI_I_ZCNT_CUR_SIG_Z_MASK |
                               PEI_I_ZCNT_CUR_SIG_B_MASK |
                               PEI_I_ZCNT_CUR_SIG_A_MASK |
                               PEI_I_ZCNT_CUR_SIG_H0_MASK |
                               PEI_I_ZCNT_CUR_SIG_H1_MASK);
}

/*============================================================================*/
/*                        Prediction Module APIs                               */
/*============================================================================*/

/**
 * @brief Enable prediction
 * @param[in] pei PEI base address
 * @param[in] enable Enable or disable
 */
static inline void pei_prediction_enable(PEI_Type *pei, bool enable)
{
    if (enable) {
        pei->PRED_CFG |= PEI_PRED_CFG_PRED_EN_MASK;
    } else {
        pei->PRED_CFG &= ~PEI_PRED_CFG_PRED_EN_MASK;
    }
}

/**
 * @brief Configure prediction source selection
 * @param[in] pei PEI base address
 * @param[in] src Prediction source selection
 */
static inline void pei_prediction_config_src_sel(PEI_Type *pei, pei_prediction_src_sel_t src)
{
    pei->PRED_CFG = (pei->PRED_CFG & ~PEI_PRED_CFG_PRED_SRC_SEL_MASK) | PEI_PRED_CFG_PRED_SRC_SEL_SET(src);
}

/**
 * @brief Write prediction software data
 * @note Only valid when pred_mode is pei_prediction_mode_predict_position and src_sel is pei_prediction_src_sel_sw_input
 * @param[in] pei PEI base address
 * @param[in] data Software data value (position)
 */
static inline void pei_prediction_write_sw_data(PEI_Type *pei, uint32_t data)
{
    pei->PRED_SW_DATA = PEI_PRED_SW_DATA_PRED_SW_DATA_SET(data);
}

/**
 * @brief Configure position output source
 * @param[in] pei PEI base address
 * @param[in] src Position output source selection
 */
static inline void pei_prediction_config_pos_to_matrix(PEI_Type *pei, pei_prediction_pos_to_matrix_t src)
{
    pei->PRED_CFG = (pei->PRED_CFG & ~PEI_PRED_CFG_POS_TO_MATRIX_MASK) | PEI_PRED_CFG_POS_TO_MATRIX_SET(src);
}

/**
 * @brief Load preset prediction parameters
 * @param[in] pei PEI base address
 */
static inline void pei_prediction_load_preset_param(PEI_Type *pei)
{
    pei->PARAM_PRESET = PEI_PARAM_PRESET_PARAM_PRESET_SET(1);
}

/*============================================================================*/
/*                       Output Module (ABZ Encoder) APIs                      */
/*============================================================================*/

/**
 * @brief Reset output counter
 * @param[in] pei PEI base address
 */
static inline void pei_output_reset_counter(PEI_Type *pei)
{
    pei->O_CFG_0 |= PEI_O_CFG_0_O_RESET_CNT_MASK;
}

/**
 * @brief Release output counter reset
 * @param[in] pei PEI base address
 */
static inline void pei_output_release_counter(PEI_Type *pei)
{
    pei->O_CFG_0 &= ~PEI_O_CFG_0_O_RESET_CNT_MASK;
}

/**
 * @brief Latch output data to read registers
 * @param[in] pei PEI base address
 */
static inline void pei_output_latch_read(PEI_Type *pei)
{
    pei->O_CFG_0 |= PEI_O_CFG_0_O_LATCH_READ_MASK;
}

/**
 * @brief Enable output
 * @param[in] pei PEI base address
 * @param[in] enable Enable or disable
 */
static inline void pei_output_enable(PEI_Type *pei, bool enable)
{
    if (enable) {
        pei->O_CFG_0 |= PEI_O_CFG_0_O_ENABLE_MASK;
    } else {
        pei->O_CFG_0 &= ~PEI_O_CFG_0_O_ENABLE_MASK;
    }
}

/**
 * @brief Enable sync output position to first input position
 * @param[in] pei PEI base address
 * @param[in] enable Enable or disable
 */
static inline void pei_output_enable_sync_first_pos(PEI_Type *pei, bool enable)
{
    if (enable) {
        pei->O_CFG_0 |= PEI_O_CFG_0_O_SYNC_IN_POS_EN_MASK;
    } else {
        pei->O_CFG_0 &= ~PEI_O_CFG_0_O_SYNC_IN_POS_EN_MASK;
    }
}

/**
 * @brief Configure output source selection
 * @param[in] pei PEI base address
 * @param[in] src Output source selection
 */
static inline void pei_output_config_src_sel(PEI_Type *pei, pei_output_src_sel_t src)
{
    pei->O_CFG_0 = (pei->O_CFG_0 & ~PEI_O_CFG_0_O_SRC_SEL_MASK) | PEI_O_CFG_0_O_SRC_SEL_SET(src);
}

/**
 * @brief Enable direction hold for output
 * @param[in] pei PEI base address
 * @param[in] enable Enable or disable (hold output position when input position not change. In case prediction is faster than input.)
 */
static inline void pei_output_enable_dir_hold(PEI_Type *pei, bool enable)
{
    if (enable) {
        pei->O_CFG_0 |= PEI_O_CFG_0_DIR_HOLD_EN_MASK;
    } else {
        pei->O_CFG_0 &= ~PEI_O_CFG_0_DIR_HOLD_EN_MASK;
    }
}

/**
 * @brief Set expected time and position (for software input)
 * @param[in] pei PEI base address
 * @param[in] time Expected time value
 * @param[in] position Expected position value
 * @note This function sets EXPECT_TIME first, then EXPECT_POSITION with strict ordering.
 */
static inline void pei_output_set_expected_time_and_position(PEI_Type *pei, uint32_t time, uint32_t position)
{
    pei->O_EXPECT_TIME = PEI_O_EXPECT_TIME_EXPECT_TIME_SET(time);
    pei->O_EXPECT_POSITION = PEI_O_EXPECT_POSITION_EXPECT_POSITION_SET(position);
}

/**
 * @brief Enable pause signal to stop position output
 * @param[in] pei PEI base address
 * @param[in] enable Enable or disable
 */
static inline void pei_output_enable_pause(PEI_Type *pei, bool enable)
{
    if (enable) {
        pei->O_CFG_0 |= PEI_O_CFG_0_PAUSE_O_EN_MASK;
    } else {
        pei->O_CFG_0 &= ~PEI_O_CFG_0_PAUSE_O_EN_MASK;
    }
}

/**
 * @brief Configure output delta timestamp
 * @param[in] pei PEI base address
 * @param[in] delta_ts Delta timestamp value
 * @param[in] enable Enable or disable delta timestamp
 */
static inline void pei_output_config_delta_ts(PEI_Type *pei, uint32_t delta_ts, bool enable)
{
    pei->O_DELTA_TS = PEI_O_DELTA_TS_O_DELTA_TS_SET(delta_ts);
    if (enable) {
        pei->O_CFG_0 |= PEI_O_CFG_0_O_USE_DELTA_TS_MASK;
    } else {
        pei->O_CFG_0 &= ~PEI_O_CFG_0_O_USE_DELTA_TS_MASK;
    }
}

/**
 * @brief Configure output signal polarity
 * @param[in] pei PEI base address
 * @param[in] a_pol A signal polarity
 * @param[in] b_pol B signal polarity
 * @param[in] z_pol Z signal polarity
 * @param[in] h0_pol H0 signal polarity
 * @param[in] h1_pol H1 signal polarity
 */
static inline void pei_output_config_polarity(PEI_Type *pei, bool a_pol, bool b_pol, bool z_pol, bool h0_pol, bool h1_pol)
{
    uint32_t cfg = pei->O_CFG_1;

    cfg &= ~(PEI_O_CFG_1_A_POL_MASK | PEI_O_CFG_1_B_POL_MASK | PEI_O_CFG_1_Z_POL_MASK
           | PEI_O_CFG_1_H0_POL_MASK | PEI_O_CFG_1_H1_POL_MASK);
    cfg |= PEI_O_CFG_1_A_POL_SET(a_pol ? 1 : 0)
         | PEI_O_CFG_1_B_POL_SET(b_pol ? 1 : 0)
         | PEI_O_CFG_1_Z_POL_SET(z_pol ? 1 : 0)
         | PEI_O_CFG_1_H0_POL_SET(h0_pol ? 1 : 0)
         | PEI_O_CFG_1_H1_POL_SET(h1_pol ? 1 : 0);
    pei->O_CFG_1 = cfg;
}

/**
 * @brief Configure output enable
 * @param[in] pei PEI base address
 * @param[in] a_en A signal output enable
 * @param[in] b_en B signal output enable
 * @param[in] z_en Z signal output enable
 * @param[in] h0_en H0 signal output enable
 * @param[in] h1_en H1 signal output enable
 */
static inline void pei_output_config_enable(PEI_Type *pei, bool a_en, bool b_en, bool z_en, bool h0_en, bool h1_en)
{
    uint32_t cfg = pei->O_CFG_1;

    cfg &= ~(PEI_O_CFG_1_PAD_PEO_OE_A_MASK | PEI_O_CFG_1_PAD_PEO_OE_B_MASK | PEI_O_CFG_1_PAD_PEO_OE_Z_MASK
           | PEI_O_CFG_1_PAD_PEO_OE_H0_MASK | PEI_O_CFG_1_PAD_PEO_OE_H1_MASK);
    cfg |= PEI_O_CFG_1_PAD_PEO_OE_A_SET(a_en ? 1 : 0)
         | PEI_O_CFG_1_PAD_PEO_OE_B_SET(b_en ? 1 : 0)
         | PEI_O_CFG_1_PAD_PEO_OE_Z_SET(z_en ? 1 : 0)
         | PEI_O_CFG_1_PAD_PEO_OE_H0_SET(h0_en ? 1 : 0)
         | PEI_O_CFG_1_PAD_PEO_OE_H1_SET(h1_en ? 1 : 0);
    pei->O_CFG_1 = cfg;
}

/**
 * @brief Configure Z output signal
 * @param[in] pei PEI base address
 * @param[in] z_mode Zero signal mode
 * @param[in] z_start Zero signal start position
 * @param[in] z_length Zero signal length (only for z_mode: phase_length)
 * @param[in] z_cycle Zero signal length in system clock (only for z_mode: clock_cycle)
 */
static inline void pei_output_config_z(PEI_Type *pei, pei_output_z_mode_t z_mode, pei_output_z_start_t z_start,
                                       pei_output_z_length_t z_length, uint32_t z_cycle)
{
    uint32_t cfg = pei->O_CFG_0;

    cfg &= ~(PEI_O_CFG_0_ZERO_START_MASK | PEI_O_CFG_0_ZERO_LENGTH_MASK |
             PEI_O_CFG_0_ZERO_MODE_MASK);
    cfg |= PEI_O_CFG_0_ZERO_MODE_SET(z_mode);
    cfg |= PEI_O_CFG_0_ZERO_START_SET(z_start);
    cfg |= PEI_O_CFG_0_ZERO_LENGTH_SET(z_length);

    pei->O_CFG_0 = cfg;
    pei->O_ZCYCLE = PEI_O_ZCYCLE_O_ZCYCLE_SET(z_cycle);
}

/**
 * @brief Configure H0 output
 * @param[in] pei PEI base address
 * @param[in] start_phcnt Start phase counter position
 * @param[in] start_zcnt Start Z counter position
 * @param[in] length H0 length in phase
 */
static inline void pei_output_config_h0(PEI_Type *pei, uint32_t start_phcnt, uint32_t start_zcnt, uint8_t length)
{
    pei->O_H0CFG0 = PEI_O_H0CFG0_H0_START_PHCNT_SET(start_phcnt);
    pei->O_H0CFG1 = PEI_O_H0CFG1_H0_START_ZCNT_SET(start_zcnt) |
                    PEI_O_H0CFG1_H0_LENGTH_SET(length);
}

/**
 * @brief Configure H1 output
 * @param[in] pei PEI base address
 * @param[in] start_phcnt Start phase counter position
 * @param[in] start_zcnt Start Z counter position
 * @param[in] length H1 length in phase
 */
static inline void pei_output_config_h1(PEI_Type *pei, uint32_t start_phcnt, uint32_t start_zcnt, uint8_t length)
{
    pei->O_H1CFG0 = PEI_O_H1CFG0_H1_START_PHCNT_SET(start_phcnt);
    pei->O_H1CFG1 = PEI_O_H1CFG1_H1_START_ZCNT_SET(start_zcnt) |
                    PEI_O_H1CFG1_H1_LENGTH_SET(length);
}

/**
 * @brief Configure output phase total and parameter
 * @param[in] pei PEI base address
 * @param[in] total Actual number of phases in one round
 */
static inline void pei_output_config_phase_total(PEI_Type *pei, uint32_t total)
{
    pei->O_PHASE_TOTAL = PEI_O_PHASE_TOTAL_PHASE_TOTAL_SET(total - 1);
    pei->O_PHASE_PARAM = PEI_O_PHASE_PARAM_PHASE_PARAM_SET((0x80000000UL / total) << 1);
}

/**
 * @brief Set time adjust value
 * @param[in] pei PEI base address
 * @param[in] adjust Time adjust value (signed value added to output delta time)
 */
static inline void pei_output_set_time_adjust(PEI_Type *pei, int32_t adjust)
{
    pei->O_TIME_ADJUST = PEI_O_TIME_ADJUST_TIME_ADJUST_SET((uint32_t)adjust);
}

/**
 * @brief Set output position adjust value
 * @param[in] pei PEI base address
 * @param[in] adjust Position adjust value (signed value added to output delta position)
 */
static inline void pei_output_set_pos_adjust(PEI_Type *pei, int32_t adjust)
{
    pei->O_POS_ADJUST = PEI_O_POS_ADJUST_O_POS_ADJUST_SET((uint32_t)adjust);
}

/**
 * @brief Set output position change minimum value
 * @param[in] pei PEI base address
 * @param[in] min Minimum position change value (if position change less than this, do not update output)
 */
static inline void pei_output_set_pos_chg_min(PEI_Type *pei, uint32_t min)
{
    pei->O_POS_CHG_MIN = PEI_O_POS_CHG_MIN_O_POS_CHG_MIN_SET(min);
}

/**
 * @brief Get output current Z counter
 * @param[in] pei PEI base address
 * @return Output Z counter value
 */
static inline uint32_t pei_output_get_zcnt(PEI_Type *pei)
{
    return PEI_O_ZCNT_CUR_ZCNT_GET(pei->O_ZCNT_CUR);
}

/**
 * @brief Set output current Z counter
 * @param[in] pei PEI base address
 * @param[in] zcnt Z counter value to set
 */
static inline void pei_output_set_zcnt(PEI_Type *pei, uint32_t zcnt)
{
    pei->O_ZCNT_CUR = (pei->O_ZCNT_CUR & ~PEI_O_ZCNT_CUR_ZCNT_MASK) | PEI_O_ZCNT_CUR_ZCNT_SET(zcnt);
}

/**
 * @brief Get output current phase counter
 * @param[in] pei PEI base address
 * @return Output phase counter value
 */
static inline uint32_t pei_output_get_phcnt(PEI_Type *pei)
{
    return pei->O_PHCNT_CUR;
}

/**
 * @brief Get output current position
 * @param[in] pei PEI base address
 * @return Output position value
 */
static inline uint32_t pei_output_get_position(PEI_Type *pei)
{
    return pei->O_POS_CUR;
}

/**
 * @brief Set output current position and compute/set phcnt
 * @param[in] pei PEI base address
 * @param[in] pos Position value to set
 */
static inline void pei_output_set_position_phcnt(PEI_Type *pei, uint32_t pos)
{
    uint32_t phase_param = PEI_O_PHASE_PARAM_PHASE_PARAM_GET(pei->O_PHASE_PARAM);
    pei->O_POS_CUR = pos;
    pei->O_PHCNT_CUR = pos / phase_param;
}

/**
 * @brief Get output current timestamp
 * @param[in] pei PEI base address
 * @return Output timestamp value
 */
static inline uint32_t pei_output_get_timestamp(PEI_Type *pei)
{
    return pei->O_TIME_CUR;
}

/**
 * @brief Get output position data (all values at once)
 * @param[in] pei PEI base address
 * @param[out] pos Output position data output
 */
static inline void pei_output_get_position_data(PEI_Type *pei, pei_output_position_data_t *pos)
{
    if (pos != NULL) {
        pos->zcnt = PEI_O_ZCNT_CUR_ZCNT_GET(pei->O_ZCNT_CUR);
        pos->phcnt = pei->O_PHCNT_CUR;
        pos->position = pei->O_POS_CUR;
        pos->timestamp = pei->O_TIME_CUR;
    }
}

/**
 * @brief Get output direction
 * @param[in] pei PEI base address
 * @return Direction, use pei_direction_t
 */
static inline pei_direction_t pei_output_get_direction(PEI_Type *pei)
{
    return (pei_direction_t)PEI_O_ZCNT_CUR_DIRECTION_GET(pei->O_ZCNT_CUR);
}

/**
 * @brief Get output signal status (Z, A, B, H0, H1)
 * @param[in] pei PEI base address
 * @return Signal status: bit24=Z, bit25=B, bit26=A, bit27=H0, bit28=H1
 */
static inline uint32_t pei_output_get_signal_status(PEI_Type *pei)
{
    return pei->O_ZCNT_CUR & (PEI_O_ZCNT_CUR_SIG_Z_MASK |
                               PEI_O_ZCNT_CUR_SIG_B_MASK |
                               PEI_O_ZCNT_CUR_SIG_A_MASK |
                               PEI_O_ZCNT_CUR_SIG_H0_MASK |
                               PEI_O_ZCNT_CUR_SIG_H1_MASK);
}

/*============================================================================*/
/*                         Common Module APIs                                  */
/*============================================================================*/

/**
 * @brief Get interrupt status
 * @param[in] pei PEI base address
 * @return Interrupt status register value, use PEI_EVENT_*_MASK to check
 */
static inline uint32_t pei_get_interrupt_status(PEI_Type *pei)
{
    return pei->IRQ_STS;
}

/**
 * @brief Clear interrupt status
 * @param[in] pei PEI base address
 * @param[in] mask Interrupt status mask to clear, use PEI_EVENT_*_MASK
 */
static inline void pei_clear_interrupt_status(PEI_Type *pei, uint32_t mask)
{
    pei->IRQ_STS = mask;
}

/**
 * @brief Enable interrupts
 * @param[in] pei PEI base address
 * @param[in] mask Interrupt enable mask, use PEI_EVENT_*_MASK
 */
static inline void pei_enable_interrupt(PEI_Type *pei, uint32_t mask)
{
    pei->IRQ_EN |= mask;
}

/**
 * @brief Disable interrupts
 * @param[in] pei PEI base address
 * @param[in] mask Interrupt disable mask, use PEI_EVENT_*_MASK
 */
static inline void pei_disable_interrupt(PEI_Type *pei, uint32_t mask)
{
    pei->IRQ_EN &= ~mask;
}

/**
 * @brief Get interrupt enable status
 * @param[in] pei PEI base address
 * @return Interrupt enable register value, use PEI_EVENT_*_MASK to check
 */
static inline uint32_t pei_get_interrupt_enable(PEI_Type *pei)
{
    return pei->IRQ_EN;
}

/**
 * @brief Enable DMA
 * @param[in] pei PEI base address
 * @param[in] mask DMA enable mask, use PEI_EVENT_*_MASK
 */
static inline void pei_enable_dma(PEI_Type *pei, uint32_t mask)
{
    pei->DMA_EN |= mask;
}

/**
 * @brief Disable DMA
 * @param[in] pei PEI base address
 * @param[in] mask DMA disable mask, use PEI_EVENT_*_MASK
 */
static inline void pei_disable_dma(PEI_Type *pei, uint32_t mask)
{
    pei->DMA_EN &= ~mask;
}

/**
 * @brief Configure match
 * @param[in] pei PEI base address
 * @param[in] index Match index (0-7)
 * @param[in] config Match configuration
 */
static inline void pei_config_match(PEI_Type *pei, uint8_t index, const pei_match_config_t *config)
{
    if (index < 8) {
        uint32_t cfg = 0;

        pei->MATCH[index].CFG &= ~(PEI_MATCH_CFG_PHCNT_MATCH_EN_MASK | PEI_MATCH_CFG_ZCNT_MATCH_EN_MASK);
        pei->MATCH[index].ZCNT = PEI_MATCH_ZCNT_ZCNT_MATCH_SET(config->zcnt_match);
        pei->MATCH[index].PHCNT = PEI_MATCH_PHCNT_PHCNT_MATCH_SET(config->phcnt_match);
        cfg |= PEI_MATCH_CFG_TRGO_LEN_SET(config->trgo_len);
        cfg |= PEI_MATCH_CFG_TRGO_ENABLE_SET(config->trgo_enable ? 1 : 0);
        cfg |= PEI_MATCH_CFG_MATCH_SEL_IO_SET(config->select_io);
        cfg |= PEI_MATCH_CFG_DIR_MATCH_SET(config->dir_match_value);
        cfg |= PEI_MATCH_CFG_DIR_MATCH_EN_SET(config->dir_match_enable ? 1 : 0);
        cfg |= PEI_MATCH_CFG_PHCNT_MATCH_EN_SET(config->phcnt_match_enable ? 1 : 0);
        cfg |= PEI_MATCH_CFG_ZCNT_MATCH_EN_SET(config->zcnt_match_enable ? 1 : 0);
        pei->MATCH[index].CFG = cfg;
    }
}

/**
 * @brief Configure trigger input for a specific snap index
 *
 * @note The PEI provides 8 snap slots (index 0-7) that can capture a snapshot of
 *       position data (zcnt, phcnt, last_time, cur_time) when an external trigger
 *       signal is received on TRGM input. The captured data can be retrieved via
 *       pei_get_snap_data().
 *
 * @param[in] pei PEI base address
 * @param[in] index Snap index (0-7), each index corresponds to an independent snap slot
 * @param[in] snap_select_io Select position source for this snap:
 *                           - pei_select_io_input:  capture input module position
 *                           - pei_select_io_output: capture output module position
 * @param[in] snap_enable Enable this snap slot to respond to the external trigger signal
 */
static inline void pei_config_snap_trig_input(PEI_Type *pei, uint8_t index, pei_select_io_t snap_select_io, bool snap_enable)
{
    if (index < 8) {
        uint32_t cfg = pei->TRIG_IN_CFG & ~((1U << (index + PEI_TRIG_IN_CFG_SNAP_EN_SHIFT)) | (1U << index));
        cfg |= (snap_enable ? (1U << (index + PEI_TRIG_IN_CFG_SNAP_EN_SHIFT)) : 0) |
               (snap_select_io ? (1U << index) : 0);
        pei->TRIG_IN_CFG = cfg;
    }
}

/**
 * @brief Get snap Z counter value
 * @param[in] pei PEI base address
 * @param[in] index Snap index (0-7)
 * @return Z counter value from snap slot
 */
static inline uint32_t pei_get_snap_zcnt(PEI_Type *pei, uint8_t index)
{
    return (index < 8) ? PEI_SNAP_ZCNT_ZCNT_GET(pei->SNAP[index].ZCNT) : 0;
}

/**
 * @brief Get snap phase counter value
 * @param[in] pei PEI base address
 * @param[in] index Snap index (0-7)
 * @return Phase counter value from snap slot
 */
static inline uint32_t pei_get_snap_phcnt(PEI_Type *pei, uint8_t index)
{
    return (index < 8) ? pei->SNAP[index].PHCNT : 0;
}

/**
 * @brief Get snap last timestamp
 * @param[in] pei PEI base address
 * @param[in] index Snap index (0-7)
 * @return Last timestamp from snap slot
 */
static inline uint32_t pei_get_snap_last_time(PEI_Type *pei, uint8_t index)
{
    return (index < 8) ? pei->SNAP[index].LASTT : 0;
}

/**
 * @brief Get snap current timestamp
 * @param[in] pei PEI base address
 * @param[in] index Snap index (0-7)
 * @return Current timestamp from snap slot
 */
static inline uint32_t pei_get_snap_timer(PEI_Type *pei, uint8_t index)
{
    return (index < 8) ? pei->SNAP[index].TIME : 0;
}

/**
 * @brief Get snapshot data
 * @param[in] pei PEI base address
 * @param[in] index Snapshot index (0-7)
 * @param[out] data Snapshot data output
 */
static inline void pei_get_snap_data(PEI_Type *pei, uint8_t index, pei_snap_data_t *data)
{
    if (index < 8 && data != NULL) {
        data->zcnt = PEI_SNAP_ZCNT_ZCNT_GET(pei->SNAP[index].ZCNT);
        data->phcnt = pei->SNAP[index].PHCNT;
        data->last_time = pei->SNAP[index].LASTT;
        data->cur_time = pei->SNAP[index].TIME;
    }
}

/**
 * @brief Get snap direction
 * @param[in] pei PEI base address
 * @param[in] index Snap index (0-7)
 * @return Direction, use pei_direction_t
 */
static inline pei_direction_t pei_get_snap_direction(PEI_Type *pei, uint8_t index)
{
    return (index < 8) ? (pei_direction_t)PEI_SNAP_ZCNT_DIRECTION_GET(pei->SNAP[index].ZCNT) : 0;
}

/**
 * @brief Get snap signal status (Z, A, B, H0, H1)
 * @param[in] pei PEI base address
 * @param[in] index Snap index (0-7)
 * @return Signal status: bit24=Z, bit25=B, bit26=A, bit27=H0, bit28=H1
 */
static inline uint32_t pei_get_snap_signal_status(PEI_Type *pei, uint8_t index)
{
    if (index < 8) {
        return pei->SNAP[index].ZCNT & (PEI_SNAP_ZCNT_SIG_Z_MASK |
                                        PEI_SNAP_ZCNT_SIG_B_MASK |
                                        PEI_SNAP_ZCNT_SIG_A_MASK |
                                        PEI_SNAP_ZCNT_SIG_H0_MASK |
                                        PEI_SNAP_ZCNT_SIG_H1_MASK);
    }
    return 0;
}

/**
 * @brief Enable read trigger
 * @param[in] pei PEI base address
 * @param[in] select_io Select input or output for read snap
 * @param[in] mask Read enable mask, use PEI_EVENT_*_MASK
 */
static inline void pei_enable_read_trigger(PEI_Type *pei, pei_select_io_t select_io, uint32_t mask)
{
    pei->READ_EN = PEI_READ_EN_READ_SEL_IO_SET(select_io) | mask;
}

/**
 * @brief Disable read trigger
 * @param[in] pei PEI base address
 * @param[in] mask Read enable mask to disable, use PEI_EVENT_*_MASK
 */
static inline void pei_disable_read_trigger(PEI_Type *pei, uint32_t mask)
{
    pei->READ_EN &= ~mask;
}

/**
 * @brief Get read register Z counter value
 * @param[in] pei PEI base address
 * @return Z counter value from read register
 */
static inline uint32_t pei_get_read_zcnt(PEI_Type *pei)
{
    return PEI_ZCNT_READ_ZCNT_GET(pei->ZCNT_READ);
}

/**
 * @brief Get read register phase counter value
 * @param[in] pei PEI base address
 * @return Phase counter value from read register
 */
static inline uint32_t pei_get_read_phcnt(PEI_Type *pei)
{
    return pei->PHCNT_READ;
}

/**
 * @brief Get read register last timestamp
 * @param[in] pei PEI base address
 * @return Last timestamp from read register
 */
static inline uint32_t pei_get_read_last_time(PEI_Type *pei)
{
    return pei->LASTT_READ;
}

/**
 * @brief Get read register current timestamp
 * @param[in] pei PEI base address
 * @return Current timestamp from read register
 */
static inline uint32_t pei_get_read_timer(PEI_Type *pei)
{
    return pei->TIMER_READ;
}

/**
 * @brief Get read data (all values at once)
 * @param[in] pei PEI base address
 * @param[out] data Read data output
 */
static inline void pei_get_read_data(PEI_Type *pei, pei_read_data_t *data)
{
    if (data != NULL) {
        data->zcnt = PEI_ZCNT_READ_ZCNT_GET(pei->ZCNT_READ);
        data->phcnt = pei->PHCNT_READ;
        data->last_time = pei->LASTT_READ;
        data->cur_time = pei->TIMER_READ;
    }
}

/**
 * @brief Get read direction
 * @param[in] pei PEI base address
 * @return Direction, use pei_direction_t
 */
static inline pei_direction_t pei_get_read_direction(PEI_Type *pei)
{
    return (pei_direction_t)PEI_ZCNT_READ_DIRECTION_GET(pei->ZCNT_READ);
}

/**
 * @brief Get read signal status (Z, A, B, H0, H1)
 * @param[in] pei PEI base address
 * @return Signal status: bit24=Z, bit25=B, bit26=A, bit27=H0, bit28=H1
 */
static inline uint32_t pei_get_read_signal_status(PEI_Type *pei)
{
    return pei->ZCNT_READ & (PEI_ZCNT_READ_SIG_Z_MASK |
                             PEI_ZCNT_READ_SIG_B_MASK |
                             PEI_ZCNT_READ_SIG_A_MASK |
                             PEI_ZCNT_READ_SIG_H0_MASK |
                             PEI_ZCNT_READ_SIG_H1_MASK);
}

/*============================================================================*/
/*                         Initialization APIs                                 */
/*============================================================================*/

/* Input Module Initialization */
/**
 * @brief Initialize PEI input
 * @param[in] pei PEI base address
 * @param[in] config Input initialization configuration
 */
void pei_input_init(PEI_Type *pei, const pei_input_init_config_t *config);

/**
 * @brief Configure input filter
 * @param[in] pei PEI base address
 * @param[in] signal Signal to configure
 * @param[in] config Filter configuration
 */
void pei_input_config_filter(PEI_Type *pei, pei_input_filter_signal_t signal, const pei_input_filter_config_t *config);

/**
 * @brief Get typical ABZ mode AB edge configuration
 * @param[out] config AB edge configuration for standard ABZ encoder mode
 */
void pei_input_get_typical_abz_mode_ab_edge_config(pei_input_ab_edge_config_t *config);

/**
 * @brief Get typical PD mode AB edge configuration
 * @param[out] config AB edge configuration for PD mode (A as PULSE, B as DIR)
 */
void pei_input_get_typical_pd_mode_ab_edge_config(pei_input_ab_edge_config_t *config);

/**
 * @brief Get typical UD mode AB edge configuration
 * @param[out] config AB edge configuration for UD mode (A as UP, B as DOWN)
 */
void pei_input_get_typical_ud_mode_ab_edge_config(pei_input_ab_edge_config_t *config);

/**
 * @brief Get typical Z signal configuration
 * @param[out] config Z signal configuration for standard ABZ encoder mode
 */
void pei_input_get_typical_z_config(pei_input_z_config_t *config);

/* Prediction Module Initialization */
/**
 * @brief Initialize prediction
 * @param[in] pei PEI base address
 * @param[in] config Prediction configuration
 */
void pei_prediction_init(PEI_Type *pei, const pei_prediction_config_t *config);

/* Output Module Initialization */
/**
 * @brief Initialize PEI output
 * @param[in] pei PEI base address
 * @param[in] config Output initialization configuration
 */
void pei_output_init(PEI_Type *pei, const pei_output_config_t *config);

/**
 * @}
 */

#ifdef __cplusplus
}
#endif

#endif /* HPM_PEI_DRV_H */