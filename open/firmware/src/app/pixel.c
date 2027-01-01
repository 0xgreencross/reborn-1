/* SPDX-License-Identifier: GPL-3.0-only */
/* The pixel skins: LEVEL ONE, SECOND SUMMER and SIXTEEN TEETH beside WALNUT & WIRE (walnut.c). Designed in
 * ui/pixel-faces; what a skin is, and how one is chosen: docs/INTERFACES.md. Included by ui.c after walnut.c.
 *
 * Everything lies on 120 x 120 and is drawn doubled, so every pixel is the same 2 x 2 block. p*() draws there through
 * walnut_px.c's g_rect(), so only what changes is sent. This file: the kit, and the screens the three share; a skin
 * (pixel_lv.c, pixel_sm.c, pixel_gr.c) brings its colours, knobs, keys, creatures, first screens and its splash. */
/* the colours the shared screens use; a skin gives an index into its own palette for each */
#include "pixel_data.h"

enum { PC_BG, PC_PAN, PC_INK, PC_LINE, PC_TRACK, PC_HDR, PC_HDRINK, PC_TEXT, PC_DIMTEXT, PC_ON, PC_ONINK, PC_OFF, PC_OFFINK, PC_HOT, PC_HOTINK, PC_KEY, PC_PLOT,
       PC_PLOTINK, PC_PLOTLO, PC_CHIP, PC_FAM, PC_SEND = PC_FAM + 5, NCOL = PC_SEND + 4 };
typedef struct {
    const uint8_t *map, *titles, *values;                             /* the colours; its fonts, the biggest first */
    void (*ink)(int hue, int flip);
    void (*knob)(int x, int y, int r, float q);
    void (*big)(float q);                                             /* the knob just turned */
    void (*cap)(int x, int y, int w, int h, const char *t, int st);
    void (*hit)(int x, int y, int w, int h, int now);                 /* one sound, standing on y */
    void (*ground)(void);                                             /* what the drums' steps stand on */
    void (*step)(int x, const wst_t *e, int i);
    void (*roll)(int y, int h);                                       /* a 303's line: its ground, a step, a slide, a note */
    void (*cell)(int x, int y, int h, int i, int in, int now);
    void (*slide)(int x, int y0, int y1);
    void (*note)(int x, int y, int w, int acc, int hot, int top, int h);
    void (*pitch)(int n, int sl, int acc);                            /* the held step's note */
    void (*pattern)(int n, int lit);
    void (*avatar)(int p, int x, int y);
    void (*scenes)(float q);
    void (*channel)(int p, int x, float q, const char *t);            /* t: a knob with its value, 0: a fader */
    void (*squeeze)(float g);                                         /* the compressors at work */
    void (*swatch)(int i, int x, int y, int w, int h);
    void (*poster)(void);
    void (*live)(void);
    void (*spec)(void);
    void (*splash)(float t);
} skin_t;
static void gr_swatch(int i, int x, int y, int w, int h);
static void gr_skin(int x, int y, int w, int h);
static void gr_song(char *t, int n);
static const skin_t *K;                                               /* the skin being drawn */
static uint16_t pc[NCOL] X0X_POOL, pp[20] X0X_POOL;                   /* the colours; the skin's palette */
static uint8_t p_was;                                                 /* proj.set.iface they were made from: a drawing goes by this, as a key may come between two pieces of a screen */
static float p_t = -1.0f;                                             /* the splash: seconds since power-on; under 0: none */
static uint8_t p_ease;                                                /* a new moment: what moves softly may move on */
static uint32_t p_ms;                                                /* the moment this frame shows */
static uint32_t w_looks = 1u;                                              /* the looks so far */
static float p_cnt;                                                   /* steps since PLAY */

/* ------------------------------------------------------------------ the 120 x 120 canvas */
static int32_t p_skip = -1;                                           /* a colour that is left out */
static int p_ox, p_oy, p_x0, p_y0, p_x1 = 120, p_y1 = 120;            /* moved by; the window that is drawn in */
static uint8_t p_own;                                                 /* the splash: a canvas of just that size, painted in one go (splash.c spp_frame) */
static void pclip(int x, int y, int w, int h)
{
    p_x0 = x < 0 ? 0 : x;
    p_y0 = y < 0 ? 0 : y;
    p_x1 = x + w > 120 ? 120 : x + w;
    p_y1 = y + h > 120 ? 120 : y + h;
}
static void pnoclip(void) { pclip(0, 0, 120, 120); }
static void pr(int x, int y, int w, int h, uint16_t c)
{
    x += p_ox;
    y += p_oy;
    w += x;
    h += y;
    x = x < p_x0 ? p_x0 : x;
    y = y < p_y0 ? p_y0 : y;
    w = w > p_x1 ? p_x1 : w;
    h = h > p_y1 ? p_y1 : h;
    if (x >= w || y >= h || c == p_skip)
        return;
    if (p_own) {
        uint16_t *p = cv_px + y * 120 + x;
        c = swap16(c);
        for (; y < h; y++, p += 120 - (w - x)) {
            int i;
            for (i = w - x; i > 0; i--)
                *p++ = c;
        }
    } else if (w_quiet && w_paint)                                    /* (psee asked already) */
        r_rect(2 * x, 2 * y, 2 * (w - x), 2 * (h - y), c);
    else
        g_rect(2 * x, 2 * y, 2 * (w - x), 2 * (h - y), c);
}
/* painting, and the columns x .. x + w - 1 are not in the piece: what is there need not be worked out */
static int pmiss(int x, int w) { return w_paint && (2 * (x + w) <= wx0 || 2 * x >= wx1); }
/* pixel after pixel along row y, the same ones in one go: colour c (-1 none) at x; at the end of the row once more with -1 */
typedef struct { int x; int32_t c; } prun_t;
static inline void prun(prun_t *r, int x, int y, int32_t c)
{
    if (c == r->c)
        return;
    if (r->c >= 0)
        pr(r->x, y, x - r->x, 1, (uint16_t)r->c);
    r->x = x;
    r->c = c;
}
/* a picture in this box that depends on key; 1: draw it now, and note nothing of it (pdone) */
static int psee(int x, int y, int w, int h, uint32_t key)
{
    x += p_ox;
    y += p_oy;
    if (!w_see(2 * x, 2 * y, 2 * w, 2 * h, wh(key, (uint32_t)(p_x0 | p_y0 << 8 | p_x1 << 16 | p_y1 << 24))))
        return 0;
    w_quiet++;
    return 1;
}
static void pdone(void) { w_quiet--; }
static int ri(float x) { return (int)fm_floorf(x + 0.5f); }
static float hw(float r, float d) { d = r * r - d * d; return d > 0.0f ? fm_sqrtf(d) : 0.0f; }   /* half a circle's width at d from its middle */
static void pspan(int y, float a, float b, uint16_t c)                /* the pixels whose middles lie between a and b */
{
    const int x = ri(a);
    pr(x, y, ri(b) - x, 1, c);
}
static void pslab(int x, int y, int w, int h, uint16_t c, int r)
{
    pr(x, y + r, r, h - 2 * r, c);
    pr(x + r, y, w - 2 * r, h, c);
    pr(x + w - r, y + r, r, h - 2 * r, c);
}
static void pframe(int x, int y, int w, int h, uint16_t c)
{
    pr(x, y, w, 1, c);
    pr(x, y + h - 1, w, 1, c);
    pr(x, y + 1, 1, h - 2, c);
    pr(x + w - 1, y + 1, 1, h - 2, c);
}
static void pring(float x, float y, float r, float in, uint16_t c)
{
    int j, y1 = (int)(y + r + 1.0f);
    for (j = (int)fm_floorf(y - r); j <= y1; j++) {
        const float d = (float)j + 0.5f - y, s = hw(r, d), t = hw(in, d);
        if (t > 0.0f) {
            pspan(j, x - s, x - t, c);
            pspan(j, x + t, x + s, c);
        } else
            pspan(j, x - s, x + s, c);
    }
}
static void pdisc(float x, float y, float r, uint16_t c) { pring(x, y, r, 0.0f, c); }
static void prow(int x, int y, uint32_t b, int n, uint16_t c)         /* n pixels out of bits, the highest first */
{
    int s;
    while (n > 0 && b) {
        for (; n > 0 && !(b >> (n - 1) & 1u); n--)
            x++;
        for (s = 0; n > 0 && (b >> (n - 1) & 1u); n--)
            s++;
        pr(x, y, s, 1, c);
        x += s;
    }
}
static void pbits(int x, int y, const uint8_t *b, int n, int w, uint16_t c)
{
    for (; n > 0; n--)
        prow(x, y++, *b++, w, c);
}
static float phash(int x, int y) { return (float)(w_noise(x, y) >> 8) * (1.0f / 16777216.0f); }
static float clamp1(float x) { return fm_clampf(x, 0.0f, 1.0f); }
static float ramp(float t, float a, float b) { return clamp1((t - a) / (b - a)); }
static float soft(float q) { return q * q * (3.0f - 2.0f * q); }
static float out3(float q) { q = 1.0f - q; return 1.0f - q * q * q; }
static float back(float q) { q -= 1.0f; return 1.0f + 2.4f * q * q * q + 1.4f * q * q; }
static float mlerp(float a, float b, float q) { return a + (b - a) * q; }
static float fade(float t, float a, float d) { return t < a ? 0.0f : 1.0f - ramp(t, a, a + d); }
static float wave(float t, int i, float v) { return fm_sinf(fm_clampf((t - 1.44f - 0.03f * (float)i) * v, 0.0f, 3.1416f)); }   /* on the splash's third beat a wave runs through the name */
static float turns(float y, float x)                                  /* atan2, in turns */
{
    const float ax = fm_fabsf(x), ay = fm_fabsf(y), q = ax < ay ? ax / ay : ay / (ax + 1e-6f), z = q * q;
    float a = q * (0.158415f - 0.045945f * z + 0.012626f * z * z);
    a = ax < ay ? 0.25f - a : a;
    a = x < 0.0f ? 0.5f - a : a;
    return y < 0.0f ? -a : a;
}
/* a letter of REBORN-1, big, out of a skin's runs: a row's 14 pixels a word */
static void name_rows(const uint16_t *d, const uint8_t *at, int i, uint16_t *g)
{
    static const uint8_t L[8] = {0, 1, 2, 3, 0, 4, 6, 5}, H[3] = {46, 40, 34};
    int h = H[d == LV_NAME ? 0 : d == SM_NAME ? 1 : 2], n;
    for (d += at[L[i]]; h > 0; d++)
        for (n = 1 + (*d >> 14); n > 0; n--, h--)
            *g++ = *d & 0x3FFF;
}

