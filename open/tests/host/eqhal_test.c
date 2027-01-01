/* SPDX-License-Identifier: GPL-3.0-only */
/* The filter unit's driver (hal/fm1_eq.h) against a unit made here from what an FM-1 answered (measure-03270d7, 2026-12-31): the same registers,
 * the same form of what a filter remembers. Whole and in pieces, one side and two, beside the other core's run, and a unit that never ends. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../../firmware/src/dsp/mixer.h"
static uint32_t C[8], R[64], now;
#ifndef EQ_CORES                                          /* (eqcores_test.c: two threads) */
#define EQ_CORES
#define EQ_TAKE(l) (*(l) ? 0 : (*(l) = 1))
#define EQ_SYNC() ((void)0)
#define EQ_TICK 5u
#endif
static int slow, stuck, left, runs;
static EQ_CORES int core;
static float *mem;                                         /* the buffers' place: the registers hold 32 bits */
static uint32_t fm1_ticks(void) { return now += EQ_TICK; }
/* its memory: m in 36 bits, e in 8 */
static double state(uint32_t h, uint32_t lo)
{
    int64_t m = (int64_t)((uint64_t)(h & 15u) << 32 | lo);
    int e = (int)(h >> 4 & 255u);
    if (m >> 35)
        m -= (int64_t)1 << 36;
    if (e > 127)
        e -= 256;
    if (m && ((m < 0 ? -m - 1 : m) >> 34) != 1) {
        printf("FAIL: a state its unit wouldn't have written: %x %08x\n", h, lo);
        exit(1);
    }
    return ldexp((double)m, e - 32);
}
static uint32_t put(double v, uint32_t *lo)
{
    int e;
    int64_t m;
    if (v == 0.0) {
        *lo = 0;
        return 0;
    }
    m = (int64_t)floor(ldexp(frexp(v, &e), 35));
    e -= 3;
    if (m == -((int64_t)1 << 34)) {
        m *= 2;
        e--;
    }
    *lo = (uint32_t)m;
    return ((uint32_t)e & 255u) << 4 | ((uint32_t)(m >> 32) & 15u);
}
static float f(uint32_t u) { float x; memcpy(&x, &u, 4); return x; }
/* every number it calculates has that 8-bit exponent: something smaller than 2^-126 comes back enormous (what silent measuring builds showed on an
 * FM-1, measure-85e236a and measure-12dc8b9: none in some 43,000 rounds with the hiss) */
static int ran_over;
static double w8(double v)
{
    if (v == 0.0 || fabs(v) >= 0x1p-126)
        return v;
    ran_over++;
    return ldexp(v, 256);
}
static void unit(void)
{
    const int nq = (int)(C[0] >> 16 & 63u) + 1, n = (int)C[6] + 1;
    float *in = mem + C[4] / 4, *out = mem + C[5] / 4;
    double z1[8], z2[8];
    int i, k;
    for (k = 0; k < nq; k++) {
        z1[k] = state(R[8 * k + 7] >> 16, R[8 * k + 6]);
        z2[k] = state(R[8 * k + 7] & 0xFFFFu, R[8 * k + 5]);
    }
    for (i = 0; i < n; i++) {
        double v = in[i];
        for (k = 0; k < nq; k++) {
            const double w = w8(f(R[8 * k]) * v), y = w8(w + z1[k]);
            z1[k] = w8(w8((double)f(R[8 * k + 4]) * w) + w8((double)f(R[8 * k + 3]) * y) + z2[k]);
            z2[k] = w8(w8((double)f(R[8 * k + 2]) * w) + w8((double)f(R[8 * k + 1]) * y));
            v = y;
        }
        out[i] = (float)v;
    }
    for (k = 0; k < nq; k++) {
        uint32_t a, b, h = put(z1[k], &a) << 16;
        h |= put(z2[k], &b);
        R[8 * k + 7] = h;
        R[8 * k + 6] = a;
        R[8 * k + 5] = b;
    }
    runs++;
}
static uint32_t *con(int i)
{
    if (i == 0 && (C[0] & 3u) == 3u && !(C[0] >> 31) && !stuck && --left <= 0) {
        unit();
        C[0] |= 1u << 31;
    }
    if (i == 0 && !(C[0] & 1u))
        left = slow;
    return &C[i];
}
#define FM1_EQ_C(i) (*con(i))
#define FM1_EQ_R(i) (R[i])
#define FM1_EQ_SYNC() EQ_SYNC()
#define FM1_EQ_ADDR(p) ((uint32_t)((uintptr_t)(p) - (uintptr_t)mem))
static uint32_t fm1_eq_core(void) { return (uint32_t)core; }
static int fm1_eq_take(volatile uint8_t *l) { return EQ_TAKE(l); }
#include "../../firmware/hal/fm1_eq.h"

