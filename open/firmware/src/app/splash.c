/* ReBorn-1 boot splash (approved 2026-12-21): a C port of the reference renderer
 * ui/splash5/seq7.py (frame() + outro2()), drawn live, 3.0 s at 125 BPM.
 *   0.00 - 0.48  intro: a red LED glows on, stretches into a copper bar, splits into part-coloured
 *                copper rules, the panels and keys open out of them
 *   0.48 - 1.44  the playhead writes REBORN-1 into the LED matrix once; lanes and keys chase softly
 *   1.44         lock: a warm glowing wipe turns the LEDs into the chrome logo
 *   1.92 - 3.00  outro: the splash fades back into its rules, the rules glide to the first screen's
 *                lines, the first screen fades up out of them and its keys rise in
 * Included by ui.c (it needs the canvas, the fonts and the pages). No framebuffer: a frame is drawn in bands, in two
 * halves of the canvas by turns, one drawn while the other is still on its way to the screen. In the outro the splash's
 * last picture and the first screen are drawn once, packed (sq_pack) into the rest of the canvas and only mixed from there.
 * What counts is the time per pixel: a frame is 57600 of them, 21 ms on the way to the screen alone, and at 16 frames a
 * second it was choppy (BETA 11's first build). So: plain colours are filled two pixels at a time, and a mix with one
 * colour goes through a table of what it makes of each channel's values (mixt_t). Data: splash_data.h (tools/gen_splash.py). */
#include "splash_data.h"

#define SPL_B (60.0f / 125.0f)
#define SPL_TIN SPL_B
#define SPL_TOUT (4.0f * SPL_B)
#define SPL_TEND 3.0f
#define SPL_LW (SPL_L1_W * 3)
#define SPL_LH (SPL_L1_H * 3)
#define SPL_LX ((240 - SPL_LW) / 2)
#define SPL_LY 46
#define SPL_P 4                                /* the logo's art margin (outline + shadow) */
#define SPL_WX0 4
#define SPL_WX1 236
#define SPL_WY0 26
#define SPL_WY1 114

typedef struct { float r, g, b; } spc_t;
typedef uint32_t __attribute__((may_alias)) sp2_t;                /* two pixels */
static uint16_t *sp_px;                        /* target rows [sp_y0, sp_y1), 240 wide, RGB565 not swapped */
static int32_t sp_y0, sp_y1;
static float spl_k;                            /* outro position 0..1 */

static const spc_t SC_BG = {22, 23, 27}, SC_PANEL = {32, 34, 39}, SC_LED = {255, 59, 34}, SC_DIM = {50, 20, 16},
                   SC_WARM = {255, 214, 170}, SC_HBG = {16, 20, 16}, SC_CORE = {255, 236, 220};
static const spc_t SC_PART[5] = {{255, 150, 40}, {255, 72, 64}, {130, 240, 90}, {70, 205, 255}, {214, 120, 255}};
static const uint8_t SPL_NOTES[4][9] = {{4, 0, 4, 8, 12}, {4, 4, 10, 12, 15}, {8, 0, 2, 3, 6, 7, 9, 11, 14},
                                        {6, 1, 5, 8, 10, 13, 15}};
static const uint8_t SPL_PLAY[7] = {0x8, 0xC, 0xE, 0xF, 0xE, 0xC, 0x8};

