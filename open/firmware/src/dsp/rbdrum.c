/* SPDX-License-Identifier: GPL-3.0-only */
/* ReBirth's drum voices (rbdrum.h). The arithmetic is OpenRB-338's drums.rs in single precision. */
#include "rbdrum.h"
#include "x0x_rb_samples.h"

float rbd_quiet = RBD_QUIET;                  /* 3e-8 * 2^15 */
float rbd_thin;

#define CH 64

/* Where sample i's stream is, and its length. On the FM-1 (X0X_RB_EXT) some are outside the image, in two places of the
 * flash that the update loader wrote; if they are not there (rbd_ext_set never called), those samples are silent. */
#if X0X_RB_EXT
static const uint8_t *rbd_ext[RBD_EXT];
void rbd_ext_info(int k, uint32_t *at, uint32_t *len, uint32_t *crc)
{
    *at = x0x_rb_ext[k].at;
    *len = x0x_rb_ext[k].len;
    *crc = x0x_rb_ext[k].crc;
}
void rbd_ext_set(int k, const uint8_t *p) { rbd_ext[k] = p; }
#endif
static int smp_find(int i, const uint8_t **p)
{
    uint32_t at = x0x_rb_dir[i].at;
#if X0X_RB_EXT
    int k;
    for (k = RBD_EXT - 1; k >= 0; k--)
        if (at >= x0x_rb_ext[k].from) {
            *p = rbd_ext[k] ? rbd_ext[k] + (at - x0x_rb_ext[k].from) : x0x_rb_data;
            return rbd_ext[k] ? x0x_rb_dir[i].n : 0;
        }
#endif
    *p = x0x_rb_data + at;
    return x0x_rb_dir[i].n;
}

X0X_RAM_CALL(rbs_read);
static rbd_head_t *heads;
static uint8_t head_at[RB_NSMP];              /* a sample's place + 1, once it is there */
static uint8_t head_has[RBD_HEADS];           /* a place's sample + 1 */
static int8_t head_now = -1;                  /* the place being filled ... */
static uint16_t head_n;                       /* ... this far */
static uint32_t *cocks_at;
_Static_assert(RBD_COCK % 4u == 0u && sizeof(rbd_src_t) % 4u == 0u && sizeof(rbd_src_t) <= RBD_COCK, "whole words");
static inline __attribute__((always_inline)) uint32_t *cock_at(int k) { return cocks_at + (uint32_t)k * (RBD_COCK / 4u); }
uint8_t rbd_cock_ok[RBD_HEADS];
void rbd_heads_in(void *mem, void *cocks)
{
    int i;
#ifdef X0X_HOST                                /* (the FM-1 calls it once: the tests anew and anew) */
    for (i = 0; i < RB_NSMP; i++)
        head_at[i] = 0;
    for (i = 0; i < RBD_HEADS; i++)
        head_has[i] = rbd_cock_ok[i] = 0;
    head_now = -1;
#endif
    (void)i;
    cocks_at = (uint32_t *)cocks;
    heads = (rbd_head_t *)mem;
}
int rbd_cock_go(int k, int noise)
{
    return cocks_at && !rbd_cock_ok[k] && head_now != k && (noise < 0 || head_now != noise);
}
int rbd_head_used(const rbd_voice_t *v, int n, int k)
{
    const uint8_t *const p = (const uint8_t *)&heads[k];
    for (; n > 0; n--, v++)
        if (v->active && ((v->a.dec.left == RBD_IN_HEAD && v->a.dec.p == p) || (v->dual && v->b.dec.left == RBD_IN_HEAD && v->b.dec.p == p)))
            return 1;
    return 0;
}
int rbd_heads_want(int k, int want) { return heads && head_now < 0 && head_has[k] != want + 1; }
/* a head began or is there: what was worked out with the one before it is worked out anew (place 11 a kit: its snare, the kit's second) */
static void cock_off(int k) { rbd_cock_ok[k % (RBD_HEADS / 2) == RBD_HEADS / 2 - 1 ? k - (RBD_HEADS / 2 - 2) : k] = 0; }
void rbd_heads_step(int k, int want)
{
    rbd_head_t *h;
    if (!heads)
        return;
    if (head_now < 0) {
        const uint8_t *p;
        if (k < 0)
            return;
        if (head_has[k])
            head_at[head_has[k] - 1] = 0;
        head_has[k] = 0;
        cock_off(k);
        if (smp_find(want, &p) < RBD_HEAD)
            return;
        rbs_start(&heads[k].dec, p);
        head_has[k] = (uint8_t)(want + 1);
        head_now = (int8_t)k;
        head_n = 0;
    }
    h = &heads[head_now];
    rbs_read_ram(&h->dec, x0x_rb_pred, x0x_rb_step, x0x_rb_taps, h->s + head_n, 64);
    head_n = (uint16_t)(head_n + 64u);
    if (head_n == RBD_HEAD) {
        head_at[head_has[head_now] - 1] = (uint8_t)(head_now + 1);
        cock_off(head_now);
        head_now = -1;
    }
}

