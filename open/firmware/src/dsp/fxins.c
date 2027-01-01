/* SPDX-License-Identifier: GPL-3.0-only */
/* ReBorn-1 insert-effect slots: see fxins.h. No libc: byte loops, fastmath. */
#include "fxins.h"
#include "fastmath.h"
#include "curve.h"
#include "../../hal/pi32_clear.h"
#include "../../hal/pi32_dsp.h"
#include "../../hal/pi32_curve.h"
#include "../../hal/pi32_pass.h"
#include "../../hal/pi32_ott.h"
/* each kind of effect stays a function of its own: put together, their buffers added up on the second core's small stack */
#define APART_FN __attribute__((noinline))

#define FS 44100.0f

static const char *const MODELS[FXI_NMODELS] = {"OFF", "CLIP", "FAT", "CH COMP", "FET", "OPTO", "VARI-MU", "VCA",
                                                 "TRANS", "LISTEN", "CH EQ", "TUBE EQ", "TAPE", "CONSOLE", "RAT", "SCREAM", "MUFF",
                                                 "CRUSH", "OTT", "DEVIL", "DECAP", "TRASH", "PUMP", "PUNCH", "SATURN", "ONEKNOB",
                                                 "CHORUS", "FLANGE", "PHASER", "AUTOFILT", "SP12", "BITS", "TREMOLO"};
static const x0x_param_t COMMON[2] = {{"MODEL", FXI_NMODELS - 1, 0, MODELS}, {"MIX", 127, 127, 0}};
static const x0x_param_t P_CLIP[4] = {{"DRIVE", 127, 0, 0}, {"KNEE", 127, 40, 0}, {"CEIL", 127, 127, 0},
                                      {"TRIM", 127, 100, 0}};
static const x0x_param_t P_FAT[4] = {{"FAT", 127, 50, 0}, {"COLOR", 127, 64, 0}, {"GAIN", 127, 100, 0},
                                     {"-", 127, 0, 0}};
static const char *const FET_R[5] = {"4:1", "8:1", "12:1", "20:1", "ALL"};
static const char *const OPTO_M[2] = {"COMP", "LIMIT"};
static const char *const OFFON[2] = {"OFF", "ON"};
static const char *const VM_T[6] = {"1", "2", "3", "4", "5", "6"};
static const char *const DEC_S[5] = {"A", "E", "N", "T", "P"};
static const char *const TRASH_T[4] = {"FUZZ", "TUBE", "RECT", "FOLD"};
static const char *const PUMP_S[4] = {"SOFT", "KICK", "HARD", "SQUARE"};
static const char *const PUMP_R[4] = {"1/4", "1/8", "1/2", "BAR"};
static const char *const PUNCH_C[4] = {"NEUTRAL", "DRIVEN", "BRIGHT", "DARK"};
static const char *const SAT_S[5] = {"TAPE", "TUBE", "WARM", "AMP", "CLIP"};
static const char *const CH_M[3] = {"I", "II", "I+II"};
static const char *const PH_S[4] = {"4", "6", "8", "12"};
static const char *const AF_T[3] = {"LP", "BP", "HP"};
static const char *const TR_S[4] = {"SINE", "TRI", "SQUARE", "PAN"};
static const char *const TR_Y[4] = {"FREE", "1/4", "1/8", "1/16"};
static const char *const ONE_T[6] = {"LOUDER", "BRIGHTER", "PHATTER", "PUMPER", "FILTER", "DRIVE"};
static const x0x_param_t P_DYN[FXI_NMODELS - FXI_CHCOMP][4] = {
    {{"THRESH", 127, 64, 0}, {"RATIO", 127, 40, 0}, {"RELEASE", 127, 30, 0}, {"GATE", 127, 0, 0}},
    {{"INPUT", 127, 64, 0}, {"RATIO", 4, 0, FET_R}, {"SPEED", 127, 64, 0}, {"OUT", 127, 64, 0}},
    {{"PEAK RED", 127, 64, 0}, {"GAIN", 127, 64, 0}, {"MODE", 1, 0, OPTO_M}, {"EMPHASIS", 127, 0, 0}},
    {{"INPUT", 127, 64, 0}, {"TIME", 5, 1, VM_T}, {"OUT", 127, 64, 0}, {"TUBE", 127, 40, 0}},
    {{"THRESH", 127, 64, 0}, {"RATIO", 127, 50, 0}, {"OUT", 127, 64, 0}, {"OVEREASY", 1, 1, OFFON}},
    {{"ATTACK", 127, 64, 0}, {"SUSTAIN", 127, 64, 0}, {"OUT", 127, 64, 0}, {"-", 127, 0, 0}},
    {{"SQUASH", 127, 64, 0}, {"TONE", 127, 40, 0}, {"DIRT", 127, 30, 0}, {"OUT", 127, 64, 0}},
    {{"LF", 127, 64, 0}, {"MF", 127, 64, 0}, {"MF FREQ", 127, 64, 0}, {"HF", 127, 64, 0}},
    {{"LOW BOOST", 127, 0, 0}, {"LOW ATTEN", 127, 0, 0}, {"HI BOOST", 127, 0, 0}, {"HI ATTEN", 127, 0, 0}},
    {{"DRIVE", 127, 50, 0}, {"BUMP", 127, 50, 0}, {"HF LOSS", 127, 40, 0}, {"OUT", 127, 64, 0}},
    {{"DRIVE", 127, 40, 0}, {"CHARACTER", 127, 64, 0}, {"TONE", 127, 64, 0}, {"OUT", 127, 64, 0}},
    {{"DIST", 127, 64, 0}, {"FILTER", 127, 40, 0}, {"VOLUME", 127, 64, 0}, {"TURBO", 1, 0, OFFON}},
    {{"DRIVE", 127, 64, 0}, {"TONE", 127, 64, 0}, {"LEVEL", 127, 64, 0}, {"-", 127, 0, 0}},
    {{"SUSTAIN", 127, 64, 0}, {"TONE", 127, 64, 0}, {"VOLUME", 127, 64, 0}, {"-", 127, 0, 0}},
    {{"TUBE", 127, 40, 0}, {"MECH", 127, 0, 0}, {"COMP", 127, 30, 0}, {"FILTER", 127, 127, 0}},
    {{"DEPTH", 127, 127, 0}, {"TIME", 127, 64, 0}, {"UPWARD", 127, 127, 0}, {"DOWNWARD", 127, 127, 0}},
    {{"CRUSH", 127, 64, 0}, {"DARKNESS", 127, 30, 0}, {"VOLUME", 127, 64, 0}, {"-", 127, 0, 0}},
    {{"DRIVE", 127, 50, 0}, {"STYLE", 4, 0, DEC_S}, {"TONE", 127, 64, 0}, {"PUNISH", 1, 0, OFFON}},
    {{"DRIVE", 127, 64, 0}, {"TYPE", 3, 0, TRASH_T}, {"FILTER", 127, 64, 0}, {"OUT", 127, 64, 0}},
    {{"DEPTH", 127, 100, 0}, {"SHAPE", 3, 1, PUMP_S}, {"RATE", 3, 0, PUMP_R}, {"OFFSET", 127, 0, 0}},
    {{"COMPRESS", 127, 50, 0}, {"CHARACTER", 3, 0, PUNCH_C}, {"OUT", 127, 64, 0}, {"-", 127, 0, 0}},
    {{"DRIVE", 127, 50, 0}, {"STYLE", 4, 0, SAT_S}, {"LOW/HIGH", 127, 64, 0}, {"OUT", 127, 64, 0}},
    {{"AMOUNT", 127, 50, 0}, {"TYPE", 5, 0, ONE_T}, {"-", 127, 0, 0}, {"-", 127, 0, 0}},
    {{"MODE", 2, 0, CH_M}, {"WIDTH", 127, 127, 0}, {"HISS", 127, 20, 0}, {"-", 127, 0, 0}},
    {{"RATE", 127, 30, 0}, {"DEPTH", 127, 80, 0}, {"FEEDBACK", 127, 90, 0}, {"MANUAL", 127, 40, 0}},
    {{"RATE", 127, 30, 0}, {"DEPTH", 127, 90, 0}, {"FEEDBACK", 127, 40, 0}, {"STAGES", 3, 0, PH_S}},
    {{"CUTOFF", 127, 40, 0}, {"RESO", 127, 60, 0}, {"ENV", 127, 100, 0}, {"TYPE", 2, 0, AF_T}},
    {{"FILTER", 127, 100, 0}, {"DRIVE", 127, 64, 0}, {"-", 127, 0, 0}, {"OUT", 127, 64, 0}},
    {{"BITS", 127, 64, 0}, {"RATE", 127, 40, 0}, {"-", 127, 0, 0}, {"OUT", 127, 64, 0}},
    {{"RATE", 127, 50, 0}, {"DEPTH", 127, 80, 0}, {"SHAPE", 3, 0, TR_S}, {"SYNC", 3, 0, TR_Y}}};
static const x0x_param_t P_NONE[4] = {{"-", 127, 0, 0}, {"-", 127, 0, 0}, {"-", 127, 0, 0}, {"-", 127, 0, 0}};

int fxins_npots(void) { return FXI_NPOTS; }

const x0x_param_t *fxins_param(int model, int i)
{
    if (i < 0 || i >= FXI_NPOTS)
        return 0;
    if (i < FXI_P1)
        return &COMMON[i];
    if (model >= FXI_CHCOMP && model < FXI_NMODELS)   /* (every model from CH COMP on: P_DYN's rows) */
        return &P_DYN[model - FXI_CHCOMP][i - FXI_P1];
    return model == FXI_CLIP ? &P_CLIP[i - FXI_P1] : model == FXI_FATTEN ? &P_FAT[i - FXI_P1] : &P_NONE[i - FXI_P1];
}

/* ---------------------------------------------------------------- CLIP --- */
/* the two curves and their antiderivatives: hard clip at 1, and tanh */
static inline float hard(float x) { return fm_clampf(x, -1.0f, 1.0f); }
static inline float hard_ad(float x)
{
    float a = fm_fabsf(x);
    return a < 1.0f ? 0.5f * x * x : a - 0.5f;
}
static inline float soft_ad(float x)                   /* ln cosh x, without overflow */
{
    float a = fm_fabsf(x);
    return a > 9.0f ? a - FM_LN2 : a + FM_LN2 * ce_log2(1.0f + ce_exp2(-2.88539008f * a)) - FM_LN2;
}

static void clip_update(fxins_t *s)
{
    fxi_clip_t *c = &s->m.clip;
    c->drive = fm_db2lin(24.0f * (float)s->now[FXI_P1] / 127.0f);          /* 0 .. +24 dB */
    c->knee = (float)s->now[FXI_P2] / 127.0f;
    c->ceil = fm_db2lin(-12.0f * (1.0f - (float)s->now[FXI_P3] / 127.0f));  /* -12 .. 0 dBFS */
    {
        float t = (float)s->now[FXI_P4];
        c->trim = t * t / (100.0f * 100.0f);                               /* 100 = 0 dB, square law */
    }
}


/* -------------------------------------------------------------- FATTEN --- */
static void fat_update(fxins_t *s)
{
    fxi_fat_t *f = &s->m.fat;
    float fat = (float)s->now[FXI_P1] / 127.0f, gn = (float)s->now[FXI_P3];
    f->drive = fm_db2lin(30.0f * fat);                 /* up to +30 dB in */
    f->makeup = fm_db2lin(-12.0f * fat);               /* loud parts come out about as loud as they went in */
    f->att = 1.0f - fm_expf(-1.0f / (0.001f * FS));    /* 1 ms */
    f->rel = 1.0f - fm_expf(-1.0f / (0.080f * FS));    /* 80 ms */
    f->color = ((float)s->now[FXI_P2] - 64.0f) / 64.0f;   /* -1 dark .. +1 bright */
    f->gain = gn * gn / (100.0f * 100.0f);
}

/* fm_tanhf without the cases that can't be here: the same number to the bit for every x */
static inline float tanh_x(float x)
{
    const float a = fm_fabsf(x);
    fm_bits_t b, v;
    float t, f, p;
    int32_t i;
    if (a < 0.5f) {
        const float z = x * x;
        if (a < 0.0004f)
            return x;
        return x * (1.0f + z * (-0.333333333f + z * (0.133333333f + z * (-0.0539682540f + z * (0.0218694885f +
                    z * (-0.00886323552f + z * 0.00359212803f))))));
    }
    v.f = x;
    if (a > 9.0f)
        b.f = 1.0f;
    else {
        t = 2.0f * FM_LOG2E * a;
        i = (int32_t)(t + 0.5f);
        f = t - (float)i;
        p = 1.534580891e-04f;                           /* fm_exp2_nf's */
        p = p * f + 1.339993158e-03f;
        p = p * f + 9.618488972e-03f;
        p = p * f + 5.550328776e-02f;
        p = p * f + 2.402264689e-01f;
        p = p * f + 6.931472057e-01f;
        p = p * f + 1.0f;
        b.f = p;
        b.i += i << 23;
        b.f = 1.0f - 2.0f / (b.f + 1.0f);
    }
    b.u |= v.u & 0x80000000u;
    return b.f;
}

/* ------------------------------------------------------------ dynamics --- */
static float tc_ms(float ms) { return 1.0f - fm_expf(-1.0f / (ms * 0.001f * FS)); }   /* one pole */
static float pot_out(int p) { return fm_db2lin((float)(p - 64) * (24.0f / 64.0f)); }  /* 64 = 0 dB, +-24 */
static inline float lin_db(float x) { return x > 1e-9f ? 6.0205999f * ce_log2(x) : -180.0f; }
static inline float ce_db2lin(float db) { return ce_exp2(db * 0.166096405f); }
/* gain change (dB, <= 0) for `over` dB above the threshold: slope = 1 - 1/ratio, soft knee of `knee` dB */
static float knee_gr(float over, float slope, float knee)
{
    if (knee > 0.0f && over > -0.5f * knee && over < 0.5f * knee) {
        float t = over + 0.5f * knee;
        return -slope * t * t / (2.0f * knee);
    }
    return over > 0.0f ? -slope * over : 0.0f;
}
/* Under its threshold a compressor does nothing, and most samples are there: the level it starts from, as a plain
 * number, tells so without the logarithm. 0.1 % lower than exact, so what is let through is judged as ever */
static float rest_lin(float db) { return 0.999f * fm_db2lin(db); }
static float peak2(const float *l, const float *r, int i)
{
    float a = fm_fabsf(l[i]);
    if (r && fm_fabsf(r[i]) > a)
        a = fm_fabsf(r[i]);
    return a;
}
/* follow x with attack ka / release kr (one pole each way) */
static inline float follow(float e, float x, float ka, float kr) { return e + (x - e) * (x > e ? ka : kr); }
/* the wet sample: x times g (and a colour), blended with the dry by MIX */

