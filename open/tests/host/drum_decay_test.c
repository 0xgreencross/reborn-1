/* SPDX-License-Identifier: GPL-3.0-only */
/* DECAY on the drums ReBirth gave none (rbd_decay: the snares, the clap, the cymbals, the 808's toms, rimshot,
 * cowbell and closed hat): it shortens the sound, noise and all, and leaves what is left as loud as it was, with
 * DRIVE up too. And every drum's DECAY gets short at 0 (the 909's closed hat about 1 ms), evenly on the way. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../../firmware/src/dsp/drum808.h"
#include "../../firmware/src/dsp/drum909.h"

#define N (128 * 689)                                     /* 2 s */
static drum909_t d9;
static drum808_t d8;
static float full[N], x[N], z[128];

static int pot(int kit, int v, const char *name)
{
    const int n = kit ? drum808_nparams(v) : drum909_nparams(v);
    int i;
    for (i = 0; i < n; i++)
        if (!strcmp((kit ? drum808_param(v, i) : drum909_param(v, i))->name, name))
            return i;
    return -1;
}

static void hit(int kit, int v, int decay, int drive, float *o)
{
    const char *const dec = !kit && v == DR_CP ? "Tail" : "Decay";
    int n;
    memset(o, 0, N * sizeof *o);
    if (kit) {
        drum808_init(&d8);
        drum808_set(&d8, v, pot(1, v, dec), decay);
        drum808_set(&d8, v, pot(1, v, "Drive"), drive);
        drum808_trigger(&d8, v, 1.0f);
    } else {
        drum909_init(&d9);
        drum909_set(&d9, v, pot(0, v, dec), decay);
        drum909_set(&d9, v, pot(0, v, "Drive"), drive);
        drum909_trigger(&d9, v, 1.0f);
    }
    for (n = 0; n < N; n += 128)
        if (kit)
            drum808_render(&d8, o + n, z, z, 128);
        else
            drum909_render(&d9, o + n, z, z, 128);
}

/* the last sample over 1/100 of the undamped hit's peak */
static int length(const float *o, float peak)
{
    int i;
    for (i = N; i > 0 && fabsf(o[i - 1]) < 0.01f * peak; i--)
        ;
    return i;
}

int main(void)
{
    static const int T[][2] = {{0, DR_SD}, {0, DR_CP}, {0, DR_CR}, {0, DR_RD}, {1, D8_SD}, {1, D8_LT}, {1, D8_RS},
                               {1, D8_CP}, {1, D8_CB}, {1, D8_CH}};
    static const int DEC[] = {112, 96, 80, 64, 48, 32, 16, 0};
    int k, j, i, drive, fails = 0;
    for (k = 0; k < (int)(sizeof T / sizeof T[0]); k++)
        for (drive = 0; drive <= 80; drive += 80) {
            float peak = 0.0f;
            int was, first;
            hit(T[k][0], T[k][1], 127, drive, full);
            for (i = 0; i < N; i++)
                peak = fmaxf(peak, fabsf(full[i]));
            first = was = length(full, peak);
            printf("%s %2d drive %2d: ms", T[k][0] ? "808" : "909", T[k][1], drive);
            for (j = 0; j < (int)(sizeof DEC / sizeof DEC[0]); j++) {
                int len, same = 0;
                hit(T[k][0], T[k][1], DEC[j], drive, x);
                len = length(x, peak);
                while (same < N && x[same] == full[same])
                    same++;
                printf(" %d", len * 10 / 441);
                /* never longer; as it was for over a third of what is left (down to a 1.5 ms block) */
                if (len > was || same + 128 < len / 3 || (DEC[j] <= 48 && first > 882 && len > first * 2 / 3)) {
                    printf(" FAIL (decay %d: %d, was %d, the same for %d)", DEC[j], len, was, same);
                    fails++;
                }
                was = len;
            }
            puts("");
        }
    {   /* down to 0: the most ms each may last there, and no step on the way longer than the one before it */
        static const int L[][3] = {{0, DR_CH, 2}, {1, D8_CH, 2}, {0, DR_OH, 6}, {1, D8_OH, 6}, {0, DR_BD, 32},
                                   {0, DR_LT, 32}, {0, DR_MT, 32}, {0, DR_HT, 32}, {1, D8_BD, 32}, {0, DR_SD, 12},
                                   {0, DR_CP, 12}, {0, DR_CR, 15}, {0, DR_RD, 15}, {1, D8_CY, 15}, {1, D8_SD, 12},
                                   {1, D8_LT, 20}, {1, D8_RS, 5}, {1, D8_CP, 12}, {1, D8_CB, 12}};
        for (k = 0; k < (int)(sizeof L / sizeof L[0]); k++) {
            float peak = 0.0f;
            int was = N, len = 0, distinct = 0, bad = 0;
            hit(L[k][0], L[k][1], 127, 0, full);
            for (i = 0; i < N; i++)
                peak = fmaxf(peak, fabsf(full[i]));
            for (j = 127; j >= 0; j--) {
                hit(L[k][0], L[k][1], j, 0, x);
                len = length(x, peak);
                bad += len > was + 44;                     /* (a ms: where a wave's last crest falls) */
                distinct += len != was;
                was = len;
            }
            bad += len > L[k][2] * 441 / 10 || len < 20;
            printf("%s %2d at 0: %.1f ms, %d lengths%s\n", L[k][0] ? "808" : "909", L[k][1], (double)len / 44.1, distinct,
                   bad ? " FAIL" : "");
            fails += bad;
        }
    }
    printf(fails ? "drum decay: %d FAILED\n" : "drum decay: ok\n", fails);
    return fails != 0;
}
