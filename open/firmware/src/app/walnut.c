/* SPDX-License-Identifier: GPL-3.0-only */
/* WALNUT & WIRE: the camera stands close to a rack between two walnut cheeks. Front: the machines' faceplates; round
 * the back: patch cables. Designed by GLYPHWOLF (open/ui/glyphwolf: rb.js). Included by ui.c after walnut_px.c, which
 * says how a page is painted; w_page() at the end chooses the page. */

#define K_INK W565(0x121314)
#define K_WHITE 0xFFFFu
#define K_SEAM W565(0x1B2427)
#define K_HI W565(0x9AA9AC)
#define K_PALE W565(0xE9F0F0)
#define K_MAROON W565(0xA81D46)
#define K_OLIVE W565(0x6F6C22)
#define K_BLUE W565(0x2C427C)
#define K_CHAR W565(0x35373A)
#define K_CREAM W565(0xFEF7D3)
#define K_CREAMINK W565(0x35270D)
#define K_ORANGE W565(0xF07C4C)
#define K_RED W565(0xFE2A30)
#define K_REDHI W565(0xFFC4C6)
#define K_REDLO W565(0x4A1012)
#define K_GLASS W565(0x0C0D0C)
#define K_GRID W565(0x24282A)
#define K_AXIS W565(0x5A6063)
#define K_GREEN W565(0x2CC928)
#define K_GREENHI W565(0xC6FFC4)
#define K_GREENLO W565(0x123A12)
#define K_AMBER W565(0xFFC02A)
#define K_AMBERLO W565(0x3D2D0C)
#define K_PINK W565(0xFFB4B9)
#define K_RIM W565(0xFF4548)
#define K_CAP W565(0xB9BBBC)
#define K_FOCUS W565(0xFE2624)
#define K_FOCUSOFF W565(0x4F1313)
#define K_YEL W565(0xFFD21F)
#define K_CORD W565(0x3B6FE0)
#define FIELD 118                                                     /* under the header and the knobs */
#define QK_Y 194                                                      /* the four buttons over the white keys */

enum { KN_CHAR, KN_WHITE, KN_SILVER, KN_GREY, KN_RED };
typedef struct { uint8_t m, k; uint16_t ink, hi, lo; } look_t;       /* a faceplate: material, knobs, print, edges */
static const look_t LOOK[5] = {
    {M_CREAM, KN_CHAR, W565(0x1F2022), W565(0xFFFBF6), W565(0xA79F98)}, {M_OLIVE, KN_WHITE, W565(0xF3EBC8), W565(0x6C685A), W565(0x15150F)},
    {M_WHITE, KN_SILVER, K_INK, K_WHITE, W565(0x9C9FA0)}, {M_WHITE, KN_SILVER, K_INK, K_WHITE, W565(0x9C9FA0)},
    {M_SLATE, KN_GREY, K_PALE, K_HI, K_SEAM}};
#define RACK (&LOOK[4])
static const uint16_t DIGIT_C[5] = {W565(0x35E030), W565(0xFF4144), W565(0x4FA8FF), W565(0xFFB52A), W565(0xE9F0F0)};
static uint16_t dig(void) { return DIGIT_C[proj.set.palette < 5u ? proj.set.palette : 1]; }
static uint16_t dig_dim(void) { return wmix(K_GLASS, dig(), 17); }
static uint16_t dig_lo(void) { return wmix(K_GLASS, dig(), 7); }
static const char *const PART_SHORT[NPARTS] = {"909", "808", "A", "B"};

/* the master's filter for its pictures: as it plays, whoever set it (the knob, a scene, an effect) */
static int filter_drawn(void) { return engine_master_pot(MST_DJF); }
static int filter_reso_drawn(void) { return engine_master_pot(MST_RESO); }
#include "spectrum.c"

/* what moves by itself, noted once a frame: every run of a page draws the same moment */
static struct {
    uint8_t lev[NPARTS], mas[2], gr;                                  /* 0..32 */
    uint16_t cut[NBASS], top[NBASS];                                  /* the 303s' filters now and at their envelope's top, 0..1023 */
    float env[NBASS];
    uint8_t step[NTRACKS], hit[NKIT][NDRUM];                          /* hit: 0 dark, 1 lit, 2 struck */
    uint8_t dstep[NKIT], beat, blink, show, msg;
    int8_t batt;                                                      /* plat_battery() */
    int8_t note[NBASS];                                               /* the 303s: the note sounding, -1 none */
    int8_t held;                                                      /* the held step on the screen, -1 none */
    int8_t anote;                                                     /* ARP, SCALE: the arpeggio's note, -1 none; where it */
    uint8_t anow;                                                     /* is in the sixteen shown */
    uint16_t amask;                                                   /* the scale, by note names (bit 0: C) */
    uint8_t aroot;
} ws X0X_POOL;
static bpart_t w_arp X0X_POOL;                                        /* ARP: sixteen of its slots, as a 303's line */
/* what the arpeggio plays: from the first slot on, or the sixteen it is in. The notes are its own but where chance
 * chooses them: then they are an example */
static void w_arpsnap(void)
{
    const int b = bidx(), on = arp[b].n != 0;
    const uint8_t *set = arp_vals(b), root = (uint8_t)arp_get(set, A_ROOT), key = (uint8_t)(36 + root);
    const int m = scale_mask(arp_get(set, A_SCALE)), at = on && arp[b].w.slot ? (int)(arp[b].w.slot - 1u) : 0;
    uint8_t ch[ARP_NCHORD];
    arp_walk_t w = {0, (uint32_t)at & ~15u, 0x51F15EEDu, {0, 0}, 0};
    int i, n = 0, note, fl;
    ws.amask = (uint16_t)((m << root | m >> (12 - root)) & 0xFFF);
    ws.aroot = root;
    ws.anote = (int8_t)(arp[b].sounding - 1);
    ws.anow = (uint8_t)(on ? at & 15 : 255);
    if (on)
        for (; n < arp[b].n && n < ARP_NCHORD; n++)
            ch[n] = arp[b].chord[n];
    if (!n)
        n = arp_chord(set, &key, 1, ch);
    if (at > 15) {                                                    /* how many notes it had played by the first one shown */
        for (i = at & ~15; i <= at; i++)
            arp_walk(&w, set, ch, n, &note, &fl);
        w.i = arp[b].w.i - w.i;
        w.slot = (uint32_t)at & ~15u;
    }
    w_arp.len = 16;
    for (i = 0; i < 16; i++) {
        const int hit = arp_walk(&w, set, ch, n, &note, &fl);
        w_arp.step[i].note = (uint8_t)(hit ? note : i ? w_arp.step[i - 1].note : ch[0]);
        w_arp.step[i].flags = (uint8_t)(!hit ? G_REST : G_NOTE | (fl & ARP_ACC ? BS_ACCENT : 0) | (fl & ARP_SLIDE ? BS_SLIDE : 0));
    }
}
static uint8_t w_lvl(float p) { return (uint8_t)fm_clampf(32.0f + fm_log2f(p + 1e-6f) * 4.6f, 0.0f, 32.0f); }   /* -42 .. 0 dB */
static void w_snap(void)
{
    int i, v, m = 0;
    for (i = 0; i < NPARTS; i++)
        ws.lev[i] = seq_part_silent(&seq, i) ? 0 : w_lvl((float)eng_peak[i] * (1.0f / 32768.0f));
    for (i = 0; i < (int)SCOPE_N; i++) {
        v = eng_scope[i] < 0 ? -eng_scope[i] : eng_scope[i];
        m = v > m ? v : m;
    }
    v = w_lvl((float)m * (1.0f / 16384.0f));
    ws.mas[1] = (uint8_t)(v > ws.mas[0] ? v : ws.mas[0]);
    ws.mas[0] = (uint8_t)v;
    v = (int)(fm_fabsf(engine_gr_db()) * 1.6f);
    ws.gr = (uint8_t)(v > 32 ? 32 : v);
    for (i = 0; i < NTRACKS; i++)
        ws.step[i] = seq.playing ? eng_step[i] : i == ui.part && step_rec() ? (uint8_t)cursor() : 255;   /* (step recording: where) */
    for (i = 0; i < NKIT; i++) {
        ws.dstep[i] = seq.playing ? (uint8_t)engine_drum_step(i, ui.sel[i]) : ws.step[i];
        for (v = 0; v < NDRUM; v++)
            ws.hit[i][v] = (uint8_t)(track_silent(i, v) ? 0 : eng_hit[i][v] > 70 ? 2 : 1);
    }
    for (i = 0; i < NBASS; i++) {                                     /* (struck since the last picture: this one shows the top) */
        int now, top;
        float e;
        engine_303_filter(i, &e, &now, &top);
        if (e != ws.env[i] || top != ws.top[i])
            ws.cut[i] = (uint16_t)(e > ws.env[i] && now < top ? top : now);
        ws.env[i] = e;
        ws.top[i] = (uint16_t)top;
    }
    for (i = 0; i < NBASS; i++) {
        const bpart_t *bp = &pat_of(PART_303A + i)->bass[i];
        const int s = ws.step[TRK_BASS0 + i];
        ws.note[i] = (int8_t)(kbd_held_note[i] ? kbd_held_note[i] : s < NSTEPS && seq.playing && !seq_part_silent(&seq, PART_303A + i) &&
                              bstep_gate(&bp->step[s]) != G_REST ? held_note_of(bp, s) + bp->transpose - 24 : -1);
    }
    ws.beat = !seq.playing || eng_step[TRK_DRUM] % 4 < 2;
    ws.blink = seq.playing ? eng_step[TRK_DRUM] % 4 < 2 : (ui.frame & 8u) != 0;
    ws.show = showing();
    ws.batt = (int8_t)plat_battery();
    ws.msg = ui.msg_until && (int32_t)(ui.msg_until - plat_ms()) > 0;
    ws.held = (int8_t)(held_on() ? held_any_step() : -1);
    if (arp_view())
        w_arpsnap();
}

static int step_of(int col) { return ui.spage * 16 + col; }
static int steps_len(void) { return is_drum() ? drum_len(ui.part, ui.sel[ui.part]) : cur_pat()->bass[bidx()].len; }
static float pot(pref_t r)                                            /* a value's place, 0..1 */
{
    const x0x_param_t *d = pref_desc(r);
    return d && d->max ? (float)pref_shown(r) / (float)d->max : 0.0f;
}
static float epot(int t, int v, int i) { return i < 0 ? 0.0f : pot(PR(R_ENG, t, v, i)); }
static const char *drum_name(int kit, int v)
{
    static const char *const N[][2] = {{"BD", "KICK"}, {"SD", "SNARE"}, {"LT", "LOW TOM"}, {"MT", "MID TOM"}, {"HT", "HI TOM"}, {"RS", "RIM"},
                                       {"CP", "CLAP"}, {"CH", "CL HAT"}, {"OH", "OP HAT"}, {"CR", "CRASH"}, {"RD", "RIDE"}, {"CB", "COWBELL"},
                                       {"CY", "CYMBAL"}};
    const char *s = engine_voice_name(kit ? T_808 : T_909, v);
    uint32_t i;
    for (i = 0; i < sizeof N / sizeof N[0]; i++)
        if (N[i][0][0] == s[0] && N[i][0][1] == s[1])
            return N[i][1];
    return s;
}

