/* SPDX-License-Identifier: GPL-3.0-only */
/* ReBorn-1 "RB" bass voice: a C port of openrb-338's TB-303 2.0 engine (rb303.h says what differs). */
#include "poll.h"
#include "rb303.h"
#include "rb303_pitch.h"
#include "rb303_note.h"

#ifdef RB303_HOST_LIBM
#include <math.h>
#define R_EXP(x) exp(x)
#define R_COS(x) cos(x)
#define R_POW(x, y) pow(x, y)
#define R_LOG(x) log(x)
#else
#include "fastmath.h"
#define R_EXP(x) fm_expf(x)
#define R_COS(x) fm_cosf(x)
#define R_POW(x, y) fm_powf(x, y)
#define R_LOG(x) fm_logf(x)
#endif

typedef RB303_REAL real;
/* the per-block control values: double in the host test (the original's arithmetic), float on
 * the FM-1 (no soft double in the image) */
#ifdef RB303_HOST_LIBM
typedef double ctl;
#else
typedef float ctl;
#endif

/* "cv": the control values that feed back through f32 state (the cutoff smoother, the envelope,
 * the accent envelope, the amp) and the cutoff that picks the filter row. The original computes
 * them in double and rounds once; the smoother's gain of ~200 and the cutoff index's truncation
 * make a float version audibly different. Host test: double. FM-1: float-float (a 48-bit
 * mantissa from two floats; needs no fused multiply-add, which the build turns off). */
#ifdef RB303_HOST_LIBM
typedef double cv;
#define CVK(x) (x)
static cv cv_f(float a) { return a; }
static float cv_r(cv a) { return (float)a; }
static ctl cv_c(cv a) { return a; }
static cv cv_sum(float a, float b) { return (double)a + (double)b; }
static cv cv_prod(float a, float b) { return (double)a * (double)b; }
static cv cv_add(cv a, cv b) { return a + b; }
static cv cv_sub(cv a, cv b) { return a - b; }
static cv cv_mul(cv a, cv b) { return a * b; }
static cv cv_mulf(cv a, float b) { return a * (double)b; }
static int cv_gt(cv a, float b) { return a > (double)b; }
static int cv_lt(cv a, float b) { return a < (double)b; }
#else
typedef struct { float hi, lo; } cv;
#define CVK(x) { (float)(x), (float)((x) - (double)(float)(x)) }   /* folded at compile time */
static cv cv_qsum(float a, float b) { cv r; r.hi = a + b; r.lo = b - (r.hi - a); return r; }
static cv cv_sum(float a, float b)
{
    cv r;
    float bb;
    r.hi = a + b;
    bb = r.hi - a;
    r.lo = (a - (r.hi - bb)) + (b - bb);
    return r;
}
static cv cv_prod(float a, float b)
{
    cv r;
    float c, ah, al, bh, bl;
    r.hi = a * b;
    c = 4097.0f * a; ah = c - (c - a); al = a - ah;
    c = 4097.0f * b; bh = c - (c - b); bl = b - bh;
    r.lo = ((ah * bh - r.hi) + ah * bl + al * bh) + al * bl;
    return r;
}
static cv cv_f(float a) { cv r; r.hi = a; r.lo = 0.0f; return r; }
static float cv_r(cv a) { return a.hi + a.lo; }
static ctl cv_c(cv a) { return a.hi + a.lo; }
static cv cv_add(cv a, cv b)
{
    cv s = cv_sum(a.hi, b.hi);
    s.lo += a.lo + b.lo;
    return cv_qsum(s.hi, s.lo);
}
static cv cv_sub(cv a, cv b) { b.hi = -b.hi; b.lo = -b.lo; return cv_add(a, b); }
static cv cv_mul(cv a, cv b)
{
    cv p = cv_prod(a.hi, b.hi);
    p.lo += a.hi * b.lo + a.lo * b.hi;
    return cv_qsum(p.hi, p.lo);
}
static cv cv_mulf(cv a, float b)
{
    cv p = cv_prod(a.hi, b);
    p.lo += a.lo * b;
    return cv_qsum(p.hi, p.lo);
}
static int cv_gt(cv a, float b) { return a.hi > b || (a.hi == b && a.lo > 0.0f); }
static int cv_lt(cv a, float b) { return a.hi < b || (a.hi == b && a.lo < 0.0f); }
#endif

