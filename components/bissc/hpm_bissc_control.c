/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include <string.h>

#include "hpm_bissc_control.h"

#define BISSC_MASTER_PHASE_PREAMBLE  (0U)
#define BISSC_MASTER_PHASE_OPERATION (1U)

#define BISSC_SLAVE_PHASE_CONTROL_SELECT (0U)
#define BISSC_SLAVE_PHASE_COMMAND        (1U)
#define BISSC_SLAVE_PHASE_REGISTER       (2U)

#define BISSC_MASTER_PENDING_NONE      (0U)
#define BISSC_MASTER_PENDING_PREAMBLE  (1U)
#define BISSC_MASTER_PENDING_OPERATION (2U)
#define BISSC_MASTER_PENDING_FLUSH     (3U)

#define BISSC_FRAME_CDM_START_POS     (0U)
#define BISSC_FRAME_CTS_POS           (1U)
#define BISSC_FRAME_ADDRESS_CRC_POS   (12U)
#define BISSC_FRAME_SECOND_START_POS  (16U)
#define BISSC_FRAME_REGISTER_R_POS    (16U)
#define BISSC_FRAME_REGISTER_W_POS    (17U)
#define BISSC_FRAME_REGISTER_DATA_POS (18U)
#define BISSC_REGISTER_BLOCK_BITS     (14U)

static uint8_t bissc_crc4_update(uint8_t crc, bool bit)
{
    bool feedback = ((((crc >> 3U) & 1U) != 0U) != bit);

    crc = (uint8_t)((crc << 1U) & 0x0FU);
    if (feedback) {
        crc ^= 0x03U;
    }

    return crc;
}

uint8_t bissc_control_crc4_bits(uint32_t value, uint8_t bit_count)
{
    uint8_t crc = 0;

    if (bit_count > 32U) {
        return 0U;
    }

    for (uint8_t i = 0; i < bit_count; i++) {
        crc = bissc_crc4_update(crc, ((value >> (bit_count - i - 1U)) & 1U) != 0U);
    }

    return (uint8_t)((~crc) & 0x0FU);
}

static uint8_t bissc_command_crc(uint8_t slave_mask, uint8_t command)
{
    uint8_t crc = bissc_crc4_update(0U, false);

    for (uint8_t i = 0; i < 8U; i++) {
        crc = bissc_crc4_update(crc, ((slave_mask >> i) & 1U) != 0U);
    }
    crc = bissc_crc4_update(crc, (command & 0x02U) != 0U);
    crc = bissc_crc4_update(crc, (command & 0x01U) != 0U);

    return (uint8_t)((~crc) & 0x0FU);
}

static uint8_t bissc_register_address_crc(uint8_t slave_id, uint8_t address)
{
    uint16_t value = (uint16_t)((1U << 10U) | ((uint16_t)slave_id << 7U) | address);

    return bissc_control_crc4_bits(value, 11U);
}

static uint8_t bissc_data_prev_idx(SEI_Type *sei, uint8_t data_idx, uint8_t next_idx)
{
    uint8_t first = (uint8_t)SEI_DAT_IDX_FIRST_BIT_GET(sei->DAT[data_idx].IDX);
    uint8_t last = (uint8_t)SEI_DAT_IDX_LAST_BIT_GET(sei->DAT[data_idx].IDX);

    if (first >= last) {
        return (next_idx == first) ? last : (uint8_t)(next_idx + 1U);
    }

    return (next_idx == first) ? last : (uint8_t)(next_idx - 1U);
}

static bool bissc_receive_completed_bit(SEI_Type *sei, uint8_t data_idx)
{
    uint8_t next_idx = sei_get_data_next_bit_idx(sei, data_idx);
    uint8_t completed_idx = bissc_data_prev_idx(sei, data_idx, next_idx);

    return sei_get_data_bit(sei, data_idx, completed_idx);
}

static void bissc_send_next_bit(SEI_Type *sei, uint8_t data_idx, bool bit)
{
    sei_set_data_bit(sei, data_idx, sei_get_data_next_bit_idx(sei, data_idx), bit);
}

static bool bissc_receive_completed_cdm_bit(SEI_Type *sei, uint8_t data_idx)
{
    return !bissc_receive_completed_bit(sei, data_idx);
}

static void bissc_send_next_cdm_bit(SEI_Type *sei, uint8_t data_idx, bool bit)
{
    bissc_send_next_bit(sei, data_idx, !bit);
}

static bool bissc_request_crosses_boundary(uint8_t address, uint8_t count)
{
    uint16_t end = (uint16_t)address + count;

    if (end > BISSC_SLAVE_REGISTER_SIZE) {
        return true;
    }
    if ((address < 0x40U) && (end > 0x40U)) {
        return true;
    }

    return false;
}

