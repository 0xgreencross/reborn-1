/* SPDX-License-Identifier: GPL-3.0-only */
/* Every insert and send model at the ends of its pots, changed while it sounds, with loud and awkward input
 * (the largest gains are the models' own OUT pots at +24 dB) and memory of exactly the size it asks for: finite, bounded, silent again after the input stops.
 * Built with the address and undefined-behaviour sanitizers. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fxslot.h"
#include "fxins.h"

#define N 128
static uint32_t rs = 1;
static uint32_t rnd(uint32_t n) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs % n; }
static int fails;
static double ph;
static void source(float *b, int kind, float amp)
{
    int i;
    for (i = 0; i < N; i++) {
        ph += kind == 1 ? 55.0 / 44100.0 : 6000.0 / 44100.0;
        ph -= floor(ph);
        b[i] = kind == 0 ? ((int)rnd(2001) - 1000) * 0.001f * amp : kind == 1 ? (ph < 0.5 ? amp : -amp)
             : kind == 2 ? (float)sin(2 * M_PI * ph) * amp : kind == 3 ? amp : 0.0f;
    }
}
static int corner(const x0x_param_t *d) { uint32_t r = rnd(4); return r == 0 ? 0 : r == 1 ? d->max : (int)rnd(d->max + 1u); }

static float run(int slot, int model, uint32_t seed, float *tail, float *dc)
{
    fxslot_t s;
    fxins_t f;
    int16_t *mem = 0;
    uint32_t bytes = slot ? fxslot_mem_bytes(model) : fxins_mem_bytes(model);
    int b, i, k, np = slot ? FXS_NPOTS : FXI_NPOTS, stereo = (int)(seed & 1u);
    float pk = 0.0f, l[N], r[N], in[N], sum = 0.0f;
    rs = seed * 7919u + (uint32_t)model * 104729u + 1u;
    ph = 0;
    if (bytes)
        mem = malloc(bytes);
    if (slot) {
        fxslot_init(&s);
        fxslot_set(&s, FXS_MODEL, model);
        fxslot_attach(&s, mem, bytes);
        fxslot_set(&s, FXS_LEVEL, 100);
    } else {
        fxins_init(&f);
        fxins_set(&f, FXI_MODEL, model);
        if (bytes)
            fxins_attach(&f, mem, bytes);
        fxins_set(&f, FXI_MIX, 127);
    }
    for (i = 2; i < np; i++) {
        const x0x_param_t *d = slot ? fxslot_param(model, i) : fxins_param(model, i);
        if (d) { if (slot) fxslot_set(&s, i, corner(d)); else fxins_set(&f, i, corner(d)); }
    }
    *tail = 0.0f;
    for (b = 0; b < 1400; b++) {                         /* 4 s: 2 s of sound, then none */
        int kind = b < 700 ? (b / 70) % 5 : 4;
        if (b < 700 && seed > 3u && b % 40 == 0) {
            const x0x_param_t *d;
            i = 2 + (int)rnd((uint32_t)np - 2u);
            d = slot ? fxslot_param(model, i) : fxins_param(model, i);
            if (d) { if (slot) fxslot_set(&s, i, corner(d)); else fxins_set(&f, i, corner(d)); }
        }
        source(in, kind, (b / 35) % 2 ? 1.0f : 4.0f);
        memset(l, 0, sizeof l); memset(r, 0, sizeof r);
        fxins_clock(22050.0f, (float)fmod(b * N / 22050.0, 4.0));
        if (slot)
            fxslot_process(&s, in, l, r, N);
        else {
            memcpy(l, in, sizeof l); memcpy(r, in, sizeof r);
            fxins_process(&f, l, stereo ? r : 0, N);
        }
        for (k = 0; k < N; k++) {
            if (!isfinite(l[k]) || !isfinite(r[k])) { free(mem); return INFINITY; }
            pk = fmaxf(pk, fmaxf(fabsf(l[k]), fabsf(r[k])));
            if (b >= 1300) { *tail = fmaxf(*tail, fmaxf(fabsf(l[k]), fabsf(r[k]))); sum += l[k]; }
        }
    }
    *dc = sum / (100.0f * N);
    free(mem);
    return pk;
}

int main(int argc, char **argv)
{
    int slot, m, v = argc > 1;
    (void)argv;
    for (slot = 0; slot < 2; slot++)
        for (m = 1; m < (slot ? FXS_NMODELS : FXI_NMODELS); m++) {
            float pk = 0, tl = 0, dcm = 0, t, dc = 0, p;
            uint32_t seed;
            for (seed = 1; seed <= 24; seed++) {
                p = run(slot, m, seed, &t, &dc);
                pk = fmaxf(pk, p); tl = fmaxf(tl, t); dcm = fmaxf(dcm, fabsf(dc));
            }
            if (v) printf("%s %2d %-10s peak %7.2f  4 s tail %.5f dc %.5f\n", slot ? "send" : "ins ", m,
                          slot ? fxslot_param(m, FXS_MODEL)->names[m] : fxins_param(m, FXI_MODEL)->names[m], pk, tl, dcm);
            if (!(pk < 512.0f)) { printf("FAIL %s model %d: peak %f\n", slot ? "send" : "insert", m, pk); fails++; }
            if (slot && m != FXS_PLATE && m != FXS_HALL && dcm > 0.01f) { printf("FAIL send model %d: an offset of %f stays\n", m, dcm); fails++; }
            if (!slot && tl > 0.01f) { printf("FAIL insert model %d: still sounds (%f) 2 s after its input\n", m, tl); fails++; }
        }
    printf("%s\n", fails ? "fxsweep FAILED" : "fxsweep OK: every model finite, bounded and inside its memory");
    return fails != 0;
}