static inline spc_t spc(float r, float g, float b) { spc_t c = {r, g, b}; return c; }
static inline spc_t smix(spc_t a, spc_t b, float k)
{
    return spc(a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k);
}
static inline spc_t sscale(spc_t a, float k) { return spc(a.r * k, a.g * k, a.b * k); }
static inline spc_t sadd(spc_t a, float v)
{
    return spc(a.r + v > 255.0f ? 255.0f : a.r + v, a.g + v > 255.0f ? 255.0f : a.g + v,
               a.b + v > 255.0f ? 255.0f : a.b + v);
}
static inline uint16_t spack(spc_t c)
{
    int32_t r = (int32_t)c.r, g = (int32_t)c.g, b = (int32_t)c.b;
    r = r < 0 ? 0 : r > 255 ? 255 : r;
    g = g < 0 ? 0 : g > 255 ? 255 : g;
    b = b < 0 ? 0 : b > 255 ? 255 : b;
    return (uint16_t)(((uint32_t)(r >> 3) << 11) | ((uint32_t)(g >> 2) << 5) | (uint32_t)(b >> 3));
}
static inline spc_t sunpack(uint32_t v)
{
    uint32_t r = v >> 11, g = (v >> 5) & 63u, b = v & 31u;
    return spc((float)((r << 3) | (r >> 2)), (float)((g << 2) | (g >> 4)), (float)((b << 3) | (b >> 2)));
}
static inline spc_t sp_get(int32_t x, int32_t y) { return sunpack(sp_px[(y - sp_y0) * 240 + x]); }
static inline void sp_set(int32_t x, int32_t y, spc_t c)
{
    if ((uint32_t)x < 240u && y >= sp_y0 && y < sp_y1)
        sp_px[(y - sp_y0) * 240 + x] = spack(c);
}
static inline void sp_mix(int32_t x, int32_t y, spc_t c, float a)
{
    if ((uint32_t)x < 240u && y >= sp_y0 && y < sp_y1)
        sp_px[(y - sp_y0) * 240 + x] = spack(smix(sp_get(x, y), c, a));
}
/* what a mix makes of every value a channel can have: the same sums, done once for many pixels */
typedef struct { uint16_t r[32], g[64], b[32]; } mixt_t;
static void mt_same(mixt_t *t)
{
    uint32_t i;
    for (i = 0; i < 64; i++) {
        t->g[i] = (uint16_t)(i << 5);
        if (i < 32) {
            t->r[i] = (uint16_t)(i << 11);
            t->b[i] = (uint16_t)i;
        }
    }
}
/* after what t does: mixed with c by a; how 1: c is mixed with it by a; 2: it is mixed with the value it began as */
static void mt_mix(mixt_t *t, spc_t c, float a, int how)
{
    uint32_t i;
    for (i = 0; i < 64; i++) {
        spc_t v = sunpack((uint32_t)t->g[i] | (i < 32 ? (uint32_t)t->r[i] | t->b[i] : 0u));
        const uint32_t m = spack(how == 1 ? smix(c, v, a) : smix(v, how ? sunpack(i << 5 | (i < 32 ? i << 11 | i : 0u)) : c, a));
        t->g[i] = (uint16_t)(m & 0x07E0u);
        if (i < 32) {
            t->r[i] = (uint16_t)(m & 0xF800u);
            t->b[i] = (uint16_t)(m & 0x001Fu);
        }
    }
}
static inline uint16_t mt_of(const mixt_t *t, uint32_t v) { return (uint16_t)(t->r[v >> 11] | t->g[v >> 5 & 63u] | t->b[v & 31u]); }
static void sp_fill(uint16_t *p, int32_t n, uint32_t v)
{
    sp2_t *q;
    if (n > 0 && (uintptr_t)p & 2u) {
        *p++ = (uint16_t)v;
        n--;
    }
    v |= v << 16;
    for (q = (sp2_t *)(void *)p; n >= 2; n -= 2)
        *q++ = v;
    if (n > 0)
        *(uint16_t *)(void *)q = (uint16_t)v;
}
static void sp_rect(int32_t x0, int32_t y0, int32_t x1, int32_t y1, spc_t c, float a)   /* [x0,x1) x [y0,y1) */
{
    int32_t x, y;
    if (y0 < sp_y0) y0 = sp_y0;
    if (y1 > sp_y1) y1 = sp_y1;
    if (x0 < 0) x0 = 0;
    if (x1 > 240) x1 = 240;
    if (x0 >= x1 || y0 >= y1 || a <= 0.0f)
        return;
    if (a >= 1.0f) {
        const uint32_t v = spack(c);
        for (y = y0; y < y1; y++)
            sp_fill(sp_px + (y - sp_y0) * 240 + x0, x1 - x0, v);
    } else if ((x1 - x0) * (y1 - y0) > 100) {
        mixt_t t;
        mt_same(&t);
        mt_mix(&t, c, a, 0);
        for (y = y0; y < y1; y++) {
            uint16_t *p = sp_px + (y - sp_y0) * 240 + x0;
            for (x = x1 - x0; x > 0; x--, p++)
                *p = mt_of(&t, *p);
        }
    } else
        for (y = y0; y < y1; y++)
            for (x = x0; x < x1; x++)
                sp_px[(y - sp_y0) * 240 + x] = spack(smix(sp_get(x, y), c, a));
}

/* ---- maths (no libm) ---- */
static inline float sclip(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }
static inline float ssm(float x) { x = sclip(x); return x * x * (3.0f - 2.0f * x); }
static inline float sfloor(float x) { int32_t i = (int32_t)x; return (float)(i - (x < (float)i)); }
static inline float smod(float x, float m) { return x - m * sfloor(x / m); }
static inline int32_t sround(float x) { return (int32_t)sfloor(x + 0.5f); }
static float senv(float dt, float a, float d)  /* soft LED envelope: dt seconds since the trigger */
{
    if (dt < 0.0f)
        return 0.0f;
    if (dt < a)
        return dt / a;
    return fm_expf(-(dt - a) / d);
}

/* ---- text: exact masks from splash_data.h ---- */
static const spl_text_t *spl_text(const char *s)
{
    uint32_t i, j;
    for (i = 0; i < SPL_NTEXT; i++) {
        for (j = 0; s[j] && s[j] == SPL_TEXT[i].s[j]; j++)
            ;
        if (!s[j] && !SPL_TEXT[i].s[j])
            return &SPL_TEXT[i];
    }
    return &SPL_TEXT[0];
}
static void sp_text(const spl_text_t *t, int32_t y, int32_t x, spc_t c, float a)
{
    int32_t i, j, bpr = (t->w + 7) / 8;
    if (a <= 0.0f || y + t->h <= sp_y0 || y >= sp_y1)
        return;
    for (j = 0; j < t->h; j++)
        for (i = 0; i < t->w; i++)
            if (t->b[j * bpr + i / 8] & (0x80u >> (i & 7)))
                sp_mix(x + i, y + j, c, a);
}

