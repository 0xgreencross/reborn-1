/* SPDX-License-Identifier: GPL-3.0-only */
/* SIXTEEN TEETH: a machine that looks as if somebody strange made it for himself. Every part is the same grin, every
 * step is a tooth, every knob is an eye. Included after pixel.c (ui.c); the drawings: ui/pixel-faces/proposals/gr.js. */
enum { G_DARK, G_BONE, G_BONE2, G_ROT, G_GOLD, G_GOLD2, G_ACID, G_RED, G_STEEL, G_WHT, G_ACID2, G_ROT2, G_SP1, G_SP2, G_SK, G_SD, G_SL, G_GUM, G_GD };
static const uint16_t GR_INK[14] = {W565(0x0D0610), W565(0xF4EFD0), W565(0xC2B78A), W565(0x5E5138), W565(0xFFB81F), W565(0xA8650A), W565(0xC9F73A),
                                    W565(0xE0213F), W565(0xA9C3D6), 0xFFFF, W565(0x6E9A10), W565(0x352C1E), W565(0x2A0F4A), W565(0x5B1480)};
static const uint8_t GR_MAP[NCOL] = {G_DARK, G_SK, G_DARK, G_DARK, G_SD, G_SK, G_DARK, G_ACID, G_BONE2, G_BONE, G_DARK, G_GD, G_BONE2, G_ACID, G_DARK, G_BONE2, G_DARK,
                                     G_ACID, G_SP1, G_BONE, G_GUM, G_SK, G_SP2, G_GOLD, G_STEEL, G_RED, G_STEEL, G_ACID, G_GOLD};
static const uint8_t GR_VALUES[] = {F_GR1, F_GR2, F_LOWB, F_LOW, F_NAR, F_END}, GR_DIG[] = {F_GR3, F_LOWB, F_LOW, F_NAR, F_END};
#define GR_TITLES (GR_VALUES + 2)

