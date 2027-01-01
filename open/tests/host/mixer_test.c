/* SPDX-License-Identifier: GPL-3.0-only */
/* The mixer (mixer.c): channel strip and bus compressor.
 *
 * Checked:
 *  - a strip at its defaults passes the input through sample for sample (mono and stereo);
 *  - each EQ band's gain at its own frequency (shelf and bell), against the knob, measured on a sine;
 *  - the HPF: -3 dB at its corner, about -24 dB two octaves below, flat at 1 kHz;
 *  - DRIVE: 0 is clean; above, quiet parts come up and a loud one is held down;
 *  - the one-knob compressor's static curve is 2:1 above threshold, with its make-up;
 *  - its attack is faster for a large overshoot than for a small one;
 *  - fader law and mute;
 *  - the bus compressor: bypass (IN off) is exact; its static curve at 2/4/10:1 follows the measured
 *    one; BASIC is FULL at 4:1, 30 ms; AUTO releases a short burst faster than a long one;
 *  - everything stays finite at extreme settings.
 * Last, the host time per sample (information only). */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "../../firmware/src/dsp/mixer.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("  FAIL: "); } else printf("  ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)
#define FS 44100
#define N (FS * 2)

static float L[N], R[N], L0[N], R0[N];

static void sine(float *x, int n, float hz, float db)
{
    float a = powf(10.0f, db / 20.0f);
    int i;
    for (i = 0; i < n; i++)
        x[i] = a * sinf(6.2831853f * hz * (float)i / FS);
}

static float rms_db(const float *x, int a, int b)
{
    double s = 0;
    int i;
    for (i = a; i < b; i++)
        s += (double)x[i] * x[i];
    return (float)(10.0 * log10(s / (b - a) + 1e-30));
}

/* run a strip in blocks of irregular size, like the engine */
static void run_strip(mx_strip_t *s, float *l, float *r, int n)
{
    static const int sizes[] = {128, 37, 128, 64, 91};
    int i = 0, k = 0;
    while (i < n) {
        int m = sizes[k++ % 5];
        if (m > n - i)
            m = n - i;
        mx_strip_process(s, l + i, r ? r + i : 0, m);
        i += m;
    }
}

static float band_gain(int pot_i, int pot, int bell_i, int bell, float hz)
{
    mx_strip_t s;
    mx_strip_init(&s, 0);
    mx_strip_set(&s, pot_i, pot);
    if (bell_i >= 0)
        mx_strip_set(&s, bell_i, bell);
    sine(L, N, hz, -20.0f);
    run_strip(&s, L, 0, N);
    return rms_db(L, N / 2, N) - (-20.0f - 3.0103f);
}

