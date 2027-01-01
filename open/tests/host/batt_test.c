/* SPDX-License-Identifier: GPL-3.0-only */
/* the battery's bars (app/batt.h): it follows a slow fall all the way, each bar goes once, noise makes nothing flicker */
#include <stdio.h>
#include "../../firmware/src/app/batt.h"
int main(void)
{
    static const int AT[3] = {531, 561, 591};
    int32_t avg = 0;
    int bars = -1, changes = 0, fails = 0, v, i, was;
    uint32_t r = 1;
    if (batt_bars(batt_avg(0, 591), -1) != 3 || batt_bars(batt_avg(0, 590), -1) != 2 || batt_bars(batt_avg(0, 530), -1) != 0)
        fails += printf("FAIL the first reading\n");
    for (v = 650; v >= 500; v--)                                      /* running down, the reading 8 to either side */
        for (i = 0; i < 6000; i++) {
            r = r * 1664525u + 1013904223u;
            avg = batt_avg(avg, v + (int)(r >> 16) % 17 - 8);
            was = bars;
            bars = batt_bars(avg, bars);
            if (bars != was && was >= 0) {
                changes++;
                if (bars != was - 1 || v > AT[bars] + 2 || v < AT[bars] - 3)
                    fails += printf("FAIL %d to %d bars at %d\n", was, bars, v);
            }
        }
    if (changes != 3 || bars)
        fails += printf("FAIL %d changes down to %d bars\n", changes, bars);
    for (i = 0; i < 20000; i++)                                       /* charged: all the way up again */
        avg = batt_avg(avg, 640), bars = batt_bars(avg, bars);
    if (bars != 3)
        fails += printf("FAIL charged: %d bars\n", bars);
    if (!fails)
        printf("battery: ok\n");
    return fails != 0;
}