/* ---- the logo: Tall Black 3x, chrome bands, "-1" in LED bands, black outline, shadow, top/left light ---- */
static inline int spl_l1(int32_t gx, int32_t gy)
{
    if ((uint32_t)gx >= SPL_L1_W || (uint32_t)gy >= SPL_L1_H)
        return 0;
    return (SPL_L1[gy * ((SPL_L1_W + 7) / 8) + gx / 8] >> (7 - (gx & 7))) & 1;
}
/* a row of the 3x mask and its margin, a bit a pixel: bit 8 is the logo's left edge */
#define SPL_BW 8
_Static_assert(SPL_LW + 16 <= SPL_BW * 32, "spl_bits");
static void spl_bits(int32_t y, uint32_t *m)
{
    int32_t gx, p;
    for (gx = 0; gx < SPL_BW; gx++)
        m[gx] = 0;
    if (y < 0 || y >= SPL_LH)
        return;
    for (gx = 0, p = 8; gx < SPL_L1_W; gx++, p += 3)
        if (spl_l1(gx, y / 3)) {
            m[p >> 5] |= 7u << (p & 31);
            if ((p & 31) > 29)
                m[(p >> 5) + 1] |= 7u >> (32 - (p & 31));
        }
}
/* the mask grown by a pixel all around */
static void spl_grow(int32_t y, uint32_t *m)
{
    uint32_t a[3][SPL_BW], o[SPL_BW];
    int32_t i;
    for (i = 0; i < 3; i++)
        spl_bits(y - 1 + i, a[i]);
    for (i = 0; i < SPL_BW; i++)
        o[i] = a[0][i] | a[1][i] | a[2][i];
    for (i = 0; i < SPL_BW; i++)
        m[i] = o[i] | o[i] << 1 | (i ? o[i - 1] >> 31 : 0u) | o[i] >> 1 | (i < SPL_BW - 1 ? o[i + 1] << 31 : 0u);
}
static void spl_logo(float lock)               /* revealed left of the lock wipe, with its warm edge */
{
    int32_t p, y, cut = (int32_t)lock, ya = SPL_LY - SPL_P, yb = SPL_LY + SPL_LH + SPL_P;
    if (ya < sp_y0) ya = sp_y0;
    if (yb > sp_y1) yb = sp_y1;
    for (y = ya; y < yb; y++) {
        const int32_t ly = y - SPL_LY;
        uint32_t m[SPL_BW], up[SPL_BW], dil[SPL_BW], sh[SPL_BW];
        spl_bits(ly, m);
        spl_bits(ly - 1, up);
        spl_grow(ly, dil);
        spl_grow(ly - 2, sh);
        for (p = 8 - SPL_P; p < 8 + SPL_LW + SPL_P && p - 8 < cut + 8; p++) {
            const uint32_t k = (uint32_t)p >> 5, b = 1u << (p & 31);
            const int32_t lx = p - 8, x = SPL_LX + lx;
            uint32_t v;
            if (m[k] & b)                      /* chrome, lit from the top and the left */
                v = !(up[k] & b) || !(m[(p - 1) >> 5] >> ((p - 1) & 31) & 1u) ? 0xFFFFu : lx >= SPL_LED_X ? SPL_LEDB[ly] : SPL_CHROME[ly];
            else if (dil[k] & b)
                v = 0;
            else if (sh[(p - 2) >> 5] >> ((p - 2) & 31) & 1u)
                v = RGB(8, 8, 10);
            else
                continue;
            if (lx < cut)
                sp_px[(y - sp_y0) * 240 + x] = (uint16_t)v;
            else
                sp_mix(x, y, SC_WARM, 1.0f - (float)(lx - cut) / 8.0f);
        }
    }
}

/* ---- the layout ---- */
static void spl_layout(float a)
{
    sp_rect(0, 0, 240, 20, spc(14, 15, 18), a);
    sp_rect(0, 20, 240, 21, spc(56, 58, 66), a);
    sp_rect(0, 21, 240, 22, spc(8, 8, 10), a);
    sp_rect(SPL_WX0, SPL_WY0, SPL_WX1, SPL_WY1, SC_PANEL, a);
    sp_rect(SPL_WX0, SPL_WY0, SPL_WX1, SPL_WY0 + 1, spc(10, 10, 12), a);
    sp_rect(SPL_WX0, SPL_WY1 - 1, SPL_WX1, SPL_WY1, spc(66, 68, 76), a);
}
static void spl_cells(float a)
{
    int32_t k, s;
    if (a <= 0.0f)
        return;
    for (k = 0; k < 4; k++)
        for (s = 0; s < 16; s++) {
            int32_t x = 40 + s * 12, y = 122 + k * 13;
            sp_rect(x, y, x + 11, y + 11, spc(30, 32, 37), a);
            sp_rect(x, y + 10, x + 11, y + 11, spc(14, 14, 16), a);
        }
}
static spc_t spl_keyc(int32_t k) { return SC_PART[k / 4]; }
static void spl_key(int32_t x, int32_t y, spc_t c, float lvl, float a)
{
    spc_t base = sscale(c, 0.25f + 0.75f * lvl), hi = sadd(base, 60.0f), lo = sscale(base, 0.6f);
    spc_t glint = smix(base, sadd(base, 120.0f), sclip((lvl - 0.4f) / 0.6f));
    int32_t i, j;
    if (y + 13 <= sp_y0 || y >= sp_y1)
        return;
    if (a >= 1.0f) {
        sp_rect(x, y, x + 13, y + 13, spc(10, 10, 12), 1.0f);
        sp_rect(x + 1, y + 1, x + 12, y + 12, base, 1.0f);
        sp_rect(x + 2, y + 1, x + 11, y + 2, hi, 1.0f);
        sp_rect(x + 2, y + 11, x + 11, y + 12, lo, 1.0f);
        sp_rect(x + 3, y + 3, x + 10, y + 5, glint, 1.0f);
        return;
    }
    for (j = 0; j < 13; j++)
        for (i = 0; i < 13; i++) {
            spc_t v = spc(10, 10, 12);
            if (j >= 1 && j < 12 && i >= 1 && i < 12) {
                v = base;
                if (j == 1 && i >= 2 && i < 11) v = hi;
                if (j == 11 && i >= 2 && i < 11) v = lo;
                if (j >= 3 && j < 5 && i >= 3 && i < 10) v = glint;
            }
            sp_mix(x + i, y + j, v, a);
        }
}
static const char *const SPL_NUM[16] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16"};
static float spl_keylvl(float t, int32_t k)
{
    float tw = 2.0f * SPL_B, s16 = tw / 16.0f, l;
    if (t < tw)
        l = senv(t - (float)k * s16, 0.03f, 0.09f) + (t >= (float)k * s16 ? 0.18f : 0.0f);
    else
        l = senv(t - tw - (float)k * 0.012f, 0.03f, 0.2f) * 0.9f + (k % 4 == 0 ? 0.35f : 0.12f);
    return l > 1.0f ? 1.0f : l;
}
static void spl_keynum(float t, int32_t k, int32_t dy, float a)   /* a step key and its number */
{
    int32_t x = 1 + k * 15;
    float lvl = spl_keylvl(t, k);
    const spl_text_t *n = spl_text(SPL_NUM[k]);
    spl_key(x, 180 + dy, spl_keyc(k), lvl, a);
    sp_text(n, 197 + dy, x + 7 - n->w / 2, smix(spc(84, 86, 94), spc(232, 234, 240), lvl),
            a * ssm(t / 0.2f - (float)k * 0.02f));
}