static void src_start(rbd_src_t *s, int smp)
{
    const uint8_t *p;
    s->len = smp_find(smp, &p);
    if (head_at[smp]) {
        s->dec.p = (const uint8_t *)&heads[head_at[smp] - 1];
        s->dec.left = RBD_IN_HEAD;
        s->dec.acc = 0;
        s->dec.rate = 0;
    } else
        rbs_start(&s->dec, p);
    s->pos = 0;
    s->frac = 0;
    s->primed = 0;
}

/* out of the head: up to n of what it has left; if that isn't enough, the decoder goes on behind it. Returns how many */
static int src_head(rbd_src_t *s, rbs_win_t *q, int16_t *o, int n)
{
    const rbd_head_t *const h = (const rbd_head_t *)(const void *)s->dec.p;
    const int c = (int)s->dec.acc, m = n < RBD_HEAD - c ? n : RBD_HEAD - c;
    int i;
    for (i = 0; i < m; i++)
        o[i] = h->s[c + i];
    if (m < n) {
        s->dec = h->dec;
        rbs_open(q, &s->dec);
    } else {
        s->dec.acc = (uint32_t)(c + m);
        s->dec.rate = h->dec.rate;            /* (what a voice costs: rbd_cost) */
    }
    return m;
}

/* the next n source samples; past the end, zeros */
static void src_raw(rbd_src_t *s, rbs_win_t *q, int16_t *o, int n)
{
    int k = s->len - s->pos, i;
    k = k < 0 ? 0 : k > n ? n : k;
    i = k && s->dec.left == RBD_IN_HEAD ? src_head(s, q, o, k) : 0;
    if (k > i)
        rbs_more(&s->dec, q, x0x_rb_pred, x0x_rb_step, x0x_rb_taps, o + i, k - i);
    for (i = k; i < n; i++)
        o[i] = 0;
    s->pos += n;
}

/* the next n where they were decoded, or in t (room for two before them): in both, the last two before them are in front */
static const int16_t *src_get(rbd_src_t *s, rbs_win_t *q, int16_t *t, int n)
{
    const int rest = s->len - s->pos - n;
    if (s->dec.left == RBD_IN_HEAD) {
        const rbd_head_t *const h = (const rbd_head_t *)(const void *)s->dec.p;
        const uint32_t c = s->dec.acc;
        if (rest >= 0 && c + (uint32_t)n <= RBD_HEAD) {
            s->dec.acc = c + (uint32_t)n;
            s->dec.rate = h->dec.rate;
            s->pos += n;
            return h->s + c;
        }
    } else if (rest >= 0) {
        if (q->more > rest)
            q->more = rest;
        const int16_t *p = rbs_here(&s->dec, q, x0x_rb_pred, x0x_rb_step, n);
        if (p) {
            s->pos += n;
            return p;
        }
    }
    t[0] = s->w[0];
    t[1] = s->w[1];
    src_raw(s, q, t + 2, n);
    return t + 2;
}

