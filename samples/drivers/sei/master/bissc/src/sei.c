/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include "board.h"
#include "hpm_debug_console.h"
#include "hpm_bissc_control.h"
#include "hpm_clock_drv.h"
#include "hpm_sei_drv.h"
#include "hpm_synt_drv.h"
#ifdef HPMSOC_HAS_HPMSDK_GPTMRV2
#include "hpm_gptmrv2_drv.h"
#else
#include "hpm_gptmr_drv.h"
#endif
#include "hpm_interrupt.h"

#define DISCONNECT_TIMEOUT_MS (1000)
/* Select two unused DATA registers according to the application allocation. */
#define BISSC_CONTROL_CDM_DATA_IDX SEI_DAT_6
#define BISSC_CONTROL_CDS_DATA_IDX SEI_DAT_7
#define BISSC_FRAME_PERIOD_US      (1000U)
#define BISSC_CONTROL_IRQ_PRIORITY (1U)

typedef enum {
    control_mailbox_empty = 0,
    control_mailbox_request,
    control_mailbox_active,
    control_mailbox_result,
} control_mailbox_state_t;

/* Single producer (main), single consumer (non-preempting SEI/GPTMR ISRs). */
static volatile uint32_t control_mailbox_state;
static volatile bool control_idle;
static volatile bissc_master_request_t control_request;
static volatile bissc_master_result_t control_result;

static bissc_master_context_t bissc_control;
static uint8_t demo_data[8];
static uint8_t demo_write_value = 0x5A;
static uint8_t demo_multi_write_data[3] = { 0x11, 0x22, 0x33 };
static bissc_master_request_type_t last_request_type;

typedef struct {
    uint32_t multi_turn;
    uint32_t single_turn;
    uint32_t error_warning;
    uint32_t crc;
    uint32_t sample_latch_time;
    uint32_t update_latch_time;
    uint32_t delay_ticks;
} bissc_master_position_snapshot_t;

static volatile bissc_master_position_snapshot_t position_snapshot;
static volatile uint32_t rx_delta_ticks;
static volatile bool position_snapshot_ready;
static volatile bool rx_delta_ready;
static volatile bool rx_point_changed;
static volatile bool trx_error_occurred;
static volatile bool encoder_disconnected;

static void publish_position_snapshot(const bissc_master_position_snapshot_t *snapshot)
{
    if (!position_snapshot_ready) {
        position_snapshot = *snapshot;
        position_snapshot_ready = true;
    }
}

static void encoder_disconnect_timer_config(uint32_t time_ms)
{
    uint32_t gptmr_freq;
    gptmr_channel_config_t config;

    clock_add_to_group(BOARD_GPTMR_CLK_NAME, 0);
    gptmr_channel_get_default_config(BOARD_GPTMR, &config);
    gptmr_freq = clock_get_frequency(BOARD_GPTMR_CLK_NAME);
#ifdef HPMSOC_HAS_HPMSDK_GPTMRV2
    config.prescaler = 1000;
    gptmr_freq = gptmr_freq / config.prescaler;
#endif
    config.reload = gptmr_freq / 1000 * time_ms;
    gptmr_channel_config(BOARD_GPTMR, BOARD_GPTMR_CHANNEL, &config, false);
    gptmr_start_counter(BOARD_GPTMR, BOARD_GPTMR_CHANNEL);

    gptmr_enable_irq(BOARD_GPTMR, GPTMR_CH_RLD_IRQ_MASK(BOARD_GPTMR_CHANNEL));
    intc_m_enable_irq_with_priority(BOARD_GPTMR_IRQ, BISSC_CONTROL_IRQ_PRIORITY);
}

static hpm_stat_t queue_control_request(const bissc_master_request_t *request)
{
    control_request = *request;
    control_mailbox_state = control_mailbox_request;
    return status_success;
}

static void publish_control_result(bool link_lost)
{
    uint32_t mailbox = control_mailbox_state;
    hpm_stat_t status;
    bissc_master_result_t result;

    if (link_lost && (mailbox == control_mailbox_request)) {
        control_result = (bissc_master_result_t){ 0 };
        control_result.code = bissc_master_result_transfer_error;
        if (control_request.type == bissc_master_request_register_read) {
            control_result.requested_count = control_request.operation.register_read.register_count;
        } else if (control_request.type == bissc_master_request_register_write) {
            control_result.requested_count = control_request.operation.register_write.register_count;
        }
        control_mailbox_state = control_mailbox_result;
    } else if ((mailbox == control_mailbox_active) && bissc_master_is_complete(&bissc_control)) {
        status = bissc_master_get_result(&bissc_control, &result);
        if (status == status_success) {
            control_result = result;
            control_mailbox_state = control_mailbox_result;
        }
    }
    control_idle = !bissc_master_is_busy(&bissc_control);
}