static bool bissc_master_request_is_valid(const bissc_master_request_t *request)
{
    if (request == NULL) {
        return false;
    }

    switch (request->type) {
    case bissc_master_request_command:
        return (uint32_t)request->operation.command.command <= 3U;
    case bissc_master_request_register_read:
        return (request->operation.register_read.slave_id < 8U) && (request->operation.register_read.register_count > 0U) &&
               (request->operation.register_read.register_count <= BISSC_CONTROL_MAX_REGISTER_COUNT) && (request->operation.register_read.data != NULL) &&
               !bissc_request_crosses_boundary(request->operation.register_read.register_address, request->operation.register_read.register_count);
    case bissc_master_request_register_write:
        return (request->operation.register_write.slave_id < 8U) && (request->operation.register_write.register_count > 0U) &&
               (request->operation.register_write.register_count <= BISSC_CONTROL_MAX_REGISTER_COUNT) && (request->operation.register_write.data != NULL) &&
               !bissc_request_crosses_boundary(request->operation.register_write.register_address, request->operation.register_write.register_count);
    default:
        return false;
    }
}

static uint8_t bissc_master_requested_count(const bissc_master_context_t *context)
{
    if (context->request.type == bissc_master_request_register_read) {
        return context->request.operation.register_read.register_count;
    }
    if (context->request.type == bissc_master_request_register_write) {
        return context->request.operation.register_write.register_count;
    }
    return 0U;
}

static uint8_t bissc_master_start_address(const bissc_master_context_t *context)
{
    if (context->request.type == bissc_master_request_register_read) {
        return context->request.operation.register_read.register_address;
    }
    return context->request.operation.register_write.register_address;
}

static void bissc_master_enter_flush(bissc_master_context_t *context, bissc_master_result_code_t code)
{
    if (context->state == bissc_master_state_flush_14_zero) {
        return;
    }

    context->pending_result = context->result;
    context->pending_result.code = code;
    context->state = bissc_master_state_flush_14_zero;
    context->zero_count = 0U;
    context->pending_finishes_operation = false;
}

static bool bissc_master_command_bit(const bissc_master_context_t *context, uint16_t pos)
{
    const bissc_master_command_request_t *command = &context->request.operation.command;
    uint8_t crc = bissc_command_crc(command->slave_mask, command->command);

    if (pos == BISSC_FRAME_CDM_START_POS) {
        return true;
    }
    if (pos == BISSC_FRAME_CTS_POS) {
        return false;
    }
    if ((pos >= 2U) && (pos <= 9U)) {
        return ((command->slave_mask >> (pos - 2U)) & 1U) != 0U;
    }
    if ((pos >= 10U) && (pos <= 11U)) {
        return ((command->command >> (11U - pos)) & 1U) != 0U;
    }
    if ((pos >= 12U) && (pos <= 15U)) {
        return ((crc >> (15U - pos)) & 1U) != 0U;
    }
    if (pos == BISSC_FRAME_SECOND_START_POS) {
        return true;
    }
    if (command->slave_mask == 0U) {
        return pos == 17U;
    }
    if (pos == 24U) {
        return context->result.acknowledged_ids == command->slave_mask;
    }

    return false;
}

static bool bissc_master_register_bit(const bissc_master_context_t *context, uint16_t pos)
{
    bool read = context->request.type == bissc_master_request_register_read;
    uint8_t slave_id = read ? context->request.operation.register_read.slave_id : context->request.operation.register_write.slave_id;
    uint8_t address = bissc_master_start_address(context);
    uint8_t count = bissc_master_requested_count(context);
    uint8_t address_crc = bissc_register_address_crc(slave_id, address);

    if (pos == BISSC_FRAME_CDM_START_POS) {
        return true;
    }
    if (pos == BISSC_FRAME_CTS_POS) {
        return true;
    }
    if ((pos >= 2U) && (pos <= 4U)) {
        return ((slave_id >> (4U - pos)) & 1U) != 0U;
    }
    if ((pos >= 5U) && (pos <= 11U)) {
        return ((address >> (11U - pos)) & 1U) != 0U;
    }
    if ((pos >= 12U) && (pos <= 15U)) {
        return ((address_crc >> (15U - pos)) & 1U) != 0U;
    }
    if (pos == BISSC_FRAME_REGISTER_R_POS) {
        return read;
    }
    if (pos == BISSC_FRAME_REGISTER_W_POS) {
        return !read;
    }
    if (pos >= BISSC_FRAME_REGISTER_DATA_POS) {
        uint16_t relative = pos - BISSC_FRAME_REGISTER_DATA_POS;
        uint8_t block = (uint8_t)(relative / BISSC_REGISTER_BLOCK_BITS);
        uint8_t offset = (uint8_t)(relative % BISSC_REGISTER_BLOCK_BITS);

        if (block >= count) {
            return false;
        }
        if (offset == 0U) {
            return true;
        }
        if (read) {
            return false;
        }
        if (offset <= 8U) {
            return ((context->request.operation.register_write.data[block] >> (8U - offset)) & 1U) != 0U;
        }
        if (offset <= 12U) {
            uint8_t crc = bissc_control_crc4_bits(context->request.operation.register_write.data[block], 8U);
            return ((crc >> (12U - offset)) & 1U) != 0U;
        }
    }

    return false;
}

