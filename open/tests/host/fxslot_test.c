/* SPDX-License-Identifier: GPL-3.0-only */
/* The send-effect slots (fxslot.c):
 *  - OFF adds nothing; a slot whose memory is too small falls back to OFF;
 *  - PLATE: an impulse gives a dense, decaying, decorrelated stereo tail; DECAY lengthens it; it stays
 *    finite at full decay; PREDELAY moves its start;
 *  - BBD: an impulse comes back after the TIME knob's delay; long times are darker than short ones
 *    (the clock falls); FDBK repeats it, decaying below 1 and bounded at the top;
 *  - ECHO: heads 1..4 answer at 1:2:3:4 of the head spacing TIME sets (75 ms at 64, 37.5..150 ms);
 *    a single head sits in the middle, odd heads lean left and even heads right; a slow drum is
 *    darker than a fast one; SWELL repeats and stays bounded at the top;
 *  - TAPE: heads 1..3 answer at the RE-201's 1 : 1.96 : 2.85 (90 ms to head 1 at TIME 64); MODE
 *    picks them; INTENS 127 runs away but stays bounded;
 *  - SPRING: DECAY lengthens the tail; the first return chirps (its lows arrive after its highs);
 *    left and right springs differ; DECAY 127 stays bounded;
 *  - HALL: DECAY spans about 0.8 to 8 s; left and right decorrelated; PREDLY moves the start;
 *  - GATED: a hit opens a dense room that holds for HOLD and is then cut off (while the room
 *    itself would ring on);
 *  - EP3: DELAY spans 60 to 740 ms; REPEAT repeats and decays, and stays bounded at the top;
 *  - every reverb has the low cut before it (120 Hz, 24 dB/oct); the echoes have none; GATED's gate still
 *    opens to a low note;
 *  - host time per sample (information only). */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "../../firmware/src/dsp/fxslot.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("  FAIL: "); } else printf("  ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)
#define FS 44100
#define N (FS * 6)

static int16_t mem[40000];   /* (the biggest model: PLATE, 35.6 KB) */
static float in[N], L[N], R[N];

static void setup(fxslot_t *s, int model)
{
    fxslot_init(s);
    fxslot_set(s, FXS_MODEL, model);
    fxslot_attach(s, mem, sizeof mem);
    fxslot_set(s, FXS_LEVEL, 100);
}

static void render(fxslot_t *s, int n)
{
    int i;
    memset(L, 0, sizeof L);
    memset(R, 0, sizeof R);
    for (i = 0; i < n; i += 64)
        fxslot_process(s, in + i, L + i, R + i, n - i < 64 ? n - i : 64);
}

static float energy(const float *x, int a, int b)
{
    double e = 0;
    for (int i = a; i < b; i++)
        e += (double)x[i] * x[i];
    return (float)e;
}

/* time (s) for the tail's energy envelope (50 ms windows) to fall 30 dB below its peak window, x2: RT60 */
static float rt60(const float *x, int n)
{
    int w = FS / 20, k, best = 0;
    float pk = 0, e;
    for (k = 0; k + w <= n; k += w)
        if ((e = energy(x, k, k + w)) > pk) { pk = e; best = k; }
    for (k = best; k + w <= n; k += w)
        if (energy(x, k, k + w) < pk * 1e-3f)
            return 2.0f * (float)(k - best) / FS;
    return 99.0f;
}

static int first_above(const float *x, int n, float t)
{
    for (int i = 0; i < n; i++)
        if (fabsf(x[i]) > t)
            return i;
    return -1;
}

