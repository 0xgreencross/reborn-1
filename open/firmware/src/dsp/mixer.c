/* SPDX-License-Identifier: GPL-3.0-only */
/* ReBorn-1 mixer building blocks: see mixer.h. Biquads from the RBJ audio EQ cookbook (public
 * domain formulas); the strip follows the published spec of SSL's compact desktop mixer; the bus
 * compressor follows the published description of the SSL G-series topology (VCA, feedback
 * detector, peak sensing, two-stage AUTO release). Tuning against measurements comes later. */
#include "mixer.h"
#include "db10.h"
#include "fastmath.h"

#define FS 44100.0f
#define DB_PER_LOG2 6.0205999f          /* 20 log10(2) */
#define DB_FLOOR (-120.0f)

static inline float lin2db(float x)
{
    return x > 1e-6f ? fm_log2f(x) * DB_PER_LOG2 : DB_FLOOR;
}

/* ---------------------------------------------------------------- biquads */

static void bq_norm(mx_bq_t *q, float b0, float b1, float b2, float a0, float a1, float a2)
{
    float k = 1.0f / a0;
    q->b0 = b0 * k;
    q->b1 = b1 * k;
    q->b2 = b2 * k;
    q->a1 = a1 * k;
    q->a2 = a2 * k;
}

void mx_bq_peak(mx_bq_t *q, float hz, float qf, float db)
{
    float w = FM_TWO_PI * hz / FS, c = fm_cosf(w), al = fm_sinf(w) / (2.0f * qf);
    float A = fm_exp2f(db * (0.166096405f * 0.5f));            /* 10^(db/40) */
    bq_norm(q, 1.0f + al * A, -2.0f * c, 1.0f - al * A, 1.0f + al / A, -2.0f * c, 1.0f - al / A);
}

/* shelves (RBJ, with a Q; Q = 0.7071 is the slope S = 1 shelf) */
void mx_bq_lowshelf_q(mx_bq_t *q, float hz, float qf, float db)
{
    float w = FM_TWO_PI * hz / FS, c = fm_cosf(w), s = fm_sinf(w);
    float A = fm_exp2f(db * (0.166096405f * 0.5f)), al = s / (2.0f * qf), t = 2.0f * fm_sqrtf(A) * al;
    bq_norm(q, A * ((A + 1.0f) - (A - 1.0f) * c + t), 2.0f * A * ((A - 1.0f) - (A + 1.0f) * c),
            A * ((A + 1.0f) - (A - 1.0f) * c - t), (A + 1.0f) + (A - 1.0f) * c + t,
            -2.0f * ((A - 1.0f) + (A + 1.0f) * c), (A + 1.0f) + (A - 1.0f) * c - t);
}

void mx_bq_highshelf_q(mx_bq_t *q, float hz, float qf, float db)
{
    float w = FM_TWO_PI * hz / FS, c = fm_cosf(w), s = fm_sinf(w);
    float A = fm_exp2f(db * (0.166096405f * 0.5f)), al = s / (2.0f * qf), t = 2.0f * fm_sqrtf(A) * al;
    bq_norm(q, A * ((A + 1.0f) + (A - 1.0f) * c + t), -2.0f * A * ((A - 1.0f) + (A + 1.0f) * c),
            A * ((A + 1.0f) + (A - 1.0f) * c - t), (A + 1.0f) - (A - 1.0f) * c + t,
            2.0f * ((A - 1.0f) - (A + 1.0f) * c), (A + 1.0f) - (A - 1.0f) * c - t);
}

void mx_bq_lowshelf(mx_bq_t *q, float hz, float db) { mx_bq_lowshelf_q(q, hz, 0.70710678f, db); }
void mx_bq_highshelf(mx_bq_t *q, float hz, float db) { mx_bq_highshelf_q(q, hz, 0.70710678f, db); }

void mx_bq_highpass(mx_bq_t *q, float hz, float qf)
{
    float w = FM_TWO_PI * hz / FS, c = fm_cosf(w), al = fm_sinf(w) / (2.0f * qf);
    bq_norm(q, (1.0f + c) * 0.5f, -(1.0f + c), (1.0f + c) * 0.5f, 1.0f + al, -2.0f * c, 1.0f - al);
}


/* Matched second-order design (M. Vicanek, "Matched Second Order Digital Filters", 2016): the poles by
 * impulse invariance, the zeros by matching the analog magnitude at DC, at f0 and at Nyquist. Unlike
 * the bilinear transform it doesn't squeeze broad bands toward Nyquist: SSL's HF bell is still +11 dB
 * at 17 kHz, which the bilinear version cuts to +7. The analog prototype is
 * H(s) = (n2 s^2 + n1 s + n0) / (d2 s^2 + d1 s + d0), s normalised to f0. */