static float st(real x) { return (float)x; }

/* tune >> 2: semitones */
static const int8_t TUNE_TABLE[32] = {-12, -12, -11, -10, -9, -8, -7, -6, -5, -4, -3, -2, -1, 0, 0, 0,
                                      0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 12};

/* note-on: the values per knob are in rb303_note.h */
/* the amp: note-on (in, fb) = (1, 0); note-off (0.063, 0.937) */
#define AMP_OFF_IN 0.063f
#define AMP_OFF_FB 0.937f
/* the 2.0 engine */
static const cv CUT_SCALE = CVK(0.0022834645669291337);
static const cv CUT_BASE = CVK(0.46);
static const cv EM_SCALE = CVK(0.0029921259842519685);
static const cv EM_BASE = CVK(0.08);
static const cv KA_SLOPE = CVK((1.0 / 15.0));
static const cv KA_BASE = CVK(0.10166666666666667);
static const cv ENV_BIAS = CVK(0.4);
#define OFFSET 1e-6f                           /* 0x358637BD: the denormal offset */
static const cv RESO_20 = CVK((1.0 / 127.0));
#define RESO_ROW 0.0078732288f                 /* 0x3C00FEB7 */
#define RAMP ((ctl)(1.0 / 32.0))
#define DCB 0.985853374f                       /* 0x3F7C60E3 */
#define SQ_THRESH 0.0457763671875f
#define SQ_HI 0.54931640625f
/* the phase: the original sums f32 increments in double, which is exact; single precision
 * would round every step and drift. Host test: double. FM-1: float-float (hi + lo, TwoSum),
 * which keeps the sum to 2^-48 (the toolchain has no 64-bit integer helpers either). */
#ifdef RB303_HOST_LIBM
typedef double phase_t;
#define PH_LOAD(p, f) ((p) = (double)(f))
#define PH_STEP(p, d) do { (p) += (double)(d); if ((p) > 1.0) (p) -= 2.0; } while (0)
#define PH_LE(p, t) ((p) <= (double)(t))
#define PH_X(p) (p)
#define PH_STORE(p) ((float)(p))
#else
typedef struct { float hi, lo; } phase_t;
#define PH_LOAD(p, f) ((p).hi = (f), (p).lo = 0.0f)
#define PH_STEP(p, d) do { float h_ = (p).hi + (d), b_ = h_ - (p).hi; \
        (p).lo += ((p).hi - (h_ - b_)) + ((d) - b_); (p).hi = h_; \
        if ((p).hi > 1.0f || ((p).hi == 1.0f && (p).lo > 0.0f)) (p).hi -= 2.0f; } while (0)
#define PH_LE(p, t) ((p).hi < (t) || ((p).hi == (t) && (p).lo <= 0.0f))
#define PH_X(p) ((p).hi + (p).lo)
#define PH_STORE(p) ((p).hi + (p).lo)
#endif

/* the resonance rows' pm = f32(1.78)^r * 0.52, rounded once from double */
static const float RB_PM[8] = {0x1.0a3d700000000p-1f, 0x1.d9e83e0000000p-1f, 0x1.a5c7040000000p+0f, 0x1.7761c20000000p+1f, 0x1.4e17020000000p+2f, 0x1.2957080000000p+3f, 0x1.08a1f00000000p+4f, 0x1.d70bc40000000p+4f};

/* the cutoff smoother's f32 constants, as openrb-338 computes them from w = f32(2 pi / 100):
 * A = exp(-w/2) * 2 cos w, b2 = exp(-w), g = (1 - A) + b2 */
static const float sm_a = 0x1.ef2f9ep+0f, sm_b2 = 0x1.e0d1e6p-1f, sm_g = 0x1.3953e2p-8f;
static real filt_k, filt_base;
static int ready;

static void fixed_init(void)
{
    filt_k = R_POW((real)1602.0, (real)(1.0 / 1023.0));
    filt_base = (real)0.4 / R_POW(filt_k, (real)1023.0);
    ready = 1;
}

/* the increment for pitch-table index i: the stored octave times 2^(i / 768), exact (the original
 * reads past its 6144 entries; notes are clamped so the index stays inside) */
static float pitch_inc(uint32_t i)
{
    if (i > 6143u)
        i = 6143u;
    return RB303_PITCH[i % 768u] * (float)(int)(1u << (i / 768u));
}