/* ------------------------------------------------------------------ hardware */
static void g_plate(int32_t x, int32_t y, int32_t w, int32_t h, const look_t *L)
{
    g_mat(x, y, w, h, L->m);
    g_edge(x, y, w, h - 1, L->hi, L->lo);
    g_rect(x, y + h - 1, w, 1, K_INK);
}
static void g_glass(int32_t x, int32_t y, int32_t w, int32_t h)
{
    if (!w_see(x - 1, y - 1, w + 2, h + 2, 90000u))
        return;
    r_rect(x - 1, y - 1, w + 2, h + 2, K_SEAM);
    r_rect(x, y + h, w + 1, 1, K_HI);
    r_rect(x + w, y, 1, h, K_HI);
    r_rect(x, y, w, h, K_GLASS);
    r_rect(x, y, w, 2, K_INK);
}
static void g_lamp(int32_t x, int32_t y, int on)                      /* a square green lamp, 12 */
{
    if (!w_see(x - 1, y - 1, 14, 14, 91000u + (uint32_t)on))
        return;
    r_rect(x - 1, y - 1, 14, 14, K_INK);
    r_rect(x, y, 12, 12, on ? K_GREEN : K_GREENLO);
    if (on) {
        r_rect(x + 2, y + 2, 8, 8, wmix(K_GREEN, K_GREENHI, 18));
        r_rect(x + 3, y + 3, 5, 5, K_GREENHI);
    } else
        r_rect(x + 1, y + 1, 7, 1, wmix(K_GREENLO, K_WHITE, 8));
}
static void r_led(float x, float y, float r, int on, uint16_t core)
{
    if (on) {
        r_ring(x, y, r + 2.0f, r, wmix(K_RED, K_REDHI, 10), 0, 0.0f, 0.0f);
        r_disc(x, y, r, K_RED);
        r_disc(x - 0.5f, y - 0.5f, r * 0.45f, K_REDHI);
    } else {
        r_disc(x, y, r, K_INK);
        r_disc(x, y, r - 1.0f, core);
    }
}
static void g_led(int32_t x, int32_t y, int32_t r, int on, uint16_t core)
{
    if (w_see(x - r - 3, y - r - 3, 2 * r + 7, 2 * r + 7, WH3(core, on, r)))
        r_led((float)x, (float)y, (float)r, on, core);
}
/* a keycap in its black well; t: one line or two ("KEEP|A") */
enum { CAP_LIT = 1, CAP_OFF = 2 };
static void g_cap(int32_t x, int32_t y, int32_t w, int32_t h, const char *t, int s, int st)
{
    const uint16_t f = st & CAP_LIT ? K_PINK : st & CAP_OFF ? W565(0x5A5D5F) : K_CAP;
    const uint16_t ink = st & CAP_LIT ? W565(0x5A0A10) : st & CAP_OFF ? W565(0xA4A8AA) : K_INK;
    char a[2][16];
    int i, n = 1, k = 0;
    if (!w_see(x, y, w, h, WH4(st, s, t ? w_str(t) : 0, 0x52)))
        return;
    w_quiet++;
    g_rr(x, y, w, h, W565(0x17191A));
    g_rr(x + 2, y + 2, w - 4, h - 4, st & CAP_LIT ? K_RIM : wmix(f, K_INK, 13));
    g_rr(x + 2, y + 2, w - 5, h - 6, st & CAP_LIT ? W565(0xFFEDEE) : wmix(f, K_WHITE, st & CAP_OFF ? 8 : 22));
    r_vgrad(x + 4, y + 4, w - 8, h - 9, wmix(f, K_WHITE, st & CAP_OFF ? 2 : 10), f);
    if (st & CAP_LIT) {
        g_frame(x, y, w, h, K_RIM, 1);
        g_frame(x + 2, y + 2, w - 4, h - 4, wmix(K_RIM, K_PINK, 13), 1);
    }
    if (t) {
        for (; *t; t++)
            if (*t == '|') {
                a[0][k] = 0;
                n = 2;
                k = 0;
            } else if (k < 15)
                a[n - 1][k++] = *t;
        a[n - 1][k] = 0;
        for (i = 0; i < n; i++)
            g_fit(x + w / 2, y + h / 2 - (n * (s + 4) - 4) / 2 + i * (s + 4), a[i], w - (w < 34 ? 6 : 10), s, ink, AC);
    }
    w_quiet--;
}
static void g_band(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, const char *t, int on, uint16_t ink)   /* the name plate */
{
    g_rect(x, y, w, h, c);
    g_edge(x, y, w, h, wmix(c, K_WHITE, 11), wmix(c, K_INK, 18));
    g_lamp(x + 7, y + h / 2 - 6, on);
    g_fit(x + 27, y + (h - 20) / 2, t, w - 33, 20, ink, AL);
}
/* a knob d across, its pointer at q (0..1), n ticks around it like sun rays; the light comes from the top left */
static void g_knob(int32_t cx, int32_t cy, int d, float q, int kind, uint16_t ink, int n)
{
    static const uint16_t S[5][2] = {{W565(0x26282A), W565(0x7A7E80)}, {W565(0xA9A79E), K_WHITE}, {W565(0x8C9092), K_WHITE},
                                     {W565(0x3A3D3F), W565(0xA6AAAC)}, {W565(0x8E0C10), W565(0xFF5A50)}};
    const float x = (float)cx, y = (float)cy, r = (float)d * 0.5f, a = (q * 0.75f - 0.375f) * 6.28318f, sx = fm_sinf(a), sy = -fm_cosf(a);
    const int32_t o = (int32_t)r + 11;
    float ri;
    uint16_t t[9];
    int i;
    if (!w_see(cx - o, cy - o, 2 * o, 2 * o, WH4(w_flt(q), kind, ink, n << 8 | d)))
        return;
    n = n < 2 ? 2 : n > 13 ? 13 : n;
    for (i = 0; i < n; i++) {
        const float b = ((float)i / (float)(n - 1) * 0.75f - 0.375f) * 6.28318f, s = fm_sinf(b), c = -fm_cosf(b), e = r + (d > 60 ? 9.0f : 6.0f);
        r_line(x + s * (r + 2.0f), y + c * (r + 2.0f), x + s * e, y + c * e, ink, d > 60 ? 3.0f : 2.0f);
    }
    r_shades(t, S[kind][0], S[kind][1]);
    if (kind == KN_SILVER) {
        r_disc(x + 2.0f, y + 3.0f, r, W565(0xB4B7B8));
        r_disc(x, y, r, K_INK);
        r_ring(x, y, r - 1.5f, 0.0f, 0, t, 0.5f, 0.36f / r);
        ri = r * 0.74f;
        r_disc(x, y, ri + 1.0f, W565(0x6E7274));
        r_ring(x, y, ri, 0.0f, 0, t, 0.72f, 0.18f / ri);
        for (i = 0; i < 2; i++) {                                     /* the dark wedge that points */
            const float w = i ? 0.42f : 0.74f;
            const float p[5][2] = {{x, y}, {x + ri * fm_sinf(a - w), y - ri * fm_cosf(a - w)}, {x + ri * fm_sinf(a - w * 0.4f), y - ri * fm_cosf(a - w * 0.4f)},
                                   {x + ri * fm_sinf(a + w * 0.4f), y - ri * fm_cosf(a + w * 0.4f)}, {x + ri * fm_sinf(a + w), y - ri * fm_cosf(a + w)}};
            r_poly(p, 5, i ? W565(0x3A3E40) : W565(0xB4B8BA));
        }
    } else if (kind == KN_RED || kind == KN_WHITE) {
        r_disc(x + 1.0f, y + 2.0f, r, W565(0x1B1B15));
        r_disc(x, y, r, W565(0x0E0E0B));
        ri = r * 0.8f;
        r_ring(x, y, ri, 0.0f, 0, t, 0.55f, 0.28f / ri);
        r_ring(x, y, ri * 0.72f, 0.0f, 0, t, 0.62f, 0.11f / ri);
        r_line(x + sx * ri * 0.2f, y + sy * ri * 0.2f, x + sx * (ri + 1.0f), y + sy * (ri + 1.0f), W565(0x0E0E0B), fm_maxf(3.0f, (float)d * 0.13f));
    } else {
        const int ch = kind == KN_CHAR;
        r_disc(x + 2.0f, y + 3.0f, r, wmix(K_INK, ch ? W565(0xDDD6D0) : W565(0x55656B), ch ? 24 : 10));
        r_disc(x, y, r, K_INK);
        r_ring(x, y, r - 1.0f, 0.0f, 0, t, 0.27f, 0.19f / r);
        ri = r * (ch ? 0.8f : 0.72f);
        r_disc(x, y, ri + 1.0f, K_INK);
        r_ring(x, y, ri, 0.0f, 0, t, 0.57f, 0.27f / ri);
        r_line(x + sx * ri * 0.15f, y + sy * ri * 0.15f, x + sx * (r - 1.5f), y + sy * (r - 1.5f), ch ? K_ORANGE : K_WHITE,
               fm_maxf(3.0f, (float)d * 0.12f));
    }
}
static int knob_kind(pref_t r, const look_t *L)                       /* the 808's LEVEL has a red cap */
{
    return L == &LOOK[1] && r.kind == R_ENG && name_is(pref_desc(r), "Level") ? KN_RED : L->k;
}
static int ticks(pref_t r)
{
    const x0x_param_t *d = pref_desc(r);
    return d && d->max < 13 ? d->max + 1 : 11;
}
static void g_fader(int32_t x, int32_t y, int32_t h, float q, int32_t w)
{
    const int32_t Y = (int32_t)((float)y + (float)h * (1.0f - q)) - 11, X = x - w / 2;
    int i;
    for (i = 0; i <= 8; i++)
        g_rect(X + 2, y + i * h / 8, w - 4, 2, W565(0xA4AFB2));
    g_rect(x - 3, y - 6, 6, h + 12, K_INK);
    g_rect(x + 3, y - 6, 1, h + 12, K_HI);
    if (!w_see(X, Y, w + 2, 25, 93000u))
        return;
    r_rect(X + 2, Y + 3, w, 22, K_INK);
    r_vgrad(X, Y, w, 22, W565(0x6A6E70), W565(0x1A1C1D));
    r_rect(X, Y + 1, w, 1, W565(0xA9AEB0));
    r_rect(X, Y + 5, w, 1, K_INK);
    r_rect(X, Y + 9, w, 4, K_WHITE);
    r_rect(X, Y + 13, w, 1, K_INK);
    r_rect(X, Y + 17, w, 1, K_INK);
}
static uint16_t seg_col(int i, int n, int on)                         /* a meter's light i of n */
{
    return i >= n - 1 - (n > 10) ? on ? K_RED : K_REDLO : i >= n - 3 - (n > 10) ? on ? K_AMBER : K_AMBERLO : on ? K_GREEN : K_GREENLO;
}
static void g_vmeter(int32_t x, int32_t y, int32_t w, int32_t h, int v, int n)
{
    int i;
    g_rect(x - 1, y - 1, w + 2, h + 1, K_INK);
    for (i = 0; i < n; i++)
        g_rect(x, y + h - (i + 1) * h / n, w, h / n - 2, seg_col(i, n, v * n > i * 32 + 10));
}
static void g_hmeter(int32_t x, int32_t y, int32_t w, int32_t h, int v, int n)
{
    int i;
    g_rect(x - 1, y - 1, w + 1, h + 2, K_INK);
    for (i = 0; i < n; i++)
        g_rect(x + i * w / n, y, (i + 1) * w / n - i * w / n - 1, h, seg_col(i, n, v * n > i * 32 + 10));
}

/* ------------------------------------------------------------------ steps */
typedef struct { uint8_t in, on, vel, rat, cond, lock, acc, play; } wst_t;   /* a drum's step as its button shows it */
typedef struct { const uint8_t *vel, *rat, *prob, *acc; uint32_t lock[2]; } wlane_t;
static const uint8_t *lane_of(int part, int v, int t)
{
    const int k = motion_find(proj.arr.lane, seq.ppat[part], part, t, part << 4 | v, 0);
    return k < 0 ? 0 : proj.arr.lane[k].val;
}
static void lanes_of(wlane_t *w, int kit, int v)                      /* the drum's lanes in the pattern it plays */
{
    int k, s;
    w->vel = lane_of(kit, v, T_VEL);
    w->rat = lane_of(kit, v, T_RTRG);
    w->prob = lane_of(kit, v, T_PROB);
    w->acc = acc_lane(kit, v);
    w->lock[0] = w->lock[1] = 0;
    for (k = 0; k < NLANE; k++) {
        const lane_t *l = &proj.arr.lane[k];
        if (l->used && l->part == kit && l->pat == seq.ppat[kit] && l->t == (kit ? T_808 : T_909) && l->v == v)
            for (s = 0; s < NSTEPS; s++)
                if (l->val[s] != MOT_NONE)
                    w->lock[s >> 5] |= 1u << (s & 31);
    }
}
static wst_t step_at(const wlane_t *w, int kit, int v, int s, int ph)
{
    const dpart_t *d = &pat_of(kit)->drum[kit];
    wst_t e = {0};
    e.in = s < drum_len(kit, v);
    e.on = e.in && sm_get(d->hit[v], s);
    e.vel = (uint8_t)(vel_of(w->vel, s) ? vel_of(w->vel, s) : 88);
    e.rat = (uint8_t)(w->rat && w->rat[s] != MOT_NONE ? hits_of(w->rat[s]) : 0);
    e.cond = w->prob && w->prob[s] != MOT_NONE;
    e.lock = (uint8_t)(w->lock[s >> 5] >> (s & 31) & 1u);
    e.acc = sm_get(d->accent, s) || acc_of(w->acc, v, s);
    e.play = s == ph;
    return e;
}
static int rat_n(int r) { static const uint8_t N[NHITS] = {1, 2, 3, 4, 6, 8, 2, 2, 3, 4, 6, 8}; return N[r % NHITS]; }
/* the lit part of a button: as high as the step is loud, cut in as many as it hits, hollow with a condition */
static void r_ledcol(int32_t x, int32_t y, int32_t w, int32_t h, const wst_t *e)
{
    const int n = rat_n(e->rat);
    int i;
    for (i = 0; i < n; i++) {
        const int32_t Y = y + i * h / n;
        int32_t hh = y + (i + 1) * h / n - Y - (n > 1 ? 2 : 0);
        hh = hh < 1 ? 1 : hh;
        r_rect(x, Y, w, hh, K_RED);
        if (e->cond && hh > 5)
            r_rect(x + 2, Y + 2, w - 4, hh - 4, K_REDLO);
        else if (hh > 4)
            r_rect(x + 2, Y + 1, w - 5, hh - 3, e->acc ? K_WHITE : W565(0xFF7A78));
    }
}
static void g_step(int32_t x, int32_t y, int32_t w, int32_t h, int kit, int i, wst_t e)
{
    static const uint16_t ST[4][3] = {{W565(0xC22123), W565(0x911110), W565(0xE13D43)}, {W565(0xF09A2C), W565(0xC95F10), W565(0xFBB64A)},
                                      {W565(0xEFEA38), W565(0xBDB912), W565(0xFEFE67)}, {W565(0xE8E6E9), W565(0xBDBBBF), K_WHITE}};
    const int32_t X = x + 1, w2 = w - 2, Y = y + 1 + e.play, hh = h - 2 - e.play;
    if (!w_see(x, y, w, h, WH3(e.in | e.on << 1 | e.lock << 2 | e.acc << 3 | e.play << 4 | e.cond << 5 | kit << 6 | (i >> 2 & 3) << 7, e.vel, e.rat)))
        return;
    if (kit) {
        r_rect(x, y, w, h, W565(0x0D0D0A));
        if (!e.in) {
            r_rect(x + 3, y + h - 8, w - 6, 3, W565(0x2B2A22));
            return;
        }
        {
            uint16_t p[3];
            const int32_t top = hh * 2 / 5, m = hh / 5;
            int k;
            for (k = 0; k < 3; k++)
                p[k] = e.play ? wmix(ST[i >> 2 & 3][k], K_WHITE, 14) : ST[i >> 2 & 3][k];
            r_rect(X, Y, w2, top, p[0]);
            r_rect(X, Y + top, w2, hh - top, p[2]);
            r_vgrad(X, Y + top, w2, m, p[1], p[2]);
            r_rect(X, Y, w2, 1, wmix(p[0], K_WHITE, 19));
            r_rect(X, Y, 1, hh, wmix(p[2], K_WHITE, 14));
            r_rect(X + w2 - 1, Y, 1, hh, wmix(p[1], K_INK, 8));
            r_rect(X, Y + hh - 2, w2, 2, p[1]);
            if (e.on) {
                const int32_t v = (top + m) * (58 + 70 * e.vel / 127) / 128;
                r_rect(X, Y, w2, v + 1, K_INK);
                r_ledcol(X + 1, Y + 1, w2 - 2, v - 1, &e);
            } else
                r_rect(X + w2 / 2 - 2, Y + 3, 4, 4, K_INK);
            if (e.lock)
                r_rect(X + 2, Y + hh - 7, w2 - 4, 3, K_INK);
        }
        return;
    }
    r_rect(x, y, w, h, W565(0x4B4846));
    if (!e.in) {
        r_rect(x + 1, y + 1, w - 2, h - 2, W565(0x6E6966));
        return;
    }
    {
        const uint16_t f = e.play ? W565(0xFFE3DD) : W565(0xC4C3C1);
        const int32_t v = hh * 79 / 128 * (e.on ? 51 + 77 * e.vel / 127 : 26) / 128;
        r_vgrad(X, Y, w2, hh, wmix(f, K_INK, 3), f);
        r_rect(X, Y, w2, 1, K_WHITE);
        r_rect(X, Y, 1, hh, K_WHITE);
        r_rect(X + w2 - 1, Y, 1, hh, W565(0x807C79));
        r_rect(X, Y + hh - 5, w2, 4, W565(0xF6F3F0));
        r_rect(X, Y + hh - 1, w2, 1, W565(0x807C79));
        r_rect(X + 1, Y + 3, w2 - 2, v + 2, K_INK);
        if (e.on)
            r_ledcol(X + 2, Y + 4, w2 - 4, v, &e);
        else
            r_rect(X + 2, Y + 4, w2 - 4, v, K_REDLO);
        if (e.lock)
            r_rect(X + 3, Y + hh - 11, w2 - 6, 3, K_INK);
    }
}

/* ------------------------------------------------------------------ a piano: n white keys from note base; hit is lit */
static void r_insert(int32_t x, int32_t y, int32_t w, int32_t h)
{
    r_rect(x - 1, y - 1, w + 2, h + 2, W565(0x121413));
    r_rect(x, y, w, h, W565(0xADAEAF));
    r_rect(x, y, w, 1, K_WHITE);
    r_rect(x, y, 1, h, K_WHITE);
    r_rect(x + w - 1, y + 1, 1, h - 1, W565(0x77797A));
    r_rect(x, y + h - 1, w, 1, W565(0x77797A));
}
static uint32_t pn_mask;                                              /* its notes with a red dot, by name (bit 0: C); bit 16 and up: the root */
static void pn_dot(float x, float y, int nt)
{
    if (pn_mask >> nt % 12 & 1u)
        r_led(x, y, (int)(pn_mask >> 16) == nt % 12 ? 4.2f : 2.6f, 1, 0);
}
static void g_piano(int32_t x, int32_t y, int32_t w, int32_t h, int n, int base, int hit, int ins)
{
    static const uint8_t WK[7] = {0, 2, 4, 5, 7, 9, 11};
    const int32_t bw = w * 20 / (n * 32), bh = h * 3 / 5, p = w / n;
    int i0 = 0, i, nt, top;
    while (i0 < 6 && WK[i0] < base % 12)
        i0++;
    top = base - base % 12 + 12 * ((i0 + n - 1) / 7) + WK[(i0 + n - 1) % 7];
    if (hit >= 0) {
        while (hit < base)
            hit += 12;
        while (hit > top)
            hit -= 12;
    }
    if (!w_see(x, y - 1, w, h + 1, WH4(n, base, hit, wh(pn_mask, (uint32_t)ins))))
        return;
    w_quiet++;
    r_rect(x, y, w, h, K_INK);
    for (i = 0; i < n; i++) {
        const int32_t X = x + i * w / n, wd = x + (i + 1) * w / n - 1 - X;
        int dn;
        nt = base - base % 12 + 12 * ((i0 + i) / 7) + WK[(i0 + i) % 7];
        dn = nt == hit;
        g_rr(X, y, wd, h - (dn ? 1 : 3), dn ? W565(0xFFD6D4) : K_WHITE);
        r_rect(X, y, wd, 3, dn ? K_PINK : W565(0xD2D5D6));
        r_rect(X + wd - 1, y + 2, 1, h - 6, W565(0xB3B6B8));
        if (!dn)
            r_rect(X + 1, y + h - 5, wd - 2, 2, W565(0xC2C5C7));
        if (ins) {
            const int32_t iw = p * 15 / 32, ih = h / 4, iy = y + h - ih - 6;
            r_insert(X + (wd - iw) / 2, iy, iw, ih);
            r_led((float)X + (float)wd * 0.5f, (float)iy - (float)p * 0.2f - 1.0f, fm_maxf(2.0f, (float)p * 0.13f), dn, K_REDLO);
        } else if (dn)
            r_led((float)X + (float)wd * 0.5f, (float)(y + h - 9), 3.4f, 1, 0);
        else
            pn_dot((float)X + (float)wd * 0.5f, (float)(y + h - 11), nt);
    }
    for (i = 0; i < n - 1; i++) {
        const int32_t X = x + (i + 1) * w / n - bw / 2 - 1;
        int dn;
        nt = base - base % 12 + 12 * ((i0 + i) / 7) + WK[(i0 + i) % 7];
        if (nt % 12 == 4 || nt % 12 == 11)
            continue;
        dn = nt + 1 == hit;
        g_rr(X, y - 1, bw + 1, bh + 1, K_INK);
        r_rect(X + 1, y, 1, bh - 3, W565(0x54585A));
        r_rect(X + 2, y + bh - 4, bw - 3, 2, W565(0x45494B));
        if (dn)
            g_rr(X + 1, y, bw - 1, bh - 2, W565(0x8E1B1E));
        if (ins) {
            const int32_t iw = bw / 2 < 4 ? 4 : bw / 2, ih = bh * 11 / 32;
            r_insert(X + (bw - iw) / 2, y + bh - ih - 5, iw, ih);
            r_led((float)X + (float)bw * 0.5f, (float)(y + bh - ih - 6) - (float)p * 0.18f, fm_maxf(2.0f, (float)p * 0.12f), dn, K_REDLO);
        } else if (dn)
            r_led((float)X + (float)bw * 0.5f, (float)(y + bh - 8), 3.0f, 1, 0);
        else
            pn_dot((float)X + (float)bw * 0.5f, (float)(y + bh - 9), nt + 1);
    }
    w_quiet--;
}