static void dyn_update(fxins_t *s)
{
    fxi_dyn_t *d = &s->m.dyn;
    const float p1 = (float)s->now[FXI_P1] / 127.0f, p2 = (float)s->now[FXI_P2] / 127.0f;
    const float p3 = (float)s->now[FXI_P3] / 127.0f, p4 = (float)s->now[FXI_P4] / 127.0f;
    switch (s->now[FXI_MODEL]) {
    case FXI_CHCOMP: {                                  /* ratio 1..20 log, the top pot INF */
        float ratio = s->now[FXI_P2] >= 127 ? 1e6f : fm_exp2f(p2 * 4.3219281f);
        d->thr = -40.0f + 40.0f * p1;                   /* -40 .. 0 dBFS */
        d->slope = 1.0f - 1.0f / ratio;
        d->knee = 2.0f;
        d->makeup = fm_db2lin(-0.5f * d->thr * d->slope);   /* auto make-up: half of what a 0 dBFS peak loses */
        d->k[0] = tc_ms(3.0f);
        d->k[1] = tc_ms(100.0f * fm_exp2f(p3 * 5.3219281f));       /* 0.1 .. 4 s */
        d->gthr = s->now[FXI_P4] ? -60.0f + 60.0f * p4 : -1000.0f;
        d->k[2] = tc_ms(0.5f);                          /* the gate's detector: 0.5 ms up, 10 ms down */
        d->k[3] = tc_ms(10.0f);
        d->k[4] = tc_ms(0.2f);                          /* the gate opens in ~0.2 ms, closes over ~100 ms */
        d->k[5] = tc_ms(100.0f);
        d->out = 1.0f;
        break;
    }
    case FXI_FET: {
        static const float RS[5] = {0.75f, 0.875f, 0.9167f, 0.95f, 0.99f};
        int r = s->now[FXI_P2] > 4 ? 4 : s->now[FXI_P2];
        d->in = fm_db2lin(48.0f * p1 - 12.0f);          /* -12 .. +36 dB into the fixed threshold */
        d->thr = -18.0f;
        d->slope = RS[r];
        d->knee = r == 4 ? 12.0f : 4.0f;
        d->k[0] = tc_ms(0.02f + 0.78f * p3);            /* 20 .. 800 us */
        d->k[1] = tc_ms(50.0f + 1050.0f * p3);          /* 50 ms .. 1.1 s */
        if (r == 4)
            d->k[0] = tc_ms(0.01f + 0.3f * p3);         /* ALL: faster, and it bites */
        d->color = r == 4 ? 0.25f : 0.08f;
        d->out = pot_out(s->now[FXI_P4]);
        d->makeup = 1.0f / d->in;                       /* INPUT up, then OUT: the level stays put at 0 dB OUT */
        break;
    }
    case FXI_OPTO:
        d->in = fm_db2lin(40.0f * p1 - 16.0f);          /* PEAK RED: the side-chain's drive */
        d->out = fm_db2lin((float)(s->now[FXI_P2] - 64) * (24.0f / 64.0f));
        d->thr = -20.0f;
        d->slope = s->now[FXI_P3] ? 0.95f : 0.67f;      /* LIMIT ~20:1, COMP ~3:1 */
        d->knee = 10.0f;
        d->k[0] = tc_ms(10.0f);                         /* the cell lights up */
        d->k[1] = tc_ms(60.0f);                         /* the fast half of its release */
        d->k[2] = tc_ms(400.0f);                        /* the slow half charges ... */
        d->k[3] = tc_ms(3250.0f);                       /* ... and lets go over seconds */
        d->hk = 1.0f - fm_expf(-6.2831853f * 1500.0f / FS);   /* EMPHASIS: highs over 1.5 kHz into the side-chain */
        d->color = p4 * 4.0f;                           /* (the emphasis amount, +12 dB at 127) */
        break;
    case FXI_VARIMU: {
        static const float AT[6] = {0.2f, 0.2f, 0.4f, 0.4f, 0.4f, 0.2f}, RL[6] = {300, 800, 2000, 5000, 2000, 300};
        int t = s->now[FXI_P2] > 5 ? 5 : s->now[FXI_P2];
        d->in = fm_db2lin(36.0f * p1 - 12.0f);
        d->thr = -20.0f;
        d->knee = 18.0f;                                /* the remote-cutoff tube: a wide knee, ratio grows */
        d->slope = 0.85f;
        d->k[0] = tc_ms(AT[t]);
        d->k[1] = tc_ms(RL[t]);
        d->k[2] = tc_ms(t == 4 ? 10000.0f : t == 5 ? 25000.0f : RL[t]);   /* 5, 6: a slow second stage */
        d->mode = (uint8_t)t;
        d->out = pot_out(s->now[FXI_P3]) / d->in;
        d->color = p4 * 0.6f;
        break;
    }
    case FXI_VCA: {                                     /* slope 0 .. 1 (INF) at 100, then on to 2 (-1:1) */
        float sl = p2 * 127.0f / 100.0f;
        d->thr = -40.0f + 40.0f * p1;
        d->slope = sl <= 1.0f ? sl : 1.0f + (sl - 1.0f) * (1.0f / 0.27f);   /* ratio 1 / (1 - slope) */
        if (d->slope > 2.0f)
            d->slope = 2.0f;
        d->knee = s->now[FXI_P4] ? 15.0f : 0.0f;        /* OVEREASY */
        d->k[0] = tc_ms(35.0f);                          /* the RMS detector's time */
        d->k[1] = tc_ms(15.0f);
        d->out = pot_out(s->now[FXI_P3]);
        break;
    }
    case FXI_TRANS:
        d->k[0] = tc_ms(0.5f);  d->k[1] = tc_ms(40.0f);  /* fast follower */
        d->k[2] = tc_ms(20.0f); d->k[3] = tc_ms(40.0f);  /* slow attack: the transient is fast - slow */
        d->k[4] = tc_ms(400.0f);                         /* long release: the sustain is long - fast */
        d->in = (float)(s->now[FXI_P1] - 64) / 63.0f;     /* ATTACK -1 .. +1, 0 at 64 */
        d->color = (float)(s->now[FXI_P2] - 64) / 63.0f;  /* SUSTAIN */
        d->out = pot_out(s->now[FXI_P3]);
        break;
    case FXI_LISTEN:
        d->in = fm_db2lin(36.0f * p1);                   /* 0 .. +36 dB into it */
        d->thr = -24.0f;
        d->slope = 0.97f;
        d->knee = 3.0f;
        d->k[0] = tc_ms(0.3f);
        d->k[1] = tc_ms(90.0f);
        d->hk = 1.0f - fm_expf(-6.2831853f * (40.0f + 900.0f * p2 * p2) / FS);   /* TONE: 40 Hz .. 1 kHz */
        d->color = p3;
        d->out = pot_out(s->now[FXI_P4]);
        d->makeup = fm_db2lin(-0.5f * d->thr);           /* back up to about the level that went in */
        break;
    }
}

static inline float bq_tick(const mx_bq_t *q, float *z, float x)
{
    float y = q->b0 * x + z[0];
    z[0] = q->b1 * x - q->a1 * y + z[1];
    z[1] = q->b2 * x - q->a2 * y;
    z[2] = x;
    z[3] = y;
    return y;
}
/* a filter's state (bq_tick: two sums, its last sample in and out) into locals and back */
static inline void z_in(float *d, const float *z) { d[0] = z[0]; d[1] = z[1]; d[2] = z[2]; d[3] = z[3]; }
static inline void z_out(float *z, const float *d) { z[0] = fm_flush(d[0]); z[1] = fm_flush(d[1]); z[2] = d[2]; z[3] = d[3]; }

/* that filter over y[] (its state is flushed by who ends the block) */
static void bq_over(const mx_bq_t *q, float *z, float *y, int n)
{
    z[2] = y[n - 1];
    mx_bq_pass(q, z, y, n);
    z[3] = y[n - 1];
}

/* These work on STR samples at a time: the gain both sides share first, then each side in a loop of its own. */
#define STR 32
/* The passes (hal/pi32_pass.h) each want a place more than they have samples */
#define PASS (STR + 1)
/* how loud the louder side is */
static void level(float *t, const float *l, const float *r, int n) { pi32_peak2(t, l, r ? r : l, n); }
/* e[] (most: its highest) through a compressor's curve, in dB; 0: all of it is under the threshold, nothing to do */
static int curve(float *e, int n, int32_t most, float thr, float slope, float knee)
{
    const float k[6] = {6.0205999f, thr, -slope, 0.5f * knee, -0.5f * knee, 2.0f * knee};
    fm_bits_t rest;
    rest.f = rest_lin(thr - 0.5f * knee);
    if (most < rest.i)
        return 0;
    pi32_log2(e, e, n, ce_lq[0]);
    pi32_knee(e, e, n, k);
    return 1;
}
/* and as a gain, times m */
static void gain_of(float *g, int n, int on, float m)
{
    if (on)
        pi32_exp2(g, g, n, 0.166096405f, m, ce_xq[0]);
    else
        while (n-- > 0)
            *g++ = m;
}
/* x times g, through a tube stage (k: into it, b: off its middle by, tb: what that adds) and a shelf (q, or 0), times out */
static void tube_side(float *x, const float *g, int n, float w, float k, float b, float tb, float out, const mx_bq_t *q, float *zs)
{
    float y[PASS];
    pi32_arg(y, x, g, n, 16.0f * k, 16.0f * b);
    pi32_ctanh(y, n, ce_tq[0]);
    if (q) {
        pi32_lin(y, y, n, 1.0f, -tb);
        bq_over(q, zs, y, n);
        zs[0] = fm_flush(zs[0]);
        zs[1] = fm_flush(zs[1]);
        tb = 0.0f;
    }
    pi32_put(x, y, n, tb, out, w);
}
/* CLIP: the difference of the curve's integral over the step from the sample before, by the step (no fold-back). The
 * integrals at the sample before are kept: the next step begins there */
APART_FN static void clip_process(fxins_t *s, float *l, float *r, int n)
{
    fxi_clip_t *c = &s->m.clip;
    const float g = c->drive / c->ceil, out = c->ceil * c->trim, k = c->knee, k1 = 1.0f - k, w = s->mix;
    int ch;
    for (ch = 0; ch < 2; ch++) {
        float *x = ch ? r : l, v = c->x1[ch] * g, h = hard_ad(v), s1 = 0.0f;
        const float *end = x + n;
        int have = 0;                                     /* s1 is soft_ad(v) */
        if (!x)
            continue;
        c->x1[ch] = x[n - 1];
        for (; x != end; x++) {
            const float in = *x, a = in * g, d = a - v, e = fm_fabsf(d), h0 = h;
            float y;
            h = hard_ad(a);
            if (e < 0.1f) {                               /* close: the difference of the integrals would be mostly rounding (a
                                                           * hiss that swelled as a low note died away), so the curve at the
                                                           * midpoint and its next term instead (within 3e-6) */
                const float m = 0.5f * (a + v), t = ce_tanh(m);
                y = k1 * (e < 1e-4f ? hard(m) : (h - h0) / d) + k * (t - d * d * (1.0f / 12.0f) * t * (1.0f - t * t));
                have = 0;
            } else {
                const float s0 = have ? s1 : soft_ad(v);
                s1 = soft_ad(a);
                have = 1;
                y = (k1 * (h - h0) + k * (s1 - s0)) / d;
            }
            v = a;
            *x = in + (y * out - in) * w;
        }
    }
}
static void dyn_piece(fxins_t *s, float *l, float *r, int n)
{
    fxi_dyn_t *d = &s->m.dyn;
    const float w = s->mix, k0 = d->k[0], k1 = d->k[1], k2 = d->k[2], k3 = d->k[3], thr = d->thr, slope = d->slope, knee = d->knee;
    const int model = s->now[FXI_MODEL];
    float g[PASS], t[PASS], u[PASS];
    int32_t most;
    int i, ch;
    if (model != FXI_OPTO)
        level(t, l, r, n);
    if (model == FXI_CHCOMP) {
        const float gthr = d->gthr;
        int on;
        most = pi32_follow(g, t, n, &d->e[0], k0, k1);
        on = curve(g, n, most, thr, slope, knee);
        pi32_follow(t, t, n, &d->e[1], k2, k3);          /* the gate's own, faster detector */
        if (gthr > -200.0f || d->e[2] != 0.0f) {
            pi32_log2(t, t, n, ce_lq[0]);
            for (i = 0; i < n; i++)
                t[i] = fm_minf(0.0f, fm_maxf(-40.0f, 2.0f * (6.0205999f * t[i] - gthr)));
            pi32_follow(t, t, n, &d->e[2], d->k[4], d->k[5]);
            for (i = 0; i < n; i++)
                g[i] = on ? g[i] + t[i] : t[i];
            on = 1;
        }
        gain_of(g, n, on, d->makeup);
    } else if (model == FXI_OPTO) {
        const float in = d->in, hk = d->hk, c = d->color;
        float h0 = d->hp[0], h1 = d->hp[1];
        for (i = 0; i < n; i++) {                        /* the side-chain: the input, its highs boosted */
            float sc;
            h0 += (l[i] - h0) * hk;
            sc = fm_fabsf(l[i] + (l[i] - h0) * c);
            if (r) {
                float v;
                h1 += (r[i] - h1) * hk;
                v = fm_fabsf(r[i] + (r[i] - h1) * c);
                sc = v > sc ? v : sc;
            }
            t[i] = sc * in;
        }
        d->hp[0] = h0;
        d->hp[1] = h1;
        most = pi32_follow(t, t, n, &d->e[0], k0, k1);   /* the fast part of the cell */
        i = pi32_follow(g, t, n, &d->e[1], k2, k3);      /* the slow part: charged by the fast */
        most = most > i ? most : i;                      /* (the two together stay under the higher) */
        pi32_mix2(g, t, g, n, 0.6f, 0.4f, 1.0f);
        gain_of(g, n, curve(g, n, most, thr, slope, knee), d->out);
    } else if (model == FXI_VARIMU) {
        const float in = d->in, hw = 0.5f * knee, kd = 2.0f * knee;
        pi32_scale(t, t, n, in);
        most = pi32_follow(g, t, n, &d->e[0], k0, k1);
        if (d->mode >= 4) {                              /* 5, 6: a slow second stage holds after long loud parts */
            pi32_follow(t, g, n, &d->e[1], k1, k2);
            for (i = 0; i < n; i++)
                g[i] = fm_maxf(g[i], 0.7f * t[i]);
        }
        pi32_log2(g, g, n, ce_lq[0]);
        for (i = 0; i < n; i++) {
            const float lv = 6.0205999f * g[i] - thr;
            float a = 0.0f;
            if (lv > -hw) {
                const float sl = slope * fm_minf(1.0f, 0.4f + 0.03f * fm_maxf(0.0f, lv + 9.0f)), v = lv + hw;
                a = lv < hw ? -sl * v * v / kd : -sl * lv;
            }
            g[i] = a;
        }
        gain_of(g, n, 1, in);
    } else if (model == FXI_VCA) {
        const float rest = rest_lin(thr - 0.5f * knee), rr = rest * rest;
        float e0 = d->e[0], hi = 0.0f;
        for (i = 0; i < n; i++) {
            const float a = t[i];
            e0 += (a * a - e0) * k0;                     /* mean square */
            g[i] = e0;
            hi = e0 > hi ? e0 : hi;
        }
        d->e[0] = e0;
        most = 2.0f * hi >= rr;                          /* RMS, sine-calibrated */
        if (most) {
            pi32_log2(t, g, n, ce_lq[0]);
            for (i = 0; i < n; i++) {
                float a = 0.0f;
                if (2.0f * g[i] >= rr) {
                    a = knee_gr((g[i] > 1e-18f ? 3.0103f * t[i] + 3.0103f : -180.0f) - thr, slope, knee);
                    a = a < -60.0f ? -60.0f : a;
                }
                g[i] = a;
            }
        }
        gain_of(g, n, most, d->out);
    } else if (model == FXI_TRANS) {
        const float k4 = d->k[4], in = d->in, c = d->color, out = d->out;
        pi32_follow(g, t, n, &d->e[0], k0, k1);
        pi32_follow(u, t, n, &d->e[1], k2, k3);
        pi32_follow(t, t, n, &d->e[2], k0, k4);
        for (i = 0; i < n; i++) {
            float f, att, sus, gdb;
            f = g[i] + 1e-9f;
            att = fm_clampf(lin_db(f / (u[i] + 1e-9f)), 0.0f, 24.0f);    /* how far the fast runs ahead of the slow */
            sus = fm_clampf(lin_db((t[i] + 1e-9f) / f), 0.0f, 24.0f);    /* how far the long tail outlasts the fast */
            gdb = fm_clampf(in * att + c * sus, -24.0f, 15.0f);
            g[i] = (gdb == 0.0f ? 1.0f : ce_db2lin(gdb)) * out;
        }
    } else {                                             /* FET, LISTEN */
        pi32_scale(t, t, n, d->in);
        most = pi32_follow(g, t, n, &d->e[0], k0, k1);
        gain_of(g, n, curve(g, n, most, thr, slope, knee), d->in);
        pi32_scale(g, g, n, d->makeup);
    }
    for (ch = 0; ch < 2; ch++) {
        float *x = ch ? r : l;
        const float c = d->color, out = d->out;
        if (!x)
            continue;
        if (model == FXI_OPTO)                           /* the tube stage: a touch of second harmonic */
            tube_side(x, g, n, w, 1.0f, 0.08f, 0.0798298f, 1.0f, 0, 0);
        else if (model == FXI_VARIMU) {
            const float b = c * 0.3f;
            pi32_mul_arg(t, u, x, g, n, 16.0f, 16.0f * b);
            pi32_ctanh(u, n, ce_tq[0]);
            pi32_towards(t, t, u, n, c, ce_tanh(b), 1.0f);     /* the tubes: even and odd */
            pi32_put(x, t, n, 0.0f, out, w);
        } else if (model == FXI_LISTEN) {
            pi32_mul_arg(t, u, x, g, n, 32.0f, -0.0f);
            pi32_ctanh(u, n, ce_tq[0]);
            pi32_towards(t, t, u, n, c, 0.0f, 0.5f);     /* DIRT */
            pi32_hp(t, t, n, &d->hp[ch], d->hk, out);    /* TONE: the low end out */
            pi32_put(x, t, n, 0.0f, 1.0f, w);
        } else
            pi32_put_gain(x, g, n, w);
    }
}
APART_FN static void dyn_process(fxins_t *s, float *l, float *r, int n)
{
    fxi_dyn_t *d = &s->m.dyn;
    int i;
    for (i = 0; i < n; i += STR)
        dyn_piece(s, l + i, r ? r + i : 0, n - i < STR ? n - i : STR);
    for (i = 0; i < 3; i++)
        d->e[i] = fm_flush(d->e[i]);
    d->hp[0] = fm_flush(d->hp[0]);
    d->hp[1] = fm_flush(d->hp[1]);
}