#ifdef RB303_HOST_LIBM
/* one entry of the filter table (the original formula, in double): row r (0..7), cutoff index i (0..1023) -> c0, c1, c2, c3 */
static void filt_entry(int r, int i, real *c)
{
    const real k = filt_k, base = filt_base;
    real rf = (real)r, fi = (real)i;
    real pm = R_POW((real)1.7799999713897705, rf) * (real)0.52;   /* f32 1.78 widened */
    real t = rf * (real)(0.1428571492433548);                      /* f32 1/7 */
    real m94 = rf * (real)(1.0 / 6.0) + (real)0.5;
    real aw = t * (real)0.4 + (real)0.6;
    real w = (R_POW(k, fi) * base) * aw;
    real u = (fi * (real)128.0) * (real)(1.0 / 1024.0);
    real q = ((((u * fi) * (real)128.0) * (real)(1.0 / 1024.0)) * (real)0.000125) - (real)0.3;
    real d, inv_d, cs, e1, c0, w2, c1, c3, num, dq;
    if (q > (real)1.0)
        q = (real)1.0;
    if (q < (real)0.0)
        q = (real)0.0;
    d = q * pm + ((real)1.0 - q) * m94;
    inv_d = (real)1.0 / d;
    cs = R_COS(w * (real)6.283185308);
    e1 = R_EXP((w * (real)-3.141592654) * inv_d);
    c0 = e1 * (cs * (real)2.0);
    w2 = w * (real)-6.283185308;
    c1 = R_EXP(w2 * inv_d);
    c3 = R_EXP((t * (real)0.85 + (real)0.15) * w2);
    num = ((real)1.0 - c3) * (c1 + ((real)1.0 - c0));
    dq = d > (real)4.0 ? (real)3.0 : d;
    c[0] = st(c0);
    c[1] = st(c1);
    c[2] = st(num / ((dq + (real)1.0) * (real)0.8));
    c[3] = st(c3);
}

#else
/* expm1 with full relative accuracy near 0 */
static float rb_expm1(float x)
{
    if (x > -0.5f && x < 0.5f) {
        float p = 1.0f / 362880.0f;
        p = p * x + 1.0f / 40320.0f;
        p = p * x + 1.0f / 5040.0f;
        p = p * x + 1.0f / 720.0f;
        p = p * x + 1.0f / 120.0f;
        p = p * x + 1.0f / 24.0f;
        p = p * x + 1.0f / 6.0f;
        p = p * x + 0.5f;
        p = p * x + 1.0f;
        return p * x;
    }
    return fm_expf(x) - 1.0f;
}

/* sin for 0 <= x <= 1.3, full relative accuracy (Taylor to x^13) */
static float rb_sin(float x)
{
    float x2 = x * x, p = -1.0f / 6227020800.0f;
    p = p * x2 + 1.0f / 39916800.0f;
    p = p * x2 - 1.0f / 362880.0f;
    p = p * x2 + 1.0f / 5040.0f;
    p = p * x2 - 1.0f / 120.0f;
    p = p * x2 + 1.0f / 6.0f;
    return x - x * x2 * p;
}

/* One entry of the filter table in single precision, rearranged so that nothing cancels: with
 * a = pi w / d and h = sin(pi w), the original's c0 = 2 e^-a cos(2 pi w), c1 = e^-2a and
 * c1 + 1 - c0 = (1 - e^-a)^2 + 4 e^-a h^2, 1 - c3 = -expm1(...). Computed directly in float, the
 * 1 - c0 + c1 of a low cutoff loses every digit. */