static void service_control_mailbox(void)
{
    hpm_stat_t status;
    bissc_master_request_t request;

    if ((control_mailbox_state == control_mailbox_request) && !bissc_master_is_busy(&bissc_control)) {
        request = control_request;
        status = bissc_master_submit(&bissc_control, &request);
        if (status == status_success) {
            control_mailbox_state = control_mailbox_active;
        } else {
            control_result = (bissc_master_result_t){ 0 };
            control_result.code = bissc_master_result_invalid_argument;
            control_mailbox_state = control_mailbox_result;
        }
    }
    bissc_master_service_frame(&bissc_control);
    publish_control_result(false);
}

static void show_control_menu(void)
{
    printf("\nBiSS-C control demo:\n");
    printf("  1 - addressed command (slave 0, command 0)\n");
    printf("  2 - broadcast command (command 1, activate control communication)\n");
    printf("  3 - read Profile ID + serial (0x42..0x47)\n");
    printf("  4 - write single register (0x10, incrementing value)\n");
    printf("  5 - read several registers (0x78..0x7F)\n");
    printf("  6 - write several registers (0x10..0x12)\n");
    printf("  7 - read back registers (0x10..0x12)\n");
    printf("  8 - read unimplemented register (0x20)\n");
    printf("  9 - read across rejected address (0x1F..0x20)\n");
    printf("  h - show this menu\n");
}

static hpm_stat_t submit_control_command(uint8_t slave_mask, bissc_command_code_t command)
{
    bissc_master_request_t request = { 0 };

    request.type = bissc_master_request_command;
    request.operation.command.command = command;
    request.operation.command.slave_mask = slave_mask;

    return queue_control_request(&request);
}

static hpm_stat_t submit_control_register_read(uint8_t address, uint8_t count)
{
    bissc_master_request_t request = { 0 };

    memset(demo_data, 0, sizeof(demo_data));
    request.type = bissc_master_request_register_read;
    request.operation.register_read.slave_id = 0U;
    request.operation.register_read.register_address = address;
    request.operation.register_read.register_count = count;
    request.operation.register_read.data = demo_data;

    return queue_control_request(&request);
}

static hpm_stat_t submit_control_register_write(uint8_t address, uint8_t count)
{
    bissc_master_request_t request = { 0 };

    request.type = bissc_master_request_register_write;
    request.operation.register_write.slave_id = 0U;
    request.operation.register_write.register_address = address;
    request.operation.register_write.register_count = count;
    request.operation.register_write.data = demo_data;

    return queue_control_request(&request);
}

static void print_control_result(void)
{
    bissc_master_result_t result = control_result;
    uint8_t count;

    printf("Control result:%u, completed:%u/%u", result.code, result.completed_count, result.requested_count);
    if (result.code != bissc_master_result_success) {
        printf(", failed address:%#x", result.failed_address);
    }
    printf("\n");

    count = result.completed_count;
    if (count != 0U) {
        if (last_request_type == bissc_master_request_register_read) {
            printf("Read data:");
        } else if (last_request_type == bissc_master_request_register_write) {
            printf("Write data:");
        } else {
            return;
        }

        for (uint8_t i = 0U; i < count; i++) {
            printf(" %02x", demo_data[i]);
        }
        printf("\n");
    }
}

static void handle_control_input(uint8_t input)
{
    hpm_stat_t status = status_fail;

    if ((input == '\r') || (input == '\n')) {
        return;
    }
    if ((control_mailbox_state != control_mailbox_empty) || !control_idle) {
        printf("Control busy, wait for the current request to complete.\n");
        return;
    }

    switch (input) {
    case '1':
        last_request_type = bissc_master_request_command;
        status = submit_control_command(1U, bissc_command_addressed_activate_process_data);
        break;
    case '2':
        last_request_type = bissc_master_request_command;
        status = submit_control_command(0U, bissc_command_broadcast_activate_control);
        break;
    case '3':
        last_request_type = bissc_master_request_register_read;
        status = submit_control_register_read(0x42, 6U);
        break;
    case '4':
        last_request_type = bissc_master_request_register_write;
        demo_data[0] = demo_write_value++;
        status = submit_control_register_write(0x10, 1U);
        break;
    case '5':
        last_request_type = bissc_master_request_register_read;
        status = submit_control_register_read(0x78, 8U);
        break;
    case '6':
        last_request_type = bissc_master_request_register_write;
        for (uint8_t i = 0U; i < sizeof(demo_multi_write_data); i++) {
            demo_data[i] = demo_multi_write_data[i]++;
        }
        status = submit_control_register_write(0x10, sizeof(demo_multi_write_data));
        break;
    case '7':
        last_request_type = bissc_master_request_register_read;
        status = submit_control_register_read(0x10, 3U);
        break;
    case '8':
        last_request_type = bissc_master_request_register_read;
        status = submit_control_register_read(0x20, 1U);
        break;
    case '9':
        last_request_type = bissc_master_request_register_read;
        status = submit_control_register_read(0x1F, 2U);
        break;
    case 'h':
    case '?':
    default:
        show_control_menu();
        return;
    }

    if (status == status_success) {
        printf("Queued, waiting for result...\n");
    } else {
        printf("Submit failed: %d\n", status);
    }
}