/* -------------------------------------------------- EQ, colour, pedals --- */
/* filters whose coefficients moved while they run: their states as the new ones would have left them, so nothing
 * jumps. One that was off is taken as having passed x. */
static void retune(const mx_bq_t *was, const mx_bq_t *q, float (*z)[4], const float *x, int off)
{
    static const mx_bq_t THRU = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    int ch;
    if (off)
        was = &THRU;
    for (ch = 0; ch < 2; ch++) {
        float *s = z[ch];
        if (off) {
            s[0] = s[1] = 0.0f;
            s[2] = s[3] = x[ch];
        }
        s[0] += (q->b1 - was->b1 + q->b2 - was->b2) * s[2] - (q->a1 - was->a1 + q->a2 - was->a2) * s[3];
        s[1] += (q->b2 - was->b2) * s[2] - (q->a2 - was->a2) * s[3];
    }
}
static float pot_db(int p, float range) { return (float)(p - 64) * (range / 64.0f); }   /* 64 = 0 */
static float op_k(float hz) { return 1.0f - fm_expf(-6.2831853f * hz / FS); }   /* one-pole coefficient */
/* the RAT's and the Muff's diodes: hard-ish (|x| past ~1 flattens fast), smooth at the corner */
static inline float diode_hard(float x) { float t = ce_tanh(x); return 0.5f * (t + fm_clampf(x, -1.0f, 1.0f)); }

/* the Muff's tone stack: 39k and 10n, 4n and 22k, a 100k pot between, 100k after; t: 1 = bass */
static void muff_tone(mx_bq_t *q, float t)
{
    const float g1 = 1.0f / 39000.0f, g2 = 1.0f / 22000.0f, c1 = 10e-9f, c2 = 4e-9f, gl = 1e-5f;
    const float ga = 1.0f / (100000.0f * (1.0f - t) + 100.0f), gb = 1.0f / (100000.0f * t + 100.0f), K = 2.0f * FS;
    /* wiper: v (ga + gb + gl) = ga L + gb H; L (g1 + s c1 + ga) = g1 + ga v; H (s c2 + g2 + gb) = s c2 + gb v */
    const float G = ga + gb + gl, a0 = g1 + ga, b0 = g2 + gb;
    const float n0 = ga * g1 * b0, n1 = ga * g1 * c2 + gb * c2 * a0, n2 = gb * c2 * c1;
    const float d0 = G * a0 * b0 - ga * ga * b0 - gb * gb * a0, d1 = G * (a0 * c2 + b0 * c1) - ga * ga * c2 - gb * gb * c1, d2 = G * c1 * c2;
    const float A0 = d0 + d1 * K + d2 * K * K, i = 2.24f / A0;         /* (and the stage after it, +7 dB) */
    q->b0 = (n0 + n1 * K + n2 * K * K) * i; q->b1 = 2.0f * (n0 - n2 * K * K) * i; q->b2 = (n0 - n1 * K + n2 * K * K) * i;
    q->a1 = 2.0f * (d0 - d2 * K * K) / A0; q->a2 = (d0 - d1 * K + d2 * K * K) / A0;
}
/* ---- TUBE EQ's passive network: its polynomials from the four pots, term by term (made by gen_tube.py, mktube.py) */
/* made by rnd/lab/closer/gen_tube.py and mktube.py from the parts' values: the network's two polynomials in s (4,000
    rad/s), powers 0 to 5, first what
 * is under the line, then above it; each coefficient a sum of terms knobs x number: hb^(a/3) hc^(a%3) lb^(b/2)
    lc^(b%2) */
static const uint8_t TUBE_N[12] = {4, 20, 34, 30, 15, 3, 3, 12, 22, 21, 12, 3};
static const uint8_t TUBE_K[179] = {0, 1, 2, 3, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 24, 25, 26, 27,
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
    32, 34, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 14, 15, 17, 18, 19, 21, 22, 23, 25, 26, 27, 29, 30, 31, 33, 34, 35,
    1, 2, 3, 5, 6, 7, 9, 10, 11, 15, 19, 23, 27, 31, 35, 3, 7, 11, 0, 2, 3, 0, 1, 2, 3, 4, 6, 8, 10, 12, 13, 14, 15, 0, 1,
    2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 22, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 14,
    15, 17, 18, 19, 21, 22, 23, 1, 2, 3, 5, 6, 7, 9, 10, 11, 15, 19, 23, 3, 7, 11};
static const float TUBE_C[179] = {4.1294129e-03f, 3.7540118e-02f, 4.1294129e-03f, 3.7540118e-02f, 2.9084972e-04f,
    4.8265570e-02f, 8.5687110e-02f, 8.2459520e-01f, 7.7632963e-04f, 7.0575421e-03f, -6.3517879e-04f, -5.7743527e-03f,
    -1.2890222e-04f, -6.4159474e-04f, -6.4742742e-05f, -5.8326794e-05f, 1.1046350e-03f, 8.3543826e-03f, 1.1046350e-03f,
    8.3543826e-03f, -1.0295300e-03f, -9.2826473e-03f, -1.0126524e-04f, -8.4387703e-04f, 1.9004817e-05f, 2.8631339e-03f,
    5.9243146e-03f, 1.0000000e+00f, 4.3733500e-05f, 8.9744157e-03f, 1.4559215e-02f, 1.2533909e-01f, -7.4057615e-06f,
    -1.4877806e-03f, -2.4271531e-03f, -1.2808074e-02f, 1.5575354e-05f, 9.8385850e-03f, 2.2859428e-02f, 1.8260722e-01f,
    2.0767139e-04f, 1.5706239e-03f, -1.3818318e-04f, 1.8879217e-03f, -3.1571127e-05f, 1.7451377e-04f, -1.7292728e-05f,
    1.5864888e-05f, -1.4516373e-05f, -9.1907491e-03f, -2.1292108e-02f, -1.9286818e-01f, -1.9355163e-04f, -1.7451377e-03f,
    1.2691910e-05f, -1.5864888e-04f, 1.7451377e-05f, 1.5864888e-06f, 2.2171974e-07f, 1.6925802e-04f, 3.8707491e-04f,
    5.8113475e-02f, 2.9562632e-06f, 4.1172992e-04f, 8.1977103e-04f, 1.6838215e-01f, -4.9085964e-07f, -6.7613894e-05f,
    -1.3947486e-04f, -2.8003863e-02f, 1.3706311e-04f, 2.9281665e-04f, 2.0337754e-01f, 1.8275082e-03f, 3.9042220e-03f,
    2.8311718e-02f, -2.7782592e-04f, -5.9353719e-04f, 3.1286829e-03f, -1.2774408e-04f, -2.7290781e-04f, -1.8983119e-01f,
    -1.7032544e-03f, -3.6387707e-03f, -3.2696900e-02f, 1.5357212e-04f, 3.2808589e-04f, 1.3961102e-05f, 1.9511337e-06f,
    4.1683312e-06f, 3.4441531e-03f, 2.6015117e-05f, 5.5577749e-05f, 7.7192373e-03f, -4.3195648e-06f, -9.2281612e-06f,
    -1.2733108e-03f, 2.5767865e-03f, 3.4357154e-02f, -5.2231273e-03f, -2.4015887e-03f, -3.2021182e-02f, 2.8871558e-03f,
    3.6681314e-05f, 4.8908419e-04f, -8.1207818e-05f, 4.1243268e-03f, 4.9491922e-02f, 4.1243268e-01f, 3.0068982e-04f,
    4.7512245e-02f, 8.8787175e-02f, 5.7777958e-01f, 7.7537344e-04f, -6.9783610e-03f, -7.7537344e-04f, -7.7537344e-04f,
    2.2436338e-03f, 1.1218169e-01f, 1.3461803e-02f, 1.1218169e-01f, 1.9125206e-05f, 2.8042466e-03f, 6.3368585e-03f,
    1.0168132e+00f, 4.5596921e-05f, 8.9323021e-03f, 1.4166648e-02f, -8.0390719e-02f, -4.5596921e-05f, -8.9323021e-03f,
    -1.4622618e-02f, -8.9323021e-03f, 3.1635236e-05f, 2.1325739e-02f, 4.6588158e-02f, 2.4399630e+00f, 4.2180315e-04f,
    2.1090158e-02f, -1.6872126e-03f, 2.1090158e-02f, -2.1090158e-04f, -2.1090158e-04f, 2.2144666e-07f, 1.6830181e-04f,
    3.9173745e-04f, 5.8760212e-02f, 2.9526221e-06f, 4.0125290e-04f, 8.3064851e-04f, 1.6431600e-01f, -2.9526221e-06f,
    -4.0125290e-04f, -8.6017473e-04f, -1.6832853e-01f, 2.7839008e-04f, 5.9474245e-04f, 4.3971291e-01f, 3.7118677e-03f,
    7.9298993e-03f, 3.8164749e-01f, -1.8559339e-03f, -3.9649496e-03f, -1.8559339e-03f, 1.9487306e-06f, 4.1631971e-06f,
    3.4472895e-03f, 2.5983074e-05f, 5.5509295e-05f, 7.3097069e-03f, -2.5983074e-05f, -5.5509295e-05f, -7.5695377e-03f,
    5.2337335e-03f, 6.9783114e-02f, -3.4891557e-02f, 3.6636135e-05f, 4.8848180e-04f, -4.8848180e-04f};

typedef struct { float r, i; } cx_t;
static __attribute__((noinline)) cx_t cx_mul(cx_t a, cx_t b) { cx_t c = {a.r * b.r - a.i * b.i, a.r * b.i + a.i * b.r}; return c; }
static __attribute__((noinline)) cx_t cx_div(cx_t a, cx_t b)
{
    const float k = 1.0f / (b.r * b.r + b.i * b.i);
    cx_t c = {(a.r * b.r + a.i * b.i) * k, (a.i * b.r - a.r * b.i) * k};
    return c;
}
static cx_t cx_sqrt(cx_t a)
{
    const float m = fm_sqrtf(a.r * a.r + a.i * a.i), r = fm_sqrtf(0.5f * fm_maxf(m + a.r, 0.0f)), i = fm_sqrtf(0.5f * fm_maxf(m - a.r, 0.0f));
    cx_t c = {r, a.i < 0.0f ? -i : i};
    return c;
}
/* a root of the polynomial p of degree n, from x on (Laguerre) */
static cx_t a_root(const float *p, int n, cx_t x)
{
    int k, i;
    for (k = 0; k < 20; k++) {
        cx_t v = {p[n], 0.0f}, d = {0.0f, 0.0f}, f = d, G, H, q, a, b, s;
        const float N = (float)n;
        if (x.i == 0.0f)                               /* (the same in real numbers: nearly always, and a quarter of the time) */
            for (i = n - 1; i >= 0; i--) {
                f.r = f.r * x.r + d.r;
                d.r = d.r * x.r + v.r;
                v.r = v.r * x.r + p[i];
            }
        else for (i = n - 1; i >= 0; i--) {
            f = cx_mul(f, x); f.r += d.r; f.i += d.i;
            d = cx_mul(d, x); d.r += v.r; d.i += v.i;
            v = cx_mul(v, x); v.r += p[i];
        }
        if (v.r * v.r + v.i * v.i < 1e-13f * p[0] * p[0])
            break;
        G = cx_div(d, v);
        q = cx_div(f, v);
        H = cx_mul(G, G);
        H.r -= 2.0f * q.r; H.i -= 2.0f * q.i;
        a = cx_mul(G, G);
        a.r = (N - 1.0f) * (N * H.r - a.r); a.i = (N - 1.0f) * (N * H.i - a.i);
        q = cx_sqrt(a);
        a.r = G.r + q.r; a.i = G.i + q.i;
        b.r = G.r - q.r; b.i = G.i - q.i;
        if (b.r * b.r + b.i * b.i > a.r * a.r + a.i * a.i)
            a = b;
        b.r = N; b.i = 0.0f;
        s = cx_div(b, a);
        x.r -= s.r; x.i -= s.i;
        if (s.r * s.r + s.i * s.i < 1e-13f * (x.r * x.r + x.i * x.i))
            break;
    }
    return x;
}
/* the integrals of u e^(z (1 - u)) and u u e^(z (1 - u)) over a sample, for a real z <= 0 (e: e^z) */
static void j12(float z, float e, float *j1, float *j2)
{
    if (z > -0.5f) {
        *j1 = 0.5f + z * (1.0f / 6 + z * (1.0f / 24 + z * (1.0f / 120 + z * (1.0f / 720 + z * (1.0f / 5040)))));
        *j2 = 2.0f * (1.0f / 6 + z * (1.0f / 24 + z * (1.0f / 120 + z * (1.0f / 720 + z * (1.0f / 5040)))));
    } else {
        *j1 = (e - 1.0f - z) / (z * z);
        *j2 = (2.0f * *j1 - 1.0f) / z;
    }
}
#define TUBE_W 0.0907029478f                           /* 4,000 rad/s in a sample's time */
/* The knobs (0..1) into three one-pole parts and one of second order beside each other, and the share that goes straight through.
 * Each hears the network's answer as if the samples were joined by slightly bent lines, so all of them stay in step (within 0.6 dB up to 12 kHz).
 * o: poles 0..2, their shares 3..5, the pair's a1 a2 6 7, its shares 8 9, straight 10, and of the sample before 11 */
