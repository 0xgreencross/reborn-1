/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Glue between the groovebox engine and the FM-1 board. */
#ifndef GROOVE_FM1_H
#define GROOVE_FM1_H
#include <stdint.h>
#include "groove.h"

extern struct groove groove_state;
/* Latest 10-channel USB block (int16, interleaved), for the USB audio class. */
extern int16_t groove_usb_block[GROOVE_USB_CHANNELS * 128];
extern volatile uint32_t groove_usb_blocks;
/* Master output gain 0..128 (128 = unity), set from the volume knob. */
extern volatile unsigned groove_master_gain;

void groove_fm1_init(void);
/* Audio interrupt: fill 128 stereo frames of signed Q23. Returns 0. */
int groove_fm1_render(int32_t *out, unsigned frames);
#endif
