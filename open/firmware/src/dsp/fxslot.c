/* SPDX-License-Identifier: GPL-3.0-only */
/* ReBorn-1 send-effect slots: see fxslot.h. No libc: byte loops, fastmath. */
#include "fxslot.h"
#include "fastmath.h"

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
static inline float lowcut(fxslot_t *s, float x)
{
    int k;
    for (k = 0; k < 2; k++) {
        const fxs_bq_t *q = &LOWCUT[k];
        fxs_bqs_t *z = &s->lcs[k];
        const float y = q->b0 * x + z->z1;
        z->z1 = q->b1 * x - q->a1 * y + z->z2;
        z->z2 = q->b2 * x - q->a2 * y;
        x = y;
    }
    return x;
}
static void lowcut_flush(fxslot_t *s)
{
    int k;
    for (k = 0; k < 2; k++) {
        s->lcs[k].z1 = fm_flush(s->lcs[k].z1);
        s->lcs[k].z2 = fm_flush(s->lcs[k].z2);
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

/* a line: base offset, length; read d samples behind the write head w (w counts up) */
static inline float rd(const int16_t *m, uint32_t base, uint32_t len, uint32_t w, uint32_t d)
{
    uint32_t i = w % len;                              /* (w is kept below len * 2^k: see plate_tick) */
    i = i >= d ? i - d : i + len - d;
    return (float)m[base + i] * IQ16;
}
static inline void wr(int16_t *m, uint32_t base, uint32_t len, uint32_t w, float x) { m[base + w % len] = to16(x); }

static inline float rdf(const int16_t *m, uint32_t base, uint32_t len, uint32_t w, float d)
{
    uint32_t di = (uint32_t)d;
    float fr = d - (float)di, a = rd(m, base, len, w, di), b = rd(m, base, len, w, di + 1u);
    return a + (b - a) * fr;
}

static void plate_tick(fxslot_t *s, float x, float *ol, float *orr)
{
    fxs_plate_t *p = &s->m.plate;
    int16_t *m = s->mem;
    const uint32_t w = p->w;
    float t, y, l, r, mod;
    int k;
    /* predelay, bandwidth */
    wr(m, p->pre, p->len_pre, w, x);
    x = rd(m, p->pre, p->len_pre, w, (uint32_t)p->pre_d);
    p->bwz += p->bw * (x - p->bwz);
    x = p->bwz;
    /* input diffusion */
    for (k = 0; k < 4; k++) {
        float z = rd(m, p->ap_in[k], p->len_in[k], w, p->len_in[k] - 1u), g = PL_GIN[k];
        float v = x - g * z;
        wr(m, p->ap_in[k], p->len_in[k], w, v);
        x = z + g * v;
    }
    /* the tank: two halves, each feeding the other */
    p->lfo += p->lfo_inc;
    if (p->lfo > 1.0f)
        p->lfo -= 2.0f;
    mod = fm_sin_pi(p->lfo * FM_PI) * p->mod_d;
    for (k = 0; k < 2; k++) {
        float in = x + p->fb[k ^ 1], d = (float)sc(PL_AP1[k]) + (k ? -mod : mod) + (float)PL_EXC * 0.5f;
        float z = rdf(m, p->ap1[k], p->len_ap1[k], w, d), v = in + 0.7f * z;   /* decay diffusion 1: -0.7 */
        wr(m, p->ap1[k], p->len_ap1[k], w, v);
        t = z - 0.7f * v;
        wr(m, p->dl1[k], p->len_dl1[k], w, t);
        t = rd(m, p->dl1[k], p->len_dl1[k], w, p->len_dl1[k] - 1u);
        p->lp[k] += (1.0f - p->damp) * (t - p->lp[k]);
        t = p->lp[k] * p->decay;
        z = rd(m, p->ap2[k], p->len_ap2[k], w, p->len_ap2[k] - 1u);
        v = t - 0.5f * z;                                  /* decay diffusion 2: 0.5 */
        wr(m, p->ap2[k], p->len_ap2[k], w, v);
        t = z + 0.5f * v;
        wr(m, p->dl2[k], p->len_dl2[k], w, t);
        p->fb[k] = rd(m, p->dl2[k], p->len_dl2[k], w, p->len_dl2[k] - 1u) * p->decay;
    }
    /* Dattorro's output taps (left from both halves, right likewise) */
#define T(n) sc(n)
    l = rd(m, p->dl1[1], p->len_dl1[1], w, T(266)) + rd(m, p->dl1[1], p->len_dl1[1], w, T(2974)) -
        rd(m, p->ap2[1], p->len_ap2[1], w, T(1913)) + rd(m, p->dl2[1], p->len_dl2[1], w, T(1996)) -
        rd(m, p->dl1[0], p->len_dl1[0], w, T(1990)) - rd(m, p->ap2[0], p->len_ap2[0], w, T(187)) -
        rd(m, p->dl2[0], p->len_dl2[0], w, T(1066));
    r = rd(m, p->dl1[0], p->len_dl1[0], w, T(353)) + rd(m, p->dl1[0], p->len_dl1[0], w, T(3627)) -
        rd(m, p->ap2[0], p->len_ap2[0], w, T(1228)) + rd(m, p->dl2[0], p->len_dl2[0], w, T(2673)) -
        rd(m, p->dl1[1], p->len_dl1[1], w, T(2111)) - rd(m, p->ap2[1], p->len_ap2[1], w, T(335)) -
        rd(m, p->dl2[1], p->len_dl2[1], w, T(121));
#undef T
    y = 0.6f;
    *ol = l * y;
    *orr = r * y;
    p->w = w + 1u >= 0x40000000u ? 0u : w + 1u;        /* (wraps every 13.5 hours: one jump in the lines) */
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
    fxs_plate_t *p = &s->m.plate;
    float g = s->lcur;                                 /* LEVEL, gliding over the stretch */
    const float dg = (s->level - g) / (float)n;
    int i;
    for (i = 0; i < n; i++) {
        float x = in[i];
        g += dg;
        if (p->phase) {                                /* every other sample: the half-rate tick */
            float l, r;
            plate_tick(s, lowcut(s, 0.5f * (x + p->half_in)), &l, &r);
            p->out_l0 = p->out_l1; p->out_r0 = p->out_r1;
            p->out_l1 = l; p->out_r1 = r;
            out_l[i] += p->out_l0 * g;
            out_r[i] += p->out_r0 * g;
        } else {
            p->half_in = x;
            out_l[i] += 0.5f * (p->out_l0 + p->out_l1) * g;   /* linear interpolation between ticks */
            out_r[i] += 0.5f * (p->out_r0 + p->out_r1) * g;
        }
        p->phase ^= 1u;
    }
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
    int i, k;
    if (b->inc == 0.0f)
        b->inc = b->inc_tgt;
    for (i = 0; i < n; i++) {
        float lfo, inc, x[2];
        g += dg;
        b->inc += (b->inc_tgt - b->inc) * 0.0005f;     /* the TIME knob glides: pitch bends, as on the DMM */
        b->lfo += b->lfo_inc;
        if (b->lfo > 1.0f)
            b->lfo -= 2.0f;
        lfo = fm_sin_pi(b->lfo * FM_PI);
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
            v = fm_clampf(v, -1.5f, 1.5f);             /* (past this the cubic would fold over) */
            b->hold[k] = v - v * v * v * (1.0f / 6.75f);   /* compander + chip: soft limit, 1.0 at +-1.5 */
        }
        b->ph += inc;
        while (b->ph >= 1.0f) {                        /* a bucket clocks: in at the front, out at the back */
            uint32_t p = b->pos;
            b->ph -= 1.0f;
            for (k = 0; k < 2; k++) {
                int16_t *line = m + (uint32_t)k * len;
                b->prev[k] = b->last[k];
                b->last[k] = (float)line[p] * IQ16;
                line[p] = to16(b->hold[k]);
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

static void echo_process(fxslot_t *s, const float *in, float *out_l, float *out_r, int n)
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
            e->ph -= 1.0f;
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
    e->gaps[0].z1 = fm_flush(e->gaps[0].z1); e->gaps[0].z2 = fm_flush(e->gaps[0].z2);
    e->hp_z = fm_flush(e->hp_z);
    e->tz[0] = fm_flush(e->tz[0]); e->tz[1] = fm_flush(e->tz[1]);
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

static void spring_tick(fxslot_t *s, float x, float *ol, float *orr)
{
    fxs_spring_t *p = &s->m.spring;
    int16_t *m = s->mem;
    const float a = p->a;
    float y[2];
    int k, j;
    if ((++p->tick & 3u) == 0)                         /* the spring stretches a sample at a time */
        for (k = 0; k < 2; k++)
            p->len[k] += p->len[k] < p->to[k] ? 1u : p->len[k] > p->to[k] ? ~0u : 0u;
    for (k = 0; k < 2; k++) {
        uint32_t base = (uint32_t)k * SPR_MAX[1], len = p->len[k];
        uint32_t i = p->w[k];
        float v = (float)m[base + (i >= len ? i - len : i + SPR_MAX[k] - len)] * IQ16;   /* the far end, len samples ago */
        for (j = 0; j < SPR_AP; j++) {                 /* dispersion: the lows come back later */
            float u = v - a * p->ap[k][j];
            v = a * u + p->ap[k][j];
            p->ap[k][j] = u;
        }
        p->ld[k] += (v - p->ld[k]) * 0.86f;            /* the spring's own damping of the top (~7 kHz) */
        p->dc[k] += (p->ld[k] - p->dc[k]) * 0.0057f;   /* and no DC round the loop (~20 Hz) */
        v = p->ld[k] - p->dc[k];
        m[base + i] = to16(fm_tanhf(x + p->fb * v));   /* back in at the near end (the drive coil) */
        p->lp[k] += (v - p->lp[k]) * p->lp_k;          /* the pickup's top end (TONE) */
        p->hp[k] += (p->lp[k] - p->hp[k]) * 0.025f;    /* and its missing bass (~90 Hz) */
        y[k] = p->lp[k] - p->hp[k];
        p->w[k] = i + 1u >= SPR_MAX[k] ? 0u : i + 1u;
    }
    *ol = y[0];
    *orr = y[1];
}

static void spring_process(fxslot_t *s, const float *in, float *out_l, float *out_r, int n)
{
    fxs_spring_t *p = &s->m.spring;
    float g = s->lcur;                                 /* LEVEL, gliding over the stretch */
    const float dg = (s->level - g) / (float)n;
    int i, k;
    for (i = 0; i < n; i++) {
        float x = in[i];
        g += dg;
        if (p->phase) {
            float l, r;
            spring_tick(s, lowcut(s, 0.5f * (x + p->half_in)), &l, &r);
            p->out_l0 = p->out_l1; p->out_r0 = p->out_r1;
            p->out_l1 = l; p->out_r1 = r;
            out_l[i] += p->out_l0 * g;
            out_r[i] += p->out_r0 * g;
        } else {
            p->half_in = x;
            out_l[i] += 0.5f * (p->out_l0 + p->out_l1) * g;
            out_r[i] += 0.5f * (p->out_r0 + p->out_r1) * g;
        }
        p->phase ^= 1u;
    }
    for (k = 0; k < 2; k++) {
        int j;
        p->lp[k] = fm_flush(p->lp[k]); p->hp[k] = fm_flush(p->hp[k]);
        p->ld[k] = fm_flush(p->ld[k]); p->dc[k] = fm_flush(p->dc[k]);
        for (j = 0; j < SPR_AP; j++)
            p->ap[k][j] = fm_flush(p->ap[k][j]);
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
    for (k = 0; k < FDN_N; k++) {
        f->to[k] = (uint16_t)((float)f->max[k] * size);    /* (SIZE glides there: fdn_tick) */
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

/* a line: a ring of its longest length, read len behind the write (at len == max, where it is about to write) */
static inline float fdn_read(const int16_t *m, const fxs_fdn_t *f, int k)
{
    uint32_t i = f->w[k], len = f->len[k];
    return (float)m[f->base[k] + (i >= len ? i - len : i + f->max[k] - len)] * IQ16;
}
static inline void fdn_write(int16_t *m, fxs_fdn_t *f, int k, float in)
{
    uint32_t i = f->w[k];
    m[f->base[k] + i] = to16(in);
    f->w[k] = i + 1u >= f->max[k] ? 0u : i + 1u;
}

static void fdn_tick(fxslot_t *s, float x, float *ol, float *orr, int sizing)
{
    fxs_fdn_t *f = &s->m.fdn;
    int16_t *m = s->mem;
    float y[FDN_N], a, b;
    int k, h;
    f->tick++;
    if (sizing)                                        /* SIZE moves the lines' ends a sample at a time, two lines a tick: */
        for (k = (int)(f->tick & 3u); k < FDN_N; k += 4)   /* a bend */
            f->len[k] += f->len[k] < f->to[k] ? 1u : f->len[k] > f->to[k] ? ~0u : 0u;
    /* predelay: a ring read pre_n behind the write (PREDLY glides, a quarter of a sample at a time) */
    {
        uint32_t i = f->w[FDN_PRE], len = f->len[FDN_PRE], d, r;
        float fr;
        if (f->pre_c != f->pre_n) {
            float dd = f->pre_n - f->pre_c;
            f->pre_c = fm_fabsf(dd) <= 0.25f ? f->pre_n : f->pre_c + (dd > 0.0f ? 0.25f : -0.25f);
        }
        d = (uint32_t)f->pre_c;
        fr = f->pre_c - (float)d;
        r = i >= d ? i - d : i + len - d;
        m[f->base[FDN_PRE] + i] = to16(x);
        x = (float)m[f->base[FDN_PRE] + r] * IQ16;
        if (fr != 0.0f)
            x += ((float)m[f->base[FDN_PRE] + (r ? r - 1u : len - 1u)] * IQ16 - x) * fr;
        f->w[FDN_PRE] = i + 1u >= len ? 0u : i + 1u;
    }
    for (k = FDN_N; k < FDN_N + 4; k++) {              /* input diffusers: allpass, g 0.7 / 0.6 */
        float gk = k < FDN_N + 2 ? 0.7f : 0.6f;
        uint32_t i = f->w[k];
        float d = (float)m[f->base[k] + i] * IQ16, v = x + gk * d;
        m[f->base[k] + i] = to16(v);
        x = d - gk * v;
        f->w[k] = i + 1u >= f->len[k] ? 0u : i + 1u;
    }
    for (k = 0; k < FDN_N; k++) {                      /* what comes out of each line, damped */
        float v = fdn_read(m, f, k) * f->g[k];
        f->lp[k] += (v - f->lp[k]) * f->damp;
        y[k] = f->lp[k];
    }
    *ol = y[0] - y[2] + y[4] - y[6] + 0.5f * (y[1] - y[5]);
    *orr = y[1] - y[3] + y[5] - y[7] + 0.5f * (y[2] - y[6]);
    for (h = 1; h < FDN_N; h <<= 1)                    /* Hadamard: fast butterflies, scaled below */
        for (k = 0; k < FDN_N; k++)
            if (!(k & h)) {
                a = y[k]; b = y[k + h];
                y[k] = a + b; y[k + h] = a - b;
            }
    for (k = 0; k < FDN_N; k++)
        fdn_write(m, f, k, y[k] * 0.35355339f + (k & 1 ? -x : x) * 0.5f);
}

static void fdn_process(fxslot_t *s, const float *in, float *out_l, float *out_r, int n)
{
    fxs_fdn_t *f = &s->m.fdn;
    float g = s->lcur;                                 /* LEVEL, gliding over the stretch */
    const float dg = (s->level - g) / (float)n;
    const int gated = s->model == FXS_GATED;
    int i, k, sizing = 0;
    for (k = 0; k < FDN_N; k++)
        sizing |= f->len[k] != f->to[k];
    for (i = 0; i < n; i++) {
        float x = in[i], gg = g += dg;
        if (gated) {                                   /* the gate, keyed by the send itself, lows and all */
            float ax = fm_fabsf(in[i]);
            f->env = ax > f->env ? ax : f->env * 0.9995f;
            if (f->env > 0.05f)
                f->hold_c = f->hold_n;                 /* a hit (re)opens it and starts the hold */
            if (f->hold_c > 0.0f) {
                f->hold_c -= 1.0f;
                f->gate += (1.0f - f->gate) * 0.05f;   /* opens in ~0.5 ms */
            } else {
                f->gate -= f->gate * f->rel_k;         /* then shuts */
            }
            gg *= f->gate;
        }
        if (f->phase) {
            float l, r;
            fdn_tick(s, lowcut(s, 0.5f * (x + f->half_in)), &l, &r, sizing);
            f->out_l0 = f->out_l1; f->out_r0 = f->out_r1;
            f->out_l1 = l; f->out_r1 = r;
            out_l[i] += f->out_l0 * gg;
            out_r[i] += f->out_r0 * gg;
        } else {
            f->half_in = x;
            out_l[i] += 0.5f * (f->out_l0 + f->out_l1) * gg;
            out_r[i] += 0.5f * (f->out_r0 + f->out_r1) * gg;
        }
        f->phase ^= 1u;
    }
    for (k = 0; k < FDN_N; k++)
        f->lp[k] = fm_flush(f->lp[k]);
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

static void clear(void *p, uint32_t bytes)
{
    uint8_t *b = (uint8_t *)p;
    uint32_t i;
    for (i = 0; i < bytes; i++)
        b[i] = 0;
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
    clear(&s->m, sizeof s->m);
    clear(s->lcs, sizeof s->lcs);
    s->mem = mem;
    s->mem_len = bytes / 2u;
    s->model = (uint8_t)model;
    if (mem && bytes < fxslot_mem_bytes(model))
        s->model = FXS_OFF;                            /* (the caller couldn't find the room) */
    if (s->model != FXS_OFF && mem)
        clear(mem, bytes);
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
    clear(s, sizeof *s);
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

void fxslot_process(fxslot_t *s, const float *in, float *out_l, float *out_r, int n)
{
    while (n > 0) {
        int k = n;
        if (!s->mem || s->model == FXS_OFF || s->model != s->pot[FXS_MODEL]) {
            ease_out(s);
        } else {
            const float *x = in;
            float ln, rn, tmp[SEG];
            if (s->fin < 1.0f) {
                int i, any = 0;
                k = n < SEG ? n : SEG;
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
                take_over(s);
            }
            ln = out_l[k - 1];
            rn = out_r[k - 1];
            run(s, x, out_l, out_r, k);
            s->lcur = s->level;
            s->seen = 1;
            s->last[0] = out_l[k - 1] - ln;
            s->last[1] = out_r[k - 1] - rn;
        }
        dck_run(&s->dck[0], out_l, k);
        dck_run(&s->dck[1], out_r, k);
        in += k;
        out_l += k;
        out_r += k;
        n -= k;
    }
}