static void tube_net(float *o, float lb, float lc, float hb, float hc)
{
    float k[12], q[6], re[5];
    float kp[36];
    cx_t rt, r[5];
    int i, j, n, at = 0, cnt = 0, pair = 0;
    const float vh[3] = {1.0f, hb, hb * hb}, vc[3] = {1.0f, hc, hc * hc};
    for (i = 0; i < 9; i++) {
        const float h = vh[i / 3] * vc[i % 3];
        kp[4 * i] = h;
        kp[4 * i + 1] = h * lc;
        kp[4 * i + 2] = h * lb;
        kp[4 * i + 3] = h * (lb * lc);
    }
    for (i = 0; i < 12; i++) {
        float t = 0.0f;
        for (j = TUBE_N[i]; j > 0; j--, at++)
            t += TUBE_C[at] * kp[TUBE_K[at]];
        k[i] = t;
    }
    for (i = 0; i < 6; i++)
        q[i] = k[i];
    for (n = 5; n > 0;) {                              /* the smallest first, each taken out of what is left */
        rt.r = rt.i = 0.0f;
        rt = a_root(q, n, rt);
        if (fm_fabsf(rt.i) < 1e-3f * fm_fabsf(rt.r)) {
            re[cnt++] = rt.r;
            for (i = n - 1; i > 0; i--)
                q[i] += rt.r * q[i + 1];
            for (i = 0; i < n; i++)
                q[i] = q[i + 1];
            n--;
        } else {
            const float s = 2.0f * rt.r, m = -(rt.r * rt.r + rt.i * rt.i);
            r[3] = rt; r[4] = rt; r[4].i = -rt.i;
            pair = 1;
            q[n - 1] += s * q[n];
            for (i = n - 2; i > 1; i--)
                q[i] += s * q[i + 1] + m * q[i + 2];
            for (i = 0; i < n - 1; i++)
                q[i] = q[i + 2];
            n -= 2;
        }
    }
    for (i = 1; i < cnt; i++)                          /* by size */
        for (j = i; j > 0 && re[j] > re[j - 1]; j--) {
            const float t = re[j];
            re[j] = re[j - 1];
            re[j - 1] = t;
        }
    for (i = 1; i < cnt; i++)
        if (re[i] > 1.01f * re[i - 1])                 /* (two the same would have no finite shares) */
            re[i] = 1.01f * re[i - 1];
    if (!pair) {                                       /* all real: the two closest make the pair */
        int b = 1;
        for (i = 2; i < 5; i++)
            if (re[i] * re[b - 1] < re[b] * re[i - 1])
                b = i;
        r[3].r = re[b - 1]; r[4].r = re[b]; r[3].i = r[4].i = 0.0f;
        for (i = b + 1; i < 5; i++)
            re[i - 2] = re[i];
    }
    for (i = 0; i < 3; i++) {
        r[i].r = re[i];
        r[i].i = 0.0f;
    }
    o[10] = k[11] / k[5];
    o[11] = 0.0f;
    o[8] = o[9] = 0.0f;
    {
        cx_t g[2], a[2];
        for (i = 0; i < 5; i++) {
            cx_t N = {k[11], 0.0f}, D = {k[5], 0.0f}, z, b0, b1, b2, e, w, u, v;
            for (j = 4; j >= 0; j--) {
                N = cx_mul(N, r[i]);
                N.r += k[6 + j];
            }
            for (j = 0; j < 5; j++)
                if (j != i) {
                    z.r = r[i].r - r[j].r; z.i = r[i].i - r[j].i;
                    D = cx_mul(D, z);
                }
            N = cx_div(N, D);                          /* its share, per 4,000 rad/s */
            N.r *= TUBE_W; N.i *= TUBE_W;
            z.r = r[i].r * TUBE_W; z.i = r[i].i * TUBE_W;
            {
                const float m = fm_expf(z.r);
                e.r = m * fm_cosf(z.i); e.i = m * fm_sinf(z.i);
            }
            /* w, u, v: the integrals of e^(z (1 - u)) by 1, u and u u */
            if (z.i == 0.0f) {
                w.r = (e.r - 1.0f) / z.r;
                j12(z.r, e.r, &u.r, &v.r);
                w.i = u.i = v.i = 0.0f;
            } else {
                cx_t t = {e.r - 1.0f, e.i};
                w = cx_div(t, z);
                t.r = w.r - 1.0f; t.i = w.i;
                u = cx_div(t, z);
                t.r = 2.0f * u.r - 1.0f; t.i = 2.0f * u.i;
                v = cx_div(t, z);
            }
            b2.r = 0.8f * (v.r - u.r); b2.i = 0.8f * (v.i - u.i);          /* (the bend) */
            b0.r = u.r + b2.r; b0.i = u.i + b2.i;
            b1.r = w.r - u.r - 2.0f * b2.r; b1.i = w.i - u.i - 2.0f * b2.i;
            z = cx_mul(N, b0);
            o[10] += z.r;                              /* (a pair's two: the i parts go) */
            z = cx_mul(e, b0);
            z.r += b1.r; z.i += b1.i;
            w = cx_mul(z, N);
            o[11] += w.r;
            z = cx_mul(z, e);
            z.r += b2.r; z.i += b2.i;
            z = cx_mul(z, N);
            if (i < 3) {
                o[i] = e.r;
                o[3 + i] = z.r;
            } else {
                g[i - 3] = z;
                a[i - 3] = e;
            }
        }
        o[6] = a[0].r + a[1].r;
        o[7] = -(a[0].r * a[1].r - a[0].i * a[1].i);
        o[8] = g[0].r + g[1].r;
        o[9] = -(g[0].r * a[1].r - g[0].i * a[1].i + g[1].r * a[0].r - g[1].i * a[0].i);
    }
}
/* The knobs moved: each part's state as its new pole would have left it. What a part holds, over its gain at rest, is
 * the input smoothed at its pole, so it goes on from there. */
static void tube_retune(const fxi_flt_t *was, fxi_flt_t *f)
{
    const float *a = &was->q[0].b0, *b = &f->q[0].b0;
    int ch, i;
    for (ch = 0; ch < 2; ch++) {
        const float g = (1.0f - a[6] - a[7]) / (1.0f - b[6] - b[7]);
        for (i = 0; i < 3; i++)
            f->st[ch][i] *= (1.0f - a[i]) / (1.0f - b[i]);
        f->z[0][ch][0] *= g;
        f->z[0][ch][1] *= g;
    }
}
static void flt_update(fxins_t *s)
{
    fxi_flt_t *f = &s->m.flt;
    const int m = s->now[FXI_MODEL];
    const float p1 = (float)s->now[FXI_P1] / 127.0f, p2 = (float)s->now[FXI_P2] / 127.0f;
    const float p3 = (float)s->now[FXI_P3] / 127.0f, p4 = (float)s->now[FXI_P4] / 127.0f;
    int k;
    for (k = 0; k < 4; k++)
        f->on[k] = 0;
    switch (m) {
    case FXI_CHEQ:
        f->on[0] = s->now[FXI_P1] != 64;
        f->on[1] = s->now[FXI_P2] != 64;
        f->on[2] = s->now[FXI_P4] != 64;
        mx_bq_lowshelf_m(&f->q[0], 80.0f, 0.7f, pot_db(s->now[FXI_P1], 15.0f));
        mx_bq_peak_m(&f->q[1], 200.0f * fm_exp2f(p3 * 5.1292830f), 0.9f, pot_db(s->now[FXI_P2], 15.0f));   /* 200 Hz .. 7 kHz */
        mx_bq_highshelf_m(&f->q[2], 10000.0f, 0.7f, pot_db(s->now[FXI_P4], 15.0f));
        break;
    case FXI_TUBEEQ:                                   /* the passive network, then the tube make-up */
        tube_net(&f->q[0].b0, fm_clampf(p1, 0.0008f, 0.9995f), fm_clampf(p2, 0.0008f, 0.9995f), fm_clampf(p3, 0.0008f, 0.9995f),
                 fm_clampf(p4, 0.0008f, 0.9995f));               /* (twelve numbers, in the filters' places; 1 kHz at gain 1 with the knobs at 0) */
        for (int i = 0; i < 9; i++)
            if (i != 3 && i != 4)
                (&f->q[0].b0)[3 + i] *= 16.0f;                            /* (the shares, for the curve's own scale: not the pair's a1, a2) */
        (&f->q[0].b0)[12] = 16.0f * 0.15f;                                /* the tube stage's bias */
        break;
    case FXI_TAPESAT:
        f->a[0] = fm_db2lin(18.0f * p1);                                  /* DRIVE */
        f->a[1] = 1.0f / f->a[0];
        f->on[0] = 1;
        mx_bq_highshelf_m(&f->q[0], 3000.0f, 0.7f, 6.0f);                 /* pre-emphasis */
        mx_bq_highshelf_m(&f->q[1], 3000.0f, 0.7f, -6.0f);                /* de-emphasis */
        f->on[2] = s->now[FXI_P2] > 0;
        mx_bq_peak_m(&f->q[2], 62.0f, 1.2f, 4.5f * p2);                   /* the head bump */
        f->a[2] = op_k(22000.0f - 16000.0f * p3);                         /* HF LOSS: 22 .. 6 kHz */
        f->a[3] = fm_db2lin(pot_db(s->now[FXI_P4], 24.0f));
        break;
    case FXI_CONSOLE:
        f->a[0] = fm_db2lin(24.0f * p1);
        f->a[1] = 1.0f / f->a[0];
        f->a[2] = p2;                                                     /* 0 VCA desk .. 1 transformer */
        f->on[0] = 1;
        mx_bq_lowshelf_m(&f->q[0], 120.0f, 0.7f, 2.0f * p2);              /* the transformer's weight */
        f->on[1] = s->now[FXI_P3] != 64;                                  /* TONE tilt at 1 kHz */
        mx_bq_highshelf_m(&f->q[1], 1000.0f, 0.5f, pot_db(s->now[FXI_P3], 6.0f));
        f->a[3] = fm_db2lin(pot_db(s->now[FXI_P4], 24.0f));
        break;
    case FXI_RAT: {
        const float rd = 100000.0f * p1 * p1 * p1;                        /* DIST: 0 .. 100k in the op-amp's feedback, over two legs: */
        f->a[0] = rd * (1.0f / 47.0f);                                    /* 47 ohm from 1.5 kHz up */
        f->a[6] = rd * (1.0f / 560.0f);                                   /* 560 ohm from 60 Hz up */
        f->a[7] = op_k(1539.0f);
        f->a[1] = op_k(fm_minf(16000.0f, 330000.0f * 47.0f / (rd + 1.0f)));          /* the LM308's bandwidth at each one's gain */
        f->q[3].b0 = op_k(fm_minf(16000.0f, 330000.0f * 560.0f / (rd + 1.0f)));
        f->a[2] = op_k(60.0f);                                            /* the input coupling */
        f->a[3] = op_k(32000.0f * fm_exp2f(-6.0f * p2));                  /* FILTER: 32 kHz .. 500 Hz */
        f->a[4] = fm_db2lin(pot_db(s->now[FXI_P3], 24.0f)) * (s->now[FXI_P4] ? 0.44f : 0.757f);
        f->a[5] = s->now[FXI_P4] ? 0.5f : 1.0f;                           /* TURBO: LEDs clip later */
        break;
    }
    case FXI_SCREAM:
        f->a[0] = 2.0f * (10.9f + 106.4f * p1 * p1);                                /* DRIVE: 11.9 .. 118, into two diodes */
        f->a[1] = op_k(720.0f);                                           /* only what is above 720 Hz is boosted */
        f->a[2] = op_k(723.0f);                                           /* the tone stage's low-pass ... */
        f->a[3] = 0.15f + 1.7f * p2;                                      /* ... and how much of the highs come back */
        f->a[4] = fm_db2lin(pot_db(s->now[FXI_P3], 24.0f)) * 0.393f;
        break;
    case FXI_MUFF:
        f->a[0] = fm_db2lin(40.0f) * (0.01f + 0.99f * p1);                /* booster and stage one, SUSTAIN before it */
        f->a[1] = fm_db2lin(25.2f);
        muff_tone(&f->q[0], 1.0f - p2);
        f->a[4] = fm_db2lin(pot_db(s->now[FXI_P3], 24.0f)) * 0.405f;
        f->a[5] = op_k(55.0f);                                            /* each stage's band: 55 .. 900 Hz, 94 .. 1170 Hz */
        f->a[6] = op_k(900.0f);
        f->a[7] = op_k(94.0f);
        f->a[2] = op_k(1170.0f);
        break;
    }
    (void)p4;
}

