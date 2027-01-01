/* SPDX-License-Identifier: GPL-3.0-only */
/* Turning a knob without a click. A processor whose setting has changed plays one sample with the old setting beside
 * the new one's: the difference is the step a listener would hear. dck_hit adds it to an offset that starts there and
 * eases to nothing (critically damped, flat at its start, so there is no corner either), and dck_run adds the offset
 * to what plays. The new setting works at once and nothing runs twice for longer than that sample; at rest it costs
 * one test and changes no bit. */
#pragma once
#include "fastmath.h"

typedef struct { float o, e; } dck_t;
#define DCK_A 0.99221794f                /* exp(-1/128): over in about 10 ms */
#define DCK_B 0.00775170f                /* DCK_A / 128 */

static inline void dck_hit(dck_t *d, float was, float now)
{
    float s = was - now;
    if (fm_fabsf(s) < 1e-7f)
        return;
    d->o += s;
    d->e += s;
}
/* (out of line, once per unit: it runs for 10 ms after a turn, and the code of every block has to fit the instruction
 * cache) */
__attribute__((noinline, unused)) static void dck_ease(dck_t *d, float *x, int n, int more)
{
    float o = d->o, e = d->e;
    int i;
    for (i = 0; i < n; i++) {
        x[i] += o;
        o = o * DCK_A + e * DCK_B;
        e *= DCK_A;
    }
    if (!more && fm_fabsf(o) + fm_fabsf(e) < 1e-5f)
        o = e = 0.0f;
    d->o = o;
    d->e = e;
}
/* more: the stretch goes on in the next call, and its end is looked at there (the same sound, whole or in pieces) */
static inline void dck_run_on(dck_t *d, float *x, int n, int more)
{
    if (d->o != 0.0f || d->e != 0.0f)
        dck_ease(d, x, n, more);
}
static inline void dck_run(dck_t *d, float *x, int n)
{
    dck_run_on(d, x, n, 0);
}

/* A knob that jumps goes there in a few strides, DCK_SEG samples apart, each eased as above: a filter's state then never
 * meets a setting far from the one it was made with. */
#define DCK_SEG 32
#define DCK_STRIDE 16
static inline int dck_stride(int now, int to)
{
    return to > now + DCK_STRIDE ? now + DCK_STRIDE : to < now - DCK_STRIDE ? now - DCK_STRIDE : to;
}
