/* SPDX-License-Identifier: GPL-3.0-only */
/* The battery's reading (ADC, 0..1023) as 0 to 3 bars. By itself, so that tests/host/batt_test.c can check it. */
#pragma once
#include <stdint.h>

/* a slow average, kept times 1024: whole steps would leave it up to a bar behind for good */
static inline int32_t batt_avg(int32_t avg, int32_t raw) { return avg ? avg + ((raw << 10) - avg) / 1024 : raw << 10; }

/* the stock firmware's thresholds, as melodee and dxsloop use them. A bar comes back only 6 above where it went, so that it doesn't
 * flicker there; was: the bars shown so far, -1 none yet */
static inline int batt_bars(int32_t avg, int was)
{
    static const int16_t AT[3] = {531, 561, 591};
    int n = 0;
    while (n < 3 && avg >= (AT[n] + (was >= 0 && n >= was ? 6 : 0)) * 1024)
        n++;
    return n;
}
