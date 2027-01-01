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
#include "../../hal/pi32_dsp.h"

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

/* (a plain loop: unrolled, this compiler makes hundreds of instructions of it, in the scarce fast memory) */
#ifdef __clang__
#define RBS_ROLLED _Pragma("clang loop unroll(disable)")
#else
#define RBS_ROLLED
#endif
typedef uint32_t __attribute__((may_alias)) rbs_two_t;
typedef char rbs_h_ok[RBS_H == 28 ? 1 : -1];
static __attribute__((noinline)) void rbs_copy_odd(int16_t *d, const int16_t *s)      /* (one of five: once, not at each place) */
{
#define RBS_4(k) d[k] = s[k]; d[k + 1] = s[k + 1]; d[k + 2] = s[k + 2]; d[k + 3] = s[k + 3];
    RBS_4(0) RBS_4(4) RBS_4(8) RBS_4(12) RBS_4(16) RBS_4(20) RBS_4(24)
#undef RBS_4
}
static __attribute__((noinline)) void rbs_copy(int16_t *d, const int16_t *s)      /* RBS_H of them, down; d: on a word */
{
    if (!((uintptr_t)s & 2u)) {
        rbs_two_t *a = (rbs_two_t *)(void *)d;
        const rbs_two_t *b = (const rbs_two_t *)(const void *)s;
#define RBS_2(k) a[k] = b[k]; a[k + 1] = b[k + 1];          /* (written out: a loop of words becomes a call) */
        RBS_2(0) RBS_2(2) RBS_2(4) RBS_2(6) RBS_2(8) RBS_2(10) RBS_2(12)
#undef RBS_2
        return;
    }
    rbs_copy_odd(d, s);
}
#define RBS_PAIR(lo, hi) (((uint32_t)(lo) & 0xffffu) | (uint32_t)(hi) << 16)
#define RBS_SUM(s) ((int32_t)((uint32_t)(s) + (uint32_t)((uint64_t)(s) >> 32)))
typedef uint32_t __attribute__((may_alias)) rbs_w_t;
typedef const uint32_t __attribute__((may_alias)) rbs_cw_t;
/* the predictor laid out for both places a pair can have, the two in turn: a sum waits a cycle for the one before it, so the
 * pair's two sums take turns */
static void rbs_lay(uint32_t *q, const int16_t *c, int step)
{
    q[0] = RBS_PAIR(c[7], c[6]);          /* (two words are loaded ahead, in turn) */
    q[1] = q[9] = RBS_PAIR(0, c[7]);
    q[2] = RBS_PAIR(c[5], c[4]);
    q[3] = RBS_PAIR(c[6], c[5]);
    q[4] = RBS_PAIR(c[3], c[2]);
    q[5] = RBS_PAIR(c[4], c[3]);
    q[6] = RBS_PAIR(c[1], c[0]);
    q[7] = RBS_PAIR(c[2], c[1]);
    q[8] = RBS_PAIR(c[0], step);                  /* (the last tap of the second, and the codes' step) */
}
/* m (even, 1 .. RBS_NB) more decoded samples behind w[-1]; w is on a word. The codes come first, two in a word and each where
 * its pair of samples will be, so the predictor's loop holds everything in registers. What isn't a multiple of the step (k) is in
 * the sum from the start (it fits: checked over all the samples) */
static __attribute__((noinline)) void rbs_run(rbs_dec_t *d, const int16_t *cs, int16_t *w0, int m)
{
    uint32_t q[10];
    rbs_w_t *w = (rbs_w_t *)(void *)w0;
    const int b = d->bits;
    const int32_t k = 2048 - (int32_t)((uint32_t)((((1 << b) - 1) * d->step + 1) >> 1) << 12);
    m >>= 1;
    {
        const uint32_t mask = (1u << b) - 1u, two = mask | mask << 16;
        const uint16_t __attribute__((may_alias)) *p = (const uint16_t __attribute__((may_alias)) *)(const void *)d->p;   /* (every stream and block is on an even address) */
        const int b2 = 2 * b;
        uint32_t acc = d->acc, *y = w;
        int n = d->nacc, i = m;
#define RBS_CODES { uint32_t u, v; \
            if (n < b2) { \
                acc |= (uint32_t)*p++ << n; \
                n += 16; \
            } \
            v = acc >> b; \
            u = acc; \
            PI32_HIGH(u, v); \
            acc = v >> b; \
            u &= two; \
            n -= b2; \
            *y++ = u; }
        if (i & 1)
            RBS_CODES
        for (i >>= 1; i > 0; i--) {
            RBS_CODES
            RBS_CODES
        }
#undef RBS_CODES
        d->p = (const uint8_t *)p;
        d->acc = acc;
        d->nacc = (uint8_t)n;
    }
    rbs_lay(q, cs, d->step);