/* ---- the sequencer scene, t = seconds since the intro ended ---- */
static void spl_scene(float t, int keys)
{
    float tw = 2.0f * SPL_B, s16 = tw / 16.0f, hdr_a = ssm(t / 0.16f), ph, lock, kick, e, lv;
    int32_t step = t < tw ? (int32_t)(t / s16) : 15, s, k, gx, gy;
    spc_t under;
    const spl_text_t *bpm = spl_text("125 BPM");
    char pos[6];
    if (step > 15)
        step = 15;
    /* header */
    if (sp_y0 < 22) {
        spc_t pc = smix(spc(90, 30, 20), SC_LED, 0.6f + 0.4f * senv(smod(t, SPL_B), 0.02f, 0.15f));
        int32_t bx = 240 - 14 - bpm->w;
        for (gy = 0; gy < 7; gy++)
            for (gx = 0; gx < 4; gx++)
                if (SPL_PLAY[gy] & (8u >> gx))
                    sp_mix(6 + gx, 7 + gy, pc, hdr_a);
        sp_text(spl_text("A1"), 6, 16, spc(200, 204, 212), hdr_a);
        pos[0] = '1'; pos[1] = '.'; pos[2] = (char)('1' + step / 4); pos[3] = '.'; pos[4] = (char)('1' + step % 4); pos[5] = 0;
        sp_text(spl_text(pos), 6, 36, spc(232, 234, 240), hdr_a);
        sp_text(bpm, 6, 240 - 6 - bpm->w, spc(200, 204, 212), hdr_a);
        e = senv(smod(t, SPL_B), 0.02f, 0.12f);
        sp_rect(bx, 7, bx + 6, 13, smix(spc(70, 22, 16), SC_LED, e), hdr_a);
        lv = t < tw ? 0.35f + 0.65f * senv(smod(t, SPL_B / 2.0f), 0.02f, 0.10f) : senv(smod(t - tw, SPL_B), 0.02f, 0.18f);
        for (s = 0; s < 10; s++) {
            spc_t c = s < 6 ? spc(130, 240, 90) : s < 8 ? spc(255, 150, 40) : SC_LED;
            float on = sclip(lv * 10.0f - (float)s);
            sp_rect(80 + s * 4, 8, 83 + s * 4, 12, sscale(c, 0.2f + 0.8f * on), hdr_a);
        }
    }
    /* the LED matrix: a power-on wave, then the playhead writes the logo */
    ph = t / tw * (float)(SPL_L1_W + 1);
    lock = t >= tw ? (t - tw) / 0.12f * (float)(SPL_LW + 30) - 15.0f : -99.0f;
    kick = t >= tw ? senv(smod(t - tw, SPL_B), 0.02f, 0.12f) : 0.0f;
    under = spc(SC_PANEL.r + SC_DIM.r * 0.35f * kick, SC_PANEL.g + SC_DIM.g * 0.35f * kick, SC_PANEL.b + SC_DIM.b * 0.35f * kick);
    if (sp_y0 < SPL_LY + SPL_LH + 2 && sp_y1 > SPL_LY - 2)
        for (gy = 0; gy < SPL_L1_H; gy++) {
            int32_t y = SPL_LY + gy * 3;
            if (y + 3 <= sp_y0 || y - 1 >= sp_y1)
                continue;
            for (gx = 0; gx < SPL_L1_W; gx++) {
                int32_t x = SPL_LX + gx * 3;
                float on = ssm(t / 0.12f - (float)(gx + gy * 2) / (float)(SPL_L1_W + 2 * SPL_L1_H));
                if (on <= 0.0f)
                    continue;
                if ((float)(x + 2) < (float)SPL_LX + lock) {
                    sp_rect(x, y, x + 2, y + 2, under, 1.0f);
                    continue;
                }
                if (spl_l1(gx, gy) && (float)gx < ph) {
                    float hot = senv((ph - (float)gx) * tw / (float)(SPL_L1_W + 1), 0.0f, 0.07f);
                    sp_rect(x, y, x + 2, y + 2, smix(SC_LED, SC_WARM, hot), 1.0f);
                    sp_set(x, y, smix(spc(255, 170, 130), spc(255, 245, 235), hot));
                    if (hot > 0.3f) {
                        static const int8_t N[8][2] = {{-1, 0}, {2, 0}, {0, -1}, {0, 2}, {-1, 1}, {2, 1}, {1, -1}, {1, 2}};
                        int32_t n;
                        for (n = 0; n < 8; n++)
                            sp_mix(x + N[n][0], y + N[n][1], sscale(SC_LED, 0.7f), hot * 0.6f);
                    }
                } else {
                    sp_rect(x, y, x + 2, y + 2, smix(SC_PANEL, SC_DIM, on), 1.0f);
                }
            }
        }
    if (t < tw) {                                   /* the playhead: a soft glowing ruler */
        int32_t px = SPL_LX + (int32_t)(ph * 3.0f) - 1, dy;
        if (px > SPL_WX0 && px < SPL_WX1 - 1) {
            sp_rect(px, SPL_WY0 + 6, px + 1, SPL_WY1 - 6, SC_CORE, 1.0f);
            sp_rect(px - 1, SPL_WY0 + 6, px, SPL_WY1 - 6, SC_LED, 0.55f);
            sp_rect(px + 1, SPL_WY0 + 6, px + 2, SPL_WY1 - 6, SC_LED, 0.35f);
            sp_rect(px - 2, SPL_WY0 + 6, px - 1, SPL_WY1 - 6, SC_LED, 0.2f);
            for (dy = 0; dy < 3; dy++)
                sp_rect(px - 2 + dy, SPL_WY0 + 2 + dy, px + 3 - dy, SPL_WY0 + 3 + dy, SC_CORE, 1.0f);
        }
    } else {                                        /* chrome behind the warm lock wipe, a soft flash */
        spl_logo(lock);
        sp_rect(SPL_WX0, SPL_WY0, SPL_WX1, SPL_WY1, SC_WARM, senv(t - tw, 0.02f, 0.08f) * 0.18f);
    }
    /* lanes */
    if (sp_y1 > 120 && sp_y0 < 176)
        for (k = 0; k < 4; k++) {
            static const char *const LN[4] = {"909", "808", "303A", "303B"};
            int32_t y = 122 + k * 13, n;
            spc_t c = SC_PART[k];
            float la = ssm((t - tw - (float)k * 0.03f) / 0.12f);
            sp_text(spl_text(LN[k]), y + 2, 6, smix(spc(70, 72, 80), c, la), ssm(t / 0.16f - (float)k * 0.15f));
            for (n = 1; n <= SPL_NOTES[k][0]; n++) {
                int32_t st = SPL_NOTES[k][n], x = 40 + st * 12;
                float ts = ((float)st + 0.5f) * s16, hit, lvl;
                spc_t cc;
                if (t < ts)
                    continue;
                e = senv(t - ts, 0.02f, 0.10f);
                hit = t >= tw ? senv(t - tw - (float)st * 0.006f, 0.02f, 0.15f) : 0.0f;
                lvl = 0.55f + 0.45f * (e > hit ? e : hit);
                cc = sscale(c, lvl);
                sp_rect(x + 2, y + 2, x + 9, y + 8, cc, 1.0f);
                sp_rect(x + 2, y + 2, x + 9, y + 3, sadd(cc, 70.0f), 1.0f);
            }
            if (t < tw) {
                int32_t x = 40 + step * 12;
                sp_rect(x, y, x + 11, y + 11, spc(230, 232, 238), 0.16f);
            }
        }
    if (keys && sp_y1 > 180)
        for (k = 0; k < 16; k++)
            spl_keynum(t, k, 0, 1.0f);
}