/* ------------------------------------------------------------------ the top of a page */
static void g_top(void)
{
    g_mat(8, 0, 224, 40, M_SLATE);
    g_edge(8, 0, 224, 39, K_HI, K_SEAM);
    g_rect(8, 39, 224, 1, K_INK);
}
static void pat_cap(void)                                             /* the pattern the part plays; the next one blinks */
{
    const int nx = seq_cue_of(&seq, ui.part);
    char t[8];
    put_i(t, (nx >= 0 ? nx : seq.ppat[ui.part]) + 1);
    g_cap(194, 4, 36, 32, t, 20, nx < 0 || ws.blink ? CAP_LIT : 0);
    if (ui.dirty)                                                     /* not saved yet */
        g_led(224, 10, 2, 1, 0);
}
/* the name of the page or the drum, its banks (or a drum's four bars) as lights: n, the one on, the one playing */
static void header(uint16_t c, const char *t, uint16_t ink, int n, int on, int live)
{
    int i;
    char b[12];
    g_top();
    g_band(12, 5, 142, 30, c, t, ws.beat, ink);
    pat_cap();
    if (n > 8) {
        put_i(put_s(put_i(b, on + 1), "/"), n);
        g_text(174, 14, b, 12, K_PALE, AC);
    } else if (n > 1)
        for (i = 0; i < n; i++) {
            const int two = n > 4, k = two ? (n + 1) / 2 : n;
            g_led(162 + i % k * 9, two ? 14 + i / k * 12 : 20, 3, i == on, i == live ? W565(0x8E1B1E) : K_REDLO);
        }
}
static void bank_header(uint16_t c, const char *t, uint16_t ink)
{
    const char *q = pg.title[cur_page()];
    header(c, q[0] ? q : t, ink, pg.n, cur_page(), -1);
}
static uint16_t part_band(int p) { return p == PART_808 ? K_CREAM : p == PART_909 ? K_CHAR : K_INK; }
static uint16_t part_ink(int p) { return p == PART_808 ? K_CREAMINK : p == PART_909 ? K_ORANGE : K_WHITE; }
static const char *part_title(int p) { return p < NKIT ? drum_name(p, ui.sel[p]) : PART_T[p]; }

static int name_is_s(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}
static const char *shortname(const char *n, int px)                  /* under a knob; px: in the pixel skins, narrower */
{
    static const char *const S[][3] = {{"LOW ATTEN", "LO ATTEN", "LO ATT"}, {"CHARACTER", "CHARACT", "CHARAC"},
        {"LOW BOOST", "LO BOOST", "LO BST"}, {"DOWNWARD", "DOWN", "DOWN"},   /* (these four everywhere) */
        {"LOW CUT", 0, "LO CUT"}, {"TO BUS B", 0, "BUS B"}, {"FEEDBACK", 0, "FEEDBK"}, {"VELOCITY", 0, "VELO"}, {"RAT PITCH", 0, "PITCH"},
        {"PUMP BY", 0, "BY"}, {"DRUM LEN", 0, "DR LEN"}, {"FREE PLAY", 0, "FREE"}, {"PRE DELAY", 0, "PREDLY"}, {"HI ATTEN", 0, "HI ATT"},
        {"HI BOOST", 0, "HI BST"}, {"COMPRESS", 0, "COMP"}, {"PEAK RED", 0, "PEAK"}, {"DARKNESS", 0, "DARK"}, {"QUANTIZE", 0, "QUANT"}, {"COUNT IN", 0, "COUNT"}, {"EMPHASIS", 0, "EMPH"},
        {"LOW/HIGH", 0, "LO/HI"}, {"MF FREQ", 0, "MF FRQ"}, {"OVEREASY", 0, "EASY"}};
    uint32_t i;
    for (i = 0; i < (px ? sizeof S / sizeof S[0] : 4u); i++)
        if (name_is_s(S[i][0], n))
            return S[i][1 + px];
    return n;
}
static void knob_row(const look_t *L)
{
    int i;
    g_plate(8, 40, 224, 78, L);
    for (i = 0; i < 4; i++) {
        const pref_t r = pg.r[cur_page()][i];
        const int32_t x = 36 + i * 56;
        const int m = r.kind == R_NONE ? -1 : motion_now(r);
        if (r.kind == R_NONE)
            continue;
        if (i) {
            g_rect(x - 28, 46, 1, 66, L->lo);
            g_rect(x - 27, 46, 1, 66, L->hi);
        }
        g_fit(x, 46, shortname(pref_name(r), 0), 49, 14, L->ink, AC);
        g_knob(x, 88, 40, m >= 0 && ws.held < 0 ? (float)m / (float)pref_desc(r)->max : pot(r), knob_kind(r, L),
               wmix(L->ink, MAT_C[L->m][0], 11), ticks(r));
        if (lock_of(r, lock_step()) >= 0 || m >= 0)                   /* its own value on this step; or moving by itself */
            g_led(x + 23, 68, 4, 1, 0);
    }
}
static void spec_bars(int32_t x, int32_t y, int32_t w, int32_t h, int n)
{
    const int m = h / 4;
    int i, j;
    for (i = 0; i < n; i++) {
        const int a = i * NBANDS / n, b = (i + 1) * NBANDS / n;
        int v = 0, k;
        for (k = a; k < b; k++)
            v = band_v[k] > v ? band_v[k] : v;
        v = (v * m + 128) >> 8;
        for (j = 0; j < m; j++)
            g_rect(x + i * w / n, y + h - 4 * (j + 1) + 1, (i + 1) * w / n - i * w / n - 1, 3,
                   j >= v ? W565(0x26090A) : j * 4 > m * 3 ? K_AMBER : dig());
    }
}
static int small_readout(void)                                        /* a page that is played: only its name and value */
{
    return ws.held < 0 && !steps_view() && (ui.over || ui.view <= V_SPEC || (ui.view >= V_PUNCH && ui.view <= V_WIRES) ||
                                            ui.view == V_MUTES || ui.view == V_SCENES || ui.view == V_MIX);
}
/* the knob just turned comes to the camera; on the pages that are played, only its name and value */
static void readout(void)
{
    const pref_t r = ui.show;
    const int small = small_readout();
    const look_t *L = part_view() ? &LOOK[ui.view >= V_ARP && ui.view <= V_LINE ? PART_303A : ui.part] : RACK;
    const int f = r.kind == R_ENG && r.a == T_MST && r.b == 0 && r.c == MST_DJF;
    char v[40], u[10], *q;
    pref_value(r, v, u);
    if (small) {
        const int32_t x = f ? 144 : 116;
        g_plate(8, 0, 224, 40, L);
        g_fit(14, 10, pref_name(r), f ? 72 : 96, 20, L->ink, AL);
        if (f) {
            g_glass(89, 4, 48, 31);
            spec_bars(91, 6, 45, 27, 8);
        }
        g_glass(x, 4, 228 - x, 31);
        if (w_isnum(v))
            g_digits(222, 7, 25, v, dig(), AR, 0);
        else
            g_fit(224, 8, v, 220 - x, 24, dig(), AR);
        return;
    }
    g_plate(8, 0, 224, 118, L);
    g_knob(60, 61, 80, pot(r), knob_kind(r, L), L->ink, ticks(r));
    g_fit(114, 12, pref_name(r), 112, 20, L->ink, AL);
    g_glass(114, 42, 112, 68);
    if (w_isnum(v)) {
        int n = 0, h;
        for (q = v; *q; q++)
            n += *q == '.' ? 20 : 70;
        h = 10000 / (n ? n : 1);
        h = h > 46 ? 46 : h;
        g_digits(219, 42 + (68 - h) / 2, h, v, dig(), AR, 0);
        if (u[0] && u[0] != '%')
            g_text(119, 95, u, 12, wmix(K_GLASS, dig(), 22), AL);
    } else {
        char *s = 0;
        int n = 0;
        for (q = v; *q; q++, n++)
            if (*q == ' ')
                s = q;
        if (n > 7 && s) {
            *s++ = 0;
            g_fit(170, 54, v, 104, 20, dig(), AC);
            g_fit(170, 80, s, 104, 20, dig(), AC);
        } else
            g_fit(170, 62, v, 104, 28, dig(), AC);
    }
}
static int msg_cut(const char *p)                                     /* two lines, cut nearest the middle */
{
    int n = 0, cut = 0, i;
    for (; p[n]; n++)
        ;
    for (i = 1; i < n; i++)
        if (p[i] == ' ' && (i > n / 2 ? i - n / 2 : n / 2 - i) < (cut > n / 2 ? cut - n / 2 : n / 2 - cut))
            cut = i;
    return cut;
}
static void message(void)                                             /* what something just did, over the header */
{
    const char *p = ui.msg;
    char a[34];
    int cut;
    g_top();
    g_glass(13, 5, 214, 29);
    if (w_tw(p, 14, 26) <= 206) {
        g_fit(120, 10, p, 206, 20, dig(), AC);
        return;
    }
    cut = msg_cut(p);
    put_s(a, p);
    a[cut] = 0;
    g_fit(120, 7, a, 206, 12, dig(), AC);
    g_fit(120, 21, a + cut + (cut ? 1 : 0), 206, 12, dig(), AC);
}

/* ------------------------------------------------------------------ pieces of the pages */
static const uint8_t BLACK_X[11] = {1, 2, 3, 5, 6, 8, 9, 10, 12, 13, 15};   /* a black key lies over this edge of the 16 white ones */
static void pads(int32_t y, int32_t h)                                /* the black keys: the drums */
{
    const int m = ui.part;
    int d;
    for (d = 0; d < 11 && d < NDRUM; d++) {
        const int32_t x = 2 + BLACK_X[d] * 14;
        const int sel = d == ui.sel[m], st = ws.hit[m][d];
        const uint16_t f = m ? K_CREAM : K_ORANGE, c = st == 2 ? K_RED : !st ? W565(0x2A2A28) : sel ? f : m ? W565(0x77725E) : W565(0x6B6E70);
        g_rr(x - 1, y, 14, h, K_INK);
        g_rect(x + 1, y + 2, 10, h - 4, c);
        if (sel)
            g_frame(x - 1, y, 14, h, f, 2);
        else
            g_rect(x + 2, y + 2, 8, 1, wmix(c, K_WHITE, 13));
    }
}
static void steps_row(int32_t y, int32_t h)
{
    wlane_t w;
    int i;
    lanes_of(&w, ui.part, ui.sel[ui.part]);
    for (i = 0; i < 16; i++)
        g_step(8 + i * 14, y, 14, h, ui.part, i, step_at(&w, ui.part, ui.sel[ui.part], step_of(i), ws.dstep[ui.part]));
}
/* a 303's line as a bank of sliders: how high = the pitch, red cap = accent, red rail = slide */
static void slots(const bpart_t *bp, int now, int32_t y, int32_t h, int page)
{
    const int len = bp->len;
    int lo = 48, hi = 12, i, n, g[16], nt[16], ln[16];
    int32_t Y[16], r;
#define SLOT_Y(n) (y + 9 + (h - 18) * (hi - (n)) / (hi - lo))
    for (i = 0; i < len; i++)
        if (bstep_gate(&bp->step[i]) == G_NOTE) {
            n = bp->step[i].note;
            lo = n < lo ? n : lo;
            hi = n > hi ? n : hi;
        }
    lo--;
    hi = hi + 1 > lo + 13 ? hi + 1 : lo + 13;
    r = (h - 18) / (hi - lo);
    g_rect(8, y, 224, h, W565(0xF6F7F7));
    for (n = lo; n <= hi; n++)
        if (0x54A >> (n + 12) % 12 & 1)
            g_rect(8, SLOT_Y(n) - r / 2, 224, r > 0 ? r : 1, W565(0xD9DCDE));
    for (i = 0; i < 16; i++) {
        const int s = page * 16 + i;
        const int32_t x = 8 + i * 14;
        g[i] = s < len ? bstep_gate(&bp->step[s]) : G_REST;
        nt[i] = s < len ? held_note_of(bp, s) : 0;
        ln[i] = g[i] == G_NOTE ? bass_note_len(bp, s) : 1;
        Y[i] = SLOT_Y(nt[i]);
        if (s >= len) {
            g_rect(x, y, 14, h, W565(0x8D9193));
            continue;
        }
        if (s == now)
            g_rect(x, y, 14, h, W565(0xFFC9C6));
        g_rect(x + 6, y + 4, 2, h - 8, i & 3 ? W565(0x9DA1A3) : K_INK);
    }
    for (i = 0; i < 15; i++)
        if (g[i] != G_REST && g[i + 1] == G_NOTE && (bp->step[page * 16 + i].flags & BS_SLIDE)) {
            const float x = (float)(15 + i * 14);
            g_line(x, (float)Y[i], x + 14.0f, (float)Y[i + 1], K_INK, 7.0f);
            g_line(x, (float)Y[i], x + 14.0f, (float)Y[i + 1], K_RED, 4.0f);
        }
    for (i = 0; i < 16; i++) {
        const int s = page * 16 + i;
        const int32_t x = 8 + i * 14;
        int32_t w;
        uint16_t c;
        if (g[i] != G_NOTE && !(g[i] == G_TIE && !i))                 /* (a tie from the bar before starts here) */
            continue;
        w = (ln[i] < 16 - i ? ln[i] : 16 - i) * 14 - 2;
        c = (bp->step[s].flags & BS_ACCENT) ? K_RED : now >= s && now < s + ln[i] ? K_PINK : W565(0x4A4E50);
        g_rr(x + 1, Y[i] - 6, w, 12, K_INK);
        g_rect(x + 2, Y[i] - 5, w - 2, 10, c);
        g_rect(x + 2, Y[i] - 5, w - 2, 1, wmix(c, K_WHITE, 19));
        g_rect(x + 3, Y[i] - 1, w - 4, 2, K_WHITE);
    }
    g_frame(8, y, 224, h, K_INK, 1);
#undef SLOT_Y
}
static void quads(const char *a, const char *b, const char *c, const char *d, int lit)   /* the buttons over the white keys */
{
    g_rect(8, QK_Y - 2, 224, 242 - QK_Y, K_INK);
    g_cap(8, QK_Y, 56, 45, a, 14, lit & 1);
    g_cap(64, QK_Y, 56, 45, b, 14, lit >> 1 & 1);
    g_cap(120, QK_Y, 56, 45, c, 14, lit >> 2 & 1);
    g_cap(176, QK_Y, 56, 45, d, 14, lit >> 3 & 1);
}
static void minis(void)                                               /* the four machines, small */
{
    int i;
    for (i = 0; i < NPARTS; i++) {
        const int p = ORDER[i], on = !seq_part_silent(&seq, p);
        const int32_t x = 8 + i * 56;
        g_plate(x, 198, 56, 42, &LOOK[p]);
        g_text(x + 36, 211, PART_T[p] + (p > 1 ? 4 : 0), p > 1 ? 16 : 14, LOOK[p].ink, AC);
        if (!on)
            g_dim(x, 198, 56, 42);
        g_lamp(x + 5, 213, on);
    }
}
/* a curve f(0..1) 0..1 high in a glass; fill 0: only the line. key: what it depends on */
typedef float (*curve_t)(float q);
static void g_curve(int32_t x, int32_t y, int32_t w, int32_t h, curve_t f, uint32_t key, uint16_t c, uint16_t fill)
{
    float p = 0.0f;
    int32_t i;
    if (!w_see(x - 3, y - 2, w + 6, h + 4, WH3(key, c, fill)))
        return;
    for (i = 0; i <= w; i += 2) {
        const float v = (float)(y + h) - fm_clampf(f((float)i / (float)w), 0.0f, 1.0f) * (float)h;
        if (fill)
            r_rect(x + i, (int32_t)v, 2, y + h - (int32_t)v, fill);
        if (i)
            r_line((float)(x + i - 2), p, (float)(x + i), v, c, 3.0f);
        p = v;
    }
}
static float sg(float x) { return x > 20.0f ? 0.0f : x < -20.0f ? 1.0f : 1.0f / (1.0f + fm_expf(x)); }   /* 1 / (1 + e^x) */
static float bell(float x) { return x > 5.0f || x < -5.0f ? 0.0f : fm_expf(-x * x); }
static float filt(float q)                                            /* the master's filter */
{
    const int f = filter_drawn();
    const float r = (float)filter_reso_drawn() * (1.0f / 400.0f), c = f < 62 ? 0.15f + 0.85f * (float)f / 62.0f : 9.0f,
                l = f > 66 ? (float)(f - 66) / 61.0f * 0.8f : -9.0f;
    return 0.75f * fm_minf(1.0f, sg((q - c) * 24.0f) + r * bell((q - c) * 14.0f)) * (sg((l - q) * 24.0f) + r * bell((q - l) * 14.0f));
}