static bool bissc_master_operation_bit(const bissc_master_context_t *context, uint16_t pos)
{
    if (context->request.type == bissc_master_request_command) {
        return bissc_master_command_bit(context, pos);
    }
    return bissc_master_register_bit(context, pos);
}

static void bissc_master_parse_command_cds(bissc_master_context_t *context, uint16_t pos, bool cds)
{
    const bissc_master_command_request_t *command = &context->request.operation.command;

    if ((command->slave_mask != 0U) && (pos >= 16U) && (pos <= 23U) && cds) {
        context->result.acknowledged_ids |= (uint8_t)(1U << (pos - 16U));
    }
    if ((command->slave_mask != 0U) && (pos == 23U) && (context->result.acknowledged_ids != command->slave_mask)) {
        context->result.selected_ids = command->slave_mask;
        bissc_master_enter_flush(context, bissc_master_result_id_ack_mismatch);
    }
}

static void bissc_master_reset_response_block(bissc_master_context_t *context)
{
    context->shift = 0U;
    context->crc = 0U;
    context->response_start = false;
}

static void bissc_master_parse_register_cds(bissc_master_context_t *context, uint16_t pos, bool cds)
{
    uint8_t requested_count = bissc_master_requested_count(context);
    bool read = context->request.type == bissc_master_request_register_read;

    if (pos == 16U) {
        context->returned_rw = cds ? 2U : 0U;
        return;
    }
    if (pos == 17U) {
        context->returned_rw |= cds ? 1U : 0U;
        context->result.returned_rw = context->returned_rw;
        uint8_t expected_rw = read ? 2U : 1U;

        if (context->returned_rw != expected_rw) {
            context->result.failed_address = bissc_master_start_address(context);
            bissc_master_enter_flush(context, bissc_master_result_register_rejected);
            return;
        }
        return;
    }
    if (pos < 18U) {
        return;
    }

    uint16_t relative = pos - 18U;
    uint8_t block = (uint8_t)(relative / BISSC_REGISTER_BLOCK_BITS);
    uint8_t offset = (uint8_t)(relative % BISSC_REGISTER_BLOCK_BITS);

    if (block >= requested_count) {
        return;
    }
    if (offset == 0U) {
        bissc_master_reset_response_block(context);
        context->response_start = cds;
        if (!cds) {
            if (!read && (block == 0U)) {
                bissc_master_enter_flush(context, bissc_master_result_transfer_error);
                return;
            }
            context->start_wait_frames++;
            if (context->start_wait_frames >= BISSC_REGISTER_START_BUSY_MAX_CNT) {
                context->result.failed_address = (uint8_t)(bissc_master_start_address(context) + block);
                bissc_master_enter_flush(context, bissc_master_result_timeout);
                return;
            }
            /* Repeat S until CDS confirms it, without advancing the data cursor. */
            context->operation_bit_count = pos;
        } else {
            context->start_wait_frames = 0U;
        }
        return;
    }
    if (offset <= 8U) {
        context->shift = (uint8_t)((context->shift << 1U) | (cds ? 1U : 0U));
        return;
    }
    if (offset <= 12U) {
        context->crc = (uint8_t)((context->crc << 1U) | (cds ? 1U : 0U));
        return;
    }

    if (!context->response_start) {
        bissc_master_enter_flush(context, bissc_master_result_transfer_error);
        return;
    }

    context->result.expected_crc = bissc_control_crc4_bits(context->shift, 8U);
    context->result.received_crc = context->crc;
    if (context->result.expected_crc != context->crc) {
        context->result.failed_address = (uint8_t)(bissc_master_start_address(context) + block);
        bissc_master_enter_flush(context, bissc_master_result_crc_error);
        return;
    }
    if (!read && (context->shift != context->request.operation.register_write.data[block])) {
        context->result.failed_address = (uint8_t)(bissc_master_start_address(context) + block);
        bissc_master_enter_flush(context, bissc_master_result_transfer_error);
        return;
    }

    if (read) {
        context->request.operation.register_read.data[block] = context->shift;
    }
    context->result.completed_count = (uint8_t)(block + 1U);
    if (context->result.completed_count == requested_count) {
        bissc_master_enter_flush(context, bissc_master_result_success);
    } else if (cds) {
        /* P acknowledges the next address, after the current byte is validated. */
        context->result.failed_address = (uint8_t)(bissc_master_start_address(context) + block + 1U);
        bissc_master_enter_flush(context, bissc_master_result_sequence_terminated);
    }
}