/* DRIVE's shorter way (hal/pi32_curve.h) against the tanh itself, from nothing to 40 dB too loud, each length and place */
static void test_drive(void)
{
    const int pot[5] = { 1, 30, 64, 100, 127 };
    float worst = 0.0f, l[67], r[67], tiny = 0.0f;
    int p, i, n;
    for (p = 0; p < 5; p++) {
        mx_strip_t s;
        float d, in, out;
        mx_strip_init(&s, 0);
        mx_strip_set(&s, MXS_DRIVE, pot[p]);
        for (i = 0; i < 400; i++) {
            memset(l, 0, sizeof l);
            memset(r, 0, sizeof r);
            mx_strip_process(&s, l, r, 64);
        }
        d = s.drive; in = s.drv_in; out = s.drv_out;
        for (i = 0; i < 64; i++)
            tiny = fmaxf(tiny, fabsf(l[i]) + fabsf(r[i]));
        for (i = 0; i < 20000; i++) {
            int k;
            n = 1 + i % 66;
            for (k = 0; k < 67; k++) {
                const float e = (float)((i * 67 + k) * 0.0000745);     /* 0 .. 100 */
                l[k] = (k & 1 ? -1.0f : 1.0f) * (i & 1 ? e : e * 0.02f);
                r[k] = l[k];
            }
            mx_strip_drive(&s, l, r, n);
            for (k = 0; k < 67; k++) {
                const double x = r[k];
                double y = k < n ? x + d * (tanh(x * in) * out - x) : x;
                worst = fmaxf(worst, (float)(fabs(l[k] - y) - 1e-6 * fabs(x)));
            }
        }
    }
    CHECK(worst < 5e-5f, "DRIVE is the tanh: %.1f dB away at worst", 20.0f * log10f(worst + 1e-20f));
    CHECK(tiny == 0.0f, "DRIVE leaves silence alone");
}
static void test_strip(void)
{
    mx_strip_t s;
    int i, same = 1;
    float g;
    printf("channel strip\n");
    mx_strip_init(&s, 1);
    for (i = 0; i < N; i++) {
        L0[i] = L[i] = 0.5f * sinf((float)i * 0.01f) + 0.3f * sinf((float)i * 0.37f);
        R0[i] = R[i] = -L[i] * 0.7f;
    }
    run_strip(&s, L, R, N);
    for (i = 0; i < N; i++)
        same &= L[i] == L0[i] && R[i] == R0[i];
    CHECK(same, "defaults pass the input through exactly (stereo)");

    /* each band at full boost / cut against SSL's measured curve (digitised from its user guides,
     * tests/fixtures/bigsix_eq), 20 Hz to 20 kHz. The limits allow the digitising (about 0.3 dB, plus one
     * glitch in the HF shelf trace) and the LF bell's asymmetry, which a symmetric bell can't follow */
    {
        static const struct { const char *csv; int pot_i, pot, bell_i, bell; float tol_rms, tol_max; } C[] = {
            {"six_guide_v1.0_p13_AP_LF_shelf.csv", MXS_LF, 127, MXS_LF_BELL, 0, 0.4f, 1.0f},
            {"six_guide_v1.0_p13_AP_HF_shelf.csv", MXS_HF, 127, MXS_HF_BELL, 0, 0.45f, 1.7f},   /* glitch in the trace at 280-330 Hz */
            {"six_guide_v1.0_p13_AP_LF_bell.csv", MXS_LF, 127, MXS_LF_BELL, 1, 0.9f, 2.2f},
            {"six_guide_v1.0_p13_AP_HF_bell.csv", MXS_HF, 127, MXS_HF_BELL, 1, 0.55f, 1.4f},
            {"bigsix_guide_v1.2_p8_MF_boost.csv", MXS_MF, 127, -1, 0, 0.2f, 0.5f},
            {"bigsix_guide_v1.2_p8_MF_cut.csv", MXS_MF, 0, -1, 0, 0.3f, 0.7f},
        };
        int c;
        for (c = 0; c < (int)(sizeof C / sizeof C[0]); c++) {
            char path[256];
            FILE *f;
            float hz, db, se = 0, mx = 0;
            int cnt = 0;
            mx_strip_t s2;
            snprintf(path, sizeof path, "tests/fixtures/bigsix_eq/%s", C[c].csv);
            f = fopen(path, "r");
            if (!f) {
                CHECK(0, "fixture %s missing", path);
                continue;
            }
            mx_strip_init(&s2, 0);
            mx_strip_set(&s2, C[c].pot_i, C[c].pot);
            if (C[c].bell_i >= 0)
                mx_strip_set(&s2, C[c].bell_i, C[c].bell);
            if (fscanf(f, "%*[^\n]\n") < 0) { }
            while (fscanf(f, "%f,%f", &hz, &db) == 2) {
                const mx_bq_t *q = &s2.band[C[c].pot_i == MXS_LF ? 0 : C[c].pot_i == MXS_MF ? 1 : 2];
                float e;
                if (hz < 20.0f || hz > 20000.0f)
                    continue;
                e = mx_bq_mag_db(q, hz) - db;
                se += e * e;
                mx = fmaxf(mx, fabsf(e));
                cnt++;
            }
            fclose(f);
            se = cnt ? sqrtf(se / cnt) : 99.0f;
            CHECK(cnt > 10 && se < C[c].tol_rms && mx < C[c].tol_max, "%s: %.2f dB rms, %.2f dB worst over %d points",
                  C[c].csv, se, mx, cnt);
        }
    }
    g = band_gain(MXS_HF, 127, MXS_HF_BELL, 0, 100.0f);
    CHECK(fabsf(g) < 0.3f, "HF shelf leaves 100 Hz alone: %.2f dB", g);

    g = band_gain(MXS_HPF, 1, -1, 0, MX_HPF_HZ);
    CHECK(fabsf(g + 3.0f) < 0.5f, "HPF -3 dB at its corner: %.2f dB", g);
    g = band_gain(MXS_HPF, 1, -1, 0, MX_HPF_HZ / 4.0f);
    CHECK(g < -22.0f && g > -26.0f, "HPF two octaves down: %.2f dB", g);
    g = band_gain(MXS_HPF, 1, -1, 0, 1000.0f);
    CHECK(fabsf(g) < 0.1f, "HPF flat at 1 kHz: %.2f dB", g);

    {   /* DRIVE: quiet parts come up, a loud one is held down, a little at first and more with every quarter of the knob */
        float quiet[4], loud[4];
        int k;
        for (k = 0; k < 4; k++) {
            const int pot = k ? 32 * k + (k == 3 ? 31 : 0) : 0;   /* 0 32 64 127 */
            quiet[k] = band_gain(MXS_DRIVE, pot, -1, 0, 200.0f);
            mx_strip_init(&s, 0);
            mx_strip_set(&s, MXS_DRIVE, pot);
            sine(L, 4410, 200.0f, 0.0f);
            run_strip(&s, L, 0, 4410);
            for (loud[k] = 0, i = 0; i < 4410; i++)
                loud[k] = fmaxf(loud[k], fabsf(L[i]));
        }
        CHECK(fabsf(quiet[0]) < 0.01f && fabsf(loud[0] - 1.0f) < 0.001f, "DRIVE 0 is clean: %.2f dB, peak %.3f", quiet[0], loud[0]);
        CHECK(quiet[1] > quiet[0] && quiet[2] > quiet[1] && quiet[3] > quiet[2] && quiet[3] > 6.0f && quiet[3] < 13.0f && quiet[1] < 2.0f,
              "DRIVE brings up -20 dB: %.1f %.1f %.1f dB", quiet[1], quiet[2], quiet[3]);
        CHECK(loud[1] < loud[0] && loud[2] < loud[1] && loud[3] < loud[2] && loud[1] > 0.8f && loud[3] > 0.4f && loud[3] < 0.6f,
              "DRIVE holds down 0 dBFS: %.2f %.2f %.2f", loud[1], loud[2], loud[3]);
    }

    /* compressor: knob 127 = threshold -30 dB, 2:1, make-up +7.5 dB */
    {
        float in_db[3] = {-40.0f, -20.0f, -6.0f}, out[3];
        int k;
        for (k = 0; k < 3; k++) {
            mx_strip_init(&s, 0);
            mx_strip_set(&s, MXS_COMP, 127);
            sine(L, N, 1000.0f, in_db[k]);
            run_strip(&s, L, 0, N);
            out[k] = rms_db(L, N / 2, N) + 3.0103f;
        }
        CHECK(fabsf(out[0] - (-40.0f + 7.5f)) < 0.5f, "COMP below threshold: only make-up (%.2f dB)", out[0]);
        /* peak detector: a sine's peak is its RMS + 3 dB, so -20 dB RMS peaks at -17 */
        g = (out[2] - out[1]) / 14.0f;
        CHECK(fabsf(g - 0.5f) < 0.05f, "COMP slope above threshold: %.3f (expect 0.5, 2:1)", g);
    }
    {
        /* attack: time to reach 63 % of the final reduction, small vs large overshoot */
        float t_small, t_large;
        int k;
        for (k = 0; k < 2; k++) {
            float final_gr, t = -1;
            mx_strip_init(&s, 0);
            mx_strip_set(&s, MXS_COMP, k ? 127 : 20);
            for (i = 0; i < N; i++)
                L[i] = 0.9f;
            mx_strip_process(&s, L, 0, N);
            final_gr = s.gr_w;
            mx_strip_init(&s, 0);
            mx_strip_set(&s, MXS_COMP, k ? 127 : 20);
            for (i = 0; i < FS && t < 0; i++) {
                float x = 0.9f;
                mx_strip_process(&s, &x, 0, 1);
                if (s.gr_w >= 0.632f * final_gr)
                    t = (float)i / FS * 1000.0f;
            }
            if (k)
                t_large = t;
            else
                t_small = t;
        }
        CHECK(t_large < t_small && t_large > 4.0f && t_small < 40.0f,
              "COMP attack program-dependent: %.1f ms (large) < %.1f ms (small)", t_large, t_small);
    }
    {
        float gl, gr;
        mx_strip_init(&s, 0);
        mx_strip_fader(&s, &gl, &gr);
        CHECK(gl == 1.0f && gr == 1.0f, "fader 100, centre: unity both sides");
        mx_strip_set(&s, MXS_FADER, 127);
        mx_strip_fader(&s, &gl, &gr);
        CHECK(fabsf(20.0f * log10f(gl) - 10.0f) < 0.01f, "fader top: +10 dB");
        mx_strip_set(&s, MXS_MUTE, 1);
        mx_strip_fader(&s, &gl, &gr);
        CHECK(gl == 0.0f && gr == 0.0f, "mute");
    }
}

