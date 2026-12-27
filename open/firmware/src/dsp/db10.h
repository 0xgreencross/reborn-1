/* SPDX-License-Identifier: GPL-3.0-only */
/* Levels in tenths of a dB. A knob is 0..127, so one step of it can be 0.2 dB or more; a value shown in dB moves by
 * 0.1 all the same: beside the knob a small offset is kept, in tenths ("fine", 0 in projects that never had one). What
 * plays is the knob's own level where fine is 0, else exactly the tenths shown. These give a knob's level in tenths. */
#pragma once
#include "fastmath.h"

#define DB10_OFF (-10000)
static inline int db10_round(float db10) { return (int)(db10 < 0.0f ? db10 - 0.5f : db10 + 0.5f); }
static inline int db10_level(int pot)                /* a part's LEVEL: 100 = 0 dB, square law */
{
    return pot <= 0 ? DB10_OFF : db10_round(120.41200f * fm_log2f((float)pot * 0.01f));
}
static inline int db10_fader(int pot)                /* a strip's fader: the same up to 0 dB, then up to +10 */
{
    return pot <= 100 ? db10_level(pot) : db10_round((float)(pot - 100) * (100.0f / 27.0f));
}
static inline int db10_eq(int pot)                   /* the EQ's bands: 64 = flat, +-15 dB */
{
    return db10_round((float)(pot - 64) * (pot > 64 ? 150.0f / 63.0f : 150.0f / 64.0f));
}
static inline int db10_thresh(int pot) { return db10_round((float)pot * (480.0f / 127.0f) - 480.0f); }
static inline int db10_gain24(int pot) { return db10_round((float)pot * (240.0f / 127.0f)); }