/* n (<= CH) samples at `step`: as they are, or ReBirth's PITCHED_VOICE (integer linear interpolation) */
static void src_read(rbd_src_t *s, rbs_win_t *q, int16_t *o, int n, uint32_t step)
{
    int16_t t[RBS_MAX + 2] __attribute__((aligned(4)));
    if (step == 256u && !s->primed) {
        src_raw(s, q, o, n);
        return;
    }
    if (!s->primed) {
        src_raw(s, q, s->w, 2);
        s->primed = 1;
    }
    while (n > 0) {
        uint32_t f = s->frac;
        int m = n, adv, i;
        const int16_t *w;
        while ((adv = (int)((f + step * (uint32_t)m) >> 8)) > RBS_MAX)
            m = (m + 1) >> 1;
        w = src_get(s, q, t, adv) - 2;
#define LIN(j) { const int16_t *p = w + (g_ >> 8); const int32_t q = p[0]; o[i + j] = (int16_t)(q + (((int32_t)(g_ & 255u) * (p[1] - q)) >> 8)); }
        for (i = 0; i + 4 <= m; i += 4) {
            uint32_t g_ = f;
            LIN(0) g_ = f + step; LIN(1) g_ += step; LIN(2) g_ += step; LIN(3)
            f = g_ + step;
        }
        for (; i < m; i++) {
            uint32_t g_ = f;
            LIN(0)
            f += step;
        }
        s->w[0] = w[adv];
        s->w[1] = w[adv + 1];
        s->frac = (uint16_t)(f & 255u);
        o += m;
        n -= m;
    }
}

/* the same, times the gain, which steps after each second sample: the plain voice in one go. n: even. Returns the gain */
static __attribute__((noinline)) float src_gain(rbd_src_t *s, rbs_win_t *q, float *o, int n, uint32_t step, float g, float gm)
{
    int16_t t[RBS_MAX + 4] __attribute__((aligned(4)));
    if (!s->primed) {
        src_raw(s, q, s->w, 2);
        s->primed = 1;
    }
    while (n > 0) {
        uint32_t f = s->frac;
        int m = n, adv, i;
        const int16_t *w;
        while ((adv = (int)((f + step * (uint32_t)m) >> 8)) > RBS_MAX)
            m = (((m + 1) >> 1) + 1) & ~1;
        w = src_get(s, q, t, adv) - 2;
        i = m >> 1;
#ifdef __PI32V2__
        {
            uint32_t i0, i1, f1;
            int32_t a0, b0, a1, b1;
            const int odd = i & 1;
            i = (i + 1) >> 1;
            if (odd)
                goto second;                  /* (two pairs a turn: the jump back takes as long as two samples' product) */
            do {
                PI32_LERP2(f, o, g, i0, i1, f1, a0, a1, b0, b1, w, step, gm);
second:
                PI32_LERP2(f, o, g, i0, i1, f1, a0, a1, b0, b1, w, step, gm);
            } while (--i);
        }
#else
        do {
            uint32_t i0, i1, f1;
            int32_t a0, b0, a1, b1;
            i0 = f >> 8;
            f1 = f + step;
            i1 = f1 >> 8;
            a0 = w[i0];
            b0 = w[i0 + 1];
            a1 = w[i1];
            b1 = w[i1 + 1];
            *o++ = (float)(a0 + (((b0 - a0) * (int32_t)(f & 255u)) >> 8)) * g;
            *o++ = (float)(a1 + (((b1 - a1) * (int32_t)(f1 & 255u)) >> 8)) * g;
            g *= gm;
            f = f1 + step;
        } while (--i);
#endif
        s->w[0] = w[adv];
        s->w[1] = w[adv + 1];
        s->frac = (uint16_t)(f & 255u);
        n -= m;
    }
    return g;
}

void rbd_start(rbd_voice_t *v, int sample, float gain, float m, int32_t hold)
{
    uint32_t *w = (uint32_t *)(void *)v, n = sizeof *v / 4u;
    do
        *w++ = 0;                             /* (all of it: the sound's guard looks at every number, used or not) */
    while (--n);
    src_start(&v->a, sample);
    v->g = gain;                              /* (ReBirth's times 2^15: the samples are scaled as they come) */
    v->m = m;
    v->hold = hold;
    v->cg = v->cm = v->out = 1.0f;
    v->step = 256;
    v->go = -1.0f;
    v->inv = gain > 1e-6f ? 1.0f / gain : 0.0f;
    v->active = gain > 0.0f;
}

