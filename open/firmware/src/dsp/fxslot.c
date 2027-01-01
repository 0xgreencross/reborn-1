/* SPDX-License-Identifier: GPL-3.0-only */
/* ReBorn-1 send-effect slots: see fxslot.h. No libc: byte loops, fastmath. */
#include "fxslot.h"
#include "fastmath.h"
#include "mixer.h"
#include "curve.h"
#include "../../hal/pi32_clear.h"
#include "../../hal/pi32_dsp.h"
#include "../../hal/pi32_room.h"
#include "../../hal/pi32_slot.h"

#define FS 44100.0f
#define Q16 8192.0f                 /* 16-bit lines hold +-4.0 */
#define IQ16 (1.0f / 8192.0f)

/* to a line: truncated toward zero, so a recirculating tail decays to silence instead of settling
 * into a limit cycle a few steps big (rounding to nearest would) */
static inline int16_t to16(float x)
{
    x *= Q16;
    x = x > 32767.0f ? 32767.0f : x < -32768.0f ? -32768.0f : x;
    return (int16_t)x;
}

static inline float flush_st(float x) { return fm_fabsf(x) < 1e-20f * Q16 ? 0.0f : x; }   /* fm_flush for a value in the lines' steps */

static inline float bq_tick(const fxs_bq_t *q, fxs_bqs_t *s, float x)
{
    float y = q->b0 * x + s->z1;
    s->z1 = q->b1 * x - q->a1 * y + s->z2;
    s->z2 = q->b2 * x - q->a2 * y;
    return y;
}
/* new coefficients for a filter that runs: its state as they would have left it, so the change makes no jump */
static void bq_retune(fxs_bq_t *q, const fxs_bq_t *to, fxs_bqs_t *s, int sides)
{
    float db2 = to->b2 - q->b2, da2 = to->a2 - q->a2, db = to->b1 - q->b1 + db2, da = to->a1 - q->a1 + da2;
    for (; sides > 0; sides--, s++) {
        s->z1 += db * s->x - da * s->y;
        s->z2 += db2 * s->x - da2 * s->y;
    }
    *q = *to;
}

/* the reverbs' low cut: a 4th-order Butterworth high-pass at 120 Hz (24 dB/oct), as two biquads. The three run on every
 * other sample, and so does this */
static const fxs_bq_t LOWCUT[2] = {
    {0.969098574f, -1.938197147f, 0.969098574f, -1.937630480f, 0.938763814f},
    {0.986797441f, -1.973594882f, 0.986797441f, -1.973017866f, 0.974171898f}
};
static void lowcut_flush(fxslot_t *s)
{
    int k;
    for (k = 0; k < 2; k++) {
        s->lcs[k].z1 = flush_st(s->lcs[k].z1);
        s->lcs[k].z2 = flush_st(s->lcs[k].z2);
    }
}

static void bq_lowpass(fxs_bq_t *q, float hz, float fs, float qv)
{
    float w = FM_TWO_PI * fm_clampf(hz, 10.0f, fs * 0.45f) / fs, sn = fm_sinf(w), cs = fm_cosf(w);
    float al = sn / (2.0f * qv), a0 = 1.0f + al;
    q->b0 = q->b2 = (1.0f - cs) * 0.5f / a0;
    q->b1 = (1.0f - cs) / a0;
    q->a1 = -2.0f * cs / a0;
    q->a2 = (1.0f - al) / a0;
}

/* The reverbs run at half the rate. They get their input and give their output in stretches of HALF_T ticks, so that each of
 * their lines is one loop. h: half_in, out_l0, out_r0, out_l1, out_r1. gf: GATED's gate */
#define HALF_T 16
#define NOINL __attribute__((noinline))
static inline int16_t st16(float x)                    /* to16 for a value in the line's steps */
{
    int32_t v = (int32_t)x, o;
    PI32_SAT(o, v);
    return (int16_t)o;
}
NOINL static void gate_run(fxs_fdn_t *f, const float *in, float *g, int n)
{
    float env = f->env, hold = f->hold_c, gate = f->gate;
    int i;
    for (i = 0; i < n; i++) {                          /* the gate, keyed by the send itself, lows and all */
        const float ax = fm_fabsf(in[i]);
        env = ax > env ? ax : env * 0.9995f;
        if (env > 0.05f)
            hold = f->hold_n;                          /* a hit (re)opens it and starts the hold */
        if (hold > 0.0f) {
            hold -= 1.0f;
            gate += (1.0f - gate) * 0.05f;             /* opens in ~0.5 ms */
        } else {
            gate -= gate * f->rel_k;                   /* then shuts */
        }
        g[i] *= gate;
    }
    f->env = env;
    f->hold_c = hold;
    f->gate = gate;
}
/* A tick's row: eight values an effect works in, then its two outputs */
#define ROW 10
/* the outputs from their ticks: each one's value a sample late, between two the mean. g: the gains, the means' halved. a: the
 * two last ticks */
NOINL static void half_out(float *l, float *r, const float (*y)[ROW], const float *g, float *a, int ph, int n)
{
    float z[2 * HALF_T + 3];
    const int t = (n + ph) >> 1;
    int c;
    for (c = 0; c < 2; c++, a++) {
        float p = a[0], q = a[2], *o = c ? r : l;
        z[0] = p + q;                                  /* (played if no tick comes first) */
#ifdef __PI32V2__
        if (t) {
            float *Z = z + 1, u;
            const float *Y = &y[0][8 + c];
            float b = *Y;
            int k = t;
            a[0] = t > 1 ? y[t - 2][8 + c] : q;
            a[2] = y[t - 1][8 + c];
            Y += ROW;
            PI32_PAIRS(k, Y, Z, q, b, u);
        }
        {
            const float *Z = z + ph, *G = g;
            float y0 = *Z++, k = *G++, e, d;
            int m = n & 31;
            if (m)
                PI32_MULADD(m, o, Z, G, y0, k, e, d);
            if (n & 32) {
                m = 16;
                PI32_MULADD(m, o, Z, G, y0, k, e, d);
                m = 16;
                PI32_MULADD(m, o, Z, G, y0, k, e, d);
            }
        }
#else
        int i;
        for (i = 0; i < t; i++) {
            p = q;
            q = y[i][8 + c];
            z[2 * i + 1] = p;
            z[2 * i + 2] = p + q;
        }
        a[0] = p;
        a[2] = q;
        for (i = 0; i < n; i++)
            o[i] += z[ph + i] * g[i];
#endif
    }
}
/* h: half_in, out_l0, out_r0, out_l1, out_r1. The input goes in, and the output comes out, in the lines' steps (8192 to 1.0;
 * exact, and so is halving: nothing is scaled on its way through) */
NOINL static void half_run(fxslot_t *s, float *h, uint8_t *phase, void (*ticks)(fxslot_t *, float *, float (*)[ROW], int),
                           fxs_fdn_t *gf, const float *in, float *out_l, float *out_r, int n)
{
    float g = s->lcur;                                 /* LEVEL, gliding over the stretch */
    const float dg = (s->level - g) / (float)n;
    while (n > 0) {
        DSP_POLL();
        float xx[HALF_T + 2], *const x = xx + 1, yy[HALF_T + 2][ROW], (*const y)[ROW] = yy + 1, gg[2 * HALF_T + 2];
        const int ph = *phase, k = n < 2 * HALF_T - ph ? n : 2 * HALF_T - ph;   /* (whole ticks) */
        const float hq = 0.5f * Q16, hi = 0.5f * IQ16, iq = IQ16;
        int i = 0, t = 0, m;
        if (ph) {
            gg[i++] = (g += dg) * iq;
            x[t++] = (in[0] + h[0]) * hq;
        }
        m = (k - i) >> 1;
#ifdef __PI32V2__
        if (m) {
            const float *I = in + i;
            float *X = x + t - 1, *G = gg + i, a = *I++, b, c = *X, p, q;
            int c1 = m;
            PI32_HALVE(c1, I, X, a, b, c, hq);
            *X = c;
            c1 = m;
            t += m;
            i += 2 * m;
            p = *--G;
            PI32_GAINS(c1, G, g, p, q, dg, hi, iq);
            *G = p;
        }
#else
        for (; m > 0; m--, i += 2) {
            gg[i] = (g += dg) * hi;
            gg[i + 1] = (g += dg) * iq;
            x[t++] = (in[i + 1] + in[i]) * hq;
        }
#endif
        if (i < k)
            gg[i] = (g += dg) * hi;
        if (gf)
            gate_run(gf, in, gg, k);
        *phase = (uint8_t)((ph + k) & 1);
        if (*phase)                                    /* half a tick is left over */
            h[0] = in[k - 1];
        else if (k > 1)
            h[0] = in[k - 2];
        if (t) {
            mx_bq_pass((const mx_bq_t *)&LOWCUT[0], &s->lcs[0].z1, x, t);
            mx_bq_pass((const mx_bq_t *)&LOWCUT[1], &s->lcs[1].z1, x, t);
            ticks(s, x, y, t);
        }
        half_out(out_l, out_r, (const float (*)[ROW])y, gg, &h[1], ph, k);
        in += k;
        out_l += k;
        out_r += k;
        n -= k;
    }
}

