/* SPDX-License-Identifier: GPL-3.0-only */
/* FM-1 (AC79): part of the flash's data cache used as plain RAM, as JieLi's AC79 SDK does (cpu/wl82/sdk_ld_sfc.c:
 * FREE_DACHE_WAY, region cache_ram; its cpu.a, cache_way_config, whose steps these are).
 *
 * The data cache is 8 ways of 4 KB. Only constants in the flash go through it (the drum samples, tables): RAM does not.
 * A way that is switched off is RAM at 0x1F28000 + way * 4 KB, for the two cores only: no DMA reaches it.
 * DCACHE_WAY has a bit per way three times over (each core and the peripherals); ways are given up from 0 on.
 * Runs from RAM, interrupts off, before the second core starts: the cache is off meanwhile. */
#pragma once
#include <stdint.h>
#include "fm1_cc.h"
#include "fm1_sys.h"          /* fm1_dcache_way_was: the resets give the ways back */

#define FM1_CACHERAM ((volatile uint32_t *)0x01F28000u)
#define FM1_CACHERAM_WAYS 6u
#define FM1_CACHERAM_WORDS (FM1_CACHERAM_WAYS * 1024u)

static uint32_t fm1_cacheram_was[3];    /* CACHE_CON, DCACHE_WAY, ICACHE_WAY as the boot loader left them */

static __attribute__((section(".ram_text"), noinline, used)) int fm1_cacheram_open_ram(void)
{
    volatile uint32_t *const x = (volatile uint32_t *)0x1EEE000u, *t;
    const uint32_t keep = (0xFFu << FM1_CACHERAM_WAYS) & 0xFFu;
    uint32_t con, n = 1000000u;
    __asm__ volatile("csync" ::: "memory");
    while (!(x[2] & 0x4000u))                   /* no fetch under way */
        if (--n == 0u)
            return 0;
    con = x[2];
    x[2] = con & ~0x300u;                       /* the cache off */
    __asm__ volatile("csync" ::: "memory");
    x[3] = (x[3] & 0xFF000000u) | keep | keep << 8 | keep << 16;
    for (t = (volatile uint32_t *)0x1F00000u; t < (volatile uint32_t *)0x1F04000u; t++)
        *t = 0;                                 /* every line of both caches forgotten */
    for (t = (volatile uint32_t *)0x1F08000u; t < (volatile uint32_t *)0x1F0A200u; t++)
        *t = 0;
    for (t = (volatile uint32_t *)0x1F0B000u; t < (volatile uint32_t *)0x1F0B200u; t++)
        *t = 0;
    __asm__ volatile("csync" ::: "memory");
    x[2] = con;                                 /* on again, as it was */
    __asm__ volatile("csync\n\tssync" ::: "memory");
    return 1;
}

/* 1 = the ways are RAM and every word of it holds what is written; the caller does without it otherwise */
static int fm1_cacheram_open(void)
{
    int (*const volatile open_far)(void) = fm1_cacheram_open_ram;
    uint32_t i, k;
    fm1_cacheram_was[0] = *(volatile uint32_t *)0x1EEE008u;
    fm1_cacheram_was[1] = *(volatile uint32_t *)0x1EEE00Cu;
    fm1_cacheram_was[2] = *(volatile uint32_t *)0x1EEE010u;
    if (!open_far())
        return 0;
    fm1_dcache_way_was = fm1_cacheram_was[1];
    fm1_dcache_way_not = ~fm1_cacheram_was[1];
    for (k = 0; k < 2u; k++) {
        const uint32_t flip = k ? 0xFFFFFFFFu : 0u;
        for (i = 0; i < FM1_CACHERAM_WORDS; i++)
            FM1_CACHERAM[i] = (i * 0x9E3779B1u) ^ flip;
        for (i = 0; i < FM1_CACHERAM_WORDS; i++)
            if (FM1_CACHERAM[i] != ((i * 0x9E3779B1u) ^ flip))
                return 0;
    }
    for (i = 0; i < FM1_CACHERAM_WORDS; i++)
        FM1_CACHERAM[i] = 0;
    return 1;
}
