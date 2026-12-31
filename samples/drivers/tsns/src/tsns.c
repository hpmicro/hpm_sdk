/*
 * Copyright (c) 2022,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include <stdio.h>
#include "board.h"
#include "hpm_debug_console.h"
#include "hpm_tsns_drv.h"
#include "hpm_otp_drv.h"

#ifndef TEST_TSNS
#define TEST_TSNS HPM_TSNS
#endif

#ifndef VERBOSE
#define VERBOSE 0
#endif

#define SHOW_TEMP_PERIOD 1000
#define TSNS_CAL_POLL_MS 10
#define TSNS_CAL_VALIDITY_MS 100U
#define TSNS_CAL_VALID_TIMEOUT_MS (10U * TSNS_CAL_VALIDITY_MS)
#define TSNS_CAL_AGE_TIMEOUT_MS (3U * TSNS_CAL_VALIDITY_MS)

#if VERBOSE
#define DEBUG_INFO printf
#else
#define DEBUG_INFO(x, ...)
#endif

#define OTP_SHADOW_TSNS (21U)
#define OTP_SHADOW_TSNS_BASE_MASK ((1 << 12) - 1)
#define OTP_SHADOW_TSNS_BASE_EN_MASK (1 << 24)
#define OTP_TSNS_25C_BASE (0xaa2U)
#define OTP_TSNS_RATIO (0x870 << 12)

static bool wait_temperature_valid(uint32_t timeout_ms)
{
    uint32_t elapsed;

    for (elapsed = 0; elapsed < timeout_ms; elapsed += TSNS_CAL_POLL_MS) {
        if (tsns_temperature_is_valid(TEST_TSNS)) {
            return true;
        }
        board_delay_ms(TSNS_CAL_POLL_MS);
    }
    return tsns_temperature_is_valid(TEST_TSNS);
}

static bool wait_age_refresh(uint32_t timeout_ms)
{
    uint32_t age_prev;
    uint32_t age_now;
    uint32_t elapsed;

    age_prev = tsns_get_temp_age(TEST_TSNS);
    for (elapsed = 0; elapsed < timeout_ms; elapsed += TSNS_CAL_POLL_MS) {
        board_delay_ms(TSNS_CAL_POLL_MS);
        age_now = tsns_get_temp_age(TEST_TSNS);
        if (age_now < age_prev) {
            return true;
        }
        age_prev = age_now;
    }
    return false;
}

static void read_temperature(float *temp, uint32_t *raw)
{
    int32_t t_raw;

    if ((temp == NULL) && (raw == NULL)) {
        return;
    }
    t_raw = tsns_get_current_temp_in_raw(TEST_TSNS);
    if (temp != NULL) {
        *temp = (float)t_raw / (float)TSNS_TEMP_SCALE;
    }
    if (raw != NULL) {
        *raw = (uint32_t)t_raw;
    }
}

static hpm_stat_t calibrate_tsns(void)
{
    float temp;
    uint32_t i;
    uint32_t shadow;
    hpm_stat_t stat;

    shadow = otp_read_from_shadow(OTP_SHADOW_TSNS);
    i = shadow & OTP_SHADOW_TSNS_BASE_MASK;
    if (i) {
        /* assume calibrated already */
        return status_success;
    }

    i = OTP_TSNS_25C_BASE;
    /* before: T uses default b when shadow BASE_EN=0; i is local seed not shadow */
    if (!wait_temperature_valid(TSNS_CAL_VALID_TIMEOUT_MS)) {
        printf("before calibration: wait VALID timeout\n");
        return status_timeout;
    }
    read_temperature(&temp, NULL);
    printf("before calibration: temp %.1f, shadow 0x%x, seed 0x%x\n", temp, shadow, i);
    printf("calibration starts\n");
    while (1) {
        printf(".");
        read_temperature(&temp, NULL);
        if (temp > 25.1f) {
            DEBUG_INFO("%.1f too high: ", temp);
            i -= 1U;
        } else if (temp < 24.9f) {
            DEBUG_INFO("%.1f too low: ", temp);
            i += 1U;
        } else {
            break;
        }
        stat = otp_write_shadow_register(OTP_SHADOW_TSNS,
                                         OTP_SHADOW_TSNS_BASE_EN_MASK
                                         | OTP_TSNS_RATIO
                                         | (i & OTP_SHADOW_TSNS_BASE_MASK));
        if (stat != status_success) {
            printf("\ncalibration: write shadow failed\n");
            return stat;
        }
        DEBUG_INFO("set new offset: 0x%X\n", i);
        if (!wait_age_refresh(TSNS_CAL_AGE_TIMEOUT_MS)) {
            printf("\ncalibration: wait AGE timeout\n");
            return status_timeout;
        }
    }
    printf("\ncalibration done\n");
    read_temperature(&temp, NULL);
    printf("after calibration: temp %.1f, read from shadow 0x%x\n",
           temp, otp_read_from_shadow(OTP_SHADOW_TSNS));
    return status_success;
}

void show_temperature(void)
{
    float temp;
    uint32_t raw;

    read_temperature(&temp, &raw);
    printf("current temperature %.1f (0x%x)\n", temp, raw);
}

int main(void)
{
    hpm_stat_t stat;

    board_init();

#if !defined(__ICCRISCV__) || (defined(_DLIB_FILE_DESCRIPTOR) && (_DLIB_FILE_DESCRIPTOR == 1))
    /* disable printf buffering for stdout */
    setbuf(stdout, NULL);
#endif

    clock_add_to_group(clock_tsns, 0);
    stat = tsns_start_continuous_mode(TEST_TSNS, TSNS_CAL_VALIDITY_MS);
    if (stat != status_success) {
        printf("start continuous mode failed\n");
        return (int)stat;
    }

    stat = calibrate_tsns();
    if (stat != status_success) {
        printf("calibration failed\n");
        return (int)stat;
    }

    while (1) {
        board_delay_ms(SHOW_TEMP_PERIOD);
        show_temperature();
    }
    return 0;
}