#ifdef __PI32V2__
NOINL static void slot_ap2(int16_t *a, int16_t *b, float *x, float g, int n)   /* two all-passes: v = x + g z, x = z - g v */
{
    const int32_t lo = -32768, hi = 32767;
    float *X = x - 1, o = 0.0f, in = x[0], c, d, t, v;
    int16_t *p1 = b - 1;
    int32_t h = *a, q = *p1;
    if (n & 1)
        PI32_AP2(X, in, o, a, p1, h, q, c, d, t, v, g, lo, hi);
    for (n >>= 1; n > 0; n--) {
        PI32_AP2(X, in, o, a, p1, h, q, c, d, t, v, g, lo, hi);
        PI32_AP2(X, in, o, a, p1, h, q, c, d, t, v, g, lo, hi);
    }
    *p1 = (int16_t)q;
    *X = o;
}
#else
NOINL static void slot_ap2(int16_t *a, int16_t *b, float *x, float g, int n)
{
    for (; n > 0; n--) {
        float d = (float)*a, v = *x + g * d;
        *a++ = st16(v);
        v = d - g * v;
        d = (float)*b;
        v += g * d;
        *b++ = st16(v);
        *x++ = d - g * v;
    }
}
#endif
static void line_run(int16_t *w, const int16_t *q, float *x, int n)   /* x into a line, what q reads out of it */
{
#ifdef __PI32V2__
    float a = *x, f;
    int32_t v;
    PI32_LINE(n, w, q, x, a, v, f);
#else
    for (; n > 0; n--) {
        *w++ = st16(*x);
        *x++ = (float)*q++;
    }
#endif
}
static void line_swap(int16_t *w, float *x, int n)     /* x into a line, what was there out of it */
{
#ifdef __PI32V2__
    float a = *x, f;
    int32_t v, h;
    PI32_SWAP(n, w, x, a, v, h, f);
#else
    for (; n > 0; n--) {
        const float o = (float)*w;
        *w++ = st16(*x);
        *x++ = o;
    }
#endif
}
static float line_pole(float *x, float z, float c, float g, int n)   /* a one-pole low-pass, and a gain after it */
{
#ifdef __PI32V2__
    float a = *x, y = x[-1], t;
    PI32_POLE(n, x, a, t, z, y, c, g);
    x[-1] = y;
#else
    for (; n > 0; n--) {
        z += (*x - z) * c;
        *x++ = z * g;
    }
#endif
    return z;
}

/* ------------------------------------------------------------- params --- */
static const char *const MODELS[FXS_NMODELS] = {"OFF", "PLATE", "BBD", "ECHO", "TAPE", "SPRNG", "HALL", "GATED", "EP3"};
static const x0x_param_t COMMON[2] = {{"MODEL", FXS_NMODELS - 1, 0, MODELS}, {"LEVEL", 127, 100, 0}};
static const x0x_param_t P_PLATE[4] = {{"DECAY", 127, 80, 0}, {"TONE", 127, 70, 0}, {"PREDLY", 127, 10, 0},
                                       {"MOD", 127, 40, 0}};
static const x0x_param_t P_BBD[4] = {{"TIME", 127, 60, 0}, {"FDBK", 127, 50, 0}, {"MOD", 127, 20, 0},
                                     {"WIDTH", 127, 64, 0}};
static const char *const HEADS[12] = {"1", "2", "3", "4", "12", "23", "34", "13", "24", "123", "234", "1234"};
static const x0x_param_t P_ECHO[4] = {{"TIME", 127, 64, 0}, {"SWELL", 127, 45, 0}, {"HEADS", 11, 11, HEADS},
                                      {"TONE", 127, 70, 0}};
static const char *const TMODES[7] = {"1", "2", "3", "12", "23", "13", "123"};
static const x0x_param_t P_TAPE[4] = {{"TIME", 127, 64, 0}, {"INTENS", 127, 45, 0}, {"MODE", 6, 3, TMODES},
                                      {"TONE", 127, 60, 0}};
static const x0x_param_t P_SPRING[4] = {{"DECAY", 127, 70, 0}, {"TONE", 127, 60, 0}, {"DRIP", 127, 70, 0},
                                        {"LENGTH", 127, 100, 0}};
static const x0x_param_t P_HALL[4] = {{"DECAY", 127, 64, 0}, {"TONE", 127, 70, 0}, {"SIZE", 127, 100, 0},
                                      {"PREDLY", 127, 20, 0}};
static const x0x_param_t P_GATED[4] = {{"HOLD", 127, 50, 0}, {"TONE", 127, 80, 0}, {"SIZE", 127, 64, 0},
                                       {"RELEAS", 127, 20, 0}};
static const x0x_param_t P_EP3[4] = {{"DELAY", 127, 50, 0}, {"REPEAT", 127, 45, 0}, {"TONE", 127, 70, 0},
                                     {"WOBBLE", 127, 30, 0}};
static const x0x_param_t P_NONE[4] = {{"-", 127, 0, 0}, {"-", 127, 0, 0}, {"-", 127, 0, 0}, {"-", 127, 0, 0}};

int fxslot_npots(void) { return FXS_NPOTS; }

const x0x_param_t *fxslot_param(int model, int i)
{
    if (i < 0 || i >= FXS_NPOTS)
        return 0;
    if (i < FXS_P1)
        return &COMMON[i];
    return model == FXS_PLATE ? &P_PLATE[i - FXS_P1]
         : model == FXS_BBD   ? &P_BBD[i - FXS_P1]
         : model == FXS_ECHO  ? &P_ECHO[i - FXS_P1]
         : model == FXS_TAPE  ? &P_TAPE[i - FXS_P1]
         : model == FXS_SPRING ? &P_SPRING[i - FXS_P1]
         : model == FXS_HALL  ? &P_HALL[i - FXS_P1]
         : model == FXS_GATED ? &P_GATED[i - FXS_P1]
         : model == FXS_EP3   ? &P_EP3[i - FXS_P1]
                              : &P_NONE[i - FXS_P1];
}

/* --------------------------------------------------------------- plate --- */
/* Dattorro's lengths at 29761 Hz, here at 22050 Hz */
#define PL_FS 22050.0f
#define PL_K (22050.0f / 29761.0f)
#define PL_PRE_MAX 1103u            /* 50 ms */
#define PL_EXC 12u                  /* the tank allpasses' excursion (Dattorro: 16 at 29.8 kHz) */
static const uint16_t PL_IN[4] = {142, 107, 379, 277};
static const uint16_t PL_AP1[2] = {672, 908}, PL_DL1[2] = {4453, 4217}, PL_AP2[2] = {1800, 2656},
                      PL_DL2[2] = {3720, 3163};
static const float PL_GIN[4] = {0.75f, 0.75f, 0.625f, 0.625f};

static uint32_t sc(uint32_t n) { return (uint32_t)((float)n * PL_K + 0.5f); }

static uint32_t plate_layout(fxs_plate_t *p)
{
    uint32_t o = 0;
    int k;
    p->pre = o; p->len_pre = PL_PRE_MAX + 2u; o += p->len_pre;
    for (k = 0; k < 4; k++) { p->ap_in[k] = o; p->len_in[k] = sc(PL_IN[k]); o += p->len_in[k]; }
    for (k = 0; k < 2; k++) {
        p->ap1[k] = o; p->len_ap1[k] = sc(PL_AP1[k]) + PL_EXC + 2u; o += p->len_ap1[k];
        p->dl1[k] = o; p->len_dl1[k] = sc(PL_DL1[k]); o += p->len_dl1[k];
        p->ap2[k] = o; p->len_ap2[k] = sc(PL_AP2[k]); o += p->len_ap2[k];
        p->dl2[k] = o; p->len_dl2[k] = sc(PL_DL2[k]); o += p->len_dl2[k];
    }
    return o;
}

/* where the output's taps are: the line (dl1, ap2, dl2 of each half) and how far back; left, then right */
static const struct { uint8_t line; uint16_t d; } PL_TAP[14] = {
    {1, 266}, {1, 2974}, {5, 1996}, {3, 1913}, {0, 1990}, {2, 187}, {4, 1066},   /* + + + - - - - */
    {0, 353}, {0, 3627}, {4, 2673}, {2, 1228}, {1, 2111}, {3, 335}, {5, 121}};
