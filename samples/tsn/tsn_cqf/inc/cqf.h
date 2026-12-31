/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#ifndef CQF_H
#define CQF_H

/* Includes ------------------------------------------------------------------*/
#include "board.h"
#include "hpm_tsw_drv.h"
#include "tsw_phy_common.h"

/* Exported Macros------------------------------------------------------------*/
#define TSW_MAC_LEN (6U)
#define TSW_APP_TIMER_INTERVAL (1000) /* 1000 ms*/

/* QCH channel and input queue configuration */
#ifndef APP_CQF_CHANNEL
#define APP_CQF_CHANNEL (0U)
#endif

#ifndef APP_CQF_INPUT_QUEUE
#define APP_CQF_INPUT_QUEUE (0U)
#endif

#ifndef APP_CQF_QUEUE_MASK
#define APP_CQF_QUEUE_MASK (1U << APP_CQF_INPUT_QUEUE)
#endif

/* QCH phase line and store queue pair configuration */
#ifndef APP_CQF_PHASE_LINE
#define APP_CQF_PHASE_LINE (0U)
#endif

#ifndef APP_CQF_BUFFER_NUM
#define APP_CQF_BUFFER_NUM (0U)
#endif

/* Reference stream queue */
#ifndef APP_CQF_REF_QUEUE
#define APP_CQF_REF_QUEUE (2U)
#endif

/* Stream identifiers carried in the Ethernet padding */
#ifndef APP_CQF_STREAM_ID
#define APP_CQF_STREAM_ID (0U)
#endif

#ifndef APP_CQF_REF_STREAM_ID
#define APP_CQF_REF_STREAM_ID (2U)
#endif

#if APP_CQF_BUFFER_NUM >= (TSW_QCH_BUFFER_COUNT - 1U)
#error APP_CQF_BUFFER_NUM must select a valid adjacent queue pair
#endif

#if APP_CQF_INPUT_QUEUE >= TSW_SOC_SHAP_MAX_QUEUES
#error APP_CQF_INPUT_QUEUE is out of range
#elif (APP_CQF_QUEUE_MASK & (1U << APP_CQF_INPUT_QUEUE)) == 0U
#error APP_CQF_INPUT_QUEUE must be included in APP_CQF_QUEUE_MASK
#endif

#if APP_CQF_REF_QUEUE >= TSW_SOC_SHAP_MAX_QUEUES
#error APP_CQF_REF_QUEUE is out of range
#endif

/* TAS timing configuration */
#ifndef APP_CQF_ENTRY_INTERVAL_NS
#define APP_CQF_ENTRY_INTERVAL_NS (10000000UL) /* 10ms */
#endif

#ifndef APP_CQF_ENTRY0_NS
#define APP_CQF_ENTRY0_NS APP_CQF_ENTRY_INTERVAL_NS
#endif

#ifndef APP_CQF_ENTRY1_NS
#define APP_CQF_ENTRY1_NS APP_CQF_ENTRY_INTERVAL_NS
#endif

#ifndef APP_CQF_BASE_TIME_SEC
#define APP_CQF_BASE_TIME_SEC (3U)
#endif

#ifndef APP_CQF_MAX_SDU_TICKS
#define APP_CQF_MAX_SDU_TICKS (200U)
#endif

#ifndef APP_CQF_SEND_INTERVAL_US
#define APP_CQF_SEND_INTERVAL_US (1000U)
#endif

/* Ethernet frame length without FCS */
#define APP_CQF_FRAME_LEN (60U)
#define APP_CQF_ETHER_TYPE (0x0806U)
#define APP_CQF_ENTRY_COUNT (2U)
#define APP_CQF_STATUS_PERIOD (1000000U / APP_CQF_SEND_INTERVAL_US)

/* Exported Variables ------------------------------------------------------*/
extern uint8_t mac[];
extern uint8_t send_buff[][TSW_SEND_BUFF_LEN];
extern uint8_t recv_buff[][TSW_RECV_BUFF_LEN];

#endif /* CQF_H */