static inline __attribute__((always_inline)) void words(void *to, const void *from, uint32_t n)
{
    const uint32_t *a = (const uint32_t *)from;
    uint32_t *o = (uint32_t *)to;
    for (n /= 4u; n; n--)
        *o++ = *a++;
}
void rbd_cock_put(int k, int noise, const rbd_cock_t *c)
{
    words(cock_at(k), c, RBD_COCK);
    if (c->v.dual)
        words(cock_at(noise), &c->v.b, sizeof c->v.b);
    rbd_cock_ok[k] = 1;
}
void rbd_fire(rbd_voice_t *v, const rbd_cock_t *c, int k, int noise, float g)
{
    const void *b;
    if (c)
        b = &c->v.b;
    else {
        c = (const rbd_cock_t *)(const void *)cock_at(k);
        b = cock_at(noise);
    }
    words(v, &c->v, offsetof(rbd_voice_t, b));
    if (v->dual)
        words(&v->b, b, sizeof v->b);
    g *= c->f[0];
    g *= c->f[1];
    g *= c->f[2];
    v->active = g > 0.0f;
    v->g = g * c->v.g;                        /* (ATTACK's part) */
    v->inv = (g > 1e-6f ? 1.0f / g : 0.0f) * c->v.inv;       /* (the filter's gain at DC) */
}

void rbd_noise(rbd_voice_t *v, int sample, float g2)
{
    src_start(&v->b, sample);
    v->g2 = g2;
    v->dual = 1;
}

void rbd_pitch(rbd_voice_t *v, int step, int pot, float semis)
{
    float x = (pot > 64 ? (float)(pot - 64) / 63.0f : (float)(pot - 64) / 64.0f) + semis * (1.0f / 12.0f);
    if (x != 0.0f) {
        x = (float)step * fm_exp2f(x) + 0.5f;
        step = (int)(x > 2048.0f ? 2048.0f : x < 16.0f ? 16.0f : x);
    }
    v->step = (uint16_t)step;
}

/* e^(-2 / (44.1 ms)): the step a second sample of a decay with this time constant */
static float decay_step(float ms) { return d9_exp_small(-2.0f / (44.1f * ms)); }

/* The sound as it is for half of `ms`, then 40 dB down at its end. Fading from the hit on (as it did) took more off
 * the level than off the length. */
static void shorten(rbd_voice_t *v, float ms)
{
    v->cut = (int32_t)(ms * (0.5f * 44.1f)) & ~1;      /* (the gain steps after each odd sample) */
    v->cm = decay_step(ms * (0.5f / 4.605f));
}

void rbd_short(rbd_voice_t *v, int pot, int knee, float at, float least)
{
    if (pot < knee)
        shorten(v, at <= least ? at : least * fm_exp2f(fm_log2f(at / least) * (float)pot / (float)knee));
}

void rbd_decay(rbd_voice_t *v, int pot, float least)
{
    /* the length: the sound's own, 1/8 of it at 32, and from there down to `least` */
    if (pot < 127) {
        const float ms = (float)v->a.len * (256.0f / 44.1f) / (float)v->step *
                   fm_exp2f((float)((pot < 32 ? 32 : pot) - 127) * (4.0f / 127.0f));
        if (pot < 32)
            rbd_short(v, pot, 32, ms, least);
        else
            shorten(v, ms);
    }
}

void rbd_attack(rbd_voice_t *v, int pot)
{
    pot = rbd_attack_turn(pot);                           /* from here on: 127 the hardest, 0 the softest */
    if (pot != 64) {
        const float x = pot > 64 ? (float)(pot - 64) * (1.0f / 63.0f) : (float)(64 - pot) * (1.0f / 64.0f);
        v->atk = pot > 64 ? 2.6f * x : -x;                /* harder: the hit up to 3.6 times its body, and the body down */
        if (pot > 64)                                     /* 2.5 dB, so the hit stands out instead of all getting louder; */
            v->g *= 1.0f - 0.25f * x;                      /* softer: it swells in, ever slower */
        v->atk_m = decay_step(pot > 64 ? 4.0f + 8.0f * x : 4.0f + 26.0f * x);
    }
}