/* ---- the intro ---- */
static const int16_t SPL_RULE_Y[7] = {20, 26, 113, 120, 176, 179, 193};
static const int16_t SPL_RULE_YH[7] = {19, 34, 114, 127, 191, 222, 239};
static const int16_t SPL_RULE_YS[7] = {20, 26, 113, 120, 176, 179, 208};
static spc_t spl_rulec(int32_t j)
{
    static const uint8_t P[7] = {9, 0, 1, 2, 3, 4, 9};   /* 9: LED */
    return P[j] == 9 ? SC_LED : SC_PART[P[j]];
}
static void spl_copper(int32_t y, spc_t c, float a, int32_t x0, int32_t x1)
{
    static const float PROF[5] = {0.18f, 0.55f, 1.0f, 0.55f, 0.18f};
    int32_t d;
    if (a <= 0.0f)
        return;
    for (d = -2; d <= 2; d++) {
        spc_t col = d ? sscale(c, PROF[d + 2]) : smix(c, SC_CORE, 0.45f);
        sp_rect(x0, y + d, x1, y + d + 1, col, a * (d == 0 ? 1.0f : 0.9f));
    }
}
static void spl_intro(float t)
{
    float p = t / SPL_TIN, k;
    int32_t cy = 120, j;
    if (p < 0.25f) {
        float a = ssm(p / 0.2f);
        int32_t x, y;
        for (y = -6; y <= 6; y++)
            for (x = -6; x <= 6; x++) {
                float g = sclip(1.0f - fm_sqrtf((float)(x * x + y * y)) / 6.5f);
                sp_mix(120 + x, cy + y, SC_LED, g * g * a);
            }
        sp_rect(119, cy - 1, 121, cy + 1, spc(255, 220, 200), a);
        return;
    }
    if (p < 0.5f) {
        int32_t hw;
        k = ssm((p - 0.25f) / 0.22f);
        hw = (int32_t)(2.0f + 118.0f * k);
        spl_copper(cy, SC_LED, 1.0f, 120 - hw, 120 + hw);
        return;
    }
    if (p < 0.75f) {
        k = ssm((p - 0.5f) / 0.22f);
        for (j = 0; j < 7; j++)
            spl_copper(sround((float)cy + (float)(SPL_RULE_Y[j] - cy) * k), smix(SC_LED, spl_rulec(j), k), 1.0f, 0, 240);
        return;
    }
    k = (p - 0.75f) / 0.25f;
    spl_layout(ssm(k));
    spl_cells(ssm(k * 1.3f - 0.2f));
    for (j = 0; j < 7; j++)
        spl_copper(SPL_RULE_Y[j], spl_rulec(j), 1.0f - ssm(k * 1.4f - (float)j * 0.04f), 0, 240);
    for (j = 0; j < 16; j++) {
        float e = ssm(k * 2.2f - (float)j * 0.06f);
        if (e > 0.0f)
            spl_key(1 + j * 15, 180 + sround((1.0f - e) * 10.0f), spl_keyc(j), 0.0f, e);
    }
}