#ifdef __PI32V2__
    PI32_PREDICT(m, w, q, k);
#else
    do {
        const uint32_t h0 = w[-4], h1 = w[-3], h2 = w[-2], h3 = w[-1], c = *w;
        int64_t s = (uint32_t)k, z = (uint32_t)k;
        int32_t v, u;
        s = pi32_mac(s, h0, q[0]);
        z = pi32_mac(z, h0, q[1]);
        s = pi32_mac(s, h1, q[2]);
        z = pi32_mac(z, h1, q[3]);
        s = pi32_mac(s, h2, q[4]);
        z = pi32_mac(z, h2, q[5]);
        s = pi32_mac(s, h3, q[6]);
        z = pi32_mac(z, h3, q[7]);
        v = (RBS_SUM(s) >> 12) + (int32_t)(c & 0xffffu) * d->step;
        PI32_SAT(v, v);
        u = ((int32_t)((uint32_t)RBS_SUM(z) + (uint32_t)(v * cs[0])) >> 12) + (int32_t)(c >> 16) * d->step;
        PI32_SAT(u, u);
        *w++ = RBS_PAIR(v, u);
    } while (--m);
#endif
}

/* the interpolator's taps, as words for a sample on an even place (7) and on an odd one (6), one of these and one of those
 * in turn as they are loaded: the first place after an even sample with the last one after the odd sample, and so inward. (29882591 is
 * 0x01c7f8df: and 29884339 0x01c7ffb3: as hex the build takes them for registers) */
