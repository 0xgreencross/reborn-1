/* SPDX-License-Identifier: GPL-3.0-only */
/* Turning a knob does not click. A low, nearly pure tone (the 808's long kick; a 303 with its filter closed) plays
 * through the whole engine, and one knob is turned by a detent, by a fast turn's eight and between its ends. What a
 * jump in the wave is made of is far over the tone: the third difference of the output finds it, and it is
 * compared with the same sound where the knob does not move. Printed: the size of a step that would sound the same,
 * in dB under the tone.
 *   click_test [-v] [-DB] [GROUP]     -v: every knob; GROUP: master fx mix bus ret slot ins drum bass sends */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../firmware/src/app/engine.h"
#include "../../firmware/src/app/plat.h"
#include "../../firmware/src/dsp/master.h"
#include "../../firmware/src/dsp/fxbus.h"
#include "../../firmware/src/dsp/fxslot.h"
#include "../../firmware/src/dsp/fxins.h"
#include "../../firmware/src/dsp/bass303.h"

/* the platform engine.c needs (nothing plays here) */
int plat_cpu2_on(void) { return 0; }
int plat_cpu2_run(void (*fn)(uint32_t), uint32_t a) { (void)fn; (void)a; return 0; }
int plat_cpu2_wait(void) { return 0; }
void plat_cpu2_mark(void) {}
void plat_cpu2_say(volatile uint32_t *at, uint32_t v) { *at = v; }
int plat_cpu2_take(cpu2_line_t w[2], uint32_t c, uint32_t bit) { const int ok = (w[0].ready | w[1].ready) & bit && !((w[0].mine | w[1].mine) & bit); w[c].mine |= bit; return ok; }
int plat_cpu2_see(const volatile uint32_t *a, const volatile uint32_t *b, uint32_t v) { return *a >= v || *b >= v; }
int plat_cpu2_wait_mark(void) { return 0; }
int plat_eq_start(const void *job) { (void)job; return 0; }
void plat_eq_wait(void) {}
uint32_t plat_cycles(void) { return 0; }
int plat_midi_in(uint32_t *p) { (void)p; return 0; }
uint32_t plat_master(void) { return 4096; }
void plat_usb_stem(uint32_t ch, uint32_t nc, const float *l, const float *r, float g0, float g1, uint32_t n)
{
    (void)ch, (void)nc, (void)l, (void)r, (void)g0, (void)g1, (void)n;
}
void plat_midi_out(uint32_t p) { (void)p; }
void plat_midi_out_main(uint32_t p) { (void)p; }
int plat_midi_out_room(void) { return 64; }


#define PRE 80                                        /* blocks before the turn, 0.23 s */
static int POST = 60;                                      /* and after it, 0.12 s: what is looked at */
static pattern_t pat[NPAT];
static song_t song;
static lane_t lanes[NLANE];
static sound_t base;
static int src;                                       /* what plays: 0 the 808's kick, 1 the 909's, 2 a 303 */
static float peak_x;
#define LEN (128 * 300)
static float wave[3][LEN];                            /* the output after the turn: a kept, b kept, a to b */
static int keep = -1;                                 /* which of them this run writes */