static void bissc_master_parse_cds(bissc_master_context_t *context, uint16_t pos, bool cds)
{
    if (context->request.type == bissc_master_request_command) {
        bissc_master_parse_command_cds(context, pos, cds);
    } else {
        bissc_master_parse_register_cds(context, pos, cds);
    }
}

hpm_stat_t bissc_master_control_init(bissc_master_context_t *context, SEI_Type *sei, uint8_t sei_ctrl, uint8_t cdm_data_idx, uint8_t cds_data_idx)
{
    if ((context == NULL) || (sei == NULL) || (cdm_data_idx < SEI_DAT_2) || (cdm_data_idx >= SEI_DATA_CONST_0) || (cds_data_idx < SEI_DAT_2) ||
        (cds_data_idx >= SEI_DATA_CONST_0) || (cdm_data_idx == cds_data_idx)) {
        return status_invalid_argument;
    }

    memset(context, 0, sizeof(*context));
    context->sei = sei;
    context->sei_ctrl = sei_ctrl;
    context->cdm_data_idx = cdm_data_idx;
    context->cds_data_idx = cds_data_idx;
    context->state = bissc_master_state_idle;
    context->result.code = bissc_master_result_success;
    /* The physical CDM level is the inverse of the logical CDM bit. */
    sei_set_data_value(sei, cdm_data_idx, UINT32_MAX);
    sei_set_data_value(sei, cds_data_idx, 0U);
    sei_set_data_rewind(sei, cdm_data_idx);
    sei_set_data_rewind(sei, cds_data_idx);

    return status_success;
}

hpm_stat_t bissc_master_submit(bissc_master_context_t *context, const bissc_master_request_t *request)
{
    if ((context == NULL) || !bissc_master_request_is_valid(request)) {
        return status_invalid_argument;
    }
    if (context->state != bissc_master_state_idle) {
        return status_fail;
    }

    context->request = *request;
    memset(&context->result, 0, sizeof(context->result));
    memset(&context->pending_result, 0, sizeof(context->pending_result));
    context->result.code = bissc_master_result_in_progress;
    context->result.requested_count = bissc_master_requested_count(context);
    if (request->type == bissc_master_request_command) {
        context->result.selected_ids = request->operation.command.slave_mask;
    }
    context->phase = BISSC_MASTER_PHASE_PREAMBLE;
    context->result_ready = false;
    context->tx_bit_count = 0U;
    context->rx_bit_count = 0U;
    context->operation_bit_count = 0U;
    context->zero_count = 0U;
    context->pending_valid = false;
    context->pending_finishes_operation = false;
    context->pending_kind = BISSC_MASTER_PENDING_NONE;
    context->returned_rw = 0U;
    context->response_start = false;
    context->start_wait_frames = 0U;
    context->state = bissc_master_state_active;

    return status_success;
}

bool bissc_master_is_busy(const bissc_master_context_t *context)
{
    return (context != NULL) && (context->state != bissc_master_state_idle);
}

bool bissc_master_is_complete(const bissc_master_context_t *context)
{
    return (context != NULL) && context->result_ready;
}

hpm_stat_t bissc_master_get_result(const bissc_master_context_t *context, bissc_master_result_t *result)
{
    if ((context == NULL) || (result == NULL)) {
        return status_invalid_argument;
    }
    if (!context->result_ready) {
        return status_fail;
    }

    *result = context->result;
    return status_success;
}

void bissc_master_abort(bissc_master_context_t *context)
{
    if ((context != NULL) && (context->state != bissc_master_state_idle)) {
        bissc_master_enter_flush(context, bissc_master_result_aborted);
    }
}

void bissc_master_report_transfer_error(bissc_master_context_t *context)
{
    if ((context != NULL) && (context->state != bissc_master_state_idle)) {
        if (context->state == bissc_master_state_flush_14_zero) {
            context->pending_result.code = bissc_master_result_transfer_error;
        } else {
            bissc_master_enter_flush(context, bissc_master_result_transfer_error);
        }
        context->pending_valid = false;
        context->pending_kind = BISSC_MASTER_PENDING_NONE;
        context->pending_finishes_operation = false;
        context->zero_count = 0U;
    }
}

