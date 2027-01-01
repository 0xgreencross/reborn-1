/* SPDX-License-Identifier: GPL-3.0-only */
/* WALNUT & WIRE, the hand that paints: only the parts of the screen that change, without a picture of it in memory.
 * Included by ui.c, before walnut.c (the pages).
 *
 * A page is one function that draws the whole 240 x 240 screen in screen coordinates. It runs first without painting:
 * every g_*() mixes what it would draw into the tiles it touches (6 x 12 tiles of 40 x 20 pixels). Tiles that do not
 * hold what they held when they were last sent are gathered into rectangles, and for each the function runs again,
 * now painting, clipped to it, on the canvas; that is sent. What a tile holds is noted from the painting run, so a
 * value that moves between the two runs is caught in the next frame. No page needs to say what changed.
 *
 *   r_*  paint, clipped to the rectangle (nothing is noted)
 *   g_*  note and paint
 * A picture made of many r_* asks w_see() once, with everything it depends on. */
#include "walnut_font.h"

#define W565(x) RGB((x) >> 16 & 255, (x) >> 8 & 255, (x) & 255)
#define WT_X 6
#define WT_Y 12
#define WT_W 40
#define WT_H 20
#define WT_ROWS 3                        /* rows of tiles in one rectangle at the most: 240 x 60 */
_Static_assert(240 * WT_ROWS * WT_H <= CV_DRAW, "walnut: a rectangle fits beside the drums' first moments");

static uint32_t w_new[WT_X * WT_Y] X0X_POOL, w_old[WT_X * WT_Y] X0X_POOL;   /* the tiles: this run's, and as sent */
static uint16_t w_cov[241] X0X_POOL;                                        /* r_poly: a row's coverage */
static int32_t wx0, wy0, wx1, wy1;                                          /* the rectangle */
static uint8_t w_paint, w_quiet;
/* A second layer: what moves all the time and lies alone in a box of its own (the spectrum's curve). A tile where only that
 * changed is painted by w_inner() instead of the whole page, and only the box's share of it is sent */
static uint32_t w_new2[WT_X * WT_Y] X0X_POOL, w_old2[WT_X * WT_Y] X0X_POOL;
static uint8_t w_layer;                                                     /* noting in it now */
static int32_t wb[4];                                                       /* the box */

/* a key and one value more. h is spread before v joins it: h ^ v alone took (1, 0) and (0, 1) for the same, so another
 * part's figure with its other leg in front was not drawn */
static inline uint32_t wh(uint32_t h, uint32_t v)
{
    h = (h * 0x85EBCA6Bu ^ v) * 0x9E3779B1u;
    return h ^ h >> 15;
}
#define WH2(a, b) wh((uint32_t)(a), (uint32_t)(b))
#define WH3(a, b, c) wh(WH2(a, b), (uint32_t)(c))
#define WH4(a, b, c, d) wh(WH3(a, b, c), (uint32_t)(d))

/* a key from a value as it is drawn: every step of it counts, however fine */
static inline uint32_t w_flt(float f)
{
    union { float f; uint32_t u; } v;
    v.f = f;
    return v.u;
}

/* something that depends on `key` lies in this box: 1 = paint it now */
static int w_see(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t key)
{
    int32_t x0 = x > wx0 ? x : wx0, y0 = y > wy0 ? y : wy0, x1 = x + w < wx1 ? x + w : wx1, y1 = y + h < wy1 ? y + h : wy1, i, j;
    if (x0 >= x1 || y0 >= y1)
        return 0;
    if (!w_quiet) {
        uint32_t *const n = w_layer ? w_new2 : w_new;
        key = wh(key, (uint32_t)(x + 512) << 20 ^ (uint32_t)(y + 512) << 10 ^ (uint32_t)w << 5 ^ (uint32_t)h);
        for (j = y0 / WT_H; j <= (y1 - 1) / WT_H; j++)
            for (i = x0 / WT_W; i <= (x1 - 1) / WT_W; i++)
                n[j * WT_X + i] = wh(n[j * WT_X + i], key);
    }
    return w_paint;
}

