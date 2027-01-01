/* SPDX-License-Identifier: GPL-3.0-only */
/* LEVEL ONE: one colour in four shades. Every pattern is a level of a platform game, and the four machines run through
 * it. Included by pixel.c's end (ui.c); the drawings: ui/pixel-faces/proposals/lv.js. */
static const uint8_t LV_MAP[NCOL] = {0, 1, 3, 0, 1, 0, 3, 3, 2, 2, 0, 1, 2, 3, 0, 2, 0, 3, 1, 1, /* families */ 2, 3, 2, 3, 2, /* sends */ 2, 3, 2, 3};
static const uint8_t LV_VALUES[] = {F_N24, F_N15, F_FAT, F_BOLD, F_MID, F_NAR, F_END};
#define LV_TITLES (LV_VALUES + 2)
static const uint8_t LV_BIGNUM[] = {F_N26, F_N24, F_N15, F_END}, LV_DIG[] = {F_N13, F_N13L, F_BOLD, F_MID, F_NAR, F_END}, LV_HUGE[] = {F_HUGE, F_END},
                     LV_ZZ[5] = {7, 1, 2, 4, 7}, LV_UPS[6] = {8, 28, 62, 8, 8, 8};

static void lv_pal(int hue, int flip)
{
    int i;
    for (i = 0; i < 4; i++)
        pp[i] = LV_INK[hue][flip ? 3 - i : i];
}
static void parc(int x, int y, float r, float in, float a0, float a1, uint16_t c)   /* a ring's part, clockwise from 12; less than half of it */
{
    const float ux = fm_sinf(a0), uy = -fm_cosf(a0), vx = fm_sinf(a1), vy = -fm_cosf(a1);
    const int R = (int)r + 1;
    int i, j;
    for (j = -R; j < R; j++)
        for (i = -R; i < R; i++) {
            const float dx = (float)i + 0.5f, dy = (float)j + 0.5f, d = dx * dx + dy * dy;
            if (d <= r * r && d >= in * in && ux * dy - uy * dx >= 0.0f && dx * vy - dy * vx >= 0.0f)
                pr(x + i, y + j, 1, 1, c);
        }
}
static void pends(int x, int y, int r, uint16_t c)                    /* where a knob's turn begins and ends */
{
    const int dx = ri(0.7071f * (float)(r + 2)), dy = ri(0.7071f * (float)(r + 2) - 1.0f);
    pr(x - dx - 1, y + dy, 2, 2, c);
    pr(x + dx - 1, y + dy, 2, 2, c);
}
static void lv_knob(int x, int y, int r, float q)
{
    const float a = knob_a(q), s = fm_sinf(a), c = -fm_cosf(a);
    float k;
    if (!psee(x - r - 3, y - r - 3, 2 * r + 6, 2 * r + 6, WH3(w_f(q * 60.0f), pp[0], pp[2])))
        return;
    pdisc((float)x, (float)y, (float)r, pp[0]);
    pdisc((float)x, (float)y, (float)(r - 1), pp[2]);
    parc(x, y, (float)(r - 1), (float)(r - 2), 4.4f, 6.2832f, pp[3]);
    for (k = (float)r * 0.25f; k <= (float)(r - 2); k += 0.5f)
        pr(ri((float)x + s * k - 1.0f), ri((float)y + c * k - 1.0f), 2, 2, pp[0]);
    pends(x, y, r, pp[3]);
    pdone();
}
static void lv_big(float q)
{
    pslab(3, 21, 34, 36, pp[0], 2);
    lv_knob(20, 39, 15, q);
}
static void lv_cap(int x, int y, int w, int h, const char *t, int st)
{
    const int lit = st & CAP_LIT, off = st & CAP_OFF;
    pslab(x, y, w - 1, h, pp[0], 1);
    pslab(x + 1, y + 1, w - 3, h - 3, pp[lit ? 3 : off ? 1 : 2], 1);
    pr(x + 2, y + h - 3, w - 5, 1, pp[lit ? 2 : off ? 0 : 1]);
    captext(x, y, w - 1, h - 2, t, st & CAP_BIG, pp[off ? 2 : 0]);
}
static void lv_hit(int x, int y, int w, int h, int now)               /* a stack of bricks */
{
    int k;
    for (k = 0; k < h; k += 4) {
        const int t = h - k < 3 ? h - k : 3;
        pr(x, y - k - t, w - 1, t, pp[now ? 3 : 2]);
        if (t == 3 && !now)
            pr(x + (k & 4 ? 1 : w - 4), y - k - 2, 2, 1, pp[1]);
    }
    if (h > 2)
        pr(x, y - h, w - 1, 1, pp[3]);
}
/* the four runners, 9 x 10: a robot (909), a bear (808), a cat (303A), a bird (303B) */
static void lv_runner(int p, int x, int y, int legs, int off)
{
    uint32_t m[14] = {0};
    int j, k;
    if (!psee(x - 1, y - 1, 11, 12, WH4(p, legs, off, pp[0] ^ (uint32_t)pp[3] << 16)))
        return;
    for (j = 0; j < 10; j++)
        m[j + 2] = LV_RUN[p][j < 8 || !legs ? j : j + 2][0];
    for (j = 0; j < 12; j++)                                          /* its outline */
        prow(x - 1, y - 1 + j, m[j] << 1 | m[j + 2] << 1 | m[j + 1] << 2 | m[j + 1], 11, pp[0]);
    for (j = 0; j < 10; j++) {
        k = j < 8 || !legs ? j : j + 2;
        prow(x, y + j, LV_RUN[p][k][0], 9, pp[off ? 1 : 3]);
        prow(x, y + j, LV_RUN[p][k][1], 9, pp[0]);
    }
    pdone();
}
static int lv_legs(void) { return seq.playing ? (int)(p_cnt * 2.0f) & 1 : 0; }
static void lv_run(int p, int x, int y) { lv_runner(p, x, y, lv_legs(), !vis(p)); }
static void lv_ground(void)
{
    pr(0, 60, 120, 60, pp[0]);
    pr(0, 118, 120, 2, pp[2]);
}
static void lv_flag(int x, int y, int h)
{
    pr(x, y, 1, h, pp[3]);
    pr(x + 1, y, h > 6 ? 4 : 3, h > 6 ? 4 : 3, pp[3]);
}
static void lv_step(int x, const wst_t *e, int i)                     /* a tower, as high as the step is loud */
{
    const int Y = 118, t = ri(26.0f * (0.35f + 0.65f * (float)e->vel / 127.0f)), n = rat_n(e->rat);
    int k;
    if (!e->in) {
        pr(x + 2, Y - 3, 2, 1, pp[1]);
        return;
    }
    pr(x, Y, 6, 2, pp[i & 3 ? 1 : 2]);
    if (!e->on) {
        pr(x, Y - 4, 6, 3, pp[e->play ? 3 : 1]);
        if (e->play)
            lv_run(ui.part, x - 1, Y - 14);
        return;
    }
    if (e->cond) {
        pr(x, Y - t, 6, t, pp[2]);
        pr(x + 1, Y - t + 1, 4, t - 2, pp[0]);
        for (k = 2; k < t - 2; k += 3)
            pr(x + 2, Y - k - 1, 2, 1, pp[2]);
    } else if (n > 1)
        for (k = 0; k < n; k++) {
            const int a = k * t / n, b = (k + 1) * t / n;
            pr(x, Y - b, 6, b - a - 1, pp[2]);
            pr(x, Y - b, 6, 1, pp[3]);
        }
    else
        lv_hit(x, Y, 7, t, e->play);
    if (e->play)
        lv_run(ui.part, x - 2, Y - t - 10);
    else if (e->acc)
        lv_flag(x + 1, Y - t - 9, 9);
    if (e->lock)
        pr(x + 2, Y - 4, 2, 3, pp[0]);
}
static void lv_roll(int y, int h)
{
    int i;
    pr(0, y, 120, h, pp[0]);
    for (i = 0; i < 9; i++)
        pr(5 + i * 13, y + 3 + (int)(phash(i, 2) * (float)h * 0.4f), 1, 1, pp[2]);
}
static void lv_cell(int x, int y, int h, int i, int in, int now)
{
    if (now)
        pr(x, y, 6, h, pp[1]);
    pr(x, y + h - 2, 6, 2, pp[!in ? 0 : i & 3 ? 1 : 2]);
}
static void lv_slide(int x, int y0, int y1)
{
    int i;
    for (i = 0; i < 8; i++)
        pr(x + i, ri((float)y0 + (float)((y1 - y0) * i) / 7.0f) - 1, 1, 3, pp[2]);
}
static void lv_note(int x, int y, int w, int acc, int hot, int top, int h)
{
    (void)h;
    pslab(x, y - 1, w, 5, pp[hot ? 3 : 2], 1);
    pr(x + 1, y - 1, w - 2, 1, pp[3]);
    pr(x + 1, y + 2, w - 2, 1, pp[hot ? 2 : 1]);
    if (acc)
        lv_flag(x + 1, y - 7, 6);
    if (hot && y - 11 > top)
        lv_run(ui.part >= NKIT ? ui.part : PART_303A, x - 1, y - 11);
}
static void lv_pitch(int n, int sl, int acc)                          /* a ladder: the higher, the higher the note */
{
    const int y = ri(106.0f - (float)(n - 12) * (40.0f / 48.0f));
    int i;
    (void)acc;
    pr(4, 62, 71, 56, pp[1]);
    for (i = 0; i < 9; i++) {
        pr(8, 114 - i * 6, 63, 1, pp[0]);
        pr(14, 114 - i * 6, 48, 2, pp[2]);
    }
    pr(12, 62, 2, 56, pp[2]);
    pr(62, 62, 2, 56, pp[2]);
    lv_run(ui.part, 33, y - 4 < 62 ? 62 : y - 4);
    if (sl)
        pbits(50, y - 2, LV_UPS, 6, 7, pp[3]);
}
static void lv_pattern(int n, int lit)
{
    pslab(4, 23, 54, 46, pp[lit ? 3 : 2], 2);
    pslab(6, 25, 50, 42, pp[0], 2);
    pt(31, 24, "LEVEL", FL_BOLD, pp[2], PT(48, AC, 12));
    pnum(31, 35, n + 1, LV_BIGNUM, pp[3], PT(48, AC, 28));
    pr(8, 64, 46, 1, pp[2]);
}
static void lv_avatar(int p, int x, int y)
{
    lv_run(p, x - 4, y - 5);
    if (!vis(p))
        pbits(x + 3, y - 9, LV_ZZ, 5, 3, pp[2]);
}
static void lv_scenes(float q)
{
    int i;
    for (i = 0; i < 2; i++) {
        const float k = i ? q : 1.0f - q;
        const int x = i ? 63 : 4;
        pslab(x, 23, 53, 46, pp[k > 0.5f ? 3 : 1], 2);
        pslab(x + 2, 25, 49, 42, pp[0], 2);
        pt(x + 27, 25, i ? "B" : "A", LV_HUGE, pp[k > 0.66f ? 3 : k > 0.33f ? 2 : 1], PT(40, AC, 42));
    }
}
static void lv_channel(int p, int x, float q, const char *t)
{
    const float l = lev(p);
    int y;
    if (t) {
        lv_knob(x + 13, 48, 11, q);
        pt(x + 13, 66, t, FL_BOLD, pp[3], PT(27, AC, 0));
        for (y = 0; y < 6; y++)
            pr(x + 2 + y * 4, 84, 3, 12, pp[l * 6.0f > (float)y + 0.3f ? 3 : 1]);
        return;
    }
    pr(x + 5, 23, 2, 81, pp[1]);
    pr(x + 15, 23, 2, 81, pp[1]);
    for (y = 26; y < 104; y += 5)
        pr(x + 7, y, 8, 1, pp[1]);
    y = ri(94.0f - q * 60.0f);
    pr(x + 2, y + 1, 18, 3, pp[3]);
    pr(x + 2, y + 4, 18, 1, pp[2]);
    lv_run(p, x + 7, y - 9 - (l > 0.6f ? 2 : 0));
    pmeter(x + 21, 23, 4, 80, l);
}
static void lv_squeeze(float g)                                       /* the compressor is a press */
{
    const int y = 68 + ri(g * 26.0f), h = 114 - y - 9, k = h < 4 ? 4 : h;
    int i;
    pr(4, 62, 97, 56, pp[1]);
    pr(4, 114, 97, 4, pp[2]);
    pr(48, 62, 8, y - 62, pp[2]);
    pslab(22, y, 60, 7, pp[3], 1);
    for (i = 0; i < 7; i++)
        pr(25 + i * 8, y + 7, 4, 2, pp[2]);
    for (i = 0; i < 4; i++) {
        const int x = 26 + i * 13;
        if (h >= 17) {
            lv_runner(ORDER[i], x, 104, lv_legs(), 0);
            continue;
        }
        pslab(x, 114 - k, 11, k, pp[3], 1);
        pr(x + 2, 116 - k, 2, 1, pp[0]);
        pr(x + 7, 116 - k, 2, 1, pp[0]);
    }
}
static void lv_swatch(int i, int x, int y, int w, int h)
{
    pr(x, y, w, h, LV_INK[i][2]);
    pr(x, y, w, h >> 2, LV_INK[i][3]);
    pr(x, y + h - (h >> 2), w, h >> 2, LV_INK[i][1]);
}
static void lv_poster(void)
{
    int i;
    pr(4, 56, 112, 2, pp[2]);
    for (i = 0; i < NPARTS; i++)
        lv_runner(ORDER[i], 12 + i * 27, 46, (int)(p_ms / 250u) & 1, 0);
}

