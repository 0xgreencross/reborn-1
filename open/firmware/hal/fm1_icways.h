/* SPDX-License-Identifier: GPL-3.0-only */
/* FM-1 (AC79): which of the instruction cache's eight ways (4 KB each) the cores may fill. ICACHE_WAY has a bit per way for each
 * core and the peripherals, as DCACHE_WAY (hal/fm1_cacheram.h). A way that may not be filled still answers: what is in it is found.
 * Between the sound's halves the main loop (the screen) may fill one way only, so the sound's code stays from one half to the next instead
 * of coming from the slow flash again: 1.5 to 2 % of the time in the heaviest setups, and the screen draws at most 4 % slower
 * (measured, 2026-12-31: measure-58511cf). */
#pragma once
#include <stdint.h>
#include "fm1_sys.h"              /* fm1_icway_was: the resets give the ways back */
#define FM1_ICWAY (*(volatile uint32_t *)0x1EEE010u)
static __attribute__((section(".ram_text"), noinline, used)) void fm1_ic_ways(uint32_t w)
{
    uint32_t n = 2000u;
    __asm__ volatile("csync" ::: "memory");
    while (!(*(volatile uint32_t *)0x1EEE008u & 0x4000u) && --n)     /* a fetch under way ends first */
        ;
    FM1_ICWAY = w;
    __asm__ volatile("csync\n\tssync" ::: "memory");
}
/* few 1: the sound is through with a half; 0: it begins */
static __attribute__((noinline)) void fm1_ic_share(uint32_t few)
{
    void (*const volatile far)(uint32_t) = fm1_ic_ways;
    if (fm1_icway_was)
        far(fm1_icway_was - few * 0xFEFEu);                          /* (0xFFFF: 0x0101, way 0 for either core) */
}
/* at the start: all ways for both cores, as the boot loader leaves them, or one, as a watchdog's reset in between may (it keeps the
 * register). Anything else isn't touched */
static void fm1_ic_open(void)
{
    const uint32_t w = FM1_ICWAY, lo = w & 0xFFFFu;
    if (lo == 0x0101u || lo == 0xFFFFu)
        FM1_ICWAY = fm1_icway_was = w | 0xFFFFu;
}