/* The tank's lines are read at their far ends, in place: a ring of one cell less than the line's length is just as late. */
NOINL static int plate_some(fxslot_t *s, float *x, float (*y)[ROW], int n)
{
    fxs_plate_t *p = &s->m.plate;
    int16_t *const m = s->mem;
    const uint32_t w = p->w;
    const float dec = p->decay;
    float aa[HALF_T + 2], *const A = aa + 1, F[2 * (HALF_T + 2)], D[HALF_T];
    uint32_t at[6], ln[6], ia[4], ip, ip2;
    const int16_t *tp[14];
    int k, t, c;
#define UPTO(i, l) (c = (int)((l) - (i)), n = c < n ? c : n)
    ip = w % p->len_pre;
    k = p->pre_d >= 0.0f && p->pre_d <= (float)PL_PRE_MAX ? (int)(uint32_t)p->pre_d : 0;
    ip2 = ip >= (uint32_t)k ? ip - (uint32_t)k : ip + p->len_pre - (uint32_t)k;
    UPTO(ip, p->len_pre);
    UPTO(ip2, p->len_pre);
    for (k = 0; k < 4; k++) {
        ia[k] = w % (p->len_in[k] - 1u);
        UPTO(ia[k], p->len_in[k] - 1u);
    }
    for (k = 0; k < 6; k++) {
        ln[k] = (k < 2 ? p->len_dl1[k] : k < 4 ? p->len_ap2[k - 2] : p->len_dl2[k - 4]) - 1u;
        at[k] = w % ln[k];
        UPTO(at[k], ln[k]);
    }
    for (k = 0; k < 14; k++) {
        const uint32_t l = PL_TAP[k].line, d = sc(PL_TAP[k].d), i = at[l] >= d ? at[l] - d : at[l] + ln[l] - d;
        UPTO(i, ln[l]);
        tp[k] = m + (l < 2 ? p->dl1[l] : l < 4 ? p->ap2[l - 2] : p->dl2[l - 4]) + i;
    }
#undef UPTO
    /* predelay, bandwidth, input diffusion */
    line_run(m + p->pre + ip, m + p->pre + ip2, x, n);
    p->bwz = line_pole(x, p->bwz, p->bw, 1.0f, n);
    slot_ap2(m + p->ap_in[0] + ia[0], m + p->ap_in[1] + ia[1], x, -PL_GIN[0], n);
    slot_ap2(m + p->ap_in[2] + ia[2], m + p->ap_in[3] + ia[3], x, -PL_GIN[2], n);
    /* the tank: two halves, each feeding the other: the second gets this tick's, the first the last one's */
    for (k = 0; k < 2; k++) {
        const int16_t *q = m + p->dl2[k] + at[4 + k];
        float *f = F + (k ? 0 : HALF_T + 2), *g = f + 1;
        f[0] = p->fb[k];
#ifdef __PI32V2__
        {
            int32_t h = *q++;
            float a, b = f[0];
            c = n;
            g = f;
            PI32_READ(c, q, g, h, a, b, dec);
            *g = b;
        }
#else
        for (t = 0; t < n; t++)
            *g++ = (float)*q++ * dec;
#endif
        p->fb[k] = f[n];
    }
    for (t = 0; t < n; t++) {
        p->lfo += p->lfo_inc;
        if (p->lfo > 1.0f)
            p->lfo -= 2.0f;
        D[t] = fm_sin_pi(p->lfo * FM_PI) * p->mod_d;
    }
    if (!(fm_fabsf(p->lfo) <= 2.0f && fm_fabsf(p->mod_d) <= (float)PL_EXC))
        for (t = 0; t < n; t++)                        /* (places outside the line: engine.c's guard starts it anew) */
            D[t] = 0.0f;
    for (k = 0; k < 2; k++) {
        const float *f = F + (k ? HALF_T + 3 : 0);
        const float d0 = (float)sc(PL_AP1[k]);
        const int32_t len = (int32_t)p->len_ap1[k];
        const int16_t *const b = m + p->ap1[k];
        int32_t i = (int32_t)(w % (uint32_t)len);
        float *a = A;
        for (t = 0; t < n; t++) {                      /* decay diffusion 1: -0.7 */
            const float d = d0 + (k ? -D[t] : D[t]) + (float)PL_EXC * 0.5f;
            const int32_t di = (int32_t)d;
            const float fr = d - (float)di;
            int32_t r = i - di;
            float z, u, v;
            r += r < 0 ? len : 0;
            z = (float)b[r];
            r = r ? r - 1 : len - 1;
            u = (float)b[r];
            z += (u - z) * fr;
            v = x[t] + *f++ + 0.7f * z;
            m[p->ap1[k] + (uint32_t)i] = st16(v);
            *a++ = z - 0.7f * v;
            i = i + 1 == len ? 0 : i + 1;
        }
        line_swap(m + p->dl1[k] + at[k], A, n);
        p->lp[k] = line_pole(A, p->lp[k], 1.0f - p->damp, dec, n);
        {
            int16_t *q = m + p->ap2[k] + at[2 + k], *o = m + p->dl2[k] + at[4 + k];
            a = A;
            for (t = 0; t < n; t++) {                  /* decay diffusion 2: 0.5 */
                const float z = (float)*q, v = *a++ - 0.5f * z;
                *q++ = st16(v);
                *o++ = st16(z + 0.5f * v);
            }
        }
    }
    /* Dattorro's output taps (left from both halves, right likewise): sums of whole steps */
    for (k = 0; k < 2; k++) {
        const int16_t *const *q = tp + 7 * k, *a = q[0], *b = q[1], *d = q[2], *e = q[3], *f = q[4], *g = q[5], *h = q[6];
        float *o = &y[0][8 + k];
        for (t = 0; t < n; t++, o += ROW)
            *o = (float)(*a++ + *b++ + *d++ - *e++ - *f++ - *g++ - *h++) * 0.6f;
    }
    p->w = w + (uint32_t)n >= 0x40000000u ? 0u : w + (uint32_t)n;   /* (wraps every 13.5 hours: one jump in the lines) */
    return n;
}
NOINL static void plate_ticks(fxslot_t *s, float *x, float (*y)[ROW], int n)
{
    while (n > 0) {
        DSP_POLL();
        const int k = plate_some(s, x, y, n);
        x += k;
        y += k;
        n -= k;
    }
}

static void plate_update(fxslot_t *s)
{
    fxs_plate_t *p = &s->m.plate;
    float d = (float)s->now[FXS_P1] / 127.0f, t = (float)s->now[FXS_P2] / 127.0f;
    p->decay = 0.2f + 0.78f * d;                       /* Dattorro's 0.5 is ~2 s; 0.98 is very long */
    p->damp = 0.9f * (1.0f - t);                       /* TONE 127: no damping */
    p->bw = 0.3f + 0.69f * t;
    p->pre_d = (float)s->now[FXS_P3] / 127.0f * (float)PL_PRE_MAX;
    p->mod_d = (float)s->now[FXS_P4] / 127.0f * (float)PL_EXC * 0.5f;
    p->lfo_inc = 2.0f * 1.0f / PL_FS;                  /* ~1 Hz */
}

static void plate_process(fxslot_t *s, const float *in, float *out_l, float *out_r, int n)
{
    half_run(s, &s->m.plate.half_in, &s->m.plate.phase, plate_ticks, 0, in, out_l, out_r, n);
    if (!s->more)
        lowcut_flush(s);
}

/* ----------------------------------------------------------------- BBD --- */
#define BBD_STAGES 4096u            /* samples per side: two MN3005 in series (8192 stages, two per sample) */
#define BBD_MIN_S 0.030f
#define BBD_MAX_S 0.550f

static void bbd_update(fxslot_t *s)
{
    fxs_bbd_t *b = &s->m.bbd;
    float tp = (float)s->now[FXS_P1] / 127.0f;
    float sec = BBD_MIN_S * fm_powf(BBD_MAX_S / BBD_MIN_S, tp);
    float fclk = (float)BBD_STAGES / sec;              /* the BBD's sample rate: its clock */
    b->inc_tgt = fclk / FS;
    b->fb = (float)s->now[FXS_P2] / 127.0f * 1.05f;    /* past 1: runaway, as the original, tamed by the clip */
    b->mod = (float)s->now[FXS_P3] / 127.0f * 0.012f;  /* clock wobble: up to +-1.2 % */
    b->lfo_inc = 2.0f * 0.6f / FS;
    b->width = (float)s->now[FXS_P4] / 127.0f;
    /* the filters before and after the chip follow the clock, as the BBD's own Nyquist does: 0.4 of
     * its clock (about 3 kHz at the longest time, as on the DMM), at most 6 kHz */
    {
        float fc = fm_minf(0.4f * fclk, 6000.0f);
        fxs_bq_t q;
        bq_lowpass(&q, fc, FS, 0.7071f);
        bq_retune(&b->aa, &q, b->aas, 2);
        bq_retune(&b->rc, &q, b->rcs, 2);
    }
}