static void filt_entry(int r, int i, real *c)
{
    const float rf = (float)r, fi = (float)i;
    const float pm = RB_PM[r];
    const float t = rf * 0.1428571492433548f;                  /* f32 1/7 */
    const float m94 = rf * (1.0f / 6.0f) + 0.5f;
    const float aw = t * 0.4f + 0.6f;
    /* w = 0.4 / 1602 * 1602^(i / 1023) */
    const float w = (fm_exp2f(fi * (float)(10.64565843240871 / 1023.0)) * (float)(0.4 / 1602.0)) * aw;
    const float u = fi * fi * (1.0f / 64.0f);
    float q = u * 0.000125f - 0.3f, d, a, em1, e1, h, cs, c1m, c3m;
    if (q > 1.0f)
        q = 1.0f;
    if (q < 0.0f)
        q = 0.0f;
    d = q * pm + (1.0f - q) * m94;
    a = w * 3.141592654f / d;
    em1 = rb_expm1(-a);                                          /* e^-a - 1 */
    e1 = 1.0f + em1;
    h = rb_sin(w * 3.141592654f);
    cs = 1.0f - 2.0f * h * h;
    c1m = rb_expm1(-2.0f * a);                                   /* c1 - 1 */
    c3m = rb_expm1(-(t * 0.85f + 0.15f) * (w * 6.283185308f));   /* c3 - 1 */
    c[0] = e1 * (cs * 2.0f);
    c[1] = 1.0f + c1m;
    c[2] = (-c3m * (em1 * em1 + 4.0f * e1 * (h * h))) / (((d > 4.0f ? 3.0f : d) + 1.0f) * 0.8f);
    c[3] = 1.0f + c3m;
}
#endif

/* the cutoff clamp, then the f32 the original passes to the row lookup */
static float clamp_c(cv c)
{
    if (cv_gt(c, 1.0f))
        return 1.0f;
    if (cv_lt(c, 0.0f))
        return 0.0f;
    return cv_r(c);
}

/* the coefficients at cutoff c, interpolated between rows trunc(rf*7) and the next (rf*7 < 7
 * for every resonance; trunc(rf*7) is the same in float for all 128) */
static void interpolate(float c, ctl rf, float *out)
{
    /* trunc(c * 1023), exactly: the original multiplies in double, where a float product could
     * round up onto the next index; c * 1023 as an exact float-float, then its floor (c >= 0) */
#ifdef RB303_HOST_LIBM
    int idx = (int)((double)c * 1023.0), l, k;
#else
    cv q = cv_prod(c, 1023.0f);
    int idx = (int)q.hi, l, k;
    if ((float)idx == q.hi && q.lo < 0.0f)
        idx--;
#endif
    ctl r7 = rf * (ctl)7.0, frac;
    real lo[4], hi[4];
    if (idx > 1023)
        idx = 1023;
    if (idx < 0)                                  /* (never: but not outside the table either) */
        idx = 0;
    l = (int)r7;
    frac = r7 - (ctl)l;
    filt_entry(l, idx, lo);
    if (frac != (ctl)0.0)
        filt_entry(l + 1, idx, hi);
    else
        for (k = 0; k < 4; k++)
            hi[k] = lo[k];
    for (k = 0; k < 4; k++)
        out[k] = (float)((ctl)lo[k] + ((ctl)hi[k] - (ctl)lo[k]) * frac);
}

void rb303_init(rb303_t *v)
{
    if (!ready)
        fixed_init();
    {                                   /* (no libc on the FM-1) */
        unsigned char *p = (unsigned char *)v;
        unsigned i;
        for (i = 0; i < sizeof *v; i++)
            p[i] = 0;
    }
    v->knob[RB303_TUNE] = 64;
    v->knob[RB303_CUTOFF] = 20;
    v->knob[RB303_RESO] = 90;
    v->knob[RB303_ENVMOD] = 20;
    v->knob[RB303_DECAY] = 100;
    v->knob[RB303_ACCENT] = 64;
    v->knob[RB303_SLIDE] = 21;
    v->knob[RB303_ACCDEC] = 7;
    v->cs1 = v->cs2 = 0.5f;
    v->pos = RB303_BLOCK;
}

void rb303_set(rb303_t *v, int knob, int value)
{
    if (knob < 0 || knob >= RB303_NKNOBS)
        return;
    value = value < 0 ? 0 : value > 127 ? 127 : value;
    v->knob[knob] = (uint8_t)(knob == RB303_WAVE ? value != 0 : value);
}

void rb303_note_off(rb303_t *v)
{
    if (v->slide)
        return;
    v->gate = 0.0f;
    v->amp_in = AMP_OFF_IN;
    v->amp_fb = AMP_OFF_FB;
}