static const uint32_t rbs_tap1[15] = {0xfffd0000u, 0x0033fffdu, 0xfefb0033u, 0x037cfefbu, 0xf5ea037cu, 0x276ff5eau, 0x276f276fu, 0xf5ea276fu, 0x037cf5eau, 0xfefb037cu, 0x0033fefbu, 0xfffd0033u, 0x0000fffdu, 0, 0};
static const uint32_t rbs_tap2[41] = {0x00030000u, 0x0030ffffu, 0xffb3fffeu, 0x02eaff11u, 0xf8df01c7u, 0x1462f8a5u, 0x14623675u, 0xf8df3675u, 0x02eaf8a5u, 0xffb301c7u, 0x0030ff11u, 0x0003fffeu, 0x0000ffffu, 0xfffd0000u, 0x0033fffdu, 0xfefb0033u, 0x037cfefbu, 0xf5ea037cu, 0x276ff5eau, 0x276f276fu, 0xf5ea276fu, 0x037cf5eau, 0xfefb037cu, 0x0033fefbu, 0xfffd0033u, 0x0000fffdu, 0xffff0000u, 0xfffe0003u, 0xff110030u, 29884339u, 0xf8a502eau, 0x3675f8dfu, 0x36751462u, 0xf8a51462u, 29882591u, 0xff1102eau, 0xfffeffb3u, 0xffff0030u, 0x00000003u, 0, 0};
static const uint32_t rbs_tap3[93] = {0x000b0000u, 0x00240000u, 0x0064ffcbu, 0x0221ff4au, 0xfd2efff5u, 0x0b4dfb14u, 0x0b4d3ab3u, 0xfd2e3ab3u, 0x0221fb14u, 0x0064fff5u, 0x0024ff4au, 0x000bffcbu, 0x00000000u, 0x00030000u, 0x0030ffffu, 0xffb3fffeu, 0x02eaff11u, 0xf8df01c7u, 0x1462f8a5u, 0x14623675u, 0xf8df3675u, 0x02eaf8a5u, 0xffb301c7u, 0x0030ff11u, 0x0003fffeu, 0x0000ffffu, 0xfffe0000u, 0x0037fffdu, 0xff3a0021u, 0x036dfef2u, 0xf68102f6u, 0x1e04f6c5u, 0x1e042fd4u, 0xf6812fd4u, 0x036df6c5u, 0xff3a02f6u, 0x0037fef2u, 0xfffe0021u, 0x0000fffdu, 0xfffd0000u, 0x0033fffdu, 0xfefb0033u, 0x037cfefbu, 0xf5ea037cu, 0x276ff5eau, 0x276f276fu, 0xf5ea276fu, 0x037cf5eau, 0xfefb037cu, 0x0033fefbu, 0xfffd0033u, 0x0000fffdu, 0xfffd0000u, 0x0021fffeu, 0xfef20037u, 0x02f6ff3au, 0xf6c5036du, 0x2fd4f681u, 0x2fd41e04u, 0xf6c51e04u, 0x02f6f681u, 0xfef2036du, 0x0021ff3au, 0xfffd0037u, 0x0000fffeu, 0xffff0000u, 0xfffe0003u, 0xff110030u, 29884339u, 0xf8a502eau, 0x3675f8dfu, 0x36751462u, 0xf8a51462u, 29882591u, 0xff1102eau, 0xfffeffb3u, 0xffff0030u, 0x00000003u, 0x00000000u, 0xffcb000bu, 0xff4a0024u, 0xfff50064u, 0xfb140221u, 0x3ab3fd2eu, 0x3ab30b4du, 0xfb140b4du, 0xfff5fd2eu, 0xff4a0221u, 0xffcb0064u, 0x00000024u, 0x0000000bu, 0, 0};
static const uint32_t *const rbs_tap[3] = {rbs_tap1, rbs_tap2, rbs_tap3};
/* one place between two samples; q: the first of the twelve around it */
static __attribute__((noinline)) int16_t rbs_one(const int16_t *q, const int16_t *t)
{
    const int odd = ((uintptr_t)q & 2u) != 0;
    rbs_cw_t *h = (rbs_cw_t *)(const void *)(q - odd), *tw = (rbs_cw_t *)(const void *)t;
    int64_t s = 8192;
    int32_t v;
    uint32_t x = *h++, y, ca = *tw++;
    int n = 6;
    if (!odd)
        do {
            PI32_MACL(s, x, ca, tw);
            x = *h++;
        } while (--n);
    else
        do {
            y = *h++;
            x = x >> 16 | y << 16;
            PI32_MACL(s, x, ca, tw);
            x = y;
        } while (--n);
    v = RBS_SUM(s) >> 14;
    PI32_SAT(v, v);
    return (int16_t)v;
}
/* pairs of decoded samples at a slow rate to 44.1 kHz: each as it is, then `f` between it and the next. A pair needs the
 * seven words around it, and the next pair six of the same. Two places at once, one from each end, until they meet in the
 * middle: two sums in turn never wait for each other, and no register is left to count */
static __attribute__((noinline)) void rbs_slow(int16_t *o, const int16_t *s, const uint32_t *t0, int f, int pairs)
{
    rbs_cw_t *h = (rbs_cw_t *)(const void *)(s - 6);
    uint32_t h0 = h[0], h1 = h[1], h2 = h[2], h3 = h[3], h4 = h[4], h5 = h[5], h6 = h[6];
    h += 7;
    do {
        const uint32_t *t = t0;
        uint32_t ca = *t++, cb = *t++;
        int16_t *q = o + 2 * f + 1;
        *o = (int16_t)h3;
        o[f + 1] = (int16_t)(h3 >> 16);
        o++;
#ifdef __PI32V2__
        PI32_SLOW2(o, q, t, ca, cb, h0, h1, h2, h3, h4, h5, h6);
#else
        do {
            int64_t a = 8192, b = 8192;
            int32_t v;
            PI32_MACL(a, h0, ca, t);
            PI32_MACL(b, h1, cb, t);
            PI32_MACL(a, h1, ca, t);
            PI32_MACL(b, h2, cb, t);
            PI32_MACL(a, h2, ca, t);
            PI32_MACL(b, h3, cb, t);
            PI32_MACL(a, h3, ca, t);
            PI32_MACL(b, h4, cb, t);
            PI32_MACL(a, h4, ca, t);
            PI32_MACL(b, h5, cb, t);
            PI32_MACL(a, h5, ca, t);
            PI32_MACL(b, h6, cb, t);
            PI32_MACL(a, h6, ca, t);
            v = (int32_t)ca;
            ca = cb;
            cb = (uint32_t)v;
            v = RBS_SUM(b) >> 14;
            PI32_SAT(v, v);
            *q-- = (int16_t)v;
            v = RBS_SUM(a) >> 14;
            PI32_SAT(v, v);
            *o++ = (int16_t)v;
        } while (o != q);
#endif
        o += f + 1;
        h0 = h1; h1 = h2; h2 = h3; h3 = h4; h4 = h5; h5 = h6;
        h6 = *h++;
    } while (--pairs);
}

