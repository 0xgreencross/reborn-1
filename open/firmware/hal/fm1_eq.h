/* SPDX-License-Identifier: GPL-3.0-only */
/* The chip's own filter unit (JL_EQ): up to four biquads in a row over a buffer, in place, while the cores go on with something else.
 * Measured on an FM-1 (2026-12-31): about 40 clocks a filter and sample, both cores work beside it at their full pace, and it is finer than
 * our own loops: it keeps about 35 bits inside and rounds once, at the end. It has one set of filters, so what they remember goes in and
 * comes out with every run; fm1_eq_at says whose run it is.
 * Each core has at most one job at a time. It starts it (fm1_eq_start), looks at the unit now and then (fm1_eq_poll: whichever core's side has
 * ended, it begins what is next, its own or the other's) and waits for its job's end (fm1_eq_wait). A run that doesn't end in time is the unit's last until the next
 * power-on: the rest of that job, and every job after it, is played by our own loops. */
#pragma once
#include <stdint.h>
#include "../src/dsp/mixer.h"
#ifdef __clang__
#define FM1_EQ_SMALL __attribute__((noinline, minsize))
#else
#define FM1_EQ_SMALL __attribute__((noinline))
#endif
#ifndef FM1_EQ_C                                          /* (tests/host/eqhal_test.c has a unit of its own) */
#define FM1_EQ_C(i) (*(volatile uint32_t *)(0x1E000u + 4u * (uint32_t)(i)))
#define FM1_EQ_R(i) (*(volatile uint32_t *)(0x1E800u + 4u * (uint32_t)(i)))
#define FM1_EQ_ADDR(p) ((uint32_t)(uintptr_t)(p))
#define FM1_EQ_SYNC() __asm__ volatile("csync" ::: "memory")
static inline uint32_t fm1_eq_core(void) { uint32_t c; __asm__ volatile("%0 = cnum" : "=r"(c)); return c & 1u; }
/* 1: it was free and is this core's now */
static inline int fm1_eq_take(volatile uint8_t *l)
{
    int got = 0;
    __asm__ volatile("csync\n\ttestset b[%1]\n\tifeq goto 1f\n\t%0 = 1\n1:\n\tcsync" : "+r"(got) : "r"(l) : "memory");
    return got;
}
#endif
#define FM1_EQ_LIMIT 24000u                               /* 1 ms of the 24 MHz timer; two whole blocks of both cores take 0.5 */
typedef union { float f; uint32_t u; } fm1_eq_u;
static struct { const mx_eqjob_t *volatile j; volatile uint8_t side; } fm1_eq_own[2];
__attribute__((section(".noinit.eq"))) static uint32_t fm1_eq_more[64];                          /* for filters beyond the unit's own memory: none of ours, but it is told a place */
static volatile uint8_t fm1_eq_lock;                      /* a core is at the unit's registers and what is below */
static volatile uint8_t fm1_eq_at;                        /* whose job is in the unit, 1 + the core; 0: none */
volatile uint8_t fm1_eq_dead;                             /* 1: it didn't finish once */
static volatile uint8_t fm1_eq_runs;                      /* runs that ended (plat_bbox) */

/* what a filter remembers, as the unit keeps it: 36 bits with their sign and an exponent, the value m / 2^32 * 2^e. lo: the lower 32 bits; the
 * half word: the exponent's 8 bits above the upper 4 */
FM1_EQ_SMALL static uint32_t fm1_eq_out(float v, uint32_t *lo)
{
    fm1_eq_u b;
    uint32_t m, e, l;
    b.f = v;
    e = b.u >> 23 & 255u;
    if (e < 8u) {
        *lo = 0;
        return 0;
    }
    m = (b.u & 0x7FFFFFu) | 0x800000u;
    if (!(b.u >> 31)) {
        *lo = m << 11;
        return ((e - 129u) & 255u) << 4 | m >> 21;
    }
    if (m == 0x800000u)                                   /* (-1 has no form with its top bits unlike: the next number to it) */
        m++;
    l = 0u - (m << 11);
    *lo = l;
    return ((e - 129u) & 255u) << 4 | ((~(m >> 21) + (l == 0u)) & 15u);
}
FM1_EQ_SMALL static float fm1_eq_in(uint32_t hi, uint32_t lo)
{
    fm1_eq_u b;
    const int32_t e = (int32_t)(hi << 20) >> 24, m = (int32_t)((hi << 28) | lo >> 4);
    if (!m || e < -90)
        return 0.0f;
    b.u = (uint32_t)(e - 28 + 127) << 23;
    return (float)m * b.f;
}
FM1_EQ_SMALL static void fm1_eq_go(const mx_eqjob_t *j, int side)
{
    int k;
    FM1_EQ_C(0) = 0;
    for (k = 0; k < j->nq; k++) {
        const mx_bq_t *q = j->q[k];
        const mx_bqs_t *z = j->z[side][k];
        fm1_eq_u c[5];
        uint32_t l1, l2, h;
        c[0].f = q->b0;
        c[1].f = -q->a2;
        c[2].f = q->b2 / q->b0;
        c[3].f = -q->a1;
        c[4].f = q->b1 / q->b0;
        h = fm1_eq_out(z->z1, &l1) << 16;
        h |= fm1_eq_out(z->z2, &l2);
        FM1_EQ_R(8 * k) = c[0].u;
        FM1_EQ_R(8 * k + 1) = c[1].u;
        FM1_EQ_R(8 * k + 2) = c[2].u;
        FM1_EQ_R(8 * k + 3) = c[3].u;
        FM1_EQ_R(8 * k + 4) = c[4].u;
        FM1_EQ_R(8 * k + 5) = l2;
        FM1_EQ_R(8 * k + 6) = l1;
        FM1_EQ_R(8 * k + 7) = h;
    }
    FM1_EQ_SYNC();
    FM1_EQ_C(0) = 2u << 4 | 2u << 6 | (uint32_t)(j->nq - 1) << 16;
    FM1_EQ_C(1) = 0;
    FM1_EQ_C(2) = 0;
    FM1_EQ_C(3) = 4u << 16 | 4u;
    FM1_EQ_C(4) = FM1_EQ_ADDR(j->x[side]);
    FM1_EQ_C(5) = FM1_EQ_ADDR(j->x[side]);
    FM1_EQ_C(6) = (uint32_t)j->n - 1u;
    FM1_EQ_C(7) = FM1_EQ_ADDR(fm1_eq_more);
    FM1_EQ_C(0) |= 1u << 30;
    FM1_EQ_SYNC();
    FM1_EQ_C(0) |= 3u;
}
FM1_EQ_SMALL static void fm1_eq_stop(void)
{
    FM1_EQ_C(0) &= ~1u;
    FM1_EQ_C(0) |= 1u << 30;
    FM1_EQ_C(0) = 0;
    FM1_EQ_SYNC();
}
static void fm1_eq_free(void)
{
    FM1_EQ_SYNC();
    fm1_eq_lock = 0;
    FM1_EQ_SYNC();
}
/* the unit's work a step on, whichever core's it is: a side that has ended is put away, and the next begun, of that job or, after it, of the other
 * core's. (A core busy with its own work looked at the unit seldom, and the other waited for it while it stood still.) */