/* ------------------------------------------------------------------ colour */
static inline uint16_t wmix(uint32_t a, uint32_t b, int32_t t)      /* t 0..32: a to b */
{
    a = (a | a << 16) & 0x07E0F81Fu;
    b = (b | b << 16) & 0x07E0F81Fu;
    a = (a + ((b - a) * (uint32_t)t >> 5)) & 0x07E0F81Fu;
    return (uint16_t)(a | a >> 16);
}
static inline uint16_t *w_at(int32_t x, int32_t y) { return cv_px + (uint32_t)(y - wy0) * cv_w + (uint32_t)(x - wx0); }
static inline void w_bl(uint16_t *p, uint16_t c, int32_t t)
{
    if (t >= 32)
        *p = swap16(c);
    else if (t > 0)
        *p = swap16(wmix(swap16(*p), c, t));
}
static void w_white(uint16_t *c, int32_t t) { *c = wmix(*c, 0xFFFF, t); }

/* clip a box to the rectangle; 0 = nothing left */
static int w_clip(int32_t *x, int32_t *y, int32_t *x1, int32_t *y1)
{
    if (*x < wx0) *x = wx0;
    if (*y < wy0) *y = wy0;
    if (*x1 > wx1) *x1 = wx1;
    if (*y1 > wy1) *y1 = wy1;
    return *x < *x1 && *y < *y1;
}

static void r_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    int32_t x1 = x + w, y1 = y + h, i;
    c = swap16(c);
    if (!w_clip(&x, &y, &x1, &y1))
        return;
    for (; y < y1; y++) {
        uint16_t *p = w_at(x, y);
        for (i = x1 - x; i > 0; i--)
            *p++ = c;
    }
}
static void g_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    if (w_see(x, y, w, h, c))
        r_rect(x, y, w, h, c);
}
static void r_vgrad(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t a, uint16_t b)
{
    static uint16_t t[33], ta, tb = 1;           /* (a curve asks for the same one, a column after the other) */
    uint16_t *p;
    int32_t j, x1 = x + w, y0 = y, y1 = y + h, i, q, r;
    if (!w_clip(&x, &y0, &x1, &y1))
        return;
    for (i = 0; i < 33 && (a != ta || b != tb); i++)
        t[i] = swap16(wmix(a, b, i));
    ta = a;
    tb = b;
    j = h > 1 ? h - 1 : 1;                        /* shade q in row k: k * 32 / (h - 1), counted along */
    q = h > 1 ? (y0 - y) * 32 / j : 0;
    r = h > 1 ? (y0 - y) * 32 - q * j : 0;
    for (; y0 < y1; y0++) {
        const uint16_t c = t[q];
        for (p = w_at(x, y0), i = x1 - x; i > 0; i--)
            *p++ = c;
        for (r += h > 1 ? 32 : 0; r >= j; q++)
            r -= j;
    }
}
static void g_vgrad(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t a, uint16_t b)
{
    if (w_see(x, y, w, h, WH2(a, b)))
        r_vgrad(x, y, w, h, a, b);
}
static void g_frame(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, int32_t t)
{
    g_rect(x, y, w, t, c);
    g_rect(x, y + h - t, w, t, c);
    g_rect(x, y + t, t, h - 2 * t, c);
    g_rect(x + w - t, y + t, t, h - 2 * t, c);
}
static void g_edge(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t hi, uint16_t lo)
{
    g_rect(x, y, w, 1, hi);
    g_rect(x, y, 1, h, hi);
    g_rect(x, y + h - 1, w, 1, lo);
    g_rect(x + w - 1, y, 1, h, lo);
}
/* a rectangle without its corner pixels */
static void g_rr(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    if (!w_see(x, y, w, h, c ^ 910000u))
        return;
    r_rect(x + 1, y, w - 2, h, c);
    r_rect(x, y + 1, 1, h - 2, c);
    r_rect(x + w - 1, y + 1, 1, h - 2, c);
}

/* ------------------------------------------------------------------ materials: functions of the position */
enum { M_SLATE, M_STEEL, M_OLIVE, M_CREAM, M_WHITE, NMAT };
static const uint16_t MAT_C[NMAT][2] = {
    {W565(0x47565C), W565(0x64747A)}, {W565(0x23282B), W565(0x343B3F)}, {W565(0x35342B), W565(0x48463B)},
    {W565(0xDAD3CC), W565(0xF1EBE5)}, {W565(0xDCDEDF), W565(0xF2F3F2)}};
