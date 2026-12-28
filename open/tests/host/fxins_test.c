/* SPDX-License-Identifier: GPL-3.0-only */
/* The insert slots (fxins.c):
 *  - OFF, and MIX 0, leave the signal untouched (bit-exact);
 *  - CLIP: transparent below the clip point at DRIVE 0; never past CEIL; KNEE 0 and 127 differ; the
 *    antiderivative keeps a hard-driven high tone's aliases well under a naive clipper's;
 *  - FATTEN: about unity at FAT 0 for a quiet signal; at FAT 127 a loud drum loop comes out about as
 *    loud but denser (lower crest factor); COLOR tilts the result brighter or darker;
 *  - stays finite on silence, full scale and mono strips; host time per sample (information only). */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdlib.h>
#include "../../firmware/src/dsp/fxins.h"

static int fails;
static const char *const TRASH_NAMES[4] = {"FUZZ", "TUBE", "RECT", "FOLD"};
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("  FAIL: "); } else printf("  ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)
#define FS 44100
#define N FS

static float L[N], R[N], L0[N], R0[N];

static void setup(fxins_t *s, int model)
{
    fxins_init(s);
    fxins_set(s, FXI_MODEL, model);
    for (int k = FXI_P1; k < FXI_NPOTS; k++)
        fxins_set(s, k, fxins_param(model, k)->def);
}

static void run(fxins_t *s, int stereo)
{
    for (int i = 0; i < N; i += 128)
        fxins_process(s, L + i, stereo ? R + i : 0, N - i < 128 ? N - i : 128);
}

static float peak(const float *x) { float p = 0; for (int i = 0; i < N; i++) p = fmaxf(p, fabsf(x[i])); return p; }
static float rms(const float *x) { double e = 0; for (int i = 0; i < N; i++) e += (double)x[i] * x[i]; return (float)sqrt(e / N); }
static float hf_share(const float *x)
{
    double h = 0, a = 0;
    for (int i = 1; i < N; i++) { double d = x[i] - x[i - 1]; h += d * d; a += (double)x[i] * x[i]; }
    return (float)(h / a);
}
/* energy of x away from the harmonics of f0 (bins within 3 Hz of k*f0 excluded): a crude alias meter */
static double off_harm(const float *x, float f0)
{
    double e = 0;
    for (int b = 50; b < 20000; b += 25) {
        double re = 0, im = 0, w = 2 * M_PI * b / FS, m;
        int k;
        m = fmod(b, f0);
        if (m < 30 || f0 - m < 30)
            continue;
        for (k = 0; k < N; k++) { re += x[k] * cos(w * k); im -= x[k] * sin(w * k); }
        e += re * re + im * im;
        (void)k;
    }
    return e;
}

static void loop(float *x, float amp)
{
    /* a drum-ish loop: decaying 60 Hz kick every 0.25 s plus noise hats */
    uint32_t r = 1;
    for (int i = 0; i < N; i++) {
        int t = i % (FS / 4);
        r = r * 1103515245u + 12345u;
        x[i] = amp * (0.8f * expf(-t / 4000.0f) * sinf(2 * (float)M_PI * 60.0f * t / FS) +
                      0.2f * expf(-(i % (FS / 8)) / 600.0f) * ((float)(r >> 16 & 0x7fff) / 16384.0f - 1.0f));
    }
}

/* a steady tone through model m (pot p set to v, if p >= 0): its gain in dB over the second half */
static float tone_gain(fxins_t *s, int m, float amp, int p, int v)
{
    double e = 0;
    int i;
    for (i = 0; i < N; i++) L[i] = amp * sinf(2 * (float)M_PI * 300.0f * i / FS);
    setup(s, m);
    if (p >= 0)
        fxins_set(s, p, v);
    run(s, 0);
    for (i = N / 2; i < N; i++) e += (double)L[i] * L[i];
    return 20.0f * log10f((float)sqrt(e / (N / 2)) / (amp / sqrtf(2.0f)));
}

/* the level of x's component at hz over the second half, dB re full-scale sine (Goertzel) */
static float tone_db(const float *x, float hz)
{
    double re = 0, im = 0, w = 2 * M_PI * hz / FS;
    for (int k = N / 2; k < N; k++) { re += x[k] * cos(w * k); im -= x[k] * sin(w * k); }
    return (float)(20 * log10(2 * sqrt(re * re + im * im) / (N / 2) + 1e-12));
}
/* model m's gain at hz for a quiet sine (pots p[0..3] = P1..P4, -1 leaves the default) */
static float eq_gain(fxins_t *s, int m, const int *p, float hz)
{
    for (int i = 0; i < N; i++) L[i] = 0.01f * sinf(2 * (float)M_PI * hz * i / FS);
    setup(s, m);
    for (int k = 0; k < 4; k++) if (p[k] >= 0) fxins_set(s, FXI_P1 + k, p[k]);
    run(s, 0);
    return tone_db(L, hz) - 20 * log10f(0.01f);
}
/* model m's harmonics: the 2nd and the 3rd relative to the fundamental, dB, on a sine of amp at f0 */
static void harm(fxins_t *s, int m, const int *p, float amp, float f0, float *h2, float *h3)
{
    float f;
    for (int i = 0; i < N; i++) L[i] = amp * sinf(2 * (float)M_PI * f0 * i / FS);
    setup(s, m);
    for (int k = 0; k < 4; k++) if (p[k] >= 0) fxins_set(s, FXI_P1 + k, p[k]);
    run(s, 0);
    f = tone_db(L, f0);
    *h2 = tone_db(L, 2 * f0) - f;
    *h3 = tone_db(L, 3 * f0) - f;
}

int main(void)
{
    fxins_t s;
    int i, ok;
    printf("fxins\n  state: %u B per insert\n", (unsigned)sizeof(fxins_t));
    loop(L0, 0.7f);
    for (i = 0; i < N; i++) R0[i] = L0[(i + 77) % N];

    for (int m = 0; m < 2; m++) {
        memcpy(L, L0, sizeof L); memcpy(R, R0, sizeof R);
        setup(&s, m ? FXI_FATTEN : FXI_OFF);
        if (m)
            fxins_set(&s, FXI_MIX, 0);
        run(&s, 1);
        CHECK(!memcmp(L, L0, sizeof L) && !memcmp(R, R0, sizeof R), "%s leaves the signal untouched", m ? "MIX 0" : "OFF");
    }

    /* CLIP */
    for (i = 0; i < N; i++) L[i] = 0.5f * sinf(2 * (float)M_PI * 440.0f * i / FS), L0[i] = L[i];
    setup(&s, FXI_CLIP);
    fxins_set(&s, FXI_P2, 0);
    run(&s, 0);
    {
        float e = 0;
        for (i = 1; i < N; i++) e = fmaxf(e, fabsf(L[i] - 0.5f * (L0[i] + L0[i - 1])));
        CHECK(e < 1e-4f, "CLIP: DRIVE 0, KNEE 0, below the clip point: transparent (half-sample delay, err %.1e)", e);
    }
    for (i = 0; i < N; i++) L[i] = 0.9f * sinf(2 * (float)M_PI * 440.0f * i / FS);
    setup(&s, FXI_CLIP);
    fxins_set(&s, FXI_P1, 127); fxins_set(&s, FXI_P3, 0);
    run(&s, 0);
    CHECK(peak(L) <= powf(10, -12 / 20.0f) * 1.001f, "CLIP: CEIL 0 holds -12 dBFS (peak %.1f dBFS)", 20 * log10f(peak(L)));
    {
        float h0, h1;
        for (i = 0; i < N; i++) L[i] = 0.9f * sinf(2 * (float)M_PI * 440.0f * i / FS);
        setup(&s, FXI_CLIP); fxins_set(&s, FXI_P1, 90); fxins_set(&s, FXI_P2, 0); run(&s, 0); h0 = hf_share(L);
        for (i = 0; i < N; i++) L[i] = 0.9f * sinf(2 * (float)M_PI * 440.0f * i / FS);
        setup(&s, FXI_CLIP); fxins_set(&s, FXI_P1, 90); fxins_set(&s, FXI_P2, 127); run(&s, 0); h1 = hf_share(L);
        CHECK(h1 < h0 * 0.9f, "CLIP: KNEE 127 is softer than KNEE 0 (HF share %.4f vs %.4f)", h1, h0);
    }
    {
        const float f0 = 5512.5f * 1.37f;               /* a high tone, hard driven */
        double ea, en;
        for (i = 0; i < N; i++) L[i] = 0.9f * sinf(2 * (float)M_PI * f0 * i / FS);
        for (i = 0; i < N; i++) L0[i] = fminf(1.0f, fmaxf(-1.0f, L[i] * powf(10, 24 / 20.0f)));   /* naive */
        setup(&s, FXI_CLIP); fxins_set(&s, FXI_P1, 127); fxins_set(&s, FXI_P2, 0);
        run(&s, 0);
        ea = off_harm(L, f0); en = off_harm(L0, f0);
        CHECK(ea < en * 0.5, "CLIP: aliases %.1f dB under a naive clipper's", 10 * log10(ea / en));
    }
    /* a quiet low tone keeps clean: what is left between 5 and 16 kHz (it was a hiss near -80 dBFS, swelling as a note
     * died away: the averaged curve lost to single-precision rounding) */
    for (int f = 0; f < 3; f++) {
        static const float HZ[] = {55.0f, 110.0f, 440.0f}, AMP[] = {0.03f, 0.03f, 0.01f};
        double e = 0;
        for (i = 0; i < N; i++) L[i] = AMP[f] * sinf(2 * (float)M_PI * HZ[f] * i / FS);
        setup(&s, FXI_CLIP);
        run(&s, 0);
        for (i = N / 2 + 3; i < N; i++) {                /* the 3rd difference: 5 kHz up comes through, the tone does not */
            double d = (double)L[i] - 3.0 * L[i - 1] + 3.0 * L[i - 2] - L[i - 3];
            e += d * d;
        }
        e = 10 * log10(e / (N / 2 - 3) / 20.0 + 1e-30);  /* (white noise comes out 20 times as strong) */
        CHECK(e < -110.0, "CLIP: a quiet %.0f Hz tone: hiss %.0f dBFS", (double)HZ[f], e);
    }

    /* FATTEN */
    for (i = 0; i < N; i++) L[i] = 0.02f * sinf(2 * (float)M_PI * 200.0f * i / FS), L0[i] = L[i];
    setup(&s, FXI_FATTEN);
    fxins_set(&s, FXI_P1, 0);
    run(&s, 0);
    CHECK(fabsf(rms(L) / rms(L0) - 1.0f) < 0.02f, "FATTEN: FAT 0, quiet: about unity (%.3f)", rms(L) / rms(L0));
    loop(L0, 0.5f);
    memcpy(L, L0, sizeof L);
    setup(&s, FXI_FATTEN);
    fxins_set(&s, FXI_P1, 127);
    run(&s, 0);
    {
        float dl = 20 * log10f(rms(L) / rms(L0)), c0 = peak(L0) / rms(L0), c1 = peak(L) / rms(L);
        CHECK(fabsf(dl) < 6.0f && c1 < c0 * 0.6f, "FATTEN: FAT 127 about as loud (%+.1f dB), denser (crest %.2f -> %.2f)", dl, c0, c1);
    }
    {
        float hd, hb;
        memcpy(L, L0, sizeof L); setup(&s, FXI_FATTEN); fxins_set(&s, FXI_P1, 100); fxins_set(&s, FXI_P2, 0); run(&s, 0); hd = hf_share(L);
        memcpy(L, L0, sizeof L); setup(&s, FXI_FATTEN); fxins_set(&s, FXI_P1, 100); fxins_set(&s, FXI_P2, 127); run(&s, 0); hb = hf_share(L);
        CHECK(hb > hd * 1.3f, "FATTEN: COLOR 127 brighter than COLOR 0 (HF share %.4f vs %.4f)", hb, hd);
    }

    /* dynamics: each compressor at its defaults turns a loud tone down more than a quiet one (that is what
     * compressing is); then each one's own character */
    {
        static const int DYN[] = {FXI_CHCOMP, FXI_FET, FXI_OPTO, FXI_VARIMU, FXI_VCA, FXI_LISTEN};
        for (int k = 0; k < (int)(sizeof DYN / sizeof DYN[0]); k++) {
            int m = DYN[k];
            float gl = tone_gain(&s, m, 0.5f, -1, 0), gq = tone_gain(&s, m, 0.003f, -1, 0);
            CHECK(gl < gq - 3.0f && fabsf(gq) < (m == FXI_LISTEN ? 36.0f : 13.0f),   /* (LISTEN brings everything up) */
                  "%s: a loud tone %+.1f dB, a quiet one %+.1f dB",
                  fxins_param(m, FXI_MODEL)->names[m], gl, gq);
        }
    }
    {   /* VCA past INF: louder in, quieter out */
        float a = tone_gain(&s, FXI_VCA, 0.1f, FXI_P2, 127) + 20 * log10f(0.1f);
        float b = tone_gain(&s, FXI_VCA, 0.4f, FXI_P2, 127) + 20 * log10f(0.4f);
        CHECK(b < a, "VCA: RATIO 127 is a negative ratio (+12 dB in: %+.1f dB out)", b - a);
    }
    {   /* FET: ALL squeezes harder than 4:1 */
        float g4 = tone_gain(&s, FXI_FET, 0.5f, FXI_P2, 0), ga = tone_gain(&s, FXI_FET, 0.5f, FXI_P2, 4);
        CHECK(ga < g4 - 1.0f, "FET: ALL squeezes harder than 4:1 (%+.1f vs %+.1f dB)", ga, g4);
    }
    {   /* OPTO: the release is two-stage: 0.3 s after a long loud burst it still holds more than after a short one */
        float g[2];
        for (int pass = 0; pass < 2; pass++) {
            int burst = pass ? FS / 20 : FS * 2 / 5, a0 = burst + FS * 3 / 10;
            float e = 0;
            for (i = 0; i < N; i++) L[i] = (i < burst ? 0.5f : 0.02f) * sinf(2 * (float)M_PI * 300.0f * i / FS);
            setup(&s, FXI_OPTO); fxins_set(&s, FXI_P1, 110);
            run(&s, 0);
            for (i = a0; i < a0 + 2205; i++) e += L[i] * L[i];
            g[pass] = 20 * log10f(sqrtf(e / 2205) / (0.02f / sqrtf(2.0f)));
        }
        CHECK(g[0] < g[1] - 0.5f, "OPTO: holds longer after a long burst (0.3 s later: %+.1f dB vs %+.1f dB)", g[0], g[1]);
    }
    {   /* TRANS: centred, nothing; ATTACK up raises the crest factor, SUSTAIN up the body */
        float c0, ca, r0, rs;
        loop(L0, 0.3f);
        memcpy(L, L0, sizeof L); setup(&s, FXI_TRANS); run(&s, 0); c0 = peak(L) / rms(L); r0 = rms(L);
        memcpy(L, L0, sizeof L); setup(&s, FXI_TRANS); fxins_set(&s, FXI_P1, 127); run(&s, 0); ca = peak(L) / rms(L);
        memcpy(L, L0, sizeof L); setup(&s, FXI_TRANS); fxins_set(&s, FXI_P2, 127); run(&s, 0); rs = rms(L);
        CHECK(!memcmp(L0, L0, 4) && fabsf(r0 / rms(L0) - 1.0f) < 1e-4f, "TRANS: at the centre it does nothing (%.5f)", r0 / rms(L0));
        CHECK(ca > c0 * 1.15f && rs > r0 * 1.2f, "TRANS: ATTACK + punchier (crest %.2f -> %.2f), SUSTAIN + fuller (%+.1f dB)",
              c0, ca, 20 * log10f(rs / r0));
    }
    {   /* CH COMP's gate: a quiet tail under GATE is cut */
        float e = 0;
        for (i = 0; i < N; i++) L[i] = (i < FS / 4 ? 0.5f : 0.001f) * sinf(2 * (float)M_PI * 300.0f * i / FS);
        setup(&s, FXI_CHCOMP); fxins_set(&s, FXI_P2, 0); fxins_set(&s, FXI_P4, 64);
        run(&s, 0);
        for (i = N / 2; i < N; i++) e += L[i] * L[i];
        e = sqrtf(e / (N / 2)) / (0.001f / sqrtf(2.0f));
        CHECK(e < 0.05f, "CH COMP: GATE cuts a -60 dBFS tail by %.0f dB", -20 * log10f(e));
    }

    /* EQ and colour */
    {
        int lf[4] = {127, 64, 64, 64}, mf[4] = {64, 127, 64, 64}, hf[4] = {64, 64, 64, 127};
        loop(L0, 0.3f); memcpy(L, L0, sizeof L); memcpy(R, L0, sizeof R);
        setup(&s, FXI_CHEQ); run(&s, 1);
        CHECK(!memcmp(L, L0, sizeof L), "CH EQ: flat is bit-exact");
        float g1 = eq_gain(&s, FXI_CHEQ, lf, 40), g2 = eq_gain(&s, FXI_CHEQ, mf, 200.0f * powf(2, 64 / 127.0f * 5.129283f)),
              g3 = eq_gain(&s, FXI_CHEQ, hf, 16000);
        CHECK(g1 > 12 && g2 > 14 && g3 > 12, "CH EQ: LF +%.1f dB at 40 Hz, MF +%.1f dB at its centre, HF +%.1f dB at 16 kHz", g1, g2, g3);
    }
    {
        int trick[4] = {127, 127, 0, 0}, hi[4] = {0, 0, 127, 0}, cut[4] = {0, 0, 0, 127};
        float b = eq_gain(&s, FXI_TUBEEQ, trick, 50), d = eq_gain(&s, FXI_TUBEEQ, trick, 150);
        float h = eq_gain(&s, FXI_TUBEEQ, hi, 10000), c = eq_gain(&s, FXI_TUBEEQ, cut, 16000);
        CHECK(b > 5 && d < -1, "TUBE EQ: boost + atten together: %+.1f dB at 50 Hz, %+.1f dB at 150 Hz (the trick)", b, d);
        CHECK(h > 12 && c < -8, "TUBE EQ: HI BOOST %+.1f dB at 10 kHz, HI ATTEN %+.1f dB at 16 kHz", h, c);
    }
    {
        int lo[4] = {0, 0, -1, -1}, hi[4] = {127, 0, -1, -1}, loss[4] = {0, 0, 127, -1}, bump[4] = {0, 127, 0, -1};
        float h2a, h3a, h2b, h3b;
        harm(&s, FXI_TAPESAT, lo, 0.3f, 200, &h2a, &h3a);
        harm(&s, FXI_TAPESAT, hi, 0.3f, 200, &h2b, &h3b);
        CHECK(h3b > h3a + 10, "TAPE: DRIVE 127 saturates (3rd harmonic %.0f -> %.0f dB)", h3a, h3b);
        CHECK(eq_gain(&s, FXI_TAPESAT, loss, 12000) < -3 && eq_gain(&s, FXI_TAPESAT, bump, 62) > 3,
              "TAPE: HF LOSS rolls off the top, BUMP lifts ~60 Hz");
    }
    {
        int vca[4] = {90, 0, 64, 64}, xfm[4] = {90, 127, 64, 64};
        float a2, a3, b2, b3;
        harm(&s, FXI_CONSOLE, vca, 0.2f, 200, &a2, &a3);
        harm(&s, FXI_CONSOLE, xfm, 0.2f, 200, &b2, &b3);
        CHECK(b2 > a2 + 20, "CONSOLE: CHARACTER 127 adds even harmonics (2nd %.0f -> %.0f dB)", a2, b2);
    }
    /* pedals: each one distorts a moderate tone hard and stays bounded */
    {
        static const int PED[] = {FXI_RAT, FXI_SCREAM, FXI_MUFF};
        int dflt[4] = {-1, -1, -1, -1};
        for (int k = 0; k < 3; k++) {
            float h2, h3;
            harm(&s, PED[k], dflt, 0.1f, PED[k] == FXI_SCREAM ? 1000.0f : 220.0f, &h2, &h3);   /* (it boosts mids only) */
            CHECK(h3 > -30 && peak(L) < 2.5f, "%s: 3rd harmonic %.0f dB, peak %.2f", fxins_param(PED[k], FXI_MODEL)->names[PED[k]], h3, peak(L));
        }
        {
            int open_[4] = {64, 0, 64, 0}, dark[4] = {64, 127, 64, 0};
            float hb, hd;
            loop(L0, 0.3f);
            memcpy(L, L0, sizeof L); setup(&s, FXI_RAT); for (int k = 0; k < 4; k++) fxins_set(&s, FXI_P1 + k, open_[k]); run(&s, 0); hb = hf_share(L);
            memcpy(L, L0, sizeof L); setup(&s, FXI_RAT); for (int k = 0; k < 4; k++) fxins_set(&s, FXI_P1 + k, dark[k]); run(&s, 0); hd = hf_share(L);
            CHECK(hd < hb * 0.3f, "RAT: FILTER clockwise is darker (HF share %.4f vs %.4f)", hd, hb);
        }
    }

    /* the fattener family */
    {
        float gl = tone_gain(&s, FXI_OTT, 0.5f, -1, 0), gq = tone_gain(&s, FXI_OTT, 0.003f, -1, 0);
        CHECK(gq > gl + 10, "OTT: quiet up (%+.1f dB), loud down (%+.1f dB)", gq, gl);
        gl = tone_gain(&s, FXI_DEVIL, 0.5f, -1, 0); gq = tone_gain(&s, FXI_DEVIL, 0.003f, -1, 0);
        CHECK(gq > gl + 10, "DEVIL: squashes everything to one level (%+.1f vs %+.1f dB)", gq, gl);
        gl = tone_gain(&s, FXI_PUNCH, 0.5f, -1, 0); gq = tone_gain(&s, FXI_PUNCH, 0.003f, -1, 0);
        CHECK(gq > gl + 3, "PUNCH: compresses (%+.1f vs %+.1f dB)", gq, gl);
        gl = tone_gain(&s, FXI_CRUSH, 0.5f, FXI_P3, 127); gq = tone_gain(&s, FXI_CRUSH, 0.003f, FXI_P3, 127);
        CHECK(gq > gl + 3, "CRUSH: COMP compresses (%+.1f vs %+.1f dB)", gq, gl);
    }
    {
        float mn = 1e9f, mx = 0;
        fxins_clock(22050.0f, 0.0f);                    /* 120 BPM */
        for (i = 0; i < N; i++) L[i] = 0.5f;
        setup(&s, FXI_PUMP);
        for (i = 0; i < N; i += 128) {
            fxins_clock(22050.0f, (float)i / 22050.0f);
            fxins_process(&s, L + i, 0, 128);
        }
        for (i = 0; i < N; i++) { mn = fminf(mn, L[i]); mx = fmaxf(mx, L[i]); }
        CHECK(mx > 0.45f && mn < 0.15f, "PUMP: ducks to the beat (%.2f .. %.2f)", mn, mx);
    }
    {
        int t_[4] = {90, 3, 64, 0}, a_[4] = {90, 0, 64, 0};
        float a2, a3, b2, b3;
        harm(&s, FXI_DECAP, a_, 0.2f, 200, &a2, &a3);
        harm(&s, FXI_DECAP, t_, 0.2f, 200, &b2, &b3);
        CHECK(b2 > a2 + 20 && a3 > -40, "DECAP: A is odd (3rd %.0f dB), T adds even (2nd %.0f -> %.0f dB)", a3, a2, b2);
        for (int k = 0; k < 4; k++) {
            int tr[4] = {90, k, 64, 64};
            harm(&s, FXI_TRASH, tr, 0.2f, 500, &a2, &a3);
            CHECK(fmaxf(a2, a3) > -25, "TRASH %s: distorts (2nd %.0f, 3rd %.0f dB)", TRASH_NAMES[k], a2, a3);
        }
        for (int k = 0; k < 5; k++) {
            int sa[4] = {110, k, 64, 64};
            harm(&s, FXI_SATURN, sa, 0.2f, 300, &a2, &a3);
            CHECK(fmaxf(a2, a3) > -40, "SATURN style %d: saturates (2nd %.0f, 3rd %.0f dB)", k, a2, a3);
        }
    }
    {
        float h0, hb, hf;
        loop(L0, 0.3f);
        h0 = hf_share(L0);
        memcpy(L, L0, sizeof L); setup(&s, FXI_ONEKNOB); fxins_set(&s, FXI_P1, 127); fxins_set(&s, FXI_P2, 1); run(&s, 0); hb = hf_share(L);
        memcpy(L, L0, sizeof L); setup(&s, FXI_ONEKNOB); fxins_set(&s, FXI_P1, 127); fxins_set(&s, FXI_P2, 4); run(&s, 0); hf = hf_share(L);
        CHECK(hb > h0 * 1.5f && hf < h0 * 0.2f, "ONEKNOB: BRIGHTER brighter, FILTER darker (HF share %.4f, %.4f, %.4f)", h0, hb, hf);
    }

    /* modulation and lo-fi */
    {
        static int16_t mem[2 * FXI_MOD_LEN];
        float dmax = 0;
        for (i = 0; i < N; i++) L[i] = R[i] = 0.3f * sinf(2 * (float)M_PI * 440.0f * i / FS);
        setup(&s, FXI_CHORUS);
        run(&s, 1);
        CHECK(fabsf(L[N - 1] - 0.3f * sinf(2 * (float)M_PI * 440.0f * (N - 1) / FS)) < 1e-6f, "CHORUS: without its memory it passes through");
        for (i = 0; i < N; i++) L[i] = R[i] = 0.3f * sinf(2 * (float)M_PI * 440.0f * i / FS);
        setup(&s, FXI_CHORUS);
        fxins_attach(&s, mem, sizeof mem);
        run(&s, 1);
        for (i = N / 2; i < N; i++) dmax = fmaxf(dmax, fabsf(L[i] - R[i]));
        CHECK(dmax > 0.05f, "CHORUS: the two sides move apart (max L-R %.3f)", dmax);
        for (i = 0; i < N; i++) L[i] = R[i] = 0.0f;
        L[FS / 2] = R[FS / 2] = 1.0f;
        setup(&s, FXI_FLANGE); fxins_set(&s, FXI_P2, 0); fxins_set(&s, FXI_P3, 64); fxins_set(&s, FXI_P4, 127);
        fxins_attach(&s, mem, sizeof mem);
        run(&s, 1);
        {
            int at = 0; float pk = 0;
            for (i = FS / 2 + 10; i < FS / 2 + 400; i++) if (fabsf(L[i]) > pk) { pk = fabsf(L[i]); at = i - FS / 2; }
            pk = fabsf(L[FS / 2 + at - 1]) + fabsf(L[FS / 2 + at]) + fabsf(L[FS / 2 + at + 1]);
            CHECK(abs(at - 220) < 4 && pk > 0.3f, "FLANGE: MANUAL 127, no depth: the echo at %d samples (5 ms = 220), sum %.2f", at, pk);
        }
        loop(L0, 0.3f);
        memcpy(L, L0, sizeof L);
        setup(&s, FXI_AUTOFILT); fxins_set(&s, FXI_P1, 10); fxins_set(&s, FXI_P3, 64);
        run(&s, 0);
        CHECK(hf_share(L) < hf_share(L0) * 0.1f, "AUTOFILT: low cutoff, no envelope: dark (HF share %.4f vs %.4f)", hf_share(L), hf_share(L0));
        memcpy(L, L0, sizeof L);
        setup(&s, FXI_PHASER);
        run(&s, 0);
        CHECK(peak(L) < 1.5f && fabsf(rms(L) / rms(L0) - 1.0f) < 0.5f, "PHASER: bounded, about the same level (%.2f)", rms(L) / rms(L0));
    }
    {
        int lv = 0;
        float img;
        for (i = 0; i < N; i++) L[i] = 0.5f * sinf(2 * (float)M_PI * 15000.0f * i / FS);
        setup(&s, FXI_SP12); fxins_set(&s, FXI_P1, 127);
        run(&s, 0);
        img = tone_db(L, 26040.0f - 15000.0f) - tone_db(L, 15000.0f);
        CHECK(img > -20, "SP12: 26.04 kHz with no anti-alias filter: a 15 kHz tone folds to 11.04 kHz (%.0f dB)", img);
        for (i = 0; i < N; i++) L[i] = 0.9f * sinf(2 * (float)M_PI * 50.0f * i / FS);
        setup(&s, FXI_BITS); fxins_set(&s, FXI_P1, 127); fxins_set(&s, FXI_P2, 0);
        run(&s, 0);
        for (i = 0; i < N; i++) lv |= L[i] > 0.5f ? 1 : L[i] < -0.5f ? 2 : fabsf(L[i]) < 1e-6f ? 4 : 8;
        CHECK(lv == 7, "BITS: 1 bit leaves -1, 0 and +1 only");
    }
    {
        float mn = 1e9f, mx = 0;
        for (i = 0; i < N; i++) L[i] = 0.5f;
        setup(&s, FXI_TREMOLO); fxins_set(&s, FXI_P2, 127);
        run(&s, 0);
        for (i = 0; i < N; i++) { mn = fminf(mn, L[i]); mx = fmaxf(mx, L[i]); }
        CHECK(mn < 0.02f && mx > 0.48f, "TREMOLO: DEPTH 127 swings all the way (%.2f .. %.2f)", mn, mx);
    }

    /* stability */
    ok = 1;
    for (int m = 1; m < FXI_NMODELS; m++) {
        for (i = 0; i < N; i++) L[i] = R[i] = (i / 1000) & 1 ? 1.0f : (i / 3000) & 1 ? 0.0f : -1.0f;
        setup(&s, m);
        fxins_set(&s, FXI_P1, 127);
        run(&s, 1);
        { int ok1 = 1; float pk = 0;
          for (i = 0; i < N; i++) { ok1 &= isfinite(L[i]) && isfinite(R[i]) && fabsf(L[i]) < 8.0f; pk = fmaxf(pk, fabsf(L[i])); }
          if (!ok1) printf("  (%s: peak %.2f)\n", fxins_param(m, FXI_MODEL)->names[m], pk);
          ok &= ok1; }
    }
    CHECK(ok, "every model: finite and bounded on full-scale squares and silence");
    {
        clock_t c0;
        for (int m = 1; m < FXI_NMODELS; m++) {
            loop(L, 0.5f); memcpy(R, L, sizeof R);
            setup(&s, m);
            c0 = clock();
            for (int k = 0; k < 10; k++) run(&s, 1);
            printf("  info: %s %.1f ns/stereo sample on this host\n", fxins_param(m, FXI_MODEL)->names[m],
                   (double)(clock() - c0) / CLOCKS_PER_SEC * 1e9 / (10.0 * N));
        }
    }
    printf(fails ? "fxins: %d FAILED\n" : "fxins: all ok\n", fails);
    return fails != 0;
}
