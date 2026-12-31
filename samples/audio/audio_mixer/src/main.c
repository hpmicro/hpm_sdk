/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <stdatomic.h>
#include <stdio.h>
#include "audio_loopback.h"
#include "audio_mixer_config.h"
#include "audio_mixer_bass.h"
#include "audio_mixer_telephone.h"
#include "audio_mixer_reverb.h"
#include "audio_mixer_clear_voice.h"
#include "audio_mixer_warm_voice.h"
#include "audio_mixer_bright_voice.h"
#include "audio_mixer_auto_volume.h"
#include "hpm_debug_console.h"
#include "hpm_audio.h"

enum {
    MIXER_BLOCK_WORDS = MIXER_BLOCK_FRAMES * HPM_AUDIO_STEREO,
    MIXER_FIFO_THRESHOLD = I2S_SOC_MAX_TX_FIFO_DEPTH / 2U,
    MIXER_NO_BLOCK = 2
};

static hpm_audio_context_t *context;
static uint64_t arena[MIXER_MEMORY_KIB * 1024U / sizeof(uint64_t)];
static hpm_sample_t scratch[2U * MIXER_BLOCK_WORDS] ATTR_ALIGN(8);
static int32_t blocks[2][MIXER_BLOCK_WORDS];
static atomic_uint pending_block = MIXER_NO_BLOCK;
static volatile uint32_t mixer_missed_blocks;
static volatile uint32_t mixer_processed_blocks;
static volatile uint32_t mixer_max_block_cycles;
static int32_t other_band[MIXER_BLOCK_WORDS];
/* Latest analysis for inspection in the debugger. */
static int8_t mixer_spectrum_db[HPM_PSA_MAX_BANDS];
static uint16_t mixer_spectrum_hz[HPM_PSA_MAX_BANDS];
static uint16_t mixer_spectrum_bands;
static uint32_t mixer_spectrum_updates;

static hpm_audio_status_t mixer_init(void)
{
    const hpm_audio_config_t config = {
        .format = { .sample_rate_hz = AUDIO_LOOPBACK_SAMPLE_RATE, .channels = HPM_AUDIO_STEREO, .pcm_format = HPM_AUDIO_PCM_S32 },
        .max_frame_count = MIXER_BLOCK_FRAMES,
        .enabled_features = mixer_preset.rev.enable ? HPM_AUDIO_FEATURE_REVERB : 0,
        .rev_max_lines = 4U * (1U + mixer_preset.rev.quality),
    };
    hpm_audio_memory_requirements_t req;
    hpm_audio_status_t st = hpm_audio_get_memory_requirements(&config, &req);
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    if (req.persistent_size > sizeof(arena) || req.scratch_size > sizeof(scratch)) {
        printf("Mixer needs %u persistent and %u scratch bytes\n", (unsigned int)req.persistent_size, (unsigned int)req.scratch_size);
        return HPM_AUDIO_STATUS_BUFFER_TOO_SMALL;
    }
    st = hpm_audio_init(&context, &config, arena, sizeof(arena));
    if (st != HPM_AUDIO_STATUS_OK) {
        return st;
    }
    st = hpm_audio_set_params(context, &mixer_preset);
    return st == HPM_AUDIO_STATUS_OK ? hpm_audio_reset(context) : st;
}

static hpm_audio_status_t mixer_select_preset(uint8_t key)
{
    hpm_audio_params_t params = mixer_preset;

    switch (key) {
    case 'b':
        params.dbe = mixer_bass;
        break;
    case 'c':
        params.eq_user = mixer_telephone;
        break;
    case 'd':
        params.cs = mixer_reverb;
        break;
    case 'e':
        params.ve = mixer_clear_voice;
        break;
    case 'f':
        params.eq_user = mixer_warm_voice;
        break;
    case 'g':
        params.eq_user = mixer_bright_voice;
        break;
    case 'h':
        params.avl = mixer_auto_volume;
        break;
    default:
        break;
    }
    return hpm_audio_set_params(context, &params);
}

static hpm_audio_status_t mixer_process_block(int32_t *pcm)
{
    hpm_audio_status_t st;
    if (mixer_preset.xo.enable) {
        int32_t *low = mixer_monitor_high_band ? other_band : pcm;
        int32_t *high = mixer_monitor_high_band ? pcm : other_band;
        st = hpm_audio_process_interleaved_bands(context, pcm, low, high, MIXER_BLOCK_FRAMES, scratch, sizeof(scratch));
    } else {
        st = hpm_audio_process_interleaved(context, pcm, pcm, MIXER_BLOCK_FRAMES, scratch, sizeof(scratch));
    }
    if (mixer_preset.psa.enable && st == HPM_AUDIO_STATUS_OK) {
        st = hpm_audio_get_spectrum_ex(context, mixer_spectrum_db, NULL, mixer_spectrum_hz, &mixer_spectrum_bands, &mixer_spectrum_updates);
    }
    return st;
}