FM1_EQ_SMALL static void fm1_eq_step(void)
{
    uint32_t c;
    const mx_eqjob_t *j;
    int k, s;
    if (fm1_eq_dead || !fm1_eq_take(&fm1_eq_lock))
        return;
    c = fm1_eq_at;
    if (c) {
        if (!(FM1_EQ_C(0) >> 31))
            goto out;
        j = fm1_eq_own[--c].j;
        s = fm1_eq_own[c].side;
        fm1_eq_stop();
        fm1_eq_runs++;
        for (k = 0; k < j->nq; k++) {
            const uint32_t h = FM1_EQ_R(8 * k + 7);
            j->z[s][k]->z1 = fm1_eq_in(h >> 16, FM1_EQ_R(8 * k + 6));
            j->z[s][k]->z2 = fm1_eq_in(h & 0xFFFFu, FM1_EQ_R(8 * k + 5));
        }
        fm1_eq_own[c].side = (uint8_t)++s;
        if (s >= j->sides) {
            volatile uint32_t *const at = j->say;
            const uint32_t v = j->v;
            fm1_eq_at = 0;
            FM1_EQ_SYNC();
            if (at)
                *at = v;
            FM1_EQ_SYNC();
            fm1_eq_own[c].j = 0;                          /* (from here on its core goes on, and may give the next one) */
            c ^= 1u;
        }
    }
    if (!fm1_eq_own[c].j)
        c ^= 1u;
    j = fm1_eq_own[c].j;
    if (j) {
        fm1_eq_at = (uint8_t)(c + 1u);
        fm1_eq_go(j, fm1_eq_own[c].side);
    }
out:
    fm1_eq_free();
}
static inline void fm1_eq_poll(void)
{
    if (fm1_eq_at || fm1_eq_own[fm1_eq_core()].j)
        fm1_eq_step();
}
static inline int fm1_eq_start(const mx_eqjob_t *j)              /* 0: no unit, the caller's to do */
{
    const uint32_t c = fm1_eq_core();
    if (fm1_eq_dead)
        return 0;
    fm1_eq_own[c].side = 0;
    FM1_EQ_SYNC();
    fm1_eq_own[c].j = j;
    fm1_eq_step();
    return 1;
}
static inline void fm1_eq_wait(void)
{
    const uint32_t c = fm1_eq_core(), t = fm1_ticks();
    uint32_t polls = 100000u;
    const mx_eqjob_t *j;
    while (fm1_eq_own[c].j && !fm1_eq_dead) {
        fm1_eq_step();
        if (!--polls || fm1_ticks() - t > FM1_EQ_LIMIT)
            fm1_eq_dead = 1;
    }
    j = fm1_eq_own[c].j;
    if (j) {                                              /* given up: the sides it hasn't begun, by our own loops */
        int s;
        for (polls = 10000u; !fm1_eq_take(&fm1_eq_lock) && --polls;)   /* (the other core in the middle of a step) */
            ;
        s = fm1_eq_own[c].side;
        if (fm1_eq_at == c + 1u) {
            fm1_eq_stop();
            fm1_eq_at = 0;
            s++;
        }
        fm1_eq_free();
        fm1_eq_own[c].j = 0;
        for (; s < j->sides; s++)
            mx_eq_side(j, s);
        FM1_EQ_SYNC();
        if (j->say)
            *j->say = j->v;
        FM1_EQ_SYNC();
    }
}
