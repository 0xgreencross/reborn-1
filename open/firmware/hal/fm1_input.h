/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FM-1 input HAL: key/button/encoder matrix and LEDs.
 *
 * One 11-column x 6-row diode matrix behind a 2x74HC595 chain (PA4 SER, PA3
 * SRCLK, PA1 RCLK), bit-banged and polled; rows PA0, PA5..PA8, PB7 with
 * pull-ups (low = closed). LED lines PH6/PH9/PA9/PA10 light the LED on the
 * same column, row PA7/PA8/PA5/PA6 respectively.
 *
 *   fm1_input_init();
 *   polled:  for (;;) { fm1_input_scan(); ... }
 *   IRQ:     call fm1_input_tick() from a ~10 kHz timer ISR; it advances one
 *            column per call (rows are sampled one tick after the column was
 *            latched, LEDs stay lit in between) and processes a frame every
 *            FM1_NCOL ticks. The main loop reads fm1_in.notes / buttons and
 *            takes edges/steps with fm1_input_edges() / fm1_enc_take().
 *
 * fm1_input_scan() runs one full frame (11 columns, ~0.6 ms) and calls
 * FM1_INPUT_IDLE() while it waits.
 * Keys/buttons: integrating debounce of FM1_DEBOUNCE frames.
 * Encoders: quadrature decoder (2-sample filter, + = clockwise) with detent
 * counting: states an encoder rests in for >= FM1_REST_FRAMES are learned, and
 * a step is emitted only on reaching a rest state after >= 2 net transitions.
 * One click = one step at any speed, whether a detent is a half or a full
 * quadrature cycle. fm1_enc_take() returns the steps.
 * LEDs: set fm1_led[col] (packed row bits, bit1 PA5..bit4 PA8); they are lit
 * while that column is selected. fm1_led_key/btn helpers address them by id.
 * fm1_led_dim[col] / fm1_led_dim_div: the same, dim (see there).
 */
#pragma once
#include <stdint.h>
#include "fm1_time.h"
#include "fm1_gpio.h"

#ifndef FM1_INPUT_IDLE
#define FM1_INPUT_IDLE() ((void)0)
#endif
#ifndef FM1_LED_US
#define FM1_LED_US 40u           /* LED on-time per column (brightness vs scan rate) */
#endif
#define FM1_DEBOUNCE 8u           /* frames (~0.6 ms each) */
#define FM1_SETTLE_US 10u
#define FM1_REST_FRAMES 40u       /* ~25 ms still = a detent position */
#define FM1_NCOL 11u
#define FM1_NKEY 41u              /* ids: 0..13 buttons, 14..40 note keys */
#define FM1_NENC 7u


/* key id at (physical column, packed row bit), -1 = none */
static const int8_t FM1_KEYMAP[6][FM1_NCOL] = {
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},          /* PA0: encoders */
    { 5, 11,  4, 10,  3,  9,  2,  8, -1, -1, -1},          /* PA5 */
    {34, 35, 36, 37, 38, 40, 39, 13,  7,  6, 12},          /* PA6 */
    {23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33},          /* PA7 */
    { 0,  1, 15, 14, 17, 16, 19, 18, 20, 21, 22},          /* PA8 */
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},          /* PB7: encoder 6 */
};
/* encoder i: A at (col, row bit), B at (col, row bit) */
static const uint8_t FM1_ENC[FM1_NENC][4] = {
    {0, 0, 1, 0}, {2, 0, 3, 0}, {8, 1, 9, 1}, {8, 0, 9, 0}, {6, 0, 7, 0}, {4, 0, 5, 0}, {0, 5, 1, 5},
};
enum { FM1_BTN_OCT_DOWN = 0, FM1_BTN_OCT_UP = 1 };