static float an_mag2(const float *n, const float *d, float om)      /* |H(j om)|^2 */
{
    float nr = n[2] - n[0] * om * om, ni = n[1] * om, dr = d[2] - d[0] * om * om, di = d[1] * om;
    return (nr * nr + ni * ni) / (dr * dr + di * di);
}

static void bq_matched(mx_bq_t *q, float f0, const float *n, const float *d)   /* n, d: {x2, x1, x0} */
{
    float omp = fm_sqrtf(d[2] / d[0]), zeta = d[1] / d[0] / (2.0f * omp);
    float wp = FM_TWO_PI * f0 * omp / FS, e = fm_expf(-zeta * wp), a1, a2;
    float A0, A1, A2, B0, B1, B2, fm = fm_minf(f0, 0.4f * FS), wm = FM_TWO_PI * fm / FS;
    float ph1 = fm_sinf(0.5f * wm), ph0, ph2, W, b0, b1, b2;
    if (zeta <= 1.0f)
        a1 = -2.0f * e * fm_cosf(fm_sqrtf(1.0f - zeta * zeta) * wp);
    else {
        float x = fm_sqrtf(zeta * zeta - 1.0f) * wp;
        a1 = -e * (fm_expf(x) + fm_expf(-x));                       /* -2 e cosh(x) */
    }
    a2 = e * e;
    ph1 *= ph1;
    ph0 = 1.0f - ph1;
    ph2 = 4.0f * ph0 * ph1;
    A0 = (1.0f + a1 + a2) * (1.0f + a1 + a2);
    A1 = (1.0f - a1 + a2) * (1.0f - a1 + a2);
    A2 = -4.0f * a2;
    B0 = an_mag2(n, d, 0.0f) * A0;
    B1 = an_mag2(n, d, 0.5f * FS / f0) * A1;
    B2 = (an_mag2(n, d, fm / f0) * (A0 * ph0 + A1 * ph1 + A2 * ph2) - B0 * ph0 - B1 * ph1) / ph2;
    W = 0.5f * (fm_sqrtf(B0) + fm_sqrtf(B1));
    b0 = 0.5f * (W + fm_sqrtf(fm_maxf(W * W + B2, 0.0f)));
    b1 = 0.5f * (fm_sqrtf(B0) - fm_sqrtf(B1));
    b2 = -B2 / (4.0f * b0);
    q->b0 = b0;
    q->b1 = b1;
    q->b2 = b2;
    q->a1 = a1;
    q->a2 = a2;
}

void mx_bq_peak_m(mx_bq_t *q, float hz, float qf, float db)
{
    float A = fm_exp2f(db * (0.166096405f * 0.5f));
    const float n[3] = {1.0f, A / qf, 1.0f}, d[3] = {1.0f, 1.0f / (A * qf), 1.0f};
    bq_matched(q, hz, n, d);
}

void mx_bq_lowshelf_m(mx_bq_t *q, float hz, float qf, float db)
{
    float A = fm_exp2f(db * (0.166096405f * 0.5f)), r = fm_sqrtf(A);
    const float n[3] = {A, A * r / qf, A * A}, d[3] = {A, r / qf, 1.0f};
    bq_matched(q, hz, n, d);
}

void mx_bq_highshelf_m(mx_bq_t *q, float hz, float qf, float db)
{
    float A = fm_exp2f(db * (0.166096405f * 0.5f)), r = fm_sqrtf(A);
    const float n[3] = {A * A, A * r / qf, A}, d[3] = {1.0f, r / qf, A};
    bq_matched(q, hz, n, d);
}

void mx_bq_run(const mx_bq_t *q, mx_bqs_t *s, float *x, int n)
{
    float z1 = s->z1, z2 = s->z2;
    const float b0 = q->b0, b1 = q->b1, b2 = q->b2, a1 = q->a1, a2 = q->a2;
    int i;
    for (i = 0; i < n; i++) {
        float in = x[i], y = b0 * in + z1;
        z1 = b1 * in - a1 * y + z2;
        z2 = b2 * in - a2 * y;
        x[i] = y;
    }
    s->z1 = fm_flush(z1);
    s->z2 = fm_flush(z2);
}

static inline float bq_tick(const mx_bq_t *q, mx_bqs_t *s, float in)
{
    float y = q->b0 * in + s->z1;
    s->z1 = q->b1 * in - q->a1 * y + s->z2;
    s->z2 = q->b2 * in - q->a2 * y;
    return y;
}

