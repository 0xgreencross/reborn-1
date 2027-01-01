/* SPDX-License-Identifier: GPL-3.0-only */
/* SPECTRUM (HOME twice): the main output's spectrum, big. Also the small bars other pages show. Included by ui.c.
 *
 * As Ableton Live 12's Spectrum with the owner's settings, measured in Live with test tones (2026-12-25): block
 * 8192, Hann, the mono sum (L + R) / 2, a full-scale sine at 0 dB, a frame every 60 ms, no averaging, a line, MAX
 * held until PLAY, 10 Hz to 22.05 kHz (log), +40 to -140 dB. Several bins in a column: the highest; none: a cubic
 * through the four round it.
 *
 * Its memory is the canvas's. The screen is sent in rectangles of 80 rows at the most, so the canvas's last 16 KB
 * (CV_LENT) stay free: they hold the last 8192 samples, written by the audio interrupt while eng_hist points there.
 * cv_begin takes them back before anything that needs the whole canvas. The FFT works in the front of the canvas,
 * between two frames; what it finds is kept as a height a column. */
#include "specfft.h"
#define SP_N SPECFFT_N
#define SP_LO 34                                  /* the bins up to where every column has one of its own */
#define SPG_X 13                                  /* the glass */
#define SPG_W 214
#define SPG_Y 47
#define SPG_H 122
typedef float __attribute__((may_alias)) spf_t;
_Static_assert(CV_LENT == SP_N && EH_N == SP_N, "spectrum: the canvas's shares");
_Static_assert(SPECFFT_WORK * 2 <= CV_DRAW, "spectrum: the FFT's work space");
#define SP_Z ((spf_t *)(void *)cv_px)             /* the FFT's work space, then its powers */

static int16_t spx_mlo[SP_LO] X0X_POOL, spx_mx[SPG_W] X0X_POOL;   /* MAX: the low bins, the columns; 1/100 dB over -200 */
static uint8_t spx_c[SPG_W] X0X_POOL;             /* the last frame, as rows of the glass */
static uint32_t spx_n;                            /* counts the pictures: what a page works out of one is good until the next */
static uint8_t spx_was;
static uint32_t spx_ms;                           /* the last frame's time */
#define NBANDS 24
static uint8_t band_v[NBANDS] X0X_POOL;           /* the small bars: 0..255 */

/* the last 8192 samples' spectrum: every bin's power, in the front of the canvas */
static void spx_fft(void) { specfft(cv_px, (const int16_t *)(cv_px + CV_MAX - CV_LENT), eng_hist_w); }
static inline float spx_pow(int32_t k) { return k < SP_N / 2 ? SP_Z[2 * k] : SP_Z[1]; }
/* 1/100 dB over -200; a full-scale sine is 0 dB (its bin: 32768 x 8192 / 4, twice that out of specfft: 2^27) */
static int16_t spx_db(float p) { return (int16_t)(fm_log2f(p + 1.0f) * 301.03f + (20000.0f - 16255.6f)); }
static int16_t spx_cubic(const int16_t *d, float b)
{
    const int32_t i = (int32_t)b;
    const float t = b - (float)i, u = t + 1.0f, v = t - 1.0f, w = t - 2.0f;
    return (int16_t)((float)d[i - 1] * t * v * w * (-1.0f / 6) + (float)d[i] * u * v * w * 0.5f -
                     (float)d[i + 1] * u * t * w * 0.5f + (float)d[i + 2] * u * t * v * (1.0f / 6));
}

static int32_t spx_x(int32_t f) { return (int32_t)(fm_log2f((float)f * 0.1f) * 19.26647f + 0.5f); }   /* 214 / log2(2205) */
static int32_t spx_y(int32_t d)                   /* 1/100 dB over -200: a row of the glass */
{
    d = (24000 - d) * SPG_H / 18000;
    return d < 0 ? 0 : d >= SPG_H ? SPG_H - 1 : d;
}

/* one frame out of the history: every column's level, and MAX */
static void spx_frame(void)
{
    int16_t lo[SP_LO], v;
    float b = 1.8575964f;                         /* 10 Hz, in bins */
    int32_t k, x;
    spx_fft();
    for (k = 0; k < SP_LO; k++) {
        lo[k] = spx_db(spx_pow(k));
        if (lo[k] > spx_mlo[k])
            spx_mlo[k] = lo[k];
    }
    for (x = 0, k = 2; x < SPG_W; x++) {
        const float e = b * 1.0366279f;           /* 2205 ^ (1 / 214) */
        float p = -1.0f;
        for (; (float)k < e && k <= SP_N / 2; k++)
            p = fm_maxf(p, spx_pow(k));
        if (p >= 0.0f) {
            v = spx_db(p);
            if (v > spx_mx[x])
                spx_mx[x] = v;
        } else {
            v = spx_cubic(lo, 0.5f * (b + e));
            spx_mx[x] = spx_cubic(spx_mlo, 0.5f * (b + e));
        }
        spx_c[x] = (uint8_t)spx_y(v);
        b = e;
    }
}