static volatile struct {
    uint32_t notes;              /* debounced: bit n = note key n (0 = F3 .. 26 = G5) */
    uint32_t buttons;            /* debounced: bit i = button i (0..13) */
    uint32_t pressed, released;  /* button edges since the last fm1_input_edges() */
    uint32_t notes_pressed;      /* note-key press edges since the last fm1_input_note_edges() */
    uint8_t raw[FM1_NCOL];       /* last frame, packed rows, 1 = closed */
    uint8_t cnt[FM1_NKEY];
    uint8_t enc_prev[FM1_NENC], enc_last[FM1_NENC];
    uint8_t enc_rest[FM1_NENC];  /* learned rest (detent) states, bit per state */
    uint8_t enc_home[FM1_NENC];  /* the state at power-on: a detent */
    uint8_t enc_sth[FM1_NENC], enc_stc[FM1_NENC];   /* rests on it, and on its complement */
    uint8_t enc_still[FM1_NENC]; /* frames since the last state change */
    int8_t enc_sub[FM1_NENC];    /* net transitions since the last rest state */
    int8_t enc_dir[FM1_NENC];    /* the last valid transition: +1 / -1 (0: none yet) */
    int16_t enc_steps[FM1_NENC]; /* + = clockwise */
    uint32_t frames;
} fm1_in;
static uint8_t fm1_led[FM1_NCOL];
/* dim LEDs, lit on one scan frame in fm1_led_dim_div (tick mode only; 0 = off). The frame rate is
 * ~900 Hz, so up to a divisor of ~6 they read as steady, at 1/div of full brightness. */
static uint8_t fm1_led_dim[FM1_NCOL];
static volatile uint8_t fm1_led_dim_div;
static uint8_t fm1__dim_frame;

/* The ports are slow to reach (a read or write takes longer than several instructions), and the scan runs 10,000 times a
 * second: each port is read once, and written only where something changes. The timer ISR is the highest interrupt that
 * writes these ports, so nothing changes them in between. */
static inline __attribute__((always_inline)) void fm1__led_lines(uint32_t rowmask)   /* rows 1..4: PA9, PA10, PH6, PH9 */
{
    FM1_PR(FM1_PA, FM1_OUT) = (FM1_PR(FM1_PA, FM1_OUT) & ~(3u << 9)) | (rowmask >> 1 & 3u) << 9;
    FM1_PR(FM1_PH, FM1_OUT) = (FM1_PR(FM1_PH, FM1_OUT) & ~(1u << 6 | 1u << 9)) | (rowmask >> 3 & 1u) << 6 |
                              (rowmask >> 4 & 1u) << 9;
}

static inline __attribute__((always_inline)) void fm1__sr_bits(uint32_t w, uint32_t n)   /* w's bits 15 down, n of them. PA4 data, PA3 clock, PA1 latch */
{
    uint32_t i, o = FM1_PR(FM1_PA, FM1_OUT) & ~(1u << 4 | 1u << 3 | 1u << 1), d = 0;
    FM1_PR(FM1_PA, FM1_OUT) = o;
    for (i = n; i; i--, w <<= 1) {
        if ((w >> 15 & 1u) != d) {                 /* the data line, before the clock rises */
            d ^= 1u;
            FM1_PR(FM1_PA, FM1_OUT) = o | d << 4;
        }
        (void)FM1_PR(FM1_PA, FM1_OUT);             /* (a read back each way: as long a pulse as ever) */
        FM1_PR(FM1_PA, FM1_OUT) = o | d << 4 | 1u << 3;
        (void)FM1_PR(FM1_PA, FM1_OUT);
        FM1_PR(FM1_PA, FM1_OUT) = o | d << 4;
    }
    FM1_PR(FM1_PA, FM1_OUT) = o | d << 4 | 1u << 1;
    (void)FM1_PR(FM1_PA, FM1_OUT);
    FM1_PR(FM1_PA, FM1_OUT) = o | d << 4;
}
#define fm1__sr_word(w) fm1__sr_bits(w, 16u)

static inline __attribute__((always_inline)) uint32_t fm1__rows(void)
{
    uint32_t a = FM1_PR(FM1_PA, FM1_IN), b = FM1_PR(FM1_PB, FM1_IN);
    return (~((a & 1u) | ((a >> 4) & 0x1Eu) | ((b >> 2) & 0x20u))) & 0x3Fu;
}

