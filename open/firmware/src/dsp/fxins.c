/* SPDX-License-Identifier: GPL-3.0-only */
/* ReBorn-1 insert-effect slots: see fxins.h. No libc: byte loops, fastmath. */
#include "fxins.h"
#include "fastmath.h"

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
    return a + fm_logf(1.0f + fm_expf(-2.0f * a)) - FM_LN2;
}

static inline float clip_ad(float x, float x1, float k)
{
    float d = x - x1;
    if (fm_fabsf(d) < 0.1f) {                          /* close: the difference of the integrals would be mostly rounding (a
                                                        * hiss that swelled as a low note died away), so the curve at the
                                                        * midpoint and its next term instead (within 3e-6) */
        float m = 0.5f * (x + x1), t = fm_tanhf(m);
        float h = fm_fabsf(d) < 1e-4f ? hard(m) : (hard_ad(x) - hard_ad(x1)) / d;
        return (1.0f - k) * h + k * (t - d * d * (1.0f / 12.0f) * t * (1.0f - t * t));
    }
    return ((1.0f - k) * (hard_ad(x) - hard_ad(x1)) + k * (soft_ad(x) - soft_ad(x1))) / d;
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

static void clip_process(fxins_t *s, float *l, float *r, int n)
{
    fxi_clip_t *c = &s->m.clip;
    const float g = c->drive / c->ceil, out = c->ceil * c->trim, k = c->knee, w = s->mix;
    int i, ch;
    for (ch = 0; ch < 2; ch++) {
        float *x = ch ? r : l, x1 = c->x1[ch] * g, last = c->x1[ch];
        if (!x)
            continue;
        for (i = 0; i < n; i++) {
            float v = x[i] * g, y = clip_ad(v, x1, k) * out;
            x1 = v;
            last = x[i];
            x[i] = x[i] + (y - x[i]) * w;
        }
        c->x1[ch] = last;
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

static void fat_process(fxins_t *s, float *l, float *r, int n)
{
    fxi_fat_t *f = &s->m.fat;
    const float w = s->mix, kt = 0.064f;              /* the tilt splits at ~460 Hz */
    const float pre_hi = fm_db2lin(9.0f * f->color);
    int i;
    for (i = 0; i < n; i++) {
        float a = fm_fabsf(l[i]), gr;
        if (r && fm_fabsf(r[i]) > a)
            a = fm_fabsf(r[i]);
        a *= f->drive;
        f->env += (a - f->env) * (a > f->env ? f->att : f->rel);
        /* the compressor: 4:1 above 0 dBFS (after the drive), on the linked envelope */
        gr = f->env > 1.0f ? fm_powf(f->env, -0.75f) : 1.0f;
        {
            int ch;
            for (ch = 0; ch < 2; ch++) {
                float *x = ch ? r : l, v, hi;
                if (!x)
                    continue;
                v = x[i] * f->drive * gr;
                f->lo[ch] += (v - f->lo[ch]) * kt;     /* tilt the highs up (or down) into the saturator */
                hi = v - f->lo[ch];
                v = f->lo[ch] + hi * pre_hi;
                v = fm_tanhf(v);                       /* (the saturator's harmonics follow the tilt) */
                v *= f->makeup * f->gain;
                x[i] = x[i] + (v - x[i]) * w;
            }
        }
    }
    f->env = fm_flush(f->env);
    f->lo[0] = fm_flush(f->lo[0]); f->lo[1] = fm_flush(f->lo[1]);
}


/* ------------------------------------------------------------ dynamics --- */
static float tc_ms(float ms) { return 1.0f - fm_expf(-1.0f / (ms * 0.001f * FS)); }   /* one pole */
static float pot_out(int p) { return fm_db2lin((float)(p - 64) * (24.0f / 64.0f)); }  /* 64 = 0 dB, +-24 */
static float lin_db(float x) { return x > 1e-9f ? 6.0205999f * fm_log2f(x) : -180.0f; }
/* gain change (dB, <= 0) for `over` dB above the threshold: slope = 1 - 1/ratio, soft knee of `knee` dB */
static float knee_gr(float over, float slope, float knee)
{
    if (knee > 0.0f && over > -0.5f * knee && over < 0.5f * knee) {
        float t = over + 0.5f * knee;
        return -slope * t * t / (2.0f * knee);
    }
    return over > 0.0f ? -slope * over : 0.0f;
}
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
static inline void put(float *x, int i, float y, float w) { x[i] = x[i] + (y - x[i]) * w; }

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
        d->k[0] = tc_ms(15.0f);                          /* the RMS detector's time */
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

static void dyn_process(fxins_t *s, float *l, float *r, int n)
{
    fxi_dyn_t *d = &s->m.dyn;
    const float w = s->mix;
    const int model = s->now[FXI_MODEL];
    int i, ch;
    for (i = 0; i < n; i++) {
        float a = peak2(l, r, i), g, gdb = 0.0f;
        switch (model) {
        case FXI_CHCOMP: {
            float lv;
            d->e[0] = follow(d->e[0], a, d->k[0], d->k[1]);
            lv = lin_db(d->e[0]);
            gdb = knee_gr(lv - d->thr, d->slope, d->knee);
            d->e[1] = follow(d->e[1], a, d->k[2], d->k[3]);            /* the gate's own, faster detector */
            {
                float gl = lin_db(d->e[1]), tgt = gl < d->gthr ? fm_maxf(-40.0f, 2.0f * (gl - d->gthr)) : 0.0f;
                d->e[2] += (tgt - d->e[2]) * (tgt > d->e[2] ? d->k[4] : d->k[5]);
                gdb += d->e[2];
            }
            g = fm_db2lin(gdb) * d->makeup;
            for (ch = 0; ch < 2; ch++) {
                float *x = ch ? r : l;
                if (x)
                    put(x, i, x[i] * g, w);
            }
            break;
        }
        case FXI_FET: {
            float lv, c;
            a *= d->in;
            d->e[0] = follow(d->e[0], a, d->k[0], d->k[1]);
            lv = lin_db(d->e[0]);
            gdb = knee_gr(lv - d->thr, d->slope, d->knee);
            g = fm_db2lin(gdb) * d->in;
            c = d->color * fm_minf(1.0f, -gdb * (1.0f / 20.0f));   /* the FET's grit grows with its work */
            for (ch = 0; ch < 2; ch++) {
                float *x = ch ? r : l, y;
                if (!x)
                    continue;
                y = x[i] * g;
                y = y + c * (fm_tanhf(y) - y);          /* odd harmonics */
                put(x, i, y * d->makeup * d->out, w);
            }
            break;
        }
        case FXI_OPTO: {
            float sc = 0.0f, lv, light;
            for (ch = 0; ch < 2; ch++) {                /* the side-chain: the input, its highs boosted */
                const float *x = ch ? r : l;
                float h, v;
                if (!x)
                    continue;
                d->hp[ch] += (x[i] - d->hp[ch]) * d->hk;
                h = x[i] - d->hp[ch];
                v = fm_fabsf(x[i] + h * d->color);
                sc = v > sc ? v : sc;
            }
            sc *= d->in;
            d->e[0] = follow(d->e[0], sc, d->k[0], d->k[1]);          /* the fast part of the cell */
            d->e[1] = follow(d->e[1], d->e[0], d->k[2], d->k[3]);     /* the slow part: charged by the fast */
            light = 0.6f * d->e[0] + 0.4f * d->e[1];
            lv = lin_db(light);
            gdb = knee_gr(lv - d->thr, d->slope, d->knee);
            g = fm_db2lin(gdb) * d->out;
            for (ch = 0; ch < 2; ch++) {
                float *x = ch ? r : l, y;
                if (!x)
                    continue;
                y = x[i] * g;
                y = fm_tanhf(y + 0.08f) - 0.0798298f;   /* the tube stage: a touch of second harmonic */
                put(x, i, y, w);
            }
            break;
        }
        case FXI_VARIMU: {
            float lv, e;
            a *= d->in;
            d->e[0] = follow(d->e[0], a, d->k[0], d->k[1]);
            e = d->e[0];
            if (d->mode >= 4) {                         /* 5, 6: a slow second stage holds after long loud parts */
                d->e[1] = follow(d->e[1], d->e[0], d->k[1], d->k[2]);
                e = fm_maxf(e, 0.7f * d->e[1]);
            }
            lv = lin_db(e);
            gdb = knee_gr(lv - d->thr, d->slope * fm_minf(1.0f, 0.4f + 0.03f * fm_maxf(0.0f, lv - d->thr + 9.0f)), d->knee);
            g = fm_db2lin(gdb) * d->in;
            for (ch = 0; ch < 2; ch++) {
                float *x = ch ? r : l, y, b = d->color * 0.3f;
                if (!x)
                    continue;
                y = x[i] * g;
                y = y + d->color * (fm_tanhf(y + b) - fm_tanhf(b) - y);   /* the tubes: even and odd */
                put(x, i, y * d->out, w);
            }
            break;
        }
        case FXI_VCA: {
            float lv;
            d->e[0] += (a * a - d->e[0]) * d->k[0];      /* mean square */
            lv = d->e[0] > 1e-18f ? 3.0103f * fm_log2f(d->e[0]) + 3.0103f : -180.0f;   /* RMS, sine-calibrated */
            gdb = knee_gr(lv - d->thr, d->slope, d->knee);
            if (gdb < -60.0f)
                gdb = -60.0f;
            g = fm_db2lin(gdb) * d->out;
            for (ch = 0; ch < 2; ch++) {
                float *x = ch ? r : l;
                if (x)
                    put(x, i, x[i] * g, w);
            }
            break;
        }
        case FXI_TRANS: {
            float f, sl, lo, att, sus;
            d->e[0] = follow(d->e[0], a, d->k[0], d->k[1]);
            d->e[1] = follow(d->e[1], a, d->k[2], d->k[3]);
            d->e[2] = follow(d->e[2], a, d->k[0], d->k[4]);
            f = d->e[0] + 1e-9f;
            sl = d->e[1] + 1e-9f;
            lo = d->e[2] + 1e-9f;
            att = fm_clampf(lin_db(f / sl), 0.0f, 24.0f);    /* how far the fast runs ahead of the slow */
            sus = fm_clampf(lin_db(lo / f), 0.0f, 24.0f);    /* how far the long tail outlasts the fast */
            gdb = fm_clampf(d->in * att + d->color * sus, -24.0f, 15.0f);
            g = fm_db2lin(gdb) * d->out;
            for (ch = 0; ch < 2; ch++) {
                float *x = ch ? r : l;
                if (x)
                    put(x, i, x[i] * g, w);
            }
            break;
        }
        case FXI_LISTEN: {
            float lv;
            a *= d->in;
            d->e[0] = follow(d->e[0], a, d->k[0], d->k[1]);
            lv = lin_db(d->e[0]);
            gdb = knee_gr(lv - d->thr, d->slope, d->knee);
            g = fm_db2lin(gdb) * d->in * d->makeup;
            for (ch = 0; ch < 2; ch++) {
                float *x = ch ? r : l, y;
                if (!x)
                    continue;
                y = x[i] * g;
                y = y + d->color * (fm_tanhf(2.0f * y) * 0.5f - y);   /* DIRT */
                d->hp[ch] += (y - d->hp[ch]) * d->hk;
                y -= d->hp[ch];                          /* TONE: the low end out */
                put(x, i, y * d->out, w);
            }
            break;
        }
        default:
            return;
        }
    }
    for (i = 0; i < 3; i++)
        d->e[i] = fm_flush(d->e[i]);
    d->hp[0] = fm_flush(d->hp[0]);
    d->hp[1] = fm_flush(d->hp[1]);
}


/* -------------------------------------------------- EQ, colour, pedals --- */
static inline float bq_tick(const mx_bq_t *q, float *z, float x)
{
    float y = q->b0 * x + z[0];
    z[0] = q->b1 * x - q->a1 * y + z[1];
    z[1] = q->b2 * x - q->a2 * y;
    z[2] = x;
    z[3] = y;
    return y;
}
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
static inline float diode_hard(float x) { float t = fm_tanhf(x); return 0.5f * (t + fm_clampf(x, -1.0f, 1.0f)); }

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
        f->on[0] = s->now[FXI_P1] > 0;
        f->on[1] = s->now[FXI_P2] > 0;
        f->on[2] = s->now[FXI_P3] > 0;
        f->on[3] = s->now[FXI_P4] > 0;
        /* the 60 Hz setting: the boost a resonant shelf just above, the cut a soft one just below, so
         * together they lift ~50 Hz by ~8 dB and dip ~150 Hz by ~2 dB, like the published curves */
        mx_bq_lowshelf_m(&f->q[0], 80.0f, 1.2f, 13.5f * p1);
        mx_bq_lowshelf_m(&f->q[1], 40.0f, 0.6f, -17.5f * p2);
        mx_bq_peak_m(&f->q[2], 10000.0f, 0.5f, 18.0f * p3);              /* a broad bell */
        mx_bq_highshelf_m(&f->q[3], 10000.0f, 0.7f, -16.0f * p4);
        f->a[0] = 0.15f;                                                  /* the tube stage's bias */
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
        float g = 1.0f + 1999.0f * p1 * p1 * p1;                          /* DIST: 1 .. 2000 (+66 dB) */
        f->a[0] = g;
        f->a[1] = op_k(fm_minf(20000.0f, 330000.0f / g));                 /* the LM308's bandwidth at that gain */
        f->a[2] = op_k(60.0f);                                            /* the input coupling */
        f->a[3] = op_k(32000.0f * fm_exp2f(-6.0f * p2));                  /* FILTER: 32 kHz .. 500 Hz */
        f->a[4] = fm_db2lin(pot_db(s->now[FXI_P3], 24.0f)) * (s->now[FXI_P4] ? 0.35f : 0.6f);
        f->a[5] = s->now[FXI_P4] ? 0.5f : 1.0f;                           /* TURBO: LEDs clip later */
        break;
    }
    case FXI_SCREAM:
        f->a[0] = 1.0f + 117.0f * p1 * p1;                                /* DRIVE: 1 .. 118 */
        f->a[1] = op_k(720.0f);                                           /* only what is above 720 Hz is boosted */
        f->a[2] = op_k(723.0f);                                           /* the tone stage's low-pass ... */
        f->a[3] = 0.15f + 1.7f * p2;                                      /* ... and how much of the highs come back */
        f->a[4] = fm_db2lin(pot_db(s->now[FXI_P3], 24.0f)) * 0.5f;
        break;
    case FXI_MUFF:
        f->a[0] = 1.0f + 60.0f * p1;                                      /* each stage: up to +36 dB */
        f->a[1] = op_k(1000.0f);                                          /* between the stages */
        f->a[2] = op_k(1000.0f);                                          /* the tone stack's split */
        f->a[3] = p2;                                                     /* 0 bass .. 1 treble, scooped between */
        f->a[4] = fm_db2lin(pot_db(s->now[FXI_P3], 24.0f)) * 0.5f;
        f->a[5] = op_k(40.0f);
        break;
    }
    (void)p4;
}

