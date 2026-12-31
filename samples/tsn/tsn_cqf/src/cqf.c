/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

/*---------------------------------------------------------------------*
 * Includes
 *---------------------------------------------------------------------*/
#include "cqf.h"

typedef struct {
    uint8_t queue;  /* TX header queue */
    uint8_t stream; /* stream id carried in the padding */
    uint32_t seq;    /* sequence number carried in the padding */
} cqf_frame_t;

uint8_t mac[] = {0x98, 0x2c, 0xbc, 0xb1, 0x9f, 0x17};
ATTR_PLACE_AT_NONCACHEABLE_BSS_WITH_ALIGNMENT(TSW_SOC_DATA_BUS_WIDTH) uint8_t send_buff[TSW_SEND_DESC_COUNT][TSW_SEND_BUFF_LEN];
ATTR_PLACE_AT_NONCACHEABLE_BSS_WITH_ALIGNMENT(TSW_SOC_DATA_BUS_WIDTH) uint8_t recv_buff[TSW_RECV_DESC_COUNT][TSW_RECV_BUFF_LEN];

tsw_tas_controllist_entry_t entry[APP_CQF_ENTRY_COUNT];

/*---------------------------------------------------------------------*
 * Initialization
 *---------------------------------------------------------------------*/
hpm_stat_t tsw_init(TSW_Type *ptr)
{
    tsw_dma_config_t config;
    hpm_enet_phy_bd_info_t bd_info;

    board_tsw_phy_get_bd_info(&bd_info);

    /* Disable all MACs(TX/RX) */
    tsw_ep_disable_all_mac_ctrl(ptr, tsw_mac_type_emac);

    /* Set Mac Address */
    tsw_ep_set_mac_addr(ptr, BOARD_TSW_PORT, mac, true);

    /* Set MAC Mode: GMII, CLKSEL: refclk */
    tsw_ep_set_mac_mode(ptr, bd_info.port,
                        bd_info.if_type == HPM_ENET_PHY_INTERFACE_RGMII ?
                        tsw_mac_mode_gmii : tsw_mac_mode_mii);

    /* Enable all MACs(TX/RX) */
    tsw_ep_enable_all_mac_ctrl(ptr, tsw_mac_type_emac);

    /* Clear CAM */
    tsw_clear_cam(ptr);

    /* Wait for cam clearing completion */
    board_delay_ms(10);

    /* Enable VLAN-ID 1 at all ports */
    tsw_set_cam_vlan_port(ptr);

    /* Get the default DMA config */
    tsw_get_default_dma_config(&config);

    /* Initialize DMA for sending */
    tsw_init_send(ptr, &config);

    /* Initialize DMA for receiving */
    tsw_init_recv(ptr, &config);

    for (uint8_t i = 0; i < TSW_RECV_DESC_COUNT; i++) {
        tsw_commit_recv_desc(ptr, recv_buff[i], TSW_RECV_BUFF_LEN, i);
    }

    /* Initialize PHY */
    if (tsw_phy_init() == NULL) {
        printf("TSW phy init failed !\n");
        return status_fail;
    }

    printf("TSW phy init passed !\n");
    return status_success;
}