int main(void)
{
    sei_transceiver_config_t transceiver_config = { 0 };
    sei_data_format_config_t data_format_config = { 0 };
    sei_engine_config_t engine_config = { 0 };
    sei_trigger_input_config_t trigger_input_conifg = { 0 };
    sei_state_transition_config_t state_transition_config = { 0 };
    sei_state_transition_latch_config_t state_transition_latch_config = { 0 };
    sei_sample_config_t sample_config = { 0 };
    sei_update_config_t update_config = { 0 };
    uint8_t instr_idx;

    board_init();
    board_init_sei_pins(BOARD_SEI, BOARD_SEI_CTRL);

    printf("SEI master BiSS_C sample\n");

    /* [0] disable engine and enable timestamp */
    sei_set_engine_enable(BOARD_SEI, BOARD_SEI_CTRL, false);
    synt_enable_timestamp(HPM_SYNT, true);

    /* [1] transceiver config */
    transceiver_config.mode = sei_synchronous_master_mode;
    transceiver_config.tri_sample = false;
    transceiver_config.src_clk_freq = clock_get_frequency(BOARD_MOTOR_CLK_NAME);
    transceiver_config.synchronous_master_config.data_idle_high_z = false;
    transceiver_config.synchronous_master_config.data_idle_state = sei_idle_high_state;
    transceiver_config.synchronous_master_config.clock_idle_high_z = false;
    transceiver_config.synchronous_master_config.clock_idle_state = sei_idle_high_state;
    transceiver_config.synchronous_master_config.baudrate = 1000000;
    sei_transceiver_config_init(BOARD_SEI, BOARD_SEI_CTRL, &transceiver_config);
    sei_set_xcvr_rx_point(BOARD_SEI, BOARD_SEI_CTRL, sei_get_xcvr_ck0_point(BOARD_SEI, BOARD_SEI_CTRL));
    sei_set_xcvr_tx_point(BOARD_SEI, BOARD_SEI_CTRL, sei_get_xcvr_ck1_point(BOARD_SEI, BOARD_SEI_CTRL));

    /* [2] data register config */
    /* data register 2: recv Multi Turn Value */
    data_format_config.mode = sei_data_mode;
    data_format_config.signed_flag = false;
    data_format_config.bit_order = sei_bit_msb_first;
    data_format_config.word_order = sei_word_nonreverse;
    data_format_config.word_len = 12;
    data_format_config.last_bit = 0;
    data_format_config.first_bit = 11;
    data_format_config.max_bit = 11;
    data_format_config.min_bit = 0;
    sei_cmd_data_format_config_init(BOARD_SEI, SEI_SELECT_DATA, SEI_DAT_2, &data_format_config);
    /* data register 3: recv Single Turn Value */
    data_format_config.mode = sei_data_mode;
    data_format_config.signed_flag = false;
    data_format_config.bit_order = sei_bit_msb_first;
    data_format_config.word_order = sei_word_nonreverse;
    data_format_config.word_len = 12;
    data_format_config.last_bit = 20;
    data_format_config.first_bit = 31;
    data_format_config.max_bit = 31;
    data_format_config.min_bit = 20;
    sei_cmd_data_format_config_init(BOARD_SEI, SEI_SELECT_DATA, SEI_DAT_3, &data_format_config);
    /* data register 4: error and warn Value */
    data_format_config.mode = sei_data_mode;
    data_format_config.signed_flag = false;
    data_format_config.bit_order = sei_bit_msb_first;
    data_format_config.word_order = sei_word_nonreverse;
    data_format_config.word_len = 2;
    data_format_config.last_bit = 0;
    data_format_config.first_bit = 1;
    data_format_config.max_bit = 1;
    data_format_config.min_bit = 0;
    sei_cmd_data_format_config_init(BOARD_SEI, SEI_SELECT_DATA, SEI_DAT_4, &data_format_config);
    /* data register 5: check crc */
    data_format_config.mode = sei_crc_mode;
    data_format_config.signed_flag = false;
    data_format_config.bit_order = sei_bit_msb_first;
    data_format_config.word_order = sei_word_nonreverse;
    data_format_config.word_len = 6;
    data_format_config.crc_invert = true;
    data_format_config.crc_shift_mode = false;
    data_format_config.crc_len = 6;
    data_format_config.last_bit = 0;
    data_format_config.first_bit = 5;
    data_format_config.max_bit = 5;
    data_format_config.min_bit = 0;
    data_format_config.crc_init_value = 0;
    data_format_config.crc_poly = 3;
    sei_cmd_data_format_config_init(BOARD_SEI, SEI_SELECT_DATA, SEI_DAT_5, &data_format_config);
    /* CDM transmit DATA register: circular bit buffer */
    data_format_config.mode = sei_data_mode;
    data_format_config.signed_flag = false;
    data_format_config.bit_order = sei_bit_msb_first;
    data_format_config.word_order = sei_word_nonreverse;
    data_format_config.word_len = 32;
    data_format_config.crc_invert = false;
    data_format_config.last_bit = 0;
    data_format_config.first_bit = 31;
    data_format_config.max_bit = 31;
    data_format_config.min_bit = 0;
    sei_cmd_data_format_config_init(BOARD_SEI, SEI_SELECT_DATA, BISSC_CONTROL_CDM_DATA_IDX, &data_format_config);
    /* CDS receive DATA register: circular bit buffer */
    data_format_config.crc_invert = false;
    sei_cmd_data_format_config_init(BOARD_SEI, SEI_SELECT_DATA, BISSC_CONTROL_CDS_DATA_IDX, &data_format_config);

    /* [3] sei instructions */
    instr_idx = 0;
    sei_set_instr(BOARD_SEI, instr_idx++, SEI_INSTR_OP_WAIT, SEI_INSTR_M_CK_FALL_RISE, SEI_DAT_0, SEI_DATA_CONST_0, 1);           /* ACK:0 */
    sei_set_instr(BOARD_SEI, instr_idx++, SEI_INSTR_OP_WAIT, SEI_INSTR_M_CK_FALL_RISE, SEI_DAT_0, SEI_DATA_CONST_1, 1);           /* START:1 */
    sei_set_instr(BOARD_SEI, instr_idx++, SEI_INSTR_OP_RECV, SEI_INSTR_M_CK_FALL_RISE, SEI_DAT_0, BISSC_CONTROL_CDS_DATA_IDX, 1); /* CDS */
    sei_set_instr(BOARD_SEI, instr_idx++, SEI_INSTR_OP_RECV, SEI_INSTR_M_CK_FALL_RISE, SEI_DAT_5, SEI_DAT_2, 12);                 /* MT */
    sei_set_instr(BOARD_SEI, instr_idx++, SEI_INSTR_OP_RECV, SEI_INSTR_M_CK_FALL_RISE, SEI_DAT_5, SEI_DAT_3, 12);                 /* ST */
    sei_set_instr(BOARD_SEI, instr_idx++, SEI_INSTR_OP_RECV, SEI_INSTR_M_CK_FALL_RISE, SEI_DAT_5, SEI_DAT_4, 2);                  /* Error Warn*/
    sei_set_instr(BOARD_SEI, instr_idx++, SEI_INSTR_OP_RECV, SEI_INSTR_M_CK_FALL_RISE, SEI_DAT_0, SEI_DAT_5, 6);                  /* CRC */
    sei_set_instr(BOARD_SEI, instr_idx++, SEI_INSTR_OP_WAIT, SEI_INSTR_M_CK_HIGH, SEI_DATA_CONST_1, SEI_DATA_CONST_1, 0);         /* output CDM */
    sei_set_instr(BOARD_SEI, instr_idx++, SEI_INSTR_OP_RECV, SEI_INSTR_M_CK_HIGH, SEI_DATA_CONST_0, SEI_DATA_CONST_1, 0);         /* advance CDM */
    sei_set_instr(BOARD_SEI, instr_idx++, SEI_INSTR_OP_HALT, 0, SEI_DAT_0, SEI_DAT_0, 0);

    /* [4] sample config*/
    sample_config.latch_select = SEI_LATCH_0;
    sei_sample_config_init(BOARD_SEI, BOARD_SEI_CTRL, &sample_config);

    /* [5] update config*/
    update_config.pos_data_idx = SEI_DAT_3;
    update_config.rev_data_idx = SEI_DAT_2;
    update_config.pos_data_use_rx = true;
    update_config.rev_data_use_rx = true;
    update_config.update_on_err = false;
    update_config.latch_select = SEI_LATCH_1;
    update_config.data_register_select = BIT2_MASK | BIT3_MASK; /* SEI_DAT_2, SEI_DAT_3 */
    sei_update_config_init(BOARD_SEI, BOARD_SEI_CTRL, &update_config);

    /* [6] state transition config */
    /* latch0 */
    state_transition_config.disable_clk_check = false;
    state_transition_config.clk_cfg = sei_state_tran_condition_fall_leave;
    state_transition_config.disable_txd_check = true;
    state_transition_config.disable_rxd_check = true;
    state_transition_config.disable_timeout_check = true;
    state_transition_config.disable_instr_ptr_check = true;
    sei_state_transition_config_init(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_0, SEI_CTRL_LATCH_TRAN_0_1, &state_transition_config);
    state_transition_config.disable_clk_check = false;
    state_transition_config.clk_cfg = sei_state_tran_condition_rise_entry;
    state_transition_config.disable_txd_check = true;
    state_transition_config.disable_rxd_check = true;
    state_transition_config.disable_timeout_check = true;
    state_transition_config.disable_instr_ptr_check = true;
    sei_state_transition_config_init(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_0, SEI_CTRL_LATCH_TRAN_1_2, &state_transition_config);
    state_transition_config.disable_clk_check = true;
    state_transition_config.disable_txd_check = true;
    state_transition_config.disable_rxd_check = true;
    state_transition_config.disable_timeout_check = true;
    state_transition_config.disable_instr_ptr_check = true;
    sei_state_transition_config_init(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_0, SEI_CTRL_LATCH_TRAN_2_3, &state_transition_config);
    state_transition_config.disable_clk_check = true;
    state_transition_config.disable_txd_check = true;
    state_transition_config.disable_rxd_check = true;
    state_transition_config.disable_timeout_check = true;
    state_transition_config.disable_instr_ptr_check = false;
    state_transition_config.instr_ptr_cfg = sei_state_tran_condition_fall_leave;
    state_transition_config.instr_ptr_value = (instr_idx - 2);
    sei_state_transition_config_init(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_0, SEI_CTRL_LATCH_TRAN_3_0, &state_transition_config);

    state_transition_latch_config.enable = true;
    state_transition_latch_config.output_select = SEI_CTRL_LATCH_TRAN_1_2;
    state_transition_latch_config.delay = 0;
    sei_state_transition_latch_config_init(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_0, &state_transition_latch_config);

    /* latch1 */
    state_transition_config.disable_clk_check = true;
    state_transition_config.disable_txd_check = true;
    state_transition_config.disable_rxd_check = true;
    state_transition_config.disable_timeout_check = true;
    state_transition_config.disable_instr_ptr_check = false;
    state_transition_config.instr_ptr_cfg = sei_state_tran_condition_fall_leave;
    state_transition_config.instr_ptr_value = 6;
    sei_state_transition_config_init(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_1, SEI_CTRL_LATCH_TRAN_0_1, &state_transition_config);
    state_transition_config.disable_clk_check = true;
    state_transition_config.disable_txd_check = true;
    state_transition_config.disable_rxd_check = true;
    state_transition_config.disable_timeout_check = true;
    state_transition_config.disable_instr_ptr_check = true;
    sei_state_transition_config_init(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_1, SEI_CTRL_LATCH_TRAN_1_2, &state_transition_config);
    state_transition_config.disable_clk_check = true;
    state_transition_config.disable_txd_check = true;
    state_transition_config.disable_rxd_check = true;
    state_transition_config.disable_timeout_check = true;
    state_transition_config.disable_instr_ptr_check = true;
    sei_state_transition_config_init(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_1, SEI_CTRL_LATCH_TRAN_2_3, &state_transition_config);
    state_transition_config.disable_clk_check = true;
    state_transition_config.disable_txd_check = true;
    state_transition_config.disable_rxd_check = true;
    state_transition_config.disable_timeout_check = true;
    state_transition_config.disable_instr_ptr_check = true;
    sei_state_transition_config_init(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_1, SEI_CTRL_LATCH_TRAN_3_0, &state_transition_config);

    state_transition_latch_config.enable = true;
    state_transition_latch_config.output_select = SEI_CTRL_LATCH_TRAN_0_1;
    state_transition_latch_config.delay = 0;
    sei_state_transition_latch_config_init(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_1, &state_transition_latch_config);

#if !defined(HPM_IP_FEATURE_SEI_ERRATA_E00047) || !HPM_IP_FEATURE_SEI_ERRATA_E00047
    /* latch2 */
    state_transition_config.disable_clk_check = true;
    state_transition_config.disable_txd_check = true;
    state_transition_config.disable_rxd_check = false;
    state_transition_config.rxd_cfg = sei_state_tran_condition_fall_leave;
    state_transition_config.disable_timeout_check = true;
    state_transition_config.disable_instr_ptr_check = true;
    sei_state_transition_config_init(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_2, SEI_CTRL_LATCH_TRAN_0_1, &state_transition_config);
    state_transition_config.disable_clk_check = true;
    state_transition_config.disable_txd_check = true;
    state_transition_config.disable_rxd_check = true;
    state_transition_config.disable_timeout_check = true;
    state_transition_config.disable_instr_ptr_check = true;
    sei_state_transition_config_init(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_2, SEI_CTRL_LATCH_TRAN_1_2, &state_transition_config);
    state_transition_config.disable_clk_check = true;
    state_transition_config.disable_txd_check = true;
    state_transition_config.disable_rxd_check = true;
    state_transition_config.disable_timeout_check = true;
    state_transition_config.disable_instr_ptr_check = true;
    sei_state_transition_config_init(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_2, SEI_CTRL_LATCH_TRAN_2_3, &state_transition_config);
    state_transition_config.disable_clk_check = true;
    state_transition_config.disable_txd_check = true;
    state_transition_config.disable_rxd_check = true;
    state_transition_config.disable_timeout_check = true;
    state_transition_config.disable_instr_ptr_check = false;
    state_transition_config.instr_ptr_cfg = sei_state_tran_condition_fall_leave;
    state_transition_config.instr_ptr_value = (instr_idx - 2);
    sei_state_transition_config_init(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_2, SEI_CTRL_LATCH_TRAN_3_0, &state_transition_config);

    state_transition_latch_config.enable = true;
    state_transition_latch_config.output_select = SEI_CTRL_LATCH_TRAN_0_1;
    state_transition_latch_config.delay = 0;
    sei_state_transition_latch_config_init(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_2, &state_transition_latch_config);
#endif

    /* latch3: service the control channel immediately after receiving CDS */
    state_transition_config.disable_clk_check = true;
    state_transition_config.disable_txd_check = true;
    state_transition_config.disable_rxd_check = true;
    state_transition_config.disable_timeout_check = true;
    state_transition_config.disable_instr_ptr_check = false;
    state_transition_config.instr_ptr_cfg = sei_state_tran_condition_fall_leave;
    state_transition_config.instr_ptr_value = 2;
    sei_state_transition_config_init(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_3, SEI_CTRL_LATCH_TRAN_0_1, &state_transition_config);
    state_transition_config.disable_clk_check = true;
    state_transition_config.disable_txd_check = true;
    state_transition_config.disable_rxd_check = true;
    state_transition_config.disable_timeout_check = true;
    state_transition_config.disable_instr_ptr_check = true;
    sei_state_transition_config_init(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_3, SEI_CTRL_LATCH_TRAN_1_2, &state_transition_config);
    state_transition_config.disable_clk_check = true;
    state_transition_config.disable_txd_check = true;
    state_transition_config.disable_rxd_check = true;
    state_transition_config.disable_timeout_check = true;
    state_transition_config.disable_instr_ptr_check = true;
    sei_state_transition_config_init(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_3, SEI_CTRL_LATCH_TRAN_2_3, &state_transition_config);
    state_transition_config.disable_clk_check = true;
    state_transition_config.disable_txd_check = true;
    state_transition_config.disable_rxd_check = true;
    state_transition_config.disable_timeout_check = true;
    state_transition_config.disable_instr_ptr_check = true;
    sei_state_transition_config_init(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_3, SEI_CTRL_LATCH_TRAN_3_0, &state_transition_config);

    state_transition_latch_config.enable = true;
    state_transition_latch_config.output_select = SEI_CTRL_LATCH_TRAN_0_1;
    state_transition_latch_config.delay = 0;
    sei_state_transition_latch_config_init(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_3, &state_transition_latch_config);

    /* [7] engine config */
    engine_config.arming_mode = sei_arming_wait_trigger;
    engine_config.data_cdm_idx = BISSC_CONTROL_CDM_DATA_IDX;
    engine_config.data_base_idx = 0;
    engine_config.init_instr_idx = 0;
    engine_config.wdg_enable = false;
    sei_engine_config_init(BOARD_SEI, BOARD_SEI_CTRL, &engine_config);

    if (bissc_master_control_init(&bissc_control, BOARD_SEI, BOARD_SEI_CTRL, BISSC_CONTROL_CDM_DATA_IDX, BISSC_CONTROL_CDS_DATA_IDX) != status_success) {
        printf("BiSS-C control initialization failed\n");
        while (1) {
        }
    }

    printf("Started sei engine!\n");
    sei_set_engine_enable(BOARD_SEI, BOARD_SEI_CTRL, true);

    /* [8] interrupt config */
#if !defined(HPM_IP_FEATURE_SEI_ERRATA_E00047) || !HPM_IP_FEATURE_SEI_ERRATA_E00047
    sei_clear_irq_flag(BOARD_SEI, BOARD_SEI_CTRL, sei_irq_latch1_event | sei_irq_latch2_event | sei_irq_latch3_event | sei_irq_trx_err_event);
    sei_set_irq_enable(BOARD_SEI, BOARD_SEI_CTRL, sei_irq_latch1_event | sei_irq_latch2_event | sei_irq_latch3_event | sei_irq_trx_err_event, true);
#else
    sei_clear_irq_flag(BOARD_SEI, BOARD_SEI_CTRL, sei_irq_latch1_event | sei_irq_latch3_event | sei_irq_trx_err_event);
    sei_set_irq_enable(BOARD_SEI, BOARD_SEI_CTRL, sei_irq_latch1_event | sei_irq_latch3_event | sei_irq_trx_err_event, true);
#endif
    intc_m_enable_irq_with_priority(BOARD_SEI_IRQn, BISSC_CONTROL_IRQ_PRIORITY);

    /* [9] trigger config */
    trigger_input_conifg.trig_period_enable = true;
    trigger_input_conifg.trig_period_arming_mode = sei_arming_direct_exec;
    trigger_input_conifg.trig_period_sync_enable = false;
    trigger_input_conifg.trig_period_time = BISSC_FRAME_PERIOD_US * (clock_get_frequency(BOARD_MOTOR_CLK_NAME) / 1000000U);
    sei_trigger_input_config_init(BOARD_SEI, BOARD_SEI_CTRL, &trigger_input_conifg);

    /* [10] encoder disconnect timer config */
    encoder_disconnect_timer_config(DISCONNECT_TIMEOUT_MS);

    show_control_menu();

    while (1) {
        uint8_t input;

        if (control_mailbox_state == control_mailbox_result) {
            print_control_result();
            control_mailbox_state = control_mailbox_empty;
        }
        input = console_try_receive_byte();
        if (input != 0U) {
            printf("%c\n", (char)input);
            handle_control_input(input);
        }

        if (rx_delta_ready) {
            uint32_t delta = rx_delta_ticks;

            rx_delta_ready = false;
            printf("delta: %u ns\n", delta * 1000U / (clock_get_frequency(BOARD_MOTOR_CLK_NAME) / 1000000U));
        }
        if (rx_point_changed) {
            rx_point_changed = false;
            printf("rx point changed!\n");
        }
        if (position_snapshot_ready) {
            bissc_master_position_snapshot_t snapshot = position_snapshot;

            position_snapshot_ready = false;
            printf("MT:%#x, ST:%#x, EW:%#x, CRC:%#x, sample_tm:%u, update_tm:%u, TimeDelay:%u*0.1us\n", snapshot.multi_turn, snapshot.single_turn,
                   snapshot.error_warning, snapshot.crc, snapshot.sample_latch_time, snapshot.update_latch_time,
                   snapshot.delay_ticks / (clock_get_frequency(BOARD_MOTOR_CLK_NAME) / 10000000U));
        }
        if (trx_error_occurred) {
            trx_error_occurred = false;
            printf("TRX Error!\n");
        }
        if (encoder_disconnected) {
            encoder_disconnected = false;
            printf("Encoder Disconnect Error!\n");
        }
    }
}