/* one frame before the outro, rows [y0, y1) into sp_px */
static void spl_draw(float t, int keys)
{
    if (t < SPL_TIN) {
        sp_rect(0, sp_y0, 240, sp_y1, spc(0, 0, 0), 1.0f);
        spl_intro(t);
        return;
    }
    sp_rect(0, sp_y0, 240, sp_y1, SC_BG, 1.0f);
    spl_layout(1.0f);
    spl_cells(1.0f);
    spl_scene(t - SPL_TIN, keys);
}

/* ---- pictures packed into the canvas ---- */
/* Bands of SQ_H rows, each by itself: words n (0x4000: the pixel before again, 0x8000: the row above again, else as they
 * follow), so that unpacking is copying. The splash's last picture takes about 6 KB, the first screen 29. */
#define SQ_H 16
#define SQ_N (240 / SQ_H)
#define SQ_B (240u * SQ_H)
#define SQ_AT (SQ_B * 4u)                           /* two bands to unpack into, two to send, then the packed ones */
#define SQ_NONE 0xFFFFu
#ifdef X0X_HOST
static uint32_t SQ_END = CV_MAX;                     /* (tests: what if it does not all fit) */
#else
#define SQ_END CV_MAX
#endif
static uint16_t sq_at[2][SQ_N], sq_n;                /* where each band of the two pictures lies; SQ_NONE: not kept */
static int8_t sq_in[2], sq_done;                     /* the first screen's bands unpacked now; how many are packed */
static void sq_pack(int pic, int32_t band, const uint16_t *s)
{
    uint16_t *o = cv_px + SQ_AT + sq_n, *const end = cv_px + SQ_END, *lit = 0;
    const uint16_t *const s0 = s, *const e = s + 240 * SQ_H;
    sq_at[pic][band] = SQ_NONE;
    while (s < e) {
        const uint16_t *a = s, *b = s;
        if (end - o < 2)
            return;                                 /* no room: drawn again each time */
        if (s > s0)
            while (a < e && *a == a[-1])
                a++;
        if (s - s0 >= 240)
            while (b < e && *b == b[-240])
                b++;
        if (a - s >= 2 || b - s >= 2) {
            *o++ = (uint16_t)(a > b ? 0x4000 | (a - s) : 0x8000 | (b - s));
            s = a > b ? a : b;
            lit = 0;
        } else {
            if (!lit) {
                lit = o++;
                *lit = 0;
            }
            *o++ = *s++;
            ++*lit;
        }
    }
    sq_at[pic][band] = sq_n;
    sq_n = (uint16_t)(o - (cv_px + SQ_AT));
}
_Static_assert(240 * SQ_H < 0x4000 && CV_MAX < SQ_NONE, "sq_pack");

/* ---- the outro ---- */
static const uint8_t SPL_HKEYX[16] = {5, 19, 33, 47, 62, 76, 90, 104, 119, 133, 147, 161, 176, 190, 204, 218};
#define SPL_KEY_Y0 191                               /* the rows the first screen's keys rise through */
#define SPL_KEY_Y1 234