/* ------------------------------------------------------------------ letters */
/* a font is a drawn one whose columns and rows are doubled (2 bits each: how often more) and whose strokes then grow by dx, dy;
 * or numerals built from bars: w x h, strokes `cols` thick, corners cut by `rows` */
enum { FS_MID, FS_NAR, FS_LOW, FS_NUM };
typedef struct { uint8_t src, dx, dy; uint16_t cols; uint32_t rows; } pfont_t;
enum { F_MID, F_NAR, F_BOLD, F_FAT, F_LOW, F_LOWB, F_HUGE, F_SM1, F_SM2, F_GR1, F_GR2, F_GR3, F_N24, F_N15, F_N26, F_N13, F_N13L, F_S26, F_S16, F_S14,
       F_S14B, F_S14L, F_S24, F_S22, F_END };
#define C2(a, b, c, d, e) ((a) | (b) << 2 | (c) << 4 | (d) << 6 | (e) << 8)
static const pfont_t PF[F_END] = {
    [F_MID] = {FS_MID, 0, 0, 0, 0}, [F_NAR] = {FS_NAR, 0, 0, 0, 0}, [F_BOLD] = {FS_MID, 1, 0, 0, 0},
    [F_FAT] = {FS_MID, 1, 1, C2(0, 0, 2, 0, 0), C2(0, 1, 1, 0, 0) | 1 << 10}, [F_LOW] = {FS_LOW, 0, 0, 0, 0}, [F_LOWB] = {FS_LOW, 1, 0, 0, 0},
    [F_HUGE] = {FS_MID, 3, 3, C2(0, 2, 3, 2, 0), C2(1, 2, 2, 1, 2) | 2 << 10 | 1 << 12},
    [F_SM1] = {FS_MID, 2, 1, C2(0, 0, 1, 0, 0), C2(0, 0, 1, 0, 0) | 1 << 10}, [F_SM2] = {FS_MID, 1, 1, 0, C2(0, 0, 1, 0, 0) | 1 << 10},
    [F_GR1] = {FS_LOW, 2, 2, C2(0, 2, 1, 2, 0), C2(0, 1, 1, 1, 0) | 1 << 10 | 2 << 12 | 1 << 14 | 1 << 16},
    [F_GR2] = {FS_LOW, 1, 1, C2(0, 1, 1, 1, 0), C2(0, 0, 1, 0, 0) | 1 << 10 | 1 << 14},
    [F_GR3] = {FS_LOW, 1, 1, C2(0, 0, 1, 0, 0), C2(0, 0, 1, 0, 0) | 1 << 12},
    [F_N24] = {FS_NUM, 12, 24, 4, 2}, [F_N15] = {FS_NUM, 9, 15, 3, 1}, [F_N26] = {FS_NUM, 16, 26, 5, 2}, [F_N13] = {FS_NUM, 8, 13, 3, 1},
    [F_N13L] = {FS_NUM, 7, 13, 2, 1}, [F_S26] = {FS_NUM, 14, 26, 5, 3}, [F_S16] = {FS_NUM, 10, 16, 3, 2}, [F_S14] = {FS_NUM, 8, 14, 3, 1},
    [F_S14B] = {FS_NUM, 9, 14, 3, 2}, [F_S14L] = {FS_NUM, 7, 14, 2, 1}, [F_S24] = {FS_NUM, 13, 24, 5, 2}, [F_S22] = {FS_NUM, 12, 22, 4, 2}};
static const uint8_t FL_BOLD[] = {F_BOLD, F_MID, F_NAR, F_END};       /* the fonts to try, one after the other */
#define FL_MID (FL_BOLD + 1)
#define FL_NAR (FL_BOLD + 2)
static const uint8_t *const PF_SRC[3] = {PX_MID[0], PX_NAR[0], PX_LOW[0]};
static const uint8_t PF_H[3] = {7, 7, 12};