/* the first screen: four lanes of sixteen tiles. Low drums are blocks, claps and snares crates, hats coins, a bass note
 * a ledge at its height */
static uint8_t lv_bare, lv_ry[NPARTS] X0X_POOL;                       /* no runners (the splash has its own); how high each stands */
static void lv_lane(int p, int y)
{
    const int on = vis(p), sel = p == ui.part, G = y + 22, bass = p >= NKIT, now = bass ? ws.step[TRK_BASS0 + p - NKIT] : ws.dstep[p];
    const int run = now < NSTEPS, bar = run ? now & ~15 : 0, len = bass ? pat_of(p)->bass[p - NKIT].len : NSTEPS;
    const uint16_t a = pp[on ? 2 : 1], b = pp[on ? 3 : 1];
    int i, ry = G - 10;
    if (sel) {
        const int32_t skip = p_skip;
        p_skip = -1;                                                  /* (the splash leaves the dark out, but not here) */
        pslab(1, y + 1, 21, 11, pp[on ? 3 : 2], 1);
        pt(12, y + 1, pname(p), FL_BOLD, pp[0], PT(20, AC, 11));
        p_skip = skip;
    } else
        pt(12, y + 1, pname(p), FL_BOLD, pp[pend(p) ? 1 : on ? 3 : 2], PT(20, AC, 11));
    if (otherpat(p)) {
        char t[8];
        t[0] = 'L';
        put_i(t + 1, nextpat(p) + 1);
        if (patlit(p))
            pt(12, y + 14, t, FL_BOLD, pp[3], PT(20, AC, 0));
    } else
        for (i = 0; i < 5; i++)
            pr(3 + i * 4, y + 16, 3, 5, pp[lev(p) * 5.5f > (float)i + 0.4f ? 3 : 1]);
    if (part_soloed(p))
        pr(1, y + 14, 1, 9, pp[3]);
    for (i = 0; i < 16; i++)
        if (bar + i < len)
            pr(24 + i * 6, G, 5, 2, i & 3 ? pp[1] : a);
    if (bass) {
        const bpart_t *bp = &pat_of(p)->bass[p - NKIT];
        int lo, span = line_span(bp, &lo, 40, 12);
#define LV_Y(s) (G - 2 - ((held_note_of(bp, s) - lo) * 18 + span) / (2 * span))
        for (i = 0; i < 16; i++) {
            const int s = bar + i, x = 24 + i * 6, y0 = s < len ? LV_Y(s) : 0;
            int n, k, hot;
            if (s >= len || bstep_gate(&bp->step[s]) != G_NOTE)
                continue;
            n = bass_note_len(bp, s);
            hot = now >= s && now < s + n;
            if ((bp->step[s].flags & BS_SLIDE) && i < 15 && s + 1 < len && bstep_gate(&bp->step[s + 1]) == G_NOTE)
                for (k = 0; k < 6; k++)
                    pr(x + 3 + k, y0 + (LV_Y(s + 1) - y0) * k / 6, 1, 2, a);
            n = (n < 16 - i ? n : 16 - i) * 6 - 1;
            pr(x, y0, n, 2, hot ? pp[3] : a);
            pr(x, y0, n, 1, b);
            if (bp->step[s].flags & BS_ACCENT)
                pr(x + 1, y0 + 2, 3, 2, a);
            if (hot)
                ry = y0 - 10;
        }
#undef LV_Y
    } else
        for (i = 0; i < 16; i++) {
            const int s = bar + i, x = 24 + i * 6, m = drum_mix(p, s), w = s == now, h = m & 1 ? 7 : m & 2 ? 4 : 0;
            if (h) {
                pr(x, G - h, 5, h, w ? pp[3] : a);
                pr(x, G - h, 5, 1, b);
                if (h > 4)
                    pr(x + 1, G - 4, 3, 2, pp[0]);
            }
            if (m & 4) {
                pr(x, G - 15, 5, 5, w ? pp[3] : a);
                pr(x + 1, G - 14, 3, 3, pp[0]);
                pr(x + 2, G - 13, 1, 1, b);
            }
            if ((m & 8) && !(w && on)) {                              /* a coin: taken as he runs past */
                pr(x + 1, G - 21, 3, 3, b);
                pr(x + 2, G - 20, 1, 1, pp[0]);
            }
            if (w)
                ry -= h + (m & 4 ? 2 : 0);
        }
    if (lv_bare)
        return;
    if (!on) {
        lv_runner(p, 60, G - 10, 0, 1);
        pbits(71, G - 16, LV_ZZ, 5, 3, pp[2]);
        pbits(76, G - 21, LV_ZZ, 5, 3, pp[1]);
        return;
    }
    if (!w_paint && p_ease)
        lv_ry[p] = (uint8_t)(lv_ry[p] < y || lv_ry[p] > G ? ry : (lv_ry[p] + 2 * ry + 1) / 3);
    lv_runner(p, 22 + (run ? (now & 15) * 6 : 0), run && lv_ry[p] > y ? lv_ry[p] : run ? y : ry, run ? lv_legs() : 0, 0);
}
static void lv_top(void)
{
    int i;
    pr(0, 0, 120, 20, pp[0]);
    pslab(1, 1, 24, 17, pp[3], 2);
    pnum(13, 1, (ws.blink ? nextpat(ui.part) : seq.ppat[ui.part]) + 1, LV_DIG, pp[0], PT(22, AC, 17));
    if (eng_fill)
        pt(54, 1, "FILL", FL_BOLD, pp[3], PT(40, AC, 17));
    else
        for (i = 0; i < 4; i++) {
            const int o = beat4() == i;
            pslab(31 + i * 9, 6, 7, 7, pp[o ? 3 : 1], 1);
            if (o)
                pr(34 + i * 9, 8, 1, 3, pp[0]);
        }
    if (ui.rec)
        pdisc(72.0f, 9.0f, 4.0f, pp[3]);
    pnum(118, 1, (int)(seq.bpm + 0.5f), LV_DIG, pp[seq.playing ? 3 : 2], PT(40, AR, 17));
}
static void lv_live(void)
{
    int i;
    lv_top();
    pr(0, 20, 120, 100, pp[0]);
    for (i = 0; i < NPARTS; i++)
        lv_lane(ORDER[i], 20 + i * 25);
}
static int lv_in(int y0, int y1) { return !w_paint || (wy0 < 2 * y1 && wy1 > 2 * y0); }   /* these rows are in the piece being painted (or looked at) */
/* the city by itself, columns 4 to 115 between the heading and the ground: a page's second layer (walnut_px.c) */
static void lv_city(void)
{
    static uint8_t lv_h[28][2] X0X_POOL;                              /* how high a column is, and its star; of picture lv_n */
    static uint32_t lv_n;
    const int y0 = w_paint && wy0 > 60 ? wy0 / WT_H * (WT_H / 2) : 30, y1 = w_paint && wy1 < 200 ? (wy1 + 1) / 2 : 100;
    int i, y, k;
    if (lv_n != spx_n + 1u) {
        lv_n = spx_n + 1u;
        for (i = 0; i < 28; i++)
            for (k = 0; k < 2; k++)
                lv_h[i][k] = (uint8_t)ri(specq(i, 28, k) * 70.0f);
    }
    wb[0] = 8;
    wb[1] = 40;
    wb[2] = 232;
    wb[3] = 200;
    if (w_paint)
        r_rect(8, 40, 224, 160, pp[0]);
    for (i = 0; i < 28; i++) {
        const int x = 4 + i * 4, far = i % 3 == 1;
        const int h = lv_h[i][0];
        if (pmiss(x, 4))
            continue;
        for (y = y0; y < y1; y += WT_H / 2) {                        /* storey by storey, a tile's height: one that lies whole under the roof stays as it was sent */
            const int in = h < 104 - y ? h : 104 - y;                 /* what of the height shows here (a window reaches 4 over it) */
            if (in <= 90 - y || !psee(x, y, 4, WT_H / 2, WH4(i, in, pp[3], 60000)))
                continue;
            pclip(x, y, 4, WT_H / 2);
            pr(x, 100 - h, 4, h, pp[far ? 1 : 2]);
            pr(x, 100 - h, 4, 1, pp[3]);
            for (k = 3; k < h - 2; k += 4)
                if (k > 90 - y && k < 102 - y && phash(i, k) > 0.45f)
                    pr(x + 1, 100 - k, 2, 2, pp[far ? 2 : 3]);
            pnoclip();
            pdone();
        }
        pr(x + 1, 97 - lv_h[i][1], 2, 1, pp[3]);
    }
}
static void lv_spec(void)                                             /* the sound is a city at night, its loudest moments the stars above it */
{
    int i;
    if (lv_in(0, 20))
        lv_top();
    pr(0, 20, 120, 100, pp[0]);
    if (lv_in(20, 100)) {
        w_layer = (uint8_t)w_inner(0);
        lv_city();
        w_layer = 0;
    }
    pr(0, 100, 120, 1, pp[3]);
    for (i = 0; i < 3; i++)
        pr(4 + (int)((float)spx_x(i == 0 ? 100 : i == 1 ? 1000 : 10000) * (112.0f / 214.0f)), 101, 1, 3, pp[3]);
    for (i = 0; i < NPARTS && lv_in(107, 120); i++) {
        lv_run(ORDER[i], 4 + i * 28, 108);
        pt(15 + i * 28, 108, pname(ORDER[i]), FL_NAR, pp[vis(ORDER[i]) ? 3 : 2], PT(17, AL, 10));
    }
}