/* ------------------------------------------------------------------ LIVE, SPECTRUM */
static void live_head(int spec)
{
    char b[8], *q = b;
    int i;
    const int bpm = (int)(seq.bpm + 0.5f);
    g_top();
    g_glass(13, 5, 56, 29);
    if (bpm < 100)
        *q++ = ' ';
    put_i(q, bpm);
    g_digits(66, 8, 23, b, seq.playing ? dig() : wmix(dig(), K_GLASS, 11), AR, 13);
    g_rect(73, 4, 54, 32, K_INK);
    for (i = 0; i < 2; i++) {                                         /* PLAY, REC */
        const int32_t x = 74 + i * 26;
        g_vgrad(x, 5, 26, 30, W565(0xA9B3B3), W565(0x6C7675));
        g_edge(x, 5, 25, 30, W565(0xF0F8F8), W565(0x3A3C3B));
    }
    if (w_see(74, 5, 52, 30, 94000u + (uint32_t)(seq.playing != 0) + 2u * ui.rec)) {
        const float p[3][2] = {{81.0f, 12.0f}, {94.0f, 20.0f}, {81.0f, 28.0f}};
        r_poly(p, 3, seq.playing ? W565(0x18E018) : W565(0x1D5B1D));
        r_disc(112.5f, 20.0f, 7.0f, ui.rec ? K_RED : W565(0x7E1F22));
        if (ui.rec)
            r_disc(111.0f, 18.0f, 2.5f, K_REDHI);
    }
    g_glass(131, 5, 59, 29);
    if (eng_fill)
        g_text(160, 12, "FILL", 16, K_AMBER, AC);
    else if (spec)
        spec_bars(133, 7, 56, 25, 12);
    else
        g_curve(133, 9, 54, 24, filt, WH2(filter_drawn(), filter_reso_drawn()), dig(), dig_lo());
    pat_cap();
}
static void slab(int p, int32_t y)                                    /* a machine of the rack */
{
    const look_t *L = &LOOK[p];
    const int pend = live.mute_pending && ((live.mute_pend ^ seq.mute) & MUTE_MASK[p]), on = !seq_part_silent(&seq, p);
    const int nx = seq_cue_of(&seq, p);
    char t[8];
    int i;
    g_plate(8, y, 224, 50, L);
    g_rect(8, y, 5, 49, p == ui.part ? K_FOCUS : K_FOCUSOFF);
    g_rect(13, y, 1, 49, K_INK);
    if (p == PART_808) {
        g_rr(17, y + 5, 52, 24, W565(0x15150F));
        g_rr(16, y + 4, 52, 24, K_CREAM);
        g_text(42, y + 6, "808", 20, K_CREAMINK, AC);
    } else if (p == PART_909) {
        g_rect(16, y + 4, 53, 24, K_CHAR);
        g_edge(16, y + 4, 53, 24, W565(0x6A6D70), K_INK);
        g_text(42, y + 6, "909", 20, K_ORANGE, AC);
    } else
        g_fit(17, y + 7, PART_T[p], 54, 16, K_INK, AL);
    if (seq.ppat[p] != seq.ppat[ui.part] || (nx >= 0 && nx != seq_cue_of(&seq, ui.part))) {   /* it plays another pattern */
        put_i(t, (nx >= 0 ? nx : seq.ppat[p]) + 1);
        g_cap(38, y + 28, 30, 20, t, 12, nx < 0 || ws.blink ? CAP_LIT : 0);
    } else
        for (i = 0; i < 5; i++) {
            g_rect(35 + i * 7, y + 33, 6, 11, K_INK);
            g_rect(36 + i * 7, y + 34, 5, 9, seg_col(i, 5, ws.lev[p] * 5 > i * 32 + 12));
        }
    if (p >= NKIT)
        g_piano(76, y + 1, 155, 48, 10, p == PART_303A ? 36 : 48, ws.note[p - NKIT], 1);
    else {
        const int now = ws.dstep[p], n = now < NSTEPS ? now & ~15 : 0;
        wlane_t w;
        lanes_of(&w, p, ui.sel[p]);
        g_rect(76, y + 3, 156, 43, K_INK);
        for (i = 0; i < 16; i++)
            g_step(76 + i * 39 / 4, y + 3, (i + 1) * 39 / 4 - i * 39 / 4, 43, p, i, step_at(&w, p, ui.sel[p], n + i, now));
    }
    if (!on)
        g_dim(14, y + 1, 217, 48);
    g_lamp(18, y + 33, pend ? ws.blink : on);
}
static void pg_live(void)
{
    int i;
    live_head(1);
    for (i = 0; i < NPARTS; i++)
        slab(ORDER[i], 40 + i * 50);
}
static void pg_spec(void)
{
    live_head(0);
    if (w_see(8, 40, 224, 158, 920000u + (uint32_t)RACK->m)) {        /* the plate, but not what the glass covers */
        r_mat(8, 40, 224, 5, RACK->m);
        r_mat(8, 45, SPG_X - 8, 147, RACK->m);
        r_mat(SPG_X + SPG_W, 45, 232 - SPG_X - SPG_W, 147, RACK->m);
        r_mat(8, 192, 224, 6, RACK->m);
    }
    g_edge(8, 40, 224, 157, RACK->hi, RACK->lo);
    g_rect(8, 197, 224, 1, K_INK);
    g_glass(SPG_X, 45, SPG_W, 147);
    w_layer = (uint8_t)w_inner(0);
    spx_glass();
    w_layer = 0;
    spx_marks();
    minis();
}

/* ------------------------------------------------------------------ STEPS, the held step, SOUND */
static void pg_steps(void)
{
    const int p = ui.part;
    char t[8];
    if (is_drum()) {
        header(part_band(p), part_title(p), part_ink(p), NSTEPS / 16, ui.spage, ws.dstep[p] >> 4);
        knob_row(&LOOK[p]);
        g_plate(8, FIELD, 224, 122, &LOOK[p]);
        pads(FIELD + 5, 26);
        steps_row(FIELD + 36, 84);
        return;
    }
    {
        const int b = bidx(), nt = ws.note[b];
        const int base = 41 + 12 * ui.oct;                            /* the FM-1's keys start on an F */
        int i;
        header(K_INK, part_title(p), K_WHITE, 0, 0, 0);
        g_glass(159, 5, 32, 29);
        if (steps_len() > 16 || ui.spage) {                           /* the bars: the one on the keys, the one playing */
            for (i = 0; i < NSTEPS / 16; i++)
                g_led(164 + i % 2 * 11 + 5, 13 + i / 2 * 13, 3, i == ui.spage, i == ws.step[TRK_BASS0 + b] >> 4 ? W565(0x8E1B1E) : K_REDLO);
        } else if (nt >= 0) {
            put_note(t, nt);
            g_fit(175, 12, t, 29, 16, dig(), AC);
        }
        knob_row(&LOOK[p]);
        slots(&cur_pat()->bass[b], ws.step[TRK_BASS0 + b], FIELD, 80, ui.spage);
        g_rect(8, 198, 224, 42, K_INK);
        g_piano(8, 200, 224, 40, 16, base < 12 ? 17 : base, nt, 0);
        if (kbd_on())
            g_led(20, 212, 4, 1, 0);
    }
}
static void pg_held(void)                                             /* a step held: big, with its own knobs */
{
    const int p = ui.part, s = ws.held;
    const look_t *L = &LOOK[p];
    char t[32];
    int i;
    put_i(put_s(t, "STEP "), s + 1);
    header(K_MAROON, t, K_WHITE, pg.n, cur_page(), -1);
    knob_row(L);
    g_plate(8, FIELD, 224, 122, L);
    if (!is_drum() && cur_page() != 1) {
        const bpart_t *bp = &cur_pat()->bass[bidx()];
        const int n = held_note_of(bp, s) + bp->transpose - 24, on = bstep_gate(&bp->step[s]) != G_REST;
        g_piano(12, FIELD + 5, 170, 112, 8, n - n % 12, on ? n : -1, 1);
        g_glass(188, FIELD + 6, 38, 36);
        put_note(t, n);
        g_fit(207, FIELD + 14, t, 34, 20, on ? dig() : dig_dim(), AC);
        for (i = 0; i < 2; i++) {
            g_led(207, FIELD + 57 + i * 34, 5, step_get(i ? ST_ACC : ST_SLIDE), K_REDLO);
            g_fit(207, FIELD + 65 + i * 34, i ? "ACC" : "SLIDE", 38, 12, L->ink, AC);
        }
        return;
    }
    {                                                                 /* the hit: time across, force up */
        const int hr = step_get(ST_HITS), k = rat_n(hr), ramp = step_get(ST_RAMP), vel = step_get(ST_VEL), mic = step_get(ST_MICRO) - 24;
        const int32_t st = 112, cx = 92, y1 = FIELD + 76;
        const float span = hr > RT_FLAM ? 118.0f : hr == RT_FLAM ? 26.0f : (float)st, bw = fm_clampf(span / (float)k * 0.55f, 7.0f, 20.0f);
        const int c = cond_nth(step_get(ST_COND)), ct = cond_type(c);
        int a = 0, b = 0;
        g_glass(13, FIELD + 5, 214, 74);
        for (i = -1; i < 2; i++)
            g_rect(cx + i * st / 2, FIELD + 6, i ? 1 : 2, 72, i ? K_GRID : K_AXIS);
        for (i = 0; i < k; i++) {
            const float q = k > 1 ? (float)i / (float)(k - 1) - 0.5f : 0.0f;
            const float f = fm_clampf((float)vel / 127.0f * (1.0f + (ramp == 1 ? q : ramp == 2 ? -q : 0.0f)), 0.06f, 1.0f);
            const float X = (float)cx + (float)(mic * st) / 48.0f + (float)i * span / (float)k, y = (float)y1 - f * 64.0f;
            const float P[4][2] = {{X, y}, {X + bw * 0.35f, y}, {X + bw, (float)y1}, {X, (float)y1}};
            if (X < 14.0f || X + bw > 226.0f || !w_see((int32_t)X - 1, (int32_t)y - 1, (int32_t)bw + 3, 68, WH3(w_f(X), w_f(y), w_f(bw))))
                continue;
            r_poly(P, 4, dig());
            r_rect((int32_t)X, (int32_t)y, 3, y1 - (int32_t)y, wmix(dig(), K_WHITE, 22));
        }
        if (ct == CT_AB || ct == CT_NAB || ct <= CT_PCT) {            /* a cycle: its passes; a chance: how many in ten */
            int n = 10;
            if (ct > CT_PCT) {
                prob_cond(c - (ct == CT_AB ? PROB_COND : COND_NOT_AB), &a, &b);
                n = b;
            }
            for (i = 0; i < n; i++) {
                const int on = ct > CT_PCT ? (i == a - 1) != (ct == CT_NAB) : i * 10 < c;
                const int32_t x = 13 + i * 214 / n, w = (i + 1) * 214 / n - i * 214 / n - 3;
                g_rect(x, FIELD + 86, w, 28, K_INK);
                g_rect(x + 1, FIELD + 87, w - 2, 26, on ? K_GREEN : K_GREENLO);
                if (on)
                    g_rect(x + 3, FIELD + 89, w - 6, 8, K_GREENHI);
            }
        } else {
            g_glass(13, FIELD + 85, 214, 31);
            cond_text(t, c);
            g_fit(120, FIELD + 91, t, 206, 20, K_GREEN, AC);
        }
    }
}
/* a drum's own waveform, as its knobs shape it; struck, it lights */
static float drum_hit(float att, float q)                            /* ATTACK on a drum's picture: how loud at q, over the plain hit */
{
    const float x = 1.0f - 2.0f * att;                               /* 1 at once and hard, 0 as recorded, -1 the slowest swell */
    return 1.0f + (x > 0.0f ? 1.4f * x * fm_expf(-q * 40.0f) : x * fm_expf(q * (14.0f * -x - 30.0f)));
}
static void drum_wave(int32_t y, int32_t h)
{
    const int k = ui.part, v = ui.sel[k], t = k ? T_808 : T_909;
    const char *nm = engine_voice_name(t, v);
    const int bd = nm[0] == 'B', sd = nm[0] == 'S', noise = !bd && nm[1] != 'T' && nm[0] != 'R' && nm[1] != 'B';
    const float dec = epot(t, v, find_i(t, v, "Decay")), tune = epot(t, v, find_i(t, v, "Tune")), lev = epot(t, v, find_i(t, v, "Level"));
    const float drv = epot(t, v, find_i(t, v, "Drive")), att = find_i(t, v, "Attack") < 0 ? 0.5f : epot(t, v, find_i(t, v, "Attack")), sn = epot(t, v, find_i(t, v, "Snappy"));
    const float dep = epot(t, v, find_i(t, v, "P.Dpth"));
    const float nz = sd ? 0.3f + 0.5f * sn : noise ? 0.85f : 0.0f, f = (bd ? 8.0f : 16.0f) * (0.5f + tune), dv = 1.0f + drv * 6.0f;
    const float d = 1.0f / (0.04f + dec * dec * 0.55f), lv = 0.35f + 0.65f * lev, A = (float)h * 0.5f - 6.0f, my = (float)y + (float)h * 0.5f;
    const uint16_t c = ws.hit[k][v] == 2 ? wmix(dig(), K_WHITE, 22) : dig();
    float py = my;
    int32_t i;
    if (!w_see(14, y, 212, h, wh(WH4(w_f(dec * 32), w_f(tune * 32), w_f(lev * 32), w_f(drv * 32)), WH4(w_f(att * 32), w_f(sn * 32), w_f(dep * 32), c ^ (uint32_t)nm[0] << 16 ^ (uint32_t)nm[1] << 24))))
        return;
    for (i = 0; i < 212; i++) {
        const float q = (float)i / 212.0f, e = fm_expf(-q * d) * lv * drum_hit(att, q);
        const float s = fm_sinf(6.28318f * (f * q + (bd ? 1.0f + 2.0f * dep : 0.4f) * (1.0f - fm_expf(-q * 18.0f))));
        const float n = (float)(w_noise(i, 7) >> 16) * (1.0f / 32768.0f) - 1.0f;
        const float a = fm_clampf((s * (1.0f - nz) + n * nz * 1.3f) * e * dv, -1.0f, 1.0f), Y = my - a * A * 0.95f;
        if (nz > 0.25f)
            r_rect(14 + i, (int32_t)(Y < my ? Y : my), 1, (int32_t)fm_fabsf(Y - my) + 1, dig_dim());
        if (i)
            r_line((float)(13 + i), py, (float)(14 + i), Y, c, 3.0f);
        py = Y;
    }
}
static float cu_c, cu_r;                                              /* (the curve being drawn: where, how sharp) */
static uint32_t acid_at(float c, float r)                            /* sets it; what to know it by */
{
    cu_c = w_step(fm_minf(0.97f, c), 1024.0f);
    cu_r = w_step(r, 1024.0f);
    return WH2(w_f(cu_c * 64.0f), w_f(cu_r * 64.0f));
}
static float acid(float q) { return fm_minf(1.0f, 0.62f * sg((q - cu_c) * 26.0f) + cu_r * bell((q - cu_c) * 17.0f)); }
static float filter_x(int place) { return 0.06f + (float)place * (0.9f / 1023.0f); }
static void pg_sound(void)
{
    const int p = ui.part, b = bidx();
    const look_t *L = &LOOK[p];
    bank_header(part_band(p), part_title(p), part_ink(p));
    knob_row(L);
    g_plate(8, FIELD, 224, 122, L);
    if (is_drum()) {
        g_glass(13, FIELD + 5, 214, 82);
        drum_wave(FIELD + 7, 78);
        pads(FIELD + 92, 26);
        return;
    }
    {
        const int sq = proj.sound.v[T_303][b][BASS303_WAVE];
        const float X = 180.0f, Y = (float)(FIELD + 18);
        g_glass(13, FIELD + 5, 214, 110);
        const float res = epot(T_303, b, BASS303_RESO) * 0.75f;
        uint32_t k = acid_at(filter_x(ws.top[b]), res);               /* where the envelope takes it, and where it is */
        g_curve(14, FIELD + 8, 212, 102, acid, k, dig_dim(), 0);
        k = acid_at(filter_x(ws.cut[b]), res);
        g_curve(14, FIELD + 8, 212, 102, acid, k, dig(), dig_lo());
        if (w_see(177, FIELD + 14, 44, 26, 95000u + (uint32_t)sq)) {
            static const float SQ[6][2] = {{0, 18}, {0, 0}, {18, 0}, {18, 18}, {36, 18}, {36, 0}}, SW[5][2] = {{0, 18}, {18, 0}, {18, 18}, {36, 0}, {36, 18}};
            const float (*w)[2] = sq ? SQ : SW;
            int i;
            for (i = 1; i < (sq ? 6 : 5); i++)
                r_line(X + w[i - 1][0], Y + w[i - 1][1], X + w[i][0], Y + w[i][1], K_AMBER, 3.0f);
        }
    }
}

