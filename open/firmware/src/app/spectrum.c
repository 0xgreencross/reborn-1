/* SPDX-License-Identifier: GPL-3.0-only */
/* SPECTRUM (HOME twice): the main output's spectrum, big. Also the small bars other pages show. Included by ui.c.
 *
 * As Ableton Live 12's Spectrum with the owner's settings, measured in Live with test tones (2026-12-25): block
 * 8192, Hann, the mono sum (L + R) / 2, a full-scale sine at 0 dB, a frame every 60 ms, no averaging, a line, MAX
 * held until PLAY, 10 Hz to 22.05 kHz (log), +40 to -140 dB. Several bins in a column: the highest; none: a cubic
 * through the four round it.
 *
 * Its memory is the canvas's. The screen is sent in rectangles of 100 rows at the most, so the canvas's last 16 KB
 * (CV_LENT) stay free: they hold the last 8192 samples, written by the audio interrupt while eng_hist points there.
 * cv_begin takes them back before anything that needs the whole canvas. The FFT works in the front of the canvas,
 * between two frames; what it finds is kept as a height a column. */
#define SP_N 8192
#define SP_LO 34                                  /* the bins up to where every column has one of its own */
#define SPG_X 13                                  /* the glass */
#define SPG_W 214
#define SPG_Y 47
#define SPG_H 122
typedef float __attribute__((may_alias)) spf_t;
_Static_assert(CV_LENT == SP_N && EH_N == SP_N, "spectrum: the canvas's shares");
_Static_assert(SP_N * 2 + SP_N / 2 + 2 <= CV_MAX - CV_LENT, "spectrum: the FFT's work space");
#define SP_Z ((spf_t *)(void *)cv_px)             /* 4096 complex */
#define SP_Q (SP_Z + SP_N)                        /* cos, a quarter turn: 2049 */

static int16_t spx_mlo[SP_LO] X0X_POOL, spx_mx[SPG_W] X0X_POOL;   /* MAX: the low bins, the columns; 1/100 dB over -200 */
static uint8_t spx_c[SPG_W] X0X_POOL;             /* the last frame, as rows of the glass */
static uint8_t spx_was;
static uint32_t spx_ms;                           /* the last frame's time */
#define NBANDS 24
static uint8_t band_v[NBANDS] X0X_POOL;           /* the small bars: 0..255 */

static float spx_cos(int32_t k)                    /* cos(2 pi k / 8192) */
{
    k &= SP_N - 1;
    if (k > SP_N / 2)
        k = SP_N - k;
    return k <= SP_N / 4 ? SP_Q[k] : -SP_Q[SP_N / 2 - k];
}

/* the last 8192 samples, windowed, as 4096 complex ones; transformed in place */
static void spx_fft(void)
{
    const int16_t *h = (const int16_t *)(cv_px + CV_MAX - CV_LENT);
    const uint32_t w = eng_hist_w;
    spf_t *z = SP_Z;
    int32_t i, j = 0, k, len;
    for (i = 0; i <= SP_N / 4; i++) {             /* (Taylor to x^12: exact to a float's last bits) */
        float x = (float)i * (6.283185307f / SP_N), y = x * x;
        SP_Q[i] = 1.0f - y * (1.0f / 2) * (1.0f - y * (1.0f / 12) * (1.0f - y * (1.0f / 30) * (1.0f - y * (1.0f / 56) *
                  (1.0f - y * (1.0f / 90) * (1.0f - y * (1.0f / 132))))));
    }
    for (i = 0; i < SP_N; i += 2) {               /* the oldest first: they are the first written over */
        z[2 * j] = (float)h[(w + (uint32_t)i) & (SP_N - 1)] * (0.5f - 0.5f * spx_cos(i));
        z[2 * j + 1] = (float)h[(w + (uint32_t)i + 1u) & (SP_N - 1)] * (0.5f - 0.5f * spx_cos(i + 1));
        for (k = SP_N / 4; j & k; k >>= 1)        /* (bit-reversed) */
            j ^= k;
        j ^= k;
    }
    for (len = 1; len < SP_N / 2; len <<= 1)
        for (k = 0; k < len; k++) {
            const float c = spx_cos(k * (SP_N / 2 / len)), s = spx_cos(k * (SP_N / 2 / len) - SP_N / 4);
            for (i = k; i < SP_N / 2; i += 2 * len) {
                spf_t *p = z + 2 * i, *q = p + 2 * len;
                const float a = q[0] * c + q[1] * s, b = q[1] * c - q[0] * s;
                q[0] = p[0] - a;
                q[1] = p[1] - b;
                p[0] += a;
                p[1] += b;
            }
        }
}
/* bin k's power, out of the complex transform */
static float spx_pow(int32_t k)
{
    const spf_t *p = SP_Z + 2 * (k & (SP_N / 2 - 1)), *q = SP_Z + 2 * ((SP_N / 2 - k) & (SP_N / 2 - 1));
    const float c = spx_cos(k), s = spx_cos(k - SP_N / 4), er = p[0] + q[0], ei = p[1] - q[1], or = p[1] + q[1], oi = q[0] - p[0];
    const float r = er + c * or + s * oi, i = ei + c * oi - s * or;
    return r * r + i * i;
}
/* 1/100 dB over -200; a full-scale sine is 0 dB (its bin: 32768 x 8192 / 4, twice that out of spx_pow: 2^27) */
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
    }
    spx_was = seq.playing;
    if (on && !eng_hist && !spl_cap) {            /* (the splash's last frames use the canvas's last rows) */
        lcd_sync();                               /* the last transfer may still read them */
        eng_hist_w = 0;
        eng_hist = (int16_t *)(cv_px + CV_MAX - CV_LENT);
        for (k = 0; k < SPG_W; k++)
            spx_c[k] = SPG_H - 1;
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
    }
}

