/* SPDX-License-Identifier: GPL-3.0-only */
/* firmware/hal/fm1_clock.h on made-up registers holding what each of M-VAVE's boot loaders leaves (m-bootloader
 * docs/STOCK-V15-V16.md): under V15's nothing at all is written; under V16's every register ends as V15's, and the
 * system clock is on the crystal while PLL1 or the flash's timing changes. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { HSB, MUX, SYS, P1C0, P1C1, SFC, T4, P0C0, P0C1, NREG };
static uint32_t reg[NREG], seen[NREG], t4;
static int writes, bad_order, dead_pll;
static void look(void)                                  /* what the last access wrote */
{
    int i;
    for (i = 0; i < NREG; i++)
        if (i != T4 && reg[i] != seen[i]) {
            writes++;
            if (i != MUX && (seen[MUX] & 0x100u))       /* anything but the mux only while on the crystal */
                bad_order++;
            if (i == MUX && !(seen[MUX] & 0x100u) && (reg[MUX] & 0x100u) && ((reg[P1C0] & 3u) != 3u || (reg[SFC] >> 20 & 15u) < 9u))
                bad_order++;                            /* back onto the PLL: it runs, the flash is ready for it */
            if (i == P1C0 && dead_pll)
                reg[P1C0] = 0;
            seen[i] = reg[i];
        }
}
static volatile uint32_t *at(uint32_t a)
{
    static const uint32_t adr[NREG] = {0x10008u, 0x1000Cu, 0x10014u, 0x119A8u, 0x119ACu, 0x40200u, 0x10804u, 0x119A0u, 0x119A4u};
    int i;
    look();
    reg[T4] = t4 += 7u;
    for (i = 0; i < NREG; i++)
        if (adr[i] == a)
            return &reg[i];
    printf("an unknown register: %05X\n", (unsigned)a);
    bad_order++;
    return &reg[T4];
}
#define FM1_CLOCK_TEST 1
#define REG32(a) (*at(a))
#define SFC_CON REG32(0x40200u)
#define RAMFN
#define RAMINL static inline
#define FL_FAR(fn) (fn)
static void fl_csync(void) {}
static void fl_cache_idle(void) {}
#include "../../firmware/hal/fm1_clock.h"

static int fails;
static void check(const char *what, long got, long want)
{
    printf("%-58s %s\n", what, got == want ? "ok" : "FAIL");
    if (got != want) {
        printf("  got %lX, want %lX\n", (unsigned long)got, (unsigned long)want);
        fails++;
    }
}
static const uint32_t V15[NREG] = {0x00010200u, 0x1C1u, 6u, 0x0940022Bu, 0x0750310Cu, 0x009803B5u, 0, 0x45400203u, 0x3F503026u};
static const uint32_t V16[NREG] = {0x00010200u, 0x1C1u, 2u, 0, 0, 0x008803B5u, 0, 0x45400203u, 0x3F503026u};
static int start(const uint32_t *r)
{
    int rc;
    memcpy(reg, r, sizeof reg);
    memcpy(seen, r, sizeof seen);
    writes = bad_order = 0;
    rc = fm1_clock_stock();
    look();
    return rc;
}

int main(void)
{
    uint32_t r[NREG];
    int i;
    check("V15's boot loader: nothing to do", start(V15), 0);
    check("  no register written", writes, 0);
    memcpy(r, V15, sizeof r);
    r[P1C1] |= 0xF8000000u;
    check("  PLL1's top bits reading back otherwise: still nothing", start(r) | writes, 0);
    t4 = 0xFFFFFF00u;                                   /* (TIMER4 wraps during the waits) */
    check("V16's boot loader: set", start(V16), 1);
    for (i = 0; i < NREG; i++)
        if (i != T4)
            check("  a register as V15's", (long)reg[i], (long)V15[i]);
    check("  in a safe order", bad_order, 0);
    writes = 0;
    check("  a second call: nothing to do", fm1_clock_stock(), 0);
    look();
    check("  and nothing written", writes, 0);
    dead_pll = 1;
    check("PLL1 that does not start: reported", start(V16), -1);
    printf("%s\n", fails ? "CLOCK FAILED" : "clock ok");
    return fails != 0;
}