static void gr_pal(int hue, int flip)
{
    int i;
    (void)flip;
    for (i = 0; i < 19; i++)
        pp[i] = i < 14 ? GR_INK[i] : GR_SKIN[hue][i - 14];
}
static void gr_skin(int x, int y, int w, int h)                       /* skin: here and there a pore */
{
    int i, j;
    if (!psee(x, y, w, h, pp[G_SK]))
        return;
    pr(x, y, w, h, pp[G_SK]);
    if (!p_own) {                                                     /* the pores of the piece being painted */
        const int a = wx0 / 2 - p_ox, b = (wx1 + 1) / 2 - p_ox, c = wy0 / 2 - p_oy, d = (wy1 + 1) / 2 - p_oy;
        w = x + w < b ? x + w : b;
        h = y + h < d ? y + h : d;
        x = x > a ? x : a;
        y = y > c ? y : c;
        w -= x;
        h -= y;
    }
    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++) {
            const uint32_t q = w_noise(i, j);
            if (q > 0xFC28F5C2u)
                pr(i, j, 1, 1, pp[G_SD]);
            else if (q < 0x03126E98u)
                pr(i, j, 1, 1, pp[G_SL]);
        }
    pdone();
}
/* a tooth. up: it hangs from the upper gum, else it stands on the lower one (y: where it grows). k: 1 gold, 2 lit, 3 rotten */
static void gr_tooth(int x, int y, int w, int h, int up, int k)
{
    static const uint8_t C[4][2] = {{G_BONE, G_BONE2}, {G_GOLD, G_GOLD2}, {G_ACID, G_ACID2}, {G_ROT, G_ROT2}};
    const int y0 = up ? y : y - h, e = up ? y0 + h - 1 : y0;
    if (h < 1)
        return;
    pr(x, y0, w, h, pp[C[k][0]]);
    pr(x + w - 1, y0, 1, h, pp[C[k][1]]);
    if (h > 4 && k != 3)
        pr(x + 1, up ? y0 + 1 : y0 + 2, 1, h > 6 ? h - 5 : 1, pp[G_WHT]);
    if (h > 2) {
        pr(x, e, 1, 1, pp[G_DARK]);
        pr(x + w - 1, e, 1, 1, pp[G_DARK]);
    }
}
/* an eye that looks along (gx, gy); its lids, 0 open .. 1 shut */
static void gr_eye(float x, float y, float r, float gx, float gy, float lid, float low, uint16_t c)
{
    const float in = r * 0.52f, d = r - in - 0.5f, X = x + gx * d, Y = y + gy * d;
    const int b = r < 16.0f ? 1 : 2, x0 = ri(x - r) - 1, y0 = ri(y - r) - 1, R2 = ri(2.0f * r);
    int i, k;
    if (!psee(x0, y0, R2 + 3, R2 + 3, wh(WH4(w_f(x), w_f(y), w_f(r), w_f(gx * 64.0f)), WH4(w_f(gy * 64.0f), w_f(lid * 64.0f), w_f(low * 64.0f), c ^ (uint32_t)pp[G_SK] << 16))))
        return;
    pdisc(x, y, r + 1.0f, pp[G_DARK]);
    pdisc(x, y, r, pp[G_WHT]);
    if (r > 8.0f) {                                                   /* it has not slept */
        static const float V[4] = {0.6f, 2.4f, 3.9f, 5.4f};
        for (i = 0; i < 4; i++)
            for (k = 0; k < 4; k++) {
                const float a = V[i] + (k & 1 ? 0.12f : 0.0f);
                pr(ri(x + fm_cosf(a) * (r - 1.0f - (float)k)), ri(y + fm_sinf(a) * (r - 1.0f - (float)k)), 1, 1, pp[G_RED]);
            }
    }
    pdisc(X, Y, in, c);
    pdisc(X, Y, in * 0.55f, pp[G_DARK]);
    pr(ri(X - in * 0.6f), ri(Y - in * 0.7f), b, b, pp[G_WHT]);
    for (i = 0; i < 2; i++) {
        const float f = i ? low : lid;
        const int h = ri(f * 2.0f * r), w = ri(hw(r, (float)h - r));
        int j;
        for (j = 0; j < h; j++) {
            const int row = i ? y0 + 1 + R2 - 1 - j : y0 + 1 + j;
            const float s = hw(r, (float)row + 0.5f - y);
            pspan(row, x - s, x + s, pp[G_SK]);
        }
        if (h > 0)
            pr(ri(x) - w, i ? y0 + 1 + R2 - h : y0 + h, 2 * w, 2, pp[G_SD]);
    }
    pdone();
}
/* the head, any size: always the same grin. open: how far; off: asleep, sewn shut */
static void gr_head(int x, int y, int w, float open, int off, int look)
{
    const int h = ri((float)w * 1.15f), x0 = x - w / 2, y0 = y - h / 2, r = ri((float)w * 0.36f), e = ri((float)w * 0.11f), ey = y0 + ri((float)h * 0.33f);
    const int mw = ri((float)w * 0.84f), mx = x - mw / 2, my = y0 + ri((float)h * 0.56f), th = ri((float)h * 0.11f), gp = ri(open * (float)h * 0.13f), n = w > 16 ? mw / 4 : 4;
    int i, j;
    if (!psee(x0 - 1, y0 - 1, w + 2, h + 2, WH4(w, off << 4 | (look + 2), gp, pp[G_SK])))
        return;
    for (j = -1; j <= h; j++) {                                       /* round corners */
        const int m = j < r ? r - j : j > h - 1 - r ? j - (h - 1 - r) : 0;
        const int s = r - ri(hw((float)r + 0.5f, (float)m - 0.5f)), t = m > r ? r : s < 0 ? 0 : s;
        pr(x0 + t - 1, y0 + j, w - 2 * t + 2, 1, pp[G_DARK]);
        if (j >= 0 && j < h)
            pr(x0 + t, y0 + j, w - 2 * t, 1, pp[off ? G_SD : G_SK]);
    }
    pr(x0 + r, y0, w - 2 * r, 1, pp[off ? G_SK : G_SL]);
    pr(x0 + w - 1, y0 + r, 1, h - 2 * r, pp[G_SD]);
    if (w > 16) {
        pr(x0 + 3, y0 + 5, 5, 1, pp[G_SD]);
        pr(x0 + w - 8, y0 + 5, 5, 1, pp[G_SD]);
    }
    for (i = -1; i < 2; i += 2) {
        const int X = x + i * ri((float)w * 0.24f);
        if (off) {
            pr(X - e, ey, 2 * e, 1, pp[G_DARK]);
            continue;
        }
        pr(X - e - 1, ey - e, 2 * e + 2, 2 * e, pp[G_DARK]);
        pr(X - e, ey - e, 2 * e, 2 * e, pp[G_WHT]);
        pr(X - (e >> 1) + look, ey - (e >> 1), e, e, pp[G_DARK]);
    }
    if (off) {
        pr(mx, my + 2, mw, 1, pp[G_DARK]);
        for (i = 1; i < mw - 1; i += 3)
            pr(mx + i, my, 1, 5, pp[G_DARK]);
    } else {
        pr(mx - 1, my - 1, mw + 2, 2 * th + gp + 3, pp[G_GUM]);
        pr(mx, my, mw, 2 * th + gp + 1, pp[G_DARK]);
        pr(mx - 1, my - 2, 2, 2, pp[G_GUM]);
        pr(mx + mw - 1, my - 2, 2, 2, pp[G_GUM]);
        for (i = 0; i < n; i++) {
            const int a = mx + (i * mw + n / 2) / n, b = mx + ((i + 1) * mw + n / 2) / n;
            pr(a, my, b - a - 1, th, pp[i == 1 && w > 16 ? G_GOLD : G_BONE]);
            pr(a, my + th + gp + 1, b - a - 1, th, pp[G_BONE2]);
        }
    }
    pdone();
}
static void gr_song(char *t, int n)                                   /* every pattern has a title nobody can explain */
{
    static const char A[16][5] = {"VOR", "MILK", "TEK", "ZAN", "DEB", "OSS", "WEM", "YAL", "QUO", "THRI", "UX", "GLIM", "PLO", "CY", "NEB", "HUSK"},
                      B[10][4] = {"ISH", "ETT", "UM", "OLK", "INE", "AX", "ERN", "OPS", "YND", "UL"};
    t = put_i(put_s(put_s(put_s(t, A[(n * 7 + 3) & 15]), B[(n * 3 + 1) % 10]), " "), 4 + n * 13 % 23);
    *t++ = "BCDX"[n & 3];
    *t = 0;
}
static void gr_knob(int x, int y, int r, float q)
{
    const float a = knob_a(q);
    gr_eye((float)x, (float)y, (float)r, fm_sinf(a), -fm_cosf(a), 0.0f, 0.0f, pp[G_ACID]);
    pends(x, y, r, pp[G_SD]);
}
static void gr_big(float q) { gr_eye(20.0f, 38.0f, 17.0f, fm_sinf(knob_a(q)), -fm_cosf(knob_a(q)), 0.0f, 0.0f, pp[G_RED]); }
static void gr_cap(int x, int y, int w, int h, const char *t, int st)
{
    const int a = st & CAP_LIT ? G_ACID : st & CAP_OFF ? G_ROT : G_BONE, b = st & CAP_LIT ? G_ACID2 : st & CAP_OFF ? G_ROT2 : G_BONE2;
    pslab(x, y, w - 1, h, pp[G_DARK], 2);
    pslab(x + 1, y + 1, w - 3, h - 3, pp[b], 2);
    pslab(x + 1, y + 1, w - 4, h - 4, pp[a], 2);
    pr(x + 1, y + 1, w - 4, 2, pp[a]);
    captext(x, y, w - 1, h - 2, t, st & CAP_BIG, pp[st & CAP_OFF ? G_BONE2 : G_DARK]);
}
static void gr_hit(int x, int y, int w, int h, int now) { gr_tooth(x, y, w - 1, h, 0, now ? 2 : 0); }
static void gr_ground(void)
{
    gr_skin(0, 60, 120, 60);
    pr(0, 74, 120, 1, pp[G_SD]);
    pr(2, 74, 116, 46, pp[G_GD]);
    pr(2, 74, 116, 5, pp[G_GUM]);
    pr(3, 79, 114, 34, pp[G_DARK]);
    pr(2, 113, 116, 7, pp[G_GUM]);
}
static void gr_step(int x, const wst_t *e, int i)                     /* the upper teeth are the pattern, the lower jaw bites where it plays */
{
    const int Y = 79, t = ri(21.0f * (0.3f + 0.7f * (float)e->vel / 127.0f)), n = rat_n(e->rat) < 6 ? rat_n(e->rat) : 6;
    int k;
    if (e->play)
        pr(x, Y, 6, 34, pp[G_SP2]);
    if (!e->in) {
        pr(x + 1, Y - 2, 4, 1, pp[G_GD]);
        return;
    }
    gr_tooth(x, 113, 6, e->play ? 12 : i & 3 ? 3 : 5, 0, e->play ? 0 : 3);
    if (!e->on) {
        pr(x + 1, Y - 2, 4, 2, pp[G_GD]);
        return;
    }
    gr_tooth(x, Y, 6, t, 1, e->play ? 2 : e->acc ? 1 : 0);
    for (k = 1; k < n; k++)
        pr(x, Y + k * t / n, 6, 1, pp[G_DARK]);
    for (k = 0; k < t - 2 && e->cond; k++)                            /* a crack: only sometimes */
        pr(x + 2 + (k & 1) + (k & 3) / 2 - ((k & 3) == 3), Y + k, 1, 1, pp[G_DARK]);
    if (e->lock)
        pr(x + 2, Y + 2, 3, 3, pp[G_STEEL]);
    pr(x, Y - 1, 6, 1, pp[G_GUM]);
}
static void gr_roll(int y, int h)
{
    pr(0, y, 120, h, pp[G_SK]);
    pr(2, y, 116, h, pp[G_DARK]);
    pr(2, y, 116, 3, pp[G_GUM]);
    pr(2, y + h - 5, 116, 5, pp[G_GUM]);
}
static void gr_cell(int x, int y, int h, int i, int in, int now)
{
    if (now)
        pr(x, y + 3, 6, h - 8, pp[G_SP2]);
    if (in) {
        gr_tooth(x, y + 3, 6, now ? 5 : i & 3 ? 2 : 4, 1, 3);
        pr(x + 1, y + h - 5, 4, 1, pp[G_GD]);
    } else
        pr(x, y + h - 4, 6, 3, pp[G_GD]);
}
static void gr_slide(int x, int y0, int y1)                           /* braces */
{
    int i;
    for (i = 0; i < 8; i++) {
        const int y = ri((float)(y0 + 2) + (float)((y1 - y0) * i) / 7.0f);
        pr(x + i, y, 1, 2, pp[G_STEEL]);
        pr(x + i, y + 2, 1, 1, pp[G_DARK]);
    }
    for (i = 0; i < 2; i++) {
        pr(x + i * 7 - 2, i ? y1 : y0, 4, 5, pp[G_DARK]);
        pr(x + i * 7 - 1, (i ? y1 : y0) + 1, 3, 3, pp[G_STEEL]);
    }
}
static void gr_note(int x, int y, int w, int acc, int hot, int top, int h)
{
    gr_tooth(x, top + h - 5, w, top + h - 2 - y, 0, hot ? 2 : acc ? 1 : 0);
    if (w > 7)
        pr(x + 3, y + 3, w - 6, 1, pp[G_BONE2]);
}
static void gr_neck(int x, int y, int w, int to, int c)
{
    int j;
    pr(x - 1, y, w + 2, to - y, pp[G_DARK]);
    pr(x, y, w, to - y, pp[c]);
    pr(x + w - 2, y, 2, to - y, pp[G_SD]);
    for (j = y + 14; j < to; j += 4)
        pr(x + 1 + (w > 9), j, w - 4 - 2 * (w > 9), 1, pp[G_SD]);
}
static void gr_pitch(int n, int sl, int acc)                          /* the neck stretches to the note; a slide drools */
{
    const int y = ri(100.0f - clamp1((float)(n - 12) / 48.0f) * 22.0f), d = 112 - y < 24 ? 112 - y : 24;
    int i;
    pslab(4, 62, 71, 56, pp[G_SP1], 1);
    for (i = 0; i < 9; i++)
        pr(4, 114 - i * 6, 71, 1, pp[G_SP2]);
    gr_neck(32, y, 15, 118, G_SK);
    gr_head(39, y - 4, 28, acc ? 1.0f : 0.2f, 0, 0);
    if (sl) {
        pr(50, y + 6, 2, d, pp[G_STEEL]);
        pr(49, y + 6 + d, 4, 3, pp[G_STEEL]);
    }
}
static void gr_pattern(int n, int lit)                                /* its title is in the header; here its sign */
{
    const uint16_t c = pp[lit ? G_DARK : G_SD];
    int i, j;
    gr_skin(4, 23, 54, 46);
    pframe(4, 23, 54, 46, pp[G_DARK]);
    for (j = 0; j < 9; j++)
        for (i = 0; i < 5; i++)
            if (phash(i + n * 31, j + 11) > 0.52f || (i == 4 && j > 1 && j < 7) || (j == n * 5 % 7 + 1 && i)) {
                pr(8 + i * 3, 31 + j * 3, 3, 3, c);
                pr(8 + (8 - i) * 3, 31 + j * 3, 3, 3, c);
            }
    pnum(55, 23, n + 1, GR_VALUES, pp[G_DARK], PT(24, AR, 46));
}
static void gr_avatar(int p, int x, int y) { gr_head(x, y, 12, clamp1(lev(p) * 1.4f), !vis(p), 0); }
static void gr_scenes(float q)
{
    int i;
    pslab(4, 22, 112, 48, pp[G_SP1], 1);
    for (i = 0; i < 2; i++) {
        const float k = i ? q : 1.0f - q;
        gr_head(i ? 86 : 34, 46, 34, k, k < 0.08f, i ? -1 : 1);
        pt(i ? 114 : 7, 22, i ? "B" : "A", GR_TITLES, pp[G_ACID], PT(14, i ? AR : AL, 16));
    }
}
static void gr_channel(int p, int x, float q, const char *t)          /* the level is how far the neck stretches */
{
    const int y = ri(86.0f - q * 52.0f);
    int i;
    if (t) {
        gr_knob(x + 13, 46, 11, q);
        pt(x + 13, 64, t, GR_TITLES, pp[G_ACID], PT(27, AC, 0));
        for (i = 0; i < 6; i++)
            gr_tooth(x + 1 + i * 4, 82, 3, 14, 1, lev(p) * 6.0f > (float)i + 0.3f ? 2 : 3);
        return;
    }
    gr_neck(x + 9, y, 9, 106, vis(p) ? G_SK : G_SD);
    gr_head(x + 13, y, 21, clamp1(lev(p) * 1.3f), !vis(p), 0);
}
static void gr_squeeze(float g)                                       /* the compressor bites */
{
    const int d = ri(g * 17.0f);
    int i;
    pr(4, 62, 97, 56, pp[G_GD]);
    pr(6, 62, 93, 56, pp[G_DARK]);
    pr(6, 62, 93, 5 + d, pp[G_GUM]);
    pr(6, 113 - d, 93, 5 + d, pp[G_GUM]);
    for (i = 0; i < 13; i++) {
        gr_tooth(7 + i * 7, 67 + d, 6, 11, 1, i == 3 ? 1 : 0);
        gr_tooth(7 + i * 7, 113 - d, 6, 10, 0, i == 9 ? 3 : 0);
    }
}
static void gr_swatch(int i, int x, int y, int w, int h)
{
    pr(x, y, w, h, GR_SKIN[i][0]);
    pr(x, y + h - 12, w, 6, GR_SKIN[i][3]);
    gr_tooth(x, y + h - 7, w, 6, 1, 0);
    pr(x, y, w, 3, GR_SKIN[i][2]);
}
static void gr_poster(void) { gr_head(60, 46, 24, 0.5f + 0.5f * fm_sinf((float)(p_ms % 1885u) * (1.0f / 300.0f)), 0, 0); }