void bissc_master_report_link_loss(bissc_master_context_t *context)
{
    if (context == NULL) {
        return;
    }
    bissc_master_report_transfer_error(context);
    if (context->state == bissc_master_state_idle) {
        /* Recovery is required even when the link failed between requests. */
        context->pending_result = context->result;
        context->state = bissc_master_state_flush_14_zero;
        context->zero_count = 0U;
    } else if (!context->result_ready) {
        context->result = context->pending_result;
        context->result_ready = true;
    }
}

void bissc_master_service_frame(bissc_master_context_t *context)
{
    bool cds;
    bool next_cdm = false;
    uint8_t next_pending_kind = BISSC_MASTER_PENDING_FLUSH;
    uint16_t next_operation_pos = 0U;

    if (context == NULL) {
        return;
    }

    cds = bissc_receive_completed_bit(context->sei, context->cds_data_idx);
    /* Complete the previous CDM transfer before choosing this frame's CDM. */
    if (context->pending_valid) {
        context->tx_bit_count++;
        switch (context->pending_kind) {
        case BISSC_MASTER_PENDING_FLUSH:
            if (!context->pending_bit) {
                context->zero_count++;
            } else {
                context->zero_count = 0U;
            }
            break;
        case BISSC_MASTER_PENDING_PREAMBLE:
            context->zero_count++;
            if (context->zero_count >= BISSC_CONTROL_ZERO_COUNT) {
                context->phase = BISSC_MASTER_PHASE_OPERATION;
                context->operation_bit_count = 0U;
            }
            break;
        case BISSC_MASTER_PENDING_OPERATION:
            bissc_master_parse_cds(context, context->pending_operation_pos, cds);
            context->rx_bit_count++;
            if ((context->state == bissc_master_state_active) && context->pending_finishes_operation) {
                bissc_master_enter_flush(context, bissc_master_result_success);
            }
            break;
        case BISSC_MASTER_PENDING_NONE:
        default:
            break;
        }
        context->pending_valid = false;
        context->pending_finishes_operation = false;
        context->pending_kind = BISSC_MASTER_PENDING_NONE;
    }

    switch (context->state) {
    case bissc_master_state_idle:
        bissc_send_next_cdm_bit(context->sei, context->cdm_data_idx, false);
        return;
    case bissc_master_state_flush_14_zero:
        if (context->zero_count >= BISSC_CONTROL_ZERO_COUNT) {
            context->state = bissc_master_state_idle;
            context->result = context->pending_result;
            context->result_ready = true;
            bissc_send_next_cdm_bit(context->sei, context->cdm_data_idx, false);
            return;
        }
        break;
    case bissc_master_state_active:
        switch (context->phase) {
        case BISSC_MASTER_PHASE_PREAMBLE:
            next_pending_kind = BISSC_MASTER_PENDING_PREAMBLE;
            break;
        case BISSC_MASTER_PHASE_OPERATION: {
            uint16_t pos = context->operation_bit_count;

            next_cdm = bissc_master_operation_bit(context, pos);
            next_pending_kind = BISSC_MASTER_PENDING_OPERATION;
            next_operation_pos = pos;
            if (context->request.type == bissc_master_request_command) {
                const bissc_master_command_request_t *command = &context->request.operation.command;
                context->pending_finishes_operation = ((command->slave_mask == 0U) && (pos == 17U)) || ((command->slave_mask != 0U) && (pos == 24U));
            }
            context->operation_bit_count++;
            break;
        }
        default:
            break;
        }
        break;
    default:
        break;
    }

    bissc_send_next_cdm_bit(context->sei, context->cdm_data_idx, next_cdm);
    context->pending_valid = true;
    context->pending_bit = next_cdm;
    context->pending_kind = next_pending_kind;
    context->pending_operation_pos = next_operation_pos;
}

static void bissc_bitmap_write(uint32_t bitmap[4], uint8_t address, bool value)
{
    uint8_t word = address >> 5U;
    uint32_t mask = 1UL << (address & 0x1FU);

    if (value) {
        bitmap[word] |= mask;
    } else {
        bitmap[word] &= ~mask;
    }
}

static bool bissc_bitmap_read(const uint32_t bitmap[4], uint8_t address)
{
    return (bitmap[address >> 5U] & (1UL << (address & 0x1FU))) != 0U;
}

void bissc_slave_register_memory_init(bissc_slave_register_memory_t *registers)
{
    if (registers != NULL) {
        memset(registers, 0, sizeof(*registers));
    }
}

