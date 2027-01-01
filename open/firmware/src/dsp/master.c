/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X master: bus compressor (+ PUMP), resonant multimode filter, volume, limiter.
 *
 * Compressor: feed-forward, peak detector, gain computed in dB with a 6 dB soft knee
 * (Giannoulis / Massberg / Reiss's "smooth decoupled" design: the gain reduction itself is
 * smoothed, attack and release independent), makeup gain and a dry / wet mix for parallel
 * compression. At RATIO 1:1 with PUMP at 0 the stage is bypassed sample for sample.
 * PUMP: a 909 / 808 kick ducks the whole mix by its depth, rising in 3 ms and swelling back
 * with the release: the sidechain pump of these styles, keyed by the sequencer rather than by
 * audio, so it needs no kick on the master and has no detector lag.
 *
 * Filter: Zavalishin's TPT state-variable filter (stable at any cutoff), the coefficient
 * glides so a fast sweep does not zipper (ReBirth's PCF idea: sweep the whole mix).
 * Limiter: instant-attack peak follower, ~150 ms release, then a tanh knee above -1 dBFS. */
#include "master.h"
#include "db10.h"
#include "fastmath.h"
#include "../../hal/pi32_mix.h"
#include "../../hal/pi32_master.h"

#define FS 44100.0f

static const char *const RATIO_N[] = {"1:1", "1.5:1", "2:1", "3:1", "4:1", "6:1", "8:1", "12:1", "20:1", "INF"};
static const float RATIO_V[] = {1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f, 12.0f, 20.0f, 1e6f};
static const char *const SRC_N[] = {"909", "808", "BOTH"};
static const char *const MODE_N[] = {"OFF", "LP", "BP", "HP"};
static const char *const ONOFF_N[] = {"OFF", "ON"};
static const x0x_param_t MST_P[MST_NPARAMS] = {
    {"THRESH", 127, 95, 0},           /* -48 .. 0 dB: 95 = -12 dB */
    {"RATIO", 9, 0, RATIO_N},         /* 1:1 = off */
    {"ATTACK", 127, 60, 0},           /* 0.1 .. 100 ms, exponential: 60 = ~2.6 ms */
    {"RELEAS", 127, 60, 0},           /* 10 .. 1500 ms, exponential: 60 = ~110 ms */
    {"MAKEUP", 127, 0, 0},            /* 0 .. 24 dB */
    {"MIX", 127, 127, 0},             /* dry .. wet */
    {"PUMP", 127, 0, 0},              /* 0 .. 24 dB of kick-keyed ducking */
    {"PUMP BY", 2, 0, SRC_N},
    {"FILTER", 3, 0, MODE_N},
    {"CUTOFF", 127, 127, 0},
    {"RESO", 127, 20, 0},
    {"LIMIT", 1, 1, ONOFF_N},
    {"COMP", 127, 0, 0},              /* X0X: one knob over THRESH, RATIO, MAKEUP (0 = off) */
    {"FILTER", 127, 64, 0},           /* X0X: one knob over MODE, CUTOFF (64 = off) */
};

int master_nparams(void) { return MST_NPARAMS; }
const x0x_param_t *master_param(int i) { return (i >= 0 && i < MST_NPARAMS) ? &MST_P[i] : 0; }

static float thresh_db(int p) { return -48.0f + 48.0f * (float)p / 127.0f; }
static float attack_ms(int p) { return 0.1f * fm_exp2f((float)p * (9.966f / 127.0f)); }     /* 0.1 .. 100 */
static float release_ms(int p) { return 10.0f * fm_exp2f((float)p * (7.229f / 127.0f)); }   /* 10 .. 1500 */
static float makeup_db(int p) { return 24.0f * (float)p / 127.0f; }
static float pump_db(int p) { return 24.0f * (float)p / 127.0f; }

/* PUMP's duck rises over this: 12 ms lets the kick's attack through and then ducks. At 3 ms it
 * dropped the whole mix 4 dB inside a cycle of the bass: measured, the fast gain movement at the
 * kick was 6 dB louder than at 10 ms, and it was heard as a click on every kick. */
#ifndef MASTER_PUMP_RISE_MS
#define MASTER_PUMP_RISE_MS 12.0f
#endif

/* one-pole coefficient reaching 1 - 1/e of a step in t milliseconds */
static float coef_ms(float t) { return fm_expf(-1000.0f / (t * FS)); }

static void comp_coefs(master_t *m)
{
    float ratio = RATIO_V[m->pot[MST_RATIO] % 10];
    m->thr_db = m->fine[MST_THRESH] ? 0.1f * (float)(db10_thresh(m->pot[MST_THRESH]) + m->fine[MST_THRESH])
                                    : thresh_db(m->pot[MST_THRESH]);
    m->slope = 1.0f - 1.0f / ratio;
    m->knee = 6.0f;
    m->a_att = coef_ms(attack_ms(m->pot[MST_ATTACK]));
    m->a_rel = coef_ms(release_ms(m->pot[MST_RELEASE]));
    m->a_det = coef_ms(8.0f);
    m->makeup = fm_db2lin(m->fine[MST_MAKEUP] ? 0.1f * (float)(db10_gain24(m->pot[MST_MAKEUP]) + m->fine[MST_MAKEUP])
                                              : makeup_db(m->pot[MST_MAKEUP]));
    m->mix = (float)m->pot[MST_MIX] / 127.0f;
    m->pump_db = m->fine[MST_PUMP] ? 0.1f * (float)(db10_gain24(m->pot[MST_PUMP]) + m->fine[MST_PUMP]) : pump_db(m->pot[MST_PUMP]);
    m->a_pump = coef_ms(MASTER_PUMP_RISE_MS);
    {
        uint8_t was = m->comp_on;
        m->comp_on = m->pot[MST_RATIO] != 0 || m->pot[MST_PUMP] != 0;
        if (m->comp_on && !was) {                        /* switched on: from no change at all */
            m->g_lin = m->mk_c = 1.0f;
            m->g_step = 0.0f;
            m->thr_c = m->thr_db;
            m->slope_c = m->gr = m->pump = 0.0f;
            m->mix_c = m->mix;
            m->cr = 0;
        }
        if (!m->seen) {
            m->thr_c = m->thr_db;
            m->slope_c = m->slope;
            m->g_lin = m->mk_c = m->makeup;
            m->mix_c = m->mix;
        }
    }
}

static void filt_coefs(master_t *m)
{
    float fc = 30.0f * fm_exp2f((float)m->pot[MST_CUTOFF] * (9.23f / 127.0f));   /* 30 Hz .. 18 kHz */
    float q = 0.5f + (float)m->pot[MST_RESO] * (11.5f / 127.0f);
    m->g_t = fm_tanf(FM_PI * fm_minf(fc, 19000.0f) / FS);
    m->k = 1.0f / q;
    if (!m->mode)
        m->g = m->g_t;                                    /* coming on: at its cutoff */
    m->mode = m->pot[MST_MODE];
    m->a1 = 1.0f / (1.0f + m->g * (m->g + m->k));       /* the resonance may have changed */
}

void master_init(master_t *m)
{
    int i;
    uint8_t *z = (uint8_t *)m;
    for (i = 0; i < (int)sizeof *m; i++)
        z[i] = 0;
    for (i = 0; i < MST_NPARAMS; i++)
        m->pot[i] = MST_P[i].def;
    m->gain = 1.0f;
    m->vol_cur = -1.0f;                               /* unset: the first block takes the volume as it is */
    comp_coefs(m);
    m->g = m->g_t = 0.0f;
    filt_coefs(m);
    m->g = m->g_t;
    m->a1 = 1.0f / (1.0f + m->g * (m->g + m->k));
}

/* COMP x: the threshold falls (-4 .. -32 dB), the ratio climbs (1.5:1 .. 6:1), makeup follows (0.85 of
 * the reduction at the threshold, at most 24 dB); 3/4 is the factory's -24 dB, 4:1, +16 dB */
void master_comp1_pots(int v, uint8_t *thresh, uint8_t *ratio, uint8_t *makeup)
{
    static const float R[6] = {1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 6.0f};
    float x = (float)v * (1.0f / 127.0f), thr = -4.0f - 28.0f * x, mk;
    int ri = v ? 1 + (int)(x * 4.0f + 0.5f) : 0;
    mk = ri ? fm_minf(-thr * (1.0f - 1.0f / R[ri]) * 0.85f, 24.0f) : 0.0f;
    *thresh = (uint8_t)((thr + 48.0f) * (127.0f / 48.0f) + 0.5f);
    *ratio = (uint8_t)ri;
    *makeup = (uint8_t)(mk * (127.0f / 24.0f) + 0.5f);
}
void master_djf_pots(int v, uint8_t *mode, uint8_t *cutoff)
{
    if (v < 60) {                                     /* low-pass: right of 0, the cutoff falls to the left */
        *mode = 1;
        *cutoff = (uint8_t)(8 + v * 119 / 59);
    } else if (v > 68) {                              /* high-pass: the cutoff rises to the right */
        *mode = 3;
        *cutoff = (uint8_t)((v - 69) * 120 / 58);
    } else {
        *mode = 0;
        *cutoff = 127;
    }
}

static void take_over(master_t *m)
{
    if (m->dirty & 1)
        comp_coefs(m);
    if (m->dirty & 2)
        filt_coefs(m);
    m->dirty = 0;
}

void master_set(master_t *m, int i, int v) { master_set_fine(m, i, v, 0); }
void master_set_fine(master_t *m, int i, int v, int fine)
{
    if (i < 0 || i >= MST_NPARAMS)
        return;
    m->pot[i] = (uint8_t)(v < 0 ? 0 : v > MST_P[i].max ? MST_P[i].max : v);
    m->fine[i] = (int8_t)fine;
    if (i == MST_COMP1) {                             /* the macros: their pots, then as those */
        master_comp1_pots(m->pot[i], &m->pot[MST_THRESH], &m->pot[MST_RATIO], &m->pot[MST_MAKEUP]);
        m->fine[MST_THRESH] = m->fine[MST_MAKEUP] = 0;
    }
    if (i == MST_DJF)
        master_djf_pots(m->pot[i], &m->pot[MST_MODE], &m->pot[MST_CUTOFF]);
    m->dirty |= i <= MST_PUMPSRC || i == MST_COMP1 ? 1 : i == MST_LIMIT ? 0 : 2;
    if (!m->seen)
        take_over(m);
}

int master_get(const master_t *m, int i) { return (i >= 0 && i < MST_NPARAMS) ? m->pot[i] : 0; }

void master_key(master_t *m, int kit, float vel)
{
    int src = m->pot[MST_PUMPSRC];
    if (!m->pot[MST_PUMP] || (src == PUMP_909 && kit != 0) || (src == PUMP_808 && kit != 1))
        return;
    /* a soft kick pumps less; an accent as a plain hit: deeper, it turned itself down */
    m->pump_tgt = m->pump_db * (0.5f + 0.5f * fm_minf(vel, 0.693f));
}

/* the compressor's knobs glide (~3 ms), every MST_CR samples: a turn moves its gain, it does not step it */
static inline float toward(float c, float t)
{
    c += (t - c) * 0.03f;
    return fm_fabsf(t - c) < 1e-5f ? t : c;
}
static inline void glide_knobs(master_t *m)
{
    if (m->thr_c == m->thr_db && m->slope_c == m->slope && m->mk_c == m->makeup && m->mix_c == m->mix)
        return;
    m->thr_c = toward(m->thr_c, m->thr_db);
    m->slope_c = toward(m->slope_c, m->slope);
    m->mk_c = toward(m->mk_c, m->makeup);
    m->mix_c = toward(m->mix_c, m->mix);
}

/* static curve: gain reduction (dB, >= 0) for a level (dB), soft knee */
static float gr_of(const master_t *m, float lv)
{
    float over = lv - m->thr_c, h = 0.5f * m->knee;
    if (over <= -h)
        return 0.0f;
    if (over >= h)
        return m->slope_c * over;
    over += h;
    return m->slope_c * over * over / (2.0f * m->knee);
}

/* what comes to the limiter over full scale is rounded off: at most 2.0. The compressor lets a kick's attack through
 * before it closes, and its makeup lifts that far over the ceiling; the limiter turned the whole kick down for that one
 * peak, so the harder the hit, the quieter it came out (tests/host/loudness_test.c). */
static inline float soft_peak(float s)
{
    return s > 1.0f ? 1.0f + fm_tanhf(s - 1.0f) : s < -1.0f ? -1.0f - fm_tanhf(-s - 1.0f) : s;
}

void master_process(master_t *m, float *x, int n, float volume)
{
    int i, mode;
    float k, grmax = 0.0f;
    take_over(m);
    m->seen = 1;
    mode = m->mode;
    k = m->k;
    for (i = 0; i < n; i++) {
        float s = x[i];
        if (m->comp_on) {
            float lv, want, total, wet;
            /* the level: mean square over ~8 ms, not of each sample. Read sample by sample
             * (|x|), the reduction chased every cycle of a bass note and grabbed each kick within a
             * millisecond: audio-rate gain movement, heard as clicks. A sine reads 3 dB under its peak: the level
             * of one side of a sound panned hard, which is what the middle has to match (master_process_st) */
            m->ms = fm_flush(m->a_det * m->ms + 0.5f * (1.0f - m->a_det) * (s * s));   /* (as _st's) */
            if (m->cr == 0) {                                /* the static curve, every MST_CR samples */
                lv = 2.0f * m->ms;
                glide_knobs(m);
                m->want = (lv > 1e-12f && m->slope_c > 0.0f) ? gr_of(m, 3.0103f * fm_log2f(lv)) : 0.0f;
            }
            want = m->want;
            m->gr = want > m->gr ? m->a_att * m->gr + (1.0f - m->a_att) * want
                                 : m->a_rel * m->gr + (1.0f - m->a_rel) * want;
            if (m->pump_tgt > m->pump) {                     /* PUMP: rise to the kick's depth ... */
                m->pump = m->a_pump * m->pump + (1.0f - m->a_pump) * m->pump_tgt;
                if (m->pump_tgt - m->pump < 0.05f)
                    m->pump_tgt = 0.0f;                      /* ... then let go: the release swells back */
            } else {
                m->pump = fm_flush(m->a_rel * m->pump);
            }
            total = m->gr + m->pump;
            if (total > grmax)
                grmax = total;
            if (m->cr == 0) {                                /* the gain, linear, ramped over MST_CR samples */
                m->g_step = (m->mk_c * fm_db2lin(-total) - m->g_lin) * (1.0f / MST_CR);
                m->cr = MST_CR;
            }
            m->cr--;
            m->g_lin += m->g_step;
            wet = s * m->g_lin;
            s = s + (wet - s) * m->mix_c;
        }
        if (mode) {
            float g = m->g, a1;
            if (g != m->g_t) {                               /* the cutoff moving: its coefficient too */
                g = m->g += (m->g_t - m->g) * 0.0078125f;
                if (fm_fabsf(m->g_t - g) < 1e-5f * m->g_t)
                    g = m->g = m->g_t;
                m->a1 = 1.0f / (1.0f + g * (g + k));
            }
            a1 = m->a1;
            float v3 = s - m->ic2;
            float v1 = a1 * m->ic1 + g * a1 * v3;
            float v2 = m->ic2 + g * v1;
            m->ic1 = fm_flush(2.0f * v1 - m->ic1);
            m->ic2 = fm_flush(2.0f * v2 - m->ic2);
            s = mode == 1 ? v2 : mode == 2 ? v1 : s - k * v1 - v2;
        }
        s *= volume;
        if (m->pot[MST_LIMIT]) {
            /* look ahead MST_LA samples: a peak is seen when it enters, the gain eases down over the
             * MST_LA samples it takes to come out, and is held for them. (It used to halve the
             * distance every sample: a step in the waveform, a click on every limited kick.) */
            float a, d;
            s = soft_peak(s);
            a = fm_fabsf(s);
            if (a >= m->env) {
                m->env = a;
                m->hold = MST_LA;
                /* a divide only for a new peak over the ceiling. The compiler computes the divide
                 * before the test, so it must be safe on its own: a clamp INSIDE the branch is folded
                 * away (a > 0.8 there) and 0.2-beta crashed here on 1 / 0 (firmware/hal/fm1_irq.h). */
                float r = 1.0f / fm_maxf(a, 0.8f);
                m->inv_env = a > 0.8f ? r : 0.0f;
            } else if (m->hold) {
                m->hold--;
            } else {
                if (m->env > 1.25f * m->env_slow) {          /* a short peak: let go in ~11 ms */
                    m->env *= 0.998f;
                    m->inv_env *= 1.002004008f;              /* 1 / 0.998 */
                } else {
                    m->env *= 0.99985f;
                    m->inv_env *= 1.0001500225f;             /* 1 / 0.99985 */
                }
            }
            /* what has been loud for a while (~60 ms in, ~150 out) lets go slowly, or the bass would shake the
             * gain. One release for both held a loud kick's own body down after its attack: an accented hit came
             * out quieter than a plain one */
            m->env_slow = m->env > m->env_slow ? m->env_slow + (m->env - m->env_slow) * 0.0004f : m->env_slow * 0.99985f;
            {
                float want = m->env > 0.8f ? 0.8f * m->inv_env : 1.0f;
                m->gain += (want - m->gain) * (want < m->gain ? (5.0f / MST_LA) : 0.002f);
            }
            d = m->la[m->la_pos];
            m->la[m->la_pos] = s;
            m->la_pos = (m->la_pos + 1) % MST_LA;
            s = d * m->gain;
            if (s > 0.89f || s < -0.89f)
                s = s > 0.0f ? 0.89f + 0.11f * fm_tanhf((s - 0.89f) * 9.0f)
                             : -0.89f - 0.11f * fm_tanhf((-s - 0.89f) * 9.0f);
        } else {
            s = fm_clampf(s, -1.0f, 1.0f);
        }
        x[i] = s;
    }
    m->gr_view = grmax > m->gr_view ? grmax : m->gr_view * 0.93f;   /* the meter: peak, falling */
}

/* the compressor, in place; returns the most the gain was reduced, dB. What moves is in locals: a write to xl or xr can't change it */
static __attribute__((noinline)) float comp_part(master_t *m, float *xl, float *xr, int n)
{
    const float hold = m->hold_on ? m->gr_pk : 0.0f, hk = m->hold_on ? 0.002f : 0.0002f;   /* in ~11 ms, out ~110 */
    const float ad = m->a_det, bd = 0.5f * (1.0f - ad), aa = m->a_att, ba = 1.0f - aa, ar = m->a_rel, br = 1.0f - ar, ap = m->a_pump, bp = 1.0f - ap;
    float ms = m->ms, gr = m->gr, want = m->want, pump = m->pump, tgt = m->pump_tgt, hd = m->hold_db, gl = m->g_lin, gs = m->g_step, mix = m->mix_c, grmax = 0.0f;
    int i, cr = m->cr;
    for (i = 0; i < n; i++) {
        const float s = xl[i], sr = xr[i];
        float total;
        /* the level: mean square over ~8 ms, not of each sample. Read sample by sample
         * (|x|), the reduction chased every cycle of a bass note and grabbed each kick within a
         * millisecond: audio-rate gain movement, heard as clicks. A sine reads 3 dB under its peak: the level
         * of one side of a sound panned hard, which is what the middle has to match (master_process_st) */
        /* the louder side's power, at half: a sound in the middle is turned down as one panned hard is, not
         * more (both sides' sum read a centred kick 3 dB hotter, and it came out 2 dB lower and duller) */
        ms = ad * ms + bd * fm_maxf(s * s, sr * sr);
        if (cr == 0) {                                   /* the static curve, every MST_CR samples */
            const float lv = 2.0f * ms;
            glide_knobs(m);
            mix = m->mix_c;
            want = (lv > 1e-12f && m->slope_c > 0.0f) ? gr_of(m, 3.0103f * fm_log2f(lv)) : 0.0f;
        }
        gr = want > gr ? aa * gr + ba * want : ar * gr + br * want;
        if (tgt > pump) {                                /* PUMP: rise to the kick's depth ... */
            pump = ap * pump + bp * tgt;
            if (tgt - pump < 0.05f)
                tgt = 0.0f;                              /* ... then let go: the release swells back */
        } else
            pump = ar * pump;
        total = gr + pump;
        if (hd != hold) {
            hd += (hold - hd) * hk;
            if (fm_fabsf(hold - hd) < 1e-3f)
                hd = hold;
        }
        total = fm_maxf(total, hd);
        if (total > grmax)
            grmax = total;
        if (cr == 0) {                                   /* the gain, linear, ramped over MST_CR samples */
            gs = (m->mk_c * fm_db2lin(-total) - gl) * (1.0f / MST_CR);
            cr = MST_CR;
        }
        cr--;
        gl += gs;
        xl[i] = s + (s * gl - s) * mix;
        xr[i] = sr + (sr * gl - sr) * mix;
    }
    m->ms = fm_flush(ms);
    m->gr = gr;
    m->want = want;
    m->pump = fm_flush(pump);
    m->pump_tgt = tgt;
    m->hold_db = hd;
    m->g_lin = gl;
    m->g_step = gs;
    m->cr = (uint8_t)cr;
    return grmax;
}
/* pi32_down while PUMP rises to the kick's depth, *tg; it lets go from there */
static __attribute__((noinline)) void down_up(float *p, int n, const float *k, float aa, float ar, float *s, float ap, float *tg)
{
    const float bp = 1.0f - ap, hd = s[2];
    float gr = s[0], pump = s[1], pk = s[3], tgt = *tg;
    int i;
    for (; n > 0; n -= 4) {
        const float w = *p, x = k[0] * w, y = k[1] * w;
        for (i = 0; i < 4; i++) {
            float t;
            gr = w > gr ? aa * gr + x : ar * gr + y;
            if (tgt > pump) {
                pump = ap * pump + bp * tgt;
                if (tgt - pump < 0.05f)
                    tgt = 0.0f;
            } else
                pump = ar * pump;
            t = fm_maxf(gr + pump, hd);
            pk = fm_maxf(t, pk);
            if (!i)
                *p++ = t;
        }
    }
    s[0] = gr;
    s[1] = pump;
    s[3] = pk;
    *tg = tgt;
}
/* the compressor where no knob of it glides, in passes over groups of MST_CR samples (hal/pi32_master.h) */
static float comp_even(master_t *m, float *xl, float *xr, int n)
{
    static const float two[10] = {0.0f, 0.0f, 0.5f, 1.534580891e-04f, 1.339993158e-03f, 9.618488972e-03f, 5.550328776e-02f, 2.402264689e-01f,
                                  6.931472057e-01f, 1.0f};
    const float ad = m->a_det, k[2] = {1.0f - m->a_att, 1.0f - m->a_rel};
    float p[16], st[4] = {m->gr, m->pump, m->hold_db, 0.0f}, want = m->want;
    int i;
    for (; n > 0; n -= i, xl += i, xr += i) {
        const int c = n < 64 ? n : 64;
        m->ms = pi32_ms(p, xl, xr, c, m->ms, ad, 0.5f * (1.0f - ad));
        for (i = 0; i < c >> 2; i++) {
            const float lv = 2.0f * p[i];
            p[i] = want = lv > 1e-12f && m->slope_c > 0.0f ? gr_of(m, 3.0103f * fm_log2f(lv)) : 0.0f;
        }
        if (m->pump_tgt > 0.0f)
            down_up(p, c, k, m->a_att, m->a_rel, st, m->a_pump, &m->pump_tgt);
        else
            pi32_down(p, c, k, m->a_att, m->a_rel, st);
        pi32_undb(p, c, two, m->mk_c);
        m->g_lin = pi32_ride(xl, xr, p, c, m->g_lin, m->mix_c, &m->g_step);
        i = c;
    }
    m->ms = fm_flush(m->ms);
    m->gr = st[0];
    m->want = want;
    m->pump = fm_flush(st[1]);
    return st[3];
}
/* the filter, one side; the cutoff glides alike on both */
static __attribute__((noinline)) void filt_part(master_t *m, float *x, int n, float *z1, float *z2, float *pg, float *pa)
{
    const int mode = m->mode;
    const float k = m->k, gt = m->g_t, *end = x + n;
    float g = m->g, a1 = m->a1, ga = g * a1, ic1 = *z1, ic2 = *z2;
    for (; x != end; x++) {
        const float s = *x;
        float v1, v2;
        if (g != gt) {                                   /* the cutoff moving: its coefficient too */
            g += (gt - g) * 0.0078125f;
            if (fm_fabsf(gt - g) < 1e-5f * gt)
                g = gt;
            a1 = 1.0f / (1.0f + g * (g + k));
            ga = g * a1;
        }
        v1 = a1 * ic1 + ga * (s - ic2);
        v2 = ic2 + g * v1;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        *x = mode == 1 ? v2 : mode == 2 ? v1 : s - k * v1 - v2;
    }
    *z1 = fm_flush(ic1);
    *z2 = fm_flush(ic2);
    *pg = g;
    *pa = a1;
}
/* the compressor and the filter, in place */
static float comp_filt(master_t *m, float *xl, float *xr, int n)
{
    const float grmax = !m->comp_on ? 0.0f
        : !(n & 3) && !m->cr && m->hold_db == (m->hold_on ? m->gr_pk : 0.0f) && m->thr_c == m->thr_db && m->slope_c == m->slope &&
          m->mk_c == m->makeup && m->mix_c == m->mix ? comp_even(m, xl, xr, n) : comp_part(m, xl, xr, n);
    if (m->mode & 1 && m->g == m->g_t && !(n & 1)) {
        float z[2] = {m->ic1, m->ic2};
        pi32_svf(xl, n, m->g, m->a1, m->k, m->mode == 3, z);
        m->ic1 = z[0];
        m->ic2 = z[1];
        z[0] = m->ic1r;
        z[1] = m->ic2r;
        pi32_svf(xr, n, m->g, m->a1, m->k, m->mode == 3, z);
        m->ic1r = z[0];
        m->ic2r = z[1];
    } else if (m->mode) {
        float g = m->g, a1 = m->a1;
        int ch;
        for (ch = 0; ch < 2; ch++)
            filt_part(m, ch ? xr : xl, n, ch ? &m->ic1r : &m->ic1, ch ? &m->ic2r : &m->ic2, &g, &a1);
        m->g = g;
        m->a1 = a1;
    } else {                                         /* off, it stands as if the input had been here for ever: coming */
        m->ic1 = m->ic1r = 0.0f;                     /* on, it does not start with a jump */
        m->ic2 = xl[n - 1];
        m->ic2r = xr[n - 1];
    }
    return grmax;
}

X0X_RAM_CALL(comp_filt);

/* what comp_filt moves on */
typedef struct {
    float ms, gr, want, g_lin, g_step, pump, pump_tgt, hold_db, thr_c, slope_c, mk_c, mix_c, g, a1, ic1, ic2, ic1r, ic2r;
    uint8_t cr;
} cf_state_t;

/* the rarer turns of the limiter, out of its loop: a peak over full scale, one over the ceiling's knee, the inverse of a new top level */
static __attribute__((noinline)) float peak_over(float s) { const float y = 1.0f + fm_tanhf(fm_fabsf(s) - 1.0f); return s > 0.0f ? y : -y; }
static __attribute__((noinline)) float knee_over(float s) { const float y = 0.89f + 0.11f * fm_tanhf((fm_fabsf(s) - 0.89f) * 9.0f); return s > 0.0f ? y : -y; }
static __attribute__((noinline)) float inv_top(float a) { return a > 0.8f ? 1.0f / fm_maxf(a, 0.8f) : 0.0f; }   /* (fm1_irq.h: never 1 / 0) */
/* look ahead MST_LA samples: a peak is seen when it enters, the gain eases down over the MST_LA samples it takes to come
 * out, and is held for them. (It used to halve the distance every sample: a step in the waveform, a click on every limited
 * kick.) What has been loud for a while (~60 ms in, ~150 out) lets go slowly, or the bass would shake the gain. One release
 * for both held a loud kick's own body down after its attack: an accented hit came out quieter than a plain one. */
static void limit(master_t *m, float *xl, float *xr, int n)
{
    float env = m->env, inv = m->inv_env, slow = m->env_slow, gain = m->gain;
    int i, pos = m->la_pos, hold = m->hold;
    if (!m->pot[MST_LIMIT]) {
        for (i = 0; i < n; i++) {
            m->la[pos] = xl[i];                      /* (its line runs on, for when LIMIT comes back) */
            m->la_r[pos] = xr[i];
            pos = (pos + 1) & (MST_LA - 1);
            xl[i] = fm_clampf(xl[i], -1.0f, 1.0f);
            xr[i] = fm_clampf(xr[i], -1.0f, 1.0f);
        }
        m->la_pos = pos;
        return;
    }
    while (n > 0) {                                  /* in passes, up to where its line begins again */
        const int c = n < MST_LA - pos ? n : MST_LA - pos;
        float p[MST_LA + 1];
        if (pi32_abs2(p, xl, xr, c) > 1.0f)
            for (i = 0; i < c; i++)
                if (p[i] > 1.0f) {
                    if (fm_fabsf(xl[i]) > 1.0f)
                        xl[i] = peak_over(xl[i]);
                    if (fm_fabsf(xr[i]) > 1.0f)
                        xr[i] = peak_over(xr[i]);
                    p[i] = fm_maxf(fm_fabsf(xl[i]), fm_fabsf(xr[i]));
                }
        for (i = 0; i < c; i++) {
            const float a = p[i];
            float want;
            if (a >= env) {
                env = a;
                hold = MST_LA;
                inv = inv_top(a);
            } else if (hold)
                hold--;
            else if (env > 1.25f * slow) {           /* a short peak: let go in ~11 ms */
                env *= 0.998f;
                inv *= 1.002004008f;                 /* 1 / 0.998 */
            } else {
                env *= 0.99985f;
                inv *= 1.0001500225f;                /* 1 / 0.99985 */
            }
            slow = env > slow ? slow + (env - slow) * 0.0004f : slow * 0.99985f;
            want = env > 0.8f ? 0.8f * inv : 1.0f;
            gain += (want - gain) * (want < gain ? (5.0f / MST_LA) : 0.002f);
            p[i] = gain;
        }
        if (pi32_line(xl, &m->la[pos], p, c) > 0.89f)
            for (i = 0; i < c; i++)
                if (fm_fabsf(xl[i]) > 0.89f)
                    xl[i] = knee_over(xl[i]);
        if (pi32_line(xr, &m->la_r[pos], p, c) > 0.89f)
            for (i = 0; i < c; i++)
                if (fm_fabsf(xr[i]) > 0.89f)
                    xr[i] = knee_over(xr[i]);
        pos = (pos + c) & (MST_LA - 1);
        xl += c;
        xr += c;
        n -= c;
    }
    m->env = env;
    m->inv_env = inv;
    m->env_slow = slow;
    m->gain = gain;
    m->hold = hold;
    m->la_pos = pos;
}

float master_run(master_t *m, float *xl, float *xr, int n, float volume)
{
    const int played = m->seen;
    int i;
    float grmax, vc = m->vol_cur < 0.0f ? volume : m->vol_cur;
    if (n <= 0)
        return 0.0f;
    if (m->dirty && m->seen) {                       /* a knob moved: one sample as it was, too (declick.h) */
        const cf_state_t was = {m->ms, m->gr, m->want, m->g_lin, m->g_step, m->pump, m->pump_tgt, m->hold_db, m->thr_c,
                                m->slope_c, m->mk_c, m->mix_c, m->g, m->a1, m->ic1, m->ic2, m->ic1r, m->ic2r, m->cr};
        float a = xl[0], b = xr[0];
        comp_filt_ram(m, &a, &b, 1);
        m->ms = was.ms; m->gr = was.gr; m->want = was.want; m->g_lin = was.g_lin; m->g_step = was.g_step;
        m->pump = was.pump; m->pump_tgt = was.pump_tgt; m->hold_db = was.hold_db; m->thr_c = was.thr_c;
        m->slope_c = was.slope_c; m->mk_c = was.mk_c; m->mix_c = was.mix_c; m->g = was.g; m->a1 = was.a1;
        m->ic1 = was.ic1; m->ic2 = was.ic2; m->ic1r = was.ic1r; m->ic2r = was.ic2r; m->cr = was.cr;
        take_over(m);
        grmax = comp_filt_ram(m, xl, xr, n);
        dck_hit(&m->dck[0], a, xl[0]);
        dck_hit(&m->dck[1], b, xr[0]);
    } else {
        take_over(m);
        grmax = comp_filt_ram(m, xl, xr, n);
    }
    m->seen = 1;
    dck_run(&m->dck[0], xl, n);
    dck_run(&m->dck[1], xr, n);
    for (i = 0; i < n && vc != volume; i++) {        /* the MASTER knob glides (~10 ms): no zipper */
        vc += (volume - vc) * 0.0022651f;
        if (fm_fabsf(volume - vc) < 1e-5f)
            vc = volume;
        xl[i] *= vc;
        xr[i] *= vc;
    }
    pi32_mulk(xl + i, vc, n - i);
    pi32_mulk(xr + i, vc, n - i);
    limit(m, xl, xr, n);
    if (m->limit != m->pot[MST_LIMIT]) {             /* LIMIT switched: its line's delay came or went */
        m->limit = m->pot[MST_LIMIT];
        if (played) {
            dck_hit(&m->ldck[0], m->last[0], xl[0]);
            dck_hit(&m->ldck[1], m->last[1], xr[0]);
        }
    }
    m->last[0] = xl[n - 1];
    m->last[1] = xr[n - 1];
    dck_run(&m->ldck[0], xl, n);
    dck_run(&m->ldck[1], xr, n);
    m->vol_cur = vc;
    return grmax;
}
void master_meter(master_t *m, float grmax, int n)
{
    if (!m->hold_on)                                 /* how hard it has worked: a peak, falling over ~1 s */
        m->gr_pk = fm_maxf(grmax, fm_flush(m->gr_pk * (1.0f - (float)n * (1.0f / 44100.0f))));
    m->gr_view = grmax > m->gr_view ? grmax : m->gr_view * 0.93f;   /* the meter: peak, falling */
}
void master_process_st(master_t *m, float *l, float *r, int n, float volume)
{
    if (n > 0)
        master_meter(m, master_run(m, l, r, n, volume), n);
}

static void put_num(char *b, float v, int decimals, const char *unit)
{
    int neg = v < 0.0f, n = 0, i;
    char t[16];
    uint32_t scale = decimals ? 10u : 1u, u = (uint32_t)((neg ? -v : v) * (float)scale + 0.5f);
    if (decimals) {
        t[n++] = (char)('0' + u % 10u);
        t[n++] = '.';
        u /= 10u;
    }
    do {
        t[n++] = (char)('0' + u % 10u);
        u /= 10u;
    } while (u);
    i = 0;
    if (neg)
        b[i++] = '-';
    while (n)
        b[i++] = t[--n];
    while (*unit)
        b[i++] = *unit++;
    b[i] = 0;
}

void master_format(const master_t *m, int i, char *b)
{
    int p = m->pot[i];
    switch (i) {
    case MST_THRESH: put_num(b, thresh_db(p), thresh_db(p) > -10.0f ? 1 : 0, "dB"); return;
    case MST_ATTACK: { float t = attack_ms(p); put_num(b, t, t < 10.0f ? 1 : 0, "ms"); return; }
    case MST_RELEASE: put_num(b, release_ms(p), 0, "ms"); return;
    case MST_MAKEUP: put_num(b, makeup_db(p), 1, "dB"); return;
    case MST_PUMP: put_num(b, pump_db(p), 1, "dB"); return;
    case MST_MIX: put_num(b, (float)p * (100.0f / 127.0f), 0, "%"); return;
    case MST_COMP1:
        if (!p) {
            b[0] = 'O'; b[1] = 'F'; b[2] = 'F'; b[3] = 0;
        } else
            put_num(b, (float)p * (100.0f / 127.0f), 0, "%");
        return;
    case MST_DJF: {                                   /* OFF, LP 40, HP 20: how far each way */
        int a = p < 60 ? (60 - p) * 100 / 60 : p > 68 ? (p - 68) * 100 / 59 : 0;
        b[0] = a ? (p < 60 ? 'L' : 'H') : 'O';
        b[1] = a ? 'P' : 'F';
        b[2] = a ? ' ' : 'F';
        b[3] = 0;
        if (a)
            put_num(b + 3, (float)a, 0, "%");
        return;
    }
    case MST_CUTOFF: {
        float fc = 30.0f * fm_exp2f((float)p * (9.23f / 127.0f));
        if (fc >= 1000.0f)
            put_num(b, fc / 1000.0f, 1, "k");
        else
            put_num(b, fc, 0, "Hz");
        return;
    }
    default: {
        const x0x_param_t *d = &MST_P[i];
        if (d->names) {
            const char *s = d->names[p];
            while ((*b = *s++) != 0)
                b++;
        } else
            put_num(b, (float)p, 0, "");
        return;
    }
    }
}

/* after a stop: the gain stays as far down as it lately was, instead of letting go and lifting what rings on */
void master_hold(master_t *m, int on) { m->hold_on = (uint8_t)(on != 0); }