static void cqf_build(uint8_t index, const cqf_frame_t *frame_config)
{
    uint8_t *buff;
    uint8_t *frame;

    buff = send_buff[index];
    frame = buff + TSW_SOC_SWITCH_HEADER_LEN;

    /* Build an ARP request */
    memset(buff, 0, TSW_SOC_SWITCH_HEADER_LEN + APP_CQF_FRAME_LEN);
    memset(frame, 0xff, TSW_MAC_LEN);
    memcpy(frame + TSW_MAC_LEN, mac, TSW_MAC_LEN);
    frame[12] = (uint8_t)(APP_CQF_ETHER_TYPE >> 8);
    frame[13] = (uint8_t)(APP_CQF_ETHER_TYPE & 0xffU);
    frame[14] = 0x00U;
    frame[15] = 0x01U;
    frame[16] = 0x08U;
    frame[17] = 0x00U;
    frame[18] = TSW_MAC_LEN;
    frame[19] = 0x04U;
    frame[20] = 0x00U;
    frame[21] = 0x01U;
    memcpy(frame + 22U, mac, TSW_MAC_LEN);
    frame[28] = 192U;
    frame[29] = 168U;
    frame[30] = 100U;
    frame[31] = 10U;
    frame[38] = 192U;
    frame[39] = 168U;
    frame[40] = 100U;
    frame[41] = 5U;

    /* Keep stream and sequence information in the Ethernet padding */
    frame[42] = 'C';
    frame[43] = 'Q';
    frame[44] = 'F';
    frame[45] = frame_config->stream;
    frame[46] = (uint8_t)(frame_config->seq >> 24);
    frame[47] = (uint8_t)(frame_config->seq >> 16);
    frame[48] = (uint8_t)(frame_config->seq >> 8);
    frame[49] = (uint8_t)frame_config->seq;

    tsw_set_tx_hdr_route((tx_hdr_desc_t *)buff, TSW_CPU_SEND_TO_PORT(BOARD_TSW_PORT), frame_config->queue, 0);
}

static void cqf_send(uint8_t *index, const cqf_frame_t *frame_config)
{
    cqf_build(*index, frame_config);
    tsw_send_frame(BOARD_TSW, send_buff[*index], TSW_SOC_SWITCH_HEADER_LEN + APP_CQF_FRAME_LEN, *index);
    *index = (*index + 1U) % TSW_SEND_DESC_COUNT;
}

static void cqf_print_config(const tsw_qch_config_t *qch_config)
{
    printf("QCH%u: queue_mask 0x%02x, phase_line %u, buffer_num %u\n",
           APP_CQF_CHANNEL, qch_config->queue_mask, qch_config->phase_line, qch_config->buffer_num);
    for (uint32_t i = 0; i < APP_CQF_ENTRY_COUNT; i++) {
        printf("TAS entry%u: state 0x%02x, tas_gpio 0x%02x, interval %u ns\n",
               i, entry[i].state, entry[i].tas_gpio, entry[i].interval);
    }
}

static void cqf_halt(hpm_stat_t stat)
{
    printf("CQF configuration failed: %d\n", stat);
    while (1) {
    }
}

/*---------------------------------------------------------------------*
 * Main
 *---------------------------------------------------------------------*/
