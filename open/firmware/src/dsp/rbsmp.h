/* SPDX-License-Identifier: GPL-3.0-only */
/* ReBirth's drum samples, packed (tools/rbpack.c packs them, tools/gen_rb_samples.py makes the C data):
 * a forward adaptive predictive code of 0..5 bits a sample, at 44.1, 22, 11 or 5.5 kHz as the sound needs.
 *
 * A sample is a run of blocks. A block: two bytes (bits 0-2 the bits per code B, 3-8 the step's index,
 * 9-15 the predictor's), then 64 codes of B bits, the low bits first (8 B bytes). A decoded sample is the
 * predictor over the last eight plus (2 code - 2^B + 1) step / 2. B = 7 is no block: its second byte is
 * the new rate (time step 1 << rate), one step slower than before, from a time that is a multiple of 512.
 * The slow rates are brought back to 44.1 kHz by a 12-tap interpolator. All in integers: the packer runs
 * this same code, so what it measured is what the device plays. */
#pragma once
#include <stdint.h>

#define RBS_ORD 8                 /* predictor taps */
#define RBS_NB 64                 /* decoded samples in a block */
#define RBS_NP 128                /* predictors */
#define RBS_NST 64                /* steps */
#define RBS_NT 12                 /* interpolator taps */
#define RBS_H 28                  /* decoded samples kept between calls */
#define RBS_MAX 96                /* most samples a call can read */

typedef struct {
    const uint8_t *p;             /* the next byte of the stream */
    uint32_t acc;                 /* bits read and not used yet */
    int16_t h[RBS_H];             /* the last decoded samples, the newest last */
    int16_t step;
    uint8_t nacc, bits, pred, rate;
    uint8_t left;                 /* codes left in the block */
    uint8_t ahead;                /* decoded samples from the one at (or just before) the read position on */
    uint8_t ph;                   /* the read position's phase in a decoded sample's time, 0 .. (1 << rate) - 1 */
} rbs_dec_t;

static inline void rbs_start(rbs_dec_t *d, const uint8_t *stream)
{
    int i;
    d->p = stream;
    d->acc = 0;
    d->nacc = d->bits = d->pred = d->rate = d->left = d->ahead = d->ph = 0;
    d->step = 0;
    for (i = 0; i < RBS_H; i++)
        d->h[i] = 0;
}

/* m more decoded samples behind w[at - 1] (w holds at least RBS_ORD before it) */
static inline __attribute__((always_inline)) void rbs_run(rbs_dec_t *d, const int16_t (*preds)[RBS_ORD], int16_t *w, int m)
{
    const int16_t *c = preds[d->pred];
    const int b = d->bits, top = (1 << b) - 1, step = d->step;
    const uint32_t mask = (uint32_t)top;
    const uint8_t *p = d->p;
    uint32_t acc = d->acc;
    int n = d->nacc, i;
    for (i = 0; i < m; i++, w++) {
        /* (sums wrap mod 2^32; the predictor's total always fits) */
        uint32_t a = 2048u + (uint32_t)(c[0] * w[-1]) + (uint32_t)(c[1] * w[-2]) + (uint32_t)(c[2] * w[-3])
                   + (uint32_t)(c[3] * w[-4]) + (uint32_t)(c[4] * w[-5]) + (uint32_t)(c[5] * w[-6])
                   + (uint32_t)(c[6] * w[-7]) + (uint32_t)(c[7] * w[-8]);
        int32_t v = (int32_t)a >> 12;
        if (b) {
            if (n < b) {
                acc |= (uint32_t)*p++ << n;
                n += 8;
            }
            v += ((2 * (int32_t)(acc & mask) - top) * step) >> 1;
            acc >>= b;
            n -= b;
        }
        *w = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
    d->p = p;
    d->acc = acc;
    d->nacc = (uint8_t)n;
}

/* the next n (<= RBS_MAX) samples at 44.1 kHz. The caller stops at the sample's length */
static inline void rbs_read(rbs_dec_t *d, const int16_t (*preds)[RBS_ORD], const int16_t *steps,
                            const int16_t (*taps)[RBS_NT], int16_t *out, int n)
{
    int16_t w[RBS_H + RBS_MAX + 2 * RBS_NT];
    int i, at = RBS_H;                                    /* w[at - 1]: the newest decoded */
    for (i = 0; i < RBS_H; i++)
        w[i] = d->h[i];
    while (n > 0) {
        int r = d->rate, look = r ? RBS_NT / 2 + 1 : 1, k, need;
        if (d->ahead < look) {                            /* decode what these n need, within the block */
            if (!d->left) {
                const uint8_t *p = d->p;
                int b = p[0] & 7;
                if (b == 7) {                             /* half the rate: every other sample is the new history */
                    int j;
                    d->p = p + 2;
                    d->rate = p[1];
                    d->ph = (uint8_t)(d->ph + ((d->ahead & 1u) << r));   /* (the block ends on an even time) */
                    d->ahead = (uint8_t)((d->ahead + 1) >> 1);
                    for (j = 1; j <= RBS_H / 2; j++)
                        w[at - j] = w[at - 2 * j];
                    for (; j <= RBS_H; j++)
                        w[at - j] = 0;
                    continue;
                }
                d->bits = (uint8_t)b;
                d->step = steps[(p[0] >> 3) | (p[1] & 1) << 5];
                d->pred = p[1] >> 1;
                d->left = RBS_NB;
                d->p = p + 2;
                d->acc = 0;
                d->nacc = 0;
            }
            need = ((d->ph + n - 1) >> r) + look - d->ahead;
            if (need > d->left)
                need = d->left;
            if (need > RBS_H + RBS_MAX + 2 * RBS_NT - at) {   /* room: the oldest go */
                for (i = 0; i < RBS_H; i++)
                    w[i] = w[at - RBS_H + i];
                at = RBS_H;
            }
            rbs_run(d, preds, w + at, need);
            at += need;
            d->left = (uint8_t)(d->left - need);
            d->ahead = (uint8_t)(d->ahead + need);
            continue;
        }
        /* as many outputs as the decoded samples give */
        if (!r) {
            const int16_t *s = w + at - d->ahead;
            k = d->ahead < n ? d->ahead : n;
            for (i = 0; i < k; i++)
                *out++ = s[i];
            d->ahead = (uint8_t)(d->ahead - k);
            n -= k;
        } else {
            const int one = 1 << r, sh = 3 - r;
            int ph = d->ph, ah = d->ahead;
            const int16_t *s = w + at - ah;
            while (n > 0 && ah >= look) {
                if (!ph)
                    *out++ = s[0];
                else {
                    const int16_t *t = taps[ph << sh], *q = s - (RBS_NT / 2 - 1);
                    int32_t a = 8192;
                    a += t[0] * q[0] + t[1] * q[1] + t[2] * q[2] + t[3] * q[3] + t[4] * q[4] + t[5] * q[5]
                       + t[6] * q[6] + t[7] * q[7] + t[8] * q[8] + t[9] * q[9] + t[10] * q[10] + t[11] * q[11];
                    a >>= 14;
                    *out++ = (int16_t)(a > 32767 ? 32767 : a < -32768 ? -32768 : a);
                }
                if (++ph == one) {
                    ph = 0;
                    s++;
                    ah--;
                }
                n--;
            }
            d->ph = (uint8_t)ph;
            d->ahead = (uint8_t)ah;
        }
    }
    for (i = 0; i < RBS_H; i++)
        d->h[i] = w[at - RBS_H + i];
}