/* the small bars: 24 Goertzel filters, 60 Hz to 14 kHz, over the last 256 samples; 60 dB high, tilted 3 dB an octave */
static void band_frame(void)
{
    int16_t in[SCOPE_N];
    float f = 60.0f, m = 0.0f;
    int b, i;
    for (i = 0; i < (int)SCOPE_N; i++) {
        in[i] = eng_scope[i];
        m += (float)in[i];
    }
    m /= (float)SCOPE_N;
    for (b = 0; b < NBANDS; b++, f *= 1.2675f) {
        const float c = 2.0f * fm_cosf(6.283185307f * f / 44100.0f);
        float s1 = 0.0f, s2 = 0.0f, p;
        int v;
        for (i = 0; i < (int)SCOPE_N; i++) {
            const float s = (float)in[i] - m + c * s1 - s2;
            s2 = s1;
            s1 = s;
        }
        p = s1 * s1 + s2 * s2 - c * s1 * s2;
        v = (int)((fm_log2f(p + 1.0f) - 26.0f + 0.342f * (float)b) * 13.0f);   /* (a full-scale sine: 2^44) */
        v = v < 0 ? 0 : v > 255 ? 255 : v;
        i = band_v[b] - 40;                       /* (they fall no faster than this) */
        band_v[b] = (uint8_t)(v > i ? v : i);
    }
}

/* once a frame, before it is drawn: PLAY clears MAX; every 60 ms the next picture */
static void spx_tick(void)
{
    const int on = ui.view == V_SPEC;
    int k;
    if (seq.playing && !spx_was) {
        for (k = 0; k < SP_LO; k++)
            spx_mlo[k] = 0;
        for (k = 0; k < SPG_W; k++)
            spx_mx[k] = 0;
        spx_n++;
    }
    spx_was = seq.playing;
    if (on && !eng_hist && !spl_on) {             /* (the splash uses the canvas's last rows) */
        lcd_sync();                               /* the last transfer may still read them */
        eng_hist_w = 0;
        eng_hist = (int16_t *)(cv_px + CV_MAX - CV_LENT);
        for (k = 0; k < SPG_W; k++)
            spx_c[k] = SPG_H - 1;
        spx_n++;
    }
    if (!on)
        eng_hist = 0;
    if (plat_ms() - spx_ms < 60u)
        return;
    spx_ms = plat_ms();
    if (!on)
        band_frame();
    else if (eng_hist && eng_hist_w >= SP_N) {
        lcd_sync();                               /* the last rectangle may still be on its way out of the canvas */
        spx_frame();
        spx_n++;
    }
}