/* a band of the splash as it stood when the outro began, or of the first screen */
static void spl_paint(int pic, int32_t band, uint16_t *d)
{
    uint32_t i;
    if (!pic) {
        sp_px = d;
        sp_y0 = band * SQ_H;
        sp_y1 = sp_y0 + SQ_H;
        spl_draw(SPL_TOUT - 0.000001f, 0);
        return;
    }
    wx0 = 0;
    wx1 = 240;
    wy0 = band * SQ_H;
    wy1 = wy0 + SQ_H;
    cv_w = 240;
    cv_h = SQ_H;
    w_paint = w_quiet = 1;                           /* (nothing is noted: the screen gets all of it after the splash) */
    w_page();
    w_paint = w_quiet = 0;
    for (i = 0; i < SQ_B; i++)                       /* (it always paints at the canvas's start) */
        d[i] = swap16(cv_px[i]);
}
static void sq_band(int pic, int32_t band, uint16_t *d)
{
    const uint16_t *s = cv_px + SQ_AT + sq_at[pic][band], *const e = d + 240 * SQ_H;
    if (sq_at[pic][band] == SQ_NONE) {
        spl_paint(pic, band, d);
        return;
    }
    while (d < e) {
        const uint32_t w = *s++;
        int32_t n = (int32_t)(w & 0x3FFFu);
        if (w & 0x4000u) {
            sp_fill(d, n, d[-1]);
            d += n;
        } else {
            const uint16_t *q = w & 0x8000u ? d - 240 : s;
            if (!(w & 0x8000u))
                s += n;
            for (; n > 0; n--)
                *d++ = *q++;
        }
    }
}
/* the first screen's band where it can be read, the one above it too if asked for */
static const uint16_t *spl_first(int32_t band, int above)
{
    const int s = band & 1;
    if (sq_in[s] != band)
        sq_band(1, band, cv_px + SQ_B * (uint32_t)s);
    sq_in[s] = (int8_t)band;
    if (sq_at[1][band] == SQ_NONE && s)
        sq_in[0] = -1;                               /* (painted there first) */
    if (above && sq_in[!s] != band - 1) {
        sq_band(1, band - 1, cv_px + SQ_B * (uint32_t)!s);
        sq_in[!s] = (int8_t)(band - 1);
        if (sq_at[1][band - 1] == SQ_NONE && !s) {
            sq_band(1, band, cv_px);
            sq_in[0] = (int8_t)band;
        }
    }
    return cv_px + SQ_B * (uint32_t)s;
}
static void spl_outro(int32_t band, uint16_t *o)
{
    static const int16_t SB[3][2] = {{0, 20}, {26, 113}, {120, 176}};
    static const int16_t HB[6][2] = {{0, 19}, {19, 34}, {34, 114}, {114, 127}, {127, 191}, {222, 240}};
    const int32_t y0 = band * SQ_H, y1 = y0 + SQ_H;
    const float k = spl_k, gl = ssm(k / 0.12f) * (1.0f - ssm((k - 0.55f) / 0.3f)), mv = ssm((k - 0.22f) / 0.3f), f = ssm((k - 0.88f) / 0.12f);
    const spc_t bg = sunpack(spack(smix(SC_BG, SC_HBG, ssm((k - 0.3f) / 0.2f))));
    const uint16_t *home = 0;
    int32_t x, y, i, j;
    mixt_t t;
    /* 1) the splash fades back into its rules */
    for (j = 0; j < 3 && !home; j++)
        if (k - 0.03f * (float)j < 0.26f && y0 < SB[j][1] && y1 > SB[j][0]) {
            sq_in[0] = -1;
            sq_band(0, band, cv_px);
            home = cv_px;
        }
    sp_px = o;
    sp_y0 = y0;
    sp_y1 = y1;
    sp_rect(0, y0, 240, y1, bg, 1.0f);
    for (j = 0; j < 3; j++) {
        const float c = ssm((k - 0.03f * (float)j) / 0.26f);
        const int32_t a = SB[j][0] > y0 ? SB[j][0] : y0, b = SB[j][1] < y1 ? SB[j][1] : y1;
        if (c >= 1.0f || a >= b)
            continue;
        mt_same(&t);
        mt_mix(&t, bg, 1.0f - c, 1);
        for (i = (a - y0) * 240; i < (b - y0) * 240; i++)
            o[i] = mt_of(&t, home[i]);
    }
    for (j = 0; j < 16 && y1 > 180; j++) {         /* ... and its keys sink away */
        const float ck = ssm((k - (float)j * 0.008f) / 0.24f);
        const int32_t dy = sround(ck * 10.0f), xk = 1 + j * 15, a = 180 + dy > y0 ? 180 + dy : y0, b = 207 + dy < y1 ? 207 + dy : y1;
        if (ck >= 1.0f || a >= b)
            continue;
        sp_rect(xk, a, xk + 14, b, SC_BG, 1.0f);
        spl_keynum(SPL_TOUT - SPL_TIN - 0.000001f, j, dy, 1.0f);
        mt_same(&t);
        mt_mix(&t, bg, 1.0f - ck, 1);
        for (y = a; y < b; y++)
            for (x = xk; x < xk + 14 && x < 240; x++)
                o[(y - y0) * 240 + x] = mt_of(&t, o[(y - y0) * 240 + x]);
    }
    /* 2) the copper rules glow, glide to the first screen's lines and cool */
    for (j = 0; j < 7; j++)
        spl_copper(sround((float)SPL_RULE_YS[j] + (float)(SPL_RULE_YH[j] - SPL_RULE_YS[j]) * mv), spl_rulec(j), gl, 0, 240);
    if (k <= 0.45f)
        return;
    /* 3) the first screen fades up out of them, top to bottom, its keys rise in one by one, and all settles onto it */
    home = spl_first(band, y1 > SPL_KEY_Y0 && y0 < SPL_KEY_Y1);
    i = -1;                                         /* what t is for: the row's colour and place */
    for (y = y0; y < y1; y++) {
        uint16_t *p = o + (y - y0) * 240;
        const uint16_t *h = home + (y - y0) * 240;
        const int keys = y >= SPL_KEY_Y0 && y < SPL_KEY_Y1;
        float a = 0.0f;
        for (j = 0; j < 6 && (y < HB[j][0] || y >= HB[j][1]); j++)
            ;
        if (j < 6)
            a = ssm((k - 0.45f - 0.04f * (float)j) / 0.3f);
        if (a > 0.0f || (f > 0.0f && !keys)) {     /* (by now a row is one colour) */
            if (i != ((int32_t)*p | j << 16 | keys << 20)) {
                i = (int32_t)*p | j << 16 | keys << 20;
                mt_same(&t);
                mt_mix(&t, sunpack(*p), a, 1);
                if (f > 0.0f && !keys)
                    mt_mix(&t, bg, f, 2);
            }
            for (x = 0; x < 240; x++)
                p[x] = mt_of(&t, h[x]);
        }
        if (!keys)
            continue;
        for (j = 0; j < 16; j++) {
            const float e = ssm((k - 0.5f - (float)j * 0.014f) / 0.22f);
            const int32_t dy = sround((1.0f - e) * 12.0f), r = y - dy;
            if (e <= 0.0f || r < SPL_KEY_Y0 || r >= 222)
                continue;
            h = cv_px + SQ_B * (uint32_t)(r / SQ_H & 1) + r % SQ_H * 240;
            for (x = SPL_HKEYX[j] - 1; x < SPL_HKEYX[j] + 12; x++)
                p[x] = e >= 1.0f ? h[x] : spack(smix(sunpack(p[x]), sunpack(h[x]), e));
        }
        h = home + (y - y0) * 240;
        for (x = 0; x < 240 && f > 0.0f; x++)
            p[x] = p[x] == h[x] ? p[x] : spack(smix(sunpack(p[x]), sunpack(h[x]), f));
    }
}
/* the two pictures, the splash's last and then the first screen: two bands a frame from the lock on, and whatever is
 * missing when it is needed. The start of the canvas must have left for the screen. */