static float bus_out_db(int mode, int ratio, float in_db, int thr)
{
    mx_buscomp_t c;
    mx_buscomp_init(&c);
    mx_buscomp_set(&c, MXB_IN, 1);
    mx_buscomp_set(&c, MXB_MODE, mode);
    mx_buscomp_set(&c, MXB_RATIO, ratio);
    mx_buscomp_set(&c, MXB_THRESH, thr);
    mx_buscomp_set(&c, MXB_RELEASE, 0);   /* 0.1 s, as measured (the release leak sets how much of the reduction holds) */
    sine(L, N, 1000.0f, in_db);
    memcpy(R, L, sizeof L);
    mx_buscomp_process(&c, L, R, N);
    return rms_db(L, N / 2, N) + 3.0103f;
}

static void test_bus(void)
{
    mx_buscomp_t c;
    int i, same = 1;
    static const float want[3] = {2.0f, 4.0f, 10.0f};
    printf("bus compressor\n");
    mx_buscomp_init(&c);
    for (i = 0; i < N; i++) {
        L0[i] = L[i] = 0.8f * sinf((float)i * 0.02f);
        R0[i] = R[i] = 0.5f * sinf((float)i * 0.05f);
    }
    mx_buscomp_process(&c, L, R, N);
    for (i = 0; i < N; i++)
        same &= L[i] == L0[i] && R[i] == R0[i];
    CHECK(same, "IN off: exact bypass");
    {
        /* the static curve, as measured on the circuit-faithful emulation the model is fitted to
         * (tests/fixtures/buscomp/glue/static.csv, threshold -20, 1 kHz RMS levels in and out; the
         * SSL circuit's ratios are nominal: about 1.7 / 3.2 / 5.3 measured well over threshold) */
        static const float in[3] = {-12.0f, -6.0f, 0.0f};
        static const float out[3][3] = {{-16.9f, -12.7f, -8.6f}, {-16.2f, -13.5f, -11.2f}, {-16.6f, -15.0f, -13.7f}};
        int k;
        for (k = 0; k < 3; k++)
            for (i = 0; i < 3; i++) {
                float o = bus_out_db(1, k, in[i] + 3.0103f, 64) - 3.0103f + 0.16f;   /* (sine(): peak dB; pot 64 = -20.16 dB) */
                CHECK(fabsf(o - out[k][i]) < 0.6f, "%g:1, %g dBFS in -> %.2f (measured %.1f)", want[k], in[i], o, out[k][i]);
            }
        {
            float a = bus_out_db(0, 0, 0.0f + 3.0103f, 64), b = bus_out_db(1, 1, 0.0f + 3.0103f, 64);
            CHECK(fabsf(a - b) < 0.3f, "BASIC is FULL at 4:1, 30 ms (%.2f vs %.2f)", a, b);
        }
    }
    {
        /* AUTO: after a 50 ms burst the reduction falls faster than after a 3 s one */
        float rem[2];
        int k;
        for (k = 0; k < 2; k++) {
            int burst = k ? 3 * FS : FS / 20, j;
            mx_buscomp_init(&c);
            mx_buscomp_set(&c, MXB_IN, 1);
            mx_buscomp_set(&c, MXB_THRESH, 127);
            mx_buscomp_set(&c, MXB_RELEASE, 4);
            for (j = 0; j < burst; j++) {
                float l = 0.7f, r = 0.7f;
                mx_buscomp_process(&c, &l, &r, 1);
            }
            {
                float g0 = c.v1 + c.v2;
                for (j = 0; j < FS / 5; j++) {
                    float l = 0.0f, r = 0.0f;
                    mx_buscomp_process(&c, &l, &r, 1);
                }
                rem[k] = (c.v1 + c.v2) / (g0 > 0 ? g0 : 1);
            }
        }
        CHECK(rem[0] < rem[1], "AUTO release: short burst %.2f left vs long burst %.2f after 200 ms", rem[0], rem[1]);
    }
    {
        int ok = 1;
        mx_buscomp_init(&c);
        mx_buscomp_set(&c, MXB_IN, 1);
        mx_buscomp_set(&c, MXB_MODE, 1);
        mx_buscomp_set(&c, MXB_RATIO, 2);
        mx_buscomp_set(&c, MXB_ATTACK, 0);
        mx_buscomp_set(&c, MXB_RELEASE, 0);
        mx_buscomp_set(&c, MXB_THRESH, 127);
        mx_buscomp_set(&c, MXB_MAKEUP, 127);
        mx_buscomp_set(&c, MXB_SCHPF, 3);
        for (i = 0; i < N; i++)
            L[i] = R[i] = (i / 100) & 1 ? 4.0f : -4.0f;
        mx_buscomp_process(&c, L, R, N);
        for (i = 0; i < N; i++)
            ok &= isfinite(L[i]) && fabsf(L[i]) < 100.0f;
        CHECK(ok, "extreme settings on a +12 dB square: finite and bounded");
    }
}