/* CHEQ: each filter in a pass of its own over a short stretch, its numbers and state in registers */
APART_FN static void eq_process(fxins_t *s, float *l, float *r, int n)
{
    fxi_flt_t *f = &s->m.flt;
    float t[66];                                          /* (two more: mx_blend reads ahead) */
    int ch, i, k;
    for (ch = 0; ch < 2; ch++) {
        float *x = ch ? r : l;
        int left = x ? n : 0;
        while (left > 0) {
            const int m = left < 64 ? left : 64;
            for (i = 0; i < m; i++)
                t[i] = x[i];
            for (k = 0; k < 3; k++)
                if (f->on[k]) {
                    float *z = f->z[k][ch];
                    z[2] = t[m - 1];
                    mx_bq_pass(&f->q[k], z, t, m);
                    z[3] = t[m - 1];
                }
            mx_blend(x, t, s->mix, m);
            x += m;
            left -= m;
        }
        for (k = 0; k < 4 && x; k++) {
            f->z[k][ch][0] = fm_flush(f->z[k][ch][0]);
            f->z[k][ch][1] = fm_flush(f->z[k][ch][1]);
        }
    }
}
/* in passes (hal/pi32_pass.h), into the tube's curve sixteen times as large (flt_update) */
APART_FN static void tube_process(fxins_t *s, float *l, float *r, int n)
{
    fxi_flt_t *f = &s->m.flt;
    const float *c = &f->q[0].b0, w = s->mix, p1 = c[6], p2 = c[7], h1 = c[8], h2 = c[9];
    int ch, i;
    for (ch = 0; ch < 2; ch++) {
        float *x = ch ? r : l, *st = f->st[ch], *z = f->z[0][ch];
        const float *end = x + n;
        if (!x)
            continue;
        while (x != end) {
            float y[PASS], v[PASS + 2], q[2];
            const int k = end - x > STR ? STR : (int)(end - x);
            const float x1 = st[3];
            pi32_two(y, x, k, c + 10, x1);
            for (i = 0; i < 3; i++) {                            /* (each hears the sample before) */
                y[0] += c[3 + i] * st[i];
                st[i] = pi32_pole(y + 1, x, k - 1, c[i] * st[i] + x1, c[i], c[3 + i]);
            }
            v[0] = z[1];
            v[1] = z[0];
            v[2] = x1 + (p1 * z[0] + p2 * z[1]);
            q[0] = p1 * v[2] + p2 * z[0];
            q[1] = p2 * v[2];
            pi32_ring(v + 3, x, k - 1, q, p1, p2);
            pi32_taps(y, v, k, h1, h2);
            z[1] = v[k];
            z[0] = v[k + 1];
            st[3] = x[k - 1];
            pi32_ctanh(y, k, ce_tq[0]);
            pi32_put(x, y, k, ce_qtanh(16.0f * 0.15f), 1.0f, w);             /* the 12AX7 / 12AU7 make-up: a touch of even */
            x += k;
        }
        for (i = 0; i < 3; i++)
            st[i] = fm_flush(st[i]);
        z[0] = fm_flush(z[0]);
        z[1] = fm_flush(z[1]);
    }
}
/* one loop per model, each side by itself, its state in locals */
APART_FN static void flt_process(fxins_t *s, float *l, float *r, int n)
{
    fxi_flt_t *f = &s->m.flt;
    const int m = s->now[FXI_MODEL];
    const float w = s->mix, a0 = f->a[0], a1 = f->a[1], a2 = f->a[2], a3 = f->a[3], a4 = f->a[4], a5 = f->a[5];
    int ch;
    for (ch = 0; ch < 2; ch++) {
        float *x = ch ? r : l, *st = f->st[ch], s0 = st[0], s1 = st[1];
        const float *end = x + n;
        if (!x)
            continue;
        if (m == FXI_CONSOLE) {
            const float b = 0.25f * a2, tb = fm_tanhf(b);
            while (x != end) {
                float y[PASS], lo[PASS];
                const int k = end - x > STR ? STR : (int)(end - x);
                pi32_scale(y, x, k, a0);
                pi32_scale(lo, x, k, 16.0f * a0);
                bq_over(&f->q[0], f->z[0][ch], y, k);            /* the transformer leans on the lows */
                pi32_lin(y, y, k, 16.0f, 16.0f * b);
                pi32_ctanh(y, k, ce_tq[0]);
                pi32_ctanh(lo, k, ce_tq[0]);
                pi32_lin(y, y, k, 1.0f, -tb);
                pi32_mix2(y, lo, y, k, 1.0f - a2, a2, a1);
                if (f->on[1])
                    bq_over(&f->q[1], f->z[1][ch], y, k);
                pi32_put(x, y, k, 0.0f, a3, w);
                x += k;
            }
            for (int k = 0; k < 2; k++)
                z_out(f->z[k][ch], f->z[k][ch]);
        } else
            while (x != end) {
                float y[PASS], t[PASS];
                const int k = end - x > STR ? STR : (int)(end - x);
                if (m == FXI_RAT) {
                    pi32_hp(y, x, k, &s0, a2, f->a[6]);          /* the 560 ohm leg: the lows out ... */
                    pi32_lp(y, y, k, &f->z[0][ch][0], f->q[3].b0);
                    pi32_hp(t, x, k, &st[3], f->a[7], a0);       /* ... the 47 ohm leg: only what is above 1.5 kHz */
                    pi32_lp(t, t, k, &s1, a1);                   /* the op-amp's bandwidth */
                    pi32_sum(t, t, y, k);
                    pi32_mix2(y, t, x, k, 1.0f, 1.0f, 16.0f * a5);
                    pi32_both(y, y, k, 0.5f / a5, 0.0f, ce_tq[0]);
                    pi32_lp(t, y, k, &st[2], a3);                /* FILTER */
                } else if (m == FXI_SCREAM) {
                    pi32_hp(y, x, k, &s0, a1, 8.0f * a0);
                    pi32_ctanh(y, k, ce_tq[0]);
                    pi32_mix2(y, x, y, k, 1.0f, 0.9f, 1.0f);     /* the mids and highs get the gain; the diodes in the feedback: soft */
                    pi32_lp(t, y, k, &s1, a2);                   /* tone: the low-pass, plus some highs back */
                    pi32_mix2(t, t, y, k, 1.0f - 0.5f * a3, 0.5f * a3, 1.0f);
                } else {                                         /* MUFF (16: the curves' own scale) */
                    pi32_hp(y, x, k, &st[3], a5, 16.0f * a0);
                    pi32_lp(y, y, k, &s0, f->a[6]);
                    pi32_both(y, y, k, 0.5f, 0.0f, ce_tq[0]);    /* stage one */
                    pi32_hp(y, y, k, &st[2], f->a[7], 16.0f * a1);
                    pi32_lp(y, y, k, &s1, a2);
                    pi32_both(y, y, k, 0.5f, 0.0f, ce_tq[0]);    /* stage two */
                    pi32_scale(t, y, k, 1.0f);
                    bq_over(&f->q[0], f->z[0][ch], t, k);        /* the tone stack, its scoop included */
                }
                pi32_put(x, t, k, 0.0f, a4, w);
                x += k;
            }
        if (m != FXI_CONSOLE) {
            st[2] = fm_flush(st[2]);
            st[3] = fm_flush(st[3]);
            z_out(f->z[0][ch], f->z[0][ch]);
        }
        st[0] = fm_flush(s0);
        st[1] = fm_flush(s1);
    }
}


/* ------------------------------------------------- the fattener family --- */
static float clk_spb = 22050.0f, clk_pos;              /* fxins_clock: 120 BPM, free running, until told */
void fxins_clock(float spb, float pos)
{
    clk_spb = spb > 100.0f ? spb : 100.0f;
    clk_pos = pos;
}
/* a saturation curve by style: 0 tape (soft, symmetric), 1 tube (even), 2 warm (gentle), 3 amp (hard,
 * a little even), 4 clip */
static inline float sat_style(int st, float x)
{
    switch (st) {
    case 0: return ce_tanh(x);
    case 1: return ce_tanh(x + 0.3f) - 0.29131261f;
    case 2: return x / (1.0f + 0.3f * fm_fabsf(x));
    case 3: return diode_hard(1.5f * x + 0.15f) - diode_hard(0.15f);
    default: return fm_clampf(x, -1.0f, 1.0f);
    }
}
/* PUMP's duck at phase ph (0..1 of its period): 1 - depth * curve */
static float pump_gain(int shape, float ph, float depth)
{
    float c;
    switch (shape) {
    case 0: c = 0.5f + 0.5f * fm_cosf(3.1415927f * fm_minf(1.0f, ph * 1.6f)); break;   /* soft */
    case 1: c = fm_expf(-ph * 7.0f) * fm_minf(1.0f, ph * 200.0f + 0.3f); break;     /* a kick's: fast duck, swell */
    case 2: { float t = 1.0f - fm_minf(1.0f, ph * 1.4f); c = t * t * t; break; }    /* hard */
    default: c = ph < 0.4f ? 1.0f : 0.0f; break;                                    /* square (gated) */
    }
    return 1.0f - depth * c;
}

static void fx2_update(fxins_t *s)
{
    fxi_fx2_t *f = &s->m.fx2;
    const float p1 = (float)s->now[FXI_P1] / 127.0f, p2 = (float)s->now[FXI_P2] / 127.0f;
    const float p3 = (float)s->now[FXI_P3] / 127.0f, p4 = (float)s->now[FXI_P4] / 127.0f;
    f->sel = s->now[FXI_P2];
    switch (s->now[FXI_MODEL]) {
    case FXI_CRUSH:
        f->a[0] = fm_db2lin(24.0f * p1);               /* TUBE */
        f->a[1] = p2;                                  /* MECH */
        f->a[2] = -30.0f * p3;                         /* COMP: its threshold, 4:1 */
        f->a[3] = op_k(500.0f * fm_exp2f(p4 * 5.3219281f));   /* FILTER: 500 Hz .. 20 kHz */
        f->a[4] = tc_ms(5.0f); f->a[5] = tc_ms(120.0f);
        f->a[6] = 1.0f / (1.0f + 0.35f * (f->a[0] - 1.0f));   /* roughly level */
        f->a[7] = fm_db2lin(-0.375f * f->a[2]);        /* make-up: half */
        break;
    case FXI_OTT:
        f->a[0] = p1;                                  /* DEPTH */
        f->a[1] = tc_ms(13.5f * fm_exp2f((p2 - 0.5f) * 4.0f));   /* TIME: OTT's 13.5 / 132 ms at the centre */
        f->a[2] = tc_ms(132.0f * fm_exp2f((p2 - 0.5f) * 4.0f));
        f->a[3] = p3; f->a[4] = p4;                    /* UPWARD, DOWNWARD */
        f->a[5] = op_k(88.0f); f->a[6] = op_k(2500.0f);   /* the bands' splits */
        break;
    case FXI_DEVIL:
        f->a[0] = fm_db2lin(42.0f * p1);
        f->a[1] = op_k(20000.0f * fm_exp2f(-4.3f * p2));   /* DARKNESS: 20 kHz .. 1 kHz */
        f->a[2] = fm_db2lin(pot_db(s->now[FXI_P3], 24.0f)) * 0.35f;
        f->a[3] = tc_ms(0.5f); f->a[4] = tc_ms(60.0f);
        break;
    case FXI_DECAP:
        f->a[0] = fm_db2lin(30.0f * p1 + (s->now[FXI_P4] ? 20.0f : 0.0f));
        f->a[1] = 1.0f / fm_powf(f->a[0], 0.75f);      /* the level held about steady */
        f->on_tone = s->now[FXI_P3] != 64;
        mx_bq_highshelf_m(&f->q[0], 1500.0f, 0.5f, pot_db(s->now[FXI_P3], 9.0f));
        mx_bq_lowshelf_m(&f->q[1], 100.0f, 0.7f, f->sel == 2 ? 2.5f : f->sel == 1 ? -1.0f : 0.0f);   /* N: weight, E: lean */
        break;
    case FXI_TRASH:
        f->a[0] = fm_db2lin(36.0f * p1);
        f->a[1] = op_k(100.0f * fm_exp2f(p3 * 5.6438562f));   /* FILTER: centre 100 Hz .. 5 kHz */
        f->a[2] = op_k(fm_minf(20000.0f, 400.0f * fm_exp2f(p3 * 5.6438562f)));
        f->a[3] = fm_db2lin(pot_db(s->now[FXI_P4], 24.0f)) * 0.5f;
        break;
    case FXI_PUMP: {
        static const float RT[4] = {1.0f, 0.5f, 2.0f, 4.0f};
        f->a[0] = p1;
        f->a[1] = RT[s->now[FXI_P3] & 3];
        f->a[2] = p4;                                  /* OFFSET: the duck later in the period */
        break;
    }
    case FXI_PUNCH:
        f->a[0] = -36.0f * p1;                         /* the threshold */
        f->a[1] = fm_db2lin(-0.4f * f->a[0]);
        f->a[2] = 0.2f + (f->sel == 1 ? 1.2f : 0.3f);  /* the tube stage: DRIVEN is hotter */
        f->a[3] = tc_ms(3.0f); f->a[4] = tc_ms(150.0f);
        f->a[5] = fm_db2lin(pot_db(s->now[FXI_P3], 24.0f));
        f->on_tone = f->sel >= 2;
        mx_bq_highshelf_m(&f->q[0], 2500.0f, 0.6f, f->sel == 2 ? 4.0f : -5.0f);
        break;
    case FXI_SATURN:
        f->a[0] = fm_db2lin(24.0f * p1);
        f->a[1] = fm_db2lin(pot_db(s->now[FXI_P3], 12.0f));   /* > 1: the highs harder, the lows softer */
        f->a[2] = 1.0f / f->a[1];
        f->a[3] = fm_db2lin(pot_db(s->now[FXI_P4], 24.0f)) / fm_powf(f->a[0], 0.6f);
        f->a[5] = op_k(200.0f); f->a[6] = op_k(3000.0f);
        break;
    case FXI_ONEKNOB:
        f->a[0] = p1;
        f->on_tone = 1;
        if (f->sel == 1)
            mx_bq_highshelf_m(&f->q[0], 4000.0f, 0.6f, 10.0f * p1);
        else if (f->sel == 2)
            mx_bq_lowshelf_m(&f->q[0], 90.0f, 0.7f, 8.0f * p1);
        else
            f->on_tone = 0;
        f->a[1] = op_k(20000.0f * fm_exp2f(-6.5f * p1));      /* FILTER: 20 kHz .. 220 Hz */
        f->a[2] = fm_db2lin(18.0f * p1);
        f->a[3] = tc_ms(1.0f); f->a[4] = tc_ms(80.0f);
        break;
    }
    (void)p2;
}