static void spl_pack(int32_t upto)
{
    int32_t n;
    if (!sq_done) {
        sq_n = 0;
        w_now();
    }
    for (n = 2; sq_done < 2 * SQ_N && (n > 0 || sq_done < upto); n--, sq_done++) {
        const int pic = sq_done / SQ_N;
        const int32_t band = sq_done % SQ_N;
        if (!pic && band * SQ_H >= 176) {            /* (only its keys are there, which are drawn as they sink) */
            n++;
            continue;
        }
        spl_paint(pic, band, cv_px);
        sq_pack(pic, band, cv_px);
    }
    sq_in[0] = sq_in[1] = -1;
}

/* the FM-1's own byte order, two pixels at a time (from an even place) */
static void sp_send(uint16_t *p, int32_t y, int32_t h)
{
    sp2_t *q = (sp2_t *)(void *)p;
    uint32_t i, v;
    for (i = (uint32_t)h * 120u; i; i--, q++) {
        v = *q;
        *q = (v >> 8 & 0x00FF00FFu) | (v & 0x00FF00FFu) << 8;
    }
    lcd_blit(0, (uint32_t)y, 240, (uint32_t)h, p);
}

/* a pixel skin's splash: drawn at its own size, 120 x 120, in one go (pixel.c pr), then doubled on its way out */
#define SPP_H 40
static void spp_frame(float t)
{
    uint16_t *const buf = cv_px + 120 * 120;
    int32_t b, x, y;
    w_now();
    wx0 = wy0 = 0;
    wx1 = wy1 = 240;
    w_paint = w_quiet = p_own = 1;
    p_t = t;
    p_page();
    p_t = -1.0f;
    w_paint = w_quiet = p_own = 0;
    for (b = 0; b < 240 / SPP_H; b++) {
        sp2_t *o = (sp2_t *)(void *)(buf + (b & 1) * 240 * SPP_H);
        const uint16_t *s = cv_px + b * (SPP_H / 2) * 120;
        lcd_sync();                                  /* the band before is on its way out; the one before that has left */
        for (y = 0; y < SPP_H / 2; y++, o += 120)
            for (x = 0; x < 120; x++, o++) {
                const uint32_t v = *s++;
                o[0] = o[120] = v | v << 16;
            }
        lcd_blit(0, (uint32_t)(b * SPP_H), 240, SPP_H, buf + (b & 1) * 240 * SPP_H);
    }
}
_Static_assert(120 * 120 + 2 * 240 * SPP_H <= CV_MAX, "spp_frame");

/* the frame at ms since the splash began; 0 once it is over */
#define SPL_H 24                                    /* rows in a band before the outro: two of them clear of SQ_AT */
_Static_assert(2u * 240u * SPL_H <= SQ_AT, "splash");
int ui_splash_frame(uint32_t ms)
{
    const float t = (float)ms / 1000.0f;
    int32_t b;
    if (t >= SPL_TEND)
        return 0;
    if (!spl_on) {
        cv_begin_raw(240, CV_MAX / 240);             /* all of the canvas is the splash's */
        spl_on = 1;
        sq_done = 0;
    }
    if (skin_now())
        spp_frame(t);
    else if (t < SPL_TOUT) {
        if (t >= SPL_TIN + 2.0f * SPL_B) {
            lcd_sync();
            spl_pack(0);
        }
        for (b = 0; b < 240 / SPL_H; b++) {
            sp_px = cv_px + (b & 1) * 240 * SPL_H;
            sp_y0 = b * SPL_H;
            sp_y1 = sp_y0 + SPL_H;
            spl_draw(t, 1);
            sp_send(sp_px, sp_y0, SPL_H);
        }
    } else {
        spl_k = (t - SPL_TOUT) / (SPL_TEND - SPL_TOUT);
        lcd_sync();
        spl_pack(spl_k > 0.4f ? 2 * SQ_N : SQ_N);
        for (b = 0; b < SQ_N; b++) {
            uint16_t *const o = cv_px + SQ_B * (uint32_t)(2 + (b & 1));
            spl_outro(b, o);
            sp_send(o, b * SQ_H, SQ_H);
        }
    }
    return 1;
}

/* from here on that part of the canvas is the sound's (no splash: the simulator calls it) */
void ui_heads_in(void)
{
    _Static_assert(CV_HEADS * 2u >= RBD_HEADS * (sizeof(rbd_head_t) + RBD_COCK), "the drums' first moments, and the cocked drums");
    rbd_heads_in(cv_px + CV_DRAW, (uint8_t *)(cv_px + CV_DRAW) + RBD_HEADS * sizeof(rbd_head_t));
}

/* after the last frame: the UI sends its whole screen on its next frame */
void ui_splash_end(void)
{
    spl_on = 0;
    lcd_sync();
    ui_heads_in();
    w_reset();
}
