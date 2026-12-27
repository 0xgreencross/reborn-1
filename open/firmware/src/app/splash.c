/* ReBorn-1 boot splash (approved 2026-12-21): a C port of the reference renderer
 * ui/splash5/seq7.py (frame() + outro2()), drawn live, 3.0 s at 125 BPM.
 *   0.00 - 0.48  intro: a red LED glows on, stretches into a copper bar, splits into part-coloured
 *                copper rules, the panels and keys open out of them
 *   0.48 - 1.44  the playhead writes REBORN-1 into the LED matrix once; lanes and keys chase softly
 *   1.44         lock: a warm glowing wipe turns the LEDs into the chrome logo
 *   1.92 - 3.00  outro: the splash fades back into its rules, the rules glide to the first screen's
 *                lines, the first screen fades up out of them and its keys rise in
 * Included by ui.c (it needs the canvas, the fonts and draw_header/main/knobs). No framebuffer: frames
 * before the outro are drawn into the canvas in two bands of 120 rows; in the outro the UI draws the
 * first screen as usual and each block it would send is caught (cv_commit / cv_commit_rect) and mixed
 * with the splash row by row, bottom-up, before it goes out. Data: splash_data.h (tools/gen_splash.py). */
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
static void sp_rect(int32_t x0, int32_t y0, int32_t x1, int32_t y1, spc_t c, float a)   /* [x0,x1) x [y0,y1) */
{
    int32_t x, y;
    if (y0 < sp_y0) y0 = sp_y0;
    if (y1 > sp_y1) y1 = sp_y1;
    if (x0 < 0) x0 = 0;
    if (x1 > 240) x1 = 240;
    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++)
            sp_px[(y - sp_y0) * 240 + x] = a >= 1.0f ? spack(c) : spack(smix(sp_get(x, y), c, a));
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
static inline int spl_m(int32_t x, int32_t y)  /* the 3x mask, in logo coordinates */
{
    if (x < 0 || y < 0)
        return 0;
    return spl_l1(x / 3, y / 3);
}
static inline int spl_dil(int32_t x, int32_t y)
{
    int32_t dx, dy;
    for (dy = -1; dy <= 1; dy++)
        for (dx = -1; dx <= 1; dx++)
            if (spl_m(x + dx, y + dy))
                return 1;
    return 0;
}
/* the art pixel at logo coordinates (x, y): 0 none, else 1 and *c */
static int spl_art(int32_t x, int32_t y, spc_t *c)
{
    if (spl_m(x, y)) {
        if (!spl_m(x, y - 1) || !spl_m(x - 1, y))
            *c = spc(255, 255, 255);
        else
            *c = sunpack(x >= SPL_LED_X ? SPL_LEDB[y] : SPL_CHROME[y]);
        return 1;
    }
    if (spl_dil(x, y)) {
        *c = spc(0, 0, 0);
        return 1;
    }
    if (spl_dil(x - 2, y - 2)) {
        *c = spc(8, 8, 10);
        return 1;
    }
    return 0;
}
static void spl_logo(float lock)               /* revealed left of the lock wipe, with its warm edge */
{
    int32_t x, y, cut = (int32_t)lock, ya = SPL_LY - SPL_P, yb = SPL_LY + SPL_LH + SPL_P;
    if (ya < sp_y0) ya = sp_y0;
    if (yb > sp_y1) yb = sp_y1;
    for (y = ya; y < yb; y++)
        for (x = SPL_LX - SPL_P; x < SPL_LX + SPL_LW + SPL_P; x++) {
            int32_t lx = x - SPL_LX, ly = y - SPL_LY;
            spc_t c;
            if (!spl_art(lx, ly, &c))
                continue;
            if (lx < cut)
                sp_set(x, y, c);
            else if (lx < cut + 8)
                sp_mix(x, y, SC_WARM, 1.0f - (float)(lx - cut) / 8.0f);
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
                    sp_rect(x, y, x + 2, y + 2, smix(SC_PANEL, spc(SC_PANEL.r + SC_DIM.r * 0.35f * kick,
                            SC_PANEL.g + SC_DIM.g * 0.35f * kick, SC_PANEL.b + SC_DIM.b * 0.35f * kick), 1.0f), 1.0f);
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

/* ---- the outro: mixed into the UI's own blocks as they are sent ---- */
static const uint8_t SPL_HKEYX[16] = {5, 19, 33, 47, 62, 76, 90, 104, 119, 133, 147, 161, 176, 190, 204, 218};
static uint16_t *spl_home;                         /* the UI block: rows [spl_hy0, spl_hy1), swapped */
static int32_t spl_hy0, spl_hy1;
static inline spc_t spl_hget(int32_t x, int32_t y)
{
    if (y < spl_hy0 || y >= spl_hy1)
        return SC_HBG;
    return sunpack(swap16(spl_home[(y - spl_hy0) * 240 + x]));
}
static void spl_outro_row(int32_t y, uint16_t *row, uint16_t *srcrow)
{
    static const int16_t SB[3][2] = {{0, 20}, {26, 113}, {120, 176}};
    static const int16_t HB[6][2] = {{0, 19}, {19, 34}, {34, 114}, {114, 127}, {127, 191}, {222, 240}};
    float k = spl_k, gl, mv, ts = SPL_TOUT - SPL_TIN - 0.000001f;
    int32_t x, j;
    spc_t bg = smix(SC_BG, SC_HBG, ssm((k - 0.3f) / 0.2f));
    sp_px = row;
    sp_y0 = y;
    sp_y1 = y + 1;
    sp_rect(0, y, 240, y + 1, bg, 1.0f);
    /* 1) the splash fades back into its rules */
    for (j = 0; j < 3; j++) {
        float c = ssm((k - 0.03f * (float)j) / 0.26f);
        if (c >= 1.0f || y < SB[j][0] || y >= SB[j][1])
            continue;
        sp_px = srcrow;                            /* the splash as it stood when the outro began */
        spl_draw(SPL_TOUT - 0.000001f, 0);
        sp_px = row;
        for (x = 0; x < 240; x++)
            sp_mix(x, y, sunpack(srcrow[x]), 1.0f - c);
    }
    if (y >= 179 && y < 240) {                     /* ... and its keys sink away */
        for (j = 0; j < 16; j++) {
            float ck = ssm((k - (float)j * 0.008f) / 0.24f);
            int32_t dy = sround(ck * 10.0f), xk = 1 + j * 15, i;
            if (ck >= 1.0f || y < 180 + dy || y >= 207 + dy)
                continue;
            sp_px = srcrow;                        /* the key's 14 x 27 block, on the splash background */
            for (i = 0; i < 14; i++)
                srcrow[xk + i < 240 ? xk + i : 239] = spack(SC_BG);
            spl_keynum(ts, j, dy, 1.0f);
            sp_px = row;
            for (i = 0; i < 14 && xk + i < 240; i++)
                sp_mix(xk + i, y, sunpack(srcrow[xk + i]), 1.0f - ck);
        }
    }
    /* 2) the copper rules glow, glide to the first screen's lines and cool */
    gl = ssm(k / 0.12f) * (1.0f - ssm((k - 0.55f) / 0.3f));
    mv = ssm((k - 0.22f) / 0.3f);
    for (j = 0; j < 7; j++)
        spl_copper(sround((float)SPL_RULE_YS[j] + (float)(SPL_RULE_YH[j] - SPL_RULE_YS[j]) * mv), spl_rulec(j), gl, 0, 240);
    /* 3) the first screen fades up out of them, top to bottom */
    for (j = 0; j < 6; j++) {
        float o = ssm((k - 0.45f - 0.04f * (float)j) / 0.3f);
        if (o <= 0.0f || y < HB[j][0] || y >= HB[j][1])
            continue;
        for (x = 0; x < 240; x++)
            sp_mix(x, y, spl_hget(x, y), o);
    }
    /* 4) its keys rise in one by one */
    for (j = 0; j < 16; j++) {
        float e = ssm((k - 0.5f - (float)j * 0.014f) / 0.22f);
        int32_t dy, xk, i;
        if (e <= 0.0f)
            continue;
        dy = sround((1.0f - e) * 12.0f);
        xk = SPL_HKEYX[j] - 1;
        if (y < 191 + dy || y >= 222 + dy)
            continue;
        for (i = 0; i < 13; i++)
            sp_mix(xk + i, y, spl_hget(xk + i, y - dy), e);
    }
    /* 5) and settles exactly onto it */
    {
        float f = ssm((k - 0.88f) / 0.12f);
        if (f > 0.0f)
            for (x = 0; x < 240; x++)
                sp_mix(x, y, spl_hget(x, y), f);
    }
}

/* a block the UI would send (canvas rows 0 .. h-1 = screen rows y0 ..): mixed bottom-up, then sent */
static void spl_compose(int32_t y0, int32_t h)
{
    uint16_t *row = cv_px + 240u * 142u, *srcrow = cv_px + 240u * 143u;   /* the canvas' last two rows: the
                                                     * UI's blocks use at most 100 (no RAM to spare) */
    int32_t y, x;
    spl_home = cv_px;
    spl_hy0 = y0;
    spl_hy1 = y0 + h;
    for (y = y0 + h - 1; y >= y0; y--) {           /* bottom-up: the rising keys read the rows above */
        spl_outro_row(y, row, srcrow);
        for (x = 0; x < 240; x++)
            cv_px[(y - y0) * 240 + x] = swap16(row[x]);
    }
    lcd_blit(0, (uint32_t)y0, 240, (uint32_t)h, cv_px);
}

/* the frame at ms since the splash began; 0 once it is over */
int ui_splash_frame(uint32_t ms)
{
    float t = (float)ms / 1000.0f;
    int32_t band, i;
    if (skin_now()) {                                  /* a pixel skin draws its own, through the UI's hand */
        if (t >= 3.0f)
            return 0;
        p_t = t;
        w_look();
        while (w_send())
            ;
        p_t = -1.0f;
        return 1;
    }
    if (t >= SPL_TEND)
        return 0;
    if (t < SPL_TOUT) {
        for (band = 0; band < 2; band++) {
            cv_begin(240, 120, C_BLACK);
            sp_px = cv_px;
            sp_y0 = band * 120;
            sp_y1 = sp_y0 + 120;
            spl_draw(t, 1);
            for (i = 0; i < 240 * 120; i++)
                cv_px[i] = swap16(cv_px[i]);
            cv_blit(0, (uint32_t)sp_y0);
        }
        return 1;
    }
    spl_k = (t - SPL_TOUT) / (SPL_TEND - SPL_TOUT);
    spl_cap = 1;
    w_reset();
    w_look();
    while (w_send())
        ;
    spl_cap = 0;
    return 1;
}

/* after the last frame: the UI sends its whole screen on its next frame */
void ui_splash_end(void)
{
    spl_cap = 0;
    lcd_sync();
    w_reset();
}
