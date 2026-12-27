/* SPDX-License-Identifier: GPL-3.0-only */
/* The boot splash (splash.c) in every skin: the same pictures whether its two pictures fit packed into the canvas or not,
 * with the screen reading a band until the next one is sent, as the FM-1's does; and it ends on the first screen. */
#define main x0x_host_main
#include "../../host/x0x_host.c"
#undef main

#define FRAMES 82                                  /* one every 37 ms, the last at 2997 */
static uint16_t shot[FRAMES][240 * 240];
static int run(int skin, int again)
{
    int f, bad = 0;
    boot();
    proj.set.iface = (uint8_t)(0x80 | skin);
    w_reset();
    for (f = 0; f < FRAMES; f++) {
        ui_splash_frame((uint32_t)f * 37u);
        lcd_sync();
        if (!again)
            memcpy(shot[f], fb, sizeof fb);
        else if (memcmp(shot[f], fb, sizeof fb)) {
            printf("skin %d, %d ms: not the same picture\n", skin, f * 37);
            bad++;
        }
    }
    ui_splash_end();
    return bad;
}
static int far(uint32_t a, uint32_t b)             /* two colours: the largest step between them, in 32nds */
{
    int r = (int)(a >> 11) - (int)(b >> 11), g = (int)(a >> 6 & 31) - (int)(b >> 6 & 31), c = (int)(a & 31) - (int)(b & 31);
    r = abs(r) > abs(g) ? abs(r) : abs(g);
    return r > abs(c) ? r : abs(c);
}
int main(void)
{
    static uint16_t last[240 * 240];
    int s, i, n, bad = 0;
    for (s = 0; s < NSKIN; s++) {
        SQ_END = CV_MAX;
        lcd_late = 0;
        bad += run(s, 0);
        if (!s) {
            printf("packed: %u of %u words\n", sq_n, (unsigned)(CV_MAX - SQ_AT));
            for (i = 0; i < SQ_N; i++)
                if (sq_at[1][i] == SQ_NONE) {
                    printf("band %d of the first screen does not fit\n", i);
                    bad++;
                }
        }
        memcpy(last, fb, sizeof fb);
        w_look();
        while (w_send())
            ;
        for (i = n = 0; i < 240 * 240; i++)
            n += far(swap16(last[i]), swap16(fb[i])) > 1;
        printf("skin %d: %d pixels of the last picture are not the first screen's\n", s, n);
        bad += n > 0;
        lcd_late = 1;
        bad += run(s, 1);
        if (!s) {
            SQ_END = SQ_AT + 9000u;                /* a third fits */
            bad += run(s, 1);
            SQ_END = SQ_AT;
            bad += run(s, 1);
        }
    }
    printf("%s\n", bad ? "SPLASH TEST FAILED" : "splash test passed");
    return bad != 0;
}