/* the splash. The moon rises over a level that builds itself. The name falls from the sky, a letter on every half beat of
 * the run, and the four jump from letter to letter as it lands. Then the ground divides into four floors, each runner
 * rides his own to the first screen, and the moon becomes the pattern number. */
#define LV_FL 92
static const uint8_t LV_NX[8] = {3, 19, 35, 51, 67, 83, 99, 109}, LV_NW[8] = {14, 14, 14, 14, 14, 14, 8, 7};
static float lv_fall(int i) { return 0.54f + 0.112f * (float)i; }     /* when a letter lands */
static void lv_letter(int i, int y, int lit)
{
    uint16_t g[46];
    int j, k;
    const int x = LV_NX[i];
    if (!psee(x - 1, y - 1, 17, 48, WH3(i, lit, pp[3])))
        return;
    name_rows(LV_NAME, LV_NAME_AT, i, g);
    for (j = 0; j < 46; j++) {
        prow(x + 2, y + 1 + j, g[j], 14, pp[0]);
        prow(x - 1, y + j, g[j], 14, pp[0]);
        prow(x + 1, y - 1 + j, g[j], 14, pp[0]);
    }
    for (j = 0; j < 46; j++) {                                        /* bricks */
        uint32_t top = g[j] & ~(uint32_t)(j ? g[j - 1] : 0), mort = 0;
        for (k = 0; k < 14; k++)
            if (j % 6 == 5 || (k + (j / 6 & 1) * 3) % 7 == 6)
                mort |= 8192u >> k;
        if (lit && phash(j, x) <= 0.6f)
            mort = 0;
        prow(x, y + j, g[j], 14, pp[lit ? 3 : 2]);
        prow(x, y + j, g[j] & mort, 14, pp[lit ? 2 : 1]);
        prow(x, y + j, top, 14, pp[3]);
    }
    pdone();
}
static void lv_splash(float t)
{
    static const float HILL[2][4] = {{31, 0.05f, 17, 0.6f}, {19, 0.105f, 9, 2.1f}};
    static const uint8_t REST[4] = {108, 70, 38, 6};
    const float o = soft(ramp(t, 2.0f, 2.66f)), rise = out3(ramp(t, 0.0f, 0.62f)), hit = fade(t, 1.44f, 0.4f), mq = soft(ramp(t, 2.0f, 2.6f));
    int i, k, q, x, y;
    float r;
    pr(0, 0, 120, 120, pp[0]);
    for (i = 0; i < 46; i++) {                                        /* stars; they stream past until the level stands still */
        const float h = phash(i, 1) * 0.5f, z = 0.4f + phash(i, 3), a = ramp(t, h, 0.25f + h) * (1.0f - o);
        x = (int)(phash(i, 5) * 124.0f + (1.0f - out3(ramp(t, 0.0f, 1.5f))) * 90.0f * z) % 124;
        y = (int)(phash(i, 8) * 80.0f);
        if (a > 0.35f)
            pr(x, y, 1, 1, pp[a > 0.8f && z > 0.8f ? 2 : 1]);
        if (hit > 0.25f && z > 0.9f) {
            pr(x - 1, y, 3, 1, pp[2]);
            pr(x, y - 1, 1, 3, pp[2]);
        }
    }
    if (mq < 1.0f) {                                                  /* the moon */
        static const float CR[4][3] = {{0.35f, -0.3f, 0.2f}, {-0.4f, 0.2f, 0.15f}, {0.15f, 0.45f, 0.12f}, {-0.2f, -0.5f, 0.09f}};
        const float X = mlerp(82, 13, mq), Y = mlerp(mlerp(112, 38, rise), 9.5f, mq), R = mlerp(27, 8, mq);
        pclip(0, 0, 120, mq > 0.0f ? 120 : LV_FL);
        pdisc(X, Y, R + 5.0f + hit * 5.0f, pp[1]);
        pdisc(X, Y, R + 2.0f + hit * 2.0f, pp[0]);
        pdisc(X, Y, R, pp[hit > 0.5f ? 3 : 2]);
        pdisc(X - R * 0.12f, Y - R * 0.12f, R * 0.84f, pp[3]);
        for (i = 0; i < 4; i++)
            pdisc(X + CR[i][0] * R, Y + CR[i][1] * R, fm_maxf(1.0f, CR[i][2] * R), pp[2]);
        pnoclip();
    }
    r = (1.0f - out3(ramp(t, 0.05f, 1.5f))) * 260.0f;                 /* two ranges of hills, the near one faster */
    for (i = 0; i < 2; i++) {
        const float *h = HILL[i], up = out3(ramp(t, 0.08f + 0.08f * (float)i, 0.6f + 0.08f * (float)i)) * (1.0f - soft(ramp(t, 1.92f, 2.25f)));
        for (x = 0; x < 120 && up > 0.0f; x++) {
            const float X = (float)x + r * (i ? 1.0f : 0.45f);
            y = ri((float)LV_FL - (h[0] + h[2] * fm_sinf(X * h[1] + h[3]) + h[2] * 0.4f * fm_sinf(X * h[1] * 2.3f)) * up);
            pr(x, y, 1, LV_FL - y, pp[1 - i]);
            if (y < LV_FL)
                pr(x, y, 1, 1, pp[2 - i]);
            if (i && (int)X % 7 == 0 && y + 3 < LV_FL)
                pr(x, y + 3, 1, 1, pp[1]);
        }
    }
    for (i = 0; i < 8; i++) {                                         /* letters fall and settle; on the beat they light up; then they go into the ground */
        const float t0 = lv_fall(i), a = ramp(t, t0 - 0.2f, t0), d = t - t0, b = d > 0.0f ? fm_fabsf(fm_sinf(d * 17.0f)) * 5.0f * fm_expf(-d * 12.0f) : 0.0f;
        if (a <= 0.0f)
            continue;
        y = ri(mlerp(-50, LV_FL - 46, a * a) - b - wave(t, i, 13.0f) * 6.0f + soft(ramp(t, 1.92f + 0.022f * (float)i, 2.16f + 0.022f * (float)i)) * 48.0f);
        if (y >= LV_FL)
            continue;
        pclip(0, 0, 120, LV_FL);
        lv_letter(i, y, t > 1.44f + 0.03f * (float)i);
        pnoclip();
        for (k = 0; k < 6 && d > 0.0f && d < 0.26f; k++) {            /* chips fly */
            const int z = 3 - (int)(d * 10.0f), s = k & 1 ? 1 : -1;
            pr(ri((float)(LV_NX[i] + 7) + (float)s * (7.0f + d * (float)(30 + (k >> 1) * 26))), ri((float)(LV_FL - 2) - fm_sinf(d * 12.0f) * (float)(3 + (k >> 1) * 3)),
               z, z, pp[3 - (int)(d * 8.0f)]);
        }
    }
    for (i = 5; i >= 0; i--) {                                        /* the ground: courses of bricks. The top four are the floors of the first screen */
        y = i < 4 ? ri(mlerp((float)(LV_FL + i * 5), (float)(42 + i * 25), o)) : LV_FL + i * 5 + ri(ramp(t, 1.96f, 2.3f) * 40.0f);
        for (q = -1; q < 21; q++) {
            const float a0 = 0.02f + 0.045f * (float)i + 0.012f * (float)q, a = out3(ramp(t, a0, a0 + 0.22f)), f = (float)(q * 6);
            int Y = y + ri((1.0f - a) * 34.0f);
            if (a <= 0.0f || Y >= 120 || (o > 0.75f && q < 4))
                continue;
            for (k = 0; k < 8 && i < 2; k++) {
                const float d = t - lv_fall(k);
                x = LV_NX[k] + 7 - q * 6;
                if (d > 0.0f && d < 0.18f && x < 12 && x > -12) {
                    Y += 2;
                    break;
                }
            }
            x = ri(mlerp(f - (i & 1 ? 3.0f : 0.0f), f, i < 4 ? o : 0.0f));
            pr(x, Y, 5, i < 4 ? ri(mlerp(4, 2, o)) : 4, pp[i < 4 && !(q & 3) && o > 0.3f ? 2 : i ? 1 : 2]);
            if (!i && o < 0.5f)
                pr(x, Y, 5, 1, pp[3]);
        }
    }
    lv_bare = 1;
    p_skip = pp[0];
    for (i = 0; i < 4; i++) {                                         /* the first screen comes up out of the floors, then its header down */
        const int h = ri(22.0f * out3(ramp(t, 2.36f + 0.05f * (float)i, 2.84f + 0.05f * (float)i)));
        y = ri(mlerp((float)(LV_FL + i * 5), (float)(42 + i * 25), o));
        if (h <= 0)
            continue;
        pclip(0, y - h, 120, h + 3);
        p_oy = y - 22;
        lv_lane(ORDER[i], 0);
        p_oy = 0;
    }
    p_oy = ri(-20.0f + 20.0f * out3(ramp(t, 2.46f, 2.92f)));
    if (p_oy > -20) {
        pclip(27, 0, 93, 20 + p_oy);
        lv_top();
    }
    p_oy = 0;
    p_skip = -1;
    lv_bare = 0;
    pnoclip();
    if (mq >= 1.0f) {                                                 /* the moon lands as the pattern number */
        const float a = out3(ramp(t, 2.6f, 2.72f));
        x = ri(mlerp(16, 24, a));
        if (a < 1.0f)
            pslab(13 - (x >> 1), 1, x, 17, pp[3], ri(mlerp(6, 2, a)));
        else {
            pclip(0, 0, 27, 20);
            lv_top();
            pnoclip();
        }
    }
    for (i = 3; i >= 0; i--) {                                        /* the runners */
        static const float AT[4] = {1.5f, 1.52f, 1.5f, 1.44f};
        const float x1 = (float)REST[i], X = fm_minf(x1, x1 + (t - AT[i]) * 118.0f), a = soft(ramp(t, 1.92f + 0.03f * (float)i, 2.5f + 0.03f * (float)i));
        const int run = X < x1;
        float Y, z;
        for (k = 0; k < 7 && X + 4.0f >= (float)(LV_NX[k] + LV_NW[k]); k++)
            ;
        if (X < -15.0f)
            Y = LV_FL - 10;
        else if (X < 5.0f) {                                          /* up onto the name */
            z = (X + 15.0f) / 20.0f;
            Y = mlerp(LV_FL - 10, LV_FL - 56, out3(z)) - fm_sinf(z * 3.1416f) * 5.0f;
        } else {
            z = clamp1((X + 5.0f - (float)LV_NX[k]) / 15.0f);
            Y = (float)(LV_FL - 56 + (k == 6 ? 20 : 0)) - (run ? fm_sinf(z * 3.1416f) * 7.0f : 0.0f);
            if (k == 6 && run)
                Y = LV_FL - 58;
        }
        if (a <= 0.0f) {
            if (X > -10.0f)
                lv_runner(ORDER[i], ri(X), ri(Y - wave(t, k, 13.0f) * 9.0f), run ? (int)(t * 12.0f) & 1 : 0, 0);
            continue;
        }
        y = ri(mlerp((float)(LV_FL + i * 5), (float)(42 + i * 25), o));
        lv_runner(ORDER[i], ri(mlerp(x1, 22, a)), ri(mlerp(Y, (float)(y - 10), a) - fm_sinf(a * 3.1416f) * 18.0f), a < 1.0f, 0);
    }
    if (t >= 2.995f)
        lv_live();
}
static const skin_t SKIN_LV = {LV_MAP, LV_TITLES, LV_VALUES, lv_pal, lv_knob, lv_big, lv_cap, lv_hit, lv_ground, lv_step, lv_roll, lv_cell, lv_slide, lv_note,
                               lv_pitch, lv_pattern, lv_avatar, lv_scenes, lv_channel, lv_squeeze, lv_swatch, lv_poster, lv_live, lv_spec, lv_splash};
