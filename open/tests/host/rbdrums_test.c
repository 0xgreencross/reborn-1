/* SPDX-License-Identifier: GPL-3.0-only */
/* The drum kits against OpenRB-338's, a sound and a setting at a time (run_rbdrums.sh).
 *   lengths           the samples' lengths
 *   samples           the samples as this device decodes them, int16
 *   script N          scenario N for tools/rb_drums_orb_dump.rs ("808" or "909" first)
 *   golden            a hash of the samples and of every scenario as this device plays them
 *   compare N FILE    render it here, null it against FILE (OpenRB-338's f32) */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "drum808.h"
#include "drum909.h"
/* ATTACK was turned round after the golden renders were made: a pot of theirs is given as its turned one, as a saved project's is */
static int turned(int kit808, int voice, int i, int val)
{
    const int att = kit808 ? (voice == D8_BD && i == 4) || (voice == D8_CP && i == 3)
                           : (voice == DR_BD && i == 1) || (voice >= DR_LT && voice <= DR_HT && i == 3);
    return att ? rbd_attack_turn(val) : val;
}


typedef struct { int voice, note, p[3], orb[3], sw; } snd_t;   /* our pots (-1: none) and ReBirth's bytes */
static const snd_t S8[] = {
    {D8_BD, 36, {0, 1, 2}, {3, 4, 5}, 0},     {D8_SD, 38, {0, 1, 2}, {6, 7, 8}, 0},
    {D8_LT, 43, {0, 1, -1}, {9, 10, 0}, 0},   {D8_LT, 64, {0, 1, -1}, {9, 10, 0}, 4},
    {D8_MT, 47, {0, 1, -1}, {12, 13, 0}, 0},  {D8_MT, 63, {0, 1, -1}, {12, 13, 0}, 4},
    {D8_HT, 50, {0, 1, -1}, {15, 16, 0}, 0},  {D8_HT, 62, {0, 1, -1}, {15, 16, 0}, 4},
    {D8_RS, 37, {0, -1, -1}, {18, 0, 0}, 0},  {D8_RS, 75, {0, -1, -1}, {18, 0, 0}, 4},
    {D8_CP, 39, {0, -1, -1}, {20, 0, 0}, 0},  {D8_CP, 70, {0, -1, -1}, {20, 0, 0}, 5},
    {D8_CB, 56, {0, -1, -1}, {22, 0, 0}, 0},  {D8_CY, 49, {0, 8, 1}, {23, 24, 25}, 0},
    {D8_OH, 46, {0, 1, -1}, {26, 27, 0}, 0},  {D8_CH, 42, {0, -1, -1}, {28, 0, 0}, 0}};
static const snd_t S9[] = {
    {DR_BD, 36, {3, 0, 1}, {3, 4, 5}, 0},     {DR_BD, 36, {3, 2, 1}, {3, 6, 5}, 0},
    {DR_SD, 38, {4, 0, 1}, {7, 8, 9}, 0},     {DR_SD, 38, {4, 2, 1}, {7, 10, 9}, 0},
    {DR_LT, 43, {2, 0, 1}, {11, 12, 13}, 0},  {DR_MT, 47, {2, 0, 1}, {14, 15, 16}, 0},
    {DR_HT, 50, {2, 0, 1}, {17, 18, 19}, 0},  {DR_RS, 37, {0, -1, -1}, {21, 0, 0}, 0},
    {DR_CP, 39, {0, -1, -1}, {22, 0, 0}, 0},  {DR_CH, 42, {1, 0, -1}, {20, 23, 0}, 0},
    {DR_OH, 46, {1, 0, -1}, {20, 24, 0}, 0},  {DR_CR, 49, {1, 0, -1}, {25, 26, 0}, 0},
    {DR_RD, 51, {1, 0, -1}, {27, 28, 0}, 0}};
#define N8 (int)(sizeof S8 / sizeof S8[0])
#define N9 (int)(sizeof S9 / sizeof S9[0])
#define SETS 8
static const int V[SETS][3] = {{100, 64, 64}, {100, 0, 0}, {100, 127, 127}, {127, 100, 30},
                               {60, 40, 110}, {90, 20, 80}, {110, 80, 16}, {70, 112, 50}};
/* hits: at which block, and accented or not. Enough of them to hear the voices taking turns */
static const int HIT[4][2] = {{0, 0}, {70, 1}, {150, 0}, {260, 1}};
#define BLOCKS 1500

static drum808_t d8;
static drum909_t d9;