/* the largest third difference after the turn from a to b (a == b: none), as a step's size */
static float run(int t, int v, int i, int a, int b)
{
    static int32_t o[256];
    static float h[4];
    float worst = 0.0f;
    int k, j;
    sound_t s = base;
    if (t >= 0)
        s.v[t][v][i] = (uint8_t)a;
    engine_init(pat, &song, lanes, &s);
    engine_apply_sound(&s);
    for (k = 0; k < 8; k++)
        engine_render(o, 128);
    if (src == 2)
        engine_bass_on(0, 33, 0, 0);
    else
        engine_drum(src == 0, 0, 0.7f);
    peak_x = 0.0f;
    for (k = 0; k < PRE + POST; k++) {
        if (k == PRE && a != b) {
            s.v[t][v][i] = (uint8_t)b;
            engine_put(&s, t, v, i);
        }
        engine_render(o, 128);
        for (j = 0; j < 128; j++) {
            float x = (float)o[2 * j] * (1.0f / 4194304.0f), d;
            if (keep >= 0 && k >= PRE)
                wave[keep][(k - PRE) * 128 + j] = x;
            h[3] = h[2]; h[2] = h[1]; h[1] = h[0]; h[0] = x;
            d = fabsf(h[0] - 3.0f * h[1] + 3.0f * h[2] - h[3]) * (1.0f / 3.0f);
            if (k >= PRE && d > worst)
                worst = d;
            if (k >= PRE && fabsf(x) > peak_x)
                peak_x = fabsf(x);
        }
    }
    return worst;
}
/* under a sound that is rough itself (a reverb's tail) the wave's own steps hide the turn's. So: what the turn changed
 * (the turned sound less the one before), and what of it is rougher than all that differs between the two settings */