void bissc_slave_register_set_access(bissc_slave_register_memory_t *registers, uint8_t address, bool implemented, bool readable, bool writable)
{
    if ((registers == NULL) || (address >= BISSC_SLAVE_REGISTER_SIZE)) {
        return;
    }

    bissc_bitmap_write(registers->implemented, address, implemented);
    bissc_bitmap_write(registers->readable, address, implemented && readable);
    bissc_bitmap_write(registers->writable, address, implemented && writable);
}

bool bissc_slave_register_can_read(const bissc_slave_register_memory_t *registers, uint8_t address)
{
    return (registers != NULL) && (address < BISSC_SLAVE_REGISTER_SIZE) && bissc_bitmap_read(registers->implemented, address) &&
           bissc_bitmap_read(registers->readable, address);
}

bool bissc_slave_register_can_write(const bissc_slave_register_memory_t *registers, uint8_t address)
{
    return (registers != NULL) && (address < BISSC_SLAVE_REGISTER_SIZE) && bissc_bitmap_read(registers->implemented, address) &&
           bissc_bitmap_read(registers->writable, address);
}

uint8_t bissc_slave_register_read(const bissc_slave_register_memory_t *registers, uint8_t address)
{
    return bissc_slave_register_can_read(registers, address) ? registers->memory[address] : 0U;
}

void bissc_slave_register_write(bissc_slave_register_memory_t *registers, uint8_t address, uint8_t value)
{
    if (bissc_slave_register_can_write(registers, address)) {
        registers->memory[address] = value;
    }
}

static void bissc_slave_clear_transaction(bissc_slave_context_t *context)
{
    context->state = bissc_slave_state_idle;
    context->phase = BISSC_SLAVE_PHASE_CONTROL_SELECT;
    context->bit_index = 0U;
    context->bit_count = 0U;
    context->address = 0U;
    context->shift = 0U;
    context->crc = 0U;
    context->received_crc = 0U;
    context->block_crc = 0U;
    context->block_index = 0U;
    context->rw = 0U;
    context->command = 0U;
    context->ids = 0U;
    context->byte_value = 0U;
    context->selected = false;
    context->sequential = false;
    context->access_valid = false;
    context->write_pending = false;
    context->address_crc_valid = false;
    context->block_crc_valid = false;
    context->response_start = false;
    context->ignore_frame = false;
}

void bissc_slave_reset(bissc_slave_context_t *context)
{
    if (context == NULL) {
        return;
    }

    bissc_slave_clear_transaction(context);
    context->zero_count = 0U;
    sei_set_data_value(context->sei, context->cdm_data_idx, 0U);
    sei_set_data_value(context->sei, context->cds_data_idx, 0U);
    sei_set_data_rewind(context->sei, context->cdm_data_idx);
    sei_set_data_rewind(context->sei, context->cds_data_idx);
}

hpm_stat_t bissc_slave_control_init(bissc_slave_context_t *context, SEI_Type *sei, uint8_t sei_ctrl, uint8_t cdm_data_idx, uint8_t cds_data_idx,
                                    uint8_t slave_id, bissc_slave_register_memory_t *registers)
{
    if ((context == NULL) || (sei == NULL) || (registers == NULL) || (slave_id >= 8U) || (cdm_data_idx < SEI_DAT_2) || (cdm_data_idx >= SEI_DATA_CONST_0) ||
        (cds_data_idx < SEI_DAT_2) || (cds_data_idx >= SEI_DATA_CONST_0) || (cdm_data_idx == cds_data_idx)) {
        return status_invalid_argument;
    }

    memset(context, 0, sizeof(*context));
    context->sei = sei;
    context->sei_ctrl = sei_ctrl;
    context->cdm_data_idx = cdm_data_idx;
    context->cds_data_idx = cds_data_idx;
    context->slave_id = slave_id;
    context->registers = registers;
    bissc_slave_reset(context);

    return status_success;
}

void bissc_slave_set_command_callback(bissc_slave_context_t *context, bissc_slave_command_callback_t callback, void *user_data)
{
    if (context != NULL) {
        context->command_callback = callback;
        context->command_user_data = user_data;
    }
}

static bool bissc_slave_access_valid(const bissc_slave_context_t *context)
{
    if (context->rw == 1U) {
        return bissc_slave_register_can_write(context->registers, context->address);
    }
    if (context->rw == 2U) {
        return bissc_slave_register_can_read(context->registers, context->address);
    }
    return false;
}

static bool bissc_slave_idl_bit(const bissc_slave_context_t *context, uint16_t pos)
{
    return (pos <= 7U) && (pos == context->slave_id);
}