/* ------------------------------------------------------------------ the patterns: HOME held; where to copy: SAVE held */
static const char *rec_word(void)                                     /* what the mode does, in the display */
{
    static const char *const T[3] = {"NEW TAKE", "LAYERS", "FILLS GAPS"};
    return T[rs_get(RC_MODE)];
}
static void pg_rec(void)                                              /* REC held: how it records */
{
    const look_t *L = &LOOK[ui.part];
    bank_header(K_MAROON, "RECORD", K_WHITE);
    knob_row(L);
    g_plate(8, FIELD, 224, QK_Y - 2 - FIELD, L);
    g_glass(13, FIELD + 5, 214, 54);
    g_fit(120, FIELD + 12, rec_word(), 200, 24, dig(), AC);
    g_fit(120, FIELD + 40, is_drum() ? "DRUM KEY: ERASE" : "SEL: ERASE", 200, 12, dig(), AC);
    quads("NORMAL", "OVER|DUB", "ADD", "QUAN|TIZE", 1 << rs_get(RC_MODE) | rs_get(RC_QUANT) << 3);
}
static void pg_patterns(void)
{
    const int copy = ui.over == OV_COPY, bh = copy ? -1 : black_held(NPARTS), who = bh >= 0 ? ORDER[bh] : -1;
    const song_bar_t *bar = ui.view == V_SONG && !copy && ui.song_sel < song()->len ? &song()->bar[ui.song_sel] : 0;   /* SONG: the bar's */
    const int p = who >= 0 ? who : ui.part, cur = bar ? bar->pat[p] : seq.ppat[p], nx = bar ? -1 : seq_cue_of(&seq, p);
    char t[24];
    int i;
    g_mat(8, 0, 224, 240, M_SLATE);
    g_edge(8, 0, 224, 240, K_HI, K_SEAM);
    put_s(t, copy ? "COPY TO" : "PATTERN");
    if (bar)
        put_i(put_s(t, "BAR "), ui.song_sel + 1);
    else if (!copy && seq.chain_a != seq.chain_b)
        put_i(put_s(put_i(put_s(t, "CHAIN "), seq.chain_a + 1), " > "), seq.chain_b + 1);
    g_band(12, 5, 216, 30, K_MAROON, t, ws.beat, K_WHITE);
    put_i(t, (copy || nx < 0 ? cur : nx) + 1);
    g_cap(14, 42, 96, 88, t, 52, nx < 0 || ws.blink ? CAP_LIT : 0);
    for (i = 0; i < NPARTS; i++) {                                    /* what each part plays */
        const int o = ORDER[i], on = bar ? bar->pat[o] : seq_cue_of(&seq, o);
        const int32_t x = 116 + (i & 1) * 57, y = 42 + (i >> 1) * 44;
        g_plate(x, y, 56, 43, &LOOK[o]);
        g_text(x + 5, y + 4, PART_SHORT[o], 12, LOOK[o].ink, AL);
        put_i(t, (on >= 0 && !copy ? on : seq.ppat[o]) + 1);
        g_text(x + 50, y + 17, t, 20, LOOK[o].ink, AR);
        if (who >= 0 && who != o)
            g_dim(x, y, 56, 43);
        else if (who == o)
            g_frame(x, y, 56, 43, K_FOCUS, 3);
        if (!copy) {                                                  /* its black key: hold it, and only that part changes */
            const int32_t X = 1 + BLACK_X[i] * 14;
            g_rr(X, 136, 14, 38, K_INK);
            g_mat(X + 2, 138, 10, 33, LOOK[o].m);
            if (who >= 0 && who != o)
                g_dim(X + 2, 138, 10, 33);
        }
    }
    for (i = 0; i < 16; i++) {
        const int n = ui.pbank * 16 + i;
        g_cap(8 + i * 14, 176, 14, 44, 0, 0, (n == cur && !copy) || (n == nx && ws.blink) ? CAP_LIT : pattern_used(&proj.pat[n]) ? 0 : CAP_OFF);
        if (!(i & 3)) {
            put_i(t, n + 1);
            g_text(9 + i * 14, 224, t, 12, K_PALE, AL);
        }
    }
}

/* ------------------------------------------------------------------ MUTES, SCENES */
static void pg_mutes(void)
{
    const int m = ui.lastdrum;
    int i;
    g_rect(8, 128, 224, 112, K_INK);
    g_top();
    g_band(12, 5, 98, 30, K_OLIVE, "MUTES", ws.beat, K_WHITE);
    g_cap(114, 4, 57, 32, "MUTE", 14, !ui.dsol);
    g_cap(172, 4, 57, 32, "SOLO", 14, ui.dsol);
    for (i = 0; i < 11 && i < NDRUM; i++) {                           /* the drums as their black keys lie: five and six */
        const int r = i > 4;
        const int32_t x = r ? 8 + (i - 5) * 224 / 6 : 8 + i * 224 / 5, x1 = r ? 8 + (i - 4) * 224 / 6 : 8 + (i + 1) * 224 / 5, y = 40 + r * 44;
        g_plate(x, y, x1 - x, 44, &LOOK[m]);
        g_text((x + x1) / 2, y + 7, engine_voice_name(m ? T_808 : T_909, i), 14, LOOK[m].ink, AC);
        if (!ws.hit[m][i])
            g_dim(x, y, x1 - x, 43);
        g_rect(x + 8, y + 27, x1 - x - 16, 10, K_INK);
        g_rect(x + 9, y + 28, x1 - x - 18, 8, ws.hit[m][i] == 2 ? K_GREENHI : ws.hit[m][i] ? K_GREEN : K_GREENLO);
        if (track_soloed(m, i))
            g_frame(x, y, x1 - x, 44, K_AMBER, 2);
    }
    for (i = 0; i < NPARTS; i++) {
        const int p = ORDER[i], pend = live.mute_pending && ((live.mute_pend ^ seq.mute) & MUTE_MASK[p]);
        const int32_t x = 8 + i * 56;
        g_plate(x, 130, 56, 58, &LOOK[p]);
        g_text(x + 28, 137, PART_SHORT[p], 20, LOOK[p].ink, AC);
        if (seq_part_silent(&seq, p))
            g_dim(x, 130, 56, 57);
        g_hmeter(x + 6, 166, 44, 14, ws.lev[p], 8);
        g_cap(x, 190, 28, 48, "M", 16, pend ? ws.blink : part_muted(p));
        g_cap(x + 28, 190, 28, 48, "S", 16, part_soloed(p));
    }
}
static void pg_scenes(void)
{
    const float q = (float)live.scene_x / 127.0f;
    const int32_t X = 28 + live.scene_x * 184 / 127;
    int i;
    header(K_MAROON, "SCENES", K_WHITE, 0, 0, 0);
    g_plate(8, 40, 224, 152, RACK);
    for (i = 0; i < 2; i++) {
        const int32_t x = i ? 126 : 14;
        g_glass(x, 46, 100, 78);
        g_text(x + 50, 57, i ? "B" : "A", 56, live.scene_ok[i] ? wmix(dig_lo(), dig(), (int32_t)((i ? q : 1.0f - q) * 27.0f) + 5) : K_GRID, AC);
    }
    for (i = 0; i <= 8; i++)
        g_rect(24 + i * 24, 138, 2, 36, K_PALE);
    g_rect(20, 153, 200, 6, K_INK);
    if (w_see(X - 14, 133, 32, 48, 96000u)) {                       /* the crossfader's handle */
        r_rect(X - 12, 136, 28, 44, K_INK);
        for (i = 0; i < 28; i++)
            r_rect(X - 14 + i, 133, 1, 44, wmix(W565(0xA6AAAC), W565(0x3A3D3F), i * 32 / 27));
        r_rect(X - 2, 133, 4, 44, K_WHITE);
        r_rect(X - 8, 135, 1, 40, K_INK);
        r_rect(X + 7, 135, 1, 40, K_INK);
    }
    i = seq.song_on && ui.rec;
    quads("KEEP|A", "KEEP|B", "RELOAD", i ? "REC ON" : "REC|MOVES", i << 3);
}

/* ------------------------------------------------------------------ PUNCH */
/* the effects' signs, on a 12 x 12 grid: "x,y x,y" a line, # before it: filled, = before it: letters */
static const char *const SIGN[NPF] = {
    [PF_REPEAT] = "1,11 1,0|4.5,11 4.5,0|8,11 8,0|11,11 11,0", [PF_PAGELOOP] = "7,1 1,1 1,10 11,10 11,4|#8,5 11,0 13,5",
    [PF_JUMPBACK] = "10,11 10,3 4,3|#5,-1 0,3 5,7", [PF_REVERSE] = "4,6 12,6|#5,1 -1,6 5,11", [PF_SEQREV] = "#5,1 0,6 5,11|#12,1 7,6 12,11",
    [PF_TAPESTOP] = "0,1 4,2 7,5 9,11|11,11 5,11", [PF_FREEZE] = "6,0 6,12|1,3 11,9|11,3 1,9",
    [PF_GATE] = "#0,0 3,0 3,11 0,11|#5,0 7,0 7,11 5,11|#9,0 12,0 12,11 9,11", [PF_HALF] = "=1/2", [PF_DOUBLE] = "=X2",
    [PF_SCRATCH] = "0,6 3,1 6,11 9,1 12,6", [PF_SHUFFLE] = "0,2 3,2 8,10 12,10|0,10 3,10 8,2 12,2",
    [PF_SWINGKILL] = "1,11 1,3|6,11 6,3|11,11 11,3|0,0 12,0", [PF_LPF] = "#0,1 5,1 12,11 0,11", [PF_HPF] = "#0,11 7,1 12,1 12,11",
    [PF_BAND] = "#0,11 4,1 8,1 12,11", [PF_ACID] = "#0,11 0,6 5,6 7,-1 10,11", [PF_KILLLO] = "-0.5,7 3,11|3,7 -0.5,11|6.5,11 6.5,0|11,11 11,0",
    [PF_KILLMID] = "1,11 1,0|4,7 8,11|8,7 4,11|11,11 11,0", [PF_KILLHI] = "1,11 1,0|5.5,11 5.5,0|9,7 12.5,11|12.5,7 9,11",
    [PF_THROW] = "1,11 1,0|5,11 5,4|8.5,11 8.5,7|11.5,11 11.5,9", [PF_ECHOFRZ] = "1,11 1,1 11,1 11,11|6,11 6,1", [PF_WASH] = "#0,0 3,6 7,9 12,11 0,11",
    [PF_CRUSH] = "#0,11 0,8 3,8 3,5 6,5 6,2 9,2 9,0 12,0 12,11", [PF_DRIVE] = "#7,-1 1,7 5,7 4,12 11,4 7,4",
    [PF_PUMP] = "#0,11 5.5,1 5.5,11|#6.5,11 12,1 12,11", [PF_OCTUP] = "6,12 6,4|#1,5 6,-1 11,5", [PF_BUILD] = "#0,11 12,0 12,11",
    [PF_DROP] = "6,0 6,7|#1,6 6,12 11,6"};