/* a linked detector and its gain, times mk; a level below rest makes none */
static void comp_gain(float *g, const float *l, const float *r, int n, float *ep, float pre, float ka, float kr, float thr, float slope, float knee, float mk)
{
    int32_t most;
    level(g, l, r, n);
    pi32_scale(g, g, n, pre);
    most = pi32_follow(g, g, n, ep, ka, kr);
    gain_of(g, n, curve(g, n, most, thr, slope, knee), mk);
}
static float beat_at(int at, float per)
{
    float ph = (clk_pos + (float)at / clk_spb) / per;
    return ph - fm_floorf(ph);
}
/* SATURN: each of the three bands through the style's curve */
static inline __attribute__((always_inline)) void saturn_side(fxi_fx2_t *f, float *x, int n, float w, int ch, const int sty)
{
    const float d = f->a[0], kl = d * f->a[2], ql = 1.0f / f->a[2], kh = d * f->a[1], qh = 1.0f / f->a[1], out = f->a[3], k0 = f->a[5], k1 = f->a[6];
    const float *end = x + n;
    float s0 = f->st[ch][0], s1 = f->st[ch][1];
    for (; x != end; x++) {
        const float in = *x;
        float y;
        s0 += (in - s0) * k0;
        s1 += (in - s1) * k1;
        y = sat_style(sty, s0 * kl) * ql + sat_style(sty, (s1 - s0) * d) + sat_style(sty, (in - s1) * kh) * qh;
        *x = in + (y * out - in) * w;
    }
    f->st[ch][0] = s0;
    f->st[ch][1] = s1;
}
/* MECH's fold: 0.6 sin 3v, for |v| up to 1.2 (all the tube lets through) */
static inline float fold(float v)
{
    const float z = v * v;
    return v * (1.799996493e+00f + z * (-2.699931385e+00f + z * (1.214615507e+00f + z * (-2.594297589e-01f + z * (3.144789975e-02f + z * (-2.026830326e-03f))))));
}
APART_FN static void crush_side(fxi_fx2_t *f, float *x, const float *g, int n, float w, int ch)
{
    const float a1 = f->a[1];
    float y[PASS];
    int i;
    pi32_lin(y, x, n, 16.0f * f->a[0], 16.0f * 0.2f);            /* tube */
    pi32_ctanh(y, n, ce_tq[0]);
    for (i = 0; i < n; i++) {
        const float v = y[i] - 0.19737532f;
        y[i] = (v + a1 * (fold(v) - v)) * f->a[6];               /* mech: folds */
    }
    pi32_arg(y, y, g, n, 1.0f, -0.0f);
    pi32_lp(y, y, n, &f->st[ch][0], f->a[3]);
    pi32_put(x, y, n, 0.0f, 1.0f, w);
}
APART_FN static void trash_side(fxi_fx2_t *f, float *x, int n, float w, int ch)
{
    const float out = f->a[3];
    const int sel = f->sel & 3;
    float y[PASS], v[PASS], s2 = f->st[ch][2];
    int i, m;
    for (; n > 0; n -= m, x += m) {
        m = n < STR ? n : STR;
        pi32_lp(y, x, m, &f->st[ch][0], f->a[2]);
        pi32_hp(v, y, m, &f->st[ch][1], f->a[1], 16.0f * f->a[0]);   /* band-passed, driven (in sixteenths) */
        if (sel == 0) {
            pi32_both(x, v, m, 0.5f * out * w, 1.0f - w, ce_tq[0]);
            continue;
        }
        if (sel == 3)
            for (i = 0; i < m; i++)
                v[i] = fm_sinf(v[i] * 0.0625f * 1.5f);
        else {
            if (sel == 1)
                pi32_lin(v, v, m, 1.0f, 16.0f * 0.4f);
            pi32_ctanh(v, m, ce_tq[0]);
            if (sel == 2)
                for (i = 0; i < m; i++) {
                    const float t = fm_fabsf(v[i]) * 2.0f;
                    s2 += (t - s2) * 0.002f;
                    v[i] = t - s2;
                }
        }
        pi32_put(x, v, m, sel == 1 ? 0.37994896f : 0.0f, out, w);
    }
    f->st[ch][2] = s2;
}
static void fx2_piece(fxins_t *s, float *l, float *r, int n, int at)
{
    fxi_fx2_t *f = &s->m.fx2;
    const int m = s->now[FXI_MODEL], sel = f->sel;
    const float w = s->mix;
    float g[PASS];
    int i, ch;
    const int pump = m == FXI_PUMP || (m == FXI_ONEKNOB && sel == 3);
    if (m == FXI_CRUSH)
        comp_gain(g, l, r, n, &f->e[0], 1.0f, f->a[4], f->a[5], f->a[2], 0.75f, 6.0f, f->a[7]);
    else if (m == FXI_PUNCH)
        comp_gain(g, l, r, n, &f->e[0], 1.0f, f->a[3], f->a[4], f->a[0], 0.8f, 8.0f, f->a[1]);
    else if (m == FXI_ONEKNOB && sel == 0)
        comp_gain(g, l, r, n, &f->e[0], f->a[2], f->a[3], f->a[4], -3.0f, 0.9f, 4.0f, f->a[2]);   /* LOUDER: drive into a limiter */
    else if (pump)
        for (i = 0; i < n; i++) {
            float ph = beat_at(at + i, m == FXI_PUMP ? f->a[1] : 1.0f);
            if (m == FXI_PUMP) {
                ph -= f->a[2] * 0.5f;
                ph -= fm_floorf(ph);
                g[i] = pump_gain(sel & 3, ph, f->a[0]);
            } else
                g[i] = pump_gain(1, ph, f->a[0] * 0.9f);
        }
    for (ch = 0; ch < 2; ch++) {
        float *x = ch ? r : l;
        if (!x)
            continue;
        if (m == FXI_CRUSH)
            crush_side(f, x, g, n, w, ch);
        else if (m == FXI_PUNCH)
            tube_side(x, g, n, w, f->a[2], 0.1f, 0.09966799f, f->a[5] / f->a[2], f->on_tone ? &f->q[0] : 0, f->z[0][ch]);
        else if (pump)
            pi32_put_gain(x, g, n, w);
        else
            tube_side(x, g, n, w, 1.0f, 0.0f, 0.0f, 1.0f, 0, 0);
    }
}
/* ONEKNOB's plain ones: a shelf (and a curve), a low-pass, a drive */
APART_FN static void oneknob_side(fxi_fx2_t *f, float *x, int n, float w, int ch)
{
    const mx_bq_t q = f->q[0];
    const float k = f->sel == 2 ? 1.0f + f->a[0] : f->a[2], out = f->sel == 2 ? 1.0f / (1.0f + 0.5f * f->a[0]) : 1.0f / fm_powf(f->a[2], 0.6f);
    const float *end = x + n;
    const int sel = f->sel;
    float z[4], s0 = f->st[ch][0];
    z_in(z, f->z[0][ch]);
    for (; x != end; x++) {
        const float in = *x;
        float y = in;
        if (sel == 4)
            y = s0 += (in - s0) * f->a[1];
        else {
            if (sel <= 2)                                        /* BRIGHTER, PHATTER */
                y = bq_tick(&q, z, y);
            if (sel >= 2)                                        /* PHATTER, DRIVE */
                y = ce_tanh(y * k) * out;
        }
        *x = in + (y - in) * w;
    }
    z_out(f->z[0][ch], z);
    f->st[ch][0] = s0;
}
APART_FN static void fx2_process(fxins_t *s, float *l, float *r, int n, int at)
{
    fxi_fx2_t *f = &s->m.fx2;
    const int m = s->now[FXI_MODEL], sel = f->sel;
    const float w = s->mix;
    int i, ch;
    if (m == FXI_CRUSH || m == FXI_PUMP || m == FXI_PUNCH || (m == FXI_ONEKNOB && (sel == 0 || sel == 3)))
        for (i = 0; i < n; i += STR)
            fx2_piece(s, l + i, r ? r + i : 0, n - i < STR ? n - i : STR, at + i);
    else
        for (ch = 0; ch < 2; ch++) {
            float *x = ch ? r : l;
            if (!x)
                continue;
            if (m == FXI_TRASH)
                trash_side(f, x, n, w, ch);
            else if (m == FXI_ONEKNOB)
                oneknob_side(f, x, n, w, ch);
            else if (sel == 0)
                saturn_side(f, x, n, w, ch, 0);
            else if (sel == 1)
                saturn_side(f, x, n, w, ch, 1);
            else if (sel == 2)
                saturn_side(f, x, n, w, ch, 2);
            else if (sel == 3)
                saturn_side(f, x, n, w, ch, 3);
            else
                saturn_side(f, x, n, w, ch, 4);
        }
    for (ch = 0; ch < 2; ch++)
        for (i = 0; i < 3; i++)
            f->st[ch][i] = fm_flush(f->st[ch][i]);
    f->e[0] = fm_flush(f->e[0]);
}


/* ------------------------------------------------- modulation, lo-fi --- */
static inline float tri(float ph) { float t = ph - fm_floorf(ph); return t < 0.5f ? 4.0f * t - 1.0f : 3.0f - 4.0f * t; }
/* read the echo ring of side c at d samples back (linear interpolation) */
static inline float ring_rd(const int16_t *m, uint32_t w, float d)
{
    float rp = (float)w - d, fr;
    int32_t i0, i1;
    if (rp < 0.0f) {
        if (rp < -4.0f * (float)FXI_MOD_LEN)              /* (a place that never was: this ends all the same) */
            rp = 0.0f;
        while (rp < 0.0f)
            rp += (float)FXI_MOD_LEN;
    }
    i0 = (int32_t)rp;
    fr = rp - (float)i0;
    i0 &= FXI_MOD_LEN - 1;
    i1 = (i0 + 1) & (FXI_MOD_LEN - 1);
    return ((float)m[i0] + ((float)m[i1] - (float)m[i0]) * fr) * (1.0f / 16384.0f);
}
static inline int16_t to_q14(float x)
{
    x = fm_clampf(x * 16384.0f, -32767.0f, 32767.0f);
    return (int16_t)x;
}

#define GLIDE_10MS 0.0022651f
static void mod_update(fxins_t *s)
{
    fxi_mod_t *f = &s->m.mod;
    const float p1 = (float)s->now[FXI_P1] / 127.0f, p2 = (float)s->now[FXI_P2] / 127.0f;
    const float p3 = (float)s->now[FXI_P3] / 127.0f, p4 = (float)s->now[FXI_P4] / 127.0f;
    switch (s->now[FXI_MODEL]) {
    case FXI_CHORUS: {
        static const float RT[3] = {0.513f, 0.863f, 9.75f};
        int md = s->now[FXI_P1] > 2 ? 2 : s->now[FXI_P1];
        f->a[0] = RT[md] / FS;                           /* the LFO's step, turns per sample */
        f->a[1] = (md == 2 ? 3.5f : 3.505f) * 0.001f * FS;   /* the centre delay */
        f->a[2] = (md == 2 ? 0.2f : 1.845f) * 0.001f * FS;   /* the swing either way */
        f->a[3] = p2;                                    /* WIDTH: the right side's opposite phase */
        f->a[4] = p3 * 0.0015f;                          /* HISS */
        f->a[5] = op_k(9000.0f);                         /* the BBD's filters */
        break;
    }
    case FXI_FLANGE:
        f->a[0] = 0.05f * fm_exp2f(p1 * 6.6438562f) / FS;   /* 0.05 .. 5 Hz */
        f->a[1] = (0.2f + 4.8f * p4 * p4) * 0.001f * FS;     /* MANUAL */
        if (f->a[5] == 0.0f)
            f->a[5] = f->a[1];                               /* (as it plays: it glides, ~10 ms) */
        f->a[2] = p2;
        f->a[3] = (float)(s->now[FXI_P3] - 64) / 64.0f * 0.95f;
        break;
    case FXI_PHASER: {
        static const uint8_t NS[4] = {4, 6, 8, 12};
        f->a[0] = 0.05f * fm_exp2f(p1 * 6.6438562f) / FS;
        f->a[1] = p2;
        f->a[2] = p3 * 0.85f;
        f->a[3] = (float)NS[s->now[FXI_P4] & 3];
        break;
    }
    case FXI_AUTOFILT:
        f->a[0] = 60.0f * fm_exp2f(p1 * 8.0f);           /* CUTOFF 60 Hz .. 15 kHz */
        f->a[1] = 2.0f * (1.0f - 0.97f * p2);            /* damping: RESO */
        f->a[2] = (float)(s->now[FXI_P3] - 64) / 64.0f * 5.0f;   /* ENV: up to 5 octaves either way */
        f->a[3] = tc_ms(2.0f); f->a[4] = tc_ms(120.0f);
        break;
    case FXI_SP12:
        f->a[0] = 26040.0f / FS;                         /* its sample rate's step */
        f->a[1] = op_k(fm_minf(20000.0f, 1000.0f * fm_exp2f(p1 * 4.33f)));   /* FILTER (127: off) */
        f->a[5] = s->now[FXI_P1] >= 127 ? 0.0f : 1.0f;
        f->a[2] = fm_db2lin(pot_db(s->now[FXI_P2], 18.0f));
        f->a[3] = fm_db2lin(pot_db(s->now[FXI_P4], 24.0f));
        break;
    case FXI_BITS: {
        float bits = 16.0f - 15.0f * p1;
        f->a[0] = fm_exp2f(bits - 1.0f);                 /* steps per unit */
        f->a[1] = fm_exp2f(-p2 * 6.785f);                /* RATE: 44.1 kHz .. ~400 Hz, as a step */
        f->a[3] = fm_db2lin(pot_db(s->now[FXI_P4], 24.0f));
        break;
    }
    case FXI_TREMOLO:
        f->a[0] = (0.5f + 14.5f * p1 * p1) / FS;
        f->a[1] = p2;
        break;
    }
    (void)p4;
}

/* tan(pi fc / FS) as a fraction, num / *den: no divide yet (relative 1e-7 up to 16 kHz) */
static inline float tan_frac(float fc, float *den)
{
    const float x = fc * (3.1415927f / FS), z = x * x;
    *den = 1.0f + z * (-0.461538462f + z * (0.0233100233f - z * 2.07200207e-4f));
    return x * (1.0f + z * (-0.128205128f + z * (2.7972028e-3f - z * 7.4000074e-6f)));
}
/* These work on STR samples at a time: the sweep, the envelope or the gain both sides share first, then each side in a loop
 * of its own. */