int main(void)
{
    fxslot_t s;
    int i;
    printf("fxslot\n");
    printf("  memory: PLATE %u B, BBD %u B, ECHO %u B\n", (unsigned)fxslot_mem_bytes(FXS_PLATE), (unsigned)fxslot_mem_bytes(FXS_BBD), (unsigned)fxslot_mem_bytes(FXS_ECHO));
    memset(in, 0, sizeof in);
    in[0] = 1.0f;
    setup(&s, FXS_OFF);
    render(&s, N);
    CHECK(energy(L, 0, N) == 0.0f && energy(R, 0, N) == 0.0f, "OFF adds nothing");
    fxslot_init(&s);
    fxslot_set(&s, FXS_MODEL, FXS_PLATE);
    fxslot_attach(&s, mem, 1000);
    render(&s, FS);
    CHECK(s.model == FXS_OFF && energy(L, 0, FS) == 0.0f, "too little memory: OFF");

    /* plate */
    {
        float t1, t2, c = 0, el, er;
        int ok = 1;
        setup(&s, FXS_PLATE);
        fxslot_set(&s, FXS_P1, 40);
        fxslot_set(&s, FXS_P3, 0);
        render(&s, N);
        el = energy(L, 0, N); er = energy(R, 0, N);
        for (i = 0; i < N; i++)
            c += L[i] * R[i];
        CHECK(el > 1e-3f && er > 1e-3f, "PLATE: a tail on both sides (%.3g %.3g)", el, er);
        CHECK(fabsf(c) / sqrtf(el * er) < 0.3f, "PLATE: left and right decorrelated (%.2f)", c / sqrtf(el * er));
        {   /* RT60 from a 50 ms noise burst at a realistic level */
            unsigned r = 7;
            for (i = 0; i < N; i++) { r = r * 1664525u + 1013904223u; in[i] = i < FS / 20 ? ((float)(r >> 9) / 4194304.0f - 1.0f) * 0.5f : 0.0f; }
        }
        setup(&s, FXS_PLATE);
        fxslot_set(&s, FXS_P1, 40);
        fxslot_set(&s, FXS_P3, 0);
        render(&s, N);
        t1 = rt60(L, N);
        setup(&s, FXS_PLATE);
        fxslot_set(&s, FXS_P1, 110);
        fxslot_set(&s, FXS_P3, 0);
        render(&s, N);
        t2 = rt60(L, N);
        memset(in, 0, sizeof in);
        in[0] = 1.0f;
        CHECK(t1 > 0.3f && t2 > t1 * 1.5f, "PLATE: DECAY 40 -> RT60 %.2f s, DECAY 110 -> %.2f s", t1, t2);
        {
            int a = first_above(L, N, 1e-4f), b;
            setup(&s, FXS_PLATE);
            fxslot_set(&s, FXS_P3, 127);
            render(&s, N);
            b = first_above(L, N, 1e-4f);
            CHECK(b - a > FS * 45 / 1000 && b - a < FS * 55 / 1000, "PLATE: PREDELAY 127 starts it 50 ms later (%.1f ms)", (b - a) * 1000.0f / FS);
        }
        setup(&s, FXS_PLATE);
        fxslot_set(&s, FXS_P1, 127);
        for (i = 0; i < N; i++)
            in[i] = (i % 4410 < 2000) ? 0.5f * sinf((float)i * 0.3f) : 0.0f;
        render(&s, N);
        for (i = 0; i < N; i++)
            ok &= isfinite(L[i]) && fabsf(L[i]) < 20.0f;
        CHECK(ok, "PLATE: DECAY 127 under constant bursts stays finite and bounded");
        memset(in, 0, sizeof in);
        in[0] = 1.0f;
    }

    /* BBD */
    {
        int t;
        float d0, hf_short, hf_long;
        setup(&s, FXS_BBD);
        fxslot_set(&s, FXS_P2, 0);
        fxslot_set(&s, FXS_P3, 0);
        fxslot_set(&s, FXS_P4, 0);
        for (t = 0; t < 2; t++) {
            float want = t ? 0.550f : 0.030f;
            int k, at;
            setup(&s, FXS_BBD);
            fxslot_set(&s, FXS_P1, t ? 127 : 0);
            fxslot_set(&s, FXS_P2, 0);
            fxslot_set(&s, FXS_P3, 0);
            fxslot_set(&s, FXS_P4, 0);
            render(&s, FS);
            at = 0;
            for (k = 1; k < FS; k++)
                if (fabsf(L[k]) > fabsf(L[at])) at = k;
            d0 = (float)at / FS;
            CHECK(fabsf(d0 - want) < want * 0.05f + 0.002f, "BBD: TIME %d -> echo at %.1f ms (want %.0f)", t ? 127 : 0, d0 * 1000.0f, want * 1000.0f);
        }
        /* darker when longer: the share of energy above 4 kHz of white noise through it */
        for (t = 0; t < 2; t++) {
            unsigned r = 1;
            float lo = 0, hi = 0, y1 = 0;
            for (i = 0; i < N; i++) { r = r * 1664525u + 1013904223u; in[i] = ((float)(r >> 9) / 4194304.0f - 1.0f) * 0.3f; }
            setup(&s, FXS_BBD);
            fxslot_set(&s, FXS_P1, t ? 127 : 0);
            fxslot_set(&s, FXS_P2, 0);
            fxslot_set(&s, FXS_P3, 0);
            render(&s, FS * 2);
            for (i = FS; i < FS * 2; i++) {          /* crude split: first difference ~ high band */
                float d = L[i] - y1;
                y1 = L[i];
                hi += d * d;
                lo += L[i] * L[i];
            }
            if (t) hf_long = hi / lo; else hf_short = hi / lo;
        }
        CHECK(hf_long < hf_short * 0.5f, "BBD: 550 ms is darker than 30 ms (HF share %.3f vs %.3f)", hf_long, hf_short);
        memset(in, 0, sizeof in);
        in[0] = 1.0f;
        {
            float e1, e2;
            setup(&s, FXS_BBD);
            fxslot_set(&s, FXS_P1, 30);
            fxslot_set(&s, FXS_P2, 80);
            fxslot_set(&s, FXS_P4, 0);
            render(&s, N);
            e1 = energy(L, 0, N / 2); e2 = energy(L, N / 2, N);
            CHECK(e1 > 0 && e2 < e1 * 0.5f, "BBD: FDBK 80 repeats and decays (%.3g then %.3g)", e1, e2);
            setup(&s, FXS_BBD);
            fxslot_set(&s, FXS_P2, 127);
            for (i = 0; i < N; i++) in[i] = i < 4410 ? 0.8f * sinf((float)i * 0.05f) : 0.0f;
            render(&s, N);
            {
                int ok = 1;
                for (i = 0; i < N; i++) ok &= isfinite(L[i]) && fabsf(L[i]) < 3.0f && fabsf(R[i]) < 3.0f;
                CHECK(ok, "BBD: FDBK 127 runs away but stays bounded");
            }
        }
    }

    /* ECHO */
    {
        static const float want_head[3] = {0.0375f, 0.075f, 0.150f};
        static const int tpos[3] = {0, 64, 127};
        int ti, h;
        memset(in, 0, sizeof in);
        in[0] = 1.0f;
        for (ti = 0; ti < 3; ti++) {
            setup(&s, FXS_ECHO);
            fxslot_set(&s, FXS_P1, tpos[ti]);
            fxslot_set(&s, FXS_P2, 0);
            fxslot_set(&s, FXS_P3, 11);                /* all four heads */
            render(&s, FS);
            for (h = 0; h < 4; h++) {
                float want = want_head[ti] * (float)(h + 1), pk = 0, at = 0;
                int a = (int)(want * FS * 0.9f), b = (int)(want * FS * 1.1f);
                for (i = a; i < b; i++)
                    if (fabsf(L[i] + R[i]) > pk) { pk = fabsf(L[i] + R[i]); at = (float)i / FS; }
                if (ti == 1 || h == 3)
                    CHECK(pk > 0.05f && fabsf(at - want) < want * 0.03f + 0.001f,
                          "ECHO: TIME %d head %d at %.1f ms (want %.1f)", tpos[ti], h + 1, at * 1000.0f, want * 1000.0f);
            }
        }
        setup(&s, FXS_ECHO);
        fxslot_set(&s, FXS_P1, 64);
        fxslot_set(&s, FXS_P2, 0);
        fxslot_set(&s, FXS_P3, 11);
        render(&s, FS);
        {
            float l1 = energy(L, 3000, 3600), r1 = energy(R, 3000, 3600);   /* head 1, ~75 ms */
            float l2 = energy(L, 6300, 6950), r2 = energy(R, 6300, 6950);   /* head 2, ~150 ms */
            CHECK(l1 > r1 * 3.0f && r2 > l2 * 3.0f, "ECHO: head 1 leans left, head 2 right (%.2f, %.2f)",
                  l1 / (r1 + 1e-12f), r2 / (l2 + 1e-12f));
        }
        setup(&s, FXS_ECHO);
        fxslot_set(&s, FXS_P1, 64);
        fxslot_set(&s, FXS_P2, 0);
        fxslot_set(&s, FXS_P3, 2);                     /* head 3 alone */
        render(&s, FS);
        {
            float l = energy(L, 0, FS), r = energy(R, 0, FS), early = energy(L, 0, 9000);
            CHECK(l > 0 && fabsf(l - r) < 0.01f * l && early < l * 0.01f, "ECHO: head 3 alone sits in the middle, nothing before it");
        }
        {
            float hfs[2];
            for (ti = 0; ti < 2; ti++) {
                float lo = 0, hi = 0;
                for (i = 0; i < N; i++) in[i] = (float)((i * 1103515245u + 12345u) >> 16 & 0x7fff) / 32768.0f - 0.5f;
                setup(&s, FXS_ECHO);
                fxslot_set(&s, FXS_P1, ti ? 127 : 0);
                fxslot_set(&s, FXS_P2, 0);
                fxslot_set(&s, FXS_P3, 0);
                fxslot_set(&s, FXS_P4, 127);
                render(&s, FS);
                for (i = FS / 2 + 1; i < FS; i++) {
                    float d = L[i] - L[i - 1];
                    hi += d * d; lo += L[i] * L[i];
                }
                hfs[ti] = hi / lo;
            }
            CHECK(hfs[1] < hfs[0] * 0.7f, "ECHO: slow drum darker than fast (HF share %.3f vs %.3f)", hfs[1], hfs[0]);
        }
        memset(in, 0, sizeof in);
        in[0] = 1.0f;
        {
            float e1, e2;
            setup(&s, FXS_ECHO);
            fxslot_set(&s, FXS_P2, 70);
            fxslot_set(&s, FXS_P3, 3);
            render(&s, N);
            e1 = energy(L, FS / 4, N / 2); e2 = energy(L, N / 2, N);
            CHECK(e1 > 0 && e2 < e1 * 0.5f, "ECHO: SWELL 70 repeats and decays (%.3g then %.3g)", e1, e2);
            setup(&s, FXS_ECHO);
            fxslot_set(&s, FXS_P2, 127);
            for (i = 0; i < N; i++) in[i] = i < 4410 ? 0.8f * sinf((float)i * 0.05f) : 0.0f;
            render(&s, N);
            {
                int ok = 1;
                for (i = 0; i < N; i++) ok &= isfinite(L[i]) && fabsf(L[i]) < 4.0f && fabsf(R[i]) < 4.0f;
                CHECK(ok, "ECHO: SWELL 127 runs away but stays bounded");
            }
        }
    }

    /* TAPE */
    {
        static const float want[3] = {0.090f, 0.1764f, 0.2565f};
        int h;
        memset(in, 0, sizeof in);
        in[0] = 1.0f;
        setup(&s, FXS_TAPE);
        fxslot_set(&s, FXS_P1, 64);
        fxslot_set(&s, FXS_P2, 0);
        fxslot_set(&s, FXS_P3, 6);                     /* heads 1+2+3 */
        fxslot_set(&s, FXS_P4, 127);
        render(&s, FS);
        for (h = 0; h < 3; h++) {
            float pk = 0, at = 0;
            int a = (int)(want[h] * FS * 0.92f), b = (int)(want[h] * FS * 1.08f);
            for (i = a; i < b; i++)
                if (fabsf(L[i] + R[i]) > pk) { pk = fabsf(L[i] + R[i]); at = (float)i / FS; }
            CHECK(pk > 0.05f && fabsf(at - want[h]) < want[h] * 0.03f + 0.001f,
                  "TAPE: head %d at %.1f ms (want %.1f)", h + 1, at * 1000.0f, want[h] * 1000.0f);
        }
        setup(&s, FXS_TAPE);
        fxslot_set(&s, FXS_P1, 64);
        fxslot_set(&s, FXS_P2, 0);
        fxslot_set(&s, FXS_P3, 1);                     /* head 2 alone */
        fxslot_set(&s, FXS_P4, 127);
        render(&s, FS);
        CHECK(energy(L, 0, 7000) < energy(L, 7000, 9000) * 0.01f, "TAPE: MODE 2 plays head 2 alone");
        setup(&s, FXS_TAPE);
        fxslot_set(&s, FXS_P2, 127);
        fxslot_set(&s, FXS_P3, 6);
        for (i = 0; i < N; i++) in[i] = i < 4410 ? 0.8f * sinf((float)i * 0.05f) : 0.0f;
        render(&s, N);
        {
            int ok = 1;
            for (i = 0; i < N; i++) ok &= isfinite(L[i]) && fabsf(L[i]) < 4.0f && fabsf(R[i]) < 4.0f;
            CHECK(ok && energy(L, N - FS, N) > 0, "TAPE: INTENS 127 runs away but stays bounded");
        }
    }

    /* SPRING */
    {
        float r1, r2;
        memset(in, 0, sizeof in);
        for (i = 0; i < 441; i++) in[i] = (float)((i * 1103515245u + 12345u) >> 16 & 0x7fff) / 32768.0f - 0.5f;
        setup(&s, FXS_SPRING);
        fxslot_set(&s, FXS_P1, 20); fxslot_set(&s, FXS_P2, 60); fxslot_set(&s, FXS_P3, 70); fxslot_set(&s, FXS_P4, 100);
        render(&s, N);
        r1 = rt60(L, N);
        setup(&s, FXS_SPRING);
        fxslot_set(&s, FXS_P1, 110); fxslot_set(&s, FXS_P2, 60); fxslot_set(&s, FXS_P3, 70); fxslot_set(&s, FXS_P4, 100);
        render(&s, N);
        r2 = rt60(L, N);
        CHECK(r1 > 0.4f && r2 > r1 * 2.0f && r2 < 6.0f, "SPRING: DECAY 20 -> RT60 %.2f s, DECAY 110 -> %.2f s", r1, r2);
        {
            double c = 0, el = 0, er = 0;
            for (i = 0; i < N; i++) { c += (double)L[i] * R[i]; el += (double)L[i] * L[i]; er += (double)R[i] * R[i]; }
            CHECK(fabs(c) < 0.5 * sqrt(el * er), "SPRING: left and right springs differ (corr %.2f)", c / sqrt(el * er));
        }
        /* chirp: impulse, first return; energy-weighted time of a low band vs a high band */
        memset(in, 0, sizeof in);
        in[0] = 1.0f;
        setup(&s, FXS_SPRING);
        fxslot_set(&s, FXS_P1, 0); fxslot_set(&s, FXS_P2, 127); fxslot_set(&s, FXS_P3, 127); fxslot_set(&s, FXS_P4, 127);
        render(&s, FS / 10);
        {
            /* first return lies before the second (~2 trips): window up to 1.6 trips + dispersion */
            float lo = 0, hi = 0, tl = 0, th = 0, z1 = 0, z2 = 0;
            int end = (int)(0.075f * FS);
            for (i = 1; i < end; i++) {
                float l1, h1;
                z1 += (L[i] - z1) * 0.055f; z2 += (z1 - z2) * 0.055f;   /* ~400 Hz 2-pole low band */
                l1 = z2;
                h1 = L[i] - L[i - 1];                                 /* high band */
                lo += l1 * l1; tl += l1 * l1 * (float)i;
                hi += h1 * h1; th += h1 * h1 * (float)i;
            }
            tl /= lo; th /= hi;
            CHECK(tl > th + 0.002f * FS, "SPRING: chirp, lows arrive %.1f ms after highs", (tl - th) * 1000.0f / FS);
        }
        setup(&s, FXS_SPRING);
        fxslot_set(&s, FXS_P1, 127); fxslot_set(&s, FXS_P2, 127); fxslot_set(&s, FXS_P3, 127); fxslot_set(&s, FXS_P4, 0);
        for (i = 0; i < N; i++) in[i] = (i % 22050) < 2205 ? 0.9f * sinf((float)i * 0.03f) : 0.0f;
        render(&s, N);
        {
            int ok = 1;
            for (i = 0; i < N; i++) ok &= isfinite(L[i]) && fabsf(L[i]) < 4.0f && fabsf(R[i]) < 4.0f;
            CHECK(ok, "SPRING: DECAY 127 under bursts stays bounded");
        }
    }

    /* HALL, GATED */
    {
        float r1, r2;
        memset(in, 0, sizeof in);
        for (i = 0; i < 441; i++) in[i] = (float)((i * 1103515245u + 12345u) >> 16 & 0x7fff) / 32768.0f - 0.5f;
        setup(&s, FXS_HALL);
        fxslot_set(&s, FXS_P1, 0); fxslot_set(&s, FXS_P2, 127); fxslot_set(&s, FXS_P3, 100); fxslot_set(&s, FXS_P4, 0);
        render(&s, N);
        r1 = rt60(L, N);
        setup(&s, FXS_HALL);
        fxslot_set(&s, FXS_P1, 90); fxslot_set(&s, FXS_P2, 127); fxslot_set(&s, FXS_P3, 100); fxslot_set(&s, FXS_P4, 0);
        render(&s, N);
        r2 = rt60(L, N);
        CHECK(r1 > 0.6f && r1 < 1.1f && r2 > 3.0f && r2 < 6.0f, "HALL: DECAY 0 -> RT60 %.2f s (want 0.8), DECAY 90 -> %.2f s (want 4.1)", r1, r2);
        {
            double c = 0, el = 0, er = 0;
            for (i = 0; i < N; i++) { c += (double)L[i] * R[i]; el += (double)L[i] * L[i]; er += (double)R[i] * R[i]; }
            CHECK(el > 0 && er > 0 && fabs(c) < 0.3 * sqrt(el * er), "HALL: left and right decorrelated (%.2f)", c / sqrt(el * er));
        }
        memset(in, 0, sizeof in);
        in[0] = 1.0f;
        {
            int a0, a1;
            setup(&s, FXS_HALL);
            fxslot_set(&s, FXS_P1, 64); fxslot_set(&s, FXS_P2, 127); fxslot_set(&s, FXS_P3, 100); fxslot_set(&s, FXS_P4, 0);
            render(&s, FS);
            a0 = first_above(L, FS, 1e-3f);
            setup(&s, FXS_HALL);
            fxslot_set(&s, FXS_P1, 64); fxslot_set(&s, FXS_P2, 127); fxslot_set(&s, FXS_P3, 100); fxslot_set(&s, FXS_P4, 127);
            render(&s, FS);
            a1 = first_above(L, FS, 1e-3f);
            CHECK(fabsf((float)(a1 - a0) / FS - 0.050f) < 0.002f, "HALL: PREDLY 127 starts it 50 ms later (%.1f ms)", (float)(a1 - a0) * 1000.0f / FS);
        }
        /* gated: one burst; the gate holds HOLD (50 -> ~0.27 s) after the hit, then shuts */
        memset(in, 0, sizeof in);
        for (i = 0; i < 2205; i++) in[i] = 0.8f * sinf((float)i * 0.07f) * (1.0f - (float)i / 2205.0f);
        setup(&s, FXS_GATED);
        fxslot_set(&s, FXS_P1, 50); fxslot_set(&s, FXS_P2, 80); fxslot_set(&s, FXS_P3, 64); fxslot_set(&s, FXS_P4, 0);
        render(&s, FS);
        {
            float on = energy(L, 4410, 8820), off = energy(L, 22050, 30000);
            CHECK(on > 0 && off < on * 1e-4f, "GATED: rings while open, cut after the hold (%.2g vs %.2g)", on, off);
        }
        setup(&s, FXS_HALL);                           /* the same room without the gate rings on */
        fxslot_set(&s, FXS_P1, 30); fxslot_set(&s, FXS_P2, 80); fxslot_set(&s, FXS_P3, 64); fxslot_set(&s, FXS_P4, 0);
        render(&s, FS);
        CHECK(energy(L, 22050, 30000) > energy(L, 4410, 8820) * 1e-3f, "GATED: (the ungated room still rings then)");
    }

    /* EP3 */
    {
        int tv;
        memset(in, 0, sizeof in);
        in[0] = 1.0f;
        for (tv = 0; tv < 2; tv++) {
            float want = tv ? 0.740f : 0.060f;
            int at;
            setup(&s, FXS_EP3);
            fxslot_set(&s, FXS_P1, tv ? 127 : 0); fxslot_set(&s, FXS_P2, 0); fxslot_set(&s, FXS_P3, 127); fxslot_set(&s, FXS_P4, 0);
            render(&s, FS);
            at = first_above(L, FS, 0.02f);
            CHECK(fabsf((float)at / FS - want) < 0.003f, "EP3: DELAY %d -> echo at %.1f ms (want %.0f)", tv ? 127 : 0, (float)at * 1000.0f / FS, want * 1000.0f);
        }
        {
            float e1, e2;
            setup(&s, FXS_EP3);
            fxslot_set(&s, FXS_P1, 20); fxslot_set(&s, FXS_P2, 80); fxslot_set(&s, FXS_P3, 100); fxslot_set(&s, FXS_P4, 30);
            render(&s, N);
            e1 = energy(L, 0, N / 2); e2 = energy(L, N / 2, N);
            CHECK(e1 > 0 && e2 < e1 * 0.5f, "EP3: REPEAT 80 repeats and decays (%.3g then %.3g)", e1, e2);
        }
        setup(&s, FXS_EP3);
        fxslot_set(&s, FXS_P1, 10); fxslot_set(&s, FXS_P2, 127); fxslot_set(&s, FXS_P3, 127); fxslot_set(&s, FXS_P4, 127);
        for (i = 0; i < N; i++) in[i] = i < 4410 ? 0.8f * sinf((float)i * 0.05f) : 0.0f;
        render(&s, N);
        {
            int ok = 1;
            for (i = 0; i < N; i++) ok &= isfinite(L[i]) && fabsf(L[i]) < 4.0f;
            CHECK(ok && energy(L, N - FS, N) > 0, "EP3: REPEAT 127 runs away but stays bounded");
        }
    }
    /* the reverbs' low cut: what 40 Hz gives against 400 Hz (the same level in) */
    {
        static const int M[] = {FXS_PLATE, FXS_SPRING, FXS_HALL, FXS_GATED, FXS_BBD};
        static const char *const NM[] = {"PLATE", "SPRING", "HALL", "GATED", "BBD"};
        int k, b, j;
        for (k = 0; k < 5; k++) {
            double e[2] = {0, 0};
            for (b = 0; b < 2; b++)
                for (j = 0; j < 8; j++) {              /* (eight notes near it: past the reverb's own peaks) */
                    const float hz = (b ? 400.0f : 40.0f) * (1.0f + 0.03f * (float)j);
                    for (i = 0; i < FS * 2; i++) in[i] = 0.2f * sinf(6.2831853f * hz * (float)i / FS);
                    setup(&s, M[k]);
                    for (i = FXS_P1; i < FXS_NPOTS; i++) fxslot_set(&s, i, fxslot_param(M[k], i)->def);
                    render(&s, FS * 2);
                    e[b] += energy(L, FS, FS * 2);
                    if (M[k] == FXS_GATED && !b && !j)
                        CHECK(s.m.fdn.gate > 0.9f, "GATED: a 40 Hz note holds its gate open");
                }
            {
                const double d = 10 * log10(e[0] / e[1]);
                CHECK(M[k] == FXS_BBD ? d > -6 : d < -28, "%s: 40 Hz comes out %.1f dB under 400 Hz%s", NM[k], -d, M[k] == FXS_BBD ? " (an echo: no low cut)" : "");
            }
        }
    }
    {
        clock_t c0;
        int k, model;
        for (model = FXS_PLATE; model <= FXS_EP3; model++) {
            setup(&s, model);
            for (i = 0; i < N; i++) in[i] = 0.1f * sinf((float)i * 0.01f);
            c0 = clock();
            for (k = 0; k < 5; k++) render(&s, N);
            printf("  info: %s %.1f ns/sample on this host\n", model == FXS_PLATE ? "PLATE" : model == FXS_BBD ? "BBD" : model == FXS_ECHO ? "ECHO" : model == FXS_TAPE ? "TAPE" : model == FXS_SPRING ? "SPRING" : model == FXS_HALL ? "HALL" : model == FXS_GATED ? "GATED" : "EP3",
                   (double)(clock() - c0) / CLOCKS_PER_SEC * 1e9 / (5.0 * N));
        }
    }
    printf(fails ? "fxslot: %d FAILED\n" : "fxslot: all ok\n", fails);
    return fails != 0;
}
