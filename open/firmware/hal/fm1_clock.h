/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* FM-1 system clock: M-VAVE V15's 360 MHz, whichever boot loader started us.
 *
 * From felucca-bsp's chip/fm1_clock.h (github.com/hugelton/felucca-bsp, MPL-2.0), its start-up part only.
 * M-VAVE's V15 boot loader starts the firmware at 360 MHz: PLL1 = 24 MHz / 12 * 270 = 540 MHz (0x119A8 0x0940022B,
 * 0x119AC 0x0750310C), the system clock 2/3 of it (0x10014 [7:0] = 6), HSB /2 = 180, LSB /3 = 60 (0x10008
 * 0x00010200), 0x1000C 0x1C1. V16's leaves PLL1 off and takes 320 MHz from the main PLL (0x10014 = 2), so the CPU is
 * 11 % slower and the LCD's SPI and the UARTs, set for a 60 MHz LSB, run at 53. An FM-1 that ever had V16 from
 * M-VAVE's updater keeps that boot loader: our update loader never writes it.
 *
 * So at the start, if the clock is not V15's, PLL1 is started with V15's values and the system clock moved onto it, in
 * m-bootloader's order (github.com/jvitkauskas/m-bootloader, MIT): onto the crystal while PLL1 starts, the source
 * picked, back onto the PLL. From RAM with interrupts off (the flash's clock moves under it), timed by TIMER4 (the
 * crystal). The audio's PLL (PLL0) is the same under both boot loaders and is not touched. A soft reset is safe: the
 * boot loader sets its own clock again.
 *
 * Added here: the flash controller's chip-select-high time (0x40200 [23:20]), in HSB cycles. V16's boot loader sets 8
 * for its 160 MHz (50 ns); at 180 that would be 44, so it becomes V15's 9 first (m-bootloader docs/STOCK-V15-V16.md).
 *
 * Returns 0 nothing to do (nothing is written), 1 set and it reads back so, -1 set but it does not. */
#pragma once
#include <stdint.h>
#ifndef FM1_CLOCK_TEST                                  /* (tests/host/clock_test.c brings its own registers) */
#include "fm1_flash.h"                                  /* RAMFN, RAMINL, FL_FAR, REG32, SFC_CON */
#endif

#define CLK_HSB_CON   REG32(0x10008u)                   /* [17:16] HSB divider - 1, [10:8] LSB divider - 1 */
#define CLK_MUX_CON   REG32(0x1000Cu)                   /* bit 8: the system clock from the PLL mux */
#define CLK_SYS_CON   REG32(0x10014u)                   /* [7:0] the system clock's source: 6 = PLL1 * 2/3 */
#define CLK_PLL1_CON0 REG32(0x119A8u)                   /* [1:0] enable, run; [6:2] reference divider - 2 */
#define CLK_PLL1_CON1 REG32(0x119ACu)                   /* [11:0] multiplier - 2 */
#define CLK_T4_CNT    REG32(0x10804u)                   /* TIMER4, 24 MHz from the crystal (fm1_time.h) */
#define CLK_STOCK_SYS   6u
#define CLK_STOCK_PLL0  0x0940022Bu
#define CLK_STOCK_PLL1  0x0750310Cu
#define CLK_STOCK_HSB   0x00010200u
#define CLK_SFC_CSH     9u                              /* the flash's chip-select-high time at HSB 180 MHz */

static inline int fm1_clock_is_stock(void)
{
    return (CLK_SYS_CON & 0xFFu) == CLK_STOCK_SYS && CLK_PLL1_CON0 == CLK_STOCK_PLL0 &&
           (CLK_PLL1_CON1 & 0x07FFFFFFu) == CLK_STOCK_PLL1 && (CLK_MUX_CON & (1u << 8));
}

RAMINL void fm1_clock_wait_us(uint32_t us)              /* (inline: RAM code calls nothing) */
{
    uint32_t t0 = CLK_T4_CNT;
    while ((uint32_t)(CLK_T4_CNT - t0) < us * 24u)
        ;
}

static RAMFN void fm1_clock_set_stock_ram(void)
{
    uint32_t sfc;
    fl_cache_idle();                                    /* no flash fetch under way (as fl_enter) */
    fl_csync();
    while ((int32_t)SFC_CON < 0)
        ;
    CLK_MUX_CON &= ~(1u << 8);                          /* the system clock on the crystal meanwhile */
    fl_csync();
    fm1_clock_wait_us(20);
    sfc = SFC_CON;
    if ((sfc >> 20 & 15u) < CLK_SFC_CSH)
        SFC_CON = (sfc & ~(15u << 20)) | CLK_SFC_CSH << 20;
    CLK_PLL1_CON0 = CLK_STOCK_PLL0 & ~3u;               /* PLL1: 24 / 12 * 270 = 540 MHz, stopped */
    CLK_PLL1_CON1 = CLK_STOCK_PLL1;
    CLK_PLL1_CON0 |= 1u;                                /* on */
    fm1_clock_wait_us(100);
    CLK_PLL1_CON0 |= 2u;                                /* running */
    fm1_clock_wait_us(900);                             /* (its lock, as m-bootloader waits) */
    CLK_SYS_CON = (CLK_SYS_CON & ~0xFFu) | CLK_STOCK_SYS;   /* 2/3 of it: 360 MHz */
    CLK_HSB_CON = (CLK_HSB_CON & ~0x30700u) | CLK_STOCK_HSB;  /* HSB /2, LSB /3 (as they were) */
    CLK_MUX_CON |= (1u << 6) | (1u << 7);
    CLK_MUX_CON |= (1u << 8);                           /* back onto the mux */
    fl_csync();
    fm1_clock_wait_us(20);
}

/* (interrupts off around it: the caller's; the core's supply raised first, fm1_sys.h) */
static inline int fm1_clock_stock(void)
{
    if (fm1_clock_is_stock())
        return 0;
    FL_FAR(fm1_clock_set_stock_ram)();
    return fm1_clock_is_stock() ? 1 : -1;
}
