/* SPDX-License-Identifier: GPL-3.0-only */
/* SECOND SUMMER: acid house, 1988. One huge smiley is the groove: its eyes are the two 303s, its grin is the two drum
 * machines. Included after pixel.c (ui.c); the drawings: ui/pixel-faces/proposals/sm.js. */
enum { S_INK, S_YEL, S_SHD, S_WHT, S_HEAT, S_A, S_B, S_D3 };          /* A, B, D3: the flyer's paper, its second and its third ink */
static const uint16_t SM_INK[5] = {W565(0x120A18), W565(0xFFE500), W565(0xFFA300), 0xFFFF, W565(0xFF3B1F)};
static const uint8_t SM_MAP[NCOL] = {S_A, S_WHT, S_INK, S_INK, S_INK, S_INK, S_YEL, S_INK, S_WHT, S_YEL, S_INK, S_B, S_A, S_D3, S_INK, S_WHT, S_INK, S_YEL, S_B,
                                     S_WHT, S_YEL, S_D3, S_WHT, S_YEL, S_D3, S_YEL, S_D3, S_WHT, S_HEAT};
static const uint8_t SM_VALUES[] = {F_S26, F_S16, F_N13, F_FAT, F_BOLD, F_MID, F_NAR, F_END}, SM_TITLES[] = {F_SM1, F_SM2, F_BOLD, F_MID, F_NAR, F_END},
                     SM_DIG[] = {F_S14B, F_S14, F_S14L, F_BOLD, F_NAR, F_END}, SM_BIGNUM[] = {F_S24, F_S22, F_S16, F_END}, SM_FAT[] = {F_FAT, F_END};
#define SM_X 60                                                       /* the big face */
#define SM_Y 65
#define SM_R 52