float mx_bq_mag_db(const mx_bq_t *q, float hz)
{
    float w = FM_TWO_PI * hz / FS, c1 = fm_cosf(w), s1 = fm_sinf(w), c2 = fm_cosf(2.0f * w), s2 = fm_sinf(2.0f * w);
    float nr = q->b0 + q->b1 * c1 + q->b2 * c2, ni = -(q->b1 * s1 + q->b2 * s2);
    float dr = 1.0f + q->a1 * c1 + q->a2 * c2, di = -(q->a1 * s1 + q->a2 * s2);
    return 0.5f * lin2db((nr * nr + ni * ni) / (dr * dr + di * di) + 1e-30f);   /* 10 log10 |H|^2 */
}

/* ---------------------------------------------------------------- channel strip */

static const char *const OFFON[] = {"OFF", "ON"};
static const char *const SHBELL[] = {"SHELF", "BELL"};
static const x0x_param_t STRIP_P[MXS_NPARAMS] = {
    {"DRIVE", 127, 0, 0},
    {"HPF", 1, 0, OFFON},
    {"LF", 127, 64, 0},
    {"LF BEL", 1, 0, SHBELL},
    {"MF", 127, 64, 0},
    {"HF", 127, 64, 0},
    {"HF BEL", 1, 0, SHBELL},
    {"COMP", 127, 0, 0},
    {"FADER", 127, 100, 0},
    {"PAN", 127, 64, 0},
    {"MUTE", 1, 0, OFFON},
};

int mx_strip_nparams(void) { return MXS_NPARAMS; }
const x0x_param_t *mx_strip_param(int i) { return i >= 0 && i < MXS_NPARAMS ? &STRIP_P[i] : 0; }

/* The EQ's bands, fitted to SSL's own measured curves in the SiX / BiG SiX user guides (Audio Precision
 * sweeps where SSL printed them; docs/BIGSIX_CIRCUIT_HUNT.md, data in bigsix_data/): centre, Q (RBJ
 * forms) and the gain at full boost or cut (cut mirrors boost). Between the ends the gain follows the
 * knob linearly in dB; how Q moves with gain at part settings isn't published. */
typedef struct { float hz, q, max_db; } eq_fit_t;
static const eq_fit_t FIT_LF_SHELF = {167.0f, 0.50f, 15.5f};
static const eq_fit_t FIT_LF_BELL = {172.0f, 0.19f, 14.8f};   /* the real bell is asymmetric: 1.8 dB worst */
static const eq_fit_t FIT_MF = {706.0f, 0.143f, 14.7f};
static const eq_fit_t FIT_HF_SHELF = {1724.0f, 0.48f, 15.3f};
static const eq_fit_t FIT_HF_BELL = {4940.0f, 0.15f, 14.6f};

static float eq_db(int pot, int fine, float max_db)   /* 64 = 0 dB, 0 = full cut, 127 = full boost; fine: db10.h */
{
    if (fine)
        return (float)(db10_eq(pot) + fine) * (max_db / 150.0f);
    return pot >= 64 ? (float)(pot - 64) * (max_db / 63.0f) : (float)(pot - 64) * (max_db / 64.0f);
}

/* a filter whose coefficients move while it runs: its state as the new ones would have left it, for a last sample x in
 * and y out, so nothing jumps. One that was off had passed x: was is 0. */
static void bq_retune(const mx_bq_t *was, const mx_bq_t *q, mx_bqs_t *s, float x, float y)
{
    static const mx_bq_t THRU = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    if (!was) {
        was = &THRU;
        s->z1 = s->z2 = 0.0f;
    }
    s->z1 += (q->b1 - was->b1 + q->b2 - was->b2) * x - (q->a1 - was->a1 + q->a2 - was->a2) * y;
    s->z2 += (q->b2 - was->b2) * x - (q->a2 - was->a2) * y;
}

static void strip_band(mx_strip_t *s, int b)
{
    static const uint8_t gain_pot[MX_NBANDS] = {MXS_LF, MXS_MF, MXS_HF};
    const int pot = s->now[gain_pot[b]], fine = pot == s->pot[gain_pot[b]] ? s->fine[gain_pot[b]] : 0, flat = pot == 64 && !fine;
    if (flat && s->band_on[b] && s->seen)
        s->band_rest[b] = 4096;                /* (it runs on at 0 dB: strip_run stops it) */
    else {
        s->band_rest[b] = 0;
        s->band_on[b] = !flat;
    }
    if (b == 0) {
        if (s->now[MXS_LF_BELL])
            mx_bq_peak_m(&s->band[0], FIT_LF_BELL.hz, FIT_LF_BELL.q, eq_db(pot, fine, FIT_LF_BELL.max_db));
        else
            mx_bq_lowshelf_m(&s->band[0], FIT_LF_SHELF.hz, FIT_LF_SHELF.q, eq_db(pot, fine, FIT_LF_SHELF.max_db));
    } else if (b == 1) {
        mx_bq_peak_m(&s->band[1], FIT_MF.hz, FIT_MF.q, eq_db(pot, fine, FIT_MF.max_db));
    } else {
        if (s->now[MXS_HF_BELL])
            mx_bq_peak_m(&s->band[2], FIT_HF_BELL.hz, FIT_HF_BELL.q, eq_db(pot, fine, FIT_HF_BELL.max_db));
        else
            mx_bq_highshelf_m(&s->band[2], FIT_HF_SHELF.hz, FIT_HF_SHELF.q, eq_db(pot, fine, FIT_HF_SHELF.max_db));
    }
}