static bool bissc_slave_register_response(const bissc_slave_context_t *context, uint16_t pos, bool cdm)
{
    if (!context->selected || !context->address_crc_valid) {
        return false;
    }
    if (pos == 16U) {
        return cdm;
    }
    if (pos == 17U) {
        uint8_t response_rw = context->rw;
        if (!context->access_valid) {
            response_rw ^= 0x01U;
        }
        return (response_rw & 0x01U) != 0U;
    }
    if (pos < 18U) {
        return false;
    }

    uint16_t relative = pos - 18U;
    uint8_t offset = (uint8_t)(relative % BISSC_REGISTER_BLOCK_BITS);

    if (offset == 0U) {
        return context->response_start;
    }
    if (offset <= 8U) {
        if (context->rw == 1U) {
            return cdm;
        }
        return ((context->byte_value >> (8U - offset)) & 1U) != 0U;
    }
    if (offset <= 12U) {
        uint8_t crc = bissc_control_crc4_bits(context->byte_value, 8U);
        if (context->rw == 1U) {
            return cdm;
        }
        return ((crc >> (12U - offset)) & 1U) != 0U;
    }

    return !context->access_valid || !context->block_crc_valid;
}

static bool bissc_slave_response_bit(const bissc_slave_context_t *context, uint16_t pos, bool cdm)
{
    if (bissc_slave_idl_bit(context, pos)) {
        return true;
    }
    if (context->phase == BISSC_SLAVE_PHASE_CONTROL_SELECT) {
        return false;
    }
    if (context->phase == BISSC_SLAVE_PHASE_COMMAND) {
        if ((pos >= 16U) && (pos <= 23U) && (context->ids != 0U) && context->response_start && !context->ignore_frame && context->selected &&
            context->address_crc_valid) {
            return (pos - 16U) == context->slave_id;
        }
        return false;
    }
    return bissc_slave_register_response(context, pos, cdm);
}

static void bissc_slave_parse_command(bissc_slave_context_t *context, uint16_t pos, bool cdm)
{
    if (context->ignore_frame) {
        return;
    }
    if ((pos >= 2U) && (pos <= 9U)) {
        if (cdm) {
            context->ids |= (uint8_t)(1U << (pos - 2U));
        }
    } else if ((pos >= 10U) && (pos <= 11U)) {
        context->command = (uint8_t)((context->command << 1U) | (cdm ? 1U : 0U));
    } else if ((pos >= 12U) && (pos <= 15U)) {
        context->received_crc = (uint8_t)((context->received_crc << 1U) | (cdm ? 1U : 0U));
        if (pos == 15U) {
            context->address_crc = bissc_command_crc(context->ids, context->command);
            context->address_crc_valid = context->received_crc == context->address_crc;
            context->selected = (context->ids == 0U) || ((context->ids & (1U << context->slave_id)) != 0U);
        }
    } else if (pos == BISSC_FRAME_SECOND_START_POS) {
        context->response_start = cdm;
        context->ignore_frame = !cdm;
    } else if ((pos == 17U) && (context->ids == 0U)) {
        if (cdm && context->response_start && context->selected && context->address_crc_valid && (context->command_callback != NULL)) {
            context->command_callback(context->command_user_data, context->command, true);
        }
        context->ignore_frame = true;
    } else if (pos == 24U) {
        if (cdm && context->response_start && context->selected && context->address_crc_valid && (context->command_callback != NULL)) {
            context->command_callback(context->command_user_data, context->command, false);
        }
        context->ignore_frame = true;
    }
}

static void bissc_slave_parse_register_block(bissc_slave_context_t *context, uint16_t pos, bool cdm)
{
    uint16_t relative = pos - BISSC_FRAME_REGISTER_DATA_POS;
    uint8_t offset = (uint8_t)(relative % BISSC_REGISTER_BLOCK_BITS);

    if (context->ignore_frame || !context->selected || !context->address_crc_valid) {
        return;
    }
    if (offset == 0U) {
        if (!cdm) {
            context->ignore_frame = true;
            return;
        }
        context->sequential = context->block_index > 0U;
        context->access_valid = (!context->sequential || (context->address != 0x40U)) && bissc_slave_access_valid(context);
        context->response_start = cdm && context->selected && context->address_crc_valid;
        context->byte_value = (context->access_valid && (context->rw == 2U)) ? bissc_slave_register_read(context->registers, context->address) : 0U;
        context->received_crc = 0U;
        context->block_crc_valid = false;
        context->write_pending = context->access_valid && (context->rw == 1U);
        return;
    }
    if (offset <= 8U) {
        if (context->rw == 1U) {
            context->byte_value = (uint8_t)((context->byte_value << 1U) | (cdm ? 1U : 0U));
        }
        return;
    }
    if (offset <= 12U) {
        if (context->rw == 1U) {
            context->received_crc = (uint8_t)((context->received_crc << 1U) | (cdm ? 1U : 0U));
            if (offset == 12U) {
                context->block_crc = bissc_control_crc4_bits(context->byte_value, 8U);
                context->block_crc_valid = context->received_crc == context->block_crc;
            }
        } else {
            context->block_crc_valid = true;
        }
        return;
    }

    bool valid_stop = ((context->rw == 2U) || !cdm) ? true : false;
    if (context->write_pending && context->block_crc_valid && valid_stop) {
        bissc_slave_register_write(context->registers, context->address, context->byte_value);
    }
    if (context->access_valid && context->block_crc_valid && valid_stop) {
        context->address++;
        context->access_valid = (context->address != 0x40U) && bissc_slave_access_valid(context);
    } else {
        context->access_valid = false;
    }
    context->ignore_frame = !context->access_valid;
    context->write_pending = false;
    context->block_index++;
}