void rbd_sweep(rbd_voice_t *v, int pot)
{
    v->swp = (float)pot * (2.0f / 127.0f);
    v->swp_m = d9_exp_small(-16.0f / (44.1f * 14.0f));                         /* a step every 16 samples */
}

void rbd_drive(rbd_voice_t *v, int drive, int dist)
{
    v->drive = drive > 0;
    v->crush[0] = v->crush[1] = 0.0f;
    if (v->drive)
        d9_shape_prep(&v->shape, 0.1f * fm_exp2f((float)drive * (6.907f / 127.0f)), dist);   /* 0.1 .. 12 */
}

/* o[] times a gain into each of two places at once (pre: a gain before both). The loop has no jump (rep), and each
 * load and store goes out beside a sum (#) */
static __attribute__((noinline)) void mix2(float *l, float *r, const float *o, float pre, float gl, float gr, int k)
{
#ifdef __PI32V2__
    float x = *o++ * pre, a, b, t, u;
    while (k > 0) {
        int m = k > 30 ? 30 : k;
        k -= m;
        PI32_MIX2(m, l, r, o, x, a, b, t, u, gl, gr, pre);
    }
#else
    int i;
    for (i = 0; i < k; i++) {
        const float x = o[i] * pre;
        l[i] += x * gl;
        r[i] += x * gr;
    }
#endif
}
/* k (even) decoded samples (on a word) times a gain that steps after each second: g, returned as it goes on */
typedef const uint32_t __attribute__((may_alias)) two_t;
static __attribute__((noinline)) float gain2(float *o, const int16_t *a, int k, float g, float m)
{
#ifdef __PI32V2__
    two_t *s = (two_t *)(const void *)a;
    uint32_t w = *s++;
    float x, y;
    k >>= 1;
    while (k > 0) {
        int c = k > 31 ? 31 : k;
        k -= c;
        PI32_GAIN2(c, s, o, w, x, y, g, m);
    }
#else
    int i;
    for (i = 0; i < k; i += 2) {
        o[i] = g * (float)a[i];
        o[i + 1] = g * (float)a[i + 1];
        g *= m;
    }
#endif
    return g;
}
/* the bare voice where it is more than one sample at another pitch: the snares' noise, the low-pass, an odd place. y, g2: kept
 * here; returns the gain */