static void sm_pal(int hue, int flip)
{
    int i;
    (void)flip;
    for (i = 0; i < 8; i++)
        pp[i] = i < 5 ? SM_INK[i] : SM_PAPER[hue][i - 5];
}
static void poval(float x, float y, float rx, float ry, uint16_t c)
{
    const int R = (int)fm_floorf(-ry), n = (int)ry;
    int j;
    for (j = R; j <= n; j++) {
        const float q = (float)j / (ry + 0.4f), z = 1.0f - q * q, w = z > 0.0f ? (float)ri(rx * fm_sqrtf(z) * 2.0f) * 0.5f : 0.0f;
        if (w > 0.0f)
            pr(ri(x - w), ri(y + (float)j), (int)(w * 2.0f), 1, c);
    }
}
static void sm_eyes(float x, float y, float e, float rx, float ry)
{
    poval(x - e, y, rx, ry, pp[S_INK]);
    poval(x + e, y, rx, ry, pp[S_INK]);
}
/* a smiley of any size. q: how happy; off: crossed out */
static void sm_face(int x, int y, int r, float q, int off, int look, uint16_t c)
{
    const int32_t mood = (int32_t)w_f(q * 4.0f);                      /* drawn in the steps it is looked at in, or some of the last mouth stays */
    const float X = (float)x, Y = (float)y, R = (float)r, d = R * 0.5f * (q = (float)mood / 64.0f), y0 = Y + R * 0.22f;
    const int w = ri(R * 0.6f), t = r < 12 ? 1 : ri(R * 0.13f), e = ri(R * 0.33f), ey = ri(Y - R * 0.27f);
    int i;
    if (!psee(x - r - 1, y - r - 1, 2 * r + 2, 2 * r + 2, WH4((uint32_t)mood, off, look, c)))
        return;
    pdisc(X, Y, R + 1.0f, pp[S_INK]);
    pdisc(X, Y, R, c);
    if (c == pp[S_YEL])
        parc(x, y, R, R - 1.4f, 1.885f, 3.77f, pp[S_SHD]);
    if (off)
        for (i = -2; i <= 2; i++) {
            pr(x - e + i - 1, ey + i, 1, 1, pp[S_INK]);
            pr(x - e + i - 1, ey - i, 1, 1, pp[S_INK]);
            pr(x + e + i - 1, ey + i, 1, 1, pp[S_INK]);
            pr(x + e + i - 1, ey - i, 1, 1, pp[S_INK]);
        }
    else
        sm_eyes(X + (float)look, Y - R * 0.27f, R * 0.33f, fm_maxf(0.8f, R * 0.11f), fm_maxf(1.0f, R * 0.24f));
    for (i = -w; i < w; i++) {
        const float z = ((float)i + 0.5f) / (float)w, u = d * (1.0f - z * z);
        const int a = ri(y0 + u), b = q > 0.6f ? ri(y0 + u * 0.35f) : a;
        pr(x + i, b, 1, a - b + t, pp[S_INK]);
    }
    pdone();
}
static void sm_dot(int x, int y, uint16_t c, int sad)                 /* the smallest one, 7 x 7 */
{
    static const uint8_t F[2][7] = {{0, 20, 20, 0, 34, 28, 0}, {0, 0, 20, 0, 28, 0, 0}};
    pslab(x, y, 7, 7, c, 1);
    pbits(x, y, F[sad], 7, 7, pp[S_INK]);
}
/* the paper: rays round (cx, cy), as far as the box; r: only so near (0: all) */
static void sm_rays(int x, int y, int w, int h, uint16_t a, uint16_t b, int n, float cx, float cy, float tw, float r, float ring)
{
    int i, j;
    if (!psee(x, y, w, h, wh(WH4(a, b, n, w_f(tw * 256.0f)), WH4(w_f(cx), w_f(cy), w_f(r), w_f(ring * 16.0f)))))
        return;
    for (j = y; j < y + h; j++) {
        const float dy = (float)j + 0.5f - cy;
        prun_t u = {0, -1};
        if (2 * j + 2 <= wy0 || 2 * j >= wy1)
            continue;
        for (i = x; i < x + w; i++) {
            const float dx = (float)i + 0.5f - cx, dd = dx * dx + dy * dy;
            int32_t c = -1;
            int edge = 0;
            if (2 * i + 2 <= wx0 || 2 * i >= wx1 || (r < 0.0f && dd < r * r) || (r > 0.0f && dd > (r + 4.0f) * (r + 4.0f))) {   /* (r under 0: a face covers it) */
                prun(&u, i, j, c);
                continue;
            }
            if (r > 0.0f)
                edge = dd > r * r || (ring > 0.0f && fm_fabsf(fm_sqrtf(dd) - (1.0f - ring) * 110.0f - 26.0f) < 5.0f * ring + 1.0f);
            if (edge)
                c = pp[S_D3];
            else
                c = (int)((turns(dy, dx) + tw + 1.0f) * (float)(2 * n)) & 1 ? a : b;
            prun(&u, i, j, c);
        }
        prun(&u, i, j, -1);
    }
    pdone();
}
static void sm_knob(int x, int y, int r, float q)                     /* a face that fills up with yellow and cheers up */
{
    const int big = r > 8 ? r + 1 : r, w = ri((float)big * 0.55f), Y = ri((float)(y + big) - q * 2.0f * (float)big);
    const float R = (float)big, k = (q - 0.35f) * R * 0.75f;
    int i;
    if (!psee(x - big - 1, y - big - 1, 2 * big + 2, 2 * big + 2, w_f(q * 60.0f)))
        return;
    r = big;
    pdisc((float)x, (float)y, R + 1.0f, pp[S_INK]);
    pdisc((float)x, (float)y, R, W565(0xCFC9DA));
    pclip(x - r - 1, Y, 2 * r + 3, y + r - Y + 1);
    pdisc((float)x, (float)y, R, pp[S_YEL]);
    if (q > 0.02f && q < 0.98f) {
        pclip(x - r, Y, 2 * r, 1);
        pdisc((float)x, (float)y, R - 1.0f, pp[S_SHD]);
    }
    pnoclip();
    sm_eyes((float)x, (float)y - R * 0.25f, (float)ri(R * 0.33f), r > 9 ? 1.0f : 0.6f, R * 0.25f);
    for (i = -w; i < w; i++) {
        const float z = ((float)i + 0.5f) / (float)w;
        pr(x + i, ri((float)y + R * 0.42f + k * (0.5f - z * z)), 1, r > 12 ? 3 : 2, pp[S_INK]);
    }
    pdone();
}
static void sm_big(float q) { sm_knob(20, 38, 16, q); }
static void sm_cap(int x, int y, int w, int h, const char *t, int st)
{
    pslab(x, y, w - 1, h, pp[S_INK], 2);
    pslab(x + 1, y + 1, w - 3, h - 3, pp[st & CAP_LIT ? S_YEL : st & CAP_OFF ? S_B : S_WHT], 1);
    captext(x, y, w - 1, h - 2, t, st & CAP_BIG, pp[st & CAP_OFF ? S_A : S_INK]);
}
static void sm_hit(int x, int y, int w, int h, int now)
{
    if (h < 1)
        return;
    pr(x, y - h, w - 1, h, pp[now ? S_YEL : S_D3]);
    if (h > 9 && w > 6) {
        pr(x + 1, y - h + 2, 1, 2, pp[S_INK]);
        pr(x + 4, y - h + 2, 1, 2, pp[S_INK]);
        pr(x + 1, y - h + 6, 4, 1, pp[S_INK]);
    } else
        pr(x, y - h, w - 1, 1, pp[S_WHT]);
}
static void sm_ground(void)
{
    pr(0, 60, 120, 60, pp[S_A]);
    pr(0, 115, 120, 5, pp[S_B]);
}
static void sm_step(int x, const wst_t *e, int i)                     /* every hit is a balloon; the harder, the higher */
{
    const int Y = 118, top = Y - 8 - ri(30.0f * (0.15f + 0.85f * (float)e->vel / 127.0f)), n = rat_n(e->rat);
    int k;
    if (!e->in)
        return;
    pr(x + 1, Y - 3, 4, 2, pp[e->play ? S_WHT : i & 3 ? S_INK : S_YEL]);
    if (e->play)
        pr(x + 2, 75, 2, 39, pp[S_WHT]);
    if (!e->on)
        return;
    pr(x + 2, top + 6, 1, Y - 9 - top, pp[S_INK]);
    for (k = (n < 4 ? n : 4) - 1; k >= 0; k--) {
        pdisc((float)(x + 3), (float)(top + k * 5 + 3), 4.0f, pp[S_INK]);
        sm_dot(x - 1, top + k * 5, pp[e->play ? S_WHT : e->acc ? S_HEAT : e->cond ? S_A : S_YEL], e->cond);
    }
    if (e->lock)
        pr(x + 1, Y - 7, 4, 3, pp[S_D3]);
}
static void sm_roll(int y, int h) { pr(0, y, 120, h, pp[S_B]); }
static void sm_cell(int x, int y, int h, int i, int in, int now)
{
    pr(x, y, 6, h, pp[now ? S_A : in ? S_B : S_INK]);
    pr(x, y + h - 3, 6, 2, pp[!in ? S_INK : i & 3 ? S_A : S_YEL]);
    if (!(i & 3) && !now)
        pr(x, y, 1, h - 4, pp[S_A]);
}
static void sm_slide(int x, int y0, int y1)                           /* an acid worm */
{
    int i, z;
    for (z = 0; z < 3; z++)
        for (i = 0; i < 15; i++) {
            const int w = 7 - 2 * z;
            pr(ri((float)x + (float)i * 0.5f - (float)w * 0.5f), ri(mlerp((float)y0, (float)y1, soft((float)i / 14.0f)) - (float)w * 0.5f), w, w,
               pp[z == 0 ? S_INK : z == 1 ? S_SHD : S_YEL]);
        }
}
static void sm_note(int x, int y, int w, int acc, int hot, int top, int h)
{
    const uint16_t c = pp[acc ? S_HEAT : hot ? S_WHT : S_YEL];
    (void)top;
    (void)h;
    if (w > 7) {
        pslab(x + 2, y - 3, w - 1, 7, pp[S_INK], 2);
        pslab(x + 2, y - 2, w - 2, 5, c, 1);
    }
    pdisc((float)(x + 3), (float)y, 5.0f, pp[S_INK]);
    sm_dot(x - 1, y - 3, c, 0);
}
static void sm_pitch(int n, int sl, int acc)                          /* two eyes: high notes open them wide */
{
    const float q = clamp1((float)(n - 12) / 48.0f), r = 5.0f + q * 19.0f;
    int s;
    pr(4, 62, 71, 56, pp[S_B]);
    pslab(4, 62, 71, 56, pp[S_INK], 2);
    pslab(5, 63, 69, 54, pp[S_B], 2);
    for (s = 26; s < 54; s += 27) {
        poval((float)s, 90.0f, 11.0f, 25.0f, pp[S_INK]);
        poval((float)s, 90.0f, 10.0f, 24.0f, pp[S_WHT]);
        poval((float)s, 90.0f + (24.0f - r) * (1.0f - 2.0f * q) * 0.5f, 6.0f, r, pp[S_INK]);
        if (acc)
            pr(s + 1, 82, 3, 5, pp[S_YEL]);
    }
    if (sl) {                                                         /* a tear */
        pr(25, 106, 3, 11, pp[S_D3]);
        pr(52, 104, 3, 13, pp[S_D3]);
    }
}
static void sm_pattern(int n, int lit)
{
    const uint16_t *p = SM_PAPER[(hue_of(p_was) + 1 + n) % 5];
    pframe(4, 23, 54, 46, pp[S_INK]);
    sm_rays(5, 24, 52, 44, p[0], p[1], 5 + n % 7, 31.0f, 46.0f, (float)n * 0.07f - (float)(int)((float)n * 0.07f), 0.0f, 0.0f);
    pdisc(31.0f, 46.0f, 21.0f, pp[S_INK]);
    pdisc(31.0f, 46.0f, 20.0f, pp[lit ? S_YEL : S_SHD]);
    pnum(32, 23, n + 1, SM_BIGNUM, pp[S_INK], PT(34, AC, 46));
}
static void sm_avatar(int p, int x, int y) { sm_face(x, y, 6, vis(p) ? 0.55f + lev(p) * 0.4f : 0.0f, !vis(p), 0, pp[vis(p) ? S_YEL : S_B]); }
static void sm_scenes(float q)
{
    int i;
    for (i = 0; i < 2; i++) {
        const float k = i ? q : 1.0f - q;
        sm_face(i ? 89 : 31, 45, 20, k, 0, i ? -1 : 1, pp[k > 0.5f ? S_YEL : k > 0.2f ? S_SHD : S_B]);
        pt(i ? 113 : 7, 22, i ? "B" : "A", SM_FAT, pp[S_INK], PT(14, AC, 0));
    }
}
static void sm_channel(int p, int x, float q, const char *t)          /* balloons */
{
    const float l = lev(p);
    const int y = ri(92.0f - q * 58.0f), h = ri(80.0f * l), on = vis(p);
    int i;
    if (t) {
        sm_knob(x + 13, 46, 11, q);
        pt(x + 13, 66, t, FL_BOLD, pp[S_INK], PT(27, AC, 0));
        for (i = 0; i < 6; i++)
            pr(x + 2 + i * 4, 84, 3, 12, pp[l * 6.0f > (float)i + 0.3f ? S_YEL : S_B]);
        return;
    }
    pr(x + 12, y + 8, 2, 98 - y, pp[S_INK]);
    pr(x + 3, 24, 3, 80, pp[S_INK]);
    pr(x + 3, 104 - h, 3, h, pp[l > 0.85f ? S_HEAT : S_YEL]);
    sm_face(x + 15, y, 10, 0.35f + l * 0.65f, !on, 0, pp[on ? S_YEL : S_B]);
}
static void sm_squeeze(float g)                                       /* the compressor sits on the smiley */
{
    const int h = ri(23.0f - g * 13.0f), w = ri(23.0f + g * 17.0f), y = 113 - h, m = ri((float)w * 0.55f);
    int i;
    pslab(4, 62, 97, 56, pp[S_INK], 2);
    pslab(5, 63, 95, 54, pp[S_B], 2);
    pr(12, 113, 81, 3, pp[S_INK]);
    pr(12, y - h - 5, 81, 4, pp[S_WHT]);
    pr(50, 63, 5, y - h - 68, pp[S_WHT]);
    poval(52.0f, (float)y, (float)(w + 1), (float)(h + 1), pp[S_INK]);
    poval(52.0f, (float)y, (float)w, (float)h, pp[S_YEL]);
    sm_eyes(52.0f, (float)y - (float)h * 0.25f, (float)w * 0.34f, 2.0f, fm_maxf(1.5f, (float)h * 0.25f));
    for (i = -m; i < m; i++) {
        const float z = (float)i / (float)m;
        pr(52 + i, ri((float)y + (float)h * (0.2f + 0.4f * (1.0f - z * z))), 1, 3, pp[S_INK]);
    }
}
static void sm_swatch(int i, int x, int y, int w, int h)
{
    pr(x, y, w, h - 12, SM_PAPER[i][0]);
    pr(x, y + h - 12, w, 6, SM_PAPER[i][1]);
    pr(x, y + h - 6, w, 6, SM_PAPER[i][2]);
}
static void sm_poster(void) { sm_face(60, 45, 13, 0.9f, 0, 0, pp[S_YEL]); }