static float sign_num(const char **s)
{
    int neg = **s == '-', v = 0;
    float f;
    *s += neg;
    while (**s >= '0' && **s <= '9')
        v = v * 10 + *(*s)++ - '0';
    f = (float)v;
    if (**s == '.') {
        *s += 2;
        f += 0.5f;                                                    /* (only halves) */
    }
    return neg ? -f : f;
}
static void g_sign(int fx, int32_t x, int32_t y, uint16_t c)          /* 22 x 22 */
{
    const char *s = SIGN[fx];
    if (!s)
        return;
    if (*s == '=') {
        g_fit(x + 11, y + 4, s + 1, 20, 14, c, AC);
        return;
    }
    if (!w_see(x - 1, y - 1, 26, 26, WH2(fx, c)))
        return;
    while (*s) {
        float p[10][2];
        int n = 0, i;
        const int fill = *s == '#';
        s += fill;
        while (*s && *s != '|') {
            p[n][0] = (float)x + 2.0f + sign_num(&s) * 1.65f;
            s++;
            p[n++][1] = (float)y + 2.0f + sign_num(&s) * 1.65f;
            s += *s == ' ';
        }
        s += *s == '|';
        if (fill)
            r_poly((const float (*)[2])p, n, c);
        for (i = 1; i < n && !fill; i++)
            r_line(p[i - 1][0], p[i - 1][1], p[i][0], p[i][1], c, 3.0f);
    }
}
static void chip(int fx, int32_t cx, int32_t y)
{
    const int on = live.on >> fx & 1u;
    g_rr(cx - 13, y - 1, 26, 27, K_INK);
    g_rr(cx - 12, y, 24, 25, on ? K_RED : K_CREAM);
    g_rect(cx - 10, y, 20, 1, on ? K_REDHI : K_WHITE);
    g_sign(fx, cx - 11, y + 2, on ? K_WHITE : K_INK);
}
static float fr(float x) { return x - fm_floorf(x); }
static float bumps(float u, int rv)                                   /* a bar of music: sixteen hits */
{
    static const uint8_t B[16] = {100, 30, 55, 30, 90, 30, 60, 35, 100, 30, 50, 45, 90, 30, 60, 75};
    const float q = fr(u) * 16.0f, f = fr(q);
    return (float)B[(int)q & 15] * 0.01f * fm_expf(-(rv ? 1.0f - f : f) * 2.6f);
}
static float bent(int fx, float u)                                    /* and what the effect makes of it, at u of the bar */
{
    static const float REP[NREP] = {1.0f, 0.5f, 0.25f, 0.125f, 1.0f / 12, 1.0f / 16, 1.0f / 24, 1.0f / 32};
    static const uint8_t SH[16] = {4, 0, 6, 2, 12, 8, 14, 10, 1, 5, 3, 7, 9, 13, 11, 15};
    const float q = u * 16.0f;
    int k;
    float a;
    switch (fx) {
    case PF_REPEAT: a = REP[live.rep_len]; return bumps(u - fm_floorf(u / a) * a, 0);
    case PF_PAGELOOP: return bumps(u * 2.0f < 1.0f ? u : u - 0.5f, 0);
    case PF_JUMPBACK: return bumps(u < 0.5f ? u : u - 0.25f, 0);
    case PF_TAPESTOP: return bumps(0.6f * (1.0f - (1.0f - u) * (1.0f - u)), 0) * (1.0f - u * u);
    case PF_REVERSE: return bumps(1.0f - u, 0);
    case PF_FREEZE: return bumps(fr(u * 33.0f) * 0.03f + 0.02f, 0) + 0.25f;
    case PF_HALF: return bumps(u * 0.5f, 0);
    case PF_DOUBLE: return bumps(u * 2.0f, 0);
    case PF_SEQREV: return bumps((15.0f - fm_floorf(q) + fr(q)) / 16.0f, 0);
    case PF_SHUFFLE: return bumps(((float)SH[(int)q & 15] + fr(q)) / 16.0f, 0);
    case PF_SCRATCH: return bumps(0.4f + 0.22f * fm_sinf(q), 0);
    case PF_GATE: return fr(q) < 0.5f ? 0.95f : 0.0f;
    case PF_SWINGKILL: return fm_expf(-fr(q) * 2.6f) * ((int)q & 1 ? 0.5f : 0.9f);
    case PF_THROW:
        for (a = 0.95f, k = (int)(u * 6.0f); k > 0; k--)
            a *= 0.75f;
        return a * fm_expf(-fr(u * 6.0f) * 3.0f);
    case PF_ECHOFRZ: return 0.85f * fm_expf(-fr(u * 6.0f) * 3.0f);
    case PF_WASH: return fm_expf(-u * 2.4f) * (0.75f + 0.25f * (float)(w_noise((int32_t)(u * 50.0f), 4) >> 24) / 256.0f);
    case PF_PUMP: return fm_minf(1.0f, fr(u * 4.0f) * 1.5f) * 0.9f;
    case PF_BUILD: return bumps(u * (1.0f + 3.0f * u), 0) * 0.6f + u * 0.4f;
    default: return u < 0.5f ? 0.04f : bumps(u, 0) * 0.2f + 0.8f;     /* DROP */
    }
}
static float toned(int fx, float i, float s)                          /* the tone effects: a band's height s at i of the spectrum */
{
    const float am = (float)live.amt[0] / 127.0f;
    switch (fx) {
    case PF_LPF: return s * sg((i - 1.0f + am * 0.75f) * 22.0f);
    case PF_HPF: return s * sg((am * 0.75f - i) * 22.0f);
    case PF_BAND: return s * bell((i - 0.5f) / 0.14f);
    case PF_ACID: return i < 0.55f ? s * 0.7f : s * 2.4f * bell((i - 0.6f) / 0.06f);
    case PF_KILLLO: return i < 0.33f ? 0.0f : s;
    case PF_KILLMID: return i > 0.33f && i < 0.67f ? 0.0f : s;
    case PF_KILLHI: return i > 0.67f ? 0.0f : s;
    case PF_CRUSH: return fm_floorf(s * 4.0f + 0.9f) * 0.25f;
    case PF_DRIVE: return fm_minf(0.92f, s * 1.7f);
    default: return s;                                                /* OCTAVE UP */
    }
}
static int is_tone(int fx) { return fx >= PF_LPF && fx != PF_THROW && fx != PF_ECHOFRZ && fx != PF_WASH && fx != PF_PUMP && fx != PF_BUILD && fx != PF_DROP; }
static void fx_pic(int fx, int32_t y, int32_t h)                      /* the sound's own picture, bent the way the effect bends it */
{
    int i;
    if (is_tone(fx)) {
        for (i = 0; i < NBANDS; i++) {
            const float q = (float)i / (float)NBANDS, s = (float)band_v[fx == PF_OCTUP && i > 1 ? i - 2 : i] * (1.1f / 255.0f) + 0.12f;
            const int32_t x = 14 + i * 214 / NBANDS, w = (i + 1) * 214 / NBANDS - i * 214 / NBANDS - 2;
            const int32_t a = (int32_t)(fm_clampf(s, 0.0f, 1.0f) * (float)(h - 6)), b = (int32_t)(fm_clampf(toned(fx, q, s), 0.0f, 1.0f) * (float)(h - 6));
            g_rect(x, y + h - a - 2, w, a, dig_lo());
            g_rect(x, y + h - b - 2, w, b, dig());
            g_rect(x, y + h - b - 2, w, 2, wmix(dig(), K_WHITE, 22));
        }
        return;
    }
    for (i = 0; i < 71; i++) {
        const float u = (float)i / 71.0f;
        const int32_t hh = (int32_t)(fm_clampf(bent(fx, u), 0.0f, 1.0f) * (float)(h - 8));
        const int at = i * 16 / 71, now = ws.step[TRK_DRUM] & 15;
        g_rect(13 + i * 3, y + (h - hh) / 2, 2, hh < 2 ? 2 : hh, ws.step[TRK_DRUM] == 255 || at > now ? dig_dim() : at == now ? K_WHITE : dig());
    }
    if (fx == PF_REPEAT)
        for (i = 1; i < 32; i++) {
            static const uint8_t N[NREP] = {1, 2, 4, 8, 12, 16, 24, 32};
            if (i < N[live.rep_len])
                g_rect(12 + i * 214 / N[live.rep_len], y, 1, h, K_AMBER);
        }
}
static int punch_act(int *up)                                         /* the effect pressed last, -1 none; up: a white key's */
{
    int act = -1, i;
    *up = 0;
    if (live.on) {
        for (i = 0; i < NPF; i++)
            if ((live.on >> i & 1u) && (act < 0 || (int32_t)(live.tap_t[i] - live.tap_t[act]) >= 0))
                act = i;
        for (i = 0; i < 16; i++)
            *up |= PUNCH_W[i] == act;
    }
    return act;
}
static void pg_punch(void)
{
    static const struct { const char *n; uint8_t a, w; } FB[5] = {{"REPEAT", 8, 56}, {"BACK", 64, 42}, {"STOP", 106, 56}, {"SPEED", 162, 42}, {"DJ", 204, 28}},
                                                         FW[5] = {{"FILTER", 0, 4}, {"KILL", 4, 3}, {"ECHO", 7, 3}, {"DIRT", 10, 3}, {"RISE", 13, 3}};
    static const uint16_t FC[5] = {W565(0xF0484A), W565(0xF9A63A), W565(0xF4EF50), W565(0xF4F2F5), W565(0xA9C4D6)};
    static const int8_t DX[16] = {6, 0, 4, 0, 2, 0, 0, 0, 0, 0, 0, -2, 0, -4, 0, -6};
    int up, i, f;
    const int act = punch_act(&up);
    g_top();
    if (act >= 0)
        g_band(12, 5, 148, 30, K_BLUE, PF_N[act], 1, K_WHITE);
    else {
        g_rect(12, 5, 86, 30, K_BLUE);
        g_edge(12, 5, 86, 30, K_HI, K_INK);
        g_fit(55, 10, live.target == TG_ALL ? "PUNCH" : TG_N[live.target], 76, 20, K_WHITE, AC);
        for (i = 0; i < 2; i++) {
            g_cap(102 + i * 30, 4, 30, 32, 0, 0, 0);
            g_sign(i ? PF_SWINGKILL : PF_SHUFFLE, 106 + i * 30, 9, K_INK);
        }
    }
    g_cap(166, 4, 63, 32, live_loose() ? "LET GO" : "LATCH", 14, live_loose() ? CAP_LIT : ui.latch);
    g_rect(8, 40, 224, 200, K_INK);
    if (!up) {                                                        /* the black keys, in named families */
        for (i = 0; i < 5; i++)
            g_fit(FB[i].a + FB[i].w / 2, 43, FB[i].n, FB[i].w - 5, 14, K_CREAM, AC);
        for (i = 0; i < 11; i++) {
            const int32_t x = 2 + BLACK_X[i] * 14;
            const int on = live.on >> PUNCH_B[i] & 1u;
            g_rr(x, 60, 12, 74, on ? K_RED : W565(0x44494C));
            g_rect(x, 61, 1, 70, W565(0x8B9093));
            g_rect(x + 2, 129, 8, 3, on ? K_REDHI : W565(0x6A7073));
        }
        for (i = 0; i < 11; i++)
            chip(PUNCH_B[i], 8 + BLACK_X[i] * 14, (i & 1) ^ (i > 4) ? 95 : 65);
    } else {
        g_glass(13, 46, 214, 84);
        fx_pic(act, 48, 80);
    }
    g_rect(8, 136, 224, 1, W565(0x4A5053));
    if (act < 0 || up) {                                              /* the white ones */
        for (f = 0; f < 5; f++) {
            const uint16_t c = FC[f];
            g_fit(8 + FW[f].a * 14 + FW[f].w * 7, 140, FW[f].n, FW[f].w * 14 - 6, 14, c, AC);
            for (i = FW[f].a; i < FW[f].a + FW[f].w; i++) {
                const int32_t x = 8 + i * 14;
                const int on = live.on >> PUNCH_W[i] & 1u;
                g_rr(x, 158, 13, 81, on ? K_PINK : c);
                g_rect(x, 160, 1, 74, wmix(c, K_WHITE, 19));
                g_rect(x, 234, 13, 4, on ? K_RIM : wmix(c, K_INK, 11));
            }
        }
        for (i = 0; i < 16; i++)
            chip(PUNCH_W[i], 15 + i * 14 + DX[i], i & 1 ? 192 : 163);
    } else {
        g_glass(13, 142, 214, 92);
        fx_pic(act, 144, 88);
    }
}

/* ------------------------------------------------------------------ MIXER, CHANNEL, MASTER */
/* the live keys: over black keys 1-4, 5, 6-9 and 10 (in the pixel skins' 120) */
static const char *const LFO_N[4] = {"MUTE", "FILL", "SOLO", "TAP"};
static const uint8_t LFO_X[4] = {24, 47, 74, 96};
static void pg_mix(void)
{
    const int k = cur_page();
    int i;
    char v[16], u[8];
    if (ui.lfo_keys) {                                                /* LFO held: what the black keys do, over where they lie */
        g_top();
        for (i = 0; i < 4; i++)
            g_text(LFO_X[i] * 2 - 2, 5, LFO_N[i], 12, K_WHITE, AC);
        for (i = 0; i < 10; i++)
            g_rr(3 + BLACK_X[i] * 14, 21, 10, 16, i < 4 ? K_GREEN : i == 4 ? K_CREAM : i < 9 ? K_AMBER : K_RED);
    } else
        bank_header(K_OLIVE, "", K_WHITE);
    for (i = 0; i < NPARTS; i++) {
        const int p = ORDER[i];
        const int32_t x = 8 + i * 56;
        const pref_t r = pg.r[k][i];
        g_plate(x, 40, 56, 158, RACK);
        if (!k) {
            g_fader(x + 23, 60, 116, pot(r), 36);
            g_vmeter(x + 44, 52, 8, 134, ws.lev[p], 12);
        } else {
            g_knob(x + 27, 84, 42, pot(r), KN_GREY, K_PALE, 11);
            g_glass(x + 5, 124, 46, 26);
            pref_value(r, v, u);
            g_fit(x + 28, 130, v, 42, 14, dig(), AC);
            g_hmeter(x + 6, 168, 44, 14, ws.lev[p], 8);
        }
        if (p == ui.part)
            g_rect(x, 236, 56, 4, K_FOCUS);
    }
    minis();
    for (i = 0; i < NPARTS; i++)
        if (ORDER[i] == ui.part)
            g_rect(8 + i * 56, 236, 56, 4, K_FOCUS);
}
static int eq_v, eq_t;                                                /* the strip whose EQ is being drawn (T_MIX, T_FX) */
static float eq_pot(int i) { return (float)proj.sound.v[eq_t][eq_v][i] * (1.0f / 127.0f); }
static float eq_db(int i) { return ((float)proj.sound.v[eq_t][eq_v][i] - 64.0f) * (1.0f / 64.0f); }
static float eq_curve(float q)
{
    const int m = eq_t == T_MIX;
    const float lf = eq_db(m ? MX_LF : MXS_LF), mf = eq_db(m ? MX_MF : MXS_MF), hf = eq_db(m ? MX_HF : MXS_HF), cut = eq_pot(m ? MX_HPF : MXS_HPF);
    float y = 0.5f + 0.42f * ((proj.sound.v[eq_t][eq_v][m ? MX_LF_BELL : MXS_LF_BELL] ? lf * bell((q - 0.25f) / 0.12f) : lf * sg((q - 0.28f) * 18.0f)) +
                              mf * bell((q - 0.52f) / 0.13f) +
                              (proj.sound.v[eq_t][eq_v][m ? MX_HF_BELL : MXS_HF_BELL] ? hf * bell((q - 0.78f) / 0.12f) : hf * sg((0.74f - q) * 18.0f)));
    y = fm_clampf(y, 0.0f, 1.0f);
    return cut < 0.01f ? y : y * sg((cut * 0.55f - q) * 30.0f);
}
static void eq_glass(int t, int v, int32_t h)
{
    int i;
    uint32_t key = 7;
    eq_t = t;
    eq_v = v;
    for (i = 0; i < NPARAMS_MAX; i++)
        key = wh(key, proj.sound.v[t][v][i]);
    g_glass(13, FIELD + 5, 214, h);
    for (i = 1; i < 6; i++)
        g_rect(13 + i * 214 / 6, FIELD + 6, 1, h - 2, K_GRID);
    g_rect(13, FIELD + 5 + h / 2, 214, 1, K_AXIS);
    g_curve(14, FIELD + 7, 212, h - 4, eq_curve, key, dig(), dig_lo());
}
static void ins_caps(int v)                                           /* a strip's two inserts */
{
    int i;
    for (i = 0; i < 2; i++) {
        const pref_t r = PR(R_ENG, T_MIX, v, i * FXI_NPOTS + FXI_MODEL);
        char n[24], u[8];
        pref_value(r, n, u);
        g_cap(i ? 122 : 13, FIELD + 79, 106, 38, n, 16, pref_get(r) ? CAP_LIT : CAP_OFF);
    }
}
static void strip_title(char *t)
{
    const int p = ui.part;
    put_s(put_s(t, PART_SHORT[p]), pg.title[cur_page()][0] == 'I' ? " INS" : " ");
    if (pg.title[cur_page()][0] == 'I')
        put_s(t + (p < NKIT ? 7 : 5), pg.title[cur_page()] + 6);
    else
        put_s(t + (p < NKIT ? 4 : 2), pg.title[cur_page()]);
}
static void pg_strip(void)
{
    const int p = ui.part;
    char t[16];
    strip_title(t);
    header(K_OLIVE, t, K_WHITE, pg.n, cur_page(), -1);
    knob_row(RACK);
    g_plate(8, FIELD, 224, 122, RACK);
    eq_glass(T_MIX, p, 70);
    ins_caps(MIX_INS_V + p);
}
static void pg_master(void)
{
    const int32_t x = 14, w = 172, y = FIELD + 6, h = 110;
    const float cx = 100.0f, cy = (float)(y + h + 16), R = 88.0f;
    const char *n = pg.title[cur_page()];
    int i;
    bank_header(K_OLIVE, "", K_WHITE);
    knob_row(RACK);
    g_plate(8, FIELD, 224, 122, RACK);
    if (n[0] == 'B' && n[4] == 'B') {                                 /* Bus B: its strip */
        eq_glass(T_FX, FX_BUSB_V, 70);
        ins_caps(MIX_BUSB_INS_V);
        return;
    }
    if (n[0] == 'B' && n[4] == 'I') {
        g_glass(13, FIELD + 5, 214, 70);
        spec_bars(15, FIELD + 9, 212, 62, NBANDS);
        ins_caps(MIX_BUSINS_V);
        return;
    }
    if (w_see(x - 1, y - 1, w + 2, h + 2, 97000u + ws.gr)) {        /* the needle: how much the compressors hold back */
        const float a = -0.72f + 1.44f * (float)ws.gr / 32.0f;
        r_rect(x - 1, y - 1, w + 2, h + 2, K_INK);
        r_vgrad(x, y, w, h, W565(0xFFF4C8), W565(0xE8CF8C));
        for (i = 0; i <= 10; i++) {
            const float b = -0.72f + 0.144f * (float)i, s = fm_sinf(b), c = -fm_cosf(b), l = i % 5 ? 8.0f : 14.0f;
            const uint16_t k = i > 6 ? W565(0xC41E1E) : K_INK;
            r_line(cx + s * R, cy + c * R, cx + s * (R - l), cy + c * (R - l), k, i % 5 ? 2.0f : 3.0f);
            if (i % 5 == 0) {
                static const char *const N[3] = {"0", "10", "20"};
                r_text((int32_t)(cx + s * (R + 12.0f)) - w_tw(N[i / 5], 14, 32) / 2, (int32_t)(cy + c * (R + 12.0f)) - 7, N[i / 5], 14, 32, k);
            }
        }
        r_line(cx, cy, cx + fm_sinf(a) * (R - 3.0f), cy - fm_cosf(a) * (R - 3.0f), K_INK, 3.0f);
        r_disc(cx, cy, 30.0f, K_INK);
        r_rect(x, y, w, 2, W565(0x8A7A4C));
        r_rect(x - 1, y + h, w + 2, 34, K_INK);
    }
    g_mat(9, y + h + 1, 186, 5, M_SLATE);                             /* (what the pivot hung over) */
    g_edge(8, FIELD, 224, 121, RACK->hi, RACK->lo);
    g_rect(8, 239, 224, 1, K_INK);
    g_vmeter(196, FIELD + 8, 12, 106, ws.mas[0], 10);
    g_vmeter(213, FIELD + 8, 12, 106, ws.mas[1], 10);
}