static void strip_comp(mx_strip_t *s)
{
    int p = s->now[MXS_COMP];
    s->comp_on = p > 0;
    /* the desk's range is +10 .. -20 dBu; its converters put 0 dBFS at +24 dBu, so -14 .. -44 dBFS. Our
     * machines peak near 0 dBFS, so the range is offset to sit where they play: 0 .. -30 dBFS */
    s->thr_db = -30.0f * (float)p / 127.0f;
    s->makeup_db = -s->thr_db * 0.25f;    /* auto make-up: half of what 2:1 takes off a 0 dBFS signal */
    if (!s->comp_on)
        s->gr_db = 0.0f;
}

#define DRV_REF 0.5f
static __attribute__((noinline)) float drv_tanh(float x) { return fm_tanhf(x); }   /* (small, where it isn't per sample) */
/* the knobs that shape the sound, as set, play from here (or go a stride there: declick.h) */
static void strip_take_over(mx_strip_t *s, float l, float r)
{
    static const uint8_t KNOBS[MX_NBANDS] = {1u << MXS_LF | 1u << MXS_LF_BELL, 1u << MXS_MF, 1u << MXS_HF | 1u << MXS_HF_BELL};
    const uint32_t was = s->dirty;
    float x[2] = {l, r};
    int i, k, b;
    s->dirty = 0;
    for (i = 0; i <= MXS_COMP; i++) {
        int to = s->pot[i], d = to - s->now[i];
        if (s->seen && !STRIP_P[i].names) {
            to = dck_stride(s->now[i], to);
            if (i == MXS_DRIVE && (d > 4 || d < -4))              /* (DRIVE changes the level of quiet parts most: smaller strides) */
                to = s->now[i] + (d > 0 ? 4 : -4);
        }
        s->now[i] = (uint8_t)to;
        if (s->now[i] != s->pot[i])
            s->dirty |= (uint16_t)(1u << i);
    }
    for (k = 0; k < 2; k++) {                 /* the sample as each filter hears it */
        x[k] += s->drive * (drv_tanh(x[k] * s->drv_in) * s->drv_out - x[k]);
        if (s->hpf_on || s->hpf_w > 0.0f)
            x[k] += s->hpf_w * s->hpf_w * (3.0f - 2.0f * s->hpf_w) * (s->hpf.b0 * x[k] + s->hs[k].z1 - x[k]);
        else
            bq_retune(0, &s->hpf, &s->hs[k], x[k], x[k]);
    }
    /* DRIVE: more and more of the signal through a tanh, with up to 18 dB more into it; around DRV_REF the level stays,
     * peaks are rounded, quiet parts come up. The clean part beside it keeps the hits of a drum at low settings */
    s->drive = (float)s->now[MXS_DRIVE] * (1.0f / 127.0f);
    s->drv_in = 1.0f + (float)s->now[MXS_DRIVE] * (1.0f / 127.0f);
    s->drv_in *= s->drv_in * s->drv_in;
    s->drv_out = DRV_REF / drv_tanh(DRV_REF * s->drv_in);
    s->hpf_on = s->now[MXS_HPF];
    if (!s->seen)
        s->hpf_w = s->hpf_on ? 1.0f : 0.0f;
    for (b = 0; b < MX_NBANDS; b++) {
        const mx_bq_t q = s->band[b];
        const int on = s->band_on[b];
        float y[2];
        for (k = 0; k < 2; k++)
            y[k] = on ? q.b0 * x[k] + s->bs[b][k].z1 : x[k];
        if (was & KNOBS[b])
            strip_band(s, b);
        for (k = 0; k < 2; k++) {
            bq_retune(on ? &q : 0, &s->band[b], &s->bs[b][k], x[k], y[k]);
            x[k] = y[k];
        }
    }
    strip_comp(s);
}

#define STRIP_SOUND (1u << MXS_DRIVE | 1u << MXS_HPF | 1u << MXS_LF | 1u << MXS_LF_BELL | 1u << MXS_MF | 1u << MXS_HF \
                     | 1u << MXS_HF_BELL | 1u << MXS_COMP)