/* the big face at any size */
static void sm_body(float x, float y, float r)
{
    const float k = r * (1.0f / SM_R);
    int j;
    pdisc(x, y, r + 2.0f, pp[S_INK]);
    pdisc(x, y, r, pp[S_SHD]);
    for (j = (int)(y - r); j <= (int)(y + r); j++) {                  /* lit from the top left */
        const float w = hw(r, (float)j + 0.5f - y), z = hw(r + 3.0f * k, (float)j + 0.5f - y + 7.0f * k);
        pspan(j, x - w, fm_minf(x + w, x - 7.0f * k + z), pp[S_YEL]);
    }
    if (r > 16.0f) {
        pr(ri(x - 36.0f * k), ri(y - 26.0f * k), ri(4.0f * k), ri(7.0f * k), pp[S_WHT]);
        pr(ri(x - 33.0f * k), ri(y - 32.0f * k), ri(4.0f * k), ri(5.0f * k), pp[S_WHT]);
    }
}
/* m: 0 a line, 1 the grin of the first screen, 2 wide open; pump: a kick makes it thicker */
static void sm_mouth(float x, float y, float r, float m, float pump)
{
    const float k = r * (1.0f / SM_R), wd = clamp1(m - 1.0f), ro = 42.0f * k, in = mlerp(37, 21, fm_minf(1.0f, m)) * k, cy = y + 3.0f * k;
    const float c = mlerp((ro + in) * 0.5f, ro - 3.0f * k, wd), rr = fm_minf(fm_maxf(1.0f, (ro - in) * 0.5f - 0.5f), mlerp(10, 3, wd) * k);
    int j;
    for (j = (int)cy; j < (int)(cy + 46.0f * k); j++) {
        const float d = (float)j + 0.5f - cy, w = d * (1.0f / 0.97f), a = hw(ro, w), b = hw(in - pump, w / fm_maxf(0.01f, 1.0f - wd));
        const float z = m > 1.15f ? fm_minf(a, hw(20.0f * k * (m - 0.6f), (d - 34.0f * k) * 1.25f)) : 0.0f;
        if (w < 0.0f)
            continue;
        pspan(j, x - a, x - b, pp[S_INK]);
        pspan(j, x + b, x + a, pp[S_INK]);
        if (z > b) {                                                  /* the tongue */
            pspan(j, x - z, x - b, pp[S_HEAT]);
            pspan(j, x + b, x + z, pp[S_HEAT]);
        }
    }
    pdisc(x - c, cy, rr, pp[S_INK]);
    pdisc(x + c, cy, rr, pp[S_INK]);
}
static void sm_smile(float x, float y, float r, float e, float m, float look)   /* e: how open its eyes are */
{
    const float k = r * (1.0f / SM_R), ry = fm_maxf(1.2f * k + 0.6f, 12.0f * k * e), Y = y - 16.0f * k;
    int j;
    sm_body(x, y, r);
    sm_eyes(x + look, Y, 19.0f * k, 7.0f * k, ry);
    for (j = -1; j < 2 && e > 0.5f && r > 20.0f; j += 2)
        pr(ri(x + (float)j * 19.0f * k + look + k), ri(Y - ry * 0.55f), ri(3.0f * k), ri(ry * 0.4f), pp[S_WHT]);
    sm_mouth(x, y, r, m, 0.0f);
}
static uint8_t sm_ry[2] X0X_POOL;                                     /* how open the eyes are */
/* the steps in the grin: outer row 909, inner row 808, left to right = steps 1 to 16. from: only so far (the splash) */
static void sm_teeth(float from)
{
    int p, i;
    for (p = 0; p < NKIT; p++) {
        const int now = ws.dstep[p], bar = now < NSTEPS ? now & ~15 : 0, on = vis(p);
        const float r = p ? 26.5f : 36.5f, z = p ? 2.5f : 3.6f;
        for (i = 0; i < 16; i++) {
            const float a = 0.94f - 0.88f * ((float)i + 0.5f) / 16.0f, x = SM_X + fm_cosf(3.1416f * a) * r, y = SM_Y + 3 + fm_sinf(3.1416f * a) * r * 0.97f;
            const int m = drum_mix(p, bar + i), w = bar + i == now, k = m & 1 ? S_HEAT : m & 6 ? S_YEL : m & 8 ? S_D3 : 0;
            if (a < from)
                break;
            if (w && on)
                pdisc(x, y, z + (p ? 0.5f : 1.0f), pp[S_WHT]);
            if (k)
                pdisc(x, y, k == S_D3 ? z - 1.0f : z, pp[!on ? S_B : w ? k == S_HEAT ? S_HEAT : S_SHD : k]);
            else if (!w)
                pr(ri(x) - 1, ri(y) - 1, 2, 2, on ? W565(0x5A4A66) : pp[S_B]);
        }
    }
}
static void sm_brow(int x, int up)
{
    int i;
    for (i = -8; i <= 8; i++)
        pr(x + i, ri((float)(SM_Y - 38 - up) + (float)(i * i) / 22.0f), 1, 3, pp[S_INK]);
}
static void sm_groove(void)
{
    const int f = filterv();
    const float lp = f < 62 ? (float)(62 - f) / 62.0f : 0.0f, hp = f > 66 ? (float)(f - 66) / 61.0f : 0.0f;
    int i, b;
    sm_body(SM_X, SM_Y, SM_R);
    if ((lp > 0.0f || hp > 0.0f) && psee(SM_X - SM_R, SM_Y - SM_R, 2 * SM_R, 2 * SM_R, (uint32_t)f)) {   /* the filter drains the yellow, from the top or from the bottom */
        for (i = SM_X - SM_R; i < SM_X + SM_R; i++) {
            const float h = hw(SM_R, (float)(i - SM_X) + 0.5f), d = phash(i >> 2, 9) * 9.0f;
            const int y0 = ri(SM_Y - h), y1 = ri(SM_Y + h);
            int t = ri(SM_Y - SM_R + lp * SM_R * 1.5f + d);
            if (lp > 0.0f)
                pr(i, y0, 1, (t < y1 ? t : y1) - y0, pp[S_B]);
            t = ri(SM_Y + SM_R - hp * SM_R * 1.5f - d);
            t = t > y0 ? t : y0;
            if (hp > 0.0f)
                pr(i, t, 1, y1 - t, pp[S_B]);
        }
        pdone();
    }
    for (b = 0; b < NBASS; b++) {                                     /* eyes: open while a note sounds, tall when it is high, a tear for a slide */
        const int p = PART_303A + b, x = SM_X + (b ? 19 : -19), y = SM_Y - 16, s = ws.step[TRK_BASS0 + b], n = ws.note[b];
        const int fl = s < NSTEPS ? pat_of(p)->bass[b].step[s].flags : 0;
        if (part_soloed(p)) {
            pr(x, y - 23, 1, 5, pp[S_INK]);
            pr(x - 2, y - 21, 5, 1, pp[S_INK]);
        }
        if (p == ui.part)
            sm_brow(x, 0);
        if (!vis(p)) {
            for (i = -6; i <= 6; i++) {
                pr(x + i - 1, y + i, 3, 2, pp[S_INK]);
                pr(x + i - 1, y - i, 3, 2, pp[S_INK]);
            }
        } else {
            const float to = n >= 0 ? 6.0f + clamp1((float)(n - 16) / 28.0f) * 12.0f : seq.playing ? 2.5f : 12.0f;
            float ry;
            if (!w_paint && p_ease)
                sm_ry[b] = (uint8_t)((sm_ry[b] + 2 * (int)(to * 10.0f)) / 3);
            ry = seq.playing ? (float)sm_ry[b] * 0.1f : to;
            if (n >= 0 && (fl & BS_SLIDE)) {
                pr(x - 2, y + 4, 5, 17, pp[S_INK]);
                pr(x - 1, y + 4, 3, 16, pp[S_D3]);
            }
            poval((float)x, (float)y, 7.0f, ry, pp[S_INK]);
            if (ry > 5.0f)
                pr(x + 1, ri((float)y - ry * 0.55f), 3, ri(ry * 0.4f), pp[n >= 0 && (fl & BS_ACCENT) ? S_HEAT : S_WHT]);
        }
        if (pend(p))
            pr(x - 7, y - 1, 14, 3, pp[S_D3]);
    }
}
static void sm_corners(void)
{
    int i;
    pslab(0, 0, 25, 19, pp[S_INK], 1);
    pnum(12, 1, nextpat(ui.part) + 1, SM_DIG, pp[patlit(ui.part) ? S_YEL : S_B], PT(22, AC, 17));
    pslab(92, 0, 28, 19, pp[S_INK], 1);
    pnum(118, 1, (int)(seq.bpm + 0.5f), SM_DIG + 2, pp[seq.playing ? S_WHT : S_D3], PT(26, AR, 17));
    pslab(0, 107, 25, 13, pp[S_INK], 1);
    pt(12, 107, eng_fill ? "FILL" : pname(ui.part), FL_BOLD, pp[eng_fill ? S_D3 : S_YEL], PT(23, AC, 13));
    pslab(101, 107, 19, 13, pp[S_INK], 1);
    if (ui.rec)
        pdisc(110.0f, 113.0f, 4.0f, pp[S_HEAT]);
    else
        for (i = 0; i < 4; i++)
            pr(103 + i * 4, 111, 3, 5, pp[beat4() == i ? S_YEL : S_B]);
}
static void sm_live(void)
{
    sm_rays(0, 0, 120, 120, pp[S_A], pp[S_B], 9, SM_X, SM_Y, seq.playing && ((int)p_cnt >> 4 & 1) ? 1.0f / 18.0f : 0.0f, 1.0f - SM_R, 0.0f);
    sm_groove();
    sm_mouth(SM_X, SM_Y, SM_R, 1.0f, ws.hit[0][0] == 2 ? 2.0f : 0.0f);
    sm_teeth(-1.0f);
    sm_corners();
}
static void sm_spec(void)                                             /* lasers over the crowd */
{
    int i, k;
    pr(0, 0, 120, 100, pp[S_INK]);
    for (i = 0; i < 28; i++) {
        const int x = 4 + i * 4;
        int h;
        if (pmiss(x, 4))
            continue;
        h = ri(specq(i, 28, 0) * 74.0f);
        for (k = 0; k < h; k += 3)
            pr(x, 98 - k, 3, 2, pp[k > 50 ? S_HEAT : k > 28 ? S_YEL : k > 12 ? S_A : S_D3]);
        pr(x, 95 - ri(specq(i, 28, 1) * 74.0f), 3, 1, pp[S_WHT]);
    }
    sm_face(60, 15, 11, 0.4f + (float)ws.mas[0] * (0.6f / 32.0f), 0, 0, pp[S_YEL]);
    pnum(4, 2, nextpat(ui.part) + 1, SM_DIG, pp[S_YEL], PT(24, AL, 17));
    pnum(117, 2, (int)(seq.bpm + 0.5f), SM_DIG + 1, pp[S_WHT], PT(40, AR, 17));
    pr(0, 100, 120, 20, pp[S_A]);
    for (i = 0; i < NPARTS; i++)
        sm_cap(4 + i * 28, 102, 28, 17, pname(ORDER[i]), vis(ORDER[i]) ? CAP_LIT : CAP_OFF);
}