/* Exchange codec words with one block while the foreground processes the other. */
SDK_DECLARE_EXT_ISR_M(BOARD_APP_I2S_IRQ, mixer_i2s_isr)
void mixer_i2s_isr(void)
{
    static unsigned int active;
    static unsigned int pos;
    static bool silence;
    uint32_t words = i2s_get_rx_line_fifo_level(BOARD_APP_I2S_BASE, BOARD_APP_I2S_RX_DATA_LINE);
    uint32_t room = I2S_SOC_MAX_TX_FIFO_DEPTH - i2s_get_tx_line_fifo_level(BOARD_APP_I2S_BASE, BOARD_APP_I2S_TX_DATA_LINE);
    if (words > room) {
        words = room;
    }
    /* Keep both channels together, including on a late interrupt. */
    for (uint32_t i = 0; i < (words & ~1U); ++i) {
        uint32_t in;
        i2s_receive_data(BOARD_APP_I2S_BASE, BOARD_APP_I2S_RX_DATA_LINE, &in);
        audio_loopback_write(silence ? 0U : (uint32_t)blocks[active][pos]);
        blocks[active][pos++] = (int32_t)in;
        if (pos == MIXER_BLOCK_WORDS) {
            pos = 0;
            silence = atomic_load_explicit(&pending_block, memory_order_acquire) != MIXER_NO_BLOCK;
            if (silence) {
                /* Drop this capture and emit silence until a processed block is ready. */
                ++mixer_missed_blocks;
            } else {
                atomic_store_explicit(&pending_block, active, memory_order_release);
                active ^= 1U;
            }
        }
    }
}

int main(void)
{
    uint8_t active_key = 'a';
    hpm_audio_status_t st;

    board_init();
    if (audio_loopback_init() != status_success) {
        return 1;
    }
    st = mixer_init();
    if (st != HPM_AUDIO_STATUS_OK) {
        printf("Mixer initialization failed (%d)\n", (int)st);
        return 1;
    }

    printf("Audio Mixer: %u Hz stereo\n", (unsigned int)AUDIO_LOOPBACK_SAMPLE_RATE);
    printf("a: Clean (default)  b: Bass  c: Telephone  d: Reverb\n");
    printf("e: Clear voice  f: Warm voice  g: Bright voice  h: Auto volume\n");
    /* The driver primes one stereo frame. Queue enough silence to reach the first RX interrupt. */
    for (unsigned int i = 0; i < MIXER_FIFO_THRESHOLD; ++i) {
        audio_loopback_write(0);
    }
    i2s_update_rx_fifo_threshold(BOARD_APP_I2S_BASE, MIXER_FIFO_THRESHOLD);
    i2s_enable_irq(BOARD_APP_I2S_BASE, i2s_rx_fifo_threshold_irq_mask);
    intc_m_enable_irq_with_priority(BOARD_APP_I2S_IRQ, 1);
    i2s_start(BOARD_APP_I2S_BASE);
    while (1) {
        unsigned int slot = atomic_load_explicit(&pending_block, memory_order_acquire);
        if (slot == MIXER_NO_BLOCK) {
            continue;
        }
        uint32_t start = read_csr(CSR_MCYCLE);
        st = mixer_process_block(blocks[slot]);
        uint32_t elapsed = (uint32_t)read_csr(CSR_MCYCLE) - start;
        if (st != HPM_AUDIO_STATUS_OK) {
            i2s_disable_irq(BOARD_APP_I2S_BASE, i2s_rx_fifo_threshold_irq_mask);
            i2s_stop(BOARD_APP_I2S_BASE);
            printf("Mixer processing failed (%d)\n", (int)st);
            return 1;
        }
        if (elapsed > mixer_max_block_cycles) {
            mixer_max_block_cycles = elapsed;
        }
        ++mixer_processed_blocks;
        atomic_store_explicit(&pending_block, MIXER_NO_BLOCK, memory_order_release);

        uint8_t key = console_try_receive_byte();
        if (key >= 'a' && key <= 'h') {
            if (key != active_key) {
                st = mixer_select_preset(key);
                if (st != HPM_AUDIO_STATUS_OK) {
                    i2s_stop(BOARD_APP_I2S_BASE);
                    printf("Mixer preset %c failed (%d)\n", key, (int)st);
                    return 1;
                }
                active_key = key;
            }
            printf("%c\n", key);
        }
    }
}