void rb303_note_on(rb303_t *v, int semis, int accent, int slide)
{
    int tune = TUNE_TABLE[v->knob[RB303_TUNE] >> 2];
    v->acc_coef = RB_ACC_COEF[v->knob[RB303_RESO]];
    if (!accent) {
        v->acc_amount = 0.0f;
        v->env_decay = RB_ENV_DECAY[v->knob[RB303_DECAY]];
    } else {
        v->env_decay = RB_ACC_DECAY;
        if (v->knob[RB303_ACCDEC] != 7)        /* 30 .. 3000 ms, as X0X's (bass303.c), ReBirth's at its 194 */
            v->env_decay = (float)R_EXP((float)R_LOG(RB_ACC_DECAY) *
                                         (193.7f / (30.0f + 2970.0f / 127.0f * (float)v->knob[RB303_ACCDEC])));
        v->acc_amount = RB_ACC_AMOUNT[v->knob[RB303_ACCENT]];
    }
    v->gate = 1.0f;
    v->amp_in = 1.0f;
    v->amp_fb = 0.0f;
    if (!v->slide) {
        v->env = 1.0f;
        v->retrig = 1;
    }
    if (tune + semis < -48)                        /* outside the pitch table: the original plays nothing */
        semis = -48 - tune;
    if (tune + semis > 47)
        semis = 47 - tune;
    v->pitch_target = (uint32_t)((((tune << 6) + (semis << 6) + 0xC00) << 4));
    if (!v->slide)
        v->pitch = v->pitch_target;
    v->slide = slide != 0;
}

void rb303_note_on_legato(rb303_t *v, int semis, int accent, int slid_into)
{
    v->slide = slid_into != 0;       /* as if the step before had its slide flag */
    rb303_note_on(v, semis, accent, 0);
}

/* one 64-sample block (process_20) */
static void block(rb303_t *v, float *out)
{
    cv cut, cs, amp0, amp, e0, acc, em, ka, e1;
    ctl b0, b1, b2, b3, d0, d1, d2, d3, g, rf;
    real k0, k1, k2, k3, s, y1, y2, o, x, y;
    phase_t ph;
    float nk[4], inc, ac;
    const int square = v->knob[RB303_WAVE] != 0;
    int i, j;

    /* the cutoff smoother: cs = (A*cs1 + cut*g) - b2*cs2 */
    cut = cv_add(cv_mulf(CUT_SCALE, (float)v->knob[RB303_CUTOFF]), CUT_BASE);
    cs = cv_sub(cv_add(cv_prod(sm_a, v->cs1), cv_mulf(cut, sm_g)), cv_prod(sm_b2, v->cs2));
    v->cs2 = v->cs1;
    v->cs1 = cv_r(cs);
    if (v->knob[RB303_SLIDE] == 21)
        v->pitch = (v->pitch * 11u + v->pitch_target) / 12u;       /* glide */
    else if (v->pitch != v->pitch_target) {                        /* SLIDE: 2 .. 360 ms as X0X's, that one 61 */
        const float w = (float)R_EXP(-0.087011f * 61.2f / (2.0f + 358.0f / 127.0f * (float)v->knob[RB303_SLIDE]));
        const int32_t d = (int32_t)((float)((int32_t)v->pitch - (int32_t)v->pitch_target) * w);
        v->pitch = (uint32_t)((int32_t)v->pitch_target + d);
    }
    inc = pitch_inc(v->pitch >> 4);

    amp0 = cv_sum(v->amp, OFFSET);                                 /* amp, once per block */
    v->amp = cv_r(amp0);
    amp = cv_add(cv_mulf(amp0, v->amp_fb), cv_prod(v->gate, v->amp_in));
    e0 = cv_sum(OFFSET, v->env);
    v->env = cv_r(e0);
    /* accent envelope: acc = coef*acc + E*((1 - coef)*amount) */
    ac = v->acc_coef;
    acc = cv_add(cv_prod(ac, v->acc_env), cv_mul(e0, cv_mulf(cv_sum(1.0f, -ac), v->acc_amount)));
    v->acc_env = cv_r(acc);
    g = cv_c(cv_mul(amp, cv_add(acc, cv_f(1.0f))));
    em = cv_add(cv_mulf(EM_SCALE, (float)v->knob[RB303_ENVMOD]), EM_BASE);
    ka = cv_sub(KA_BASE, cv_mul(cv_mulf(RESO_20, (float)v->knob[RB303_RESO]), KA_SLOPE));
    rf = (ctl)v->knob[RB303_RESO] * (ctl)RESO_ROW;
    if (v->retrig) {                                               /* start at the unchanged envelope, gain 0 */
        interpolate(clamp_c(cv_add(cv_mulf(ka, v->acc_env), cv_add(cv_mul(cv_sub(e0, ENV_BIAS), em), cs))), rf, nk);
        v->coefs[0] = nk[0];
        v->coefs[1] = nk[1];
        v->coefs[2] = 0.0f;
        v->coefs[3] = nk[3];
        v->retrig = 0;
    }
    e1 = cv_mulf(e0, v->env_decay);                                /* targets at the decayed envelope */
    interpolate(clamp_c(cv_add(cv_mulf(ka, v->acc_env), cv_add(cv_mul(cv_sub(e1, ENV_BIAS), em), cs))), rf, nk);
    b0 = v->coefs[0], b1 = v->coefs[1], b2 = v->coefs[2], b3 = v->coefs[3];
    d2 = ((ctl)nk[2] * g - b2) * RAMP;
    d0 = ((ctl)nk[0] - b0) * RAMP;
    d1 = ((ctl)nk[1] - b1) * RAMP;
    d3 = ((ctl)nk[3] - b3) * RAMP;
    PH_LOAD(ph, v->phase);
    s = v->s, y1 = v->y1, y2 = v->y2, o = v->o;
    k0 = (real)b0, k1 = (real)b1, k2 = (real)b2, k3 = (real)b3;
    for (i = 0; i < RB303_BLOCK; i += 2) {
        for (j = 0; j < 2; j++) {
            PH_STEP(ph, inc);
            x = square ? (PH_LE(ph, SQ_THRESH) ? (real)-SQ_HI : (real)SQ_HI) : (real)PH_X(ph);
            s = s * k3 + x;
            y = (s * k2 + y1 * k0) - y2 * k1;
            o = (y - y1) + o * (real)DCB;
            y2 = y1;
            y1 = y;
            out[i + j] = st(o);
        }
#ifdef RB303_HOST_LIBM          /* the original's running sums */
        k0 += (real)d0;
        k1 += (real)d1;
        k2 += (real)d2;
        k3 += (real)d3;
#else                           /* start + n * step: one rounding, not 32 accumulated */
        {
            const real n = (real)(i / 2 + 1);
            k0 = (real)b0 + n * (real)d0;
            k1 = (real)b1 + n * (real)d1;
            k2 = (real)b2 + n * (real)d2;
            k3 = (real)b3 + n * (real)d3;
        }
#endif
    }
#ifdef RB303_HOST_LIBM
    v->coefs[0] = st(k0), v->coefs[1] = st(k1), v->coefs[2] = st(k2), v->coefs[3] = st(k3);
#else
    v->coefs[0] = b0 + 32.0f * d0, v->coefs[1] = b1 + 32.0f * d1;   /* the ramps' ends */
    v->coefs[2] = b2 + 32.0f * d2, v->coefs[3] = b3 + 32.0f * d3;
#endif
    v->phase = PH_STORE(ph), v->s = st(s), v->y1 = st(y1), v->y2 = st(y2), v->o = st(o);
    v->env = cv_r(e1);
    v->amp = cv_r(amp);
}