static void bbd_process(fxslot_t *s, const float *in, float *out_l, float *out_r, int n)
{
    fxs_bbd_t *b = &s->m.bbd;
    int16_t *m = s->mem;
    const uint32_t len = b->len;
    float g = s->lcur;
    const float dg = (s->level - g) / (float)n, fb = b->fb, w = b->width;
    int i, k, left = 0; float M = 0.0f, dM = 0.0f, ddM = 0.0f;
    if (b->inc == 0.0f)
        b->inc = b->inc_tgt;
    for (i = 0; i < n; i++) {
        float lfo, inc, x[2];
        g += dg;
        b->inc += (b->inc_tgt - b->inc) * 0.0005f;     /* the TIME knob glides: pitch bends, as on the DMM */
        if (!left) {
            const float h = 32.0f, p0 = b->lfo, A = fm_sin_pi(p0 * FM_PI);
            float p1 = p0 + 0.5f * h * b->lfo_inc, p2 = p0 + h * b->lfo_inc, B, C, w0, w1;
            p1 -= p1 > 1.0f ? 2.0f : 0.0f; p2 -= p2 > 1.0f ? 2.0f : 0.0f;
            B = fm_sin_pi(p1 * FM_PI); C = fm_sin_pi(p2 * FM_PI);
            w0 = (4.0f * B - 3.0f * A - C) / h; w1 = 2.0f * (A + C - 2.0f * B) / (h * h);
            M = A; dM = w0 + w1; ddM = 2.0f * w1; left = i ? 32 : 32 - s->at;
        }
        left--;
        b->lfo += b->lfo_inc;
        if (b->lfo > 1.0f)
            b->lfo -= 2.0f;
        M += dM; dM += ddM; lfo = M;
        inc = b->inc * (1.0f + b->mod * lfo);
        /* into the chip: the send plus each side's feedback (crossed by WIDTH: ping-pong at 127) */
        x[0] = in[i] + fb * ((1.0f - w) * b->fbk[0] + w * b->fbk[1]);
        x[1] = in[i] * (1.0f - w) + fb * ((1.0f - w) * b->fbk[1] + w * b->fbk[0]);
        for (k = 0; k < 2; k++) {
            float v = bq_tick(&b->aa, &b->aas[k], x[k]);
            if (i == n - 1) {                          /* (for bq_retune) */
                b->aas[k].x = x[k];
                b->aas[k].y = v;
            }
            b->hold[k] = v;
        }
        b->ph += inc;
        while (b->ph >= 1.0f) {                        /* a bucket clocks: in at the front, out at the back */
            uint32_t p = b->pos;
            b->ph = b->ph > 64.0f ? 0.0f : b->ph - 1.0f;   /* (never so far: but this ends whatever it is) */
            for (k = 0; k < 2; k++) {
                int16_t *line = m + (uint32_t)k * len;
                b->prev[k] = b->last[k];
                b->last[k] = (float)line[p] * IQ16;
                { float v = fm_clampf(b->hold[k], -1.5f, 1.5f); line[p] = to16(v - v * v * v * (1.0f / 6.75f)); }
            }
            b->pos = p + 1u >= len ? 0u : p + 1u;
        }
        for (k = 0; k < 2; k++) {                      /* the sample-and-hold output, reconstructed */
            float y = b->prev[k] + (b->last[k] - b->prev[k]) * b->ph;
            if (i == n - 1)
                b->rcs[k].x = y;
            y = bq_tick(&b->rc, &b->rcs[k], y);
            if (i == n - 1)
                b->rcs[k].y = y;
            b->dc[k] += (y - b->dc[k]) * 0.0028f;      /* coupled by a capacitor (~20 Hz): past unity feedback */
            y -= b->dc[k];                             /* an offset would latch and stay */
            b->fbk[k] = y;
            (k ? out_r : out_l)[i] += y * g;
        }
    }
    if (s->more)
        return;
    for (k = 0; k < 2; k++) {
        b->aas[k].z1 = fm_flush(b->aas[k].z1); b->aas[k].z2 = fm_flush(b->aas[k].z2);
        b->dc[k] = fm_flush(b->dc[k]);
        b->rcs[k].z1 = fm_flush(b->rcs[k].z1); b->rcs[k].z2 = fm_flush(b->rcs[k].z2);
    }
}

/* ---------------------------------------------------------------- ECHO --- */
/* The drum: ECHO_CELLS cells, heads ECHO_HEAD cells apart behind the record head (the erase head
 * sits in the gap after head 4). TIME 64 = 75 ms between heads (300 ms at head 4, the Echorec 2's
 * figure); 0..127 spans half to double speed. */
#define ECHO_CELLS 8192u
#define ECHO_HEAD 1800u
#define ECHO_NOM_S 0.075f
/* head masks per HEADS position, bit k = head k+1 */
static const uint8_t ECHO_MASK[12] = {1, 2, 4, 8, 3, 6, 12, 5, 10, 7, 14, 15};

/* TAPE: the RE-201's heads sit at about 1 : 1.96 : 2.85; TIME 64 = 90 ms to head 1 (45 .. 180 ms) */
#define TAPE_NOM_S 0.090f
static const uint16_t TAPE_OFF[3] = {1800, 3528, 5130};
static const uint8_t TAPE_MASK[7] = {1, 2, 4, 3, 6, 5, 7};

static void echo_update(fxslot_t *s)
{
    fxs_echo_t *e = &s->m.echo;
    const int tape = s->model == FXS_TAPE;
    float tp = (float)s->now[FXS_P1] / 127.0f;
    float sec = (tape ? TAPE_NOM_S : ECHO_NOM_S) * fm_powf(4.0f, tp - 0.5f);   /* echo: 37.5 .. 150 ms per head */
    float fcell = (float)ECHO_HEAD / sec;              /* cells per second */
    int mask = tape ? TAPE_MASK[s->now[FXS_P3] > 6 ? 6 : s->now[FXS_P3]]
                    : ECHO_MASK[s->now[FXS_P3] > 11 ? 11 : s->now[FXS_P3]];
    int k, nh = 0;
    for (k = 0; k < 4; k++)
        e->off[k] = tape ? (k < 3 ? TAPE_OFF[k] : TAPE_OFF[2]) : ECHO_HEAD * (uint32_t)(k + 1);
    e->inc_tgt = fcell / FS;
    e->swell = (float)s->now[FXS_P2] / 127.0f * 1.1f;  /* past ~0.9: runaway, held by the tape-like clip */
    e->wow = tape ? 0.004f : 0.003f;                   /* the drum's (or the capstan's) slow wobble */
    e->lfo_inc = 2.0f * (tape ? 0.5f : 0.7f) / FS;
    e->flut = tape ? 0.0015f : 0.0f;                   /* tape flutter, ~6.5 Hz */
    e->finc = 2.0f * 6.5f / FS;
    e->drive = tape ? 1.4f : 0.8f;
    e->hp_k = tape ? 0.0170f : 0.0128f;                /* feedback low cut: ~120 Hz tape, ~90 Hz drum */
    {
        float t = (float)s->now[FXS_P4] / 127.0f;
        e->tone = 1.0f - fm_expf(-FM_TWO_PI * (1200.0f * fm_powf(8.0f, t)) / FS);  /* 1.2 .. 9.6 kHz */
    }
    {
        fxs_bq_t q;
        bq_lowpass(&q, fm_minf(0.42f * fcell, 7000.0f), FS, 0.6f);
        bq_retune(&e->gap, &q, e->gaps, 1);
    }
    for (k = 0; k < 4; k++)
        nh += (mask >> k) & 1;
    for (k = 0; k < 4; k++) {
        float on = (float)((mask >> k) & 1);
        float sum = on / (float)(nh ? nh : 1);
        float l = (k & 1) ? 0.35f : 1.0f, r = (k & 1) ? 1.0f : 0.35f;
        if (nh == 1)
            l = r = 0.75f;                             /* one head alone sits in the middle */
        e->to[0][k] = on * l * (nh > 1 ? 0.8f : 1.0f);
        e->to[1][k] = on * r * (nh > 1 ? 0.8f : 1.0f);
        e->to[2][k] = sum;
        if (!s->seen) {
            e->gl[k] = e->to[0][k];
            e->gr[k] = e->to[1][k];
            e->fbg[k] = e->to[2][k];
        } else if (e->gl[k] != e->to[0][k] || e->gr[k] != e->to[1][k] || e->fbg[k] != e->to[2][k])
            e->moving = 1;
    }
}

