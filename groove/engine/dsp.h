/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Freestanding DSP helpers: no libm, so the same code builds for the FM-1
 * (PI32v2, single-precision FPU) and for WebAssembly. */
#ifndef GROOVE_DSP_H
#define GROOVE_DSP_H
#include <stdint.h>

#define G_PI 3.14159265f
#define G_INLINE static inline __attribute__((always_inline))

/* On the FM-1, audio code and the data it reads must sit in internal SRAM:
 * the flash is unavailable while user data is written. The audio path also
 * avoids float/integer division and libc calls, which would live in flash. */
#ifdef GROOVE_FM1
#define G_AUDIO __attribute__((section(".volatile_ram_code"), noinline, used))
#define G_AUDIO_DATA __attribute__((section(".volatile_ram.fm1"), aligned(4)))
#else
#define G_AUDIO
#define G_AUDIO_DATA
#endif

G_INLINE float g_clamp(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
G_INLINE float g_min(float a, float b) { return a < b ? a : b; }
G_INLINE float g_max(float a, float b) { return a > b ? a : b; }
G_INLINE float g_abs(float x) { return x < 0.0f ? -x : x; }

/* Soft saturator (cubic), smooth up to |x| = 1.5 where it reaches +-1. */
G_INLINE float g_tanh(float x)
{
    x = g_clamp(x, -1.5f, 1.5f);
    return x - 0.148148148f * x * x * x;
}

/* 1/x for x > 0 without a divide: exponent-trick seed + Newton steps. */
G_INLINE float g_rcp(float x)
{
    union { float f; int32_t i; } u; u.f = x;
    u.i = 0x7EF311C3 - u.i;
    float r = u.f;
    r = r * (2.0f - x * r);
    r = r * (2.0f - x * r);
    r = r * (2.0f - x * r);
    return r;
}

/* 2^x for x in roughly [-30, 30]; ~1e-4 relative error. */
G_INLINE float g_exp2(float x)
{
    if (x < -30.0f) return 0.0f;
    if (x > 30.0f) x = 30.0f;
    int i = (int)x; if ((float)i > x) --i;
    float f = x - (float)i;
    float p = 1.0f + f * (0.6931530f + f * (0.2401536f + f * (0.0558016f + f * (0.0089893f + f * 0.0018775f))));
    union { float f; int32_t i; } u; u.i = (i + 127) << 23;
    return p * u.f;
}

/* Sine of a phase in turns [0,1). Parabolic approximation with refinement. */
G_INLINE float g_sin_turn(float t)
{
    t -= (float)(int)t; if (t < 0.0f) t += 1.0f;
    float x = t * 2.0f - 1.0f;                 /* -1..1 maps -pi..pi */
    float y = 4.0f * x * (1.0f - g_abs(x));    /* inverted sine on -pi..pi */
    y = 0.225f * (y * g_abs(y) - y) + y;
    return -y;
}

/* MIDI note to Hz. */
G_INLINE float g_note_hz(float note) { return 440.0f * g_exp2((note - 69.0f) * (1.0f / 12.0f)); }

/* e^-k for small k >= 0, accurate where per-sample coefficients live. */
G_INLINE float g_exp_neg_small(float k)
{
    if (k > 0.25f) return g_exp2(-1.442695f * k);
    return 1.0f - k * (1.0f - k * (0.5f - k * (1.0f / 6.0f - k * (1.0f / 24.0f))));
}

/* Per-sample multiplier that decays by 60 dB in `seconds`. */
G_INLINE float g_decay_coef(float seconds, float rate)
{
    if (seconds <= 0.0f) return 0.0f;
    return g_exp_neg_small(6.907755f * g_rcp(seconds * rate));
}

/* One-pole smoothing factor with time constant `seconds`. */
G_INLINE float g_smooth_coef(float seconds, float rate)
{
    if (seconds <= 0.0f) return 1.0f;
    return 1.0f - g_exp_neg_small(g_rcp(seconds * rate));
}

/* PolyBLEP residual for band-limited steps; inv_dt = 1/dt. */
G_INLINE float g_blep(float t, float dt, float inv_dt)
{
    if (t < dt) { t *= inv_dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) * inv_dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

/* Zero a struct in place (no large temporaries, no libc). */
G_INLINE void g_zero(void *p, unsigned long n)
{
    volatile uint8_t *b = (volatile uint8_t *)p;
    while (n--) *b++ = 0;
}

/* Fast white noise, -1..1. */
G_INLINE float g_noise(uint32_t *state)
{
    *state = *state * 1664525u + 1013904223u;
    return (float)(int32_t)*state * (1.0f / 2147483648.0f);
}
#endif
