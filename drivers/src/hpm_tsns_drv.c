/*
 * Copyright (c) 2022,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include "hpm_tsns_drv.h"

static hpm_stat_t tsns_wait_bandgap(TSNS_Type *ptr)
{
    uint32_t age;
    uint32_t cycles;
    uint32_t timeout;

    age = tsns_get_temp_age(ptr);
    cycles = TSNS_BANDGAP_SETTLE_US * (TSNS_TIME_BASE_FREQ / 1000000UL);
    timeout = TSNS_BANDGAP_WAIT_TIMEOUT;
    while (timeout > 0U) {
        if ((tsns_get_temp_age(ptr) - age) >= cycles) {
            break;
        }
        timeout--;
    }
    if (timeout == 0U) {
        return status_timeout;
    }
    return status_success;
}

hpm_stat_t tsns_prepare_trigger_mode(TSNS_Type *ptr)
{
    tsns_enable_trigger_mode(ptr);
    tsns_enable(ptr);
    return tsns_wait_bandgap(ptr);
}

hpm_stat_t tsns_start_continuous_mode(TSNS_Type *ptr, uint32_t validity_ms)
{
    hpm_stat_t stat;

    tsns_enable(ptr);
    stat = tsns_wait_bandgap(ptr);
    if (stat != status_success) {
        return stat;
    }
    tsns_set_validity(ptr, tsns_validity_cycles_from_ms(validity_ms));
    tsns_enable_continuous_mode(ptr);
    return status_success;
}

void tsns_configure_low_limit_event(TSNS_Type *ptr, int32_t low, tsns_event_t e)
{
    switch (e) {
    case tsns_event_irq:
        tsns_set_irq_threshold_low(ptr, low);
        ptr->CONFIG |= TSNS_CONFIG_IRQ_EN_MASK | TSNS_CONFIG_COMPARE_MIN_EN_MASK;
        break;
    case tsns_event_reset:
        tsns_set_reset_threshold_low(ptr, low);
        ptr->CONFIG |= TSNS_CONFIG_RST_EN_MASK | TSNS_CONFIG_COMPARE_MIN_EN_MASK;
        break;
    default:
        assert(NULL);
    }
}

void tsns_configure_high_limit_event(TSNS_Type *ptr, int32_t high, tsns_event_t e)
{
    switch (e) {
    case tsns_event_irq:
        tsns_set_irq_threshold_high(ptr, high);
        ptr->CONFIG |= TSNS_CONFIG_IRQ_EN_MASK | TSNS_CONFIG_COMPARE_MAX_EN_MASK;
        break;
    case tsns_event_reset:
        tsns_set_reset_threshold_high(ptr, high);
        ptr->CONFIG |= TSNS_CONFIG_RST_EN_MASK | TSNS_CONFIG_COMPARE_MAX_EN_MASK;
        break;
    default:
        assert(NULL);
    }
}

void tsns_configure_limit_event(TSNS_Type *ptr, int32_t high, int32_t low, tsns_event_t e)
{
    assert(high > low);
    switch (e) {
    case tsns_event_irq:
        tsns_config_irq_threshold(ptr, high, low);
        ptr->CONFIG |= TSNS_CONFIG_IRQ_EN_MASK | TSNS_CONFIG_COMPARE_MAX_EN_MASK | TSNS_CONFIG_COMPARE_MIN_EN_MASK;
        break;
    case tsns_event_reset:
        tsns_config_reset_threshold(ptr, high, low);
        ptr->CONFIG |= TSNS_CONFIG_RST_EN_MASK | TSNS_CONFIG_COMPARE_MAX_EN_MASK | TSNS_CONFIG_COMPARE_MIN_EN_MASK;
        break;
    default:
        assert(NULL);
    }
}