/* the first screen: two eyes watch the beat run by, the filter closes their lids; under them the four grins */
static void gr_top(void)
{
    const int f = filterv(), shut = seq.playing && ((int)p_cnt & 31) == 31;
    const float lid = shut ? 1.0f : f < 62 ? 0.15f + (float)(62 - f) * (0.6f / 62.0f) : 0.12f, low = f > 66 ? (float)(f - 66) * (0.7f / 61.0f) : 0.0f;
    const float at = seq.playing ? (float)((int)(p_cnt * 2.0f) & 31) / 16.0f - 1.0f : 0.0f;
    int i;
    gr_skin(0, 0, 120, 20);
    pr(0, 19, 120, 1, pp[G_SD]);
    for (i = 11; i < 32; i += 20)
        gr_eye((float)i, 10.0f, 8.0f, at * 0.95f, seq.playing ? 0.35f : 0.0f, lid, low, pp[ui.rec ? G_RED : G_ACID]);
    if (eng_fill)
        pt(65, 3, "FILL", GR_DIG, pp[G_RED], PT(44, AC, 16));
    else
        pnum(65, 3, (int)(seq.bpm + 0.5f), GR_DIG, pp[seq.playing ? G_DARK : G_SD], PT(44, AC, 17));
    {
        char t[8];
        put_i(t, nextpat(ui.part) + 1);
        gr_cap(94, 1, 25, 18, t, CAP_BIG | (patlit(ui.part) ? CAP_LIT : 0));
    }
}
static void gr_grin(int p, int y)
{
    const int on = vis(p), sel = p == ui.part, other = otherpat(p), bass = p >= NKIT, now = bass ? ws.step[TRK_BASS0 + p - NKIT] : ws.dstep[p], bar = now < NSTEPS ? now & ~15 : 0;
    const int j = ri(fm_minf(2.0f, lev(p) * 2.5f)), b = y + 21 + j;
    const uint16_t lip = pp[part_soloed(p) ? G_ACID : pend(p) ? G_DARK : G_GUM];
    int i;
    gr_skin(0, y, 120, 25);
    if (sel)
        pslab(0, y + 4, 20, 17, pp[G_DARK], 1);
    pt(10, y + 4, pname(p), FL_MID, pp[sel ? G_ACID : G_DARK], PT(19, AC, other ? 9 : 17));
    if (other)
        pnum(10, y + 13, (ws.blink ? nextpat(p) : seq.ppat[p]) + 1, FL_BOLD, pp[sel ? G_BONE : G_RED], PT(18, AC, 0));
    if (!on) {                                                        /* sewn shut */
        pr(22, y + 12, 96, 2, pp[G_DARK]);
        pr(21, y + 10, 2, 3, pp[G_DARK]);
        pr(117, y + 10, 2, 3, pp[G_DARK]);
        pr(24, y + 15, 92, 1, pp[G_SD]);
        for (i = 0; i < 16; i++) {
            pr(25 + i * 6, y + 8, 1, 10, pp[pend(p) ? G_ACID : G_DARK]);
            pr(24 + i * 6, y + 7, 1, 1, pp[G_SD]);
            pr(26 + i * 6, y + 18, 1, 1, pp[G_SD]);
        }
        return;
    }
    pslab(20, y + 1, 99, b - y + 2, pp[G_GD], 2);
    pslab(20, y + 1, 99, 2, lip, 1);
    pslab(20, b + 1, 99, 2, lip, 1);
    pr(22, y + 3, 96, b - y - 2, pp[G_DARK]);
    pr(22, y + 3, 96, 2, pp[G_GUM]);
    pr(22, b - 1, 96, 2, pp[G_GUM]);
    if (!bass) {
        for (i = 0; i < 16; i++) {
            const int s = bar + i, m = drum_mix(p, s), w = s == now, h = m & 1 ? 11 : m & 6 ? 7 : m & 8 ? 4 : 0;
            gr_tooth(23 + i * 6, b - 1, 5, w ? 5 : 2, 0, w ? 0 : 3);
            gr_tooth(23 + i * 6, y + 5, 5, h, 1, w ? 2 : (m & 16) && h > 4 ? 1 : 0);
        }
        return;
    }
    {
        const bpart_t *bp = &pat_of(p)->bass[p - NKIT];
        int lo, k, h = 0, h0, was = 0;
        const int span = line_span(bp, &lo, 40, 12);
        for (i = 0; i < 16; i++) {
            const int in = bar + i < bp->len, w = bar + i == now;
            if (in)
                gr_tooth(23 + i * 6, y + 5, 5, w ? 3 : 1, 1, w ? 0 : 3);
            else
                pr(23 + i * 6, b - 1, 5, 2, pp[G_GD]);
        }
        for (k = 0; k < 2; k++, was = 0)
            for (i = 0; i < 16; i++) {
                const int s = bar + i, x = 23 + i * 6, on1 = s < bp->len && bstep_gate(&bp->step[s]) == G_NOTE;
                int n;
                h0 = h;
                h = on1 ? 4 + ((held_note_of(bp, s) - lo) * 16 + span) / (2 * span) : 0;
                if (k) {                                              /* the braces: the wire is the slide */
                    for (n = 0; n < 7 && was && on1; n++)
                        pr(x - 4 + n, b - h0 + (h0 - h) * n / 6, 1, 2, pp[G_STEEL]);
                    was = on1 && (bp->step[s].flags & BS_SLIDE);
                } else if (on1) {
                    n = bass_note_len(bp, s);
                    gr_tooth(x, b - 1, (n < 16 - i ? n : 16 - i) * 6 - 1, h, 0, now >= s && now < s + n ? 2 : (bp->step[s].flags & BS_ACCENT) ? 1 : 0);
                }
            }
    }
}
static void gr_live(void)
{
    int i;
    gr_top();
    for (i = 0; i < NPARTS; i++)
        gr_grin(ORDER[i], 20 + i * 25);
}
/* above: a spectrogram, painted as it plays. Leave it running and somebody looks back. Below: the live curve with its highest marks */
static uint8_t gr_sg[112][21] X0X_POOL;                               /* 4 bits a dot, a column after the other */
static int32_t gr_at X0X_POOL;                                        /* the column painted last */
static float gr_ghost(int i, int j)                                   /* the grin that hides in it, at column i of 112, row j of 42 */
{
    const float x = (float)(i - 56) / 34.0f, y = (float)(j - 21) / 20.0f, d = x * x + y * y, e = (fm_fabsf(x) - 0.36f) * 1.3f, f = (y + 0.32f) * 1.7f, g = e * e + f * f;
    const float m = y - 0.34f - (1.0f - x * x * 1.929f) * 0.16f + 0.05f;
    if (d > 1.0f || g < 0.017f)
        return 0.0f;
    if (g < 0.09f)
        return 1.0f;
    if (fm_fabsf(x) < 0.72f && fm_fabsf(m) < 0.24f)
        return fm_fabsf(m) < 0.03f || i % 6 == 0 ? 0.0f : 1.0f;
    return d > 0.884f ? 0.8f : 0.22f;
}
static float gr_sp(float q) { return specq((int)(q * 119.0f), 120, 0); }
/* the curve and MAX by themselves, rows 65 to 105: a page's second layer (walnut_px.c) */
static void gr_curve(void)
{
    uint32_t key = 0;
    int i, p = 0;
    wb[0] = 8;
    wb[1] = 130;
    wb[2] = 232;
    wb[3] = 212;
    if (w_paint)
        r_rect(8, 130, 224, 82, pp[G_DARK]);
    for (i = 0; i < SPG_W; i++)
        key = wh(key, spx_c[i]);
    pcurve(65, 40, gr_sp, key, pp[G_RED], 1);
    for (i = 0; i < 112; i++) {
        int y;
        if (pmiss(4 + i, 2))
            continue;
        y = ri(104.0f - specq(i, 112, 1) * 38.0f);
        p = i ? p : y;
        pr(4 + i, y < p ? y : p, 1, (y < p ? p - y : y - p) + 1, pp[G_ACID]);
        p = y;
    }
}
static void gr_spec(void)
{
    const int pos = (int)(p_cnt * 3.5f);
    const float see = clamp1((p_cnt - 6.0f) / 40.0f);
    int i, j, k;
    gr_top();
    pr(0, 20, 120, 100, pp[G_DARK]);
    if (!w_paint && seq.playing) {
        int c = pos < gr_at ? 0 : gr_at;
        for (c = c < pos - 7 ? pos - 7 : c; c <= pos; c++)
            for (j = 0; j < 42; j++) {
                const int x = c % 112;
                const float q = specq(41 - j, 42, 0) * (0.9f - see * 0.35f) + see * gr_ghost(x, j) * 0.62f + phash(c, j) * 0.16f;
                const int v = q > 0.93f ? 7 : (int)(q * 7.5f);
                gr_sg[x][j >> 1] = (uint8_t)(j & 1 ? (gr_sg[x][j >> 1] & 15) | v << 4 : (gr_sg[x][j >> 1] & 0xF0) | v);
            }
        gr_at = pos;
    }
    for (i = 0; i < 112; i += 8) {
        uint32_t h = 0;
        if (pmiss(4 + i, 8))
            continue;
        for (k = i; k < i + 8; k++)
            for (j = 0; j < 21; j++)
                h = wh(h, gr_sg[k][j]);
        if (!psee(4 + i, 21, 8, 42, h))
            continue;
        for (j = 0; j < 42; j++) {
            prun_t r = {0, -1};
            for (k = i; k < i + 8; k++)
                prun(&r, 4 + k, 21 + j, GR_SPEC[gr_sg[k][j >> 1] >> (j & 1) * 4 & 7]);
            prun(&r, 4 + k, 21 + j, -1);
        }
        pdone();
    }
    if (seq.playing)
        pr(4 + pos % 112, 21, 1, 42, pp[G_ACID]);
    w_layer = (uint8_t)w_inner(0);
    gr_curve();
    w_layer = 0;
    for (i = 0; i < NPARTS; i++)
        gr_cap(4 + i * 28, 106, 28, 14, pname(ORDER[i]), vis(ORDER[i]) ? 0 : CAP_OFF);
}