void mx_strip_set(mx_strip_t *s, int i, int v) { mx_strip_set_fine(s, i, v, 0); }
void mx_strip_set_fine(mx_strip_t *s, int i, int v, int fine)
{
    const x0x_param_t *p = mx_strip_param(i);
    if (!p)
        return;
    if (v < 0)
        v = 0;
    if (v > p->max)
        v = p->max;
    s->pot[i] = (uint8_t)v;
    if (i <= MXS_FADER)
        s->fine[i] = (int8_t)fine;
    s->dirty |= (uint16_t)(1u << i & STRIP_SOUND);     /* (the fader, pan and mute glide in the engine) */
    if (!s->seen)
        strip_take_over(s, 0.0f, 0.0f);
}

void mx_strip_init(mx_strip_t *s, int stereo)
{
    int i;
    char *c = (char *)s;
    for (i = 0; i < (int)sizeof *s; i++)
        c[i] = 0;
    s->stereo = (uint8_t)(stereo != 0);
    mx_bq_highpass(&s->hpf, MX_HPF_HZ, 0.70710678f);
    s->a_rel = 1.0f / (0.300f * FS);
    s->env_db = DB_FLOOR;
    for (i = 0; i < MXS_NPARAMS; i++)
        mx_strip_set(s, i, STRIP_P[i].def);
}

void mx_strip_fader(const mx_strip_t *s, float *gl, float *gr)
{
    int f = s->pot[MXS_FADER];
    float g, pl, pr;
    if (s->pot[MXS_MUTE] || f == 0) {
        *gl = *gr = 0.0f;
        return;
    }
    if (s->fine[MXS_FADER])
        g = fm_db2lin(0.1f * (float)(db10_fader(f) + s->fine[MXS_FADER]));
    else if (f <= 100) {
        g = (float)f / 100.0f;
        g *= g;                           /* -12 dB at half way, -40 dB at 10 */
    } else
        g = fm_db2lin((float)(f - 100) * (10.0f / 27.0f));
    x0x_pan_gains(s->pot[MXS_PAN], &pl, &pr);
    *gl = g * pl;
    *gr = g * pr;
}

static void strip_run(mx_strip_t *s, float *l, float *r, int n)
{
    int sides = s->stereo ? 2 : 1, k, b, i;
    float w = s->hpf_on ? 1.0f : 0.0f;
    for (k = 0; k < sides; k++) {
        float *x = k ? r : l;
        if (s->drive > 0.0f) {
            const float d = s->drive, in = s->drv_in, out = s->drv_out;
            for (i = 0; i < n; i++)
                x[i] += d * (fm_tanhf(x[i] * in) * out - x[i]);
        }
        if (s->hpf_on && s->hpf_w == 1.0f)
            mx_bq_run(&s->hpf, &s->hs[k], x, n);
        else if (s->hpf_on || s->hpf_w > 0.0f) {              /* being switched: it fades in or out, ~6 ms */
            const float step = s->hpf_on ? 1.0f / 256.0f : -1.0f / 256.0f;
            w = s->hpf_w;
            for (i = 0; i < n; i++) {
                float y = bq_tick(&s->hpf, &s->hs[k], x[i]);
                w = fm_clampf(w + step, 0.0f, 1.0f);
                x[i] += w * w * (3.0f - 2.0f * w) * (y - x[i]);
            }
        }
        for (b = 0; b < MX_NBANDS; b++)
            if (s->band_on[b])
                mx_bq_run(&s->band[b], &s->bs[b][k], x, n);
    }
    s->hpf_w = w;
    for (b = 0; b < MX_NBANDS; b++)
        if (s->band_rest[b]) {
            s->band_rest[b] = (uint16_t)(s->band_rest[b] > n ? s->band_rest[b] - n : 0);
            if (!s->band_rest[b])
                s->band_on[b] = 0;
        }
    if (s->comp_on) {
        float gr = s->gr_db, thr = s->thr_db, mk = s->makeup_db, peak = 0.0f;
        for (i = 0; i < n; i++) {
            float a = fm_fabsf(l[i]), lvl, tgt, g;
            if (sides == 2)
                a = fm_maxf(a, fm_fabsf(r[i]));
            lvl = lin2db(a);
            tgt = lvl > thr ? (lvl - thr) * 0.5f : 0.0f;          /* 2:1 */
            if (tgt > gr) {
                /* program-dependent attack: 30 ms for a small overshoot, 8 ms for 12 dB or more */
                float over = fm_minf((tgt - gr) * (1.0f / 12.0f), 1.0f);
                gr += (tgt - gr) / ((30.0f - 22.0f * over) * (0.001f * FS));
            } else
                gr += (tgt - gr) * s->a_rel;
            g = fm_db2lin(mk - gr);
            l[i] *= g;
            if (sides == 2)
                r[i] *= g;
            if (gr > peak)
                peak = gr;
        }
        s->gr_db = fm_flush(gr);
        s->gr_view = peak;
    } else
        s->gr_view = 0.0f;
}

