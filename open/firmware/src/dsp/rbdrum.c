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

static void src_start(rbd_src_t *s, int smp)
{
    const uint8_t *p;
    s->len = smp_find(smp, &p);
    rbs_start(&s->dec, p);
    s->pos = 0;
    s->frac = 0;
    s->primed = 0;
}

/* the next n source samples; past the end, zeros */
static void src_raw(rbd_src_t *s, int16_t *o, int n)
{
    int k = s->len - s->pos, i;
    k = k < 0 ? 0 : k > n ? n : k;
    if (k)
        rbs_read(&s->dec, x0x_rb_pred, x0x_rb_step, x0x_rb_taps, o, k);
    for (i = k; i < n; i++)
        o[i] = 0;
    s->pos += n;
}

/* n (<= CH) samples at `step`: as they are, or ReBirth's PITCHED_VOICE (integer linear interpolation) */
static void src_read(rbd_src_t *s, int16_t *o, int n, uint32_t step)
{
    int16_t w[RBS_MAX + 2];
    if (step == 256u && !s->primed) {
        src_raw(s, o, n);
        return;
    }
    if (!s->primed) {
        src_raw(s, s->w, 2);
        s->primed = 1;
    }
    while (n > 0) {
        uint32_t f = s->frac;
        int m = n, adv, i;
        while ((adv = (int)((f + step * (uint32_t)m) >> 8)) > RBS_MAX)
            m = (m + 1) >> 1;
        w[0] = s->w[0];
        w[1] = s->w[1];
        if (adv)
            src_raw(s, w + 2, adv);
        for (i = 0; i < m; i++) {
            const int16_t *p = w + (f >> 8);
            o[i] = (int16_t)(p[0] + (((int32_t)(f & 255u) * (p[1] - p[0])) >> 8));
            f += step;
        }
        s->w[0] = w[adv];
        s->w[1] = w[adv + 1];
        s->frac = (uint16_t)(f & 255u);
        o += m;
        n -= m;
    }
}

void rbd_start(rbd_voice_t *v, int sample, float gain, float m, int32_t hold)
{
    src_start(&v->a, sample);
    v->g = gain;                              /* (ReBirth's times 2^15: the samples are scaled as they come) */
    v->m = m;
    v->hold = hold;
    v->t = 0;
    v->y = 0.0f;
    v->cg = v->cm = 1.0f;
    v->atk = v->swp = 0.0f;
    v->step = 256;
    v->dual = v->filter = v->ends = v->drive = 0;
    v->out = 1.0f;
    v->go = -1.0f;
    v->hush = 0;
    v->inv = gain > 1e-6f ? 1.0f / gain : 0.0f;
    v->active = gain > 0.0f;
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

/* k samples of the bare voice, inside one of its blocks of 64: ReBirth's gain steps after each odd sample */
static void voice_run(rbd_voice_t *v, float *o, int k, float mult)
{
    int16_t a[CH], b[CH];
    float g = v->g * (1.0f / 32768.0f), y = v->y;
    const float m = mult;
    int i, t = v->t;
    uint32_t step = v->step;
    if (v->swp > 0.0f) {
        step = (uint32_t)((float)step * (1.0f + v->swp));
        if (step > 2048u)
            step = 2048u;
        v->swp *= v->swp_m;
        if (v->swp < 1e-3f)
            v->swp = 0.0f;
    }
    src_read(&v->a, a, k, step);
    if (v->dual) {
        float g2 = v->g2;                     /* the hold and the step are the noise's */
        src_read(&v->b, b, k, step);
        for (i = 0; i < k; i++) {
            o[i] = ((float)a[i] + (float)b[i] * g2) * g;
            if ((t + i) & 1)
                g2 *= m;
        }
        v->g2 = g2;
    } else if (v->filter) {
        const float c = v->c;
        for (i = 0; i < k; i++) {
            y = y * c + g * (float)a[i];
            o[i] = y;
            if ((t + i) & 1)
                g *= m;
        }
        v->y = y;
    } else {
        for (i = 0; i < k; i++) {
            o[i] = g * (float)a[i];
            if ((t + i) & 1)
                g *= m;
        }
    }
    v->g = g * 32768.0f;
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
        for (i = 0; i < k; i++)
            o[i] = d9_shape(&v->shape, o[i] * in, v->crush) * back;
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
    v->t = t + k;
}

/* k samples of a voice whose level or sends are moving, into the mix (rare, so apart: rbd_render stays small) */
__attribute__((noinline)) static void mix_moving(const rbd_bus_t *b, float *o, int at, int k, float out, float dout, float srev,
                                                 float drev, float sdly, float ddly)
{
    int i;
    for (i = 0; i < k; i++) {
        const float t = (float)(at + i), s = o[i] * (out + dout * t);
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

void rbd_render(rbd_voice_t *v, const rbd_bus_t *b, int n)
{
    float o[CH], out, srev, sdly, dout, drev, ddly;
    int at = 0, i, still;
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
    while (at < n && v->active) {
        int in = v->t & 63, k = 64 - in;
        if (k > n - at)
            k = n - at;
        if (v->swp > 0.0f && k > 16 - (in & 15))
            k = 16 - (in & 15);
        voice_run(v, o, k, v->hold ? 1.0f : v->m);
        if (!still)
            mix_moving(b, o, at, k, out, dout, srev, drev, sdly, ddly);
        else {
            if (b->r) {
                if (b->dpl == 0.0f && b->dpr == 0.0f) {
                    const float pl = b->pl * out, pr = b->pr * out;
                    for (i = 0; i < k; i++) {
                        b->l[at + i] += o[i] * pl;
                        b->r[at + i] += o[i] * pr;
                    }
                } else
                    for (i = 0; i < k; i++) {
                        const float s = o[i] * out;
                        b->l[at + i] += s * (b->pl + b->dpl * (float)(at + i));
                        b->r[at + i] += s * (b->pr + b->dpr * (float)(at + i));
                    }
            } else
                for (i = 0; i < k; i++)
                    b->l[at + i] += o[i] * out;
            if (srev != 0.0f)
                for (i = 0; i < k; i++)
                    b->rev[at + i] += o[i] * out * srev;
            if (sdly != 0.0f)
                for (i = 0; i < k; i++)
                    b->dly[at + i] += o[i] * out * sdly;
        }
        at += k;
        if (!(v->t & 63)) {                   /* a block of 64 done: ReBirth's end tests */
            if (v->hold)
                v->hold--;
            if (v->g * v->inv < rbd_thin)
                v->g *= 0.7f;
            if ((v->g < rbd_quiet && !v->ends) || v->g < 1e-5f || v->cg < 1e-4f || v->a.pos >= v->a.len + (v->a.primed ? 2 : 0) ||
                (v->dual && v->b.pos >= v->b.len + (v->b.primed ? 2 : 0)))    /* the shorter one ends both */
                v->active = 0;
        }
    }
}

int rbd_sample(int i, rbs_dec_t *d)
{
    const uint8_t *p;
    int n = smp_find(i, &p);
    rbs_start(d, p);
    return n;
}

X0X_RAM_CALL(rbs_read);
void rbd_sample_read(rbs_dec_t *d, int16_t *out, int n)
{
    rbs_read_ram(d, x0x_rb_pred, x0x_rb_step, x0x_rb_taps, out, n);
}
