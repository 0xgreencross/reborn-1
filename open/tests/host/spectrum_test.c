/* SPDX-License-Identifier: GPL-3.0-only
 * The spectrum screen's sums (firmware/src/app/spectrum.c): its FFT and levels against a plain DFT in double, and
 * the levels Live's Spectrum shows for the same tones. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "../../firmware/src/dsp/fastmath.h"
#define X0X_POOL
#define CV_MAX (240 * 144)
#define CV_LENT 8192
#define CV_DRAW (240u * 80u)
#define EH_N 8192
#define SCOPE_N 256u
#define PR(a, b, c, d) 0
#define WH2(a, b) 0u
#define W565(x) 0
#define WT_H 20
enum { V_SPEC = 1, T_MST, MST_DJF, MST_RESO, R_ENG, K_AXIS, K_GRID, K_AMBER, K_WHITE, K_PALE, K_GLASS, K_INK, AC, O_NONE = 0 };
static uint16_t cv_px[CV_MAX] __attribute__((aligned(4)));
static int16_t *volatile eng_hist;
static volatile uint32_t eng_hist_w;
static int16_t eng_scope[256];
static int spl_on;
static struct { int overlay, view, help; } ui = {0, V_SPEC, 0};
static struct { int playing; } seq;
static uint32_t now = 1000;
static void lcd_sync(void) {}
static uint32_t plat_ms(void) { return now; }
static int filter_drawn(void) { return 64; }
static int filter_reso_drawn(void) { return 64; }
static void master_djf_pots(int v, uint8_t *m, uint8_t *c) { (void)v; *m = *c = 0; }
static uint32_t wh(uint32_t h, uint32_t v) { return h ^ v; }
static int w_quiet, w_paint;
static int32_t wx0, wy0, wx1 = 240, wy1 = 240, wb[4];
static uint32_t cv_w = 240;
static uint16_t *w_at(int32_t x, int32_t y) { return cv_px + (uint32_t)y * cv_w + (uint32_t)x; }
static uint16_t swap16(int c) { return (uint16_t)c; }
static int w_see(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t k) { (void)x; (void)y; (void)w; (void)h; (void)k; return 0; }
static void r_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
static uint16_t dig(void) { return 0; }
#define dig_dim dig
#define dig_lo dig
static uint16_t wmix(int a, int b, int k) { (void)a; (void)b; (void)k; return 0; }
static void g_text(int32_t x, int32_t y, const char *t, int s, uint16_t c, int al) { (void)x; (void)y; (void)t; (void)s; (void)c; (void)al; }
#include "../../firmware/src/app/spectrum.c"

static int16_t in[SP_N];
static double ref(int k)                              /* dB of bin k: Hann, a full-scale sine at 0 */
{
    double r = 0, m = 0;
    int i;
    for (i = 0; i < SP_N; i++) {
        double w = (0.5 - 0.5 * cos(2 * M_PI * i / SP_N)) * in[i];
        r += w * cos(2 * M_PI * k * (double)i / SP_N);
        m += w * sin(2 * M_PI * k * (double)i / SP_N);
    }
    return 10 * log10((r * r + m * m) / pow(32768.0 * SP_N / 4, 2) + 1e-20);
}
static int bad;
static void run(const char *name, double tol, double floor_db, uint32_t at)
{
    double worst = 0;
    int i, k, wk = 0;
    for (i = 0; i < SP_N; i++)
        cv_px[CV_MAX - CV_LENT + ((at + (uint32_t)i) & (SP_N - 1))] = (uint16_t)in[i];
    eng_hist_w = at;
    spx_fft();
    for (k = 0; k <= SP_N / 2; k += k < 600 ? 1 : 37) {
        double a = spx_db(spx_pow(k)) / 100.0 - 200, b = ref(k), e = fabs(a - b);
        if ((a > floor_db || b > floor_db) && e > worst) {
            worst = e;
            wk = k;
        }
    }
    printf("%-34s worst %.3f dB (bin %d)%s\n", name, worst, wk, worst > tol ? "  FAIL" : "");
    bad |= worst > tol;
}
static void sine(double f, double db)
{
    int i;
    for (i = 0; i < SP_N; i++)
        in[i] = (int16_t)lrint(fmin(32767, 32768 * pow(10, db / 20) * sin(2 * M_PI * f * i / 44100)));
}
int main(void)
{
    const double bin = 44100.0 / SP_N;
    int i, x, pk = 0, px = 0;
    sine(186 * bin, 0);
    run("0 dBFS on a bin", 0.1, -120, 0);
    i = spx_db(spx_pow(186)) - 20000;
    printf("%-34s %.2f dB%s\n", "  its level", i / 100.0, abs(i) > 3 ? "  FAIL" : "");
    bad |= abs(i) > 3;
    sine(8.5 * bin, -20);
    run("-20 dBFS between two bins", 0.1, -125, 8191);
    sine(12000, -60);
    run("-60 dBFS, 12 kHz", 0.1, -125, 4097);
    srand(1);
    for (i = 0; i < SP_N; i++)
        in[i] = (int16_t)(rand() % 65535 - 32767);
    run("noise", 0.05, -100, 77);
    for (i = 0; i < SP_N; i++)
        in[i] = 0;
    run("silence", 0.05, -140, 3);
    /* the whole frame: a 1 kHz tone's peak in its column, and MAX keeps it until PLAY */
    sine(186 * bin, -6);
    spx_tick();                                       /* the screen comes on: it takes the canvas's last rows */
    bad |= eng_hist != (int16_t *)(cv_px + CV_MAX - CV_LENT);
    for (i = 0; i < SP_N; i++)
        cv_px[CV_MAX - CV_LENT + i] = (uint16_t)in[i];
    eng_hist_w = SP_N;
    now += 60;
    spx_tick();
    for (x = 0; x < SPG_W; x++)
        if (spx_mx[x] > pk) {
            pk = spx_mx[x];
            px = x;
        }
    i = (int)(SPG_W * log(186 * bin / 10) / log(2205));
    printf("a frame: peak %.2f dB in column %d (%d)%s\n", pk / 100.0 - 200, px, i, abs(pk - 19400) > 5 || px != i ? "  FAIL" : "");
    bad |= abs(pk - 19400) > 5 || px != i || spx_c[px] != spx_y(19400);
    /* MAX stays under a quieter sound, and PLAY clears it */
    for (i = 0; i < SP_N; i++)
        cv_px[CV_MAX - CV_LENT + i] = 0;
    now += 60;
    spx_tick();
    bad |= abs(spx_mx[px] - 19400) > 5 || spx_c[px] == spx_y(19400);
    seq.playing = 1;
    spx_tick();
    bad |= spx_mx[px] != 0;
    /* the small bars: a tone lifts its own, the others are lower; silence lets them fall */
    ui.view = V_SPEC + 1;
    for (i = 0; i < 256; i++)
        eng_scope[i] = (int16_t)lrint(16000 * sin(2 * M_PI * 1000 * i / 44100));
    now += 60;
    spx_tick();
    bad |= eng_hist != 0;
    for (i = 0, x = 0; i < NBANDS; i++)
        if (band_v[i] > band_v[x])
            x = i;
    i = (int)lrint(log(1000 / 60.0) / log(1.2675));
    printf("the small bars: 1 kHz in bar %d (%d), %d of 255%s\n", x, i, band_v[x], abs(x - i) > 1 || band_v[x] < 128 ? "  FAIL" : "");
    bad |= abs(x - i) > 1 || band_v[x] < 128;
    for (i = 0; i < 256; i++)
        eng_scope[i] = 0;
    for (i = 0; i < 8; i++) {
        now += 60;
        spx_tick();
    }
    bad |= band_v[x] != 0;
    puts(bad ? "FAIL" : "ok");
    return bad;
}