static float rnd(void) { return (float)rand() / (float)RAND_MAX * 2.0f - 1.0f; }
static mx_bq_t q[4];
static mx_bqs_t z[2][4], zr[2][4];
static mx_eqjob_t job(int o, int n, int sides, int nq)
{
    mx_eqjob_t j;
    int s, k;
    memset(&j, 0, sizeof j);
    j.n = (uint16_t)n;
    j.nq = (uint8_t)nq;
    j.sides = (uint8_t)sides;
    for (k = 0; k < nq; k++)
        j.q[k] = &q[k];
    for (s = 0; s < sides; s++) {
        j.x[s] = mem + 2048 * s + o;
        for (k = 0; k < nq; k++)
            j.z[s][k] = &z[s][k];
    }
    return j;
}
/* one side in double from start to end, with the filters' numbers as the unit takes them (b1 and b2 by b0) */
static void fine(float *x, int n, int nq, const mx_bqs_t *z0)
{
    int i, k;
    double z1[4], z2[4];
    for (k = 0; k < nq; k++) {
        z1[k] = z0[k].z1;
        z2[k] = z0[k].z2;
    }
    for (i = 0; i < n; i++) {
        double v = x[i];
        for (k = 0; k < nq; k++) {
            const double y = q[k].b0 * v + z1[k];
            z1[k] = (double)(float)(q[k].b1 / q[k].b0) * q[k].b0 * v - q[k].a1 * y + z2[k];
            z2[k] = (double)(float)(q[k].b2 / q[k].b0) * q[k].b0 * v - q[k].a2 * y;
            v = y;
        }
        x[i] = (float)v;
    }
}
static volatile uint32_t told;                            /* what another core would be waiting for */
static double worst;
static int check(const char *what, const float *ref, int n, int sides)
{
    int s, i;
    double w = 0.0, top = 1.0;
    for (s = 0; s < sides; s++)
        for (i = 0; i < n; i++)
        {
            w = fmax(w, fabs((double)mem[2048 * s + i] - ref[2048 * s + i]));
            top = fmax(top, fabs((double)ref[2048 * s + i]));
        }
    w /= top;                                              /* (what a filter remembers is rounded once a run) */
    worst = fmax(worst, w);
    if (w > 1e-5) {
        printf("FAIL: %s: %g away\n", what, w);
        return 1;
    }
    return 0;
}
int main(void)
{
    static float in[4096], ref[4096];
    int t, i, s, k, rc = 0, dead[2] = {0, 0}, over[2] = {0, 0};
    mem = malloc(4 * 4096);
    for (t = 0; t < 400 && !rc; t++) {
        const int nq = 1 + rand() % 4, sides = 1 + rand() % 2;
        const float hz[4] = {40.0f, 100.0f, 700.0f, 9000.0f};
        mx_eqjob_t a, b;
        for (k = 0; k < 4; k++)
            if (k == 0)
                mx_bq_highpass(&q[k], hz[k], 0.7071f);
            else
                mx_bq_peak_m(&q[k], hz[k], 0.8f, 15.0f * rnd());
        for (i = 0; i < 4096; i++)
            in[i] = rnd() * (t % 7 == 3 ? 1e-12f : t % 7 == 5 ? 0.0f : 1.0f);
        for (s = 0; s < 2; s++)
            for (k = 0; k < 4; k++) {
                z[s][k].z1 = t % 5 ? 0.0f : t % 2 ? -0.25f : rnd();       /* (-2^-2: the one the unit writes in another way) */
                z[s][k].z2 = t % 5 ? 0.0f : 0.1f * rnd();
                zr[s][k] = z[s][k];
            }
        memcpy(ref, in, sizeof ref);
        for (s = 0; s < sides; s++)
            fine(ref + 2048 * s, 1024, nq, zr[s]);
        memcpy(mem, in, 4 * 4096);
        slow = 1 + rand() % 9;
        runs = 0;
        core = t & 1;
        if (t % 3 == 0) {                                  /* the other core has it first */
            mx_eqjob_t o = job(1024, 512, 2, 2);
            mx_bqs_t oz[2][2] = {{{0, 0}, {0, 0}}, {{0, 0}, {0, 0}}};
            for (s = 0; s < 2; s++)
                for (k = 0; k < 2; k++)
                    o.z[s][k] = &oz[s][k];
            core ^= 1;
            fm1_eq_start(&o);
            core ^= 1;
            a = job(0, 512, sides, nq);
            fm1_eq_start(&a);
            if (fm1_eq_at == (uint32_t)core + 1u) {
                puts("FAIL: it took a unit that was the other core's");
                return 1;
            }
            for (i = 0; i < 200; i++) {
                fm1_eq_poll();
                core ^= 1;
            }
            fm1_eq_wait();
            memcpy(mem + 1024, in + 1024, 4 * 1024);
            memcpy(mem + 3072, in + 3072, 4 * 1024);
        } else {
            a = job(0, 512, sides, nq);
            fm1_eq_start(&a);
            fm1_eq_wait();
        }
        b = job(512, 512, sides, nq);
        told = 0;
        b.say = &told;
        b.v = 3;
        fm1_eq_start(&b);
        for (i = 0; i < rand() % 40; i++) {
            fm1_eq_poll();
            if ((told != 0) != !fm1_eq_own[core].j) {
                puts("FAIL: it tells too early, or not at all");
                return 1;
            }
        }
        fm1_eq_wait();
        if (told != 3) {
            puts("FAIL: it doesn't tell");
            return 1;
        }
        rc |= check(t % 3 ? "in two halves" : "beside the other core", ref, 1024, sides);
        if (fm1_eq_lock || fm1_eq_own[0].j || fm1_eq_own[1].j || fm1_eq_dead) {
            puts("FAIL: something is left over");
            rc = 1;
        }
    }
    for (t = 0; t < 40 && !rc; t++) {                      /* a sound that dies away to nothing, and its last bits: bare, and with the hiss */
        const int hiss = t & 1, nq = 1 + (t >> 1) % 4;
        const float hz[4] = {40.0f, 100.0f, 700.0f, 9000.0f};
        float top = 0.0f, a0 = 1.0f;
        int bad = 0;
        for (k = 0; k < 4; k++)
            if (k == 0)
                mx_bq_highpass(&q[k], hz[k], 0.7071f);
            else
                mx_bq_peak_m(&q[k], hz[k], 0.8f, 15.0f * rnd());
        memset(z, 0, sizeof z);
        ran_over = 0;
        core = 0;
        slow = 1;
        for (i = 0; i < 400; i++) {
            mx_eqjob_t a = job(0, 256, 2, nq);
            for (s = 0; s < 2; s++)
                for (k = 0; k < 256; k++) {
                    mem[2048 * s + k] = i < 300 ? a0 * rnd() : 0.0f;
                    a0 *= 0.9985f;
                }
            if (hiss)
                mx_eq_hiss(&a);
            fm1_eq_start(&a);
            fm1_eq_wait();
            for (s = 0; s < 2; s++)
                for (k = 0; k < 256; k++)
                    if (!(fabsf(mem[2048 * s + k]) < 1e6f))
                        bad++;
                    else if (i > 390)
                        top = fmaxf(top, fabsf(mem[2048 * s + k]));
        }
        if (hiss ? bad || ran_over || top > 1e-14f : !ran_over) {
            printf("FAIL: a dying sound %s the hiss: %d bad samples, ran over %d times, %g left\n", hiss ? "with" : "without", bad, ran_over, top);
            rc = 1;
        }
        dead[hiss] += bad;
        over[hiss] += ran_over;
    }
    printf("a dying sound: without the hiss %d bad samples (%d numbers ran over), with it %d (%d)\n", dead[0], over[0], dead[1], over[1]);
    {   /* a unit that never ends: this job's other side and the next jobs by our own loops, and never the unit again */
        mx_eqjob_t a = job(0, 512, 2, 4);
        memcpy(ref, mem, 4 * 4096);
        for (s = 0; s < 2; s++)
            for (k = 0; k < 4; k++)
                zr[s][k] = z[s][k];
        for (k = 0; k < 4; k++)
            mx_bq_run(&q[k], &zr[1][k], ref + 2048, 512);
        stuck = 1;
        core = 0;
        told = 0;
        a.say = &told;
        a.v = 4;
        fm1_eq_start(&a);
        fm1_eq_wait();
        if (told != 4 || !fm1_eq_dead || fm1_eq_start(&a) || memcmp(ref + 2048, mem + 2048, 4 * 512)) {
            puts("FAIL: a unit that doesn't end");
            rc = 1;
        }
    }
    printf("filter unit: at most %.2g away from a far finer calculation\n", worst);
    return rc;
}