void mx_strip_process(mx_strip_t *s, float *l, float *r, int n)
{
    if (!s->stereo)
        r = 0;
    if (n > 0 && mx_strip_flat(s)) {
        s->seen = 1;
        s->gr_view = 0.0f;
        return;
    }
    while (n > 0) {
        int k = n;
        if (s->dirty) {
            mx_strip_t old = *s;
            float a = l[0], b = r ? r[0] : 0.0f, a0 = a, b0 = b;
            k = n < DCK_SEG ? n : DCK_SEG;
            strip_run(&old, &a, &b, 1);       /* what the old setting would have played (declick.h) */
            strip_take_over(s, a0, b0);
            strip_run(s, l, r, k);
            dck_hit(&s->dck[0], a, l[0]);
            if (r)
                dck_hit(&s->dck[1], b, r[0]);
        } else
            strip_run(s, l, r, k);
        s->seen = 1;
        dck_run(&s->dck[0], l, k);
        l += k;
        if (r) {
            dck_run(&s->dck[1], r, k);
            r += k;
        }
        n -= k;
    }
}

void mx_strip_rest(mx_strip_t *s)
{
    int k, b;
    s->seen = 0;
    s->gr_db = 0.0f;
    for (b = 0; b < MX_NBANDS; b++) {
        if (s->band_rest[b])
            s->band_on[b] = 0;
        s->band_rest[b] = 0;
    }
    strip_take_over(s, 0.0f, 0.0f);
    for (k = 0; k < 2; k++) {
        s->hs[k].z1 = s->hs[k].z2 = s->dck[k].o = s->dck[k].e = 0.0f;
        for (b = 0; b < MX_NBANDS; b++)
            s->bs[b][k].z1 = s->bs[b][k].z2 = 0.0f;
    }
}

/* 1: DRIVE, HPF, EQ and COMP change nothing, and no change is on its way */
int mx_strip_flat(const mx_strip_t *s)
{
    return !s->dirty && s->drive <= 0.0f && !s->hpf_on && s->hpf_w == 0.0f && !s->comp_on && !s->band_on[0] && !s->band_on[1]
        && !s->band_on[2] && s->dck[0].o == 0.0f && s->dck[1].o == 0.0f && s->dck[0].e == 0.0f && s->dck[1].e == 0.0f;
}

/* ---------------------------------------------------------------- bus compressor */

static const char *const BMODE[] = {"BASIC", "FULL"};
static const char *const BRATIO[] = {"2", "4", "10"};
static const char *const BATT[] = {".1", ".3", "1", "3", "10", "30"};
static const char *const BREL[] = {".1", ".3", ".6", "1.2", "AUTO"};
static const char *const BSC[] = {"50", "OFF", "90", "150"};   /* BASIC: always ~50 Hz, 1st order (user guide) */
static const x0x_param_t BUS_P[MXB_NPARAMS] = {
    {"MODE", 1, 0, BMODE},
    {"THRESH", 127, 32, 0},
    {"MAKEUP", 127, 0, 0},
    {"RATIO", 2, 1, BRATIO},
    {"ATTACK", 5, 5, BATT},
    {"RELEAS", 4, 4, BREL},
    {"SC HPF", 3, 0, BSC},
    {"MIX", 127, 127, 0},
    {"IN", 1, 0, OFFON},
};
static const float SC_HZ[4] = {50.0f, 0.0f, 90.0f, 150.0f};

int mx_buscomp_nparams(void) { return MXB_NPARAMS; }
const x0x_param_t *mx_buscomp_param(int i) { return i >= 0 && i < MXB_NPARAMS ? &BUS_P[i] : 0; }


/* The bus compressor, modelled on SSL's own G-series side chain (4000E cards 82E26/82E27; the Gyraf
 * GSSL clone has the same values; docs/BIGSIX_SOUND_MATCHING.md section 6):
 *  - the side-chain VCA takes the bus input and the same control voltage as the audio VCAs (scaled by
 *    the ratio), offset by THRESHOLD: a feed-back loop made with a second VCA;
 *  - a full-wave rectifier charges the timing capacitor (0.47 uF) through the ATTACK resistor
 *    (820R 2K7 8K2 27K 82K 270K) via a diode, only while it is above the capacitor's voltage;
 *  - the capacitor discharges through the RELEASE resistor (180K 270K 560K 1M2) in parallel with
 *    3M3; AUTO is two stacked networks, 91K || 0.47 uF (fast, ~43 ms) over 750K || 6.8 uF (slow, ~5 s);
 *    which resistor sits across which capacitor is not legible on the sheets: this pairing is the
 *    one the measured emulation's AUTO release shows (a fast drop, then a slow tail of seconds);
 *  - the gain reduction in dB is the capacitor's voltage.
 * The resistor and capacitor values are the circuit's. The rectifier's scale, its offset and the
 * ratio scaling are fitted (tools/fit_buscomp.py) to black-box measurements of a circuit-modelled
 * emulation whose release times match these values within a few percent (tests/fixtures/buscomp). */