static void fm1__wait(uint32_t us)
{
    uint32_t t0 = fm1_ticks(), span = us * FM1_TICKS_PER_US;
    while ((uint32_t)(fm1_ticks() - t0) < span)
        FM1_INPUT_IDLE();
}

static void fm1_input_init(void)
{
    static const uint8_t LEDP[4][2] = {{FM1_PH, 6}, {FM1_PH, 9}, {FM1_PA, 9}, {FM1_PA, 10}};
    const uint32_t rows_a = (1u << 0) | (1u << 5) | (1u << 6) | (1u << 7) | (1u << 8);
    const uint32_t sr = (1u << 1) | (1u << 3) | (1u << 4), row_b = 1u << 7;
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        uint32_t p = LEDP[i][0], m = 1u << LEDP[i][1];
        FM1_PR(p, FM1_DIE) |= m;
        FM1_PR(p, FM1_OUT) &= ~m;
        FM1_PR(p, FM1_DIR) &= ~m;
        FM1_PR(p, FM1_HD0) |= m;
        FM1_PR(p, FM1_HD) |= m;
    }
    FM1_PR(FM1_PA, FM1_DIE) |= rows_a;
    FM1_PR(FM1_PA, FM1_DIR) |= rows_a;
    FM1_PR(FM1_PA, FM1_PD) &= ~rows_a;
    FM1_PR(FM1_PA, FM1_PU) |= rows_a;
    FM1_PR(FM1_PB, FM1_DIE) |= row_b;
    FM1_PR(FM1_PB, FM1_DIR) |= row_b;
    FM1_PR(FM1_PB, FM1_PD) &= ~row_b;
    FM1_PR(FM1_PB, FM1_PU) |= row_b;
    FM1_PR(FM1_PA, FM1_DIE) |= sr;
    FM1_PR(FM1_PA, FM1_PU) &= ~sr;
    FM1_PR(FM1_PA, FM1_PD) &= ~sr;
    FM1_PR(FM1_PA, FM1_OUT) &= ~sr;
    FM1_PR(FM1_PA, FM1_DIR) &= ~sr;
    fm1__sr_word(0xFFFFu);
    for (i = 0; i < FM1_NENC; i++)
        fm1_in.enc_prev[i] = fm1_in.enc_last[i] = 0xFF;   /* seeded by the first frame */
}

static void fm1__key(uint32_t id, uint32_t closed)
{
    volatile uint8_t *c = &fm1_in.cnt[id];
    uint32_t on;
    if (closed) {
        if (*c < FM1_DEBOUNCE)
            (*c)++;
    } else if (*c) {
        (*c)--;
    }
    if (*c == FM1_DEBOUNCE)
        on = 1;
    else if (*c == 0)
        on = 0;
    else
        return;
    if (id >= 14u) {
        if (on) {
            if (!(fm1_in.notes & (1u << (id - 14u))))
                fm1_in.notes_pressed |= 1u << (id - 14u);
            fm1_in.notes |= 1u << (id - 14u);
        }
        else
            fm1_in.notes &= ~(1u << (id - 14u));
    } else if (on != ((fm1_in.buttons >> id) & 1u)) {
        fm1_in.buttons ^= 1u << id;
        if (on)
            fm1_in.pressed |= 1u << id;
        else
            fm1_in.released |= 1u << id;
    }
}

static uint8_t fm1__moved = 1, fm1__calm;       /* a row reads otherwise than a frame ago; nothing is being counted (fm1__frame) */
static void fm1__frame(void);

static void fm1_input_scan(void)
{
    uint32_t p;
    for (p = 0; p < FM1_NCOL; p++) {
        fm1__led_lines(0);
        fm1__sr_word(0xFFFFu ^ (1u << p) ^ (p < 2u ? 1u << (11u + p) : 0u));
        fm1__wait(FM1_SETTLE_US);
        fm1_in.raw[p] = (uint8_t)fm1__rows();
        fm1__led_lines(fm1_led[p]);
        fm1__wait(FM1_LED_US);
    }
    fm1__led_lines(0);
    fm1__frame();
}