static void flt_process(fxins_t *s, float *l, float *r, int n)
{
    fxi_flt_t *f = &s->m.flt;
    const int m = s->now[FXI_MODEL];
    const float w = s->mix;
    int ch, i, k;
    for (ch = 0; ch < 2; ch++) {
        float *x = ch ? r : l, *st = f->st[ch];
        if (!x)
            continue;
        for (i = 0; i < n; i++) {
            float y = x[i];
            switch (m) {
            case FXI_CHEQ:
                for (k = 0; k < 3; k++)
                    if (f->on[k])
                        y = bq_tick(&f->q[k], f->z[k][ch], y);
                break;
            case FXI_TUBEEQ:
                for (k = 0; k < 4; k++)
                    if (f->on[k])
                        y = bq_tick(&f->q[k], f->z[k][ch], y);
                y = fm_tanhf(y + f->a[0]) - 0.14888503f;    /* the 12AX7 / 12AU7 make-up: a touch of even */
                break;
            case FXI_TAPESAT:
                y = bq_tick(&f->q[0], f->z[0][ch], y * f->a[0]);
                y = fm_tanhf(y);
                y = bq_tick(&f->q[1], f->z[1][ch], y) * f->a[1];
                if (f->on[2])
                    y = bq_tick(&f->q[2], f->z[2][ch], y);
                st[0] += (y - st[0]) * f->a[2];
                y = st[0] * f->a[3];
                break;
            case FXI_CONSOLE: {
                float v = y * f->a[0], c = f->a[2], lo;
                lo = bq_tick(&f->q[0], f->z[0][ch], v);          /* the transformer leans on the lows */
                v = (1.0f - c) * fm_tanhf(v) + c * (fm_tanhf(lo + 0.25f * c) - fm_tanhf(0.25f * c));
                y = v * f->a[1];
                if (f->on[1])
                    y = bq_tick(&f->q[1], f->z[1][ch], y);
                y *= f->a[3];
                break;
            }
            case FXI_RAT: {
                float h;
                st[0] += (y - st[0]) * f->a[2];                  /* coupling: the lows out */
                h = (y - st[0]) * f->a[0];
                st[1] += (h - st[1]) * f->a[1];                  /* the op-amp's bandwidth */
                h = st[1] * f->a[5];
                h = diode_hard(h) / f->a[5];
                st[2] += (h - st[2]) * f->a[3];                  /* FILTER */
                y = st[2] * f->a[4];
                break;
            }
            case FXI_SCREAM: {
                float hp, d;
                st[0] += (y - st[0]) * f->a[1];
                hp = y - st[0];                                  /* the mids and highs get the gain */
                d = fm_tanhf(hp * f->a[0] * 0.5f) * 0.9f;        /* the diodes in the feedback: soft */
                y = y + d;
                st[1] += (y - st[1]) * f->a[2];                  /* tone: the low-pass, plus some highs back */
                y = st[1] + (y - st[1]) * f->a[3] * 0.5f;
                y *= f->a[4];
                break;
            }
            case FXI_MUFF: {
                float v, lo;
                st[3] += (y - st[3]) * f->a[5];
                v = (y - st[3]) * f->a[0];
                v = diode_hard(v);                               /* stage one */
                st[0] += (v - st[0]) * f->a[1];
                v = diode_hard(st[0] * f->a[0]);                 /* stage two */
                st[1] += (v - st[1]) * f->a[2];
                lo = st[1];
                y = (1.0f - f->a[3]) * lo + f->a[3] * (v - lo) * 1.4f;   /* the scoop: lows or highs, little of both */
                y *= f->a[4];
                break;
            }
            default:
                return;
            }
            put(x, i, y, w);
        }
        for (k = 0; k < 4; k++) {
            st[k] = fm_flush(st[k]);
            f->z[k][ch][0] = fm_flush(f->z[k][ch][0]);
            f->z[k][ch][1] = fm_flush(f->z[k][ch][1]);
        }
    }
}