#ifdef MX_TUNE
float mx_tune[10] = {MX_TUNE};
#define BUS_GC mx_tune[0]          /* the rectifier's charging voltage per unit of side-chain level, dB */
#define BUS_B2 mx_tune[1]          /* its offset at 2:1, 4:1, 10:1 (the ratio switch moves the bias), dB */
#define BUS_B4 mx_tune[8]
#define BUS_B10 mx_tune[9]
#define BUS_K mx_tune[2]           /* the threshold's offset, dB */
#define BUS_RHO2 mx_tune[3]        /* the side-chain VCA's share of the control voltage at 2:1, 4:1, 10:1 */
#define BUS_RHO4 mx_tune[4]
#define BUS_RHO10 mx_tune[5]
#define BUS_TA mx_tune[6]          /* the attack network's scale (1 = the circuit's values) */
#define BUS_TR mx_tune[7]          /* the release network's scale (1: the circuit's) */
#else                              /* fitted: static 0.17 dB, attack/release 0.07 dB, AUTO 0.13 dB rms */
#define BUS_GC 16.325f
#define BUS_B2 2.642f
#define BUS_B4 15.505f
#define BUS_B10 19.031f
#define BUS_K 0.2036f
#define BUS_RHO2 1.884f
#define BUS_RHO4 1.0194f
#define BUS_RHO10 0.7294f
#define BUS_TA 0.8786f
#define BUS_TR 1.0f                /* (the release network is the circuit's as it is) */
#endif
#define BUS_C 0.47e-6f
static const float ATT_R[6] = {820.0f, 2700.0f, 8200.0f, 27000.0f, 82000.0f, 270000.0f};
static const float REL_R[4] = {180000.0f, 270000.0f, 560000.0f, 1200000.0f};
#define BUS_R_LEAK 3300000.0f

static void bus_update(mx_buscomp_t *c)
{
    int full = c->pot[MXB_MODE] != 0, ri = full ? c->pot[MXB_RATIO] : 1;
    float ratr = ATT_R[full ? c->pot[MXB_ATTACK] : 5] * BUS_TA;
    int rel = c->pot[MXB_RELEASE];
    if (!full && rel != 4)
        rel = 0;                          /* BASIC: 0.1 s or AUTO */
    c->on = c->pot[MXB_IN] != 0;
    c->thr_lin = fm_db2lin(40.0f * (float)c->pot[MXB_THRESH] / 127.0f - BUS_K);   /* the side chain's gain */
    c->rho = ri == 0 ? BUS_RHO2 : ri == 1 ? BUS_RHO4 : BUS_RHO10;
    c->bias = ri == 0 ? BUS_B2 : ri == 1 ? BUS_B4 : BUS_B10;
    c->makeup = fm_db2lin(20.0f * (float)c->pot[MXB_MAKEUP] / 127.0f);
    c->mix = full ? (float)c->pot[MXB_MIX] / 127.0f : 1.0f;
    c->autorel = rel == 4;
    /* per sample (dt = 1/FS): charge current = (drive - v) / R_att; dv = i dt / C */
    c->k_att = 1.0f / (ratr * BUS_C * FS);
    c->k_rel = c->autorel ? 0.0f : 1.0f / (REL_R[rel] * BUS_TR * BUS_C * FS);
    c->k_leak = 1.0f / (BUS_R_LEAK * BUS_TR * BUS_C * FS);
    c->k_a1 = 1.0f;                                         /* AUTO: C1 = 0.47 uF (the attack's own) */
    c->k_a2 = 0.47f / 6.8f;                                 /* C2 = 6.8 uF: the same current, 1/14.5 the volts */
    c->k_l1 = 1.0f / (91000.0f * BUS_TR * BUS_C * FS);
    c->k_l2 = 1.0f / (750000.0f * BUS_TR * 6.8e-6f * FS);
    {
        int sc = full ? c->pot[MXB_SCHPF] : 0;
        c->schpf_on = sc != 1;
        if (sc == 0) {                    /* the desk's own: 1st-order high-pass at ~50 Hz */
            float k = fm_tanf(FM_PI * SC_HZ[0] / FS), a = (k - 1.0f) / (k + 1.0f), g = 1.0f / (1.0f + k);
            c->sc.b0 = g; c->sc.b1 = -g; c->sc.b2 = 0.0f; c->sc.a1 = a; c->sc.a2 = 0.0f;
        } else if (c->schpf_on)
            mx_bq_highpass(&c->sc, SC_HZ[sc], 0.70710678f);
    }
}

