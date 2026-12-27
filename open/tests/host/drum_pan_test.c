/* SPDX-License-Identifier: GPL-3.0-only */
/* Drum voice pans (X0X): every voice centred, drum909_render_st / drum808_render_st give both sides
 * exactly the mono render's dry (and the same sends); a voice panned hard left leaves the right empty. The kicks
 * and the toms have no pan: alone, whatever their pots, both sides are the same samples. And the snares' Decay
 * takes the noise's top end down with the drum. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "drum909.h"
#include "drum808.h"

#define N 256
static int fails;
static void check(int ok, const char *what)
{
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    fails += !ok;
}
static drum909_t a9, b9;
static drum808_t a8, b8;

static int has_pan(const x0x_param_t *(*param)(int, int), int n, int v)
{
    int i;
    for (i = 0; i < n; i++)
        if (!strcmp(param(v, i)->name, "Pan"))
            return 1;
    return 0;
}

/* the energy over about 5 kHz (a third difference) from 60 ms on of a snare with its Decay at `dec` */
static double top(int kit, int dec)
{
    static float o[N * 40], z[N], q[N];
    double e = 0.0;
    int b, i;
    memset(o, 0, sizeof o);
    drum909_init(&a9);
    drum808_init(&a8);
    drum909_set(&a9, DR_SD, 3, dec);
    drum808_set(&a8, D8_SD, 4, dec);
    if (kit)
        drum808_trigger(&a8, D8_SD, 1.0f);
    else
        drum909_trigger(&a9, DR_SD, 1.0f);
    for (b = 0; b < 40; b++)
        if (kit)
            drum808_render(&a8, o + b * N, z, q, N);
        else
            drum909_render(&a9, o + b * N, z, q, N);
    for (i = 2646; i < N * 40; i++) {
        double h = (double)o[i] - 3.0 * (double)o[i - 1] + 3.0 * (double)o[i - 2] - (double)o[i - 3];
        e += h * h;
    }
    return 10.0 * log10(e + 1e-12);
}