static const uint16_t WOOD_C[6] = {W565(0x3A2A21), W565(0x553C30), W565(0x6B4A3C), W565(0x7E5747), W565(0x8E6655), W565(0xA0776A)};
static inline uint32_t w_noise(int32_t x, int32_t y)                  /* 32 bits, the top ones good */
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ h >> 13) * 1274126177u;
    return h ^ h >> 16;
}
static int32_t w_cloud(int32_t x, int32_t y)                          /* slow clouds, 22 pixels wide: 0..255 */
{
    int32_t a = x / 22, b = y / 22, u = (x - a * 22) * 256 / 22, v = (y - b * 22) * 256 / 22;
    int32_t p = (int32_t)(w_noise(a + 90, b + 90) >> 24), q = (int32_t)(w_noise(a + 91, b + 90) >> 24);
    int32_t r = (int32_t)(w_noise(a + 90, b + 91) >> 24), s = (int32_t)(w_noise(a + 91, b + 91) >> 24);
    p += (q - p) * u >> 8;
    r += (s - r) * u >> 8;
    return p + ((r - p) * v >> 8);
}
static void r_mat(int32_t x, int32_t y, int32_t w, int32_t h, int m)
{
    int32_t x1 = x + w, y1 = y + h, i;
    uint16_t t[16];
    if (!w_clip(&x, &y, &x1, &y1))
        return;
    for (i = 0; i < 16; i++)
        t[i] = swap16(wmix(MAT_C[m][0], MAT_C[m][1], i * 32 / 15));
    for (; y < y1; y++) {
        uint16_t *p = w_at(x, y);
        uint32_t hr = (uint32_t)y * 668265263u, cr = ((uint32_t)(y >> 1) + 500u) * 668265263u, n, co = 0;
        int32_t cl = 0, dc = 0;
        for (i = x; i < x1; i++) {
            n = (uint32_t)i * 374761393u + hr;
            n = (n ^ n >> 13) * 1274126177u >> 28;                    /* 0..15 */
            if (i == x || !(i & 1)) {
                co = (uint32_t)(i >> 1) * 374761393u + cr;
                co = (co ^ co >> 13) * 1274126177u >> 28;
            }
            n = (n * 5u + co * 3u) >> 3;
            if (m >= M_CREAM) {                                       /* paint: clouds with a little grain */
                if (i == x || !(i & 7)) {
                    cl = w_cloud(i & ~7, y) << 3;
                    dc = (w_cloud((i & ~7) + 8, y) << 3) - cl;
                    dc >>= 3;
                    cl += dc * (i & 7);
                }
                n = (uint32_t)(cl >> 7) * 3u / 4u + (m == M_CREAM ? n >> 2 : n > 12u);
                n = n > 15u ? 15u : n;
                cl += dc;
            }
            *p++ = t[n];
        }
    }
}
static void g_mat(int32_t x, int32_t y, int32_t w, int32_t h, int m)
{
    if (w_see(x, y, w, h, 920000u + (uint32_t)m))
        r_mat(x, y, w, h, m);
}
static void r_wood(int32_t x, int32_t w)                              /* a cheek, the rectangle's whole height */
{
    int32_t x1 = x + w, y = wy0, y1 = wy1, i;
    if (!w_clip(&x, &y, &x1, &y1))
        return;
    for (; y < y1; y++) {
        uint16_t *p = w_at(x, y);
        int32_t o = (w_cloud(60, y) + w_cloud(170, (y >> 1) + 30)) >> 7;
        for (i = x; i < x1; i++) {
            uint32_t v = i + o, n = ((w_noise((int32_t)v, y >> 5) >> 24) * 90u + (w_noise((int32_t)v * 7, 3) >> 24) * 166u) >> 8;
            *p++ = swap16(WOOD_C[n * 6u >> 8]);
        }
    }
}
static void g_cheeks(void)
{
    if (w_see(0, 0, 8, 240, 930000u)) {
        r_wood(1, 6);
        r_rect(0, 0, 1, 240, WOOD_C[5]);
        r_rect(7, 0, 1, 240, WOOD_C[0]);
    }
    if (w_see(232, 0, 8, 240, 0x30001u)) {
        r_wood(234, 5);
        r_rect(232, 0, 1, 240, W565(0x121314));
        r_rect(233, 0, 1, 240, WOOD_C[4]);
        r_rect(239, 0, 1, 240, WOOD_C[0]);
    }
}
static void g_dim(int32_t x, int32_t y, int32_t w, int32_t h)        /* what is there, dark */
{
    int32_t x1 = x + w, y1 = y + h, i;
    if (!w_see(x, y, w, h, 940000u) || !w_clip(&x, &y, &x1, &y1))
        return;
    for (; y < y1; y++) {
        uint16_t *p = w_at(x, y);
        for (i = x; i < x1; i++, p++) {
            uint32_t c = swap16(*p);
            *p = swap16((c >> 2 & 0x39E7u) + (c >> 4 & 0x0861u));
        }
    }
}