static void echo_flush(fxs_echo_t *e)
{
    e->gaps[0].z1 = fm_flush(e->gaps[0].z1); e->gaps[0].z2 = fm_flush(e->gaps[0].z2);
    e->hp_z = fm_flush(e->hp_z);
    e->tz[0] = fm_flush(e->tz[0]); e->tz[1] = fm_flush(e->tz[1]);
}
static __attribute__((noinline)) void echo_slow(fxslot_t *s, const float *in, float *out_l, float *out_r, int n)
{
    fxs_echo_t *e = &s->m.echo;
    int16_t *m = s->mem;
    float g = s->lcur;                                 /* LEVEL, gliding over the stretch */
    const float dg = (s->level - g) / (float)n;
    int i, k;
    if (e->inc == 0.0f)
        e->inc = e->inc_tgt;
    for (i = 0; i < n; i++) {
        float heads[4], fb = 0.0f, x, l = 0.0f, r = 0.0f;
        g += dg;
        if (e->moving) {                               /* HEADS: they fade in and out (~5 ms) */
            float d = 0.0f;
            for (k = 0; k < 4; k++) {
                e->gl[k] += (e->to[0][k] - e->gl[k]) * 0.0045f;
                e->gr[k] += (e->to[1][k] - e->gr[k]) * 0.0045f;
                e->fbg[k] += (e->to[2][k] - e->fbg[k]) * 0.0045f;
                d += fm_fabsf(e->to[0][k] - e->gl[k]) + fm_fabsf(e->to[1][k] - e->gr[k]) + fm_fabsf(e->to[2][k] - e->fbg[k]);
            }
            if (d < 1e-4f) {
                e->moving = 0;
                for (k = 0; k < 4; k++) {
                    e->gl[k] = e->to[0][k];
                    e->gr[k] = e->to[1][k];
                    e->fbg[k] = e->to[2][k];
                }
            }
        }
        e->inc += (e->inc_tgt - e->inc) * 0.0003f;     /* the motor takes a moment to change speed */
        e->lfo += e->lfo_inc;
        if (e->lfo > 1.0f)
            e->lfo -= 2.0f;
        for (k = 0; k < 4; k++) {                      /* what each head reads now */
            float y = e->prev[k] + (e->last[k] - e->prev[k]) * e->ph;
            heads[k] = y;
            fb += y * e->fbg[k];
        }
        /* the feedback path loses lows (the Echorec's thin repeats): one-pole high-pass ~90 Hz */
        e->hp_z += (fb - e->hp_z) * e->hp_k;
        fb -= e->hp_z;
        x = in[i] + e->swell * fb;
        e->gaps[0].x = x;
        x = bq_tick(&e->gap, &e->gaps[0], x);
        e->gaps[0].y = x;
        e->hold = fm_tanhf(x * e->drive) / e->drive;   /* the drum saturates gently, tape harder */
        e->fph += e->finc;
        if (e->fph > 1.0f)
            e->fph -= 2.0f;
        e->ph += e->inc * (1.0f + e->wow * fm_sin_pi(e->lfo * FM_PI) + e->flut * fm_sin_pi(e->fph * FM_PI));
        while (e->ph >= 1.0f) {                        /* the drum moves a cell */
            uint32_t p = e->pos;
            e->ph = e->ph > 64.0f ? 0.0f : e->ph - 1.0f;
            for (k = 0; k < 4; k++) {
                uint32_t off = e->off[k];
                uint32_t q = p >= off ? p - off : p + ECHO_CELLS - off;
                e->prev[k] = e->last[k];
                e->last[k] = (float)m[q] * IQ16;
            }
            m[p] = to16(e->hold);
            e->pos = p + 1u >= ECHO_CELLS ? 0u : p + 1u;
        }
        for (k = 0; k < 4; k++) {
            l += heads[k] * e->gl[k];
            r += heads[k] * e->gr[k];
        }
        e->tz[0] += (l - e->tz[0]) * e->tone;
        e->tz[1] += (r - e->tz[1]) * e->tone;
        out_l[i] += e->tz[0] * g;
        out_r[i] += e->tz[1] * g;
    }
    if (!s->more)
        echo_flush(e);
}


/* 1 + the wobble at both its phases, which then go on by half of h samples */
static __attribute__((noinline)) float echo_wob(fxs_echo_t *e, float h)
{
    const float a = 1.0f + e->wow * fm_sin_pi(e->lfo * FM_PI) + e->flut * fm_sin_pi(e->fph * FM_PI);
    e->lfo += e->lfo_inc * h * 0.5f;
    e->lfo -= e->lfo > 1.0f ? 2.0f : 0.0f;
    e->fph += e->finc * h * 0.5f;
    e->fph -= e->fph > 1.0f ? 2.0f : 0.0f;
    return a;
}
static __attribute__((noinline)) void echo_process(fxslot_t *s, const float *in, float *out_l, float *out_r, int n)
{
    fxs_echo_t *e = &s->m.echo;
    int16_t *m = s->mem;
    int at = s->at;
    for (; n > 0 && (e->moving || e->inc == 0.0f); at = 0) {     /* (up to the next 32: the same whole and in pieces) */
        const int c = n < 32 - at ? n : 32 - at;
        echo_slow(s, in, out_l, out_r, c);
        in += c;
        out_l += c;
        out_r += c;
        n -= c;
    }
    if (n <= 0)
        return;
    float g = s->lcur, S[3], P[3], G[3][4];
    const float dg = (s->level - g) / (float)n;
    int i, k, j;
    for (k = 0; k < 4; k++) { G[0][k] = e->fbg[k]; G[1][k] = e->gl[k]; G[2][k] = e->gr[k]; }
    for (j = 0; j < 3; j++) { S[j] = P[j] = 0.0f; for (k = 0; k < 4; k++) { S[j] += e->last[k] * G[j][k]; P[j] += e->prev[k] * G[j][k]; } }
    float ph = e->ph, inc = e->inc, hz = e->hp_z, t0 = e->tz[0], t1 = e->tz[1], z1 = e->gaps[0].z1, z2 = e->gaps[0].z2, x = 0, xi = 0, D0 = S[0]-P[0], D1 = S[1]-P[1], D2 = S[2]-P[2];
    const fxs_bq_t q = e->gap; const float dr = 16.0f * e->drive, idr = 1.0f / e->drive; uint32_t p = e->pos;
    const int nh = (e->to[2][3] != 0.0f) ? 4 : (e->to[2][2] != 0.0f) ? 3 : (e->to[2][1] != 0.0f) ? 2 : 1;
    for (i = 0; i < n;) {
        const int to = i ? 32 : 32 - at; int c = n - i < to ? n - i : to; float h = (float)c, a, b, d, w0, w1, dw, ddw;
        /* the wobble: a parabola over up to 32 samples */
        a = echo_wob(e, h);
        b = echo_wob(e, h);
        d = echo_wob(e, 0.0f);
        w0 = 4.0f * b - 3.0f * a - d; w1 = 2.0f * (a + d - 2.0f * b); w0 /= h; w1 /= h * h;
        dw = w0 + w1; ddw = 2.0f * w1; a += dw; dw += ddw;    /* value at 1, step from 1 to 2 */
        for (; c > 0; c--, i++) {
            float fb, l, r, y;
            g += dg; inc += (e->inc_tgt - inc) * 0.0003f;
            fb = P[0] + D0 * ph; l = P[1] + D1 * ph; r = P[2] + D2 * ph;
            hz += (fb - hz) * e->hp_k; fb -= hz;
            xi = in[i] + e->swell * fb;
            y = q.b0 * xi + z1; z1 = q.b1 * xi - q.a1 * y + z2; z2 = q.b2 * xi - q.a2 * y; x = y;
            ph += inc * a; a += dw; dw += ddw;
            if (ph >= 1.0f) {
                const float hold = ce_qtanh(y * dr) * idr;
                do {
                    ph = ph > 64.0f ? 0.0f : ph - 1.0f;    /* (a spoilt number: it must end by itself) */
                    P[0] = S[0]; P[1] = S[1]; P[2] = S[2]; S[0] = S[1] = S[2] = 0.0f;
                    for (k = 0; k < nh; k++) { const uint32_t o = e->off[k], z = p >= o ? p - o : p + ECHO_CELLS - o; const float v = (float)m[z];
                        S[0] += v * G[0][k]; S[1] += v * G[1][k]; S[2] += v * G[2][k]; }
                    S[0] *= IQ16; S[1] *= IQ16; S[2] *= IQ16;
                    m[p] = to16(hold); p = p + 1u >= ECHO_CELLS ? 0u : p + 1u;
                } while (ph >= 1.0f);
                D0 = S[0]-P[0]; D1 = S[1]-P[1]; D2 = S[2]-P[2];
            }
            t0 += (l - t0) * e->tone; t1 += (r - t1) * e->tone;
            out_l[i] += t0 * g; out_r[i] += t1 * g;
        }
    }
    for (k = 0; k < 4; k++) { const uint32_t o = e->off[k] + 1u, o2 = o + 1u; e->last[k] = (float)m[p >= o ? p - o : p + ECHO_CELLS - o] * IQ16; e->prev[k] = (float)m[p >= o2 ? p - o2 : p + ECHO_CELLS - o2] * IQ16; }
    e->pos = p; e->ph = ph; e->inc = inc; e->hp_z = hz; e->tz[0] = t0; e->tz[1] = t1;
    e->gaps[0].z1 = z1; e->gaps[0].z2 = z2; e->gaps[0].x = xi; e->gaps[0].y = x;
    if (!s->more)
        echo_flush(e);
}
/* -------------------------------------------------------------- SPRING --- */
/* Two springs of about 33 and 41 ms round trip at LENGTH 127 (a long Accutronics 4-type tank),
 * down to 55 % at LENGTH 0. */
#define SPR_FS 22050.0f
static const uint16_t SPR_MAX[2] = {728, 904};

static void spring_update(fxslot_t *s)
{
    fxs_spring_t *p = &s->m.spring;
    float d = (float)s->now[FXS_P1] / 127.0f, t = (float)s->now[FXS_P2] / 127.0f;
    float lenf = 0.55f + 0.45f * (float)s->now[FXS_P4] / 127.0f;
    int k;
    for (k = 0; k < 2; k++) {
        p->to[k] = (uint32_t)((float)SPR_MAX[k] * lenf);   /* (LENGTH glides there: spring_tick) */
        if (!s->seen)
            p->len[k] = p->to[k];
    }
    /* feedback per round trip for RT60 of 0.6 .. 4 s */
    {
        float rt = 0.6f * fm_powf(4.0f / 0.6f, d), trip = (float)p->to[0] / SPR_FS;
        p->fb = fm_db2lin(-60.0f * trip / rt);
    }
    p->lp_k = 1.0f - fm_expf(-FM_TWO_PI * (1800.0f * fm_powf(3.0f, t)) / SPR_FS);   /* 1.8 .. 5.4 kHz */
    p->a = -(0.5f + 0.35f * (float)s->now[FXS_P3] / 127.0f);   /* pole at +0.5 .. +0.85: lows lag */
}