SDK_DECLARE_EXT_ISR_M(BOARD_SEI_IRQn, isr_sei)
void isr_sei(void)
{
    uint32_t irq_flag;
    uint32_t sample_latch_tm;
    uint32_t update_latch_tm;
    uint32_t delta;
#if !defined(HPM_IP_FEATURE_SEI_ERRATA_E00047) || !HPM_IP_FEATURE_SEI_ERRATA_E00047
    uint32_t rxd_fall_tm;
    uint32_t baud_div;
    uint32_t fall_pos;
    static volatile bool s_rx_point_calc_flag;
    static volatile uint8_t s_rx_point_calc_tm;
#endif

    irq_flag = sei_get_irq_flag(BOARD_SEI, BOARD_SEI_CTRL);
    sei_clear_irq_flag(BOARD_SEI, BOARD_SEI_CTRL, irq_flag);
    irq_flag &= sei_get_irq_enable_status(BOARD_SEI, BOARD_SEI_CTRL);

#if !defined(HPM_IP_FEATURE_SEI_ERRATA_E00047) || !HPM_IP_FEATURE_SEI_ERRATA_E00047
    if ((irq_flag & sei_irq_latch2_event) != 0) {
        sample_latch_tm = sei_get_latch_time(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_0);
        rxd_fall_tm = sei_get_latch_time(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_2);
        delta = (rxd_fall_tm > sample_latch_tm) ? (rxd_fall_tm - sample_latch_tm) : (rxd_fall_tm - sample_latch_tm + 0xFFFFFFFFu);
        if (!rx_delta_ready) {
            rx_delta_ticks = delta;
            rx_delta_ready = true;
        }
        if (!s_rx_point_calc_flag) {
            s_rx_point_calc_tm++;
            if (s_rx_point_calc_tm > 2) {
                s_rx_point_calc_flag = true;
                sei_set_irq_enable(BOARD_SEI, BOARD_SEI_CTRL, sei_irq_latch2_event, false);
                baud_div = sei_get_xcvr_baud_div(BOARD_SEI, BOARD_SEI_CTRL) + 1;
                fall_pos = delta % baud_div;
                if ((fall_pos > (baud_div >> 2)) && (fall_pos < ((baud_div >> 2) * 3))) {
                    sei_set_xcvr_rx_point(BOARD_SEI, BOARD_SEI_CTRL, sei_get_xcvr_ck1_point(BOARD_SEI, BOARD_SEI_CTRL));

                    rx_point_changed = true;
                }
            }
        }
    }
#endif

    if ((irq_flag & sei_irq_latch3_event) != 0) {
        service_control_mailbox();
    }

    if ((irq_flag & sei_irq_latch1_event) != 0) {
        static uint16_t print_divider;

        gptmr_channel_reset_count(BOARD_GPTMR, BOARD_GPTMR_CHANNEL); /* reset disconnect timer */
        sample_latch_tm = sei_get_latch_time(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_0);
        update_latch_tm = sei_get_latch_time(BOARD_SEI, BOARD_SEI_CTRL, SEI_LATCH_1);
        delta = (update_latch_tm > sample_latch_tm) ? (update_latch_tm - sample_latch_tm) : (update_latch_tm - sample_latch_tm + 0xFFFFFFFFu);
        if (++print_divider >= 200U) {
            bissc_master_position_snapshot_t snapshot = {
                .multi_turn = sei_get_data_value(BOARD_SEI, SEI_DAT_2),
                .single_turn = sei_get_data_value(BOARD_SEI, SEI_DAT_3),
                .error_warning = sei_get_data_value(BOARD_SEI, SEI_DAT_4),
                .crc = sei_get_crc_value(BOARD_SEI, SEI_DAT_5),
                .sample_latch_time = sample_latch_tm,
                .update_latch_time = update_latch_tm,
                .delay_ticks = delta,
            };

            print_divider = 0U;
            publish_position_snapshot(&snapshot);
        }
    }

    if ((irq_flag & sei_irq_trx_err_event) != 0) {
        bissc_master_report_transfer_error(&bissc_control);
        publish_control_result(false);
        trx_error_occurred = true;
    }
}