static void fm1__frame(void)
{
    uint32_t p, r, e, calm = 1;
    for (p = 0; p < FM1_NCOL; p++)
        for (r = 1; r < 5u; r++)
            if (FM1_KEYMAP[r][p] >= 0)
                fm1__key((uint32_t)FM1_KEYMAP[r][p], (fm1_in.raw[p] >> r) & 1u);
    for (p = 0; p < FM1_NKEY; p++)
        calm &= fm1_in.cnt[p] == 0 || fm1_in.cnt[p] == FM1_DEBOUNCE;
    for (e = 0; e < FM1_NENC; e++) {               /* quadrature decoder + detents */
        const uint8_t *m = FM1_ENC[e];
        uint32_t cur = ((fm1_in.raw[m[0]] >> m[1]) & 1u) << 1 | ((fm1_in.raw[m[2]] >> m[3]) & 1u);
        uint32_t idx;
        volatile int8_t *sub = &fm1_in.enc_sub[e];
        /* X0X: no two-scan filter. A state had to be seen on two scans running (2.2 ms) to count,
         * so a fast turn, whose states last less than that, did not move the knob at all. The
         * 1.1 ms between scans is longer than a contact bounce, and a step still needs >= 2 net
         * transitions between detents, so a glitch cannot make one. */
        if (cur != fm1_in.enc_last[e]) {
            fm1_in.enc_last[e] = (uint8_t)cur;
            fm1_in.enc_still[e] = 0;
        }
        if (fm1_in.enc_prev[e] == 0xFF) {          /* first frame: the knob rests here */
            fm1_in.enc_prev[e] = (uint8_t)cur;
            fm1_in.enc_rest[e] = (uint8_t)(1u << cur);
            fm1_in.enc_home[e] = (uint8_t)cur;
        }
        if (fm1_in.enc_still[e] < 255u && ++fm1_in.enc_still[e] == FM1_REST_FRAMES) {
            /* learn detent states. X0X: the state at power-on is one; its complement (00/11 or
             * 01/10) is the other only if the knob keeps resting there (a half-cycle detent rests
             * on both, about as often), not once: a full-cycle knob left halfway through a click
             * sits on the complement too, and taking it as a detent made every click after it
             * count two. Nothing else is learned (a knob left elsewhere mid-click used to restart
             * the set there, and the clicks after it were lost). */
            uint32_t h = fm1_in.enc_home[e];
            if (cur == h && fm1_in.enc_sth[e] < 255u)
                fm1_in.enc_sth[e]++;
            else if (cur == (h ^ 3u) && fm1_in.enc_stc[e] < 255u)
                fm1_in.enc_stc[e]++;
            if (fm1_in.enc_sth[e] >= 200u || fm1_in.enc_stc[e] >= 200u) {   /* the recent past counts */
                fm1_in.enc_sth[e] >>= 1;
                fm1_in.enc_stc[e] >>= 1;
            }
            fm1_in.enc_rest[e] = (uint8_t)(1u << h | (fm1_in.enc_stc[e] >= 3u &&
                                                       fm1_in.enc_stc[e] * 3u >= fm1_in.enc_sth[e] ? 1u << (h ^ 3u) : 0u));
        }
        calm &= fm1_in.enc_still[e] == 255u;
        if (cur == fm1_in.enc_prev[e])
            continue;
        idx = (uint32_t)fm1_in.enc_prev[e] << 2 | cur;
        if ((0x4182u >> idx) & 1u) {
            (*sub)++;
            fm1_in.enc_dir[e] = 1;
        } else if ((0x2814u >> idx) & 1u) {
            (*sub)--;
            fm1_in.enc_dir[e] = -1;
        } else {                                   /* both lines changed: a state skipped (a flick) */
            *sub = (int8_t)(*sub + 2 * fm1_in.enc_dir[e]);   /* two more the way it was going */
        }
        fm1_in.enc_prev[e] = (uint8_t)cur;
        if ((fm1_in.enc_rest[e] >> cur) & 1u) {    /* back on a detent */
            if (*sub >= 2)
                fm1_in.enc_steps[e]++;
            else if (*sub <= -2)
                fm1_in.enc_steps[e]--;
            *sub = 0;
        }
    }
    fm1_in.frames++;
    fm1__calm = (uint8_t)calm;
    fm1__moved = 0;
}

