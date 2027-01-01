/* SPDX-License-Identifier: GPL-3.0-only */
/* The curve engine: log2, 2^x and tanh for the sound's inner loops, as short cubics read from tables.
 * No divide, no search, no range split: one path for every sample, so the time never depends on the sound.
 * A float's own bits say which cell it is in. ce_init() (mixer.c, with the tables) makes them from fastmath.h before any sound. */
#pragma once
#include <stdint.h>
#include "fastmath.h"

#define CE_TN 128                                   /* tanh: cells of 1/16 up to 8, then flat */
extern float ce_lg[16][4], ce_ex[16][4];
extern const float ce_th[CE_TN + 1][4];
void ce_init(void);

static inline float ce_cub(const float *c, float f) { return c[0] + f * (c[1] + f * (c[2] + f * c[3])); }

/* log2 x, for x >= 2^-126 */
static inline float ce_log2(float x)
{
    fm_bits_t b, m;
    b.f = x;
    m.u = (b.u & 0x7FFFFu) | 0x3F800000u;               /* 1 + where in its cell, a sixteenth of it */
    return (float)((b.i >> 23) - 127) + ce_cub(ce_lg[b.u >> 19 & 15u], m.f - 1.0f);
}
/* 2^x, for -126 <= x < 127 */
static inline float ce_exp2(float x)
{
    const float t = x * 16.0f;
    fm_bits_t b;
    int32_t i;
    b.f = t;
    i = (int32_t)t + (b.i >> 31);                        /* (down, below 0 too; a whole number gives f = 1: the same) */
    b.f = ce_cub(ce_ex[i & 15], t - (float)i);
    b.i += (i >> 4) << 23;
    return b.f;
}
static inline float ce_tanh(float x)
{
    fm_bits_t b, a;
    float t;
    int32_t i;
    b.f = x;
    a.u = b.u & 0x7FFFFFFFu;
    t = a.f * 16.0f;
    i = (int32_t)t;
    if (i > CE_TN)
        i = CE_TN;
    i = FM_IDX(i, CE_TN);
    a.f = ce_cub(ce_th[i], t - (float)i);
    a.u |= b.u & 0x80000000u;
    return a.f;
}

/* The same curves as parabolas (mixer.c, from curve_q.h), for the loops that run for every sample of the compressors, the distortions
 * and DRIVE: fewer sums, at most 110 dB below full level off (log2 and 2^x: that much of the gain) */
#define CE_QN 112                                   /* tanh: cells of 1/16 up to 7, then flat */
extern float ce_lq[16][4], ce_xq[16][4], ce_tq[CE_QN + 1][4];   /* in RAM: read from the flash, they and the drums' samples push each
                                                     * other out of what is left of its data cache, some 70 lines in a hit's block */
static inline float ce_par(const float *c, float x) { return c[0] + x * (c[1] + x * c[2]); }
static inline float ce_qlog2(float x)
{
    fm_bits_t b, m;
    b.f = x;
    m.u = (b.u & 0x7FFFFFu) | 0x3F800000u;
    return (float)((b.i >> 23) - 127) + ce_par(ce_lq[b.u >> 19 & 15u], m.f);
}
static inline float ce_qexp2(float x)                /* for x <= 0 */
{
    const float t = x * 16.0f;
    const int32_t i = (int32_t)t - 1;
    fm_bits_t b;
    b.f = ce_par(ce_xq[i & 15], t - (float)i);
    b.i += (i >> 4) << 23;
    return b.f;
}
static inline float ce_qtanh(float t)                /* of t / 16 */
{
    fm_bits_t b, a;
    int32_t i;
    b.f = t;
    a.u = b.u & 0x7FFFFFFFu;
    i = a.f < (float)CE_QN ? (int32_t)a.f : CE_QN;
    a.f = ce_par(ce_tq[i], a.f);
    a.u |= b.u & 0x80000000u;
    return a.f;
}