static __attribute__((noinline)) float voice_src(rbd_voice_t *v, rbs_win_t *q, float *o, int k, uint32_t step, float g, const float m)
{
    int16_t t0[CH + 2] __attribute__((aligned(4)));
    const int16_t *a = t0;
    const int t = v->t;
    float y = v->y;
    int i;
    int16_t b[CH] __attribute__((aligned(4)));
    if (v->dual) {                            /* the noise first, in the same window: a second one doesn't fit on the stack */
        rbs_close(&v->a.dec, q);              /* (nothing is decoded ahead here: rbd_render leaves q->more at 0) */
        rbs_open(q, &v->b.dec);
        src_read(&v->b, q, b, k, step);
        rbs_close(&v->b.dec, q);
        rbs_open(q, &v->a.dec);
    }
    if (step == 256u && !v->a.primed && (a = src_get(&v->a, q, t0, k), !((uintptr_t)a & 2u)))
        ;
    else if (a != t0) {                       /* (off a word) */
        for (i = 0; i < k; i++)
            t0[i] = a[i];
        a = t0;
    } else
        src_read(&v->a, q, t0, k, step);
    if (v->dual) {
        float g2 = v->g2;                     /* the hold and the step are the noise's */
        if (!((t | k) & 1)) {
            g2 = gain2(o, b, k, g2, m);
#ifdef __PI32V2__
            two_t *s = (two_t *)(const void *)a;
            float *q1 = o, x, y, z;
            uint32_t w = *s++;
            i = k >> 1;
            do
                PI32_ADD2(s, q1, w, x, y, z, g);
            while (--i);
#else
            for (i = 0; i < k; i++)
                o[i] = ((float)a[i] + o[i]) * g;
#endif
        } else for (i = 0; i < k; i++) {
            o[i] = ((float)a[i] + (float)b[i] * g2) * g;
            if ((t + i) & 1)
                g2 *= m;
        }
        v->g2 = g2;
    } else if (v->filter) {
        const float c = v->c;
        if (!((t | k) & 1)) {
            g = gain2(o, a, k, g, m);
#ifdef __PI32V2__
            const float *p = o + 1;
            float *q1 = o, x = *p++;
            y = y * c + o[0];
            for (i = k - 1; i > 0;) {
                int n = i > 31 ? 31 : i;
                i -= n;
                PI32_LEAK(n, p, q1, x, y, c);
            }
            *q1 = y;
#else
            for (i = 0; i < k; i++)
                o[i] = y = y * c + o[i];
#endif
        } else for (i = 0; i < k; i++) {
            y = y * c + g * (float)a[i];
            o[i] = y;
            if ((t + i) & 1)
                g *= m;
        }
        v->y = y;
    } else if (!((t | k) & 1))
        g = gain2(o, a, k, g, m);
    else {
        for (i = 0; i < k; i++) {
            o[i] = g * (float)a[i];
            if ((t + i) & 1)
                g *= m;
        }
    }
    return g;
}
/* the attack's weight, the drive, DECAY's fade */
static __attribute__((noinline)) void voice_shape(rbd_voice_t *v, float *o, int k)
{
    const int t = v->t;
    int i;
    if (v->atk != 0.0f) {
        float e = v->atk;
        const float em = v->atk_m;
        for (i = 0; i < k; i++) {
            o[i] *= 1.0f + e;
            if ((t + i) & 1)
                e *= em;
        }
        v->atk = e < 1e-4f && e > -1e-4f ? 0.0f : e;
    }
    if (v->drive) {
        const float in = v->inv, back = v->g > 0.0f && v->inv > 0.0f ? 1.0f / v->inv : 0.0f;
        d9_shape_run(&v->shape, o, k, in, back, v->crush);
    }
    if (v->cm < 1.0f && t + k > v->cut) {     /* after the drive, which would lift the fade again */
        float e = v->cg;
        const float em = v->cm;
        for (i = t < v->cut ? (int)(v->cut - t) : 0; i < k; i++) {
            o[i] *= e;
            if ((t + i) & 1)
                e *= em;
        }
        v->cg = e;
    }
}

/* one send alone */
static __attribute__((noinline)) void mix_one(float *d, const float *o, float pre, float g, int k)
{
    do
        *d++ += *o++ * pre * g;
    while (--k);
}
/* k samples of a voice whose level, sends or pan are moving, or of a mono machine, into the mix (rare, so apart: rbd_render
 * stays small). still: only the pan moves, if anything */
__attribute__((noinline)) static void mix_moving(const rbd_bus_t *b, float *o, int at, int k, float out, float dout, float srev,
                                                 float drev, float sdly, float ddly, int still)
{
    int i;
    for (i = 0; i < k; i++) {
        const float t = (float)(at + i), s = o[i] * (still ? out : out + dout * t);
        if (b->r) {
            b->l[at + i] += s * (b->pl + b->dpl * t);
            b->r[at + i] += s * (b->pr + b->dpr * t);
        } else
            b->l[at + i] += s;
        if (srev != 0.0f || drev != 0.0f)
            b->rev[at + i] += s * (srev + drev * t);
        if (sdly != 0.0f || ddly != 0.0f)
            b->dly[at + i] += s * (sdly + ddly * t);
    }
}