static float rough(int x, int y)
{
    float w = 0.0f;
    int k;
    for (k = 3; k < POST * 128; k++) {
#define E(I) (wave[x][I] - wave[y][I])
        float d = fabsf(E(k) - 3.0f * E(k - 1) + 3.0f * E(k - 2) - E(k - 3)) * (1.0f / 3.0f);
        if (d > w)
            w = d;
    }
    return w;
}
static float hidden(void)
{
    const float both = rough(1, 0), of_a = rough(2, 0), of_b = rough(2, 1);
    return fminf(of_a, of_b) - both;
}
static float db(float x) { return 20.0f * log10f(x + 1e-7f); }
static int verbose, fails, knobs;
static float limit = -47.0f, jump = -38.0f;           /* a turn; a jump between the ends, a switch */
/* the knob gets there: turned from end to end in silence, the next hit is as loud as had it always been there, dB off */
static float hit_power(int t, int v, int i, int a, int b)
{
    static int32_t o[256];
    float e = 0.0f;
    sound_t s = base;
    int k, j;
    s.v[t][v][i] = (uint8_t)a;
    engine_init(pat, &song, lanes, &s);
    engine_apply_sound(&s);
    for (k = 0; k < 8; k++)
        engine_render(o, 128);
    if (src == 2) engine_bass_on(0, 33, 0, 0); else engine_drum(src == 0, 0, 0.7f);
    for (k = 0; k < 40; k++)
        engine_render(o, 128);
    if (src == 2) engine_bass_off(0);
    s.v[t][v][i] = (uint8_t)b;
    engine_put(&s, t, v, i);
    for (k = 0; k < 1700; k++)
        engine_render(o, 128);
    if (src == 2) engine_bass_on(0, 33, 0, 0); else engine_drum(src == 0, 0, 0.7f);
    for (k = 0; k < 40; k++) {
        engine_render(o, 128);
        for (j = 0; j < 128; j++)
            e += (float)o[2 * j] * (1.0f / 4194304.0f) * ((float)o[2 * j] * (1.0f / 4194304.0f));
    }
    return 10.0f * log10f(e + 1e-6f);
}
static float arrives(int t, int v, int i, int m)
{
    if (t != T_MIX && t != T_MST && t != T_808 && t != T_909)
        return 0.0f;                                    /* (an echo or a tail of the first hit is still there) */
    return fmaxf(fabsf(hit_power(t, v, i, 0, m) - hit_power(t, v, i, m, m)),
                 fabsf(hit_power(t, v, i, m, 0) - hit_power(t, v, i, 0, 0)));
}
static void knob(const char *ctx, int t, int v, int i)
{
    const x0x_param_t *d = engine_param(t, v, i);
    float w = -200.0f, full = -200.0f, st0 = 0.0f, off;
    int bad, sweep;
    int fa = 0, fb = 0, wa = 0, wb = 0, m, k;
    static const int DD[3] = {1, 8, 127};
    if (!d || !d->max || d->name[0] == '-')
        return;
    m = d->max;
    knobs++;
    sweep = !strcmp(d->name, "TIME") || !strcmp(d->name, "DELAY") || !strcmp(d->name, "DlTime") || !strcmp(d->name, "CUTOFF") || !strcmp(d->name, "BITS") || !strcmp(d->name, "OFFSET");
    for (k = 0; k < 3; k++) {
        int A[14], n = 0, q, step = DD[k];
        if (step > m)
            continue;
        if (step == 127) { A[n++] = 0; }
        else for (q = 0; q < 6; q++) A[n++] = m < 6 ? (q < m ? q : 0) : (int)((int[]){0, 20, 56, 63, 90, 118})[q] * m / 127;
        for (q = 0; q < n; q++) {
            int dir;
            for (dir = 0; dir < 2; dir++) {
                int a = A[q], b = a + step, x;
                float s0, s1, mv, r, pk, rest;
                if (b > m) b = m;
                if (a == b) continue;
                if (dir) { x = a; a = b; b = x; }
                keep = 0; s0 = run(t, v, i, a, a); pk = peak_x;
                keep = 1; s1 = run(t, v, i, b, b); pk = fmaxf(pk, peak_x);
                keep = 2; mv = run(t, v, i, a, b); pk = fmaxf(pk, peak_x);
                keep = -1;
                r = pk < 1e-3f ? -200.0f : db((mv - fmaxf(s0, s1)) > 0 ? (mv - fmaxf(s0, s1)) / pk : 0.0f);
                rest = db(fmaxf(s0, s1) / fmaxf(pk, 1e-6f));
                if (r < rest + 1.0f)
                    r = -150.0f;                       /* (the sound itself is rougher than that) */
                if (pk >= 1e-3f && !sweep && hidden() > 0.0f)
                    r = fmaxf(r, db(0.5f * hidden() / pk));   /* (half: the rough sound covers some of it) */
                if (step == 127 || d->names) { if (r > full) { full = r; fa = a; fb = b; } continue; }   /* a jump: a lock, a switch */
                if (r > w) { w = r; wa = a; wb = b; st0 = rest; }
            }
        }
    }
    bad = (w > limit && strcmp(d->name, "OFFSET") && strcmp(ctx, "BITS")) || (full > jump && !sweep && st0 < -14.0f);        /* (a tape that jumps speed, a filter flung open: heard, and meant; a bit crusher is steps anyway) */
    off = !strcmp(ctx, "TREMOLO") || !strcmp(ctx, "PHASER") ? 0.0f : arrives(t, v, i, m);   /* (they free-run) */
    if (off > 1.0f) {
        printf("NOT THERE %s %s: %.1f dB away\n", ctx, d->name, (double)off);
        bad = 1;
    }
    if (bad) fails++;
    if (verbose || bad)
        printf("%-5s %-9s %-8s %-10s turn %6.1f dB (%3d -> %3d, at rest %6.1f), jump %6.1f dB (%d -> %d)\n", bad ? "CLICK" : "ok", ctx, engine_voice_name(t, v) ? engine_voice_name(t, v) : "", d->name, (double)w, wa, wb, (double)st0, (double)full, fa, fb);
    fflush(stdout);
}
/* a mute is at once: what sounds is gone 10 ms after it, and neither that nor taking it back clicks */
static void mutes(const char *what, uint32_t part, uint32_t track)
{
    static int32_t o[256];
    float h[4] = {0}, step = 0.0f, pk = 0.0f, left = 0.0f, back = 0.0f;
    int k, j;
    engine_init(pat, &song, lanes, &base);
    engine_apply_sound(&base);
    for (k = 0; k < 8; k++) engine_render(o, 128);
    if (src == 2) engine_bass_on(0, 33, 0, 0); else engine_drum(src == 0, 0, 0.7f);
    for (k = 0; k < 60; k++) {
        if (k == 20) { seq.mute |= part; seq.vmute |= track; }
        if (k == 40) { seq.mute &= ~part; seq.vmute &= ~track; }
        engine_render(o, 128);
        for (j = 0; j < 128; j++) {
            float x = (float)o[2 * j] * (1.0f / 4194304.0f), d;
            h[3] = h[2]; h[2] = h[1]; h[1] = h[0]; h[0] = x;
            d = fabsf(h[0] - 3.0f * h[1] + 3.0f * h[2] - h[3]) * (1.0f / 3.0f);
            if (k >= 20 && d > step) step = d;
            if (k < 20 && fabsf(x) > pk) pk = fabsf(x);
            if (k >= 24 && k < 40 && fabsf(x) > left) left = fabsf(x);
            if (k >= 44 && fabsf(x) > back) back = fabsf(x);
        }
    }
    knobs++;
    j = db(step / pk) > limit || db(left / pk) > -80.0f || db(back / pk) < -30.0f;
    fails += j;
    if (j || verbose)
        printf("%-5s mute %s: %.1f dB left after 10 ms, back at %.1f dB, a step of %.1f dB\n", j ? "CLICK" : "ok", what, (double)db(left / pk), (double)db(back / pk), (double)db(step / pk));
}
static void all(const char *ctx, int t, int v)
{
    int i;
    for (i = 0; i < engine_nparams(t, v); i++) knob(ctx, t, v, i);
}
#define S(T, V, I, X) (base.v[T][V][I] = (uint8_t)(X))
static void fresh(int what)
{
    engine_sound_defaults(&base);
    src = what;
    S(T_808, 0, 2, 127);
    S(T_909, 0, 2, 127);
    S(T_303, 0, BASS303_CUTOFF, 10);
    S(T_303, 0, BASS303_RESO, 0);
    S(T_303, 0, BASS303_ENVMOD, 0);
}
int main(int c, char **a)
{
    int k, m;
    const char *only = 0;
    for (k = 1; k < c; k++)
        if (!strcmp(a[k], "-v")) verbose = 1;
        else if (a[k][0] == '-') limit = (float)atof(a[k]);
        else only = a[k];
#define DO(N) (!only || !strcmp(only, N))
    if (DO("master")) { fresh(0); all("master", T_MST, 0); S(T_MST, 0, MST_COMP1, 90); master_comp1_pots(90, &base.v[T_MST][0][MST_THRESH], &base.v[T_MST][0][MST_RATIO], &base.v[T_MST][0][MST_MAKEUP]); all("comp on", T_MST, 0);
        fresh(0); S(T_MST, 0, MST_MODE, 1); S(T_MST, 0, MST_CUTOFF, 70); all("filter", T_MST, 0); }
    if (DO("fx")) { fresh(0); for (k = 0; k < 2; k++) all("fx", T_FX, k); S(T_MIX, 1, MX_REV, 90); for (k = 0; k < 2; k++) all("rev", T_FX, k);
        fresh(1); S(T_MIX, 0, MX_REV, 127); for (k = FX_RV_DECAY; k <= FX_RV_LEVEL; k++) knob("rev loud", T_FX, 0, k);
        fresh(0); S(T_MIX, 1, MX_REV, 0); S(T_MIX, 1, MX_DLY, 90); for (k = 0; k < 2; k++) all("dly", T_FX, k); S(T_FX, 0, FX_DL_TYPE, 1); for (k = 0; k < 2; k++) all("tape", T_FX, k);
        fresh(0); S(T_FX, 0, FX_DRIVE, 70); for (m = 1; m < 8; m++) { S(T_FX, 0, FX_DIST, m); knob("dist", T_FX, 0, FX_DRIVE); } knob("dist", T_FX, 0, FX_DIST); }
    if (DO("mix")) { fresh(0); all("808", T_MIX, 1); S(T_MIX, 1, MX_LF, 100); S(T_MIX, 1, MX_HF, 100); S(T_MIX, 1, MX_COMP, 80); S(T_MIX, 1, MX_DRIVE, 60); all("808 on", T_MIX, 1);
        fresh(1); all("909", T_MIX, 0); fresh(2); all("303", T_MIX, 2); S(T_MIX, 2, MX_LF, 100); S(T_MIX, 2, MX_COMP, 80); all("303 on", T_MIX, 2); }
    if (DO("bus")) { fresh(0); all("bus off", T_MST, 1); S(T_MST, 1, MXB_IN, 1); S(T_MST, 1, MXB_THRESH, 90); all("bus on", T_MST, 1); S(T_MST, 1, MXB_MODE, 1); all("bus full", T_MST, 1); }
    if (DO("ret")) { fresh(0); S(T_MIX, 1, MX_REV, 90); S(T_MIX, 1, MX_DLY, 90); all("ret", T_FX, FX_RET_V); all("ret", T_FX, FX_RET_V + 1); S(T_MIX, 1, MX_BUSB, 100); all("busb", T_FX, FX_BUSB_V); }
    if (DO("slot")) for (m = 0; m < FXS_NMODELS; m++) { char n[16]; int i; fresh(0); S(T_MIX, 1, MX_SND_C, 100); S(T_FX, 2, FXS_MODEL, m); for (i = 2; i < FXS_NPOTS; i++) S(T_FX, 2, i, fxslot_param(m, i)->def); snprintf(n, 16, "%s", fxslot_param(0, 0)->names[m]); if (!m) knob(n, T_FX, 2, 0); else all(n, T_FX, 2); knob(n, T_MIX, 1, MX_SND_C); }
    if (DO("ins")) for (m = 0; m < FXI_NMODELS; m++) { char n[16]; int i; fresh(0); S(T_MIX, MIX_INS_V + 1, FXI_MODEL, m); for (i = 1; i < FXI_NPOTS; i++) if (fxins_param(m, i)) S(T_MIX, MIX_INS_V + 1, i, fxins_param(m, i)->def); snprintf(n, 16, "%s", fxins_param(0, 0)->names[m]); base.v[0][11][15] = 0; for (i = m ? 1 : 0; i < (m ? FXI_NPOTS : 1); i++) knob(n, T_MIX, MIX_INS_V + 1, i); }
    if (DO("sends")) { POST = 260;                          /* (a send turned up is heard an echo later) */
        for (k = 0; k < 2; k++) { fresh(k); for (m = 0; m < engine_nparams(k ? T_909 : T_808, 0); m++) { const char *n = engine_param(k ? T_909 : T_808, 0, m)->name; if (!strcmp(n, "Dly") || !strcmp(n, "Rev")) knob("BD sends", k ? T_909 : T_808, 0, m); }
            knob("part send", T_MIX, !k, MX_DLY); knob("part send", T_MIX, !k, MX_REV); }
        POST = 60; }
    if (DO("mute")) { fresh(0); mutes("808", seq_part_mask(1), 0); mutes("808 BD", 0, 1u << NDRUM); fresh(1); mutes("909", seq_part_mask(0), 0); mutes("909 BD", 0, 1u);
        fresh(2); mutes("303 A", seq_part_mask(2), 0); S(T_303, 0, BASS_MODEL, 1); mutes("303 A X0X", seq_part_mask(2), 0); }
    if (DO("drum")) { fresh(0); all("808 BD", T_808, 0); all("808 kit", T_808, 11); fresh(1); all("909 BD", T_909, 0); all("909 kit", T_909, 11); }
    if (DO("bass")) { fresh(2); all("RB-1", T_303, 0); S(T_303, 0, BASS303_DRIVE, 60); all("RB-1 drv", T_303, 0); S(T_303, 0, BASS_MODEL, 1); all("RB-2", T_303, 0); }
    printf("clicks: %d of %d knobs over %.0f dB\n", fails, knobs, (double)limit);
    return fails != 0;
}