/* ------------------------------------------------------------------ shapes with smooth edges */
/* a filled polygon, even-odd, 4 samples a row and exact coverage along it */
static void r_poly(const float (*pt)[2], int n, uint16_t c)
{
    float t = 1e9f, b = -1e9f, xs[12];
    int32_t y, y0, y1, i, k;
    for (i = 0; i < n; i++) {
        t = pt[i][1] < t ? pt[i][1] : t;
        b = pt[i][1] > b ? pt[i][1] : b;
    }
    y0 = (int32_t)t < wy0 ? wy0 : (int32_t)t;
    y1 = (int32_t)b + 1 > wy1 ? wy1 : (int32_t)b + 1;
    for (y = y0; y < y1; y++) {
        int32_t lo = 240, hi = 0, s;
        for (s = 0; s < 4; s++) {
            const float sy = (float)y + 0.125f + 0.25f * (float)s;
            int m = 0;
            for (i = 0; i < n; i++) {
                const float *p = pt[i], *q = pt[i + 1 < n ? i + 1 : 0];
                if ((p[1] <= sy) != (q[1] <= sy) && m < 12) {
                    float x = p[0] + (sy - p[1]) * (q[0] - p[0]) / (q[1] - p[1]);
                    for (k = m++; k > 0 && xs[k - 1] > x; k--)
                        xs[k] = xs[k - 1];
                    xs[k] = x;
                }
            }
            for (k = 0; k + 1 < m; k += 2) {
                int32_t l = (int32_t)(xs[k] * 256.0f), r = (int32_t)(xs[k + 1] * 256.0f), a, e;
                l = l < wx0 << 8 ? wx0 << 8 : l;
                r = r > wx1 << 8 ? wx1 << 8 : r;
                if (r <= l)
                    continue;
                a = l >> 8;
                e = (r - 1) >> 8;
                for (; hi <= e || lo > a;) {              /* the row's cells are cleared as they are first reached */
                    if (lo > hi) {
                        lo = a;
                        hi = a;
                    }
                    if (lo > a)
                        w_cov[--lo] = 0;
                    else
                        w_cov[hi++] = 0;
                }
                if (a == e)
                    w_cov[a] = (uint16_t)(w_cov[a] + (r - l));
                else {
                    w_cov[a] = (uint16_t)(w_cov[a] + 256 - (l & 255));
                    for (i = a + 1; i < e; i++)
                        w_cov[i] = (uint16_t)(w_cov[i] + 256);
                    w_cov[e] = (uint16_t)(w_cov[e] + r - (e << 8));
                }
            }
        }
        for (i = lo; i < hi; i++)
            w_bl(w_at(i, y), c, (w_cov[i] + 12) >> 5);
    }
}
static void r_line(float x0, float y0, float x1, float y1, uint16_t c, float w)
{
    float dx = x1 - x0, dy = y1 - y0, l = fm_sqrtf(dx * dx + dy * dy + 1e-6f), nx = -dy * w * 0.5f / l, ny = dx * w * 0.5f / l;
    const float p[4][2] = {{x0 + nx, y0 + ny}, {x1 + nx, y1 + ny}, {x1 - nx, y1 - ny}, {x0 - nx, y0 - ny}};
    r_poly(p, 4, c);
}
/* a ring from radius r in to ri (0: a disc). t: 9 shades from the light's side to the dark, chosen by
 * v0 - ((x - cx) + (y - cy)) * k, 0..1; NULL: the colour c */