/* the splash. A yellow dot in the dark swells into the smiley and the rays burst out from behind it. It opens its mouth
 * and sings the name, a letter on every half beat. Then it swallows the letters again, grows into the first screen, and
 * its open mouth fills up with the sixteen steps. */
static void sm_letter(int i, float x, float y, float k, int lit)      /* grown out of a point: k 0..1 */
{
    static const uint8_t LW[8] = {14, 14, 14, 14, 14, 14, 8, 8};
    static const int8_t O[9][2] = {{2, 3}, {1, 2}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {0, 0}};
    const int w = LW[i], W = ri((float)w * k) < 1 ? 1 : ri((float)w * k), H = ri(40.0f * k) < 1 ? 1 : ri(40.0f * k);
    const int X = ri(x - (float)W * 0.5f), Y = ri(y - (float)H * 0.5f);
    uint16_t g[40];
    int a, b, n;
    if (!psee(X - 1, Y - 1, W + 4, H + 5, WH4(i, W, H, lit)))
        return;
    name_rows(SM_NAME, SM_NAME_AT, i, g);
    for (n = 0; n < 9; n++)
        for (b = 0; b < H; b++) {
            const int row = b * 40 / H;
            uint32_t m = 0;
            for (a = 0; a < W; a++)
                m = m << 1 | (g[row] >> (13 - a * w / W) & 1u);
            prow(X + O[n][0], Y + O[n][1] + b, m, W, pp[n < 8 ? S_INK : lit || 2 * b < H ? S_WHT : 25 * b < 18 * H ? S_YEL : S_SHD]);
        }
    pdone();
}
static void sm_splash(float t)
{
    static const int16_t PL[4][5] = {{0, 0, 25, 19, -34}, {92, 0, 28, 19, 34}, {0, 107, 25, 13, -34}, {101, 107, 19, 13, 34}};
    const float g = soft(ramp(t, 2.36f, 2.72f)), open = out3(ramp(t, 0.42f, 0.86f)), lock = fade(t, 1.44f, 0.44f), born = ramp(t, 0.04f, 0.42f);
    float sing = 0.0f, r, y, f;
    int i;
    for (i = 0; i < 8; i++) {
        const float d = t - 0.56f - 0.106f * (float)i;
        if (d >= -0.04f)
            sing = fm_maxf(sing, 1.0f - fm_fabsf(d - 0.02f) / 0.09f);
        sing = fm_maxf(sing, 1.0f - fm_fabsf(t - 2.02f - 0.045f * (float)i) / 0.07f);
    }
    r = mlerp((born > 0.0f ? 30.0f * back(born) : 0.0f) + lock * 4.0f + sing * 1.5f, SM_R, back(g));
    y = mlerp(mlerp(SM_Y, 35, soft(ramp(t, 0.44f, 0.7f))), SM_Y, g);
    pr(0, 0, 120, 120, pp[S_INK]);
    if (open > 0.0f)                                                  /* the paper opens as a circle, and slows down until it stands as on the first screen */
        sm_rays(0, 0, 120, 120, pp[S_A], pp[S_B], 9, SM_X, y, (1.0f - out3(ramp(t, 0.42f, 2.7f))) * 0.62f, 4.0f + open * 108.0f, lock);
    if (r > 0.6f && r < 6.0f)
        pdisc(SM_X, y, r, pp[S_YEL]);
    else if (r > 0.6f)
        sm_smile(SM_X, y, r, t < 0.4f ? 0.05f : t < 0.52f ? back(ramp(t, 0.4f, 0.5f)) : lock > 0.4f ? 1.15f : fm_fabsf(t - 1.86f) < 0.045f ? 0.1f : 1.0f,
                 t > 2.36f ? mlerp(1.95f, 1, g) : t < 0.5f ? 0.15f : mlerp(0.45f, 1.95f, sing) + lock * 0.4f,
                 g > 0.0f ? 0.0f : fm_sinf(clamp1((t - 0.56f) / 0.88f) * 6.2832f) * -1.6f);
    for (i = 0; i < 8; i++) {                                         /* sung out one by one, swallowed one by one */
        const float a0 = 0.56f + 0.106f * (float)i, a = ramp(t, a0, a0 + 0.22f), b0 = 1.96f + 0.045f * (float)i, b = ramp(t, b0, b0 + 0.18f), q = b > 0.0f ? 1.0f - b * b : out3(a);
        const float w = b <= 0.0f ? wave(t, i, 12.0f) * 7.0f : 0.0f, X = (float)LV_NX[i] + (i < 6 ? 7.0f : 4.0f);
        if (a <= 0.0f || b >= 1.0f)
            continue;
        sm_letter(i, mlerp(SM_X, X, q), mlerp(y + 23.0f * r / SM_R, 94, q) + (b > 0.0f ? 0.0f : fm_sinf(a * 3.1416f) * 7.0f) - w,
                  b > 0.0f ? 1.0f - b * b * 0.92f : 0.08f + 0.92f * back(a), w > 2.0f);
    }
    if (g >= 1.0f) {                                                  /* the steps come up along the grin, the brow comes down, the four plates slide in */
        sm_teeth(1.0f - ramp(t, 2.6f, 2.94f) * 1.04f);
        if (ui.part >= NKIT)
            sm_brow(ui.part == PART_303A ? SM_X - 19 : SM_X + 19, ri((1.0f - out3(ramp(t, 2.7f, 2.9f))) * 6.0f));
    }
    f = out3(ramp(t, 2.52f, 2.88f));
    for (i = 0; i < 4 && f > 0.0f; i++) {
        p_ox = ri((float)PL[i][4] * (1.0f - f));
        pclip(PL[i][0] + p_ox, PL[i][1], PL[i][2], PL[i][3]);
        sm_corners();
        p_ox = 0;
        pnoclip();
    }
    if (t >= 2.995f)
        sm_live();
}
static const skin_t SKIN_SM = {SM_MAP, SM_TITLES, SM_VALUES, sm_pal, sm_knob, sm_big, sm_cap, sm_hit, sm_ground, sm_step, sm_roll, sm_cell, sm_slide, sm_note,
                               sm_pitch, sm_pattern, sm_avatar, sm_scenes, sm_channel, sm_squeeze, sm_swatch, sm_poster, sm_live, sm_spec, sm_splash};