static float spx_k, spx_iq;                       /* the filter: (10 Hz / fc) squared; 1 / Q squared */
static uint8_t spx_mode;
static int32_t spx_filt(int32_t x)                /* its response at column x, as a row */
{
    const float r = spx_k * fm_exp2f((float)x * (2.0f / 19.26647f));
    return spx_y(20000 + (int32_t)(301.03f * fm_log2f((spx_mode == 1 ? 1.0f : r * r) / ((1.0f - r) * (1.0f - r) + r * spx_iq))));
}
/* a curve's column, joined to the last one; p: row 0 of the rectangle's */
static inline void spx_col(uint16_t *p, int32_t a, int32_t b, uint16_t c)
{
    a = a > wy0 ? a : wy0;
    b = b < wy1 ? b : wy1;
    for (p += (uint32_t)(a - wy0) * cv_w; a < b; a++, p += cv_w)
        *p = c;
}
static inline void spx_seg(uint16_t *p, int32_t a, int32_t b, int32_t t, uint16_t c)
{
    if (a > b)
        spx_col(p, SPG_Y + b - t / 2, SPG_Y + a - t / 2 + t, c);
    else
        spx_col(p, SPG_Y + a - t / 2, SPG_Y + b - t / 2 + t, c);
}
/* The glass with the curve, rows SPG_Y - 1 to SPG_Y + SPG_H: a page's second layer (walnut_px.c). Every pixel once, but for the lines */
static void spx_glass(void)
{
    static uint32_t grid[2][(SPG_W + 31) / 32] X0X_POOL;              /* the columns with a line: thin ones, 10 Hz x 10^n */
    static uint8_t rows[8], made;
    const int v = filter_drawn(), rs = filter_reso_drawn(), f = v < 60 || v > 68;
    const uint16_t lo = dig_dim(), deep = dig_lo(), line = swap16(wmix(dig(), K_WHITE, 20)), amber = swap16(K_AMBER), pale = swap16(K_PALE);
    uint16_t sh[33];
    int32_t x, i, k, d, m0, f0;
    if (!made) {
        for (d = 10; d <= 10000; d *= 10)
            for (k = d == 10 ? 2 : 1; k < 10 && d * k < 22050; k += k == 2 ? 3 : k == 5 ? 5 : 1)
                if ((i = spx_x(d * k)) < SPG_W)
                    grid[k == 1][i >> 5] |= 1u << (i & 31);
        for (k = 2400, i = 0; k > -14000; k -= 2400)
            rows[i++] = (uint8_t)spx_y(20000 + k);
        made = 1;
    }
    if (f) {
        uint8_t cu;
        const float q = 0.5f + (float)rs * (11.5f / 127.0f);
        master_djf_pots(v, &spx_mode, &cu);
        spx_k = 10.0f / 30.0f * fm_exp2f((float)cu * (-9.23f / 127.0f));
        spx_k *= spx_k;
        spx_iq = 1.0f / (q * q);
    }
    wb[0] = SPG_X;
    wb[1] = SPG_Y - 1;
    wb[2] = SPG_X + SPG_W;
    wb[3] = SPG_Y + SPG_H + 1;
    if (w_paint)
        for (i = 0; i < 33; i++)
            sh[i] = swap16(wmix(lo, deep, i));
    for (x = 0; x < SPG_W; x += 8) {                                  /* eight columns at a time: only where it moved is sent */
        const int32_t n = SPG_W - x < 8 ? SPG_W - x : 8;
        const int32_t xa = SPG_X + x > wx0 ? SPG_X + x : wx0, xb = SPG_X + x + n < wx1 ? SPG_X + x + n : wx1;
        uint32_t h = f ? WH2(v, rs) : 0u, c = 1u;
        int32_t top = SPG_H, low = 0;
        int see;
        if (xa >= xb)
            continue;
        for (i = x ? x - 1 : 0; i < x + n; i++) {
            h = wh(h, (uint32_t)spx_y(spx_mx[i]));
            c = wh(c, spx_c[i]);
            top = spx_c[i] < top ? spx_c[i] : top;
            low = spx_c[i] > low ? spx_c[i] : low;
        }
        see = w_see(SPG_X + x, SPG_Y, n, SPG_H + 1, wh(h, dig()));
        top = (SPG_Y + top - 2) / WT_H * WT_H;                        /* the tiles above the curve do not change with it */
        top = top < SPG_Y ? SPG_Y : top;
        if (!w_quiet)
            w_see(SPG_X + x, top, n, SPG_Y + SPG_H + 1 - top, c);
        if (!see)
            continue;
        r_rect(xa, SPG_Y - 1, xb - xa, 1, K_INK);                     /* (the line may lie on it) */
        r_rect(xa, SPG_Y, xb - xa, low, K_GLASS);                     /* (below it all of it is the curve's) */
        r_rect(xa, SPG_Y + SPG_H, xb - xa, 1, K_GLASS);
        for (i = xa - SPG_X; i < xb - SPG_X; i++)
            for (k = 0; k < 2; k++)
                if (grid[k][i >> 5] >> (i & 31) & 1u)
                    r_rect(SPG_X + i, SPG_Y, 1, low, k ? K_AXIS : K_GRID);
        for (i = 0; i < (int32_t)sizeof rows && (!i || rows[i]); i++)
            if (rows[i] < low)
                r_rect(xa, SPG_Y + rows[i], xb - xa, 1, i == 1 ? K_AXIS : K_GRID);
        i = xa - SPG_X;
        m0 = spx_y(spx_mx[i ? i - 1 : 0]);
        f0 = f ? spx_filt(i ? i - 1 : 0) : 0;
        for (; i < xb - SPG_X; i++) {
            const int32_t m = spx_y(spx_mx[i]), e = spx_c[i], y1 = SPG_Y + SPG_H < wy1 ? SPG_Y + SPG_H : wy1;
            const uint32_t s = SPG_H - e > 1 ? (uint32_t)(((32 << 18) + SPG_H - e - 2) / (SPG_H - e - 1)) : 0u;   /* the shade a row on, << 18: exact */
            uint16_t *const p = w_at(SPG_X + i, wy0);
            int32_t y = SPG_Y + e > wy0 ? SPG_Y + e : wy0;
            uint32_t a = (uint32_t)(y - SPG_Y - e) * s;
            uint16_t *g = p + (uint32_t)(y - wy0) * cv_w;
            for (; y < y1; y++, g += cv_w, a += s)
                *g = sh[a >> 18];
            spx_seg(p, m0, m, 1, amber);
            spx_seg(p, spx_c[i ? i - 1 : 0], e, 3, line);
            m0 = m;
            if (f) {
                const int32_t r = spx_filt(i);
                spx_seg(p, f0, r, 2, pale);
                f0 = r;
            }
        }
    }
}
static void spx_marks(void)
{
    g_text(SPG_X + spx_x(100), 173, "100", 16, K_PALE, AC);
    g_text(SPG_X + spx_x(1000), 173, "1K", 16, K_PALE, AC);
    g_text(SPG_X + spx_x(10000), 173, "10K", 16, K_PALE, AC);
}