static void bissc_slave_parse_register(bissc_slave_context_t *context, uint16_t pos, bool cdm)
{
    if ((pos >= 2U) && (pos <= 4U)) {
        context->shift = (uint8_t)((context->shift << 1U) | (cdm ? 1U : 0U));
    } else if ((pos >= 5U) && (pos <= 11U)) {
        context->address = (uint8_t)((context->address << 1U) | (cdm ? 1U : 0U));
    } else if ((pos >= 12U) && (pos <= 15U)) {
        context->received_crc = (uint8_t)((context->received_crc << 1U) | (cdm ? 1U : 0U));
        if (pos == 15U) {
            context->address_crc = bissc_register_address_crc(context->shift, context->address);
            context->address_crc_valid = (context->received_crc == context->address_crc) && (context->shift == context->slave_id);
            context->selected = context->shift == context->slave_id;
        }
    } else if (pos == BISSC_FRAME_REGISTER_R_POS) {
        context->rw = cdm ? 2U : 0U;
    } else if (pos == BISSC_FRAME_REGISTER_W_POS) {
        context->rw |= cdm ? 1U : 0U;
        context->access_valid = context->selected && context->address_crc_valid && bissc_slave_access_valid(context);
        context->ignore_frame = !context->access_valid;
    } else if (pos >= BISSC_FRAME_REGISTER_DATA_POS) {
        bissc_slave_parse_register_block(context, pos, cdm);
    }
}

void bissc_slave_service_frame(bissc_slave_context_t *context)
{
    bool cdm;
    bool ready_for_start;
    uint16_t pos;

    if (context == NULL) {
        return;
    }

    cdm = bissc_receive_completed_cdm_bit(context->sei, context->cdm_data_idx);
    ready_for_start = context->zero_count >= BISSC_CONTROL_ZERO_COUNT;

    if (cdm) {
        context->zero_count = 0U;
    } else if (context->zero_count < BISSC_CONTROL_ZERO_COUNT) {
        context->zero_count++;
    }

    if (!cdm && (context->zero_count >= BISSC_CONTROL_ZERO_COUNT)) {
        bissc_slave_clear_transaction(context);
        context->zero_count = BISSC_CONTROL_ZERO_COUNT;
        bissc_send_next_bit(context->sei, context->cds_data_idx, false);
        return;
    }

    if (context->state == bissc_slave_state_idle) {
        if (!cdm || !ready_for_start) {
            bissc_send_next_bit(context->sei, context->cds_data_idx, false);
            return;
        }

        context->state = bissc_slave_state_active;
        context->bit_count = 0U;
        context->phase = BISSC_SLAVE_PHASE_CONTROL_SELECT;
        context->shift = 0U;
        context->address = 0U;
        context->received_crc = 0U;
    }

    pos = context->bit_count;
    if (pos == BISSC_FRAME_CTS_POS) {
        context->phase = cdm ? BISSC_SLAVE_PHASE_REGISTER : BISSC_SLAVE_PHASE_COMMAND;
    } else {
        switch (context->phase) {
        case BISSC_SLAVE_PHASE_COMMAND:
            bissc_slave_parse_command(context, pos, cdm);
            break;
        case BISSC_SLAVE_PHASE_REGISTER:
            bissc_slave_parse_register(context, pos, cdm);
            break;
        case BISSC_SLAVE_PHASE_CONTROL_SELECT:
        default:
            break;
        }
    }

    context->bit_count++;
    bissc_send_next_bit(context->sei, context->cds_data_idx, bissc_slave_response_bit(context, pos, cdm));
}