/* ------------------------------------------------------------------ round the back: every send a cable, as thick as its amount */
static float bez(float a, float b, float c, float d, float t)
{
    const float u = 1.0f - t;
    return u * u * u * a + 3.0f * u * u * t * b + 3.0f * u * t * t * c + t * t * t * d;
}
static void g_jack(int32_t x, int32_t y)
{
    uint16_t t[9];
    if (!w_see(x - 14, y - 14, 28, 28, 98000u))
        return;
    r_shades(t, W565(0x3A3D3F), W565(0xA6AAAC));
    r_disc((float)x, (float)y, 12.0f, K_INK);
    r_ring((float)x, (float)y, 11.0f, 0.0f, 0, t, 0.75f, 1.0f / 34.0f);
    r_disc((float)x, (float)y, 7.0f, K_INK);
}
static void cable(int i, int j, float q, int front)                   /* from rack place i to effect j */
{
    static const uint16_t COL[4] = {K_CORD, K_YEL, K_RED, K_GREEN};
    const float ax = (float)(36 + i * 56) + ((float)j - 1.5f) * 4.0f, bx = (float)(36 + j * 56) + ((float)i - 1.5f) * 4.0f, w = 4.0f + q * 7.0f;
    const float bow = (j > i ? 1.0f : j < i ? -1.0f : i > 1 ? -1.0f : 1.0f) * (16.0f + 9.0f * (float)((i + j) % 3));
    const uint16_t c = front ? COL[j] : wmix(COL[j], K_INK, 18), l = wmix(c, K_WHITE, front ? 16 : 6);
    const int pulse = front && seq.playing && ws.lev[ORDER[i]] > 3 ? ws.step[TRK_DRUM] % 4 : -1;
    const float x0 = fm_minf(ax, fm_minf(bx, fm_minf(ax + bow, bx + bow * 1.5f))) - 10.0f, x1 = fm_maxf(ax, fm_maxf(bx, fm_maxf(ax + bow, bx + bow * 1.5f))) + 10.0f;
    float px[13], py[13];
    int k, z;
    if (!w_see((int32_t)x0, 70, (int32_t)(x1 - x0), 142, WH4(i, j, (int)(q * 127.0f), front << 4 | (pulse + 1))))
        return;
    for (k = 0; k <= 12; k++) {
        const float t = (float)k / 12.0f;
        px[k] = bez(ax, ax + bow, bx + bow * 1.5f, bx, t);
        py[k] = bez(81.0f, 143.0f, 207.0f, 201.0f, t);
    }
    for (z = 0; z < 3; z++) {
        const float o = z == 2 ? w * 0.2f : 0.0f;
        for (k = 0; k < 12; k++) {
            const float dx = (px[k + 1] - px[k]) * 0.06f, dy = (py[k + 1] - py[k]) * 0.06f;   /* (the joints overlap) */
            if ((py[k] < py[k + 1] ? py[k + 1] : py[k]) + 9.0f < (float)wy0 || (py[k] < py[k + 1] ? py[k] : py[k + 1]) - 9.0f > (float)wy1)
                continue;
            r_line(px[k] - o - dx, py[k] - o * 0.5f - dy, px[k + 1] - o + dx, py[k + 1] - o * 0.5f + dy, z == 0 ? K_INK : z == 1 ? c : l,
                   z == 0 ? w + 3.0f : z == 1 ? w : fm_maxf(1.4f, w * 0.25f));
        }
    }
    for (k = 0; k < 2; k++) {
        r_disc(k ? bx : ax, k ? 201.0f : 81.0f, w * 0.5f + 3.0f, K_INK);
        r_disc(k ? bx : ax, k ? 201.0f : 81.0f, w * 0.5f + 1.5f, c);
    }
    if (pulse >= 0)                                                   /* the sound on its way */
        for (k = pulse + 1; k < 12; k += 4)
            r_disc(px[k], py[k], w * 0.5f + 1.0f, K_WHITE);
}
static void pg_wires(void)
{
    static const uint8_t SND[4] = {MX_REV, MX_DLY, MX_SND_C, MX_SND_D};
    int i, j, f;
    header(K_BLUE, "WIRES", K_WHITE, 0, 0, 0);
    g_mat(8, 40, 224, 200, M_STEEL);
    for (i = 0; i < 7; i++) {
        g_rr(30, 116 + i * 8, 180, 4, K_INK);
        g_rect(31, 120 + i * 8, 178, 1, W565(0x4C5458));
    }
    for (i = 0; i < 4; i++) {
        const int p = ORDER[i];
        const int32_t x = 8 + i * 56;
        const char *n = i == 0 ? "REVERB" : i == 1 ? "DELAY" : slot_name(i - 2);
        g_plate(x, 40, 56, 58, &LOOK[p]);
        g_text(x + 28, 46, PART_SHORT[p], 16, LOOK[p].ink, AC);
        if (p == ui.part)
            g_frame(x, 40, 56, 58, K_FOCUS, 3);
        g_jack(36 + i * 56, 81);
        g_plate(x, 182, 56, 58, RACK);
        g_jack(36 + i * 56, 201);
        g_fit(x + 28, 221, n, 52, 14, K_PALE, AC);
    }
    for (f = 0; f < 2; f++)                                           /* the part's own cables in front */
        for (i = 0; i < 4; i++)
            for (j = 0; j < 4 && (ORDER[i] == ui.part) == f; j++) {
                const float q = epot(T_MIX, ORDER[i], SND[j]);
                if (q > 0.005f)
                    cable(i, j, q, f);
            }
}

/* ------------------------------------------------------------------ the effects */
static void fx_page(const char *t)
{
    bank_header(K_BLUE, t, K_WHITE);
    knob_row(RACK);
    g_plate(8, FIELD, 224, 122, RACK);
}
static int is_return_page(void)
{
    const char *n = pg.title[cur_page()];
    return (n[0] == 'R' && n[1] == 'E' && n[2] == 'T') || (n[0] == 'E' && n[1] == 'Q') || (n[0] == 'S' && n[1] == 'E');
}
static int on_return(int k)                                           /* its way back into the mix: the strip */
{
    if (!is_return_page())
        return 0;
    eq_glass(T_FX, FX_RET_V + k, 110);
    return 1;
}
static void pg_reverb(void)
{
    const float d = epot(T_FX, 0, FX_RV_DECAY), tone = epot(T_FX, 0, FX_RV_TONE), L = 0.3f + 0.8f * epot(T_FX, 0, FX_RV_LEVEL);
    float a = L * 98.0f, k = fm_expf(-1.0f / (26.0f * (0.08f + d * d * 0.9f)));
    int i;
    fx_page("REVERB");
    if (on_return(RET_A))
        return;
    g_glass(13, FIELD + 5, 214, 110);
    for (i = 0; i < 26; i++, a *= k) {
        const float t = (float)i / 26.0f;
        const int32_t h = (int32_t)(fm_minf(98.0f, a) * (0.82f + 0.18f * (float)(w_noise(i, 3) >> 24) / 256.0f)), x = 18 + i * 8;
        g_rect(x, FIELD + 112 - h, 6, h, wmix(dig(), dig_lo(), (int32_t)(fm_clampf(t * (1.3f - tone), 0.0f, 1.0f) * 32.0f)));
        g_rect(x, FIELD + 112 - h, 6, 3, wmix(dig(), K_WHITE, 22));
    }
}
static const float DL_BEATS[13] = {0.125f, 1.0f / 6, 0.25f, 1.0f / 3, 0.375f, 0.5f, 2.0f / 3, 0.75f, 1.0f, 4.0f / 3, 1.5f, 2.0f, 3.0f};
static void pg_delay(void)
{
    const float fb = epot(T_FX, 0, FX_DL_FDBK), pp = epot(T_FX, FX_VOICE(FX_DL_WIDTH), FX_INDEX(FX_DL_WIDTH)), lv = epot(T_FX, 0, FX_DL_LEVEL);
    const float w = DL_BEATS[proj.sound.v[T_FX][0][FX_DL_TIME] % 13] * 52.0f, r = fm_expf(0.75f * fm_logf(fb + 0.001f));
    float a = 50.0f;
    int i;
    fx_page("DELAY");
    if (on_return(RET_B))
        return;
    g_glass(13, FIELD + 5, 214, 110);
    g_rect(13, FIELD + 62, 214, 1, K_AXIS);
    for (i = 0; i < 5; i++)
        g_rect(18 + i * 52, FIELD + 6, 1, 108, K_GRID);
    for (i = 0; i < 18; i++) {                                        /* the hit, then its echoes: left up, right down */
        const int32_t x = (int32_t)(18.0f + (float)i * w), ww = w < 6.0f ? 3 : w > 15.0f ? 12 : (int32_t)w - 3;
        const float up = i & 1 ? 1.0f - pp : 1.0f, dn = i && !(i & 1) ? 1.0f - pp : 1.0f;
        if (x > 218 || a < 2.0f)
            break;
        g_rect(x, FIELD + 62 - (int32_t)(a * up), ww, (int32_t)(a * up) + (int32_t)(a * dn), i ? dig() : K_AMBER);
        g_rect(x, FIELD + 62 - (int32_t)(a * up), 2, (int32_t)(a * up) + (int32_t)(a * dn), wmix(dig(), K_WHITE, 22));
        a *= i ? r : r * fm_minf(1.0f, 0.2f + lv);
    }
}
static void pg_slot(int s)
{
    const int m = proj.sound.v[T_FX][FX_SLOT_V + s][FXS_MODEL];
    const float a = epot(T_FX, FX_SLOT_V + s, FXS_P1), b = epot(T_FX, FX_SLOT_V + s, FXS_P2);
    const int32_t my = FIELD + 60;
    int32_t i;
    float e, py;
    fx_page(m ? slot_name(s) : s ? "SLOT D" : "SLOT C");
    if (m && on_return(RET_C + s))
        return;
    g_glass(13, FIELD + 5, 214, 110);
    if (!m) {
        g_text(120, FIELD + 50, "EMPTY SLOT", 20, dig_dim(), AC);
        return;
    }
    if (!w_see(14, FIELD + 7, 212, 106, WH4(m, (int)(a * 127.0f), (int)(b * 127.0f), dig())))
        return;
    if (m == FXS_BBD || m == FXS_ECHO || m == FXS_TAPE || m == FXS_EP3) {   /* echoes: rings, each smaller */
        for (e = 46.0f, i = 0; i < 9 && e > 5.0f; i++, e *= 0.35f + 0.6f * b)
            if (62.0f + (float)i * (12.0f + a * 30.0f) + e < 226.0f)
                r_ring(62.0f + (float)i * (12.0f + a * 30.0f), (float)my, e, e - 4.0f, i ? dig() : K_AMBER, 0, 0.0f, 0.0f);
        return;
    }
    e = 1.0f;
    py = (float)my;
    {
        const float k = fm_expf(-1.0f / (212.0f * (0.12f + a * 0.7f)));
        for (i = 0; i < 212; i++, e *= k) {                           /* a room, a plate: noise dying away; the spring's wobbles */
            const float q = (float)i / 212.0f, g = m == FXS_GATED ? (q < 0.3f + a * 0.5f ? 0.9f : 0.03f) : e;
            const float v = m == FXS_SPRING ? fm_sinf((float)i * (0.7f - q * 0.6f * b)) : (float)(w_noise(i >> 1, 9) >> 16) * (1.0f / 32768.0f) - 1.0f;
            const float Y = (float)my - v * g * 48.0f;
            r_rect(14 + i, (int32_t)(Y < (float)my ? Y : (float)my), 1, (int32_t)fm_fabsf(Y - (float)my) + 1, dig_dim());
            if (i)
                r_line((float)(13 + i), py, (float)(14 + i), Y, dig(), 2.0f);
            py = Y;
        }
    }
}

