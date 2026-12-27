/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#include "groove_fm1.h"
#include "fm1.h"
#include "dsp.h"

struct groove groove_state;
int16_t groove_usb_block[GROOVE_USB_CHANNELS * 128] __attribute__((aligned(4)));
volatile uint32_t groove_usb_blocks;
volatile unsigned groove_master_gain = 96;
static float mix[2 * 128];
static uint8_t ready;

void groove_fm1_init(void)
{
    groove_init(&groove_state, 44100.0f);
    groove_demo(&groove_state);
    ready = 1;
}

FM1_AUDIO_CODE int groove_fm1_render(int32_t *out, unsigned frames)
{
    if (!ready || frames != 128) {
        for (unsigned i = 0; i < 2 * 128; ++i) out[i] = 0;
        return 0;
    }
    groove_render(&groove_state, mix, groove_usb_block, 128);
    ++groove_usb_blocks;
    const float scale = 8388607.0f;
    for (unsigned i = 0; i < 2 * 128; ++i) {
        float x = g_clamp(mix[i], -1.0f, 1.0f) * scale;
        out[i] = (int32_t)x;
    }
    return 0;
}