static void r_ring(float cx, float cy, float r, float ri, uint16_t c, const uint16_t *t, float v0, float k)
{
    int32_t x, y, y0 = (int32_t)(cy - r - 1.0f), y1 = (int32_t)(cy + r + 2.0f);
    const float in = ri > 0.5f ? ri - 0.5f : -1.0f;
    y0 = y0 < wy0 ? wy0 : y0;
    y1 = y1 > wy1 ? wy1 : y1;
    for (y = y0; y < y1; y++) {
        const float dy = (float)y + 0.5f - cy, o = (r + 0.5f) * (r + 0.5f) - dy * dy;
        float s;
        int32_t a, e;
        if (o <= 0.0f)
            continue;
        s = fm_sqrtf(o);
        a = (int32_t)(cx - s);
        e = (int32_t)(cx + s) + 1;
        a = a < wx0 ? wx0 : a;
        e = e > wx1 ? wx1 : e;
        for (x = a; x < e; x++) {
            const float dx = (float)x + 0.5f - cx, d2 = dx * dx + dy * dy;
            int32_t al = 32;
            if (d2 > (r - 0.5f) * (r - 0.5f) || (in > 0.0f && d2 < (ri + 0.5f) * (ri + 0.5f))) {
                const float d = fm_sqrtf(d2);
                float q = r + 0.5f - d;
                if (in > 0.0f && d - in < q)
                    q = d - in;
                if (q <= 0.0f)
                    continue;
                al = q >= 1.0f ? 32 : (int32_t)(q * 32.0f);
            }
            if (t) {
                int32_t i = (int32_t)((v0 - (dx + dy) * k) * 8.0f + 0.5f);
                c = t[i < 0 ? 0 : i > 8 ? 8 : i];
            }
            w_bl(w_at(x, y), c, al);
        }
    }
}
static void r_disc(float x, float y, float r, uint16_t c) { r_ring(x, y, r, 0.0f, c, 0, 0.0f, 0.0f); }
static uint32_t w_f(float v) { return (uint32_t)(int32_t)(v * 16.0f); }
/* a value in the steps a key tells apart: a picture is drawn from this, or two values with one key differ by a dot and the old one stays */
static float w_step(float v, float n) { return (float)(int32_t)(v * n) / n; }
static void g_disc(float x, float y, float r, uint16_t c)
{
    if (w_see((int32_t)(x - r) - 1, (int32_t)(y - r) - 1, (int32_t)(2.0f * r) + 4, (int32_t)(2.0f * r) + 4, WH4(w_f(x), w_f(y), w_f(r), c)))
        r_disc(x, y, r, c);
}
static void g_line(float x0, float y0, float x1, float y1, uint16_t c, float w)
{
    const float l = (x0 < x1 ? x0 : x1) - w, t = (y0 < y1 ? y0 : y1) - w, r = (x0 < x1 ? x1 : x0) + w, b = (y0 < y1 ? y1 : y0) + w;
    if (w_see((int32_t)l - 1, (int32_t)t - 1, (int32_t)(r - l) + 3, (int32_t)(b - t) + 3, wh(WH4(w_f(x0), w_f(y0), w_f(x1), w_f(y1)), c ^ w_f(w) << 16)))
        r_line(x0, y0, x1, y1, c, w);
}
static void r_shades(uint16_t *t, uint16_t a, uint16_t b)
{
    int i;
    for (i = 0; i < 9; i++)
        t[i] = wmix(a, b, i * 4);
}

