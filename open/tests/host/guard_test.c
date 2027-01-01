/* SPDX-License-Identifier: GPL-3.0-only */
/* One bad number cannot stay. While all of it plays (both drum machines, both 303s, every kind of insert and return in
 * turn), each float that anything in the engine remembers is spoilt once: by an invalid number, by infinity and by one far
 * beyond any sound. The output never goes past what it plays by itself, it is back at once, as loud as ever, and nothing
 * bad is left anywhere (engine.c, sound_guard).
 *   guard_test [-v] SETUP(0..3) [PART OF]     -v: every place that took over 3 blocks as well; PART OF: 0 4 the first quarter */
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../../firmware/src/app/engine.c"
#include "guard_fields.h"

static int stem_bad;                                  /* a USB channel got a bad number this block */
int plat_cpu2_on(void) { return 1; }                   /* (the second core's jobs run whole, first: the simulator's way, slices too) */
#include "../../host/eq_unit.h"
void plat_eq_wait(void) {}
int plat_cpu2_run(void (*fn)(uint32_t), uint32_t a) { fn(a); return 1; }
int plat_cpu2_wait(void) { return 0; }
void plat_cpu2_mark(void) {}
int plat_cpu2_wait_mark(void) { return 0; }
void plat_cpu2_say(volatile uint32_t *at, uint32_t v) { *at = v; }
int plat_cpu2_take(cpu2_line_t w[2], uint32_t c, uint32_t bit) { const int ok = (w[0].ready | w[1].ready) & bit && !((w[0].mine | w[1].mine) & bit); w[c].mine |= bit; return ok; }
int plat_cpu2_see(const volatile uint32_t *a, const volatile uint32_t *b, uint32_t v) { return *a >= v || *b >= v; }
uint32_t plat_cycles(void) { return 0; }
int plat_midi_in(uint32_t *p) { (void)p; return 0; }
uint32_t plat_master(void) { return 4096; }
void plat_usb_stem(uint32_t ch, uint32_t nc, const float *l, const float *r, float g0, float g1, uint32_t n)
{
    (void)ch, (void)g0, (void)g1;
    stem_bad |= (l && bad(l, l + n)) || (nc > 1 && r && bad(r, r + n));
}
void plat_midi_out(uint32_t p) { (void)p; }
void plat_midi_out_main(uint32_t p) { (void)p; }
int plat_midi_out_room(void) { return 64; }

#define N 256
static pattern_t pat[NPAT];
static song_t sng;
static lane_t lanes[NLANE];
static sound_t snd;
static uint32_t blk;
static float play(void)                               /* a block: its peak */
{
    static int32_t o[2 * N];
    float pk = 0.0f;
    int i;
    if (blk % 10u == 0) {
        for (i = 0; i < 11; i++) {
            engine_drum(0, i, 0.7f);
            engine_drum(1, i, 0.7f);
        }
        engine_bass_on(0, 33, blk % 20u == 0, 0);
        engine_bass_on(1, 40, 0, 0);
    }
    if (blk % 10u == 6u) {
        engine_bass_off(0);
        engine_bass_off(1);
    }
    blk++;
    stem_bad = 0;
    engine_render(o, N);
    for (i = 0; i < 2 * N; i++)
        pk = fmaxf(pk, fabsf((float)o[i] * (1.0f / 4194304.0f)));
    return pk;
}