SDK_DECLARE_EXT_ISR_M(BOARD_GPTMR_IRQ, disconnect_tmr_isr)
void disconnect_tmr_isr(void)
{
    if (gptmr_check_status(BOARD_GPTMR, GPTMR_CH_RLD_STAT_MASK(BOARD_GPTMR_CHANNEL))) {
        gptmr_clear_status(BOARD_GPTMR, GPTMR_CH_RLD_STAT_MASK(BOARD_GPTMR_CHANNEL));
        sei_set_engine_enable(BOARD_SEI, BOARD_SEI_CTRL, false);
        sei_set_engine_rewind(BOARD_SEI, BOARD_SEI_CTRL);
        sei_set_command_rewind(BOARD_SEI, BOARD_SEI_CTRL);
        sei_set_data_rewind(BOARD_SEI, SEI_DAT_2);
        sei_set_data_rewind(BOARD_SEI, SEI_DAT_3);
        sei_set_data_rewind(BOARD_SEI, SEI_DAT_4);
        sei_set_data_rewind(BOARD_SEI, SEI_DAT_5);
        sei_set_data_value(BOARD_SEI, BISSC_CONTROL_CDM_DATA_IDX, UINT32_MAX);
        sei_set_data_value(BOARD_SEI, BISSC_CONTROL_CDS_DATA_IDX, 0U);
        sei_set_data_rewind(BOARD_SEI, BISSC_CONTROL_CDM_DATA_IDX);
        sei_set_data_rewind(BOARD_SEI, BISSC_CONTROL_CDS_DATA_IDX);
        bissc_master_report_link_loss(&bissc_control);
        publish_control_result(true);
        sei_set_engine_enable(BOARD_SEI, BOARD_SEI_CTRL, true);
        encoder_disconnected = true;
    }
}