int main(int argc, char **argv)
{
    static float y[BLOCKS * 64], ref[BLOCKS * 64], z[64];
    const char *cmd = argc > 1 ? argv[1] : "";
    int i, k, h, b;
    if (!strcmp(cmd, "count")) {
        printf("%d\n", (N8 + N9) * SETS + 2);
        return 0;
    }
    if (!strcmp(cmd, "lengths") || !strcmp(cmd, "samples")) {
        for (i = 0; i < RB_NSMP; i++) {
            static int16_t s[1 << 18];
            rbs_dec_t d;
            int n = rbd_sample(i, &d);
            if (cmd[0] == 'l') {
                printf("%d ", n);
                continue;
            }
            for (k = 0; k < n; k += RBS_MAX)
                rbd_sample_read(&d, s + k, n - k < RBS_MAX ? n - k : RBS_MAX);
            fwrite(s, 2, (size_t)n, stdout);
        }
        return 0;
    }
    if (argc < 3 && strcmp(cmd, "golden"))
        return 2;
    if (!strcmp(cmd, "golden")) {
        uint64_t f = 0xCBF29CE484222325ull;
        for (i = 0; i < RB_NSMP; i++) {
            int16_t s[RBS_MAX];
            rbs_dec_t d;
            int n = rbd_sample(i, &d), m;
            for (k = 0; k < n; k += m) {
                m = n - k < RBS_MAX ? n - k : RBS_MAX;
                rbd_sample_read(&d, s, m);
                for (h = 0; h < m; h++)
                    f = (f ^ (uint16_t)s[h]) * 0x100000001B3ull;
            }
        }
        printf("samples %016llx\n", (unsigned long long)f);
    }
    for (int all = !strcmp(cmd, "golden"), c = all ? 0 : atoi(argv[2]), end = all ? (N8 + N9) * SETS + 2 : c + 1; c < end; c++) {
        const int n = c, hats = n - (N8 + N9) * SETS;   /* the last two: open hat, then closed */
        const int kit = hats >= 0 ? hats : n / SETS >= N8, set = hats >= 0 ? 0 : n % SETS;
        const snd_t *s = hats >= 0 ? (kit ? &S9[10] : &S8[14]) : kit ? &S9[n / SETS - N8] : &S8[n / SETS];
        const int script = !strcmp(cmd, "script");
        drum808_init(&d8);
        drum909_init(&d9);
        if (s->sw)
            drum808_set(&d8, s->voice, s->sw - 1, 1);
        for (k = 0; k < 3; k++)
            if (s->p[k] >= 0) {
                if (script)
                    printf("P %d %d\n", s->orb[k], V[set][k]);
                else if (kit)
                    drum909_set(&d9, s->voice, s->p[k], turned(0, s->voice, s->p[k], V[set][k]));
                else
                    drum808_set(&d8, s->voice, s->p[k], turned(1, s->voice, s->p[k], V[set][k]));
            }
        for (b = h = 0; b < BLOCKS; b++) {
            if (h < 4 && HIT[h][0] == b) {
                const int acc = HIT[h][1], closed = hats >= 0 && (h & 1);
                if (script)
                    printf("ON %d %d\n", closed ? 42 : s->note, acc ? 105 : 40);
                else if (kit)
                    drum909_trigger(&d9, closed ? DR_CH : s->voice, acc ? 1.0f : D9_VEL_NORMAL);
                else
                    drum808_trigger(&d8, closed ? D8_CH : s->voice, acc ? 1.0f : D8_VEL_NORMAL);
                h++;
            }
            if (script)
                puts("R 1");
            else if (kit)
                drum909_render(&d9, y + b * 64, z, z, 64);
            else
                drum808_render(&d8, y + b * 64, z, z, 64);
        }
        if (all) {
            uint64_t f = 0xCBF29CE484222325ull;
            memset(z, 0, sizeof z);
            for (i = 0; i < BLOCKS * 64; i++) {
                uint32_t u;
                memcpy(&u, &y[i], 4);
                f = (f ^ u) * 0x100000001B3ull;
            }
            printf("%d %016llx\n", n, (unsigned long long)f);
            memset(y, 0, sizeof y);
        } else if (!script) {
            FILE *f = fopen(argv[3], "rb");
            double xy = 0.0, xx = 0.0, e = 0.0, g, db;
            if (!f || fread(ref, 4, BLOCKS * 64, f) != BLOCKS * 64)
                return 2;
            for (i = 0; i < BLOCKS * 64; i++) {
                xy += (double)y[i] * ref[i];
                xx += (double)ref[i] * ref[i];
            }
            g = xy / xx;
            for (i = 0; i < BLOCKS * 64; i++) {
                double d = y[i] - g * ref[i];
                e += d * d;
            }
            db = 10.0 * log10(e / (g * g * xx) + 1e-30);
            printf("%s %-2d note %d set %d: gain %.7g, null %.1f dB\n", kit ? "909" : "808", s->voice, s->note, set, g, db);
            return db > -60.0;
        }
    }
    return 0;
}