int rb303_silent(const rb303_t *v) { return v->gate == 0.0f && v->amp < 1.6e-5f; }

void rb303_render(rb303_t *v, float *out, int n)
{
    while (n > 0) {
        int k;
        if (v->pos >= RB303_BLOCK) {
            DSP_POLL();
            block(v, v->buf);
            v->pos = 0;
        }
        k = RB303_BLOCK - v->pos;
        if (k > n)
            k = n;
        {
            int i;
            for (i = 0; i < k; i++)
                out[i] = v->buf[v->pos + i];
        }
        v->pos += k;
        out += k;
        n -= k;
    }
}

static float in01(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }
void rb303_filter(const rb303_t *v, float *env, float *now, float *top)
{
    const float em = 0.0029921260f * (float)v->knob[RB303_ENVMOD] + 0.08f;      /* EM_SCALE, EM_BASE, as in block() */
    const float ka = 0.1016666667f - (float)v->knob[RB303_RESO] * (1.0f / (127.0f * 15.0f));
    const float rest = v->cs1 - 0.4f * em;                                       /* ENV_BIAS: ENV MOD takes the rest down */
    *env = v->env;
    *now = in01(rest + v->env * em + ka * v->acc_env) * 10.645658f - 2.8610f;
    *top = in01(rest + em) * 10.645658f - 2.8610f;              /* log2(44100 * 0.4 / 1602 / 80) */
}