static void mod_piece(fxins_t *s, float *l, float *r, int n, int at)
{
    fxi_mod_t *f = &s->m.mod;
    const int m = s->now[FXI_MODEL];
    const float w = s->mix;
    float u[2][STR];                                     /* what the sides share */
    float a6 = f->a[6];
    const uint32_t rnd = f->rnd;
    int i, ch;
    if (m == FXI_CHORUS || m == FXI_FLANGE) {
        float ph = f->ph, a5 = f->a[5];
        for (i = 0; i < n; i++) {
            ph += f->a[0];
            if (ph >= 1.0f)
                ph -= 1.0f;
            u[0][i] = tri(ph);
            if (m == FXI_FLANGE) {
                if (a5 != f->a[1]) {
                    a5 += (f->a[1] - a5) * GLIDE_10MS;
                    if (fm_fabsf(f->a[1] - a5) < 1e-3f)
                        a5 = f->a[1];
                }
                u[1][i] = a5;
            }
        }
        f->ph = ph;
        f->a[5] = a5;
    } else if (m == FXI_TREMOLO) {
        const int sync = s->now[FXI_P4] & 3, shape = s->now[FXI_P3] & 3;
        const float dp = f->a[1] * 0.5f;
        float p = f->ph;
        for (i = 0; i < n; i++) {
            float ph, v;
            if (sync) {
                static const float DIV[4] = {1.0f, 1.0f, 2.0f, 4.0f};
                ph = (clk_pos + (float)(at + i) / clk_spb) * DIV[sync];
                ph -= fm_floorf(ph);
            } else {
                p += f->a[0];
                if (p >= 1.0f)
                    p -= 1.0f;
                ph = p;
            }
            v = shape == 0 || shape == 3 ? fm_sin_turns(ph) : shape == 1 ? tri(ph) : (ph < 0.5f ? 1.0f : -1.0f);
            u[0][i] = 1.0f - dp * (1.0f + v);
            u[1][i] = shape == 3 ? 1.0f - dp * (1.0f - v) : u[0][i];   /* PAN: one side up as the other goes down */
        }
        f->ph = p;
    } else if (m == FXI_AUTOFILT) {
        float e = f->env;
        for (i = 0; i < n; i++) {
            float fc, nu, de, dn, iv;
            e = follow(e, peak2(l, r, i), f->a[3], f->a[4]);
            fc = fm_clampf(f->a[0] * ce_exp2(f->a[2] * fm_minf(1.0f, e * 2.0f)), 20.0f, 16000.0f);
            nu = tan_frac(fc, &de);                      /* g = nu / de; h = 1 / (1 + a1 g + g g) = de de / dn */
            dn = de * de + nu * (f->a[1] * de + nu);
            iv = 1.0f / (de * dn);
            u[0][i] = nu * dn * iv;
            u[1][i] = de * de * de * iv;
        }
        f->env = e;
    }
    for (ch = 0; ch < 2; ch++) {
        float *x = ch ? r : l, *st = f->st[ch], s0 = st[0], s1 = st[1];
        const float *p = u[0], *q = u[1], *end = x + n;
        if (!x)
            continue;
        switch (m) {
        case FXI_CHORUS: {
            int16_t *mm = s->mem + ch * FXI_MOD_LEN;
            const float a1 = f->a[1], a2 = f->a[2], a3 = f->a[3], i3 = 1.0f - a3, a4 = f->a[4], a5 = f->a[5];
            const uint32_t ka = r ? 1664525u * 1664525u : 1664525u, kc = r ? 1013904223u * 1664526u : 1013904223u;   /* the sides take turns */
            uint32_t k = f->w, rn = rnd * 1664525u + 1013904223u;
            if (ch)
                rn = rn * 1664525u + 1013904223u;
            for (; x != end; x++) {
                const float in = *x, lf = *p++, mo = ch ? -lf * a3 + lf * i3 : lf;
                s0 += (in - s0) * a5;
                mm[k] = to_q14(s0 + a4 * ((float)(int32_t)rn * (1.0f / 2147483648.0f)));
                f->rnd = rn;
                rn = rn * ka + kc;
                s1 += (ring_rd(mm, k, a1 + a2 * mo) - s1) * a5;
                *x = in + (0.7071f * (in + s1) - in) * w;
                k = (k + 1u) & (FXI_MOD_LEN - 1u);
            }
            break;
        }
        case FXI_FLANGE: {
            int16_t *mm = s->mem + ch * FXI_MOD_LEN;
            const float a2 = f->a[2] * 0.95f, a3 = f->a[3];
            uint32_t k = f->w;
            for (; x != end; x++) {
                const float in = *x, lf = *p++;
                float d = *q++ * (1.0f + a2 * (ch ? -lf : lf)), wet;
                if (d < 1.0f)
                    d = 1.0f;
                wet = ring_rd(mm, k, d);
                mm[k] = to_q14(tanh_x(in + wet * a3));         /* feedback, kept in bounds */
                *x = in + (0.5f * (in + wet) - in) * w;
                k = (k + 1u) & (FXI_MOD_LEN - 1u);
            }
            break;
        }
        case FXI_AUTOFILT: {
            const float a1 = f->a[1];
            const int sel = s->now[FXI_P4];
            for (; x != end; x++) {                      /* the TPT state-variable filter (Zavalishin): s0, s1 the integrators */
                const float in = *x, g = *p++, hp = (in - (a1 + g) * s0 - s1) * *q++, gh = g * hp, bp = gh + s0, gb = g * bp, lp = gb + s1;
                s0 = gh + bp;
                s1 = gb + lp;
                *x = in + ((sel == 0 ? lp : sel == 1 ? bp : hp) - in) * w;
            }
            break;
        }
        case FXI_SP12: {
            const float a0 = f->a[0], a1 = f->a[1], a2 = f->a[2], a7 = f->a[3] / f->a[2];
            const int lp = f->a[5] > 0.0f;
            float h = f->hold[ch], c = a6, s2 = st[2], s3 = st[3];
            for (; x != end; x++) {
                const float in = *x;
                float y;
                c += a0;                                 /* its clock: a new sample when it wraps */
                if (c >= 1.0f) {
                    c -= 1.0f;
                    h = fm_floorf(fm_clampf(in * a2, -1.0f, 1.0f) * 2047.0f + 0.5f) * (1.0f / 2047.0f);   /* 12 bits */
                }
                y = h;
                if (lp) {                                /* the output's 4-pole low-pass */
                    s0 += (y - s0) * a1;
                    s1 += (s0 - s1) * a1;
                    s2 += (s1 - s2) * a1;
                    y = s3 += (s2 - s3) * a1;
                }
                *x = in + (y * a7 - in) * w;
            }
            f->hold[ch] = h;
            f->a[6] = c;
            st[2] = s2;
            st[3] = s3;
            break;
        }
        case FXI_BITS: {
            const float a0 = f->a[0], ia = 1.0f / a0, a1 = f->a[1], a3 = f->a[3];
            float h = f->hold[ch], c = a6;
            for (; x != end; x++) {
                const float in = *x;
                c += a1;
                if (c >= 1.0f) {
                    c -= fm_floorf(c);
                    h = fm_floorf(fm_clampf(in, -1.0f, 1.0f) * a0 + 0.5f) * ia;
                }
                *x = in + (h * a3 - in) * w;
            }
            f->hold[ch] = h;
            f->a[6] = c;
            break;
        }
        default:                                         /* TREMOLO */
            p = u[ch];
            for (; x != end; x++, p++)
                *x = *x + (*x * *p - *x) * w;
            break;
        }
        st[0] = s0;
        st[1] = s1;
    }
    if (m == FXI_CHORUS || m == FXI_FLANGE)
        f->w = (uint16_t)((f->w + (uint32_t)n) & (FXI_MOD_LEN - 1u));
}
APART_FN static void mod_process(fxins_t *s, float *l, float *r, int n, int at)
{
    fxi_mod_t *f = &s->m.mod;
    const int m = s->now[FXI_MODEL];
    int i, ch;
    if ((m == FXI_CHORUS || m == FXI_FLANGE) && (!s->mem || s->mem_model != m || s->mem_len < fxins_mem_bytes(m)))
        return;                                          /* no echo memory (yet): through */
    for (i = 0; i < n; i += STR)
        mod_piece(s, l + i, r ? r + i : 0, n - i < STR ? n - i : STR, at + i);
    for (ch = 0; ch < 2; ch++) {
        int k;
        for (k = 0; k < 4; k++)
            f->st[ch][k] = fm_flush(f->st[ch][k]);
        for (k = 0; k < 12; k++)
            f->ap[ch][k] = fm_flush(f->ap[ch][k]);
        f->fb[ch] = fm_flush(f->fb[ch]);
    }
    f->env = fm_flush(f->env);
}

/* -------------------------------------------------------------- common --- */
static void update(fxins_t *s)
{
    s->mix = (float)s->now[FXI_MIX] / 127.0f;
    if (s->now[FXI_MODEL] == FXI_CLIP)
        clip_update(s);
    else if (s->now[FXI_MODEL] == FXI_FATTEN)
        fat_update(s);
    else if (s->now[FXI_MODEL] >= FXI_CHORUS)
        mod_update(s);
    else if (s->now[FXI_MODEL] >= FXI_CRUSH)
        fx2_update(s);
    else if (s->now[FXI_MODEL] >= FXI_CHEQ)
        flt_update(s);
    else if (s->now[FXI_MODEL] >= FXI_CHCOMP)
        dyn_update(s);
}

void fxins_init(fxins_t *s)
{
    int i;
    ce_init();
    pi32_clear(s, sizeof *s);
    for (i = 0; i < FXI_NPOTS; i++)
        s->pot[i] = s->now[i] = fxins_param(FXI_OFF, i)->def;
    update(s);
}

#define WARM 14                                        /* x DCK_SEG samples: 10 ms */
static void take_over(fxins_t *s, const fxins_t *was, const float *x)                      /* the knobs, as set, play from here (or go a stride there) */
{
    int i;
    if (s->pot[FXI_MODEL] != s->now[FXI_MODEL]) {
        pi32_clear(&s->m, sizeof s->m);                     /* a new model starts from silence, and is blended in */
        for (i = 0; i < FXI_NPOTS; i++)
            s->now[i] = s->pot[i];
        s->now[FXI_MIX] = s->seen ? 0 : s->pot[FXI_MIX];
        s->warm = s->seen ? WARM : 0;
    } else if (s->now[FXI_MIX] == 0 && s->pot[FXI_MIX] && !s->warm) {
        pi32_clear(&s->m, sizeof s->m);                     /* (it has not run: what it remembers is long over) */
        s->warm = WARM;
    }
    s->dirty = 0;
    for (i = 0; i < FXI_NPOTS; i++) {
        s->now[i] = s->seen && !fxins_param(s->now[FXI_MODEL], i)->names ? (uint8_t)dck_stride(s->now[i], s->pot[i])
                                                                          : s->pot[i];
        if (i == FXI_P1 && was && s->seen && s->now[FXI_MODEL] == FXI_MUFF) {   /* SUSTAIN, 40 dB wide twice over: a quarter more or a fifth less a stride */
            const int o = was->now[i];
            s->now[i] = (uint8_t)(s->now[i] > o + o / 4 + 1 ? o + o / 4 + 1 : s->now[i] < o - o / 5 - 1 ? o - o / 5 - 1 : s->now[i]);
        }
        s->dirty |= s->now[i] != s->pot[i];
    }
    if (s->warm) {                                     /* MIX waits while it finds the level */
        if (--s->warm) {
            s->now[FXI_MIX] = 0;
            s->dirty = 1;
        }
    }
    update(s);
    if (was && was->now[FXI_MODEL] == s->now[FXI_MODEL] && s->now[FXI_MODEL] >= FXI_CHEQ && s->now[FXI_MODEL] < FXI_CHORUS) {
        const int flt = s->now[FXI_MODEL] < FXI_CRUSH;
        if (s->now[FXI_MODEL] == FXI_TUBEEQ) {
            tube_retune(&was->m.flt, &s->m.flt);
            return;
        }
        for (i = 0; i < (flt ? 4 : 2); i++)
            if (flt)
                retune(&was->m.flt.q[i], &s->m.flt.q[i], s->m.flt.z[i], x, !was->m.flt.on[i]
                       && s->now[FXI_MODEL] == FXI_CHEQ);
            else
                retune(&was->m.fx2.q[i], &s->m.fx2.q[i], s->m.fx2.z[i], x, 0);
    }
}

void fxins_set(fxins_t *s, int i, int v)
{
    const x0x_param_t *d = fxins_param(s->pot[FXI_MODEL], i);
    if (!d)
        return;
    s->pot[i] = (uint8_t)(v < 0 ? 0 : v > d->max ? d->max : v);
    s->dirty = 1;
    if (!s->seen)
        take_over(s, 0, 0);                            /* nothing has played: nothing to ease */
}

int fxins_off(const fxins_t *s)
{
    return !s->dirty && (s->now[FXI_MODEL] == FXI_OFF || s->now[FXI_MIX] == 0) && s->dck[0].e == 0.0f && s->dck[1].e == 0.0f;
}
void fxins_rest(fxins_t *s)
{
    float ph = 0.0f;
    if (s->now[FXI_MODEL] >= FXI_CHORUS && s->now[FXI_MODEL] == s->pot[FXI_MODEL])
        ph = s->m.mod.ph;                              /* (an LFO goes on from where it was) */
    pi32_clear(&s->m, sizeof s->m);
    if (s->pot[FXI_MODEL] >= FXI_CHORUS)
        s->m.mod.ph = ph;
    pi32_clear(s->dck, sizeof s->dck);
    s->seen = s->warm = 0;
    take_over(s, 0, 0);
}

uint32_t fxins_mem_bytes(int model)
{
    return model == FXI_CHORUS || model == FXI_FLANGE ? 2u * FXI_MOD_LEN * (uint32_t)sizeof(int16_t) : 0u;
}

void fxins_attach(fxins_t *s, int16_t *mem, uint32_t bytes)
{
    s->mem = mem;
    s->mem_len = mem ? bytes : 0u;
    s->mem_model = s->pot[FXI_MODEL];
    if (mem)
        pi32_clear(mem, bytes);
    if (s->now[FXI_MODEL] == FXI_CHORUS || s->now[FXI_MODEL] == FXI_FLANGE)
        s->m.mod.w = 0;                                /* (another model: its take_over starts at 0) */
}

/* ------------------------------------------------ in loops of their own --- */
/* Models much used, each in a loop of its own with its state in locals: the same sums in the same order as in the
 * shared loops above, without choosing the model and reading everything again for each sample. */
APART_FN static void devil_process(fxins_t *s, float *l, float *r, int n)
{
    fxi_fx2_t *f = &s->m.fx2;
    const float w = s->mix, a0 = f->a[0], ka = f->a[3], kr = f->a[4], k1 = f->a[1], vol = f->a[2];
    const float rest = rest_lin(-6.0f - 1.5f);
    float e = f->e[0], s0 = f->st[0][0], s1 = f->st[1][0];
    int i;
    for (i = 0; i < n; i++) {
        float x = l[i], z = r ? r[i] : 0.0f, a = fm_fabsf(x), g, y;
        if (r && fm_fabsf(z) > a)
            a = fm_fabsf(z);
        e = follow(e, a * a0, ka, kr);
        g = e < rest ? a0 : ce_db2lin(knee_gr(lin_db(e) + 6.0f, 0.95f, 3.0f)) * a0;
        y = ce_tanh(x * g * 1.5f);
        s0 += (y - s0) * k1;
        l[i] = x + (s0 * vol - x) * w;
        if (r) {
            y = ce_tanh(z * g * 1.5f);
            s1 += (y - s1) * k1;
            r[i] = z + (s1 * vol - z) * w;
        }
    }
    f->e[0] = fm_flush(e);
    f->st[0][0] = fm_flush(s0);
    f->st[1][0] = fm_flush(s1);
}
APART_FN static void fet_process(fxins_t *s, float *l, float *r, int n)
{
    fxi_dyn_t *d = &s->m.dyn;
    const float w = s->mix, in = d->in, thr = d->thr, slope = d->slope, knee = d->knee, color = d->color, out = d->makeup * d->out;
    float g[PASS], c[PASS];
    for (; n > 0;) {
        const int m = n < STR ? n : STR;
        int32_t most;
        int ch, i;
        level(g, l, r, m);
        pi32_scale(g, g, m, in);
        most = pi32_follow(g, g, m, &d->e[0], d->k[0], d->k[1]);
        if (!curve(g, m, most, thr, slope, knee)) {     /* at rest: no gain to make, no grit */
            const float k = in * out;
            for (i = 0; i < m; i++)
                g[i] = k;
            pi32_put_gain(l, g, m, w);
            if (r)
                pi32_put_gain(r, g, m, w);
        } else {
            for (i = 0; i < m; i++)
                c[i] = color * fm_minf(1.0f, g[i] * (-1.0f / 20.0f));   /* the FET's grit grows with its work: odd harmonics */
            pi32_exp2(g, g, m, 0.166096405f, in, ce_xq[0]);
            for (ch = 0; ch < (r ? 2 : 1); ch++)
                pi32_grit(ch ? r : l, g, c, m, out * w, 1.0f - w, ce_tq[0]);
        }
        l += m;
        r = r ? r + m : 0;
        n -= m;
    }
    d->e[0] = fm_flush(d->e[0]);
}

/* OTT's gain against a band's level, e^p, in two parts the level's own bits pick: a factor for its octave and a straight line for
 * where it is in it (32 of them, each half its error too low in the middle, half too high at its ends: at most 1/13,000) */