int rbd_cut[2];
void rbd_render(rbd_voice_t *v, const rbd_bus_t *b, int n)
{
    rbs_win_t q;
    float o[CH], out, srev, sdly, dout, drev, ddly;
    float pl, pr;
    int at = 0, still;
    if (v->go < 0.0f) {
        v->go = v->out;
        v->gr = b->srev;
        v->gd = b->sdly;
    }
    out = v->go;
    srev = v->gr;
    sdly = v->gd;
    if (v->hush) {
        const float d = v->out * (float)n * (1.0f / 176.0f);
        v->go = out > d ? out - d : 0.0f;
        dout = (v->go - out) / (float)n;
    } else
        dout = x0x_glide_block(&v->go, v->out, n); /* the machine's level and the sends, turned while it sounds */
    drev = x0x_glide_block(&v->gr, b->srev, n);
    ddly = x0x_glide_block(&v->gd, b->sdly, n);
    still = dout == 0.0f && drev == 0.0f && ddly == 0.0f;
    if (still && b->r && b->dpl == 0.0f && b->dpr == 0.0f)
        still = 2;                            /* nothing moves: two loops for all four places */
    pl = b->pl * out;
    pr = b->pr * out;
    rbs_open(&q, &v->a.dec);
    while (at < n && v->active) {             /* pieces inside the voice's blocks of 64: ReBirth's gain steps after each odd sample */
        const int t = v->t, in = t & 63;
        uint32_t step = v->step;
        const float m = v->hold ? 1.0f : v->m;
        float g = v->g * (1.0f / 32768.0f);
        int k = 64 - in;
        if (k > n - at)
            k = n - at;
        if (at < rbd_cut[0] && at + k > rbd_cut[0])
            k = rbd_cut[0] - at;
        if (at < rbd_cut[1] && at + k > rbd_cut[1])
            k = rbd_cut[1] - at;
        if (v->swp > 0.0f) {
            if (k > 16 - (in & 15))
                k = 16 - (in & 15);
            step = (uint32_t)((float)step * (1.0f + v->swp));
            if (step > 2048u)
                step = 2048u;
            v->swp *= v->swp_m;
            if (v->swp < 1e-3f)
                v->swp = 0.0f;
            q.more = 0;
        } else
            q.more = v->dual ? 0 : (int)((uint32_t)(n - at - k) * step >> 8);
        if (!v->dual && !v->filter && (step != 256u || v->a.primed) && !((t | k) & 1))
            g = src_gain(&v->a, &q, o, k, step, g, m);
        else
            g = voice_src(v, &q, o, k, step, g, m);
        v->g = g * 32768.0f;
        if (v->atk != 0.0f || v->drive || (v->cm < 1.0f && t + k > v->cut))
            voice_shape(v, o, k);
        v->t = t + k;
        if (still == 2) {
            mix2(b->l + at, b->r + at, o, 1.0f, pl, pr, k);
            if (srev != 0.0f && sdly != 0.0f)
                mix2(b->rev + at, b->dly + at, o, out, srev, sdly, k);
            else if (srev != 0.0f || sdly != 0.0f)
                mix_one((srev != 0.0f ? b->rev : b->dly) + at, o, out, srev != 0.0f ? srev : sdly, k);
        } else
            mix_moving(b, o, at, k, out, dout, srev, drev, sdly, ddly, still);
        at += k;
        if (!((t + k) & 63)) {                /* a block of 64 done: ReBirth's end tests */
            if (v->hold)
                v->hold--;
            if (v->g * v->inv < rbd_thin)
                v->g *= 0.7f;
            if ((v->g < rbd_quiet && !v->ends) || v->g < 1e-5f || v->cg < 1e-4f || v->a.pos >= v->a.len + (v->a.primed ? 2 : 0) ||
                (v->dual && v->b.pos >= v->b.len + (v->b.primed ? 2 : 0)))    /* the shorter one ends both */
                v->active = 0;
        }
    }
    rbs_close(&v->a.dec, &q);
}

int rbd_sample(int i, rbs_dec_t *d)
{
    const uint8_t *p;
    int n = smp_find(i, &p);
    rbs_start(d, p);
    return n;
}

void rbd_sample_read(rbs_dec_t *d, int16_t *out, int n)
{
    rbs_read_ram(d, x0x_rb_pred, x0x_rb_step, x0x_rb_taps, out, n);
}
