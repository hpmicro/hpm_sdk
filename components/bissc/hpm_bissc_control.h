/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#ifndef HPM_BISSC_CONTROL_H
#define HPM_BISSC_CONTROL_H

#include "hpm_common.h"
#include "hpm_sei_drv.h"

/**
 * @brief BiSS-C control communication component
 * @defgroup bissc_control_interface BiSS-C control communication component
 * @{
 */

#define BISSC_CONTROL_ZERO_COUNT         (14U)
#define BISSC_CONTROL_MAX_REGISTER_COUNT (64U)
#define BISSC_SLAVE_REGISTER_SIZE        (128U)
/** Maximum consecutive CDS=0 responses while waiting for a byte start. */
#ifndef BISSC_REGISTER_START_BUSY_MAX_CNT
#define BISSC_REGISTER_START_BUSY_MAX_CNT (20U)
#endif

typedef enum {
    bissc_master_request_command = 0,
    bissc_master_request_register_read,
    bissc_master_request_register_write,
} bissc_master_request_type_t;

/** Two-bit CMD encodings; select the name matching the request addressing mode. */
typedef enum {
    bissc_command_addressed_activate_process_data = 0x00U,
    bissc_command_addressed_deactivate_control = 0x01U,
    /** Standard Operation for a bus coupler, or a device-defined function. */
    bissc_command_addressed_standard_operation = 0x02U,
    bissc_command_addressed_user_defined = 0x03U,
    bissc_command_broadcast_deactivate_process_data = 0x00U,
    bissc_command_broadcast_activate_control = 0x01U,
    /** Feedback Operation for bus couplers; reserved for other devices. */
    bissc_command_broadcast_feedback_operation = 0x02U,
    bissc_command_broadcast_reserved = 0x03U,
} bissc_command_code_t;

typedef struct {
    /** IDS: zero broadcasts; bit n selects slave ID n for an addressed command. */
    uint8_t slave_mask;
    /** Select a broadcast constant for mask zero, or an addressed constant otherwise. */
    bissc_command_code_t command;
} bissc_master_command_request_t;

typedef struct {
    uint8_t slave_id;
    uint8_t register_address;
    uint8_t register_count;
    /** The buffer must remain valid until the request completes. */
    uint8_t *data;
} bissc_master_register_read_request_t;

typedef struct {
    uint8_t slave_id;
    uint8_t register_address;
    uint8_t register_count;
    /** The buffer must remain valid until the request completes. */
    const uint8_t *data;
} bissc_master_register_write_request_t;

typedef struct {
    bissc_master_request_type_t type;
    union {
        bissc_master_command_request_t command;
        bissc_master_register_read_request_t register_read;
        bissc_master_register_write_request_t register_write;
    } operation;
} bissc_master_request_t;

typedef enum {
    bissc_master_result_success = 0,
    bissc_master_result_in_progress,
    bissc_master_result_invalid_argument,
    bissc_master_result_busy,
    bissc_master_result_timeout,
    bissc_master_result_crc_error,
    bissc_master_result_id_ack_mismatch,
    bissc_master_result_register_rejected,
    bissc_master_result_sequence_terminated,
    bissc_master_result_transfer_error,
    bissc_master_result_aborted,
} bissc_master_result_code_t;

typedef struct {
    bissc_master_result_code_t code;
    uint8_t requested_count;
    uint8_t completed_count;
    uint8_t selected_ids;
    uint8_t acknowledged_ids;
    uint8_t failed_address;
    uint8_t returned_rw;
    uint8_t expected_crc;
    uint8_t received_crc;
} bissc_master_result_t;

typedef enum {
    bissc_master_state_idle = 0,
    bissc_master_state_active,
    bissc_master_state_flush_14_zero,
} bissc_master_state_t;

typedef struct {
    SEI_Type *sei;
    uint8_t sei_ctrl;
    uint8_t cdm_data_idx;
    uint8_t cds_data_idx;
    volatile bissc_master_state_t state;
    volatile bool result_ready;
    bissc_master_request_t request;
    bissc_master_result_t result;
    bissc_master_result_t pending_result;
    uint16_t tx_bit_count;
    uint16_t rx_bit_count;
    uint16_t operation_bit_count;
    uint8_t zero_count;
    uint8_t address;
    uint8_t byte_index;
    uint8_t phase;
    uint8_t bit_index;
    uint8_t shift;
    uint8_t crc;
    uint8_t returned_rw;
    bool pending_valid;
    bool pending_bit;
    bool pending_finishes_operation;
    uint8_t pending_kind;
    uint16_t pending_operation_pos;
    bool response_start;
    uint32_t start_wait_frames;
} bissc_master_context_t;