/* ------------------------------------------------------------------ letters */
/* a cap height: one of WF_SIZE's, or above the largest any (that one enlarged). q: how wide, of 32 */
static int wf_of(int s)                                               /* the size at hand, not above s */
{
    int k = (int)WF_SIZES - 1;
    while (k && WF_SIZE[k] > s)
        k--;
    return k;
}
static int wf_glyph(char ch)
{
    int c = (uint8_t)ch, g;
    if (c == ' ')
        return (int)WF_N;                                             /* nothing to draw */
    if (c >= 'a' && c <= 'z')
        c -= 32;
    g = c >= 32 && c < 96 ? WF_IDX[c - 32] : 255;
    return g == 255 ? WF_IDX['?' - 32] : g;
}
static int wf_gap(int s) { return s < 14 ? 1 : (s * 7 + 32) >> 6; }
static int wf_w(int k, int s, int g, int q)
{
    int w = g < (int)WF_N ? WF_W[k * (int)WF_N + g] : (WF_SIZE[k] * 9 + 16) >> 5;
    if (s > WF_SIZE[k] && k == (int)WF_SIZES - 1)
        w = (w * s + WF_SIZE[k] / 2) / WF_SIZE[k];
    w = (w * q + 16) >> 5;
    return w < 2 ? 2 : w;
}
static int w_tw(const char *t, int s, int q)
{
    int k = wf_of(s), w = 0, g;
    s = k == (int)WF_SIZES - 1 ? s : WF_SIZE[k];
    g = wf_gap(s);
    for (; *t; t++)
        w += wf_w(k, s, wf_glyph(*t), q) + g;
    return w ? w - g : 0;
}
static inline int wf_a(const uint8_t *d, int bpr, int n, int h, int x, int y)
{
    return x < 0 || y < 0 || x >= n || y >= h ? 0 : d[y * bpr + (x >> 2)] >> (6 - 2 * (x & 3)) & 3;
}
static void r_text(int32_t x, int32_t y, const char *t, int s, int q, uint16_t c)
{
    const int k = wf_of(s), h = WF_SIZE[k];
    int gap, i, j;
    s = k == (int)WF_SIZES - 1 ? s : h;
    gap = wf_gap(s);
    for (; *t && x < wx1; t++) {
        const int g = wf_glyph(*t), w = wf_w(k, s, g, q), n = g < (int)WF_N ? WF_W[k * (int)WF_N + g] : 0, bpr = (n + 3) >> 2;
        const uint8_t *d = n ? WF_DATA + WF_OFF[k * (int)WF_N + g] : 0;
        if (!n) {
            x += w + gap;
            continue;
        }
        for (j = y < wy0 ? wy0 - y : 0; j < s && y + j < wy1 && x + w > wx0; j++)
            for (i = x < wx0 ? wx0 - x : 0; i < w && x + i < wx1; i++) {
                int a;
                if (s > h) {                                          /* enlarged: between the pixels, then sharpened */
                    const int u = ((2 * i + 1) * n * 16 / w - 16) >> 1, v = ((2 * j + 1) * h * 16 / s - 16) >> 1;
                    const int m = (u + 16) >> 4, o = (v + 16) >> 4, fu = u & 15, fv = v & 15;
                    a = (wf_a(d, bpr, n, h, m - 1, o - 1) * (16 - fu) + wf_a(d, bpr, n, h, m, o - 1) * fu) * (16 - fv) +
                        (wf_a(d, bpr, n, h, m - 1, o) * (16 - fu) + wf_a(d, bpr, n, h, m, o) * fu) * fv;   /* 0..768 */
                    a = ((a - 384) * s / h >> 4) + 16;
                } else if (w < n) {                                   /* narrowed: what each pixel covers */
                    const int l = i * n * 16 / w, r = (i + 1) * n * 16 / w;
                    int m;
                    for (a = 0, m = l >> 4; m << 4 < r; m++)
                        a += wf_a(d, bpr, n, h, m, j) * ((r < (m + 1) << 4 ? r : (m + 1) << 4) - (l > m << 4 ? l : m << 4));
                    a = a * 32 / (3 * (r - l));
                } else
                    a = wf_a(d, bpr, n, h, i, j) * 11;
                if (a > 0)
                    w_bl(w_at(x + i, y + j), c, a);
            }
        x += w + gap;
    }
}
static uint32_t w_str(const char *t)
{
    uint32_t h = 5381;
    while (*t)
        h = wh(h, (uint8_t)*t++);
    return h;
}
enum { AL, AC, AR };                                                  /* x is the text's left, middle, right */
static void g_textq(int32_t x, int32_t y, const char *t, int s, uint16_t c, int al, int q)
{
    const int w = w_tw(t, s, q);
    x -= al == AC ? (w + 1) / 2 : al == AR ? w : 0;
    if (w && w_see(x, y, w, s, wh(w_str(t), c | (uint32_t)q << 16)))
        r_text(x, y, t, s, q, c);
}
static void g_text(int32_t x, int32_t y, const char *t, int s, uint16_t c, int al) { g_textq(x, y, t, s, c, al, 32); }
/* in a width w: narrower first, then smaller, never cut */
#ifdef X0X_HOST
static const char *fit_over;                                           /* the tests: this text did not fit */
static void fit_miss(const char *t)
{
    static char b[48];
    int i;
    for (i = 0; i < 47 && t[i]; i++)
        b[i] = t[i];
    b[i] = 0;
    fit_over = b;
}
#endif
static void g_fit(int32_t x, int32_t y, const char *t, int w, int s, uint16_t c, int al)
{
    static const uint8_t Q[6] = {32, 29, 26, 24, 22, 19};
    int k = wf_of(s), i, z = s > WF_SIZE[k] && k == (int)WF_SIZES - 1 ? s : WF_SIZE[k];
    for (;;) {
        for (i = 0; i < (k ? 3 : 6); i++)
            if (w_tw(t, z, Q[i]) <= w || (!k && i == 5)) {
#ifdef X0X_HOST
                if (w_tw(t, z, Q[i]) > w + 2)
                    fit_miss(t);
#endif
                g_textq(x, y + (s - z) / 2, t, z, c, al, Q[i]);
                return;
            }
        if (z > WF_SIZE[k])
            z = z - 4 > WF_SIZE[k] ? z - 4 : WF_SIZE[k];
        else
            z = WF_SIZE[--k];
    }
}