typedef struct { const char *what; float *p; } place_t;
static place_t pl[30000];
static int npl;
static void add(const char *obj, const char *field, float *p, int n)
{
    static char txt[1 << 21];
    static int at;
    int i;
    for (i = 0; i < n; i++) {
        if (n > 8 && i % (n / 6) != n / 6 / 2)            /* (a few of a long row) */
            continue;
        pl[npl].what = txt + at;
        at += sprintf(txt + at, "%s %s+%d", obj, field, i) + 1;
        pl[npl++].p = p + i;
    }
}
static const char *member(int kind, int model)        /* which of the union's an insert or a slot plays */
{
    if (kind)
        return model <= FXS_PLATE ? "m.plate" : model == FXS_BBD ? "m.bbd" : model <= FXS_TAPE ? "m.echo" : model == FXS_SPRING ? "m.spring"
               : model <= FXS_GATED ? "m.fdn" : "m.ep3";
    return model <= FXI_CLIP ? "m.clip" : model == FXI_FATTEN ? "m.fat" : model <= FXI_LISTEN ? "m.dyn" : model <= FXI_MUFF ? "m.flt"
           : model <= FXI_ONEKNOB ? "m.fx2" : "m.mod";
}
static char nm[64];
static void places(void)
{
    int k, j;
#define F(f, n) add(nm, #f, &(&o->f)[0], n);
#define U(f, n) if (strncmp(#f, "m.", 2) || !strncmp(#f, u, strlen(u))) add(nm, #f, &(&o->f)[0], n);
    for (k = 0; k < NPARTS + NRET + 1; k++) {
        mx_strip_t *o = k < NPARTS ? &mxm->s[k] : k < NPARTS + NRET ? &mxm->ret[k - NPARTS] : &mxm->busb;
        sprintf(nm, "strip %d", k);
        STRIP_F(F)
    }
    { mx_buscomp_t *o = &mxm->bus; strcpy(nm, "bus comp"); BUS_F(F) }
    { master_t *o = &mst; strcpy(nm, "master"); MASTER_F(F) }
    { fxbus_t *o = &fx; strcpy(nm, "fx"); FX_F(F) }
    for (k = 0; k < NSLOTS; k++) {
        fxslot_t *o = &mxm->slot[k];
        const char *u = member(1, o->model);
        sprintf(nm, "slot %d model %d", k, o->model);
        SLOT_F(U)
    }
    for (k = 0; k < NPARTS + 2; k++)
        for (j = 0; j < NINS; j++) {
            fxins_t *o = &mxm->ins[k][j];
            const char *u = member(0, o->pot[FXI_MODEL]);
            sprintf(nm, "insert %d.%d model %d", k, j, o->pot[FXI_MODEL]);
            INS_F(U)
        }
    for (k = 0; k < NBASS; k++) {
        { bass303_t *o = &b303[k]; sprintf(nm, "303 %d", k); B303_F(F) }
        { rb303_t *o = &rb[k]; sprintf(nm, "rb303 %d", k); RB_F(F) }
    }
    for (k = 0; k <= NDRUM; k++) {
        { rbd_voice_t *o = &d909.v[k]; sprintf(nm, "909 voice %d", k); VOICE_F(F) }
        { rbd_voice_t *o = &d808.v[k]; sprintf(nm, "808 voice %d", k); VOICE_F(F) }
    }
    { drum909_t *o = &d909; strcpy(nm, "909"); D909_F(F) }
    { drum808_t *o = &d808; strcpy(nm, "808"); D808_F(F) }
    add("glide", "rg", &mxm->rg[0][0].cur, 2 * NRET * 2);
    add("glide", "rs", &mxm->rs[0][0].cur, 2 * NRET * (NRET + 2));
    add("glide", "bg", &mxm->bg[0].cur, 4);
    add("glide", "bsg", &mxm->bsg[0][0].cur, 2 * NPARTS * 2);
    add("pot", "ret_snd", &mxm->ret_snd[0][0], NRET * (NRET + 1));
    add("pot", "busb_snd", mxm->busb_snd, NPARTS);
    for (k = 0; k < NPARTS; k++)
        for (j = 0; j < GL_N; j++) {
            sprintf(nm, "mix glide %d.%d", k, j);
            add(nm, "", &mix_glide[k][j].cur, 2);
        }
    add("303", "last", bass_last, NBASS);
    add("303", "dck", &bass_dck[0].o, 2 * NBASS);
    add("303", "mg", bass_mg, NBASS);
}

