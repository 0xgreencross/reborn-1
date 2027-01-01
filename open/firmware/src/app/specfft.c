/* SPDX-License-Identifier: GPL-3.0-only */
/* The spectrum screen's sums (spectrum.c), a unit of their own: built for speed (tools/build.py O2_UNITS), as the
 * interface around them is built for size. They run in the main loop, in what the sound leaves of the CPU: with every
 * insert and compressor at work that is a sixth of it, and the curve moves only as often as these finish. */
#include "specfft.h"

#define N SPECFFT_N                               /* samples: N / 2 complex ones */
#define M (N / 2)
typedef float __attribute__((may_alias)) sf_t;
_Static_assert(M == 4096, "specfft: twelve bits to reverse, and a power of four");

static float cos_of(float x)                      /* 0 .. pi / 2; Taylor to x^12: exact to a float's last bits */
{
    const float y = x * x;
    return 1.0f - y * (1.0f / 2) * (1.0f - y * (1.0f / 12) * (1.0f - y * (1.0f / 30) * (1.0f - y * (1.0f / 56) *
           (1.0f - y * (1.0f / 90) * (1.0f - y * (1.0f / 132))))));
}

/* h: a ring of N samples, w: where the next one goes. z: SPECFFT_WORK floats to work in; after it z[2k] is bin k's
 * power, 0 <= k < N / 2, and z[1] bin N / 2's. Hann; a full-scale sine's bin is (32768 x N / 4 x 2) squared */
void specfft(void *work, const int16_t *h, uint32_t w)
{
    sf_t *const z = (sf_t *)work;
    const float u = 6.283185307f / N;
    float fc[32], fs[32], co[N / 128 + 1];
    uint8_t rev[64];
    int32_t i, k, len;
    for (i = 0; i < 32; i++) {                    /* Q(j): cos(2 pi j / N), j 0 .. N / 4, out of every 32nd and the 32 after it */
        fc[i] = cos_of((float)i * u);
        fs[i] = cos_of((float)(N / 4 - i) * u);
    }
    for (i = 0; i <= N / 128; i++)
        co[i] = cos_of((float)(32 * i) * u);
#define Q(j) ((j) == N / 4 ? 0.0f : co[(j) >> 5] * fc[(j) & 31] - co[N / 128 - ((j) >> 5)] * fs[(j) & 31])
    for (i = 0; i < 64; i++)                      /* six bits, reversed */
        rev[i] = (uint8_t)((i & 1) << 5 | (i & 2) << 3 | (i & 4) << 1 | (i & 8) >> 1 | (i & 16) >> 3 | (i & 32) >> 5);
    for (k = 0; k < 4; k++) {                     /* the window, a quarter turn at a time: its cosine is Q up or down, + or - */
        const int32_t d = k & 1 ? -1 : 1;
        const float g = k == 0 || k == 3 ? -0.5f : 0.5f;
        int32_t c = k & 1 ? N / 4 : 0;
        for (i = k * (N / 4); i < (k + 1) * (N / 4); i += 2, c += 2 * d) {
            const int32_t t = i >> 1;             /* (to its bit-reversed place) */
            sf_t *const p = z + 2 * ((int32_t)rev[t & 63] << 6 | rev[t >> 6]);
            p[0] = (float)h[(w + (uint32_t)i) & (N - 1)] * (0.5f + g * Q(c));
            p[1] = (float)h[(w + (uint32_t)i + 1u) & (N - 1)] * (0.5f + g * Q(c + d));
        }
    }
    /* two of the usual stages in one: four values at a time, three turns instead of four */
    for (i = 0; i < M; i += 4) {
        sf_t *const p = z + 2 * i;
        const float ar = p[0] + p[2], ai = p[1] + p[3], br = p[0] - p[2], bi = p[1] - p[3];
        const float cr = p[4] + p[6], ci = p[5] + p[7], dr = p[4] - p[6], di = p[5] - p[7];
        p[0] = ar + cr;
        p[1] = ai + ci;
        p[4] = ar - cr;
        p[5] = ai - ci;
        p[2] = br + di;
        p[3] = bi - dr;
        p[6] = br - di;
        p[7] = bi + dr;
    }
    for (len = 4; len < M; len *= 4)
        for (k = 0; k < len; k++) {
            const int32_t t = k * (N / 4 / len);
            const float c2 = Q(t), s2 = Q(N / 4 - t);     /* t < N / 4; twice and three times the angle out of these */
            const float c1 = c2 * c2 - s2 * s2, s1 = 2.0f * c2 * s2, c3 = c1 * c2 - s1 * s2, s3 = s1 * c2 + c1 * s2;
            for (i = k; i < M; i += 4 * len) {
                sf_t *const p0 = z + 2 * i, *const p1 = p0 + 2 * len, *const p2 = p1 + 2 * len, *const p3 = p2 + 2 * len;
                const float ur = p1[0] * c1 + p1[1] * s1, ui = p1[1] * c1 - p1[0] * s1;
                const float vr = p2[0] * c2 + p2[1] * s2, vi = p2[1] * c2 - p2[0] * s2;
                const float xr = p3[0] * c3 + p3[1] * s3, xi = p3[1] * c3 - p3[0] * s3;
                const float ar = p0[0] + ur, ai = p0[1] + ui, br = p0[0] - ur, bi = p0[1] - ui;
                const float cr = vr + xr, ci = vi + xi, dr = vr - xr, di = vi - xi;
                p0[0] = ar + cr;
                p0[1] = ai + ci;
                p2[0] = ar - cr;
                p2[1] = ai - ci;
                p1[0] = br + di;
                p1[1] = bi - dr;
                p3[0] = br - di;
                p3[1] = bi + dr;
            }
        }
    {   /* the real signal's bins out of the complex ones, k and N / 2 - k together */
        const float a = 2.0f * (z[0] + z[1]), b = 2.0f * (z[0] - z[1]);
        z[0] = a * a;
        z[1] = b * b;
    }
    for (k = 1; k <= M / 2; k++) {
        sf_t *const p = z + 2 * k, *const r = z + 2 * (M - k);
        const float c = Q(k), s = Q(N / 4 - k);
        const float er = p[0] + r[0], ei = p[1] - r[1], or = p[1] + r[1], oi = r[0] - p[0];
        const float tr = c * or + s * oi, ti = c * oi - s * or;
        p[0] = (er + tr) * (er + tr) + (ei + ti) * (ei + ti);
        r[0] = (er - tr) * (er - tr) + (ei - ti) * (ei - ti);
    }
}