static float spring_line(float *p, float a, float v)   /* dispersion: the lows come back later */
{
    int j = SPR_AP;
#ifdef __PI32V2__
    float *P = p + 1, q = p[0], u = p[-1], t;          /* (p[-1]: written back as it is) */
    PI32_SPRING(j, P, q, u, t, v, a);
    P[-2] = u;
#else
    for (; j > 0; j--) {
        float u = v - a * *p;
        v = a * u + *p;
        *p++ = u;
    }
#endif
    return v;
}
/* n ticks, one spring after the other, in the lines' steps; where a line wraps or LENGTH moves, they end early. No line is
 * shorter than HALF_T. */
static int spring_some(fxslot_t *s, const float *x, float (*y)[ROW], int n)
{
    fxs_spring_t *p = &s->m.spring;
    int k, t;
    for (k = 0; k < 2; k++) {
        const uint32_t i = p->w[k], len = p->len[k];
        int e = (int)(i >= len ? SPR_MAX[k] - i : len - i);   /* its write's or its read's end */
        n = e < n ? e : n;
        e = (int)(SPR_MAX[k] - i);
        n = e < n ? e : n;
        if (len != p->to[k])
            n = 1;
    }
    p->tick += (uint8_t)n;
    if ((p->tick & 3u) == 0)                           /* the spring stretches a sample at a time */
        for (k = 0; k < 2; k++)
            p->len[k] += p->len[k] < p->to[k] ? 1u : p->len[k] > p->to[k] ? ~0u : 0u;
    for (k = 0; k < 2; k++) {
        const uint32_t i = p->w[k], len = p->len[k];
        int16_t *m = s->mem + (uint32_t)k * SPR_MAX[1], *w = m + i;
        const int16_t *q = m + (i >= len ? i - len : i + SPR_MAX[k] - len);   /* the far end, len samples ago */
        float ld = p->ld[k], dc = p->dc[k], lp = p->lp[k], hp = p->hp[k], *o = &y[0][8 + k];
        const float fb = p->fb, lk = p->lp_k, a = p->a;
        for (t = 0; t < n; t++, o += ROW) {
            float v = spring_line(p->ap[k], a, (float)*q++);
            ld += (v - ld) * 0.86f;                    /* the spring's own damping of the top (~7 kHz) */
            dc += (ld - dc) * 0.0057f;                 /* and no DC round the loop (~20 Hz) */
            v = ld - dc;
            *w++ = st16(fm_tanhf((x[t] + fb * v) * IQ16) * Q16);   /* back in at the near end (the drive coil) */
            lp += (v - lp) * lk;                       /* the pickup's top end (TONE) */
            hp += (lp - hp) * 0.025f;                  /* and its missing bass (~90 Hz) */
            *o = lp - hp;
        }
        p->ld[k] = ld; p->dc[k] = dc; p->lp[k] = lp; p->hp[k] = hp;
        p->w[k] = i + (uint32_t)n >= SPR_MAX[k] ? 0u : i + (uint32_t)n;
    }
    return n;
}
NOINL static void spring_ticks(fxslot_t *s, float *x, float (*y)[ROW], int n)
{
    while (n > 0) {
        DSP_POLL();
        const int k = spring_some(s, x, y, n);
        x += k;
        y += k;
        n -= k;
    }
}

static void spring_process(fxslot_t *s, const float *in, float *out_l, float *out_r, int n)
{
    fxs_spring_t *p = &s->m.spring;
    int k, j;
    half_run(s, &p->half_in, &p->phase, spring_ticks, 0, in, out_l, out_r, n);
    if (s->more)
        return;
    for (k = 0; k < 2; k++) {
        p->lp[k] = flush_st(p->lp[k]); p->hp[k] = flush_st(p->hp[k]);
        p->ld[k] = flush_st(p->ld[k]); p->dc[k] = flush_st(p->dc[k]);
        for (j = 0; j < SPR_AP; j++)
            p->ap[k][j] = flush_st(p->ap[k][j]);
    }
    lowcut_flush(s);
}

/* ----------------------------------------------------------- HALL, GATED --- */
/* Line lengths at 22.05 kHz for SIZE 127 (about 50 to 116 ms: a large hall), mutually prime; SIZE 0
 * is 40 % of that. Then the four input diffusers and a 50 ms predelay. */
#define FDN_FS 22050.0f
static const uint16_t FDN_MAX[FDN_N + 5] = {1103, 1303, 1499, 1693, 1879, 2099, 2309, 2557,
                                            142, 107, 379, 277, 1103};
#define FDN_PRE (FDN_N + 4)

static uint32_t fdn_layout(fxs_fdn_t *f)
{
    uint32_t b = 0;
    int k;
    for (k = 0; k < FDN_N + 5; k++) {
        f->base[k] = b;
        f->max[k] = f->len[k] = FDN_MAX[k];
        b += FDN_MAX[k];
    }
    return b;
}

static void fdn_update(fxslot_t *s)
{
    fxs_fdn_t *f = &s->m.fdn;
    const int gated = s->model == FXS_GATED;
    float t = (float)s->now[FXS_P2] / 127.0f;
    float size = 0.4f + 0.6f * (float)s->now[FXS_P3] / 127.0f;
    float rt = gated ? 2.5f : 0.8f * fm_powf(10.0f, (float)s->now[FXS_P1] / 127.0f);   /* hall: 0.8 .. 8 s */
    int k;
    f->room = 0;                                       /* (looked at again: fdn_half) */
    for (k = 0; k < FDN_N; k++) {
        f->to[k] = (uint16_t)((float)f->max[k] * size);    /* (SIZE glides there: fdn_bend) */
        if (!s->seen)
            f->len[k] = f->to[k];
        f->g[k] = fm_db2lin(-60.0f * (float)f->to[k] / FDN_FS / rt);   /* Jot: same RT in every line */
    }
    f->damp = 1.0f - fm_expf(-FM_TWO_PI * (2000.0f * fm_powf(5.0f, t)) / FDN_FS);   /* 2 .. 10 kHz */
    if (gated) {
        f->hold_n = (0.05f + 0.55f * (float)s->now[FXS_P1] / 127.0f) * FS;      /* 50 .. 600 ms */
        f->rel_k = 1.0f - fm_expf(-1.0f / ((0.004f + 0.25f * (float)s->now[FXS_P4] / 127.0f) * FS));
        f->pre_n = 0.0f;
    } else {
        f->pre_n = (float)(uint32_t)((float)s->now[FXS_P4] / 127.0f * (float)(FDN_MAX[FDN_PRE] - 1u));
    }
}

/* n ticks of line k while SIZE moves its end, a sample every fourth tick towards f->to (a bend): what comes out, damped, into o. A line is a ring of
 * its longest length, read len behind the write (at len == max, where it is about to write) */
static void fdn_bend(fxs_fdn_t *f, const int16_t *m, int k, float *o, int n)
{
    const float g = f->g[k], c = f->damp;
    float z = f->lp[k];
    uint32_t i = f->w[k], len = f->len[k];
    int left = (int)(((uint32_t)k - f->tick - 1u) & 3u);     /* ticks until it moves */
    m += f->base[k];
    for (; n; n--, i++, o += ROW) {
        if (!left--) {
            len += len < f->to[k] ? 1u : len > f->to[k] ? ~0u : 0u;
            left = 3;
        }
        z += ((float)m[i >= len ? i - len : i + f->max[k] - len] * g - z) * c;
        *o = z;
    }
    f->len[k] = (uint16_t)len;
    f->lp[k] = z;
}
/* the predelay while PREDLY glides, a quarter of a sample at a time: a ring read pre_c behind the write */
static void fdn_slide(fxs_fdn_t *f, int16_t *m, float *x, int n)
{
    const uint32_t len = f->len[FDN_PRE];
    uint32_t i = f->w[FDN_PRE];
    m += f->base[FDN_PRE];
    for (; n; n--, i++, x++) {
        const float dd = f->pre_n - f->pre_c;
        uint32_t d, q;
        float fr, v;
        f->pre_c = fm_fabsf(dd) <= 0.25f ? f->pre_n : f->pre_c + (dd > 0.0f ? 0.25f : -0.25f);
        d = (uint32_t)f->pre_c;
        fr = f->pre_c - (float)d;
        q = i >= d ? i - d : i + len - d;
        m[i] = st16(*x);
        v = (float)m[q];
        *x = v + ((float)m[q ? q - 1u : len - 1u] - v) * fr;
    }
}
static void fdn_mix(float (*y)[ROW], int n)            /* the output, and the Hadamard */
{
#ifdef __PI32V2__
    float *Y = y[0], *const E = y[n], a = Y[0], b = Y[2], c, d, e, f, g, p, q, s, t;
    const float half = 0.5f;
    PI32_HADAMARD(Y, E, a, b, c, d, e, f, g, p, q, s, t, half);
#else
    for (; n > 0; n--, y++) {
        float *Y = *y, a0 = Y[0], a1 = Y[1], a2 = Y[2], a3 = Y[3], a4 = Y[4], a5 = Y[5], a6 = Y[6], a7 = Y[7], b;
        Y[8] = a0 - a2 + a4 - a6 + 0.5f * (a1 - a5);
        Y[9] = a1 - a3 + a5 - a7 + 0.5f * (a2 - a6);
#define BF(p, q) (b = p - q, p = p + q, q = b)
        BF(a0, a1); BF(a2, a3); BF(a4, a5); BF(a6, a7);
        BF(a0, a2); BF(a1, a3); BF(a4, a6); BF(a5, a7);
        BF(a0, a4); BF(a1, a5); BF(a2, a6); BF(a3, a7);
#undef BF
        Y[0] = a0; Y[1] = a1; Y[2] = a2; Y[3] = a3; Y[4] = a4; Y[5] = a5; Y[6] = a6; Y[7] = a7;
    }
#endif
}
/* n ticks whose lines don't wrap (n: at most f->room): line after line, not tick after tick. No line
 * is shorter than HALF_T, so what a stretch reads is never what it writes. x: the input, in the lines' steps, as all of it
 * is; x[-1] and x[n] are there too, free. */