/* ------------------------------------------------------------------ LED digits: a 0 is one ring, an 8 is pinched */
static float w_dx, w_dy, w_dh;                                        /* the digit being drawn: its corner and height */
static void r_seg(const float *p, int n, uint16_t c)                  /* x, y pairs, leaning */
{
    float q[14][2];
    int i;
    for (i = 0; i < n; i++) {
        q[i][0] = w_dx + p[2 * i] + (w_dh - p[2 * i + 1]) * 0.09f;
        q[i][1] = w_dy + p[2 * i + 1];
    }
    r_poly((const float (*)[2])q, n, c);
}
static void r_digit(float x, float y, float w, float h, char ch, uint16_t col, uint16_t ghost)
{
    static const uint8_t SEG[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};   /* a = bit 0 .. g = 6 */
    const float t = fm_maxf(3.0f, (float)(int)(h * 0.15f + 0.5f)), m = h / 2.0f, e = t / 2.0f, u = 0.7f;
    int k, on;
    w_dx = x;
    w_dy = y;
    w_dh = h;
    if (ch == '-' || ch == '+') {
        const float a[] = {e, m - e, w - e, m - e, w - e, m + e, e, m + e};
        const float b[] = {w / 2 - e, m - w / 2 + e, w / 2 + e, m - w / 2 + e, w / 2 + e, m + w / 2 - e, w / 2 - e, m + w / 2 - e};
        r_seg(a, 4, col);
        if (ch == '+')
            r_seg(b, 4, col);
        return;
    }
    if (ch == '0') {                                                  /* cut like the others, each side in one piece: no waist */
        const float a[] = {u, 0, w - u, 0, w - t - u, t, t + u, t};
        const float d[] = {t + u, h - t, w - t - u, h - t, w - u, h, u, h};
        const float l[] = {0, u, t, t + u, t, h - t - u, 0, h - u};
        const float r[] = {w, u, w, h - u, w - t, h - t - u, w - t, t + u};
        r_seg(a, 4, col);
        r_seg(d, 4, col);
        r_seg(l, 4, col);
        r_seg(r, 4, col);
        return;
    }
    on = ch >= '1' && ch <= '9' ? SEG[ch - '0'] : 0;
    {
        const float n = ch == '8' ? e * 0.9f : 0.0f;
        const float s[7][12] = {
            {u, 0, w - u, 0, w - t - u, t, t + u, t},
            {w, u, w, m - u - e, w - n, m - u - n, w - e, m - u, w - t, m - e - u, w - t, t + u},
            {w, h - u, w - t, h - t - u, w - t, m + e + u, w - e, m + u, w - n, m + u + n, w, m + u + e},
            {t + u, h - t, w - t - u, h - t, w - u, h, u, h},
            {0, h - u, 0, m + u + e, n, m + u + n, e, m + u, t, m + e + u, t, h - t - u},
            {0, u, t, t + u, t, m - e - u, e, m - u, n, m - u - n, 0, m - u - e},
            {u + e, m, t + u, m - e, w - t - u, m - e, w - e - u, m, w - t - u, m + e, t + u, m + e}};
        for (k = 0; k < 7; k++)
            if ((on >> k & 1) || ch == ' ')
                r_seg(s[k], k == 0 || k == 3 ? 4 : 6, on >> k & 1 ? col : ghost);
    }
}
/* a number h high whose right end (al AR) or left end is at x; w: a digit's width, 0 = its own */
static void g_digits(int32_t x, int32_t y, int h, const char *t, uint16_t col, int al, int w)
{
    const int gp = h * 9 / 64 < 3 ? 3 : (h * 9 + 32) / 64;
    int tot = 0;
    const char *p;
    w = w ? w : (h * 36 + 32) >> 6;
    for (p = t; *p; p++)
        tot += *p == '.' ? gp + 2 : w + gp;
    if (al == AR)
        x -= tot - gp + h * 6 / 64;
    if (!w_see(x - 2, y - 1, tot + h / 8 + 3, h + 2, WH3(w_str(t), col, h)))
        return;
    for (p = t; *p; p++) {
        if (*p == '.') {
            r_rect(x - gp / 3, y + h - gp, gp, gp, col);
            x += gp + 2;
        } else {
            r_digit((float)x, (float)y, (float)w, (float)h, *p, col, wmix(W565(0x0C0D0C), col, 4));
            x += w + gp;
        }
    }
}
static int w_isnum(const char *t)
{
    int n = 0;
    if (*t == '-' || *t == '+')
        t++;
    for (; *t; t++, n++)
        if ((*t < '0' || *t > '9') && *t != '.')
            return 0;
    return n > 0;
}