static void timing(void)
{
    mx_strip_t s;
    mx_buscomp_t c;
    clock_t t0;
    int rep;
    double ns;
    mx_strip_init(&s, 1);
    mx_strip_set(&s, MXS_HPF, 1);
    mx_strip_set(&s, MXS_LF, 90);
    mx_strip_set(&s, MXS_MF, 40);
    mx_strip_set(&s, MXS_HF, 100);
    mx_strip_set(&s, MXS_COMP, 80);
    mx_strip_set(&s, MXS_DRIVE, 30);
    mx_buscomp_init(&c);
    mx_buscomp_set(&c, MXB_IN, 1);
    sine(L, N, 220.0f, -6.0f);
    memcpy(R, L, sizeof L);
    t0 = clock();
    for (rep = 0; rep < 20; rep++)
        mx_strip_process(&s, L, R, N);
    ns = (double)(clock() - t0) / CLOCKS_PER_SEC * 1e9 / (20.0 * N);
    printf("  info: stereo strip, everything on: %.1f ns/sample on this host\n", ns);
    t0 = clock();
    for (rep = 0; rep < 20; rep++)
        mx_buscomp_process(&c, L, R, N);
    ns = (double)(clock() - t0) / CLOCKS_PER_SEC * 1e9 / (20.0 * N);
    printf("  info: bus compressor: %.1f ns/sample on this host\n", ns);
}

int main(void)
{
    test_strip();
    test_drive();
    test_bus();
    timing();
    printf(fails ? "mixer: %d FAILED\n" : "mixer: all ok\n", fails);
    return fails != 0;
}