/* ------------------------------------------------- the fattener family --- */
static float clk_spb = 22050.0f, clk_pos;              /* fxins_clock: 120 BPM, free running, until told */
void fxins_clock(float spb, float pos)
{
    clk_spb = spb > 100.0f ? spb : 100.0f;
    clk_pos = pos;
}
static inline float lp1(float *st, float x, float k) { *st += (x - *st) * k; return *st; }
/* a saturation curve by style: 0 tape (soft, symmetric), 1 tube (even), 2 warm (gentle), 3 amp (hard,
 * a little even), 4 clip */
static inline float sat_style(int st, float x)
{
    switch (st) {
    case 0: return fm_tanhf(x);
    case 1: return fm_tanhf(x + 0.3f) - 0.29131261f;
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

static void fx2_process(fxins_t *s, float *l, float *r, int n)
{
    fxi_fx2_t *f = &s->m.fx2;
    const int m = s->now[FXI_MODEL];
    const float w = s->mix;
    int i, ch;
    for (i = 0; i < n; i++) {
        float a = peak2(l, r, i), g = 1.0f;
        /* the shared detectors first (linked), then per side */
        if (m == FXI_CRUSH || m == FXI_PUNCH || m == FXI_DEVIL || (m == FXI_ONEKNOB && f->sel == 0)) {
            float ka = m == FXI_CRUSH ? f->a[4] : f->a[3], kr = m == FXI_CRUSH ? f->a[5] : f->a[4], lv;
            float x = m == FXI_DEVIL ? a * f->a[0] : m == FXI_ONEKNOB ? a * f->a[2] : a;
            f->e[0] = follow(f->e[0], x, ka, kr);
            lv = lin_db(f->e[0]);
            if (m == FXI_CRUSH)
                g = fm_db2lin(knee_gr(lv - f->a[2], 0.75f, 6.0f)) * f->a[7];
            else if (m == FXI_PUNCH)
                g = fm_db2lin(knee_gr(lv - f->a[0], 0.8f, 8.0f)) * f->a[1];
            else if (m == FXI_DEVIL)
                g = fm_db2lin(knee_gr(lv + 6.0f, 0.95f, 3.0f)) * f->a[0];
            else
                g = fm_db2lin(knee_gr(lv + 3.0f, 0.9f, 4.0f)) * f->a[2];   /* LOUDER: drive into a limiter */
        } else if (m == FXI_PUMP || (m == FXI_ONEKNOB && f->sel == 3)) {
            float per = m == FXI_PUMP ? f->a[1] : 1.0f, ph = (clk_pos + (float)i / clk_spb) / per;
            ph -= fm_floorf(ph);
            if (m == FXI_PUMP) {
                ph -= f->a[2] * 0.5f;
                ph -= fm_floorf(ph);
                g = pump_gain(f->sel & 3, ph, f->a[0]);
            } else
                g = pump_gain(1, ph, f->a[0] * 0.9f);
        }
        for (ch = 0; ch < 2; ch++) {
            float *x = ch ? r : l, *st, y;
            if (!x)
                continue;
            st = f->st[ch];
            y = x[i];
            switch (m) {
            case FXI_CRUSH: {
                float v = y * f->a[0];
                v = fm_tanhf(v + 0.2f) - 0.19737532f;             /* tube */
                v = v + f->a[1] * (fm_sinf(3.0f * v) * 0.6f - v);   /* mech: folds */
                y = lp1(&st[0], v * f->a[6] * g, f->a[3]);
                break;
            }
            case FXI_OTT: {
                float lo = lp1(&st[0], y, f->a[5]), lohi = lp1(&st[1], y, f->a[6]);
                float b[3], out = 0.0f;
                int k;
                b[0] = lo; b[1] = lohi - lo; b[2] = y - lohi;
                for (k = 0; k < 3; k++) {
                    float *e = &f->e[ch * 3 + k], lv, gd;
                    *e = follow(*e, fm_fabsf(b[k]), f->a[1], f->a[2]);
                    lv = lin_db(*e);
                    gd = 0.0f;
                    if (lv > -24.0f)                              /* down: 66:1 above -24 dB */
                        gd = -(lv + 24.0f) * 0.985f * f->a[4];
                    else if (lv < -40.0f && lv > -90.0f)          /* up: 1:4 below -40 dB, up to +24 dB */
                        gd = fm_minf(24.0f, (-40.0f - lv) * 0.75f) * f->a[3];
                    out += b[k] * fm_db2lin(gd * f->a[0] + 4.0f * f->a[0]);   /* (OTT's own lift) */
                }
                if (out > 1.0f || out < -1.0f) {                  /* upward gain on a sudden hit: a soft ceiling */
                    float o = fm_fabsf(out);
                    out = (out > 0.0f ? 1.0f : -1.0f) * (1.0f + fm_tanhf(o - 1.0f));
                }
                y = out;
                break;
            }
            case FXI_DEVIL:
                y = fm_tanhf(y * g * 1.5f);
                y = lp1(&st[0], y, f->a[1]) * f->a[2];
                break;
            case FXI_DECAP: {
                float v = y * f->a[0];
                switch (f->sel) {
                case 0: v = fm_tanhf(v); break;                                       /* A: tape */
                case 1: v = fm_tanhf(v + 0.1f) - 0.09966799f; v += 0.1f * (v - lp1(&st[1], v, 0.3f)); break;   /* E: bright */
                case 2: v = fm_tanhf(bq_tick(&f->q[1], f->z[1][ch], v) + 0.25f) - 0.24491866f; break;   /* N: transformer */
                case 3: v = fm_tanhf(v + 0.5f) - 0.46211716f; break;                  /* T: triode, even */
                default: v = diode_hard(1.4f * v + 0.2f) - diode_hard(0.2f); break;   /* P: pentode, harsh */
                }
                y = v * f->a[1];
                if (f->on_tone)
                    y = bq_tick(&f->q[0], f->z[0][ch], y);
                break;
            }
            case FXI_TRASH: {
                float lo = lp1(&st[0], y, f->a[2]), v;
                v = (lo - lp1(&st[1], lo, f->a[1])) * f->a[0];    /* band-passed, driven */
                switch (f->sel & 3) {
                case 0: v = diode_hard(v); break;
                case 1: v = fm_tanhf(v + 0.4f) - 0.37994896f; break;
                case 2: v = fm_tanhf(fm_fabsf(v)) * 2.0f - lp1(&st[2], fm_tanhf(fm_fabsf(v)) * 2.0f, 0.002f); break;
                default: v = fm_sinf(v * 1.5f); break;
                }
                y = v * f->a[3];
                break;
            }
            case FXI_PUMP:
                y *= g;
                break;
            case FXI_PUNCH: {
                float v = y * g;
                v = fm_tanhf(v * f->a[2] + 0.1f) - 0.09966799f;
                v /= f->a[2];
                if (f->on_tone)
                    v = bq_tick(&f->q[0], f->z[0][ch], v);
                y = v * f->a[5];
                break;
            }
            case FXI_SATURN: {
                float lo = lp1(&st[0], y, f->a[5]), lohi = lp1(&st[1], y, f->a[6]);
                float d = f->a[0], st_ = (float)f->sel;
                int sty = (int)st_;
                y = sat_style(sty, lo * d * f->a[2]) / f->a[2] + sat_style(sty, (lohi - lo) * d)
                    + sat_style(sty, (y - lohi) * d * f->a[1]) / f->a[1];
                y *= f->a[3];
                break;
            }
            case FXI_ONEKNOB:
                switch (f->sel) {
                case 0: y = fm_tanhf(y * g); break;                                   /* LOUDER */
                case 1: case 2:                                                        /* BRIGHTER, PHATTER */
                    y = bq_tick(&f->q[0], f->z[0][ch], y);
                    if (f->sel == 2)
                        y = fm_tanhf(y * (1.0f + f->a[0])) / (1.0f + 0.5f * f->a[0]);
                    break;
                case 3: y *= g; break;                                                 /* PUMPER */
                case 4: y = lp1(&st[0], y, f->a[1]); break;                            /* FILTER */
                default: y = fm_tanhf(y * f->a[2]) / fm_powf(f->a[2], 0.6f); break;   /* DRIVE */
                }
                break;
            default:
                return;
            }
            put(x, i, y, w);
        }
    }
    for (ch = 0; ch < 2; ch++) {
        int k;
        for (k = 0; k < 8; k++)
            f->st[ch][k] = fm_flush(f->st[ch][k]);
        f->z[0][ch][0] = fm_flush(f->z[0][ch][0]); f->z[0][ch][1] = fm_flush(f->z[0][ch][1]);
        f->z[1][ch][0] = fm_flush(f->z[1][ch][0]); f->z[1][ch][1] = fm_flush(f->z[1][ch][1]);
    }
    for (i = 0; i < 6; i++)
        f->e[i] = fm_flush(f->e[i]);
}


/* ------------------------------------------------- modulation, lo-fi --- */
static inline float tri(float ph) { float t = ph - fm_floorf(ph); return t < 0.5f ? 4.0f * t - 1.0f : 3.0f - 4.0f * t; }
/* read the echo ring of side c at d samples back (linear interpolation) */
static inline float ring_rd(const int16_t *m, uint32_t w, float d)
{
    float rp = (float)w - d, fr;
    int32_t i0, i1;
    while (rp < 0.0f)
        rp += (float)FXI_MOD_LEN;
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

static void mod_process(fxins_t *s, float *l, float *r, int n)
{
    fxi_mod_t *f = &s->m.mod;
    const int m = s->now[FXI_MODEL];
    const float w = s->mix;
    int i, ch;
    if ((m == FXI_CHORUS || m == FXI_FLANGE) && (!s->mem || s->mem_model != m || s->mem_len < fxins_mem_bytes(m)))
        return;                                          /* no echo memory (yet): through */
    for (i = 0; i < n; i++) {
        float lfo = 0.0f, gl = 1.0f, gr = 1.0f;
        if (m == FXI_CHORUS || m == FXI_FLANGE || m == FXI_PHASER) {
            f->ph += f->a[0];
            if (f->ph >= 1.0f)
                f->ph -= 1.0f;
            lfo = tri(f->ph);
            if (m == FXI_FLANGE && f->a[5] != f->a[1]) {
                f->a[5] += (f->a[1] - f->a[5]) * GLIDE_10MS;
                if (fm_fabsf(f->a[1] - f->a[5]) < 1e-3f)
                    f->a[5] = f->a[1];
            }
        } else if (m == FXI_TREMOLO) {
            int sync = s->now[FXI_P4] & 3, shape = s->now[FXI_P3] & 3;
            float ph, v;
            if (sync) {
                static const float DIV[4] = {1.0f, 1.0f, 2.0f, 4.0f};
                ph = (clk_pos + (float)i / clk_spb) * DIV[sync];
                ph -= fm_floorf(ph);
            } else {
                f->ph += f->a[0];
                if (f->ph >= 1.0f)
                    f->ph -= 1.0f;
                ph = f->ph;
            }
            v = shape == 0 || shape == 3 ? fm_sin_turns(ph) : shape == 1 ? tri(ph) : (ph < 0.5f ? 1.0f : -1.0f);
            if (shape == 3) {                            /* PAN: one side up as the other goes down */
                gl = 1.0f - f->a[1] * 0.5f * (1.0f + v);
                gr = 1.0f - f->a[1] * 0.5f * (1.0f - v);
            } else
                gl = gr = 1.0f - f->a[1] * 0.5f * (1.0f + v);
        } else if (m == FXI_AUTOFILT) {
            f->env = follow(f->env, peak2(l, r, i), f->a[3], f->a[4]);
        }
        for (ch = 0; ch < 2; ch++) {
            float *x = ch ? r : l, *st, y;
            if (!x)
                continue;
            st = f->st[ch];
            y = x[i];
            switch (m) {
            case FXI_CHORUS: {
                int16_t *mm = s->mem + ch * FXI_MOD_LEN;
                float mo = ch ? -lfo * f->a[3] + lfo * (1.0f - f->a[3]) : lfo, d, wet, in;
                f->rnd = f->rnd * 1664525u + 1013904223u;
                in = lp1(&st[0], y, f->a[5]) + f->a[4] * ((float)(int32_t)f->rnd * (1.0f / 2147483648.0f));
                mm[f->w] = to_q14(in);
                d = f->a[1] + f->a[2] * mo;
                wet = lp1(&st[1], ring_rd(mm, f->w, d), f->a[5]);
                y = 0.7071f * (y + wet);
                break;
            }
            case FXI_FLANGE: {
                int16_t *mm = s->mem + ch * FXI_MOD_LEN;
                float mo = ch ? -lfo : lfo, d = f->a[5] * (1.0f + f->a[2] * 0.95f * mo), wet;
                if (d < 1.0f)
                    d = 1.0f;
                wet = ring_rd(mm, f->w, d);
                mm[f->w] = to_q14(fm_tanhf(y + wet * f->a[3]));   /* feedback, kept in bounds */
                y = 0.5f * (y + wet);
                break;
            }
            case FXI_PHASER: {
                /* all-passes swept 200 Hz .. 4 kHz, the right side's LFO opposite */
                float mo = ch ? -lfo : lfo, fc = 200.0f * fm_exp2f(2.16f * (1.0f + f->a[1] * mo)), t, c, v;
                int k, ns = (int)f->a[3];
                t = fm_tanf(3.1415927f * fc / FS);
                c = (t - 1.0f) / (t + 1.0f);
                v = y + f->fb[ch] * f->a[2];
                for (k = 0; k < ns; k++) {
                    float o = c * v + f->ap[ch][k];
                    f->ap[ch][k] = v - c * o;
                    v = o;
                }
                f->fb[ch] = v;
                y = 0.5f * (y + v);
                break;
            }
            case FXI_AUTOFILT: {
                float fc = f->a[0] * fm_exp2f(f->a[2] * fm_minf(1.0f, f->env * 2.0f)), g, hp, bp, lp;
                fc = fm_clampf(fc, 20.0f, 16000.0f);
                g = fm_tanf(3.1415927f * fc / FS);
                /* the TPT state-variable filter (Zavalishin): st[0], st[1] the integrators */
                hp = (y - (f->a[1] + g) * st[0] - st[1]) / (1.0f + f->a[1] * g + g * g);
                bp = g * hp + st[0];
                st[0] = g * hp + bp;
                lp = g * bp + st[1];
                st[1] = g * bp + lp;
                y = s->now[FXI_P4] == 0 ? lp : s->now[FXI_P4] == 1 ? bp : hp;
                break;
            }
            case FXI_SP12: {
                if (ch == 0) {
                    f->a[6] += f->a[0];                  /* its clock: a new sample when it wraps */
                    f->a[7] = f->a[6] >= 1.0f ? 1.0f : 0.0f;
                    if (f->a[6] >= 1.0f)
                        f->a[6] -= 1.0f;
                }
                if (f->a[7] > 0.0f) {
                    float v = fm_clampf(y * f->a[2], -1.0f, 1.0f);
                    f->hold[ch] = fm_floorf(v * 2047.0f + 0.5f) * (1.0f / 2047.0f);   /* 12 bits */
                }
                y = f->hold[ch];
                if (f->a[5] > 0.0f) {                    /* the output's 4-pole low-pass */
                    int k;
                    for (k = 0; k < 4; k++)
                        y = lp1(&st[k], y, f->a[1]);
                }
                y *= f->a[3] / f->a[2];
                break;
            }
            case FXI_BITS:
                if (ch == 0) {
                    f->a[6] += f->a[1];
                    f->a[7] = f->a[6] >= 1.0f ? 1.0f : 0.0f;
                    if (f->a[6] >= 1.0f)
                        f->a[6] -= fm_floorf(f->a[6]);
                }
                if (f->a[7] > 0.0f)
                    f->hold[ch] = fm_floorf(fm_clampf(y, -1.0f, 1.0f) * f->a[0] + 0.5f) / f->a[0];
                y = f->hold[ch] * f->a[3];
                break;
            case FXI_TREMOLO:
                y *= ch ? gr : gl;
                break;
            default:
                return;
            }
            put(x, i, y, w);
        }
        if (m == FXI_CHORUS || m == FXI_FLANGE)
            f->w = (uint16_t)((f->w + 1u) & (FXI_MOD_LEN - 1u));
    }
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
static void clear(void *p, uint32_t bytes)
{
    uint8_t *b = (uint8_t *)p;
    uint32_t i;
    for (i = 0; i < bytes; i++)
        b[i] = 0;
}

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
    clear(s, sizeof *s);
    for (i = 0; i < FXI_NPOTS; i++)
        s->pot[i] = s->now[i] = fxins_param(FXI_OFF, i)->def;
    update(s);
}

#define WARM 14                                        /* x DCK_SEG samples: 10 ms */
static void take_over(fxins_t *s, const fxins_t *was, const float *x)                      /* the knobs, as set, play from here (or go a stride there) */
{
    int i;
    if (s->pot[FXI_MODEL] != s->now[FXI_MODEL]) {
        clear(&s->m, sizeof s->m);                     /* a new model starts from silence, and is blended in */
        for (i = 0; i < FXI_NPOTS; i++)
            s->now[i] = s->pot[i];
        s->now[FXI_MIX] = s->seen ? 0 : s->pot[FXI_MIX];
        s->warm = s->seen ? WARM : 0;
    } else if (s->now[FXI_MIX] == 0 && s->pot[FXI_MIX] && !s->warm) {
        clear(&s->m, sizeof s->m);                     /* (it has not run: what it remembers is long over) */
        s->warm = WARM;
    }
    s->dirty = 0;
    for (i = 0; i < FXI_NPOTS; i++) {
        s->now[i] = s->seen && !fxins_param(s->now[FXI_MODEL], i)->names ? (uint8_t)dck_stride(s->now[i], s->pot[i])
                                                                          : s->pot[i];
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
        for (i = 0; i < (flt ? 4 : 2); i++)
            if (flt)
                retune(&was->m.flt.q[i], &s->m.flt.q[i], s->m.flt.z[i], x, !was->m.flt.on[i]
                       && (s->now[FXI_MODEL] == FXI_CHEQ || s->now[FXI_MODEL] == FXI_TUBEEQ));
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
    clear(&s->m, sizeof s->m);
    if (s->pot[FXI_MODEL] >= FXI_CHORUS)
        s->m.mod.ph = ph;
    clear(s->dck, sizeof s->dck);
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
        clear(mem, bytes);
    if (s->now[FXI_MODEL] == FXI_CHORUS || s->now[FXI_MODEL] == FXI_FLANGE)
        s->m.mod.w = 0;                                /* (another model: its take_over starts at 0) */
}

static void run(fxins_t *s, float *l, float *r, int n)
{
    if (s->now[FXI_MIX] == 0 && !s->warm)
        return;
    if (s->now[FXI_MODEL] == FXI_CLIP)
        clip_process(s, l, r, n);
    else if (s->now[FXI_MODEL] == FXI_FATTEN)
        fat_process(s, l, r, n);
    else if (s->now[FXI_MODEL] >= FXI_CHORUS)
        mod_process(s, l, r, n);
    else if (s->now[FXI_MODEL] >= FXI_CRUSH)
        fx2_process(s, l, r, n);
    else if (s->now[FXI_MODEL] >= FXI_CHEQ)
        flt_process(s, l, r, n);
    else if (s->now[FXI_MODEL] >= FXI_CHCOMP)
        dyn_process(s, l, r, n);
}

/* A knob that moves: what plays runs on for DCK_SEG samples while a second run, with the new setting, finds its feet
 * unheard (its filters and envelopes settle); then that one takes over, the step between them eased away (declick.h) */
static void change(fxins_t *s, float *l, float *r, int k)
{
    float nl[DCK_SEG], nr[DCK_SEG];
    const float x[2] = {l[0], r ? r[0] : 0.0f};
    fxins_t old = *s;
    int i;
    for (i = 0; i < k; i++) {
        nl[i] = l[i];
        nr[i] = r ? r[i] : 0.0f;
    }
    run(&old, l, r, k);
    take_over(s, &old, x);
    run(s, nl, r ? nr : 0, k);
    dck_run(&s->dck[0], l, k);
    dck_hit(&s->dck[0], l[k - 1] - s->dck[0].o, nl[k - 1]);
    if (r) {
        dck_run(&s->dck[1], r, k);
        dck_hit(&s->dck[1], r[k - 1] - s->dck[1].o, nr[k - 1]);
    }
}

void fxins_process(fxins_t *s, float *l, float *r, int n)
{
    while (n > 0) {
        int k = n;
        if (s->dirty) {
            k = n < DCK_SEG ? n : DCK_SEG;
            change(s, l, r, k);
        } else {
            run(s, l, r, k);
            dck_run(&s->dck[0], l, k);
            if (r)
                dck_run(&s->dck[1], r, k);
        }
        s->seen = 1;
        l += k;
        if (r)
            r += k;
        n -= k;
    }
}