/* ------------------------------------------------------------------ frames */
static void w_page(void);                                             /* walnut.c: draws the whole screen */
static int w_inner(int paint);                                        /* pixel.c: 1 = the page on now has a second layer, and nothing lies over it */
static uint16_t w_dirty[WT_Y], w_dirty2[WT_Y];                        /* the tiles still to send, a bit each; those for their second layer alone */
static void w_reset(void)                                             /* the screen holds nothing of ours */
{
    int i;
    for (i = 0; i < WT_X * WT_Y; i++)
        w_old[i] = w_old2[i] = 0;
}
static void w_look(void)                                              /* the first run: what has changed */
{
    int i;
    for (i = 0; i < WT_X * WT_Y; i++)
        w_new[i] = w_new2[i] = 1;
    wx0 = wy0 = 0;
    wx1 = wy1 = 240;
    w_paint = w_quiet = 0;
    w_page();
    for (i = 0; i < WT_Y; i++)
        w_dirty[i] = w_dirty2[i] = 0;
    for (i = 0; i < WT_X * WT_Y; i++)
        if (w_new[i] != w_old[i])
            w_dirty[i / WT_X] |= (uint16_t)(1u << i % WT_X);
        else if (w_new2[i] != w_old2[i])
            w_dirty2[i / WT_X] |= (uint16_t)(1u << i % WT_X);
}
/* the next rectangle painted and sent; 0 = none is left. Boxes of tiles: right as far as they changed, down as long
 * as the row below changed over at least that width */
static int w_send(void)
{
    int j, a, b, r, i, soft = 0;
    uint16_t *dy = w_dirty;
    uint32_t m;
    for (j = 0; j < WT_Y && !dy[j]; j++)
        ;
    if (j == WT_Y) {
        dy = w_dirty2;
        for (j = 0; j < WT_Y && !dy[j]; j++)
            ;
        if (j == WT_Y)
            return 0;
        soft = w_inner(0);                        /* (a key pressed since may have put something else there) */
    }
    for (a = 0; !(dy[j] >> a & 1u); a++)
        ;
    for (b = a; dy[j] >> b & 1u; b++)
        ;
    m = (1u << b) - (1u << a);
    for (r = 1; r < WT_ROWS && j + r < WT_Y && (dy[j + r] & m) == m; r++)
        ;
    wx0 = a * WT_W;
    wx1 = b * WT_W;
    wy0 = j * WT_H;
    wy1 = (j + r) * WT_H;
    for (i = j; i < j + r; i++) {
        int k;
        dy[i] &= (uint16_t)~m;
        for (k = a; k < b; k++) {
            w_new2[i * WT_X + k] = 1;
            if (!soft)
                w_new[i * WT_X + k] = 1;
        }
    }
    if (soft) {
        wx0 = wx0 > wb[0] ? wx0 : wb[0];
        wy0 = wy0 > wb[1] ? wy0 : wb[1];
        wx1 = wx1 < wb[2] ? wx1 : wb[2];
        wy1 = wy1 < wb[3] ? wy1 : wb[3];
    }
    cv_begin_raw((uint32_t)(wx1 - wx0), (uint32_t)(wy1 - wy0));
    w_paint = 1;
    w_quiet = 0;
    if (soft)
        w_inner(1);
    else
        w_page();
    w_paint = 0;
    for (i = j; i < j + r; i++) {
        int k;
        for (k = a; k < b; k++) {
            w_old2[i * WT_X + k] = w_new2[i * WT_X + k];
            if (!soft)
                w_old[i * WT_X + k] = w_new[i * WT_X + k];
        }
    }
    cv_blit((uint32_t)wx0, (uint32_t)wy0);
    return 1;
}