/* the splash. Two eyes open in the dark and find you. A face comes up around them, its mouth opens on a spectrogram, and
 * the name grows from the upper gum like teeth, a letter on every half beat. On the fourth beat it bites. Then the one
 * mouth divides into the four grins of the first screen while the eyes climb to their place at the top. */
static void gr_letters(float t, int dx, int y0)
{
    static const uint8_t X[8] = {6, 21, 36, 51, 66, 81, 96, 106}, G[8] = {7, 4, 2, 0, 1, 3, 5, 7}, AT[8] = {6, 4, 2, 0, 1, 3, 5, 7};
    const float up = 1.0f - ramp(t, 1.94f, 2.1f);
    int i, j;
    (void)G;
    for (i = 0; i < 8; i++) {
        const float a = 0.62f + 0.098f * (float)AT[i], k = ramp(t, a, a + 0.2f);
        const int n = ri(34.0f * back(k) * up), hot = t > 1.44f + 0.02f * (float)i && t < 1.94f, x = X[i] + dx, w = i < 6 ? 13 : 8;
        uint16_t g[34];
        if (k <= 0.0f || n < 1)
            continue;
        pr(x - 1, y0, w + 2, 4, pp[G_GUM]);                           /* a letter is a tooth: it comes out of the gum */
        name_rows(GR_NAME, GR_NAME_AT, i, g);
        for (j = n > 34 ? n - 34 : 0; j < n; j++) {
            const uint32_t m = (uint32_t)g[j + 34 - n] << 1, y = (uint32_t)(y0 + 2 + j);
            prow(x, (int)y + 1, m, 15, pp[G_DARK]);
            prow(x - 1, (int)y, m | m << 1, 16, pp[G_DARK]);
            prow(x - 1, (int)y, m, 16, pp[!hot ? G_BONE : j < n * 11 / 20 ? G_GOLD : G_BONE]);
            prow(x - 1, (int)y, m & ~(m >> 1), 16, pp[G_WHT]);
            prow(x - 1, (int)y, m & ~(m << 1), 16, pp[hot ? G_GOLD2 : G_BONE2]);
        }
    }
}
static void gr_splash(float t)
{
    static const float LX[2] = {34, 86}, HX[2] = {11, 31};
    const float sh = fade(t, 1.44f, 0.3f), light = out3(ramp(t, 0.36f, 0.92f)), away = soft(ramp(t, 1.96f, 2.18f)), mo = soft(ramp(t, 0.42f, 0.7f)), e = soft(ramp(t, 2.06f, 2.62f));
    const float jaw = t < 1.38f ? soft(ramp(t, 0.5f, 0.86f)) : 1.0f - ramp(t, 1.38f, 1.44f) + soft(ramp(t, 1.56f, 1.74f)) * 0.86f * (1.0f - away);
    const int dx = ri(fm_sinf(t * 95.0f) * 3.0f * sh), dy = ri(fm_cosf(t * 80.0f) * 3.0f * sh);
    int i, j, k;
    pr(0, 0, 120, 120, pp[G_DARK]);
    if (light >= 1.0f)
        gr_skin(0, 0, 120, 120);
    else if (light > 0.0f && psee(0, 0, 120, 120, WH2(w_f(light * 60.0f), pp[G_SK]))) {   /* the light finds the face */
        for (j = 0; j < 120; j++) {
            prun_t u = {0, -1};
            for (i = 0; i < 120 && 2 * j + 2 > wy0 && 2 * j < wy1; i++) {
                const float x = (float)(i < 60 ? i - 34 : i - 86), y = (float)(j - 26), d = fm_sqrtf(x * x + y * y) + phash(i >> 1, j >> 1) * 5.0f - light * 128.0f;
                const uint32_t q = d > -12.0f ? 0 : w_noise(i, j);
                prun(&u, i, j, d > 0.0f ? -1 : pp[d > -12.0f || q > 0xFC28F5C2u ? G_SD : q < 0x03126E98u ? G_SL : G_SK]);
            }
            prun(&u, i, j, -1);
        }
        pdone();
    }
    if (mo > 0.0f && t < 2.2f) {                                      /* the mouth */
        const int nr = ri(18.0f * soft(ramp(t, 2.0f, 2.18f))), x1 = ri(mlerp(60, 2, out3(mo))), x0 = x1 + dx + nr, w = 120 - 2 * x1 - nr;
        const float least = t > 1.8f ? mlerp(13, 3, ramp(t, 1.96f, 2.18f)) : 13.0f, H = mo * mlerp(least, 66, fm_maxf(jaw, t > 1.3f && t < 1.8f ? 0.5f : 0.0f));
        const int y0 = ri(mlerp(48, 66, soft(ramp(t, 1.96f, 2.2f)))) + dy, h = ri(H) < 3 ? 3 : ri(H);
        const float lo = ramp(t, 0.66f, 1.0f) * (1.0f - ramp(t, 1.94f, 2.1f));
        pslab(x0 - 1, y0 - 3, w + 2, h + 6, pp[G_GD], 3);
        pslab(x0, y0 - 2, w, h + 4, pp[G_GUM], 3);
        pr(x0 + 2, y0 + 2, w - 4, h > 5 ? h - 4 : 1, pp[G_DARK]);
        if (h > 14 && psee(x0 + 3, y0 + 3, w - 6, h - 6, w_f(t * 16.0f))) {   /* what is in there: sound */
            const int f = (int)(t * 25.0f);
            pclip(x0 + 3, y0 + 3, w - 6, h - 6);
            for (i = 0; i < 60; i++) {
                const float a = 17.0f + fm_sinf((float)i * 0.16f + t * 5.0f) * 9.0f, b = 26.0f - fm_sinf((float)i * 0.31f - t * 7.0f) * 5.0f;
                for (j = 0; 2 * j < h - 6 && j < 34; j++) {
                    const float s = bell(((float)j - a) * 0.2132f) + 0.7f * bell(((float)j - b) * 0.378f);
                    k = (int)(s * 5.0f + phash(i + f, j) * 2.0f);
                    k = (k > 6 ? 6 : k) - (sh <= 0.0f);
                    if (k > 0)
                        pr(i * 2, y0 + 3 + j * 2, 2, 2, GR_SPEC[k]);
                }
            }
            pnoclip();
            pdone();
        }
        pclip(x0 + 1, y0, w - 2, h);
        gr_letters(t, dx, y0);
        for (i = 0; i < 9; i++)
            gr_tooth(x0 + 3 + i * 13, y0 + h - 1, 12, ri((float)(13 + i * 5 % 4) * lo), 0, i == 6 ? 1 : i == 2 ? 3 : 0);
        pnoclip();
        pr(x0 + 2, y0 + h - 2, w - 4, 2, pp[G_GUM]);
    }
    for (i = 0; i < 4 && t >= 2.18f; i++) {                           /* the shut mouth becomes four, and each of them opens; the names come in from the side */
        const float f = (float)i, c = mlerp(68, (float)(32 + i * 25), soft(ramp(t, 2.18f, 2.62f)));
        const int hh = ri(25.0f * out3(ramp(t, 2.24f + 0.04f * f, 2.76f + 0.04f * f))), h = hh < 5 ? 5 : hh, y = ri(c - (float)h * 0.5f);
        const int nm = ri(20.0f * (1.0f - out3(ramp(t, 2.5f + 0.05f * f, 2.8f + 0.05f * f))));
        for (k = 0; k < 4; k++) {
            const int foot = k & 1, side = k >> 1;
            pclip(side ? 0 : 20, foot ? y + (h >> 1) : y, side ? 20 - nm : 100, foot ? h - (h >> 1) : h >> 1);
            p_ox = side ? -nm : 0;
            p_oy = foot ? y + h - 25 : y;
            if (p_y1 > p_y0 && p_x1 > p_x0)
                gr_grin(ORDER[i], 0);
        }
        p_ox = p_oy = 0;
        pnoclip();
    }
    p_oy = ri(-20.0f + 20.0f * out3(ramp(t, 2.4f, 2.8f)));           /* the header, then the eyes over everything */
    if (p_oy > -20) {
        pclip(48, 0, 72, 20 + p_oy);
        gr_top();
        pnoclip();
    }
    p_oy = 0;
    if (t > 0.08f) {
        const float shut = t < 0.3f ? 1.0f - clamp1(back(ramp(t, 0.1f, 0.3f))) : fm_fabsf(t - 0.42f) < 0.03f ? 0.8f : sh > 0.3f ? 0.12f * e : 0.12f;
        const float look = t < 0.56f ? mlerp(-0.9f, 0.9f, soft(ramp(t, 0.36f, 0.5f))) : mlerp(0.9f, 0, soft(ramp(t, 0.56f, 0.68f)));
        const float down = soft(ramp(t, 0.62f, 0.74f)) * 0.8f * (1.0f - e), r = mlerp(18.0f + sh * 3.0f, 8, e), y = mlerp(25, 10, e) + (float)dy * 0.6f;
        for (i = 0; i < 2 && shut < 0.97f; i++) {
            const float x = mlerp(LX[i], HX[i], e) + (float)dx * 0.6f;
            if (light <= 0.0f)                                        /* (no lids to be seen in the dark) */
                pclip(0, ri(y - r * (1.0f - shut)), 120, ri(2.0f * r * (1.0f - shut)) + 1);
            gr_eye(x, y, r, look, down, light <= 0.0f ? 0.0f : shut, 0.0f, pp[sh > 0.2f ? G_RED : G_ACID]);
            pnoclip();
        }
    }
    if (t >= 2.995f)
        gr_live();
}
static const skin_t SKIN_GR = {GR_MAP, GR_TITLES, GR_VALUES, gr_pal, gr_knob, gr_big, gr_cap, gr_hit, gr_ground, gr_step, gr_roll, gr_cell, gr_slide, gr_note,
                               gr_pitch, gr_pattern, gr_avatar, gr_scenes, gr_channel, gr_squeeze, gr_swatch, gr_poster, gr_live, gr_spec, gr_splash};