int main(void)
{
    static float d[N], r[N], y[N], l[N], rr[N], r2[N], y2[N];
    int b, i, v, same = 1, quiet = 1, loud = 0;
    drum909_init(&a9);
    drum909_init(&b9);
    for (b = 0; b < 300; b++) {
        if (b % 25 == 0)
            for (v = 0; v < DR_NUM; v++) {
                drum909_trigger(&a9, v, 1.0f);
                drum909_trigger(&b9, v, 1.0f);
            }
        memset(d, 0, sizeof d); memset(r, 0, sizeof r); memset(y, 0, sizeof y);
        memset(l, 0, sizeof l); memset(rr, 0, sizeof rr); memset(r2, 0, sizeof r2); memset(y2, 0, sizeof y2);
        drum909_render(&a9, d, r, y, N);
        drum909_render_st(&b9, l, rr, r2, y2, N);
        same &= !memcmp(d, l, sizeof d) && !memcmp(d, rr, sizeof d) && !memcmp(r, r2, sizeof r) && !memcmp(y, y2, sizeof y);
    }
    check(same, "909: every voice centred: stereo == mono, bit for bit");
    drum808_init(&a8);
    drum808_init(&b8);
    same = 1;
    for (b = 0; b < 300; b++) {
        if (b % 25 == 0)
            for (v = 0; v < D8_NUM; v++) {
                drum808_trigger(&a8, v, 1.0f);
                drum808_trigger(&b8, v, 1.0f);
            }
        memset(d, 0, sizeof d); memset(r, 0, sizeof r); memset(y, 0, sizeof y);
        memset(l, 0, sizeof l); memset(rr, 0, sizeof rr); memset(r2, 0, sizeof r2); memset(y2, 0, sizeof y2);
        drum808_render(&a8, d, r, y, N);
        drum808_render_st(&b8, l, rr, r2, y2, N);
        same &= !memcmp(d, l, sizeof d) && !memcmp(d, rr, sizeof d) && !memcmp(r, r2, sizeof r) && !memcmp(y, y2, sizeof y);
    }
    check(same, "808: every track centred: stereo == mono, bit for bit");
    /* hard left: the snare (909) and the clap (808), the right stays empty */
    drum909_init(&b9);
    drum909_set(&b9, DR_SD, drum909_nparams(DR_SD) - 1, 0);
    drum808_init(&b8);
    drum808_set(&b8, D8_CP, drum808_nparams(D8_CP) - 1, 0);
    drum909_pan_settle(&b9);                         /* as the engine does while the kit is silent */
    drum808_pan_settle(&b8);
    for (b = 0; b < 40; b++) {
        if (b == 0) {
            drum909_trigger(&b9, DR_SD, 1.0f);
            drum808_trigger(&b8, D8_CP, 1.0f);
        }
        memset(l, 0, sizeof l); memset(rr, 0, sizeof rr); memset(r2, 0, sizeof r2); memset(y2, 0, sizeof y2);
        drum909_render_st(&b9, l, rr, r2, y2, N);
        drum808_render_st(&b8, l, rr, r2, y2, N);
        for (i = 0; i < N; i++) {
            quiet &= rr[i] == 0.0f;
            loud |= l[i] > 0.01f || l[i] < -0.01f;
        }
    }
    check(quiet && loud, "pan hard left: all on the left, nothing on the right");
    drum909_init(&b9);                               /* the mixer's PAN, hard left: over the voices that have one */
    drum808_init(&b8);
    drum909_kit_pan(&b9, 0);
    drum808_kit_pan(&b8, 0);
    drum909_pan_settle(&b9);
    drum808_pan_settle(&b8);
    drum909_trigger(&b9, DR_SD, 1.0f);
    drum808_trigger(&b8, D8_CP, 1.0f);
    for (quiet = 1, loud = 0, b = 0; b < 40; b++) {
        memset(l, 0, sizeof l); memset(rr, 0, sizeof rr);
        drum909_render_st(&b9, l, rr, r2, y2, N);
        drum808_render_st(&b8, l, rr, r2, y2, N);
        for (i = 0; i < N; i++) {
            quiet &= rr[i] == 0.0f;
            loud |= fabsf(l[i]) > 0.01f;
        }
    }
    check(quiet && loud, "the kit's pan hard left: its snare and clap all on the left");
    for (i = 0; i < 2; i++) {                        /* the kicks and the toms: tracks 0, 2, 3, 4 of both */
        static const int LOW[4] = {0, 2, 3, 4};
        int k, p, mono = 1, pans = 0, heard = 0;
        for (k = 0; k < 4; k++) {
            v = LOW[k];
            pans += i ? has_pan(drum808_param, drum808_nparams(v), v) : has_pan(drum909_param, drum909_nparams(v), v);
            drum909_init(&b9);
            drum808_init(&b8);
            drum909_kit_pan(&b9, 0);                 /* nor does the mixer's PAN move them */
            drum808_kit_pan(&b8, 0);
            for (p = 0; p < 12; p++) {               /* every pot at an end in turn */
                if (i) {
                    drum808_set(&b8, v, p, p & 1 ? 127 : 0);
                    drum808_set(&b8, v, 0, 100);
                    drum808_trigger(&b8, v, 1.0f);
                } else {
                    drum909_set(&b9, v, p, p & 1 ? 127 : 0);
                    drum909_set(&b9, v, v ? 2 : 3, 100);
                    drum909_trigger(&b9, v, 1.0f);
                }
                for (b = 0; b < 10; b++) {
                    int j;
                    memset(l, 0, sizeof l); memset(rr, 0, sizeof rr);
                    if (i)
                        drum808_render_st(&b8, l, rr, r2, y2, N);
                    else
                        drum909_render_st(&b9, l, rr, r2, y2, N);
                    mono &= !memcmp(l, rr, sizeof l);
                    for (j = 0; j < N; j++)
                        heard |= fabsf(l[j]) > 0.1f;
                }
            }
        }
        check(!pans && mono && heard, i ? "808: the kick and the toms have no Pan, left == right whatever their pots"
                                        : "909: the kick and the toms have no Pan, left == right whatever their pots");
        printf("       snare over 5 kHz after 60 ms: Decay 127 %.1f dB, 60 %.1f, 20 %.1f\n", top(i, 127), top(i, 60), top(i, 20));
        check(top(i, 60) < top(i, 127) - 6.0 && top(i, 20) < top(i, 60) - 6.0,
              i ? "808: the snare's Decay takes its noise down" : "909: the snare's Decay takes its noise down");
    }
    printf(fails ? "drum pan: %d FAILED\n" : "drum pan: ok\n", fails);
    return fails != 0;
}