int main(void)
{
    uint32_t seq;
    uint8_t index;
    uint8_t queue_a;
    uint8_t queue_b;
    hpm_stat_t stat;
    tsw_tas_config_t tas_config;
    tsw_qch_config_t qch_config;
    cqf_frame_t cqf_frame;
    cqf_frame_t ref_frame;

    seq = 0U;
    index = 0U;

    /* Initialize BSP */
    board_init();

    /* Initialize GPIOs */
    board_init_tsw_pins(BOARD_TSW);

    printf("This is a TSW demo: Cyclic Queuing and Forwarding\n");

    /* Start a board timer */
    board_timer_create(TSW_APP_TIMER_INTERVAL, tsw_phy_timer_isr);

    /* Set RTC increment */
    tsw_set_rtc_time_increment(BOARD_TSW, 10, 0);

    /* Get the default QCH config and apply the sample settings */
    tsw_qch_get_default_config(&qch_config);
    qch_config.queue_mask = APP_CQF_QUEUE_MASK;
    qch_config.phase_line = APP_CQF_PHASE_LINE;
    qch_config.buffer_num = APP_CQF_BUFFER_NUM;

    queue_a = qch_config.buffer_num;
    queue_b = qch_config.buffer_num + 1U;

    /* The two entries alternate the gates of the store queue pair, the reference queue stays open */
    entry[TSW_SHACL_ENT0].interval = APP_CQF_ENTRY0_NS;
    entry[TSW_SHACL_ENT0].op = tsw_shap_tas_aclist_op_set_gate_states;
    entry[TSW_SHACL_ENT0].state = (1U << queue_a) | (1U << APP_CQF_REF_QUEUE);
    entry[TSW_SHACL_ENT1].interval = APP_CQF_ENTRY1_NS;
    entry[TSW_SHACL_ENT1].op = tsw_shap_tas_aclist_op_set_gate_states;
    entry[TSW_SHACL_ENT1].state = (1U << queue_b) | (1U << APP_CQF_REF_QUEUE);

    tas_config.entry = entry;
    tas_config.entry_count = APP_CQF_ENTRY_COUNT;
    tas_config.cycle_time = APP_CQF_ENTRY0_NS + APP_CQF_ENTRY1_NS;
    tas_config.base_time_sec = APP_CQF_BASE_TIME_SEC;
    tas_config.base_time_ns = 0U;

    /* Initialize MAC and DMA */
    if (tsw_init(BOARD_TSW) != status_success) {
        cqf_halt(status_fail);
    }

    /* Keep QCH and TAS disabled while updating their related configuration */
    tsw_shap_disable_tas(BOARD_TSW, BOARD_TSW_PORT);
    stat = tsw_qch_disable_channel(BOARD_TSW, BOARD_TSW_PORT, APP_CQF_CHANNEL);
    if (stat != status_success) {
        cqf_halt(stat);
    }

    for (uint8_t i = 0; i < TSW_SOC_SHAP_MAX_QUEUES; i++) {
        tsw_shap_set_tas_max_sdu_ticks(BOARD_TSW, BOARD_TSW_PORT, i, APP_CQF_MAX_SDU_TICKS);
    }

    /* Apply the QCH phase before writing the QCH and TAS configurations */
    stat = tsw_qch_apply_phase(entry, APP_CQF_ENTRY_COUNT, &qch_config);
    if (stat == status_success) {
        stat = tsw_qch_set_config(BOARD_TSW, BOARD_TSW_PORT, APP_CQF_CHANNEL, &qch_config);
    }
    if (stat == status_success) {
        stat = tsw_shap_set_tas(BOARD_TSW, BOARD_TSW_PORT, &tas_config);
    }
    if (stat != status_success) {
        cqf_halt(stat);
    }

    /* Enable QCH after the TAS configuration becomes active */
    tsw_shap_enable_tas(BOARD_TSW, BOARD_TSW_PORT);
    while (tsw_shap_tas_is_cfg_pending(BOARD_TSW, BOARD_TSW_PORT)) {
        tsw_phy_poll();
    }

    stat = tsw_qch_enable_channel(BOARD_TSW, BOARD_TSW_PORT, APP_CQF_CHANNEL);
    if (stat != status_success) {
        cqf_halt(stat);
    }

    printf("CQF stream TQ%u, reference stream TQ%u, store pair TQ%u/TQ%u\n",
           APP_CQF_INPUT_QUEUE, APP_CQF_REF_QUEUE, queue_a, queue_b);
    printf("TAS cycle %lu ns, ARP frame %u bytes\n",
           (unsigned long)tas_config.cycle_time, APP_CQF_FRAME_LEN);
    cqf_print_config(&qch_config);

    cqf_frame.queue = APP_CQF_INPUT_QUEUE;
    cqf_frame.stream = APP_CQF_STREAM_ID;
    ref_frame.queue = APP_CQF_REF_QUEUE;
    ref_frame.stream = APP_CQF_REF_STREAM_ID;

    while (1) {
        tsw_phy_poll();

        /* MAC speed is set in the link-up callback */
        if (!tsw_phy_link_up_port(BOARD_TSW_PORT)) {
            board_delay_us(APP_CQF_SEND_INTERVAL_US);
            continue;
        }

        cqf_frame.seq = seq;
        cqf_send(&index, &cqf_frame);
        ref_frame.seq = seq;
        cqf_send(&index, &ref_frame);
        seq++;

        if ((seq % APP_CQF_STATUS_PERIOD) == 0U) {
            printf("seq %u\n", seq);
        }

        board_delay_us(APP_CQF_SEND_INTERVAL_US);
    }

    return 0;
}