/* one column per call, from a timer ISR (see top) */
static uint8_t fm1__tick_col, fm1__sr_moves;     /* (.._moves: the shift register holds what the tick before put there) */
#ifndef FM1_INPUT_FRAME
#define FM1_INPUT_FRAME() fm1__frame()              /* (x0x.c: by address, the tick runs from RAM) */
#endif
static inline __attribute__((always_inline)) void fm1_input_tick(void)
{
    uint32_t p = fm1__tick_col, n = p + 1u == FM1_NCOL ? 0u : p + 1u;
    fm1__led_lines(0);
    {
        const uint8_t now = (uint8_t)fm1__rows();  /* column p has been latched one tick */
        fm1__moved |= now ^ fm1_in.raw[p];
        fm1_in.raw[p] = now;
    }
    /* The register still holds the last column's word, its one low bit a place short of this column's: one clock moves it there, and a
     * new low bit at column 0 (the last column's goes on to 11 and 12, which are low with 0 and 1). At column 2, where that one has to
     * go, the whole word. Sixteen clocks each time took several microseconds, 10,000 times a second, in the middle of the render. */
    const uint32_t whole = n == 2u || !fm1__sr_moves;
    uint32_t w = 0xFFFFu ^ (n < 2u ? 0x801u : 1u) << n, bits = 16;
    if (!whole) {                                  /* (only its last bit) */
        w <<= 15;
        bits = 1;
    }
    fm1__sr_moves |= n == 2u;
    fm1__sr_bits(w, bits);
    fm1__led_lines(fm1_led[n] | (fm1_led_dim_div && fm1__dim_frame == 0u ? fm1_led_dim[n] : 0u));
    fm1__tick_col = (uint8_t)n;
    if (n == 0u) {
        if (++fm1__dim_frame >= fm1_led_dim_div)
            fm1__dim_frame = 0;
        if (fm1__moved | !fm1__calm)
            FM1_INPUT_FRAME();
        else                                       /* every key, button and knob as it was, and at rest for longer than is counted: */
            fm1_in.frames++;                       /* the frame would change nothing else */
    }
}

/* main-loop critical section against fm1_input_tick (main loop only: it
 * re-enables interrupts unconditionally) */
static inline uint32_t fm1__lock(void)
{
    __asm__ volatile("cli" ::: "memory");
    return 0;
}
static inline void fm1__unlock(uint32_t v)
{
    (void)v;
    __asm__ volatile("csync\n\tsti" ::: "memory");
}

/* detent steps turned since the last call, + = clockwise */
static int32_t fm1_enc_take(uint32_t e)
{
    uint32_t k = fm1__lock();
    int32_t s = fm1_in.enc_steps[e];
    fm1_in.enc_steps[e] = 0;
    fm1__unlock(k);
    return s;
}

static uint32_t fm1_input_edges(uint32_t *released)
{
    uint32_t k = fm1__lock();
    uint32_t p = fm1_in.pressed;
    if (released)
        *released = fm1_in.released;
    fm1_in.pressed = fm1_in.released = 0;
    fm1__unlock(k);
    return p;
}

static uint32_t fm1_input_note_edges(void)
{
    uint32_t k = fm1__lock();
    uint32_t p = fm1_in.notes_pressed;
    fm1_in.notes_pressed = 0;
    fm1__unlock(k);
    return p;
}

/* LED of key id (button 0..13 or note key 14..40) */
static void fm1_led_key(uint32_t id, int on)
{
    uint32_t p, r;
    for (p = 0; p < FM1_NCOL; p++)
        for (r = 1; r < 5u; r++)
            if (FM1_KEYMAP[r][p] == (int8_t)id) {
                if (on)
                    fm1_led[p] |= (uint8_t)(1u << r);
                else
                    fm1_led[p] &= (uint8_t)~(1u << r);
            }
}
