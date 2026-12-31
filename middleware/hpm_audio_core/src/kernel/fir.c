/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "fir.h"

#include <string.h>

static uint16_t ring_back(uint16_t pos, uint16_t length, uint16_t delay)
{
    uint16_t index = (uint16_t)(pos + length - 1U - delay);
    if (index >= length) {
        index = (uint16_t)(index - length);
    }
    return index;
}

void hpm_fir_halfband_up_reset(hpm_fir_halfband_up_state_t *state)
{
    memset(state, 0, sizeof(*state));
}

void hpm_fir_halfband_down_reset(hpm_fir_halfband_down_state_t *state)
{
    memset(state, 0, sizeof(*state));
}

void hpm_fir_halfband_upsample2(hpm_fir_halfband_up_state_t *state, const hpm_fir_halfband_desc_t *desc, float input, float *even, float *odd)
{
    uint16_t phase_count = (uint16_t)(2U * desc->side_count);
    uint16_t current = state->pos;
    uint16_t i;
    float side_sum = 0.0f;

    state->history[current] = input;
    for (i = 0U; i < desc->side_count; ++i) {
        uint16_t left_delay = i;
        uint16_t right_delay = (uint16_t)(phase_count - 1U - i);
        uint16_t left = (current >= left_delay) ? (uint16_t)(current - left_delay) : (uint16_t)(current + phase_count - left_delay);
        uint16_t right = (current >= right_delay) ? (uint16_t)(current - right_delay) : (uint16_t)(current + phase_count - right_delay);
        side_sum += desc->side[i] * (state->history[left] + state->history[right]);
    }

    {
        uint16_t center_delay = (uint16_t)(phase_count / 2U);
        uint16_t center = (current >= center_delay) ? (uint16_t)(current - center_delay) : (uint16_t)(current + phase_count - center_delay);
        *even = 2.0f * desc->center * state->history[center];
    }
    *odd = 2.0f * side_sum;

    current++;
    if (current == phase_count) {
        current = 0U;
    }
    state->pos = current;
}

float hpm_fir_halfband_downsample2(hpm_fir_halfband_down_state_t *state, const hpm_fir_halfband_desc_t *desc, float even, float odd)
{
    uint16_t length = (uint16_t)(4U * desc->side_count + 1U);
    uint16_t i;
    float output;

    state->history[state->pos] = even;
    state->pos++;
    if (state->pos == length) {
        state->pos = 0U;
    }
    state->history[state->pos] = odd;
    state->pos++;
    if (state->pos == length) {
        state->pos = 0U;
    }

    output = desc->center * state->history[ring_back(state->pos, length, (uint16_t)(length / 2U))];
    for (i = 0U; i < desc->side_count; ++i) {
        uint16_t left_delay = (uint16_t)(1U + 2U * i);
        uint16_t right_delay = (uint16_t)(length - 2U - 2U * i);
        output += desc->side[i] * (state->history[ring_back(state->pos, length, left_delay)] + state->history[ring_back(state->pos, length, right_delay)]);
    }
    return output;
}