static float spx_k, spx_iq;                       /* the filter: (10 Hz / fc) squared; 1 / Q squared */
static uint8_t spx_mode;
static int32_t spx_filt(int32_t x)                /* its response at column x, as a row */
{
    const float r = spx_k * fm_exp2f((float)x * (2.0f / 19.26647f));
    return spx_y(20000 + (int32_t)(301.03f * fm_log2f((spx_mode == 1 ? 1.0f : r * r) / ((1.0f - r) * (1.0f - r) + r * spx_iq))));
}
static void spx_seg(int32_t x, int32_t a, int32_t b, int32_t t, uint16_t c)   /* a curve's column, joined to the last one */
{
    if (a > b) {
        const int32_t s = a;
        a = b;
        b = s;
    }
    r_rect(SPG_X + x, SPG_Y + a - t / 2, 1, b - a + t, c);
}
static void spx_glass(void)                       /* eight columns at a time: only where it moved is sent */
{
    const int v = pref_shown(PR(R_ENG, T_MST, 0, MST_DJF)), rs = pref_shown(PR(R_ENG, T_MST, 0, MST_RESO)), f = v < 60 || v > 68;
    int32_t x, i, k, d;
    if (f) {
        uint8_t cu;
        const float q = 0.5f + (float)rs * (11.5f / 127.0f);
        master_djf_pots(v, &spx_mode, &cu);
        spx_k = 10.0f / 30.0f * fm_exp2f((float)cu * (-9.23f / 127.0f));
        spx_k *= spx_k;
        spx_iq = 1.0f / (q * q);
    }
    for (x = 0; x < SPG_W; x += 8) {
        const int32_t n = SPG_W - x < 8 ? SPG_W - x : 8;
        uint32_t h = f ? WH2(v, rs) : 0u;
        for (i = x ? x - 1 : 0; i < x + n; i++)
            h = wh(h, spx_c[i] | (uint32_t)spx_y(spx_mx[i]) << 8);
        if (!w_see(SPG_X + x, SPG_Y, n, SPG_H + 1, wh(h, dig())))
            continue;
        for (d = 10; d <= 10000; d *= 10)
            for (k = d == 10 ? 2 : 1; k < 10 && d * k < 22050; k += k == 2 ? 3 : k == 5 ? 5 : 1)
                if ((i = spx_x(d * k)) >= x && i < x + n)
                    r_rect(SPG_X + i, SPG_Y, 1, SPG_H, k == 1 ? K_AXIS : K_GRID);
        for (k = 2400; k > -14000; k -= 2400)
            r_rect(SPG_X + x, SPG_Y + spx_y(20000 + k), n, 1, k ? K_GRID : K_AXIS);
        for (i = x; i < x + n; i++) {
            const int32_t p = i ? i - 1 : 0;
            r_vgrad(SPG_X + i, SPG_Y + spx_c[i], 1, SPG_H - spx_c[i], dig_dim(), dig_lo());
            spx_seg(i, spx_y(spx_mx[p]), spx_y(spx_mx[i]), 1, K_AMBER);
            spx_seg(i, spx_c[p], spx_c[i], 3, wmix(dig(), K_WHITE, 20));
            if (f)
                spx_seg(i, spx_filt(p), spx_filt(i), 2, K_PALE);
        }
    }
    g_text(SPG_X + spx_x(100), 173, "100", 16, K_PALE, AC);
    g_text(SPG_X + spx_x(1000), 173, "1K", 16, K_PALE, AC);
    g_text(SPG_X + spx_x(10000), 173, "10K", 16, K_PALE, AC);
}