NOINL static void fdn_ticks(fxslot_t *s, float *x, float (*y)[ROW], int n)   /* (y[-1] and y[n] are free too) */
{
    fxs_fdn_t *f = &s->m.fdn;
    int16_t *m = s->mem;
    int k, t;
    if (f->pre_c != f->pre_n) {
        fdn_slide(f, m, x, n);
    } else {
        const uint32_t i = f->w[FDN_PRE], d = (uint32_t)f->pre_c;
        int16_t *w = m + f->base[FDN_PRE] + i;
        line_run(w, i >= d ? w - d : w - d + f->len[FDN_PRE], x, n);
    }
    for (k = FDN_N; k < FDN_N + 4; k += 2)
        slot_ap2(m + f->base[k] + f->w[k], m + f->base[k + 1] + f->w[k + 1], x, k < FDN_N + 2 ? 0.7f : 0.6f, n);
    for (k = 0; k < FDN_N; k++) {
        const uint32_t i = f->w[k], len = f->len[k];
        const int16_t *q = m + f->base[k] + (i >= len ? i - len : i + f->max[k] - len);
        const float g = f->g[k], c = f->damp;
        float z = f->lp[k], *o;
        if (len != f->to[k]) {
            fdn_bend(f, m, k, &y[0][k], n);
            continue;
        }
#ifdef __PI32V2__
        int32_t h = *q++;
        t = n;
        o = &y[-1][k];
        {
            float a;
            PI32_DAMP(t, q, o, h, a, z, g, c, ROW);
        }
        *o = z;
#else
        o = &y[0][k];
        for (t = 0; t < n; t++, o += ROW) {
            z += ((float)*q++ * g - z) * c;
            *o = z;
        }
#endif
        f->lp[k] = z;
    }
    fdn_mix(y, n);
#ifdef __PI32V2__
    {
        const float *X = x, half = 0.5f;
        float *Y = x - 1, a = *X++, b = 0.0f;
        t = n;
        PI32_SCALE(t, X, Y, a, b, half);
        *Y = b;
    }
#else
    for (t = 0; t < n; t++)
        x[t] *= 0.5f;
#endif
    for (k = 0; k < FDN_N; k++) {
        int16_t *w = m + f->base[k] + f->w[k];
        const float *o = &y[0][k], c = 0.35355339f;
#ifdef __PI32V2__
        const float *X = x;
        float a = *o, b = *X++, u;
        int32_t p;
        w--;
        p = *w;
        o += ROW;
        t = n;
        if (k & 1)
            PI32_MIXW(t, w, o, X, a, b, p, u, c, "-", ROW);
        else
            PI32_MIXW(t, w, o, X, a, b, p, u, c, "+", ROW);
        *w = (int16_t)p;
#else
        for (t = 0; t < n; t++, o += ROW)
            *w++ = st16(k & 1 ? *o * c - x[t] : *o * c + x[t]);
#endif
    }
    for (k = 0; k < FDN_N + 5; k++) {
        const uint32_t i = f->w[k] + (uint32_t)n;
        f->w[k] = f->room == n && i >= (k < FDN_N ? f->max[k] : f->len[k]) ? 0u : i;
    }
    f->tick += (uint8_t)n;
    f->room -= n;
}
/* how many ticks until a line wraps: what fdn_ticks may do at once */
NOINL static int fdn_room(const fxs_fdn_t *f)
{
    uint32_t c = 4096u, k, i, len, q;
    for (k = 0; k < FDN_N; k++) {
        i = f->w[k];
        len = f->len[k];
        q = i >= len ? len : len - i;                  /* its write's and its read's ends (fdn_bend's read finds its way) */
        i = f->max[k] - i;
        i = q < i && len == f->to[k] ? q : i;
        c = i < c ? i : c;
    }
    for (; k < FDN_N + 5; k++) {
        i = f->len[k] - f->w[k];
        c = i < c ? i : c;
    }
    q = (uint32_t)f->pre_c;
    i = f->w[FDN_PRE];
    if (i < q && f->pre_c == f->pre_n)
        c = q - i < c ? q - i : c;
    return (int)c;
}
static int fdn_moves(const fxs_fdn_t *f)               /* SIZE or PREDLY is on its way */
{
    int k, m = f->pre_c != f->pre_n;
    for (k = 0; k < FDN_N; k++)
        m |= f->len[k] != f->to[k];
    return m;
}
static void fdn_half(fxslot_t *s, float *x, float (*y)[ROW], int n)
{
    fxs_fdn_t *f = &s->m.fdn;
    while (n > 0) {
        DSP_POLL();
        const int moves = f->room <= 0 && fdn_moves(f);
        int k;
        if (f->room <= 0)
            f->room = fdn_room(f);
        k = f->room < n ? f->room : n;
        fdn_ticks(s, x, y, k);
        if (moves)                                     /* (at rest, what may be done at once is another number) */
            f->room = 0;
        x += k;
        y += k;
        n -= k;
    }
}

static void fdn_process(fxslot_t *s, const float *in, float *out_l, float *out_r, int n)
{
    fxs_fdn_t *f = &s->m.fdn;
    int k;
    half_run(s, &f->half_in, &f->phase, fdn_half, s->model == FXS_GATED ? f : 0, in, out_l, out_r, n);
    if (s->more)
        return;
    for (k = 0; k < FDN_N; k++)
        f->lp[k] = flush_st(f->lp[k]);
    f->env = fm_flush(f->env);
    f->gate = fm_flush(f->gate);
    lowcut_flush(s);
}

/* ----------------------------------------------------------------- EP3 --- */
/* The tape loop: EP3_CELLS samples at 22.05 kHz (743 ms); the head slides from 60 to 740 ms. */
#define EP3_CELLS 16384u
#define EP3_FS 22050.0f

static void ep3_update(fxslot_t *s)
{
    fxs_ep3_t *e = &s->m.ep3;
    float dp = (float)s->now[FXS_P1] / 127.0f, t = (float)s->now[FXS_P3] / 127.0f;
    e->d_tgt = (0.060f + 0.680f * dp) * EP3_FS;
    if (e->d == 0.0f)
        e->d = e->d_tgt;
    e->rep = (float)s->now[FXS_P2] / 127.0f * 1.1f;
    e->tone = 1.0f - fm_expf(-FM_TWO_PI * (1500.0f * fm_powf(6.0f, t)) / EP3_FS);   /* 1.5 .. 9 kHz */
    e->wob = (float)s->now[FXS_P4] / 127.0f;
}

static float ep3_tick(fxslot_t *s, float x)
{
    fxs_ep3_t *e = &s->m.ep3;
    int16_t *m = s->mem;
    float d, y, fr, a, b, rec;
    uint32_t di, i0, i1;
    e->d += (e->d_tgt - e->d) * 0.0004f;               /* the head slides: echoes bend in pitch */
    e->lfo += 2.0f * 0.8f / EP3_FS;                    /* wow ~0.8 Hz, flutter ~7 Hz */
    if (e->lfo > 1.0f)
        e->lfo -= 2.0f;
    e->fl += 2.0f * 7.0f / EP3_FS;
    if (e->fl > 1.0f)
        e->fl -= 2.0f;
    d = e->d * (1.0f + e->wob * (0.004f * fm_sin_pi(e->lfo * FM_PI) + 0.0015f * fm_sin_pi(e->fl * FM_PI)));
    d = fm_minf(d, (float)(EP3_CELLS - 2u));           /* (the longest time plus its wobble: past the loop) */
    di = (uint32_t)d;
    fr = d - (float)di;
    i0 = e->w >= di ? e->w - di : e->w + EP3_CELLS - di;
    i1 = i0 == 0 ? EP3_CELLS - 1u : i0 - 1u;
    a = (float)m[i0] * IQ16;
    b = (float)m[i1] * IQ16;
    y = a + (b - a) * fr;
    e->tz += (y - e->tz) * e->tone;                    /* playback head and tape: the top falls away */
    e->hz += (e->tz - e->hz) * 0.0285f;                /* and the bottom (~100 Hz) */
    y = e->tz - e->hz;
    /* in: the EP-3's preamp (a little gain and even-order colour), then onto the tape with the repeats */
    rec = x * 1.4f;
    rec = rec + 0.08f * rec * rec;
    rec = fm_tanhf(rec + e->rep * y);
    m[e->w] = to16(rec);
    e->w = e->w + 1u >= EP3_CELLS ? 0u : e->w + 1u;
    return y;
}