/* ------------------------------------------------------------------ EDIT, LINE, SONG, SETUP, PERFORMANCE */
static int edit_on(int s)                                             /* EDIT's step s: 2 the drum's or the line's, 1 another drum's or a tie, 0 nothing */
{
    int v, on = 0;
    if (!is_drum()) {
        const int g = bstep_gate(&cur_pat()->bass[bidx()].step[s]);
        return g == G_NOTE ? 2 : g == G_TIE;
    }
    for (v = 0; v < NDRUM; v++)
        if (sm_get(cur_pat()->drum[ui.part].hit[v], s))
            on |= v == ui.sel[ui.part] ? 2 : 1;
    return on;
}
static void pg_edit(void)
{
    const int p = ui.part, len = steps_len(), now = is_drum() ? ws.dstep[p] : ws.step[TRK_BASS0 + bidx()];
    char t[16];
    int i, on;
    put_s(put_s(t, "EDIT "), PART_N[p]);
    header(K_MAROON, t, K_WHITE, pg.n, cur_page(), -1);
    knob_row(&LOOK[p]);
    g_plate(8, FIELD, 224, 74, &LOOK[p]);
    g_glass(13, FIELD + 5, 214, 62);
    for (i = 0; i < NSTEPS; i++) {                                    /* 64 steps, a bar a row: the drum's bright, others' dim */
        on = edit_on(i);
        g_rect(16 + (i & 15) * 13 + ((i & 15) >> 2), FIELD + 8 + (i >> 4) * 14, 11, 11,
               i >= len ? W565(0x1A1C1D) : i == now ? K_WHITE : on & 2 ? K_RED : on ? W565(0x96191D) : W565(0x4A1517));
    }
    quads("UNDO", "REDO", ui.clip_part >= 0 ? "PASTE" : "COPY", "CLEAR", ui.clip_part >= 0 ? 4 : 0);
}
static void pg_line(void)
{
    const int b = bidx();
    header(K_INK, b ? "LINE B" : "LINE A", K_WHITE, pg.n, cur_page(), -1);
    knob_row(&LOOK[2]);
    slots(&pat_of(PART_303A + b)->bass[b], ws.step[TRK_BASS0 + b], FIELD, 74, 0);
    quads("NEW|LINE", "BEND|IT", "UNDO", b ? "GO|TO A" : "GO|TO B", ui.gen_stale[b]);   /* NEW LINE lit: the recipe has changed */
}
static const char *arp_title(void)                                    /* ARP's: HOLD instead, while it is on */
{
    static const char *const T[2][2] = {{"ARP A", "ARP B"}, {"HOLD A", "HOLD B"}};
    return T[arp[bidx()].hold != 0][bidx()];
}
static void arp_piano(int32_t y, int32_t h)                           /* the keys, the scale's notes marked */
{
    pn_mask = ws.amask | (uint32_t)ws.aroot << 16;
    g_rect(8, y - 2, 224, 242 - y, K_INK);
    g_piano(8, y, 224, h, 16, arp_note(0), ws.anote, 0);
    pn_mask = 0;
}
static void pg_arp(void)
{
    header(K_INK, arp_title(), K_WHITE, pg.n, cur_page(), -1);
    knob_row(&LOOK[2]);
    slots(&w_arp, ws.anow, FIELD, 80, 0);
    arp_piano(200, 40);
}
static void pg_scale(void)
{
    char t[16];
    const int id = arp_get(arp_vals(bidx()), A_SCALE);
    header(K_INK, bidx() ? "SCALE B" : "SCALE A", K_WHITE, 0, 0, 0);
    knob_row(&LOOK[2]);
    g_glass(8, FIELD, 224, 42);
    g_fit(16, FIELD + 10, SCALE_NAMES[id], 150, 20, dig(), AL);
    put_s(put_i(t, scale_len(scale_mask(id))), " NOTES");
    g_fit(224, FIELD + 13, t, 54, 14, dig(), AR);
    arp_piano(FIELD + 44, 78);
}
static void pg_song(void)
{
    const song_t *sg = song();
    const int on = seq.song_on && seq.playing, sel = ui.song_sel, at = on ? seq.song_pos : sel;
    int v0 = (on && !ui.rec ? at : sel) - 2, r, c;
    char t[8], *q = t;
    v0 = v0 > sg->len - 5 ? sg->len - 5 : v0;
    v0 = v0 < 0 ? 0 : v0;
    header(K_MAROON, "SONG", K_WHITE, 0, 0, 0);
    g_mat(156, 3, 74, 34, M_SLATE);
    g_glass(160, 5, 66, 29);
    if (at + 1 < 100)
        *q++ = ' ';
    if (at + 1 < 10)
        *q++ = ' ';
    put_i(q, at + 1);
    g_digits(221, 8, 23, t, dig(), AR, 13);
    g_mat(8, 40, 224, 152, M_SLATE);
    if (sel >= v0 && sel < v0 + 6)
        g_rect(29 + (sel - v0) * 33, 41, 34, 151, K_PINK);
    for (r = 0; r < NPARTS; r++) {
        const int p = ORDER[r];
        const int32_t y = 44 + r * 37;
        g_plate(8, y, 20, 36, &LOOK[p]);
        t[0] = "98AB"[p];
        t[1] = 0;
        g_text(18, y + 10, t, 14, LOOK[p].ink, AC);
        if (p == ui.part)
            g_frame(8, y, 20, 36, K_FOCUS, 2);
        for (c = 0; c < 6 && v0 + c < sg->len; c++) {
            const song_bar_t *b = &sg->bar[v0 + c];
            const int mu = b->mute >> p & 1;
            put_i(t, b->pat[p] + 1);
            g_cap(30 + c * 33, y, 32, 36, mu ? 0 : t, 16, mu ? CAP_OFF : on && v0 + c == at ? CAP_LIT : 0);
            if (!r) {                                                 /* how often the bar plays */
                int k;
                for (k = 0; k < (b->mute >> 5) + 1 && b->mute >> 5; k++)
                    g_rect(33 + c * 33 + k * 4, 41, 3, 3, K_AMBER);
            }
        }
    }
    r = sel < sg->len && (sg->bar[sel].mute >> ui.part & 1);
    quads("ADD|BAR", "CUT|BAR", "MUTE", seq.song_on && ui.rec ? "REC|SONG" : "PLAY|SONG", r << 2 | on << 3);
}
static void pg_setup(void)
{
    const int r = ui.list_sel;
    char v[40], u[10];
    int k;
    header(K_MAROON, "SETUP", K_WHITE, 0, 0, 0);
    g_plate(8, 40, 224, 200, RACK);
    for (k = -2; k <= 2; k++) {
        const int i = r + k;
        if (k && i >= 0 && i < NSETUP && (k > 0 || 100 + k * 28 >= 42))
            g_fit(18, k < 0 ? 100 + k * 28 : 172 + (k - 1) * 28, pref_name(SETUP[i]), 200, 14, wmix(K_PALE, W565(0x55656B), k > 1 || k < -1 ? 16 : 8), AL);
    }
    g_rr(10, 96, 220, 68, K_INK);
    g_rect(12, 98, 216, 26, K_MAROON);
    g_fit(18, 103, pref_name(SETUP[r]), 200, 16, K_WHITE, AL);
    if (SETUP[r].kind == R_ACT)
        put_s(v, "DO IT");
    else
        pref_value(SETUP[r], v, u);
    g_fit(214, 131, v, 196, 24, dig(), AR);
    g_rect(224, 46, 4, 188, K_INK);
    g_rect(224, 46 + r * 188 / NSETUP, 4, 8, K_PALE);
}
/* PERFORMANCE is the same screen in every skin: only its hands differ (pixel.c) */
static int px_on;
static void px_line(int32_t x, int32_t y, const char *t, int w, uint16_t c);
static void px_frame(const char *t, const char *a, const char *b, const char *c, const char *d);
static void perf_line(int32_t x, int32_t y, const char *t, int w, uint16_t c)
{
    if (px_on)
        px_line(x, y, t, w, c);
    else
        g_fit(x, y, t, w, 12, c, AL);
}
static char *put_pct10(char *q, int v) { return put_s(put_i(put_s(put_i(q, v / 10), "."), v % 10), "%"); }
static void pg_perf(void)
{
    static const char *const SN[ENG_PROF_N] = {"909", "808", "303A", "303B", "FX", "MASTER", "SEQ"};
    const int done = perf.phase == 4;
    int32_t y = 46;
    char t[48], *q;
    int k;
    const char *const on = pref_get(PR(R_STALLS, 0, 0, 0)) ? "ON" : "OFF", *const again = done ? "AGAIN" : "15 S";
    if (px_on)
        px_frame("PERFORMANCE", "STALLS", on, "RUN|TEST", again);
    else {
        header(K_CHAR, "PERFORMANCE", K_WHITE, 0, 0, 0);
        g_plate(8, 40, 224, QK_Y - 42, RACK);
        g_glass(13, 45, 214, 144);
        quads("STALLS", on, "RUN|TEST", again, 0);
    }
#define LINE(s, c) do { perf_line(18, y, s, 204, c); y += 15; } while (0)
    q = put_s(t, "CLOCK ");
    if (perf.mhz10)
        q = put_s(put_i(q, perf.mhz10 / 10), " MHZ  ");
    q = put_s(q, plat_cpu2_on() ? "2 CORES" : "1 CORE");
    if (plat_cpu2_gave_up() == 1)
        put_i(put_s(q, ": BAD READS "), (int)plat_cpu2_bad());
    else if (plat_cpu2_gave_up() == 2)
        put_s(q, ": 2ND TIMED OUT");
    else if (plat_cpu2_gave_up() == 3)
        put_s(q, " TILL POWER-OFF");
    LINE(t, plat_cpu2_gave_up() ? K_RED : K_PALE);
    if (perf.test >= 0) {                                             /* the test: its table so far */
        LINE(done ? "SHARE OF THE CPU, PEAK, CYCLES" : "TESTING. HOME OR PLAY: STOP", K_AMBER);
        for (k = 0; k < 3; k++) {
            q = put_s(put_s(t, PT_N[k]), "  ");
            if (perf.res_load[k]) {
                q = put_i(put_s(put_pct10(q, perf.res_load[k]), "  "), perf.res_peak[k]);
                q = put_s(q, "%");
                if (perf.res_cps[k])
                    put_i(put_s(q, "  "), perf.res_cps[k]);
            }
            LINE(t, perf.test == k && !done ? K_AMBER : dig());
        }
    } else {
        q = put_s(put_i(put_s(t, "LOAD "), perf.load), "%  PEAK ");
        put_i(put_s(put_i(q, perf.peak), "%  DROPS "), (int)plat_xruns());
        LINE(t, dig());
        for (k = 0; k < ENG_PROF_N; k++) {                            /* each stage's share */
            put_pct10(put_s(put_s(t, SN[k]), " "), perf.stage[k]);
            perf_line(k & 1 ? 122 : 18, y, t, 100, K_PALE);
            if ((k & 1) || k == ENG_PROF_N - 1)
                y += 15;
        }
        if (perf.stalls_on) {
            q = put_s(put_i(put_s(t, "FETCH "), perf.stall[0]), "% READ ");
            put_s(put_i(put_s(put_i(q, perf.stall[1]), "% WRITE "), perf.stall[2]), "%");
            LINE(t, K_PALE);
        }
    }
    if (plat_irq_stack_size() && !perf.stalls_on) {
        put_i(put_s(put_i(put_s(t, "IRQ STACK "), (int)plat_irq_stack_used()), " / "), (int)plat_irq_stack_size());
        LINE(t, plat_irq_stack_used() * 4u > plat_irq_stack_size() * 3u ? K_RED : K_PALE);
    }
    {
        uint32_t c[5];
        if (plat_last_crash(c)) {                                     /* a crash since power-on: its numbers, to photograph */
            q = put_s(put_hex(put_s(t, "CRASH "), c[0], 2), " ");
            put_hex(put_s(put_hex(q, c[1], 8), " "), c[2], 8);
            LINE(t, K_RED);
        }
    }
#undef LINE
}

/* ------------------------------------------------------------------ help while a button is held; yes and no */
static const char *const BTN_LABEL[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ",
                                          "PLAY", "REC", "OCT-", "OCT+"};
static const char *const HELP[NB][5] = {                              /* the page, the black keys, the white, the knobs, pressed again */
    [B_FX] = {"PUNCH-INS", "HOLD ONE", "HOLD ONE", "AMOUNT", "WIRES, FX"}, [B_SEL] = {"MUTES", "DRUMS", "MUTE SOLO", "303 CUTOFFS", "SCENES"},
    [B_ENV] = {"SOUND", "PICK DRUM", "ACCENTS", "SOUND", 0}, [B_LFO] = {"MIXER", "MUTE, SOLO", "PICK PART", "FADERS", "CHANNEL"},
    [B_EDIT] = {"EDIT", "PICK DRUM", "UNDO COPY", "LENGTH", 0}, [B_GLO] = {"SETUP", "MUTES", "DO IT", "CHANGE", 0},
    [B_HOME] = {"LIVE", "ONE PART", "PATTERNS", "303 CUTOFFS", "SPECTRUM"}, [B_SAVE] = {"SAVE", 0, "COPY TO", "RESET ONE", 0},
    [B_ARP] = {"ARPEGGIO", "PLAY", "PLAY", "PATTERN", "SCALE, LINES"}, [B_SEQ] = {"STEPS", "PICK DRUM", "STEPS", "SOUND", 0},
    [B_PLAY] = {"PLAY, STOP", 0, 0, 0, 0}, [B_REC] = {"RECORD", "ERASE", "MODES", "RECORDED", 0},
    [B_OCTDN] = {"PAGE BACK", 0, "303: LOWER", 0, 0}, [B_OCTUP] = {"PAGE ON", 0, "303: HIGHER", 0, 0}};
static void help_card(void)
{
    const int b = ui.help - 1;
    int i, n = 0;
    int32_t y = 53;
    for (i = 1; i < 5; i++)
        n += HELP[b][i] != 0;
    g_mat(8, 0, 224, 54 + n * 27, M_SLATE);
    g_edge(8, 0, 224, 53 + n * 27, K_HI, K_SEAM);
    g_rect(8, 53 + n * 27, 224, 4, K_INK);
    for (i = 0; i < 12; i++)                                          /* where it is */
        g_cap(14 + i % 6 * 14, 8 + i / 6 * 17, 14, 16, 0, 0, i == b);
    g_text(106, 9, BTN_LABEL[b], 12, wmix(K_PALE, K_SEAM, 11), AL);
    g_fit(106, 24, HELP[b][0], 118, 20, K_WHITE, AL);
    g_rect(14, 49, 212, 1, K_SEAM);
    g_rect(14, 50, 212, 1, K_HI);
    for (i = 1; i < 5; i++) {
        if (!HELP[b][i])
            continue;
        if (i == 1) {
            g_rr(25, y, 14, 25, K_INK);
            g_rect(27, y + 1, 1, 19, W565(0x7A7F81));
            g_rect(28, y + 20, 8, 2, W565(0x5A5F61));
        } else if (i == 2) {
            g_rr(24, y, 16, 25, K_INK);
            g_rr(25, y, 14, 23, K_WHITE);
        } else if (i == 3)
            g_knob(32, y + 12, 18, 0.62f, KN_GREY, K_PALE, 2);
        else {
            g_cap(17, y + 2, 14, 21, 0, 0, CAP_LIT);
            g_cap(33, y + 2, 14, 21, 0, 0, CAP_LIT);
        }
        g_fit(56, y + 6, HELP[b][i], 168, 16, K_WHITE, AL);
        y += 27;
    }
}
static void ask_card(void)
{
    g_mat(8, 0, 224, 240, M_SLATE);
    g_edge(8, 0, 224, 240, K_HI, K_SEAM);
    g_band(12, 5, 216, 30, K_MAROON, ui.ask_act ? "SURE?" : "ABOUT", 1, K_WHITE);
    g_glass(14, 46, 211, 78);
    g_fit(120, ui.ask_q[1][0] ? 58 : 74, ui.ask_q[0], 196, 20, dig(), AC);
    g_fit(120, 90, ui.ask_q[1], 196, 20, dig(), AC);
    if (!ui.ask_act) {
        g_cap(12, 132, 216, 100, "OK", 32, CAP_LIT);
        return;
    }
    g_cap(12, 132, 106, 100, "NO", 32, 0);
    g_cap(122, 132, 106, 100, "YES", 32, CAP_LIT);
}

/* the whole screen; pixel.c's w_page() asks for it */
static void ww_skins(void);
static void ww_page(void)
{
    g_cheeks();
    if (ui.overlay == O_ASK) {
        ask_card();
        return;
    }
    if (ui.skins && !ui.help) {
        ww_skins();
        return;
    }
    if (ws.held >= 0)
        pg_held();
    else if (ui.over == OV_REC)
        pg_rec();
    else if (ui.over)
        pg_patterns();
    else
        switch (ui.view) {
        case V_LIVE: pg_live(); break;
        case V_SPEC: pg_spec(); break;
        case V_SONG: pg_song(); break;
        case V_PUNCH: pg_punch(); break;
        case V_WIRES: pg_wires(); break;
        case V_REV: pg_reverb(); break;
        case V_DLY: pg_delay(); break;
        case V_SLOTC:
        case V_SLOTD: pg_slot(ui.view == V_SLOTD); break;
        case V_MUTES: pg_mutes(); break;
        case V_SCENES: pg_scenes(); break;
        case V_SOUND: pg_sound(); break;
        case V_MIX: pg_mix(); break;
        case V_STRIP: pg_strip(); break;
        case V_MASTER: pg_master(); break;
        case V_EDIT: pg_edit(); break;
        case V_GLO: pg_setup(); break;
        case V_ARP: pg_arp(); break;
        case V_SCALE: pg_scale(); break;
        case V_LINE: pg_line(); break;
        case V_STEPS: pg_steps(); break;
        default: pg_perf(); break;
        }
    if (ui.help)
        help_card();
    else if (ws.msg)
        message();
    else if (ws.show)
        readout();
}