/* half the rate: every other sample is the new history (rare) */
static __attribute__((noinline)) void rbs_halve(int16_t *w)          /* w: behind the newest */
{
    int j;
    RBS_ROLLED
    for (j = 1; j <= RBS_H / 2; j++)
        w[-j] = w[-2 * j];
    RBS_ROLLED
    for (; j <= RBS_H; j++)
        w[-j] = 0;
}

#define RBS_WIN (RBS_H + RBS_NB + RBS_MAX + 2)
/* the last decoded samples and room for what a stretch needs: out of the decoder's memory for as long as it is read, so
 * that its history is copied once a block and not for every 64 samples */
typedef struct {
    int16_t w[RBS_WIN + 2] __attribute__((aligned(4)));
    int at;                                               /* w[at - 1]: the newest decoded */
    int more;                                             /* what will be read behind the stretch that is asked for, at least */
} rbs_win_t;
static inline void rbs_open(rbs_win_t *q, const rbs_dec_t *d)
{
    rbs_copy(q->w, d->h);
    q->at = RBS_H;
    q->more = 0;
}
static inline void rbs_close(rbs_dec_t *d, const rbs_win_t *q) { rbs_copy(d->h, q->w + q->at - RBS_H); }

/* decodes `need` more, or to the end of the block. 0: the rate changes here first */
static __attribute__((noinline, unused)) int rbs_next(rbs_dec_t *d, rbs_win_t *q, const int16_t (*preds)[RBS_ORD], const int16_t *steps, int need)
{
    if (!d->left) {
        const uint8_t *p = d->p;
        int b = p[0] & 7;
        if (b == 7)
            return 0;
        d->bits = (uint8_t)b;
        d->step = steps[(p[0] >> 3) | (p[1] & 1) << 5];
        d->pred = p[1] >> 1;
        d->left = RBS_NB;
        d->p = p + 2;
        d->acc = 0;
        d->nacc = 0;
    }
    if (need > d->left)
        need = d->left;
    if (need > RBS_WIN - q->at - 1) {   /* room: the oldest go */
        rbs_copy(q->w, q->w + q->at - RBS_H);
        q->at = RBS_H;
    }
    need = (need + 1) & ~1;                               /* whole pairs (a block has 64) */
    rbs_run(d, preds[d->pred], q->w + q->at, need);
    q->at += need;
    d->left = (uint8_t)(d->left - need);
    d->ahead = (uint8_t)(d->ahead + need);
    return 1;
}

/* the next n (<= RBS_MAX) samples where they were decoded, those before them in front: at the full rate only (0: not here;
 * rbs_more goes on from where this stopped) */