static void pw_make(float *o, float (*m)[2], int i, int n, float p, float g)       /* g * e^p, from the octave 2^(i - 20) on */
{
    const float st = fm_exp2f(p);
    float a = g, y0 = 1.0f;
    for (; i < n; i++, a *= st) {
        if (!(i & 7))                                        /* (or the roundings add up) */
            a = g * fm_exp2f((float)(i - 20) * p);
        o[i] = a;
    }
    for (i = 0; i < 32; i++) {
        const float x = 1.0f + (float)i * 0.03125f, y1 = i < 31 ? ce_exp2(p * ce_log2(x + 0.03125f)) : st, k = (y1 - y0) * 32.0f;
        m[i][0] = y0 - k * x - p * (p - 1.0f) * (y0 + y1) / (x * x) * (1.0f / 32768.0f);
        m[i][1] = k;
        y0 = y1;
    }
}
/* its tables stay from call to call, for each core its own: made anew only when DEPTH, UPWARD or DOWNWARD isn't what it was there last */
typedef struct { ott_t C; float depth, pu, pd; } ott_kept_t;
#ifdef __PI32V2__
static ott_kept_t ott_kept[2] __attribute__((section(".pool")));
#else
static __thread ott_kept_t ott_kept[1];                      /* (the simulator's second core is a thread, if it is one) */
#endif
APART_FN static void ott_process(fxins_t *s, float *l, float *r, int n)
{
    fxi_fx2_t *f = &s->m.fx2;
    const float w = s->mix, depth = f->a[0], pu = -0.75f * f->a[3] * depth, pd = -0.985f * f->a[4] * depth,
                k0 = f->a[5], k1 = f->a[6];
    ott_kept_t *K = &ott_kept[pi32_core()];
    ott_t *C = &K->C;
    ott_seg_t g[3];
    float ka;
    int ch;
    C->ka = f->a[1];
    C->kr = f->a[2];
    if (C->rest == 0.0f || K->depth != depth || K->pu != pu || K->pd != pd) {
        const float rest = fm_db2lin(4.0f * depth);          /* (OTT's own lift) */
        C->rest = rest;
        C->t24 = 0.0630957344f;                              /* -24 dB */
        C->lo = 2.51188643e-4f;                              /* full lift from -72 dB down; -40 dB: */
        C->t40.f = 0.01f;
        pw_make(C->o - 8, C->up, 8, 16, pu, rest * fm_exp2f(pu * 6.64385619f));      /* (e / -40 dB) ^ pu */
        pw_make(C->o - 8, C->dn, 16, 40, pd, rest * fm_exp2f(pd * 3.98631371f));
        K->depth = depth;
        K->pu = pu;
        K->pd = pd;
    }
    ka = ott_steps(g, C);
    for (ch = 0; ch < 2; ch++) {
        float *x = ch ? r : l, *e = f->e + ch * 3;
        int left = n, i;
        if (!x)
            continue;
        g[0].hi = g[1].hi = g[2].hi = -1.0f;                 /* (no line yet) */
        while (left > 0) {
            float y[3][OTT_N + 1];                           /* (pi32_ott looks one ahead) */
            const int to64 = 64 - ((n - left) & 63), h = left < to64 ? left : to64, m = h > OTT_N ? OTT_N : h;     /* (the same places in a stretch played in pieces of 64) */
            left -= m;
            pi32_ott_split(y, x, m, f->st[ch], k0, k1, ka);
            pi32_ott(y, m, e, g);
            if (pi32_ott_sum(y, m) > 0x3F800000)
#ifdef __PI32V2__
                pi32_ott_ceil(y[0], m, ce_tq[0]);
#else
                for (i = 0; i < m; i++) {                    /* upward gain on a sudden hit: a soft ceiling */
                    const float o = y[0][i];
                    if (fm_fabsf(o) > 1.0f)
                        {
                            const float t = 1.0f + ce_qtanh((fm_fabsf(o) - 1.0f) * 16.0f);
                            y[0][i] = o > 0.0f ? t : -t;
                        }
                }
#endif
            mx_blend(x, y[0], w, m);
            x += m;
        }
        f->st[ch][0] = fm_flush(f->st[ch][0]);
        f->st[ch][1] = fm_flush(f->st[ch][1]);
        for (i = 0; i < 3; i++)
            e[i] = fm_flush(e[i]);
    }
}
/* a linked envelope, 4:1 above 0 dBFS after the drive; the highs tilted into the saturator, split at ~460 Hz */
APART_FN static void fat_process(fxins_t *s, float *l, float *r, int n)
{
    fxi_fat_t *f = &s->m.fat;
    const float w = s->mix, kt = 0.064f, pre_hi = fm_db2lin(9.0f * f->color), dr = f->drive, att = f->att, rel = f->rel, mk = f->makeup, gn = f->gain;
    float e = f->env, lo0 = f->lo[0], lo1 = f->lo[1];
    int i;
    for (i = 0; i < n; i++) {
        float x = l[i], z = r ? r[i] : 0.0f, a = fm_fabsf(x), gr = 1.0f, v;
        if (r && fm_fabsf(z) > a)
            a = fm_fabsf(z);
        a *= dr;
        e += (a - e) * (a > e ? att : rel);
        if (e > 1.0f)
            gr = ce_exp2(-0.75f * ce_log2(e));
        v = x * dr * gr;
        lo0 += (v - lo0) * kt;
        v = ce_tanh(lo0 + (v - lo0) * pre_hi);
        v = v * (mk * gn);
        l[i] = x + (v - x) * w;
        if (r) {
            v = z * dr * gr;
            lo1 += (v - lo1) * kt;
            v = ce_tanh(lo1 + (v - lo1) * pre_hi);
            v = v * (mk * gn);
            r[i] = z + (v - z) * w;
        }
    }
    f->env = fm_flush(e);
    f->lo[0] = fm_flush(lo0);
    f->lo[1] = fm_flush(lo1);
}
APART_FN static void tape_process(fxins_t *s, float *l, float *r, int n)
{
    fxi_flt_t *f = &s->m.flt;
    const float w = s->mix, a0 = f->a[0], a1 = f->a[1], a2 = f->a[2], a3 = f->a[3];
    const int loss = f->on[2];
    const mx_bq_t q0 = f->q[0], q1 = f->q[1], q2 = f->q[2];
    int ch, i;
    for (ch = 0; ch < 2; ch++) {
        float *x = ch ? r : l, z0[4], z1[4], z2[4], st = f->st[ch][0];
        if (!x)
            continue;
        z_in(z0, f->z[0][ch]);
        z_in(z1, f->z[1][ch]);
        z_in(z2, f->z[2][ch]);
        for (i = 0; i < n; i++) {
            const float in = x[i];
            float y = tanh_x(bq_tick(&q0, z0, in * a0));
            y = bq_tick(&q1, z1, y) * a1;
            if (loss)
                y = bq_tick(&q2, z2, y);
            st += (y - st) * a2;
            x[i] = in + (st * a3 - in) * w;
        }
        z_out(f->z[0][ch], z0);
        z_out(f->z[1][ch], z1);
        z_out(f->z[2][ch], z2);
        f->st[ch][0] = fm_flush(st);
    }
}
APART_FN static void decap_process(fxins_t *s, float *l, float *r, int n)
{
    fxi_fx2_t *f = &s->m.fx2;
    const float w = s->mix, a0 = f->a[0], a1 = f->a[1];
    const mx_bq_t q = f->q[0], qn = f->q[1];
    const int sel = f->sel, tone = f->on_tone;
    int ch, i;
    for (ch = 0; ch < 2; ch++) {
        float *x = ch ? r : l, z[4], zn[4], s1 = f->st[ch][1];
        if (!x)
            continue;
        z_in(z, f->z[0][ch]);
        z_in(zn, f->z[1][ch]);
        for (i = 0; i < n; i++) {
            const float in = x[i];
            float v = in * a0;
            switch (sel) {
            case 0: v = ce_tanh(v); break;                                       /* A: tape */
            case 1:                                                               /* E: bright */
                v = ce_tanh(v + 0.1f) - 0.09966799f;
                s1 += (v - s1) * 0.3f;
                v += 0.1f * (v - s1);
                break;
            case 2: v = ce_tanh(bq_tick(&qn, zn, v) + 0.25f) - 0.24491866f; break;   /* N: transformer */
            case 3: v = ce_tanh(v + 0.5f) - 0.46211716f; break;                  /* T: triode, even */
            default: v = diode_hard(1.4f * v + 0.2f) - diode_hard(0.2f); break;   /* P: pentode, harsh */
            }
            v *= a1;
            if (tone)
                v = bq_tick(&q, z, v);
            x[i] = in + (v - in) * w;
        }
        z_out(f->z[0][ch], z);
        z_out(f->z[1][ch], zn);
        f->st[ch][1] = fm_flush(s1);
    }
}

/* PHASER: its all-passes' coefficient follows a slow sweep, so it is worked out exactly at the ends and the middle of short
 * stretches and drawn as a parabola between them: two sums a sample in place of 2^x, a tangent and two divides. */
static float ph_c(float d, float mo)
{
    const float t = fm_tanf(3.1415927f * (200.0f * fm_exp2f(2.16f * (1.0f + d * mo))) / FS);
    return (t - 1.0f) / (t + 1.0f);
}
APART_FN static void phaser_process(fxins_t *s, float *l, float *r, int n, int at)
{
    fxi_mod_t *f = &s->m.mod;
    const float w = s->mix, st = f->a[0], fbk = f->a[2];
    const int ns = f->a[3] >= 0.0f && f->a[3] <= 12.0f ? (int)f->a[3] : 0;
    while (n > 0) {
        float p = f->ph, ph[3];
        int k = 32 - (at & 31), ch, i, up = 0;                 /* (counted from the stretch's start: pieces are the same as the whole) */
        if (k > n)
            k = n;
        /* the sweep's own places, added up sample by sample as they always were: its rounding is part of its speed */
        for (i = 0; i < k; i++) {
            const float was = p;
            p += st;
            if (p >= 1.0f)
                p -= 1.0f;
            if (i == 0)
                up = p < 0.5f;
            else if ((p < 0.5f) != up) {                      /* the sweep turns in here: up to there first */
                p = was;
                k = i;
                break;
            }
            if (i == 0)
                ph[0] = p;
            ph[1] = i == k >> 1 ? p : ph[1];
        }
        ph[2] = p;
        f->ph = p;
        if (i < k || k < 3)
            ph[1] = 0.5f * (ph[0] + ph[2]);
        for (ch = 0; ch < 2; ch++) {
            float *x = ch ? r : l, sg = ch ? -1.0f : 1.0f, c, d1, d2, fb = f->fb[ch];
            const float *end = x + k;
            if (!x)
                continue;
            {
                const float h = 0.5f * (float)(k - 1 > 0 ? k - 1 : 1);
                const float ya = ph_c(f->a[1], sg * tri(ph[0])), yb = ph_c(f->a[1], sg * tri(0.5f * (ph[0] + ph[2]))), yc = ph_c(f->a[1], sg * tri(ph[2]));
                const float a2 = (ya - 2.0f * yb + yc) / (2.0f * h * h), a1 = (yb - ya) / h - a2 * h;
                c = ya;
                d1 = a1 + a2;
                d2 = 2.0f * a2;
            }
            for (; x != end; x++) {
                const float in = *x;
                float v = in + fb * fbk;
                v = pi32_allpass(f->ap[ch], c, v, ns);
                fb = v;
                c += d1;
                d1 += d2;
                *x = in + (0.5f * (in + v) - in) * w;
            }
            f->fb[ch] = fb;
        }
        l += k;
        if (r)
            r += k;
        n -= k;
        at += k;
    }
    {
        int ch, k;
        for (ch = 0; ch < 2; ch++) {
            for (k = 0; k < 12; k++)
                f->ap[ch][k] = fm_flush(f->ap[ch][k]);
            f->fb[ch] = fm_flush(f->fb[ch]);
        }
    }
}
static void run(fxins_t *s, float *l, float *r, int n, int at)
{
    if (s->now[FXI_MIX] == 0 && !s->warm)
        return;
    if (s->now[FXI_MODEL] == FXI_CLIP)
        clip_process(s, l, r, n);
    else if (s->now[FXI_MODEL] == FXI_FATTEN)
        fat_process(s, l, r, n);
    else if (s->now[FXI_MODEL] == FXI_TAPESAT)
        tape_process(s, l, r, n);
    else if (s->now[FXI_MODEL] == FXI_DEVIL)
        devil_process(s, l, r, n);
    else if (s->now[FXI_MODEL] == FXI_DECAP)
        decap_process(s, l, r, n);
    else if (s->now[FXI_MODEL] == FXI_FET)
        fet_process(s, l, r, n);
    else if (s->now[FXI_MODEL] == FXI_OTT)
        ott_process(s, l, r, n);
    else if (s->now[FXI_MODEL] == FXI_PHASER)
        phaser_process(s, l, r, n, at);
    else if (s->now[FXI_MODEL] >= FXI_CHORUS)
        mod_process(s, l, r, n, at);
    else if (s->now[FXI_MODEL] >= FXI_CRUSH)
        fx2_process(s, l, r, n, at);
    else if (s->now[FXI_MODEL] == FXI_TUBEEQ)
        tube_process(s, l, r, n);
    else if (s->now[FXI_MODEL] == FXI_CHEQ)
        eq_process(s, l, r, n);
    else if (s->now[FXI_MODEL] >= FXI_CHEQ)
        flt_process(s, l, r, n);
    else if (s->now[FXI_MODEL] >= FXI_CHCOMP)
        dyn_process(s, l, r, n);
}

/* A knob that moves: what plays runs on for DCK_SEG samples while a second run, with the new setting, finds its feet
 * unheard (its filters and envelopes settle); then that one takes over, the step between them eased away (declick.h) */
static void change(fxins_t *s, float *l, float *r, int k, int at)
{
    float nl[DCK_SEG], nr[DCK_SEG];
    const float x[2] = {l[0], r ? r[0] : 0.0f};
    fxins_t old = *s;
    int i;
    for (i = 0; i < k; i++) {
        nl[i] = l[i];
        nr[i] = r ? r[i] : 0.0f;
    }
    run(&old, l, r, k, at);
    take_over(s, &old, x);
    run(s, nl, r ? nr : 0, k, at);
    dck_run(&s->dck[0], l, k);
    dck_hit(&s->dck[0], l[k - 1] - s->dck[0].o, nl[k - 1]);
    if (r) {
        dck_run(&s->dck[1], r, k);
        dck_hit(&s->dck[1], r[k - 1] - s->dck[1].o, nr[k - 1]);
    }
}

void fxins_process(fxins_t *s, float *l, float *r, int n)
{
    fxins_process_at(s, l, r, n, 0, 0);
}

void fxins_process_at(fxins_t *s, float *l, float *r, int n, int at, int more)
{
    DSP_POLL();
    while (n > 0) {
        int k = n;
        if (s->dirty) {
            k = n < DCK_SEG ? n : DCK_SEG;
            change(s, l, r, k, at);
        } else {
            run(s, l, r, k, at);
            dck_run_on(&s->dck[0], l, k, more);
            if (r)
                dck_run_on(&s->dck[1], r, k, more);
        }
        s->seen = 1;
        l += k;
        if (r)
            r += k;
        at += k;
        n -= k;
    }
}
