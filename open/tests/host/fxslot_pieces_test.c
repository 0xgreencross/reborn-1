/* SPDX-License-Identifier: GPL-3.0-only */
/* Every model of a send slot, a stretch played whole against the same in pieces of 64 (the slices): the same to the bit, whatever the stretches'
 * lengths and whenever a knob moves. */
#include <stdio.h>
#include <string.h>
#include "fxslot.h"
static uint32_t seed = 1;
static uint32_t dice(uint32_t n) { return ((seed = seed * 1664525u + 1013904223u) >> 8) % n; }
int main(void)
{
    static fxslot_t s[2];
    static int16_t mem[2][44100];
    static float in[256], o[4][256];
    int m, r, t, i, k, bad = 0;
    for (m = FXS_OFF + 1; m < FXS_NMODELS; m++)
        for (r = 0; r < 6; r++) {
            memset(s, 0, sizeof s);
            memset(mem, 0, sizeof mem);
            for (k = 0; k < 2; k++) {
                fxslot_init(&s[k]);
                fxslot_set(&s[k], FXS_MODEL, m);
                fxslot_attach(&s[k], mem[k], 44100);
            }
            for (t = 0; t < 500; t++) {
                const int n = dice(4) ? 256 : 1 + (int)dice(256);
                if (!dice(r < 3 ? 40 : 6)) {
                    const int p = FXS_LEVEL + (int)dice(5), v = (int)dice(128);
                    fxslot_set(&s[0], p, v);
                    fxslot_set(&s[1], p, v);
                }
                for (i = 0; i < n; i++)
                    in[i] = t % 100 < 60 ? ((float)dice(2001) - 1000.0f) * 0.0005f : 0.0f;
                memset(o, 0, sizeof o);
                fxslot_process_on(&s[0], in, o[0], o[1], n, 0);
                for (i = 0; i < n; i += 64)
                    fxslot_process_on(&s[1], in + i, o[2] + i, o[3] + i, n - i < 64 ? n - i : 64, n - i > 64);
                if (memcmp(o[0], o[2], sizeof o[0]) || memcmp(o[1], o[3], sizeof o[1])) {
                    printf("FAIL: model %d, run %d: stretch %d (%d samples) differs in pieces\n", m, r, t, n);
                    bad++;
                    break;
                }
            }
        }
    printf("a send slot whole and in pieces: %d of %d runs differ\n", bad, 6 * (FXS_NMODELS - 1));
    return bad != 0;
}