static void ep3_process(fxslot_t *s, const float *in, float *out_l, float *out_r, int n)
{
    fxs_ep3_t *e = &s->m.ep3;
    float g = s->lcur;                                 /* LEVEL, gliding over the stretch */
    const float dg = (s->level - g) / (float)n;
    int i;
    for (i = 0; i < n; i++) {
        float x = in[i], o;
        g += dg;
        if (e->phase) {
            float y = ep3_tick(s, 0.5f * (x + e->half_in));
            e->out0 = e->out1;
            e->out1 = y;
            o = e->out0;
        } else {
            e->half_in = x;
            o = 0.5f * (e->out0 + e->out1);
        }
        out_l[i] += o * g;                             /* the EP-3 is mono: the return sits in the middle */
        out_r[i] += o * g;
        e->phase ^= 1u;
    }
    if (s->more)
        return;
    e->tz = fm_flush(e->tz);
    e->hz = fm_flush(e->hz);
}

/* -------------------------------------------------------------- common --- */
uint32_t fxslot_mem_bytes(int model)
{
    if (model == FXS_PLATE) {
        fxs_plate_t p;
        return plate_layout(&p) * 2u;
    }
    if (model == FXS_BBD)
        return BBD_STAGES * 2u * 2u;
    if (model == FXS_ECHO || model == FXS_TAPE)
        return ECHO_CELLS * 2u;
    if (model == FXS_SPRING)
        return SPR_MAX[1] * 2u * 2u;
    if (model == FXS_EP3)
        return EP3_CELLS * 2u;
    if (model == FXS_HALL || model == FXS_GATED) {
        fxs_fdn_t f;
        return fdn_layout(&f) * 2u;
    }
    return 0;
}

static void update(fxslot_t *s)
{
    int lv = s->now[FXS_LEVEL];
    s->level = (float)lv * (float)lv / (100.0f * 100.0f);
    if (s->model == FXS_PLATE)
        plate_update(s);
    else if (s->model == FXS_BBD)
        bbd_update(s);
    else if (s->model == FXS_ECHO || s->model == FXS_TAPE)
        echo_update(s);
    else if (s->model == FXS_SPRING)
        spring_update(s);
    else if (s->model == FXS_HALL || s->model == FXS_GATED)
        fdn_update(s);
    else if (s->model == FXS_EP3)
        ep3_update(s);
}

static void ease_out(fxslot_t *s)                      /* what plays stops: from its last sample to nothing */
{
    dck_hit(&s->dck[0], s->last[0], 0.0f);
    dck_hit(&s->dck[1], s->last[1], 0.0f);
    s->last[0] = s->last[1] = 0.0f;
}

void fxslot_attach(fxslot_t *s, int16_t *mem, uint32_t bytes)
{
    int model = s->pot[FXS_MODEL], i;
    ease_out(s);
    pi32_clear(&s->m, sizeof s->m);
    pi32_clear(s->lcs, sizeof s->lcs);
    s->mem = mem;
    s->mem_len = bytes / 2u;
    s->model = (uint8_t)model;
    if (mem && bytes < fxslot_mem_bytes(model))
        s->model = FXS_OFF;                            /* (the caller couldn't find the room) */
    if (s->model != FXS_OFF && mem)
        pi32_clear(mem, bytes);
    if (s->model == FXS_PLATE)
        plate_layout(&s->m.plate);
    else if (s->model == FXS_BBD)
        s->m.bbd.len = BBD_STAGES;
    else if (s->model == FXS_HALL || s->model == FXS_GATED)
        fdn_layout(&s->m.fdn);
    for (i = 0; i < FXS_NPOTS; i++)
        s->now[i] = s->pot[i];
    s->fin = 1.0f;
    s->dirty = s->seen = 0;                            /* (nothing plays yet: no gliding) */
    update(s);
    s->lcur = s->level;
    s->m.fdn.pre_c = s->model == FXS_HALL ? s->m.fdn.pre_n : s->m.fdn.pre_c;
}

void fxslot_ease_in(fxslot_t *s) { s->fin = 0.0f; }

void fxslot_init(fxslot_t *s)
{
    int i;
    pi32_clear(s, sizeof *s);
    for (i = 0; i < FXS_NPOTS; i++)
        s->pot[i] = s->now[i] = fxslot_param(FXS_OFF, i)->def;
    update(s);
}

void fxslot_set(fxslot_t *s, int i, int v)
{
    const x0x_param_t *d = fxslot_param(s->pot[FXS_MODEL], i);
    if (!d)
        return;
    v = v < 0 ? 0 : v > d->max ? d->max : v;
    s->pot[i] = (uint8_t)v;
    if (!s->seen && i != FXS_MODEL) {                  /* not played since it was laid out: at once */
        s->now[i] = s->pot[i];
        update(s);
        s->lcur = s->level;
        if (s->model == FXS_HALL)
            s->m.fdn.pre_c = s->m.fdn.pre_n;
        return;
    }
    s->dirty = 1;                                      /* (a MODEL change takes effect at fxslot_attach) */
}

static void run(fxslot_t *s, const float *in, float *out_l, float *out_r, int n)
{
    if (s->model == FXS_PLATE)
        plate_process(s, in, out_l, out_r, n);
    else if (s->model == FXS_BBD)
        bbd_process(s, in, out_l, out_r, n);
    else if (s->model == FXS_ECHO || s->model == FXS_TAPE)
        echo_process(s, in, out_l, out_r, n);
    else if (s->model == FXS_SPRING)
        spring_process(s, in, out_l, out_r, n);
    else if (s->model == FXS_HALL || s->model == FXS_GATED)
        fdn_process(s, in, out_l, out_r, n);
    else if (s->model == FXS_EP3)
        ep3_process(s, in, out_l, out_r, n);
}

int fxslot_idle(const fxslot_t *s)
{
    return s->model == FXS_OFF && s->last[0] == 0.0f && s->last[1] == 0.0f && s->dck[0].o == 0.0f && s->dck[0].e == 0.0f
        && s->dck[1].o == 0.0f && s->dck[1].e == 0.0f;
}

/* A knob goes to where it is set in small strides: SEG samples apart, 2 detents at a time, so what goes round in the
 * lines is never far from what the new setting would have made. (No second run beside it as in declick.h: it would
 * write the lines twice.) */
#define SEG 16
#define STRIDE 2
static void take_over(fxslot_t *s)
{
    int i;
    s->dirty = 0;
    for (i = FXS_LEVEL; i < FXS_NPOTS; i++) {
        int d = s->pot[i] - s->now[i];
        s->now[i] = fxslot_param(s->model, i)->names ? s->pot[i]
                                                     : (uint8_t)(s->now[i] + (d > STRIDE ? STRIDE : d < -STRIDE ? -STRIDE : d));
        s->dirty |= s->now[i] != s->pot[i];
    }
    update(s);
}

void fxslot_process(fxslot_t *s, const float *in, float *out_l, float *out_r, int n) { fxslot_process_on(s, in, out_l, out_r, n, 0); }
void fxslot_process_on(fxslot_t *s, const float *in, float *out_l, float *out_r, int n, int more)
{
    s->at = 0;                                         /* (a stretch's pieces begin at 64s) */
    while (n > 0) {
        int k = n, strided = 0;                        /* (strided: a stretch of its own) */
        if (!s->mem || s->model == FXS_OFF || s->model != s->pot[FXS_MODEL]) {
            ease_out(s);
        } else {
            const float *x = in;
            float ln, rn, tmp[SEG];
            if (s->fin < 1.0f) {
                int i, any = 0;
                k = n < SEG ? n : SEG;
                strided = 1;
                for (i = 0; i < k; i++) {
                    any |= in[i] != 0.0f;
                    tmp[i] = in[i] * s->fin * s->fin;
                    s->fin += 1.0f / 256.0f;
                }
                if (!any)
                    s->fin = 1.0f;                     /* (silence: nothing to ease in) */
                x = tmp;
            }
            if (s->dirty) {
                k = n < SEG ? n : SEG;
                strided = 1;
                take_over(s);
            }
            ln = out_l[k - 1];
            rn = out_r[k - 1];
            s->more = (uint8_t)(more && !strided);
            run(s, x, out_l, out_r, k);
            s->lcur = s->level;
            s->seen = 1;
            s->last[0] = out_l[k - 1] - ln;
            s->last[1] = out_r[k - 1] - rn;
        }
        dck_run_on(&s->dck[0], out_l, k, more && !strided);
        dck_run_on(&s->dck[1], out_r, k, more && !strided);
        s->at = (uint8_t)((s->at + k) & 31);
        in += k;
        out_l += k;
        out_r += k;
        n -= k;
    }
}