static void bus_take_over(mx_buscomp_t *c)
{
    c->dirty = 0;
    bus_update(c);
}

void mx_buscomp_set(mx_buscomp_t *c, int i, int v)
{
    const x0x_param_t *p = mx_buscomp_param(i);
    if (!p)
        return;
    if (v < 0)
        v = 0;
    if (v > p->max)
        v = p->max;
    c->pot[i] = (uint8_t)v;
    c->dirty = 1;
    if (!c->seen)
        bus_take_over(c);
}

void mx_buscomp_init(mx_buscomp_t *c)
{
    int i;
    char *b = (char *)c;
    for (i = 0; i < (int)sizeof *c; i++)
        b[i] = 0;
    for (i = 0; i < MXB_NPARAMS; i++)
        c->pot[i] = BUS_P[i].def;
    bus_update(c);
}

static void bus_run(mx_buscomp_t *c, float *l, float *r, int n)
{
    float v1 = c->v1, v2 = c->v2, peak = 0.0f;
    const float tl = c->thr_lin, rho = c->rho, bias = c->bias, mk = c->makeup, wet = c->mix, dry = 1.0f - c->mix,
                ka = c->k_att, kr = c->k_rel, kk = c->k_leak, ka2 = c->k_a2, kl1 = c->k_l1, kl2 = c->k_l2;
    const int autorel = c->autorel;
    const float hold = c->hold_on ? c->gr_pk : 0.0f, hk = c->hold_on ? 0.002f : 0.0002f;
    float hv = c->hold_v;
    int i;
    if (!c->on) {
        c->v1 = c->v2 = c->gr_pk = c->hold_v = 0.0f;
        c->gr_view = 0.0f;
        return;
    }
    for (i = 0; i < n; i++) {
        float dl = l[i], dr = r[i], v = v1 + v2, sc, drive, cur, g;
        if (c->schpf_on) {
            dl = bq_tick(&c->sc, &c->scs[0], dl);
            dr = bq_tick(&c->sc, &c->scs[1], dr);
        }
        /* the side-chain VCA (the louder side, rectified) and the rectifier's charging voltage */
        sc = fm_maxf(fm_fabsf(dl), fm_fabsf(dr)) * tl * fm_db2lin(-rho * v);
        drive = BUS_GC * sc - bias;
        cur = drive > v ? (drive - v) * ka : 0.0f;          /* through the diode and ATTACK */
        if (autorel) {
            v1 += cur - v1 * kl1 - v * kk;
            v2 += (cur - v * kk) * ka2 - v2 * kl2;
        } else
            v1 += cur - v1 * (kr + kk);
        v1 = fm_maxf(v1, 0.0f);
        v2 = fm_maxf(v2, 0.0f);
        v = v1 + v2;
        if (hv != hold) {                                    /* (mx_buscomp_hold: as the master's) */
            hv += (hold - hv) * hk;
            if (fm_fabsf(hold - hv) < 1e-3f)
                hv = hold;
        }
        v = fm_maxf(v, hv);
        g = fm_db2lin(-v);
        l[i] = l[i] * (g * mk * wet + dry);
        r[i] = r[i] * (g * mk * wet + dry);
        if (v > peak)
            peak = v;
    }
    c->v1 = fm_flush(v1);
    c->v2 = fm_flush(v2);
    c->scs[0].z1 = fm_flush(c->scs[0].z1);
    c->scs[0].z2 = fm_flush(c->scs[0].z2);
    c->scs[1].z1 = fm_flush(c->scs[1].z1);
    c->scs[1].z2 = fm_flush(c->scs[1].z2);
    c->gr_view = peak;
    c->hold_v = hv;
    if (!c->hold_on)
        c->gr_pk = fm_maxf(peak, fm_flush(c->gr_pk * (1.0f - (float)n * (1.0f / 44100.0f))));
}
void mx_buscomp_process(mx_buscomp_t *c, float *l, float *r, int n)
{
    if (n <= 0)
        return;
    if (c->dirty) {
        mx_buscomp_t old = *c;
        float a = l[0], b = r[0];
        bus_run(&old, &a, &b, 1);                            /* (declick.h) */
        bus_take_over(c);
        bus_run(c, l, r, n);
        dck_hit(&c->dck[0], a, l[0]);
        dck_hit(&c->dck[1], b, r[0]);
    } else
        bus_run(c, l, r, n);
    c->seen = 1;
    dck_run(&c->dck[0], l, n);
    dck_run(&c->dck[1], r, n);
}
void mx_buscomp_hold(mx_buscomp_t *c, int on) { c->hold_on = (uint8_t)(on != 0); }