static __attribute__((noinline, unused)) const int16_t *rbs_here(rbs_dec_t *d, rbs_win_t *q, const int16_t (*preds)[RBS_ORD], const int16_t *steps, int n)
{
    int need;
    if (d->rate)
        return 0;
    while ((need = n - d->ahead) > 0) {
        const int room = RBS_WIN - 2 - q->at;
        if (need > room) {                                /* (all in one piece, with what is ahead already and two before it) */
            const int keep = d->ahead + 2 > RBS_H ? (d->ahead + 3) & ~1 : RBS_H;
            rbs_w_t *a = (rbs_w_t *)(void *)q->w;
            rbs_cw_t *b = (rbs_cw_t *)(const void *)(q->w + q->at - keep);
            int i = (keep + 3) >> 2;
            do {
                const uint32_t a0 = b[0], a1 = b[1];
                a[0] = a0;
                a[1] = a1;
                a += 2;
                b += 2;
            } while (--i);
            q->at = keep;
            continue;
        }
        need += q->more;                                  /* to the end of the block at once, as far as it will be read */
        if (!rbs_next(d, q, preds, steps, need < room ? need : room))
            return 0;
    }
    d->ahead = (uint8_t)(d->ahead - n);
    return q->w + q->at - d->ahead - n;
}

/* the next n (<= RBS_MAX) samples at 44.1 kHz. The caller stops at the sample's length */
static __attribute__((noinline, unused)) void rbs_more(rbs_dec_t *d, rbs_win_t *q, const int16_t (*preds)[RBS_ORD], const int16_t *steps,
                            const int16_t (*taps)[RBS_NT], int16_t *out, int n)
{
    int i;
    while (n > 0) {
        int r = d->rate, look = r ? RBS_NT / 2 + 1 : 1, k;
        if (d->ahead < look) {                            /* decode what these n need, within the block */
            if (!rbs_next(d, q, preds, steps, ((d->ph + n - 1) >> r) + look - d->ahead)) {
                const uint8_t *p = d->p;                  /* half the rate: ... */
                d->p = p + 2;
                d->rate = p[1];
                d->ph = (uint8_t)(d->ph + ((d->ahead & 1u) << r));   /* (the block ends on an even time) */
                d->ahead = (uint8_t)((d->ahead + 1) >> 1);
                rbs_halve(q->w + q->at);
            }
            continue;
        }
        /* as many outputs as the decoded samples give */
        if (!r) {
            const int16_t *s = q->w + q->at - d->ahead;
            k = d->ahead < n ? d->ahead : n;
            if (!(((uintptr_t)s | (uintptr_t)out) & 2u)) {       /* both on a word: two at a time */
                rbs_w_t *a = (rbs_w_t *)(void *)out;
                rbs_cw_t *b = (rbs_cw_t *)(const void *)s;
                i = k >> 3;
                s += i * 8;
                out += i * 8;
                for (; i > 0; i--, a += 4, b += 4) {
                    const uint32_t a0 = b[0], a1 = b[1], a2 = b[2], a3 = b[3];
                    a[0] = a0; a[1] = a1; a[2] = a2; a[3] = a3;
                }
                i = k & 7;
            } else for (i = k; i >= 8; i -= 8, s += 8, out += 8) {
                out[0] = s[0]; out[1] = s[1]; out[2] = s[2]; out[3] = s[3];
                out[4] = s[4]; out[5] = s[5]; out[6] = s[6]; out[7] = s[7];
            }
            for (; i > 0; i--)
                *out++ = *s++;
            d->ahead = (uint8_t)(d->ahead - k);
            n -= k;
        } else {
            const int one = 1 << r;
            int ph = d->ph, ah = d->ahead;
            const int16_t *s = q->w + q->at - ah;
            while (n > 0 && ah >= look) {
                if (!ph && n >= 2 * one && ah > look && !((uintptr_t)s & 2u)) {
                    int pairs = (ah - look + 1) >> 1;
                    k = n >> (r + 1);
                    if (pairs > k)
                        pairs = k;
                    rbs_slow(out, s, rbs_tap[r - 1], one - 1, pairs);
                    out += pairs << (r + 1);
                    n -= pairs << (r + 1);
                    s += 2 * pairs;
                    ah -= 2 * pairs;
                    continue;
                }
                if (!ph)
                    *out++ = s[0];
                else
                    *out++ = rbs_one(s - 5, taps[ph << (3 - r)]);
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
}
static inline void rbs_read(rbs_dec_t *d, const int16_t (*preds)[RBS_ORD], const int16_t *steps,
                            const int16_t (*taps)[RBS_NT], int16_t *out, int n)
{
    rbs_win_t q;
    rbs_open(&q, d);
    rbs_more(d, &q, preds, steps, taps, out, n);
    rbs_close(d, &q);
}
