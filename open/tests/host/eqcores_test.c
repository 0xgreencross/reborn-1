/* SPDX-License-Identifier: GPL-3.0-only */
/* The filter unit's driver (hal/fm1_eq.h) with two cores at it at once, each looking at it when it likes: every job comes out to the bit as with
 * one core alone, and nobody waits in vain. The unit is eqhal_test.c's; the driver's lock is all that keeps the threads off its registers, so a
 * slip there spoils a job. */
#include <pthread.h>
#include <sched.h>
#define EQ_CORES __thread
#define EQ_TAKE(l) (!__atomic_exchange_n(l, 1, __ATOMIC_ACQUIRE) || (sched_yield(), 0))
#define EQ_SYNC() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#define EQ_TICK 0u                                        /* (a thread that isn't running isn't a unit that hangs) */
#define main eqhal_main
#include "eqhal_test.c"
#undef main
enum { JOBS = 6000, N = 96 };
static mx_bq_t cq[2][4];
static mx_bqs_t cz[2][2][4];
static float *cm[2];
static double sum[2][2][JOBS];
static int pass;
static uint32_t lcg(uint32_t *x) { return *x = *x * 1664525u + 1013904223u, *x >> 12; }
static void work(int c)
{
    uint32_t r = 77u + (uint32_t)c, w = 5u + (uint32_t)c;
    int i, k, s, n;
    core = c;
    for (i = 0; i < JOBS; i++) {
        mx_eqjob_t j;
        volatile uint32_t say = 0;
        memset(&j, 0, sizeof j);
        j.n = N;
        j.nq = (uint8_t)(1u + lcg(&r) % 4u);
        j.sides = (uint8_t)(1u + lcg(&r) % 2u);
        j.say = &say;
        j.v = 9u;
        for (k = 0; k < j.nq; k++)
            j.q[k] = &cq[c][k];
        for (s = 0; s < j.sides; s++) {
            j.x[s] = cm[c] + s * N;
            for (k = 0; k < j.nq; k++)
                j.z[s][k] = &cz[c][s][k];
            for (k = 0; k < N; k++)
                j.x[s][k] = (float)(int)(lcg(&r) % 2001u - 1000) * 0.001f + 0.0005f;
        }
        fm1_eq_start(&j);
        for (n = (int)(lcg(&w) % 12u); n > 0; n--) {       /* its own work, with a look at the unit now and then */
            if (lcg(&w) & 1u)
                fm1_eq_poll();
            if (!(lcg(&w) & 7u))
                sched_yield();
        }
        fm1_eq_wait();
        if (say != 9u)
            sum[pass][c][i] = 1e30;
        for (s = 0; s < j.sides; s++)
            for (k = 0; k < N; k++)
                sum[pass][c][i] = sum[pass][c][i] * 1.0000001 + j.x[s][k];
        if (lcg(&w) & 1u)
            fm1_eq_poll();
    }
}
static void *second(void *x) { (void)x; work(1); return 0; }
int main(void)
{
    pthread_t t;
    int c, i, k, bad = 0;
    mem = malloc(4 * 4 * N);
    cm[0] = mem;
    cm[1] = mem + 2 * N;
    slow = 3;
    for (c = 0; c < 2; c++) {
        mx_bq_highpass(&cq[c][0], 60.0f + 50.0f * (float)c, 0.7071f);
        for (k = 1; k < 4; k++)
            mx_bq_peak_m(&cq[c][k], 200.0f * (float)(k * k + c), 0.8f, c ? 6.0f : -7.0f);
    }
    work(0);
    work(1);
    memset(cz, 0, sizeof cz);
    pass = 1;
    pthread_create(&t, 0, second, 0);
    work(0);
    pthread_join(t, 0);
    for (c = 0; c < 2; c++)
        for (i = 0; i < JOBS; i++)
            bad += sum[0][c][i] != sum[1][c][i];
    if (bad || fm1_eq_dead || fm1_eq_at || fm1_eq_lock)
        printf("FAIL: %d jobs came out differently, dead %d, at %d\n", bad, fm1_eq_dead, fm1_eq_at);
    else
        printf("the filter unit under two cores: %d jobs each the same to the bit, %d runs\n", JOBS, runs);
    return bad || fm1_eq_dead || fm1_eq_at || fm1_eq_lock;
}