static int pf_h(const pfont_t *f)
{
    int h = f->dy;
    uint32_t r;
    if (f->src == FS_NUM)
        return h;
    for (r = f->rows; r; r >>= 2)
        h += (int)(r & 3u);
    return h + PF_H[f->src];
}
static int pf_at(int c)                                               /* its place in the drawn fonts; the space's is the last; -1: none */
{
    static const char S[] = PX_CHARS;
    int i;
    if (c >= 'a' && c <= 'z')
        c -= 32;
    for (i = 0; i < PX_NG; i++)
        if (S[i] == c)
            return i;
    return c == ' ' ? i : -1;
}
static int pf_gw(const pfont_t *f, int c)                             /* a letter's width, -1: the font does not have it */
{
    int g, w;
    uint32_t k;
    if (f->src == FS_NUM)
        return c == '1' ? 2 * f->cols + 1 : c == '.' ? f->cols : (c >= '0' && c <= '9') || c == '-' || c == '+' || c == ' ' ? f->dx : -1;
    if ((g = pf_at(c)) < 0)
        return -1;
    if (f == &PF[F_LOWB] && (g == 'M' - 'A' || g == 'W' - 'A'))
        return 8;
    w = g == PX_NG ? f->src == FS_NAR ? 2 : 3 : PF_SRC[f->src][g * PF_H[f->src]] >> 5;
    if (w == 5)
        for (k = f->cols; k; k >>= 2)
            w += (int)(k & 3u);
    else
        w += w > 2 && f->cols;
    return w + f->dx;
}
static int pf_tw(const pfont_t *f, const char *t)                     /* a text's width; under 0: it lacks a letter */
{
    const int gap = f->src == FS_NUM && f->cols > 2 ? f->cols - 1 : 1;
    int w = 0, g;
    for (; *t; t++) {
        if ((g = pf_gw(f, *t)) < 0) {
            if (f != &PF[F_NAR])
                return -1;
            g = 3;
        }
        w += g + gap;
    }
    return w ? w - gap : 0;
}
static void pn_bar(uint32_t *g, int n, int x, int y, int w, int h)
{
    for (; h > 0; h--)
        g[y++] |= ((1u << w) - 1u) << (n - x - w);
}
static int pf_make(const pfont_t *f, int c, uint32_t *g)              /* a letter as rows of bits; its width */
{
    const int w = pf_gw(f, c);
    int i, j, k, h = 0;
    if (f->src == FS_NUM) {
        static const uint8_t SEG[10] = {0x3F, 0, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
        const int H = f->dy, t = f->cols, m = (H - t) >> 1, r = (int)f->rows, s = c >= '0' && c <= '9' ? SEG[c - '0'] : c == '-' || c == '+' ? 64 : 0;
        for (i = 0; i < H; i++)
            g[i] = 0;
        if (c == '.')
            pn_bar(g, w, 0, H - t, w, t);
        if (c == '1') {
            pn_bar(g, w, t, 0, t, H);
            pn_bar(g, w, 0, t, t, t);
            pn_bar(g, w, 0, H - t, w, t);
        }
        for (i = 0; i < 7; i++)
            if (s >> i & 1) {
                static const uint8_t VX[7] = {2, 1, 1, 2, 0, 0, 2}, Y[7] = {0, 0, 1, 2, 1, 0, 1};   /* across (2), right, left; from the top, the middle, the foot */
                const int y = Y[i] == 2 ? H - t : Y[i] ? m : 0;
                pn_bar(g, w, VX[i] == 1 ? w - t : 0, y, VX[i] == 2 ? w : t, VX[i] == 2 ? t : Y[i] ? H - m : m + t);
            }
        if (c == '+')
            pn_bar(g, w, (w - t) >> 1, m - ((w - t) >> 1), t, w);
        if (s && c != '4' && s != 64)
            for (i = 0; i < r; i++) {
                const uint32_t R = (1u << (r - i)) - 1u, L = R << (w - (r - i));
                if (c != '5')
                    g[i] &= ~(c == '7' ? R : R | L);
                if (c != '7' && c != '2')
                    g[H - 1 - i] &= ~(R | L);
            }
        if (c == '8')                                                 /* cut in at the waist */
            for (i = t & 1 ? 0 : -1; i < 1; i++)
                g[m + (t >> 1) + i] &= ~(1u | 1u << (w - 1));
        if (c == '3')
            for (i = 0; i < t; i++)
                g[m + i] &= ~(1u << (w - 1));
        return w;
    }
    k = pf_at(c);
    k = k < 0 ? pf_at('?') : k;
    if (k == PX_NG)
        return w;
    {
        const int H = PF_H[f->src], hash = k == 38;                   /* (#) */
        const uint8_t *s = PF_SRC[f->src] + k * H;
        const int n = s[0] >> 5, own = (f == &PF[F_BOLD] || f == &PF[F_FAT]) && k == 'N' - 'A' ? 1 : w == 8 && f == &PF[F_LOWB] ? 2 : 0;
        if (own) {                                                    /* drawn by hand */
            s = own == 2 ? PX_LOWB_MW[k == 'W' - 'A'] : f == &PF[F_FAT] ? PX_FAT_N : PX_BOLD_N;
            for (i = pf_h(f) - 1; i >= 0; i--)
                g[i] = s[i];
            return w;
        }
        for (i = 0; i < H; i++) {
            uint32_t b = i ? s[i] : s[i] & 31u, o = 0;
            for (j = 0; j < n; j++) {                                 /* from the left */
                int q = 1 + (n == 5 ? f->cols >> 2 * j & 3 : n > 2 && f->cols && j == n >> 1);
                for (; q > 0; q--)
                    o = o << 1 | (b >> (n - 1 - j) & 1u);
            }
            for (b = o <<= f->dx, j = 0; j < f->dx && !hash; j++)
                o |= b >>= 1;
            for (j = 1 + (int)(f->rows >> 2 * i & 3u); j > 0; j--)
                g[h++] = o;
        }
        for (i = h + f->dy - 1; i >= 0; i--) {
            uint32_t o = i < h ? g[i] : 0;
            for (j = 1; j <= f->dy && !hash; j++)
                if (i - j >= 0 && i - j < h)
                    o |= g[i - j];
            g[i] = o;
        }
    }
    return w;
}
/* a text, in the first of the fonts that has room for it. pk: PT(the room, AL AC AR, the height of the line it stands in the middle of; 0: y is its top) */
#define PT(w, al, line) ((uint32_t)(w) | (uint32_t)(al) << 8 | (uint32_t)(line) << 16)
static void pt(int x, int y, const char *t, const uint8_t *fl, uint16_t c, uint32_t pk)
{
    const int room = (int)(pk & 255u), al = (int)(pk >> 8 & 3u), line = (int)(pk >> 16);
    const pfont_t *f;
    uint32_t g[28];
    int w, h, j, n;
    for (;; fl++) {
        f = &PF[*fl == F_END ? F_NAR : *fl];
        w = pf_tw(f, t);
        if ((w >= 0 && w <= room) || *fl == F_END)
            break;
    }
#ifdef X0X_HOST
    if (w > room || w < 0)                                            /* (the tests: too wide, or a letter the font lacks) */
        fit_miss(t);
#endif
    h = pf_h(f);
    x -= al == AC ? w / 2 : al == AR ? w : 0;
    y += line ? (line - h + 1) >> 1 : 0;
    if (!w || !psee(x, y, w, h, wh(w_str(t), c | (uint32_t)(f - PF) << 16)))
        return;
    for (; *t; t++) {
        const int gap = f->src == FS_NUM && f->cols > 2 ? f->cols - 1 : 1;
        n = pf_make(f, *t, g);
        n = n < 0 ? 3 : n;
        for (j = 0; j < h && *t != ' '; j++)
            prow(x, y + j, g[j], n, c);
        x += n + gap;
    }
    pdone();
}
static void pnum(int x, int y, int v, const uint8_t *fl, uint16_t c, uint32_t pk)
{
    char t[8];
    put_i(t, v);
    pt(x, y, t, fl, c, pk);
}
/* the text on a key: one line, or two ("KEEP|A") */
enum { CAP_BIG = 4 };
static void captext(int x, int y, int w, int h, const char *t, int big, uint16_t c)
{
    char a[2][20];
    int n = 0, k = 0;
    if (!t || !*t)
        return;
    for (; *t && k < 19; t++)
        if (*t == '|') {
            a[n++][k] = 0;
            k = 0;
        } else
            a[n][k++] = *t;
    a[n][k] = 0;
    x += w >> 1;
    if (!n) {
        pt(x, y, a[0], big ? K->titles : FL_BOLD, c, PT(w - 4, AC, h));
        return;
    }
    y += (h - 16) >> 1;
    pt(x, y, a[0], FL_MID, c, PT(w - 4, AC, 8));
    pt(x, y + 9, a[1], FL_MID, c, PT(w - 4, AC, 8));
}

/* ------------------------------------------------------------------ what the skins ask */
static int vis(int p) { return !seq_part_silent(&seq, p); }
static float lev(int p) { return (float)ws.lev[p] * (1.0f / 32.0f); }
static int pend(int p) { return live.mute_pending && ((live.mute_pend ^ seq.mute) & MUTE_MASK[p]) && ws.blink; }
static int nextpat(int p) { const int n = seq_cue_of(&seq, p); return n >= 0 ? n : seq.ppat[p]; }
static int otherpat(int p) { return seq.ppat[p] != seq.ppat[ui.part] || (seq_cue_of(&seq, p) >= 0 && nextpat(p) != nextpat(ui.part)); }   /* it goes its own way */
static int patlit(int p) { return seq_cue_of(&seq, p) < 0 || ws.blink; }
static int beat4(void) { return seq.playing ? ws.step[TRK_DRUM] >> 2 & 3 : -1; }
static int filterv(void) { return filter_drawn(); }
static const char *pname(int p) { return PART_N[p]; }
static float specq(int i, int n, int mx)                              /* the spectrum in n columns: how high, 0..1; mx: its highest */
{
    int k, v = SPG_H - 1;
    for (k = i * SPG_W / n; k < (i + 1) * SPG_W / n; k++) {
        const int y = mx ? spx_y(spx_mx[k]) : spx_c[k];
        v = y < v ? y : v;
    }
    return (float)(SPG_H - 1 - v) * (1.0f / (float)(SPG_H - 1));
}
static float knob_a(float q) { return (0.75f * q - 0.375f) * 6.2832f; }   /* a pointer's angle, clockwise from 12 */
/* a 303's line for a skin's first screen: the notes' lowest and how far they reach */
static int line_span(const bpart_t *bp, int *lo, int floor, int least)
{
    int i, hi = 0;
    *lo = floor;
    for (i = 0; i < bp->len; i++)
        if (bstep_gate(&bp->step[i]) == G_NOTE) {
            const int n = bp->step[i].note;
            *lo = n < *lo ? n : *lo;
            hi = n > hi ? n : hi;
        }
    return hi - *lo > least ? hi - *lo : least;
}
/* what a drum machine's step holds: 1 a kick, 2 a low tom.., 4 a clap or a snare, 8 a hat; 16 it is accented */
static int drum_mix(int p, int s)
{
    static uint8_t len[NKIT][NDRUM] X0X_POOL;         /* the drums' lengths, found once a look (they lie among the motion lanes) */
    static uint32_t at[NKIT];
    const dpart_t *d = &pat_of(p)->drum[p];
    int v, m = 0;
    if (at[p] != w_looks) {
        at[p] = w_looks;
        for (v = 0; v < NDRUM; v++)
            len[p][v] = (uint8_t)drum_len(p, v);
    }
    for (v = 0; v < NDRUM; v++) {
        const char *n = engine_voice_name(p ? T_808 : T_909, v);
        if (!sm_get(d->hit[v], s % len[p][v]) || (!ws.hit[p][v] && vis(p)))
            continue;
        m |= !v ? 1 : n[1] == 'T' ? 2 : v == 1 || n[1] == 'S' || n[1] == 'P' || n[1] == 'B' ? 4 : 8;
    }
    return m | (sm_get(d->accent, s) ? 16 : 0);
}

/* ------------------------------------------------------------------ pieces */
/* a screen of one drum machine: its name before the title, and its own bar, dark for the 909, light for the 808
 * (as on WALNUT & WIRE). k: 0 another screen, 1 the 909's, 2 the 808's; the ink on it */
static uint16_t p_bar, p_ink;                                         /* the bar and its ink, for the battery too */
static uint16_t pbar(int k)
{
    if (k) {
        p_bar = pc[k == 1 ? PC_PLOT : PC_PLOTINK];
        p_ink = pc[k == 1 ? PC_PLOTINK : PC_PLOT];
    }
    if (!k && K->swatch == gr_swatch)
        gr_skin(0, 0, 120, 19);
    else
        pr(0, 0, 120, 19, p_bar);
    pr(0, 19, 120, 1, pc[PC_LINE]);
    return p_ink;
}
static void pheader(const char *t, int n, int on, int now)
{
    const int k = is_drum() && (part_view() || ui.view == V_STRIP) && !ui.skins ? 1 + ui.part : 0;
    const uint16_t ink = pbar(k);
    char m[32];
    int i;
    if (k && ui.view != V_EDIT && ui.view != V_STRIP) {       /* (their titles say it) */
        put_s(put_s(put_s(m, pname(ui.part)), " "), t);
        t = m;
    }
    pt(4, K->swatch == gr_swatch ? 3 : 1, t, K->titles, ink, PT(n ? 72 : 88, AL, K->swatch == gr_swatch ? 0 : 18));
    {
        char b[12];
        put_i(b, nextpat(ui.part) + 1);
        if (k == 2)
            pslab(97, 1, 21, 18, ink, 1);
        K->cap(98, 2, 20, 16, b, CAP_BIG | (patlit(ui.part) ? CAP_LIT : 0));
        if (n > 8) {
            put_i(put_s(put_i(b, on + 1), "/"), n);
            pt(97, 1, b, FL_NAR, ink, PT(20, AR, 18));
            return;
        }
    }
    for (i = 0; i < n; i++) {
        const int two = n > 3, c = two ? (n + 1) / 2 : n;
        pr(80 + i % c * 4 + (two ? 0 : (4 - c) * 2), two ? 6 + i / c * 5 : 8, 3, 3, i == on && k != 2 ? pc[PC_HOT] : i == on || i == now ? ink : pc[k == 2 ? PC_KEY : PC_OFF]);
    }
}
static void pbank(const char *t)                                      /* a page of several banks: each has its name */
{
    const char *q = pg.title[cur_page()];
    pheader(q[0] ? q : t, pg.n > 1 ? pg.n : 0, cur_page(), -1);
}
static void pknobs(void)
{
    int i;
    pr(0, 20, 120, 39, pc[PC_PAN]);
    pr(0, 59, 120, 1, pc[PC_LINE]);
    for (i = 0; i < 4; i++) {
        const pref_t r = pg.r[cur_page()][i];
        const int x = 18 + i * 28, m = r.kind == R_NONE ? -1 : motion_now(r);
        if (r.kind == R_NONE)
            continue;
        pt(x, 23, shortname(pref_name(r), 1), FL_NAR, pc[PC_INK], PT(27, AC, 0));
        K->knob(x, 44, 10, m >= 0 && ws.held < 0 ? (float)m / (float)pref_desc(r)->max : pot(r));
        if (lock_of(r, lock_step()) >= 0 || m >= 0)
            pr(x + 10, 33, 3, 3, pc[PC_HOT]);
    }
}
static void pquads(int y, int h, const char *a, const char *b, const char *c, const char *d, int lit)
{
    const char *const t[4] = {a, b, c, d};
    int i;
    for (i = 0; i < 4; i++)
        K->cap(4 + i * 28, y, 28, h, t[i], lit >> i & 1);
}
static void pplot(int y, int h) { pr(4, y, 112, h, pc[PC_PLOT]); }
static void pfield(void) { pr(0, 60, 120, 60, pc[PC_BG]); }
static void pmeter(int x, int y, int w, int h, float q)
{
    const int n = h >> 2;
    int i;
    for (i = 0; i < n; i++)
        pr(x, y + h - 3 - i * 4, w, 3, pc[q * (float)n > (float)i + 0.3f ? i > n - 3 ? PC_HOT : PC_ON : PC_OFF]);
}
static void ppads(int y, int h)                                       /* the black keys: the drums */
{
    const int m = ui.part;
    int d;
    for (d = 0; d < 11 && d < NDRUM; d++) {
        const int x = 1 + BLACK_X[d] * 7, sel = d == ui.sel[m], st = ws.hit[m][d];
        pr(x, y, 6, h, pc[sel ? PC_HOT : PC_LINE]);
        pr(x + 1, y + 1, 4, h - 2, pc[st == 2 ? PC_ON : sel ? PC_HOT : st ? PC_KEY : PC_OFF]);
    }
}
static void pcurve(int y, int h, curve_t f, uint32_t key, uint16_t c, int fill)
{
    int i, p = 0;
    if (!psee(4, y, 112, h + 1, WH3(key, c, fill)))
        return;
    for (i = 0; i < 112; i++) {
        int v;
        if (pmiss(4 + i, 2))                                          /* (2: the next one is joined to it) */
            continue;
        v = ri((float)(y + h - 1) - clamp1(f((float)i / 111.0f)) * (float)(h - 2));
        if (fill)
            pr(4 + i, v, 1, y + h - v, pc[PC_PLOTLO]);
        p = i ? p : v;
        pr(4 + i, v < p ? v : p, 1, (v < p ? p - v : v - p) + 2, c);
        p = v;
    }
    pdone();
}
/* a 303's line: how high = the pitch */
static void proll(const bpart_t *bp, int now, int y, int h, int page)
{
    const int len = bp->len;
    int lo, span = line_span(bp, &lo, 48, 12), i, k, Y[17], g[17];
    K->roll(y, h);
    for (i = 0; i < 17; i++) {
        const int s = page * 16 + i, in = s < len;
        g[i] = in ? bstep_gate(&bp->step[s]) : G_REST;
        Y[i] = ri((float)(y + h - 6) - (float)((h - 11) * ((in ? held_note_of(bp, s) : lo) - lo)) / (float)span);
        if (i < 16)
            K->cell(4 + i * 7, y, h, i, in, s == now);
    }
    for (k = 0; k < 2; k++)
        for (i = 0; i < 16; i++) {
            const int s = page * 16 + i, x = 4 + i * 7;
            if (k == (K->swatch == gr_swatch)) {                      /* (its slides lie over the notes) */
                if (g[i] != G_REST && i < 15 && g[i + 1] == G_NOTE && (bp->step[s].flags & BS_SLIDE))
                    K->slide(x + 3, Y[i], Y[i + 1]);
            } else if (g[i] == G_NOTE || (g[i] == G_TIE && !i)) {     /* (a tie from the bar before starts here) */
                const int n = g[i] == G_NOTE ? bass_note_len(bp, s) : 1;
                K->note(x, Y[i], (n < 16 - i ? n : 16 - i) * 7 - 1, bp->step[s].flags & BS_ACCENT, now >= s && now < s + n, y, h);
            }
        }
}
static void pminis(int y, int h, int full)                            /* the four machines' names */
{
    int i;
    for (i = 0; i < NPARTS; i++) {
        const int p = ORDER[i], on = vis(p);
        pslab(4 + i * 28, y, 27, h, pc[on ? PC_ON : PC_OFF], 1);
        pt(18 + i * 28, y, pname(p), full ? FL_BOLD : FL_MID, pc[on ? PC_ONINK : PC_OFFINK], PT(26, AC, h));
    }
}
static void pinserts(int y, int v)
{
    int i;
    for (i = 0; i < 2; i++) {
        const pref_t r = PR(R_ENG, T_MIX, v, i * FXI_NPOTS + FXI_MODEL);
        char n[24], u[8];
        pref_value(r, n, u);
        K->cap(4 + i * 56, y, 56, 17, n, CAP_BIG | (pref_get(r) ? CAP_LIT : CAP_OFF));
    }
}
static void peq(int t, int v, int h)
{
    int i;
    uint32_t key = 7;
    eq_t = t;
    eq_v = v;
    for (i = 0; i < NPARAMS_MAX; i++)
        key = wh(key, proj.sound.v[t][v][i]);
    pplot(62, h);
    pcurve(62, h, eq_curve, key, pc[PC_PLOTINK], 1);
}

/* ------------------------------------------------------------------ the shared screens */
static void pp_steps(void)
{
    const int p = ui.part;
    if (is_drum()) {
        wlane_t w;
        int i;
        pheader(part_title(p), NSTEPS / 16, ui.spage, ws.dstep[p] >> 4);
        pknobs();
        K->ground();
        ppads(62, 11);
        lanes_of(&w, p, ui.sel[p]);
        for (i = 0; i < 16; i++) {
            const wst_t e = step_at(&w, p, ui.sel[p], step_of(i), ws.dstep[p]);
            K->step(4 + i * 7, &e, i);
        }
        return;
    }
    pheader(pname(p), NSTEPS / 16, ui.spage, ws.step[TRK_BASS0 + bidx()] >> 4);
    pknobs();
    proll(&cur_pat()->bass[bidx()], ws.step[TRK_BASS0 + bidx()], 60, 60, ui.spage);
    if (kbd_on())
        pr(2, 62, 4, 4, pc[PC_HOT]);
}
static void pp_held(void)
{
    const int s = ws.held;
    char t[32];
    int i;
    put_i(put_s(t, "STEP "), s + 1);
    pheader(t, pg.n > 1 ? pg.n : 0, cur_page(), -1);
    pknobs();
    pfield();
    if (!is_drum() && cur_page() != 1) {
        const bpart_t *bp = &cur_pat()->bass[bidx()];
        const int n = held_note_of(bp, s) + bp->transpose - 24, sl = step_get(ST_SLIDE), acc = step_get(ST_ACC);
        K->pitch(n, sl, acc);
        put_note(t, n);
        K->cap(78, 62, 38, 17, t, CAP_BIG | (bstep_gate(&bp->step[s]) != G_REST));
        K->cap(78, 81, 38, 17, "SLIDE", sl != 0);
        K->cap(78, 100, 38, 17, "ACCENT", acc != 0);
        return;
    }
    {                                                                 /* the hit: time across, force up */
        const int hr = step_get(ST_HITS), k = rat_n(hr), ramp = step_get(ST_RAMP), vel = step_get(ST_VEL), mic = step_get(ST_MICRO) - 24;
        const int span = hr > RT_FLAM ? 72 : hr == RT_FLAM ? 16 : 66, c = cond_nth(step_get(ST_COND)), ct = cond_type(c);
        int a = 0, b = 0, n = 10;
        pplot(62, 38);
        pr(38, 62, 1, 38, pc[PC_PLOTLO]);
        for (i = 0; i < k; i++) {
            const float q = k > 1 ? (float)i / (float)(k - 1) - 0.5f : 0.0f;
            const float f = fm_clampf((float)vel / 127.0f * (1.0f + (ramp == 1 ? q : ramp == 2 ? -q : 0.0f)), 0.06f, 1.0f);
            const int x = 38 + mic * 4 / 3 + i * span / k;
            K->hit(x < 4 ? 4 : x > 106 ? 106 : x, 98, span / k < 9 ? span / k : 9, ri(f * 33.0f), 1);
        }
        if (ct != CT_AB && ct != CT_NAB && ct > CT_PCT) {
            cond_text(t, c);
            K->cap(4, 102, 112, 16, t, CAP_BIG | CAP_LIT);
            return;
        }
        if (ct > CT_PCT) {                                            /* a cycle: its passes; a chance: how many in ten */
            prob_cond(c - (ct == CT_AB ? PROB_COND : COND_NOT_AB), &a, &b);
            n = b;
        }
        for (i = 0; i < n; i++) {
            const int on = ct > CT_PCT ? (i == a - 1) != (ct == CT_NAB) : i * 10 < c, w = 112 / n;
            pslab(4 + i * w, 102, w - 1, 16, pc[on ? PC_ON : PC_OFF], 1);
        }
    }
}
static void pwave(void)                                               /* a drum's own sound, as its knobs shape it */
{
    const int k = ui.part, v = ui.sel[k], t = k ? T_808 : T_909;
    const char *nm = engine_voice_name(t, v);
    const int bd = nm[0] == 'B', sd = nm[0] == 'S', noise = !bd && nm[1] != 'T' && nm[0] != 'R' && nm[1] != 'B', hit = ws.hit[k][v] == 2;
    static const char *const N[7] = {"Decay", "Tune", "Level", "Drive", "Attack", "Snappy", "P.Dpth"};
    float e[7], nz, f, d;
    uint32_t key = (uint32_t)(v << 1 | hit);
    int i;
    for (i = 0; i < 7; i++) {
        e[i] = i == 4 && find_i(t, v, N[i]) < 0 ? 0.5f : epot(t, v, find_i(t, v, N[i]));
        key = wh(key, w_f(e[i] * 32.0f));
    }
    if (!psee(4, 62, 112, 42, key))
        return;
    nz = sd ? 0.3f + 0.5f * e[5] : noise ? 0.85f : 0.0f;
    f = (bd ? 8.0f : 16.0f) * (0.5f + e[1]);
    d = 1.0f / (0.04f + e[0] * e[0] * 0.55f);
    for (i = 0; i < 56; i++) {
        const float q = (float)i / 56.0f, en = fm_expf(-q * d) * (0.35f + 0.65f * e[2]) * drum_hit(e[4], q);
        const float s = fm_sinf(6.28318f * (f * q + (bd ? 1.0f + 2.0f * e[6] : 0.4f) * (1.0f - fm_expf(-q * 18.0f))));
        const int h = ri(fm_clampf((s * (1.0f - nz) + (phash(i, 7) * 2.0f - 1.0f) * nz * 1.3f) * en * (1.0f + e[3] * 6.0f), -1.0f, 1.0f) * 19.0f);
        pr(4 + i * 2, h > 0 ? 83 - h : 83, 2, (h > 0 ? h : -h) + 1, pc[hit ? PC_HOT : (i & 1) && noise ? PC_PLOTLO : PC_PLOTINK]);
    }
    pdone();
}
static void pp_sound(void)
{
    const int p = ui.part, b = bidx();
    pbank(is_drum() ? part_title(p) : pname(p));
    pknobs();
    pfield();
    if (is_drum()) {
        pplot(62, 42);
        pwave();
        ppads(106, 13);
        return;
    }
    {
        const int sq = proj.sound.v[T_303][b][BASS303_WAVE];
        const uint32_t k = acid_at(filter_x(ws.cut[b]), epot(T_303, b, BASS303_RESO) * 0.7f);
        int i;
        pplot(62, 56);
        pcurve(62, 56, acid, k, pc[PC_PLOTINK], 1);
        for (i = 0; i < 24; i++) {
            const int u = i % 12;
            pr(88 + i, 66 + (sq ? u < 6 ? 0 : 9 : 9 - (u * 9 + 5) / 11), 1, 2, pc[PC_HOT]);
            if ((!u && i) || (sq && u == 6))
                pr(88 + i, 66, 1, 11, pc[PC_HOT]);
        }
    }
}
static void pp_rec(void)
{
    pbank("RECORD");
    pknobs();
    pfield();
    K->cap(4, 62, 112, 18, rec_word(), CAP_BIG | CAP_LIT);
    pt(60, 84, is_drum() ? "DRUM KEY: ERASE" : "SEL: ERASE", FL_MID, pc[PC_TEXT], PT(112, AC, 0));
    pquads(97, 21, "NOR|MAL", "OVER|DUB", "ADD", "QUAN|TIZE", 1 << rs_get(RC_MODE) | rs_get(RC_QUANT) << 3);
}
static void pp_patterns(void)
{
    const int copy = ui.over == OV_COPY, bh = copy ? -1 : black_held(NPARTS), who = bh >= 0 ? ORDER[bh] : -1;
    const song_bar_t *bar = ui.view == V_SONG && !copy && ui.song_sel < song()->len ? &song()->bar[ui.song_sel] : 0;
    const int p = who >= 0 ? who : ui.part, cur = bar ? bar->pat[p] : seq.ppat[p], nx = bar ? -1 : seq_cue_of(&seq, p), big = copy || nx < 0 ? cur : nx;
    char t[24], *q;
    int i;
    pr(0, 0, 120, 120, pc[PC_BG]);
    pr(0, 0, 120, 19, pc[PC_HDR]);
    pr(0, 19, 120, 1, pc[PC_LINE]);
    if (bar)
        put_i(put_s(t, "BAR "), ui.song_sel + 1);
    else if (!copy && seq.chain_a != seq.chain_b)
        put_i(put_s(put_i(put_s(t, "CHAIN "), seq.chain_a + 1), " > "), seq.chain_b + 1);
    else if (copy || who >= 0 || K->swatch != gr_swatch)
        put_s(t, copy ? "COPY TO" : who >= 0 ? pname(who) : "PATTERNS");
    else
        gr_song(t, big);
    pt(4, 1, t, K->titles, pc[PC_HDRINK], PT(112, AL, 18));
    K->pattern(big, nx < 0 || ws.blink);
    for (i = 0; i < NPARTS; i++) {
        const int o = ORDER[i], on = bar ? bar->pat[o] : seq_cue_of(&seq, o);
        q = put_s(put_s(t, pname(o)), "|");
        put_i(q, (on >= 0 && !copy ? on : seq.ppat[o]) + 1);
        K->cap(60 + (i & 1) * 28, 23 + (i >> 1) * 23, 28, 23, t, who == o ? CAP_LIT : who >= 0 ? CAP_OFF : 0);
        if (!copy)
            pslab(1 + BLACK_X[i] * 7, 71, 7, 14, pc[who < 0 || who == o ? PC_KEY : PC_OFF], 1);
    }
    for (i = 0; i < 16; i++) {
        const int n = ui.pbank * 16 + i, x = 4 + i * 7;
        pslab(x, 87, 6, 22, pc[(n == cur && !copy) || (n == nx && ws.blink) ? PC_HOT : pattern_used(&proj.pat[n]) ? PC_KEY : PC_OFF], 1);
        if (!(i & 3))
            pnum(x, 111, n + 1, FL_NAR, pc[PC_TEXT], PT(14, AL, 0));
    }
}
static void pp_mutes(void)
{
    const int m = ui.lastdrum;
    int i;
    pr(0, 0, 120, 120, pc[PC_BG]);
    pt(4, 1, m ? "808 MUTES" : "909 MUTES", K->titles, pbar(1 + m), PT(54, AL, 18));
    K->cap(60, 2, 28, 16, "MUTE", !ui.dsol);
    K->cap(89, 2, 28, 16, "SOLO", ui.dsol);
    for (i = 0; i < 11 && i < NDRUM; i++) {                           /* the drums as their black keys lie: five and six */
        const int r = i > 4, w = r ? 19 : 23, x = 3 + (r ? i - 5 : i) * w, y = 21 + r * 20, st = ws.hit[m][i], so = track_soloed(m, i);
        pslab(x, y, w - 1, 19, pc[so ? PC_HOT : st ? PC_ON : PC_OFF], 1);
        pt(x + (w >> 1), y + 2, engine_voice_name(m ? T_808 : T_909, i), FL_BOLD, pc[so ? PC_HOTINK : st ? PC_ONINK : PC_OFFINK], PT(w - 3, AC, 0));
        pr(x + 3, y + 12, w - 7, 4, pc[st == 2 ? so ? PC_ON : PC_HOT : st ? PC_ONINK : PC_LINE]);
    }
    for (i = 0; i < NPARTS; i++) {
        const int p = ORDER[i], x = 4 + i * 28;
        K->avatar(p, x + 14, 76);
        pt(x + 14, 85, pname(p), FL_MID, pc[vis(p) ? PC_TEXT : PC_DIMTEXT], PT(27, AC, 0));
        K->cap(x, 95, 14, 23, "M", live.mute_pending && ((live.mute_pend ^ seq.mute) & MUTE_MASK[p]) ? ws.blink : part_muted(p) != 0);
        K->cap(x + 14, 95, 14, 23, "S", part_soloed(p) != 0);
    }
}
static void pp_scenes(void)
{
    const float q = (float)live.scene_x / 127.0f;
    int i;
    pheader("SCENES", 0, 0, 0);
    pr(0, 20, 120, 100, pc[PC_BG]);
    K->scenes(q);
    pr(8, 80, 104, 4, pc[PC_TRACK]);
    for (i = 0; i < 9; i++)
        pr(9 + i * 25 / 2, 76, 2, 12, pc[PC_TRACK]);
    K->cap(ri(5.0f + q * 96.0f), 72, 14, 20, 0, CAP_LIT);
    i = seq.song_on && ui.rec;
    pquads(96, 22, "KEEP|A", "KEEP|B", "RELOAD", i ? "REC|ON" : "REC|MOVES", i << 3);
}
static void pchip(int fx, int cx, int y)
{
    const int on = live.on >> fx & 1u;
    pslab(cx - 5, y, 11, 11, pc[on ? PC_HOT : PC_CHIP], 1);
    pbits(cx - 3, y + 2, PX_SIGN[fx], 7, 7, pc[on ? PC_HOTINK : PC_INK]);
}
static void pfxpic(int fx, int y, int h)                              /* what an effect does to a bar, or to the sound's colour */
{
    int i;
    pplot(y, h);
    for (i = 0; i < 16; i++) {
        const int b = (fx == PF_OCTUP && i > 1 ? i - 2 : i) * NBANDS / 16;
        const float a = is_tone(fx) ? toned(fx, (float)i / 16.0f, (float)band_v[b] * (0.75f / 255.0f) + 0.3f) : bent(fx, ((float)i + 0.12f) / 16.0f);
        K->hit(4 + i * 7, y + h - 2, 7, ri(clamp1(a) * (float)(h - 5)), !is_tone(fx) && ws.step[TRK_DRUM] != 255 && (ws.step[TRK_DRUM] & 15) == i);
    }
}
static void pp_punch(void)
{
    static const struct { const char *n; uint8_t a, w; } FB[5] = {{"REPEAT", 4, 28}, {"BACK", 32, 21}, {"STOP", 53, 28}, {"SPEED", 81, 21}, {"DJ", 102, 14}},
                                                         FW[5] = {{"FILTER", 0, 4}, {"KILL", 4, 3}, {"ECHO", 7, 3}, {"DIRT", 10, 3}, {"RISE", 13, 3}};
    static const int8_t DX[16] = {2, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, -2};
    int up, i, f;
    const int act = punch_act(&up);
    pr(0, 0, 120, 120, pc[PC_BG]);
    pr(0, 0, 120, 19, pc[act >= 0 ? PC_HOT : PC_HDR]);
    if (act >= 0)
        pt(4, 1, PF_N[act], K->titles, pc[PC_HOTINK], PT(78, AL, 18));
    else {
        pt(4, 1, live.target == TG_ALL ? "PUNCH" : TG_N[live.target], K->titles, pc[PC_HDRINK], PT(48, AL, 18));
        pchip(PF_SHUFFLE, 62, 4);
        pchip(PF_SWINGKILL, 76, 4);
    }
    K->cap(86, 2, 32, 16, live_loose() ? "LET GO" : "LATCH", live_loose() ? CAP_LIT : ui.latch != 0);
    if (up)
        pfxpic(act, 22, 42);
    else {
        for (i = 0; i < 5; i++)
            pt(FB[i].a + (FB[i].w >> 1), 21, FB[i].n, FL_NAR, pc[PC_TEXT], PT(FB[i].w, AC, 0));
        for (i = 0; i < 11; i++)
            pslab(1 + BLACK_X[i] * 7, 30, 6, 36, pc[live.on >> PUNCH_B[i] & 1u ? PC_HOT : PC_TRACK], 1);
        for (i = 0; i < 11; i++)
            pchip(PUNCH_B[i], 4 + BLACK_X[i] * 7, (i & 1) ^ (i > 4) ? 47 : 33);
    }
    if (act >= 0 && !up) {
        pfxpic(act, 72, 46);
        return;
    }
    for (f = 0; f < 5; f++) {
        pt(4 + FW[f].a * 7 + (FW[f].w * 7 >> 1), 71, FW[f].n, FL_NAR, pc[PC_TEXT], PT(FW[f].w * 7, AC, 0));
        for (i = FW[f].a; i < FW[f].a + FW[f].w; i++)
            pslab(4 + i * 7, 80, 6, 39, pc[live.on >> PUNCH_W[i] & 1u ? PC_HOT : PC_FAM + f], 1);
    }
    for (i = 0; i < 16; i++)
        pchip(PUNCH_W[i], 7 + i * 7 + DX[i], i & 1 ? 97 : 83);
}
static void pp_mix(void)
{
    const int k = cur_page();
    int i;
    char v[16], u[8];
    if (ui.lfo_keys) {                                                /* LFO held: what the black keys do, over where they lie */
        pr(0, 0, 120, 20, pc[PC_HDR]);
        for (i = 0; i < 4; i++)
            pt(LFO_X[i], 0, LFO_N[i], FL_NAR, pc[PC_HDRINK], PT(26, AC, 10));
        for (i = 0; i < 10; i++)
            pr(2 + BLACK_X[i] * 7, 11, 5, 7, pc[i == 4 || i == 9 ? PC_HOT : PC_KEY]);
    } else
        pbank("MIXER");
    pr(0, 20, 120, 100, pc[PC_BG]);
    for (i = 0; i < NPARTS; i++) {
        const pref_t r = pg.r[k][i];
        pref_value(r, v, u);
        K->channel(ORDER[i], 4 + i * 28, pot(r), k ? v : 0);
        if (ORDER[i] == ui.part)
            pr(4 + i * 28, 118, 27, 2, pc[PC_HOT]);
    }
    pminis(106, 11, 0);
}
static void pp_strip(void)
{
    char t[16];
    strip_title(t);
    pheader(t, pg.n > 1 ? pg.n : 0, cur_page(), -1);
    pknobs();
    pfield();
    peq(T_MIX, ui.part, 36);
    pinserts(101, MIX_INS_V + ui.part);
}
static void pp_master(void)
{
    const char *n = pg.title[cur_page()];
    int i;
    pbank("MASTER");
    pknobs();
    pfield();
    if (n[0] == 'B' && n[4] == 'B') {                                 /* Bus B: its strip */
        peq(T_FX, FX_BUSB_V, 36);
        pinserts(101, MIX_BUSB_INS_V);
    } else if (n[0] == 'B' && n[4] == 'I') {
        pplot(62, 36);
        for (i = 0; i < 16; i++)
            K->hit(4 + i * 7, 97, 7, band_v[i * NBANDS / 16] * 33 >> 8, 0);
        pinserts(101, MIX_BUSINS_V);
    } else {
        K->squeeze((float)ws.gr * (1.0f / 32.0f));
        for (i = 0; i < 2; i++)
            pmeter(104 + i * 6, 62, 5, 56, (float)ws.mas[i] * (1.0f / 32.0f));
    }
}
static void pwire(int i, int j, float q, int sel)                     /* from rack place i to effect j */
{
    const float ax = (float)(12 + i * 28 + j * 3), bx = (float)(12 + j * 28 + i * 3), dt = (float)(p_ms - ui.turn_t);
    const int sq = dt < 1500.0f ? (int)(fm_sinf(dt * (1.0f / 70.0f)) * fm_expf(-dt * (1.0f / 300.0f)) * 40.0f) : 0;   /* a knob turned: they swing */
    const float sw = (float)sq * (1.0f / 40.0f);
    const int w = 1 + ri(q * 5.0f), pulse = sel && seq.playing && ws.lev[ORDER[i]] > 3 ? (int)(p_ms / 40u % 20u) : -1;
    const uint16_t c = pc[sel ? PC_SEND + j : PC_KEY];
    const int x0 = (int)fm_minf(ax, bx) - 14, x1 = (int)fm_maxf(ax, bx) + 18;
    int k, z;
    if (!psee(x0, 44, x1 - x0, 62, WH4(w, i << 4 | j, c ^ (uint32_t)sq << 16, pulse)))
        return;
    for (z = 0; z < 3; z++)
        for (k = 0; k <= 60; k++) {
            const int s = z == 0 ? w + 2 : z == 1 ? w : 4;
            const float t = (float)k / 60.0f;
            if (z < 2 || (pulse >= 0 && k % 20 == pulse))
                pr(ri(bez(ax, ax + sw * 10.0f, bx - sw * 14.0f, bx, t) - (float)s * 0.5f), ri(bez(49.0f, 84.0f, 60.0f, 99.0f, t) - (float)s * 0.5f), s, s,
                   z == 0 ? pc[PC_LINE] : z == 1 ? c : pc[PC_HOT]);
        }
    pdone();
}
static void pp_wires(void)
{
    static const uint8_t SND[4] = {MX_REV, MX_DLY, MX_SND_C, MX_SND_D};
    int i, j, f;
    pheader("WIRES", 0, 0, 0);
    pr(0, 20, 120, 100, pc[PC_BG]);
    for (i = 0; i < NPARTS; i++) {
        const int p = ORDER[i], x = 4 + i * 28;
        if (p == ui.part)
            pslab(x, 21, 27, 28, pc[PC_HOT], 1);
        K->avatar(p, x + 14, 29);
        pt(x + 14, 39, pname(p), FL_NAR, pc[p == ui.part ? PC_HOTINK : PC_TEXT], PT(25, AC, 0));
    }
    for (f = 0; f < 2; f++)                                           /* the part's own cables in front */
        for (i = 0; i < NPARTS; i++)
            for (j = 0; j < 4 && (ORDER[i] == ui.part) == f; j++) {
                const float q = epot(T_MIX, ORDER[i], SND[j]);
                if (q > 0.005f)
                    pwire(i, j, q, f);
            }
    pquads(100, 19, "REVERB", "DELAY", slot_name(0), slot_name(1), 0);
}
static void pfx(const char *t)
{
    pbank(t);
    pknobs();
    pfield();
    pplot(62, 56);
}
static int preturn(int k)                                             /* an effect's way back into the mix: its strip */
{
    if (!is_return_page())
        return 0;
    peq(T_FX, FX_RET_V + k, 56);
    return 1;
}
static void pp_reverb(void)
{
    const float d = epot(T_FX, 0, FX_RV_DECAY), tone = epot(T_FX, 0, FX_RV_TONE), L = 0.25f + 0.75f * epot(T_FX, 0, FX_RV_LEVEL);
    int i;
    pfx("REVERB");
    if (preturn(RET_A))
        return;
    for (i = 0; i < 16; i++)
        K->hit(4 + i * 7, 116, 7, ri(fm_expf((float)-i / (16.0f * (0.08f + d * d * 0.9f))) * L * (0.85f + 0.15f * phash(i, 3)) * 50.0f),
               !i || (float)i < tone * 6.4f);
}
static void pp_delay(void)
{
    const float fb = epot(T_FX, 0, FX_DL_FDBK), pp1 = epot(T_FX, FX_VOICE(FX_DL_WIDTH), FX_INDEX(FX_DL_WIDTH)), lv = epot(T_FX, 0, FX_DL_LEVEL);
    const float w = DL_BEATS[proj.sound.v[T_FX][0][FX_DL_TIME] % 13] * 28.0f, r = fm_expf(0.75f * fm_logf(fb + 0.001f));
    float a = 1.0f;
    int i;
    pfx("DELAY");
    if (preturn(RET_B))
        return;
    for (i = 0; i < 24 && a >= 0.05f; i++) {
        const int x = ri(5.0f + (float)i * w), h = ri(a * 48.0f), up = i & 1 ? ri(pp1 * 22.0f * (1.0f - a * 0.5f)) : 0;
        if (x > 108)
            break;
        K->hit(x, 116 - (up < 50 - h ? up : 50 - h), w < 3.0f ? 3 : w > 9.0f ? 9 : (int)w, h, !i);
        a *= i ? r : r * (0.3f + 0.7f * lv);
    }
}
static void pp_slot(int s)
{
    const int m = proj.sound.v[T_FX][FX_SLOT_V + s][FXS_MODEL], echo = m == FXS_BBD || m == FXS_ECHO || m == FXS_TAPE || m == FXS_EP3;
    const float a = epot(T_FX, FX_SLOT_V + s, FXS_P1), b = epot(T_FX, FX_SLOT_V + s, FXS_P2);
    const float k = echo ? 0.35f + 0.6f * b : fm_expf(-1.0f / (2.4f + a * 12.8f));
    float e = 1.0f;
    int i;
    pfx(m ? slot_name(s) : s ? "SLOT D" : "SLOT C");
    if (m && preturn(RET_C + s))
        return;
    if (!m) {
        pt(60, 82, "EMPTY", K->titles, pc[PC_PLOTLO], PT(100, AC, 14));
        return;
    }
    for (i = 0; i < 16 && e > 0.06f; i++, e *= k) {
        const int x = echo ? 6 + ri((float)i * (9.0f + a * 24.0f)) : 4 + i * 7;
        const float g = m == FXS_GATED ? (float)i < 4.8f + a * 9.6f ? 0.9f : 0.0f : m == FXS_SPRING ? e * (0.6f + 0.4f * fm_sinf((float)(i * 2))) : e;
        if (x < 110)
            K->hit(x, 116, echo ? 9 : 7, ri(g * 48.0f), !i);
    }
}
static void pp_edit(void)
{
    const int p = ui.part, len = steps_len(), now = is_drum() ? ws.dstep[p] : ws.step[TRK_BASS0 + bidx()];
    char t[16];
    int i;
    put_s(put_s(t, "EDIT "), PART_N[p]);
    pheader(t, pg.n > 1 ? pg.n : 0, cur_page(), -1);
    pknobs();
    pfield();
    pplot(61, 34);
    for (i = 0; i < NSTEPS; i++) {
        const int x = 5 + (i & 15) * 7, y = 63 + (i >> 4) * 8, on = edit_on(i);
        if (i >= len)
            pr(x + 2, y + 2, 2, 2, pc[PC_PLOTLO]);
        else
            pr(x, y, 6, 6, pc[i == now ? PC_HOT : on ? PC_PLOTINK : PC_PLOTLO]);
        if (i < len && on == 1 && i != now)                           /* only other drums */
            pr(x + 1, y + 1, 4, 4, pc[PC_PLOTLO]);
    }
    pquads(97, 21, "UNDO", "REDO", ui.clip_part >= 0 ? "PASTE" : "COPY", "CLEAR", ui.clip_part >= 0 ? 4 : 0);
}
static void pp_line(void)
{
    const int b = bidx();
    pheader(b ? "LINE B" : "LINE A", pg.n > 1 ? pg.n : 0, cur_page(), -1);
    pknobs();
    proll(&pat_of(PART_303A + b)->bass[b], ws.step[TRK_BASS0 + b], 60, 36, 0);
    pr(0, 96, 120, 24, pc[PC_BG]);
    pquads(97, 21, "NEW|LINE", "BEND|IT", "UNDO", b ? "GO|TO A" : "GO|TO B", ui.gen_stale[b] != 0);
}
static void ppiano(int y, int h)                                      /* the keys: the scale's notes, its root, what plays */
{
    static const uint8_t WN[7] = {5, 7, 9, 11, 0, 2, 4};              /* (they start on an F) */
    int i, k;
    pr(0, y - 2, 120, 122 - y, pc[PC_BG]);
    for (k = 0; k < 2; k++)
        for (i = 0; i < (k ? 11 : 16); i++) {
            const int nt = k ? (WN[BLACK_X[i] % 7] + 11) % 12 : WN[i % 7], x = k ? 1 + BLACK_X[i] * 7 : 4 + i * 7;
            const int n = arp_note(k ? BLACK_KEY[i] : WHITE_KEY[i]), H = k ? h * 9 / 16 : h, in = ws.amask >> nt & 1;
            if (k)
                pr(x - 1, y - 1, 8, H + 1, pc[PC_BG]);
            pslab(x, y - k, 6, H, pc[n == ws.anote ? PC_HOT : k ? PC_LINE : PC_KEY], 1);
            if (in)
                pr(x + 1, y + H - 6 - k, 4, nt == ws.aroot ? 5 : 3, pc[n == ws.anote ? PC_HOTINK : nt == ws.aroot ? PC_HOT : k ? PC_ON : PC_BG]);
        }
}
static void pp_arp(void)
{
    pheader(arp_title(), pg.n, cur_page(), -1);
    pknobs();
    proll(&w_arp, ws.anow, 60, 36, 0);
    ppiano(98, 21);
}
static void pp_scale(void)
{
    char t[8];
    const int id = arp_get(arp_vals(bidx()), A_SCALE);
    pheader(bidx() ? "SCALE B" : "SCALE A", 0, 0, -1);
    pknobs();
    pfield();
    pplot(61, 17);
    pt(7, 62, SCALE_NAMES[id], FL_BOLD, pc[PC_PLOTINK], PT(90, AL, 15));
    put_i(t, scale_len(scale_mask(id)));
    pt(113, 62, t, FL_BOLD, pc[PC_PLOTINK], PT(14, AR, 15));
    ppiano(81, 38);
}
static void pp_song(void)
{
    const song_t *sg = song();
    const int on = seq.song_on && seq.playing, sel = ui.song_sel, at = on ? seq.song_pos : sel;
    int v0 = (on && !ui.rec ? at : sel) - 2, r, c, k;
    char t[8];
    v0 = v0 > sg->len - 5 ? sg->len - 5 : v0;
    v0 = v0 < 0 ? 0 : v0;
    pr(0, 0, 120, 120, pc[PC_BG]);
    pr(0, 0, 120, 19, pc[PC_HDR]);
    pr(0, 19, 120, 1, pc[PC_LINE]);
    pt(4, 1, "SONG", K->titles, pc[PC_HDRINK], PT(60, AL, 18));
    put_i(t, at + 1);
    K->cap(82, 2, 36, 16, t, CAP_BIG | CAP_LIT);
    for (r = 0; r < NPARTS; r++) {
        const int p = ORDER[r], y = 21 + r * 19;
        if (p == ui.part)
            pr(0, y, 18, 18, pc[PC_HOT]);
        t[0] = "98AB"[p];
        t[1] = 0;
        pt(9, y, t, FL_BOLD, pc[p == ui.part ? PC_HOTINK : PC_TEXT], PT(16, AC, 18));
        for (c = 0; c < 6 && v0 + c < sg->len; c++) {
            const song_bar_t *b = &sg->bar[v0 + c];
            const int mu = b->mute >> p & 1;
            put_i(t, b->pat[p] + 1);
            K->cap(19 + c * 17, y, 17, 18, mu ? 0 : t, CAP_BIG | (mu ? CAP_OFF : on && v0 + c == at ? CAP_LIT : 0));
            for (k = 0; !r && b->mute >> 5 && k < (b->mute >> 5) + 1; k++)   /* how often the bar plays */
                pr(20 + c * 17 + k * 2, 21, 1, 2, pc[PC_HOT]);
        }
    }
    if (sel >= v0 && sel < v0 + 6)
        pframe(18 + (sel - v0) * 17, 20, 18, 77, pc[PC_HOT]);
    r = sel < sg->len && (sg->bar[sel].mute >> ui.part & 1);
    pquads(98, 21, "ADD|BAR", "CUT|BAR", "MUTE", seq.song_on && ui.rec ? "REC|SONG" : "PLAY|SONG", r << 2 | on << 3);
}
static void pp_setup(void)
{
    const int r = ui.list_sel;
    char v[40], u[10];
    int k;
    pheader("SETUP", 0, 0, 0);
    pr(0, 20, 120, 100, pc[PC_BG]);
    for (k = -2; k <= 2; k++)
        if (k && r + k >= 0 && r + k < NSETUP)
            pt(5, k < 0 ? 48 + k * 12 : 80 + k * 12, pref_name(SETUP[r + k]), FL_MID, pc[k == 2 || k == -2 ? PC_DIMTEXT : PC_TEXT], PT(104, AL, 0));
    pslab(2, 48, 110, 39, pc[PC_ON], 1);
    pt(6, 51, pref_name(SETUP[r]), FL_BOLD, pc[PC_ONINK], PT(102, AL, 0));
    if (SETUP[r].kind == R_ACT)
        put_s(v, "DO IT");
    else
        pref_value(SETUP[r], v, u);
    pt(108, 63, v, K->titles, pc[PC_ONINK], PT(102, AR, 20));
    pr(115, 22, 3, 96, pc[PC_TRACK]);
    pr(115, 22 + r * 91 / (NSETUP - 1), 3, 5, pc[PC_HOT]);
}

/* GLO held: the first four black keys are the skins, the white ones the colours of the one on the screen */
static void pp_colours(void)
{
    const int k = skin_of(p_was), n = HUE_P[k].max + 1, hue = hue_of(p_was);
    int i;
    pheader("SKIN", 0, 0, 0);
    pr(0, 20, 120, 100, pc[PC_BG]);
    for (i = 0; i < NSKIN; i++) {
        const int x = 1 + BLACK_X[i] * 7;
        pslab(x, 20, 6, 14, pc[i == k ? PC_HOT : PC_KEY], 1);
    }
    if (k == SK_LV)                                                   /* the fifth: dark on light */
        pslab(1 + BLACK_X[NSKIN] * 7, 20, 6, 14, pc[p_was & 64 ? PC_HOT : PC_LINE], 1);
    pt(116, 21, SKIN_N[k], FL_BOLD, pc[PC_TEXT], PT(74, AR, 12));
    K->poster();
    pt(60, 62, HUE_P[k].names[hue], K->titles, pc[PC_TEXT], PT(112, AC, 16));
    for (i = 0; i < n; i++) {
        const int on = i == hue;
        pr(3 + i * 7, on ? 81 : 87, 8, on ? 36 : 30, pc[PC_LINE]);
        K->swatch(i, 4 + i * 7, on ? 82 : 88, 6, on ? 34 : 28);
        if (on)
            pr(5 + i * 7, 118, 4, 2, pc[PC_HOT]);
    }
}

/* ------------------------------------------------------------------ over a screen */
static void preadout(void)
{
    const pref_t r = ui.show;
    char v[40], u[10];
    pref_value(r, v, u);
    if (small_readout()) {
        pr(0, 0, 120, 20, pc[PC_HOT]);
        pt(4, 1, pref_name(r), K->titles, pc[PC_HOTINK], PT(50, AL, 18));
        pt(116, 1, v, K->values + 1, pc[PC_HOTINK], PT(58, AR, 18));
        return;
    }
    pr(0, 0, 120, 59, pc[PC_HOT]);
    pr(0, 59, 120, 1, pc[PC_LINE]);
    pt(4, 4, pref_name(r), K->titles, pc[PC_HOTINK], PT(112, AL, 12));
    K->big(pot(r));
    pt(116, 22, v, K->values, pc[PC_HOTINK], PT(72, AR, 32));
}
static void pmessage(void)
{
    char a[34];
    const char *p = ui.msg;
    pr(0, 0, 120, 20, pc[PC_HOT]);
    if (pf_tw(&PF[F_NAR], p) <= 114)
        pt(60, 1, p, FL_BOLD, pc[PC_HOTINK], PT(114, AC, 18));
    else {
        const int cut = msg_cut(p);
        put_s(a, p);
        a[cut] = 0;
        pt(60, 2, a, FL_NAR, pc[PC_HOTINK], PT(118, AC, 0));
        pt(60, 11, a + cut + (cut ? 1 : 0), FL_NAR, pc[PC_HOTINK], PT(118, AC, 0));
    }
}
static void phelp(void)
{
    const int b = ui.help - 1;
    int i, n = 0, y = 25;
    for (i = 1; i < 5; i++)
        n += HELP[b][i] != 0;
    pr(0, 0, 120, 24 + n * 16, pc[PC_PAN]);
    pr(0, 24 + n * 16, 120, 2, pc[PC_LINE]);
    for (i = 0; i < 12; i++)                                          /* where it is */
        pslab(4 + i % 6 * 7, 4 + i / 6 * 7, 6, 6, pc[i == b ? PC_HOT : PC_BG], 1);
    pt(50, 3, HELP[b][0], K->titles, pc[PC_INK], PT(66, AL, 14));
    pr(4, 20, 112, 1, pc[PC_TRACK]);
    for (i = 1; i < 5; i++) {
        if (!HELP[b][i])
            continue;
        if (i < 3) {
            pslab(9, y - 1, 10, 13, pc[PC_LINE], 1);
            if (i == 2)
                pslab(10, y, 8, 11, 0xFFFF, 1);
        } else if (i == 3)
            K->knob(14, y + 6, 6, 0.7f);
        else {
            pslab(6, y + 1, 7, 9, pc[PC_HOT], 1);
            pslab(15, y + 1, 7, 9, pc[PC_HOT], 1);
        }
        pt(28, y + 2, HELP[b][i], FL_BOLD, pc[PC_INK], PT(90, AL, 0));
        y += 16;
    }
}
static void pask(void)
{
    const int two = ui.ask_q[1][0] != 0;
    pr(0, 0, 120, 120, pc[PC_BG]);
    pr(0, 0, 120, 19, pc[PC_HDR]);
    pt(4, 1, ui.ask_act ? "SURE?" : "ABOUT", K->titles, pc[PC_HDRINK], PT(112, AL, 18));
    pt(60, two ? 26 : 34, ui.ask_q[0], K->titles, pc[PC_TEXT], PT(114, AC, 14));
    pt(60, 43, ui.ask_q[1], K->titles, pc[PC_TEXT], PT(114, AC, 14));
    if (!ui.ask_act) {
        K->cap(4, 66, 112, 50, "OK", CAP_BIG | CAP_LIT);
        return;
    }
    K->cap(4, 66, 55, 50, "NO", CAP_BIG);
    K->cap(61, 66, 55, 50, "YES", CAP_BIG | CAP_LIT);
}
/* PERFORMANCE: walnut.c writes it, these are its hands */
static void px_line(int32_t x, int32_t y, const char *t, int w, uint16_t c)
{
    char b[48];
    int n = 0;
    for (; *t && n < 47; t++)                                         /* (one blank is enough) */
        if (*t != ' ' || !n || b[n - 1] != ' ')
            b[n++] = *t;
    b[n] = 0;
    pt(x < 60 ? 4 : 62, 22 + (y - 46) * 8 / 15, b, FL_NAR, pc[c == K_AMBER || c == K_RED ? PC_HOT : PC_TEXT], PT(w > 120 ? 114 : 56, AL, 0));
}
static void px_frame(const char *t, const char *a, const char *b, const char *c, const char *d)
{
    pheader(t, 0, 0, 0);
    pr(0, 20, 120, 100, pc[PC_BG]);
    pquads(98, 22, a, b, c, d, 0);
}

#include "pixel_lv.c"
#include "pixel_sm.c"
#include "pixel_gr.c"

/* WALNUT & WIRE's own, GLO held */
static void ww_skins(void)
{
    const int hue = hue_of(p_was);
    int i;
    header(K_MAROON, "SKIN", K_WHITE, 0, 0, 0);
    g_plate(8, 40, 224, 200, RACK);
    g_glass(13, 44, 214, 82);
    for (i = 0; i < NSKIN; i++) {
        g_rr(18, 48 + i * 19, 11, 16, i ? K_INK : K_AMBER);
        g_fit(36, 49 + i * 19, SKIN_N[i], 184, 14, i ? wmix(K_PALE, K_INK, 12) : dig(), AL);
    }
    g_fit(120, 136, THEME_N[hue], 200, 20, dig(), AC);
    for (i = 0; i <= HUE_P[0].max; i++) {
        g_rr(8 + i * 14, i == hue ? 164 : 176, 13, i == hue ? 70 : 58, K_INK);
        g_rr(9 + i * 14, i == hue ? 165 : 177, 11, i == hue ? 66 : 54, DIGIT_C[i]);
    }
}

/* ------------------------------------------------------------------ the screen, in the skin the project has */
static void p_pick(int s)                                             /* the skin's colours; the screen holds nothing of it */
{
    static const skin_t *const SKIN[NSKIN] = {0, &SKIN_LV, &SKIN_SM, &SKIN_GR};
    int i;
    K = SKIN[skin_of(s)];
    p_was = (uint8_t)s;
    w_reset();
    if (!K)
        return;
    K->ink(hue_of(s), s >> 6 & 1);
    for (i = 0; i < NCOL; i++)
        pc[i] = pp[K->map[i]];
}
static void p_clock(void)
{
    const uint32_t now = plat_ms();
    if (!seq.playing)
        p_cnt = 0.0f;
    else if (now - p_ms < 1000u)
        p_cnt += (float)(now - p_ms) * seq.bpm * (1.0f / 15000.0f);
    p_ease = now != p_ms;
    p_ms = now;
}
static void battery(void);
static void p_page(void)
{
    p_bar = pc[PC_HDR];
    p_ink = pc[PC_HDRINK];
    if (p_t >= 0.0f) {
        K->splash(p_t);
        if (p_t > 2.86f)                                              /* it ends on the first screen */
            battery();
        return;
    }
    if (ui.overlay == O_ASK) {
        pask();
        return;
    }
    if (ui.skins && !ui.help) {
        pp_colours();
        return;
    }
    if (ws.held >= 0)
        pp_held();
    else if (ui.over == OV_REC)
        pp_rec();
    else if (ui.over)
        pp_patterns();
    else
        switch (ui.view) {
        case V_LIVE: K->live(); break;
        case V_SPEC: K->spec(); break;
        case V_SONG: pp_song(); break;
        case V_PUNCH: pp_punch(); break;
        case V_WIRES: pp_wires(); break;
        case V_REV: pp_reverb(); break;
        case V_DLY: pp_delay(); break;
        case V_SLOTC:
        case V_SLOTD: pp_slot(ui.view == V_SLOTD); break;
        case V_MUTES: pp_mutes(); break;
        case V_SCENES: pp_scenes(); break;
        case V_SOUND: pp_sound(); break;
        case V_MIX: pp_mix(); break;
        case V_STRIP: pp_strip(); break;
        case V_MASTER: pp_master(); break;
        case V_EDIT: pp_edit(); break;
        case V_GLO: pp_setup(); break;
        case V_ARP: pp_arp(); break;
        case V_SCALE: pp_scale(); break;
        case V_LINE: pp_line(); break;
        case V_STEPS: pp_steps(); break;
        default: pg_perf(); break;
        }
    if (ui.help)
        phelp();
    else if (ws.msg)
        pmessage();
    else if (ws.show)
        preadout();
}
static void w_now(void)                                               /* what the next pictures show */
{
    w_looks++;
    w_snap();
    p_clock();
    if (p_was != proj.set.iface)
        p_pick(proj.set.iface);
    px_on = K != 0;
}
/* the spectrum's curve is the only thing that moves in its box: nothing lies over it, and no other page is on */
static int w_inner(int paint)
{
    void (*const f)(void) = !K ? spx_glass : K == &SKIN_LV ? lv_city : K == &SKIN_GR ? gr_curve : 0;
    if (!f || p_t >= 0.0f || ui.view != V_SPEC || ui.overlay || ui.skins || ui.over || ui.help || ws.held >= 0 || ws.msg || ws.show)
        return 0;
    if (paint) {
        w_layer = 1;
        f();
        w_layer = 0;
    }
    return 1;
}
static void batt_box(int x, int w, int h, uint16_t c)                 /* (pr: the splash's canvas too) */
{
    if (K)
        pr(x, 0, w, h, c);
    else
        g_rect(2 * x, 0, 2 * w, c == K_INK ? 4 : h + 1, c);
}
/* the battery, on every screen of every skin: a flat strip at the top edge, over a stretch that every heading leaves free. Three
 * cells, the last one blinking when empty; one strip without gaps while a computer powers it */
static void battery(void)
{
    const int b = ws.batt, over = ui.overlay != O_ASK && (ui.help || (!ui.skins && (ws.msg || ws.show)));
    uint16_t bg = K_INK, ink = b == 1 || !b ? K_RED : K_GREEN, off;
    int i;
    if (K) {                                                          /* in the colours of what lies there */
        int up;
        const int hot = over || (!ui.skins && !ui.over && ui.overlay != O_ASK && ws.held < 0 && ui.view == V_PUNCH && punch_act(&up) >= 0);
        bg = over && ui.help ? pc[PC_PAN] : hot ? pc[PC_HOT] : p_bar;
        ink = over && ui.help ? pc[PC_INK] : hot ? pc[PC_HOTINK] : p_ink;
    }
    off = wmix(bg, ink, 9);
    batt_box(43, 17, 2, bg);
    if (b > 3)
        batt_box(44, 14, 2, ink);
    for (i = 0; i < 3 && b < 4; i++)
        batt_box(44 + i * 5, 4, 2, i < b || (!b && !i && ws.blink) ? ink : off);
    batt_box(58, 1, 1, b > 2 ? ink : off);                            /* its cap */
}
static void w_page(void)
{
    if (!w_paint)
        w_now();
    if (K)
        p_page();
    else
        ww_page();
    battery();
}