typedef struct {
    /** Application-owned RAM shadow for the 7-bit BiSS slave register address space. */
    uint8_t memory[BISSC_SLAVE_REGISTER_SIZE];
    /** Per-address access attributes configured by the application. */
    uint32_t implemented[4];
    uint32_t readable[4];
    uint32_t writable[4];
} bissc_slave_register_memory_t;

typedef enum {
    bissc_slave_state_idle = 0,
    bissc_slave_state_active,
} bissc_slave_state_t;

typedef void (*bissc_slave_command_callback_t)(void *user_data, uint8_t command, bool broadcast);

typedef struct {
    SEI_Type *sei;
    uint8_t sei_ctrl;
    uint8_t cdm_data_idx;
    uint8_t cds_data_idx;
    uint8_t slave_id;
    volatile bissc_slave_state_t state;
    bissc_slave_register_memory_t *registers;
    uint8_t zero_count;
    uint8_t phase;
    uint8_t bit_index;
    uint8_t address;
    uint8_t shift;
    uint8_t crc;
    uint8_t rw;
    uint8_t command;
    uint8_t ids;
    uint8_t byte_value;
    uint16_t bit_count;
    uint8_t address_crc;
    uint8_t received_crc;
    uint8_t block_crc;
    uint8_t block_index;
    bool selected;
    bool sequential;
    bool access_valid;
    bool write_pending;
    bool address_crc_valid;
    bool block_crc_valid;
    bool response_start;
    bool ignore_frame;
    bissc_slave_command_callback_t command_callback;
    void *command_user_data;
} bissc_slave_context_t;

uint8_t bissc_control_crc4_bits(uint32_t value, uint8_t bit_count);

/**
 * Calls accessing one context must be serialized by the application, including
 * frame service, request submission, error reports, and result copying.
 * The component does not mask interrupts or acquire locks. A typical ISR-driven
 * application passes requests and completed result snapshots through mailboxes.
 */
hpm_stat_t bissc_master_control_init(bissc_master_context_t *context, SEI_Type *sei, uint8_t sei_ctrl, uint8_t cdm_data_idx, uint8_t cds_data_idx);
hpm_stat_t bissc_master_submit(bissc_master_context_t *context, const bissc_master_request_t *request);
bool bissc_master_is_busy(const bissc_master_context_t *context);
bool bissc_master_is_complete(const bissc_master_context_t *context);
hpm_stat_t bissc_master_get_result(const bissc_master_context_t *context, bissc_master_result_t *result);
void bissc_master_abort(bissc_master_context_t *context);
void bissc_master_service_frame(bissc_master_context_t *context);
void bissc_master_report_transfer_error(bissc_master_context_t *context);
/** Publish link failure immediately; keep busy until 14 zero cycles restore framing. */
void bissc_master_report_link_loss(bissc_master_context_t *context);

/**
 * @brief Clear the RAM shadow and all register access attributes
 *
 * Load application register values from nonvolatile storage after this call,
 * then configure the implemented, readable, and writable attributes.
 *
 * @param [out] registers Application-owned slave register storage
 */
void bissc_slave_register_memory_init(bissc_slave_register_memory_t *registers);
void bissc_slave_register_set_access(bissc_slave_register_memory_t *registers, uint8_t address, bool implemented, bool readable, bool writable);
bool bissc_slave_register_can_read(const bissc_slave_register_memory_t *registers, uint8_t address);
bool bissc_slave_register_can_write(const bissc_slave_register_memory_t *registers, uint8_t address);
uint8_t bissc_slave_register_read(const bissc_slave_register_memory_t *registers, uint8_t address);
void bissc_slave_register_write(bissc_slave_register_memory_t *registers, uint8_t address, uint8_t value);

hpm_stat_t bissc_slave_control_init(bissc_slave_context_t *context, SEI_Type *sei, uint8_t sei_ctrl, uint8_t cdm_data_idx, uint8_t cds_data_idx,
                                    uint8_t slave_id, bissc_slave_register_memory_t *registers);
void bissc_slave_service_frame(bissc_slave_context_t *context);
void bissc_slave_reset(bissc_slave_context_t *context);
void bissc_slave_set_command_callback(bissc_slave_context_t *context, bissc_slave_command_callback_t callback, void *user_data);

/** @} */

#endif /* HPM_BISSC_CONTROL_H */