static void set(int t, int v, int i, int x) { snd.v[t][v][i] = (uint8_t)x; }
static void setup(int q)
{
    int p, k, m = 1 + q * 8;
    engine_sound_driven(&snd);
    for (p = 0; p < NPARTS + 2; p++)                  /* every kind of insert over the setups */
        for (k = 0; k < NINS; k++, m++) {
            const int v = p < NPARTS + 1 ? MIX_INS_V + p : MIX_BUSB_INS_V, vv = p == NPARTS ? 2 * MIX_SLOTS : v;
            set(T_MIX, vv, k * FXI_NPOTS + FXI_MODEL, 1 + (m - 1) % (FXI_NMODELS - 1));
            set(T_MIX, vv, k * FXI_NPOTS + FXI_MIX, 110);
        }
    for (p = 0; p < NPARTS; p++) {
        set(T_MIX, p, MX_REV, 60);
        set(T_MIX, p, MX_DLY, 60);
        set(T_MIX, p, MX_SND_C, 60);
        set(T_MIX, p, MX_SND_D, 60);
        set(T_MIX, p, MX_BUSB, 60);
        set(T_MIX, p, MX_DRIVE, 40);
        set(T_MIX, p, MX_DRIVE + MXS_HPF, 1);
        set(T_MIX, p, MX_DRIVE + MXS_LF, 80);
        set(T_MIX, p, MX_DRIVE + MXS_MF, 50);
        set(T_MIX, p, MX_DRIVE + MXS_HF, 80);
        set(T_MIX, p, MX_DRIVE + MXS_COMP, 60);
    }
    for (p = FX_RET_V; p <= FX_BUSB_V; p++) {
        set(T_FX, p, MXS_HPF, 1);
        set(T_FX, p, MXS_LF, 80);
        set(T_FX, p, MXS_MF, 50);
        set(T_FX, p, MXS_HF, 80);
        set(T_FX, p, MXS_COMP, 40);
    }
    for (k = 0; k < NSLOTS; k++)
        set(T_FX, FX_SLOT_V + k, FXS_MODEL, 1 + (2 * q + k) % (FXS_NMODELS - 1));
    set(T_303, 1, BASS_MODEL, 1);
    set(T_FX, 0, FX_DIST, q);
    set(T_FX, 0, FX_DRIVE, 60);
    set(T_FX, 0, FX_COMP, 60);
    set(T_FX, 0, FX_RV_LEVEL, 80);
    set(T_FX, 0, FX_DL_LEVEL, 80);
    set(T_MST, 0, MST_MODE, 1 + q % 2);
    set(T_MST, 0, MST_CUTOFF, 100);
    set(T_MST, 1, MXB_IN, 1);
    set(T_MST, 1, MXB_THRESH, 60);
    if (q == 3)                                       /* what is muted can be bad too, and hides */
        set(T_MIX, 1, MX_MUTE, 1), set(T_MIX, 2, MX_LEVEL, 0);
    engine_init(pat, &sng, lanes, &snd);
    engine_apply_sound(&snd);
}
static int unclean(void)
{
    uint32_t t;
    int b = bad_master() || BAD(&mxm->bus, thr_lin, dck);
    for (t = 0; t < 4u; t++)
        b |= bad_rest(t);
    return b;
}
static const char *now_at = "nothing";
static void crashed(int sig)
{
    printf("FAIL: it crashed or hung (%d) with %s spoilt\n", sig, now_at);
    fflush(stdout);
    _exit(1);
}
int main(int argc, char **argv)
{
    static const float X[4] = {NAN, INFINITY, 1e30f, -1e30f};
    static const char *const XN[4] = {"invalid", "infinite", "1e30", "-1e30"};
    const int v = argc > 1 && !strcmp(argv[1], "-v"), q = argc > 1 + v ? atoi(argv[1 + v]) : 0,
              part = argc > 3 + v ? atoi(argv[2 + v]) : 0, of = argc > 3 + v ? atoi(argv[3 + v]) : 1;
    int i, j, k, x, fails = 0, tries = 0, slowest = 0, stems = 0, clicks = 0, echoes = 0;
    uint32_t found = 0;
    float top = 0.0f, lo = 1e9f, hi = 0.0f, e = 0.0f;
    signal(SIGSEGV, crashed);
    signal(SIGALRM, crashed);
    setup(q);
    for (i = 0; i < 600; i++) {                       /* by itself: its peak, and ten blocks' loudness */
        const float p = play();
        top = fmaxf(top, p);                          /* (from the start on: the master lets the first hits through) */
        if (i < 200)
            continue;
        e += p * p;
        if (i % 10 == 9) {
            lo = fminf(lo, e);
            hi = fmaxf(hi, e);
            e = 0.0f;
        }
    }
    if (part == q) {                                  /* and silence, five minutes of it: nothing grows until it counts as bad */
        static int32_t o[2 * N];
        for (i = 0; i < 51680; i++)
            engine_render(o, N);
    }
    if (engine_sound_restarts() || lo <= 0.0f) {
        printf("FAIL: setup %d started anew by itself, or is silent\n", q);
        return 1;
    }
    for (i = 0; i < 10; i++) {                        /* and what a start in the middle of it lets through (the compressors
                                                       * have not found the level yet) */
        while (blk % 10u != (uint32_t)i)
            play();
        sound_restart();
        for (k = 0; k < 30; k++)
            top = fmaxf(top, play());
    }
    places();
    for (i = part; i < npl; i += of)
        for (x = 0; x < 4; x++) {
            const uint32_t was = engine_sound_restarts();
            int last = -1, sl = -1, stay, over = 0;
            float most = 0.0f;
            while (blk % 10u != (uint32_t)(i + x) % 10u)
                play();
            now_at = pl[i].what;
            alarm(10);
            *pl[i].p = X[x];
            for (k = 0; k < 20 || blk % 10u; k++) {
                const float p = play();
                most = fmaxf(most, p);
                over += !(p < top * 1.2f);            /* (one: a sample already on its way out, held by the limiter) */
                if (engine_sound_restarts() != was && last < 0)
                    last = k;
                if (stem_bad)
                    sl = k;
            }
            for (j = 0;; j++) {
                for (e = 0.0f, k = 0; k < 10; k++) {
                    const float p = play();
                    e += p * p;
                    over += j && !(p < top * 1.2f);
                }
                if (last >= 0 || j == 3 || (over <= 1 && e <= hi * 2.5f))
                    break;
                over = 0;                              /* one block of it went into an echo: that rings out as any does */
                for (k = 0; k < 340; k++)
                    play();
            }
            echoes += j > 0;
            stay = unclean();
            tries++;
            clicks += over;
            found += last >= 0;
            slowest = last > slowest ? last : slowest;
            stems = sl > stems ? sl : stems;
            if (stay || over > 2 || most > 1.01f || e < lo * 0.4f || e > hi * 2.5f || sl > 8 || (v && last > 3)) {
                const int f = stay || over > 2 || most > 1.01f || e < lo * 0.4f || e > hi * 2.5f || sl > 8;
                printf("%s setup %d %s = %s: left %d, peak %.2f of %.2f, then %.2f of %.2f to %.2f, started anew after %d blocks, USB bad for %d\n",
                       f ? "FAIL" : "late", q, pl[i].what, XN[x], stay, (double)most, (double)top, (double)e, (double)lo, (double)hi, last, sl + 1);
                fails += f;
                if (f)
                    setup(q);
            }
        }
    printf("setup %d: %d places, %d tries, started anew %u times, at the latest after %d blocks (%.0f ms); USB bad for %d blocks at most; louder than it plays by itself in %d blocks, never more than two together (%d more rang out in an echo); %d faults\n",
           q, npl, tries, found, slowest, (double)(slowest + 1) * 5.8, stems + 1, clicks, echoes, fails);
    return fails != 0;
}
