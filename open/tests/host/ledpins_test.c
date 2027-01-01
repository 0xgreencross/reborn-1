/* SPDX-License-Identifier: GPL-3.0-only */
/* The keys' lights at the last step before the hardware. The screens' own code runs (x0x_host.c); what it asks for goes through the
 * FM-1's own code: plat_fm1.c's lights (cut out of it into build/gen/leds_fm1.h by run_tests.sh) and hal/fm1_input.h's timer tick,
 * 10,000 times a second. That tick writes to two ports; here every write is watched as the chips behind them would: two shift
 * registers in a row (data PA4, clock PA3, latch PA1), low = that column, and four row lines (PA9, PA10, PH6, PH9), high = lit.
 * A key's light is on while its column is low and its row's line high: that is counted, and nothing else is believed.
 * Cases: stopped, playing, muted, STEPS, SOUND and EDIT of both drum machines, leaving for every other screen while keys flash. */
#include <stdint.h>
static uint32_t *led_reg(uint32_t p, uint32_t r);
static uint32_t led_clock;
#include "../../firmware/hal/fm1_gpio.h"
#undef FM1_PR
#define FM1_PR(p, r) (*(volatile uint32_t *)led_reg(p, r))
#include "../../firmware/hal/fm1_time.h"
#undef FM1_T4_CNT
#define FM1_T4_CNT (led_clock += 24u)
#include "../../firmware/hal/fm1_input.h"
static void dev_plat_leds(uint32_t buttons, uint32_t keys);
static void dev_plat_glow(int on);
static void dev_plat_play_red(int red);
static void dev_plat_keys_dim(uint32_t keys);
#define LED_TEE(call) call
#define main x0x_host_main
#include "../../host/x0x_host.c"
#undef main
static struct { uint8_t btn[NB]; } panel = {{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13}};
#define glow_on dev_glow_on
#define plat_leds dev_plat_leds
#define plat_glow dev_plat_glow
#define plat_play_red dev_plat_play_red
#define plat_keys_dim dev_plat_keys_dim
#include "../../build/gen/leds_fm1.h"
#undef plat_leds
#undef plat_glow
#undef plat_play_red
#undef plat_keys_dim

static int bad;
#define CHECK(c, ...) do { if (!(c)) { if (bad++ < 30) { printf("FAIL %s, part %d: ", VIEW_N[ui.view], ui.part); printf(__VA_ARGS__); printf("\n"); } } } while (0)

/* the chips: seen whenever the code goes to a port again, so each write is seen, one at a time */
static uint32_t port_out[8], port_in[8], port_other, seen_a;
static uint32_t sr, latched = 0xFFFF;
static void chips(void)
{
    const uint32_t a = port_out[FM1_PA], up = a & ~seen_a;
    if (up >> 3 & 1u)
        sr = (sr << 1 | (a >> 4 & 1u)) & 0xFFFFu;
    if (up >> 1 & 1u)
        latched = sr;
    seen_a = a;
}
static uint32_t *led_reg(uint32_t p, uint32_t r)
{
    chips();
    if (r == FM1_IN) {
        port_in[p] = 0xFFFFFFFFu;                        /* (no key pressed: the presses go in through held_btn) */
        return &port_in[p];
    }
    return r == FM1_OUT ? &port_out[p] : &port_other;
}
/* what is lit now: bit key id of every position where a low column meets a high row line; the keyless ones apart */
static uint32_t lit_ids(uint32_t *buttons)
{
    uint32_t k = 0, c, r;
    chips();
    const uint32_t a = port_out[FM1_PA], h = port_out[FM1_PH], row[5] = {0, a >> 9 & 1u, a >> 10 & 1u, h >> 6 & 1u, h >> 9 & 1u};
    *buttons = 0;
    for (c = 0; c < FM1_NCOL; c++)
        for (r = 1; r < 5u; r++)
            if (!(latched >> c & 1u) && row[r]) {
                const int id = FM1_KEYMAP[r][c];
                if (id >= 14)
                    k |= 1u << (id - 14);
                else if (id >= 0)
                    *buttons |= 1u << id;
            }
    return k;
}
/* 0 dark, 1 dim (one frame of four), 2 bright (all four), -1 anything else, for every key; and the worst of the buttons' lights */
static int8_t pin[NKEYS];
static void pins(void)
{
    int n[NKEYS] = {0}, t, i;
    uint32_t b;
    for (t = 0; t < 4 * (int)FM1_NCOL; t++) {
        uint32_t k;
        fm1_input_tick();
        k = lit_ids(&b);
        for (i = 0; i < NKEYS; i++)
            n[i] += k >> i & 1u;
    }
    for (i = 0; i < NKEYS; i++)
        pin[i] = n[i] == 0 ? 0 : n[i] == 1 ? 1 : n[i] == 4 ? 2 : -1;
}
static int asked(int key) { return lit_keys >> key & 1u ? 2 : (int)(dim_keys >> key & 1u); }
static long looks;
static void as_asked(const char *when)
{
    int i;
    pins();
    looks++;
    for (i = 0; i < NKEYS; i++)
        CHECK(pin[i] == asked(i), "%s: key %d is %d at the pins, %d was asked for", when, i, pin[i], asked(i));
}
static void tap(int b) { held_btn |= 1u << b; run_ms(40); held_btn &= ~(1u << b); run_ms(40); }

static const uint16_t PAT[NDRUM] = {0x1111, 0x1010, 0x8421, 0x0001, 0x8000, 0, 0x0030, 0xFFFF, 0x4444, 0x0101, 0x0F0F};
static void fill(int kit)
{
    int d;
    for (d = 0; d < NDRUM; d++)
        cur_pat()->drum[kit].hit[d][0] = PAT[d];
}
static void play(int kit, int view, int mute)
{
    const int sel = 7;
    int d, ms, n[NDRUM] = {0}, was[NDRUM] = {0}, first = -1;
    ui.view = (uint8_t)view;
    ui.part = (uint8_t)kit;
    ui.sel[kit] = (uint8_t)sel;
    fill(kit);
    seq.mute = mute >= 0 ? 1u << (kit * NDRUM + mute) : 0;
    run_ms(200);
    as_asked("stopped");
    for (d = 0; d < NDRUM; d++)                          /* the one being edited bright, those with hits dim, muted dark */
        if (d != mute || d != sel)                       /* (that one blinks) */
            CHECK(pin[BLACK_K[d]] == (d == mute ? 0 : d == sel ? 2 : PAT[d] != 0), "stopped, drum %d is %d", d, pin[BLACK_K[d]]);
    held_btn |= 1u << B_PLAY;
    for (ms = 0; ms < (int)(480000.0f / seq.bpm); ms++) {
        run_ms(1);
        if (ms == 40)
            held_btn &= ~(1u << B_PLAY);
        if (!seq.playing)
            continue;
        first = first < 0 ? ms : first;
        as_asked("playing");
        for (d = 0; d < NDRUM; d++) {
            const int v = pin[BLACK_K[d]];
            n[d] += v == 2 && was[d] != 2;
            was[d] = v;
            if (ms > first + 40)
                CHECK(v == 2 ? d != mute : d == mute && d == sel ? v >= 0 : v == (d == sel), "playing, drum %d is %d between its hits", d, v);
        }
    }
    for (d = 0; d < NDRUM; d++) {
        const int want = d == mute ? 0 : __builtin_popcount(PAT[d]) * 2;
        CHECK(n[d] >= want - (want > 0) && n[d] <= want + (want > 0), "drum %d flashed %d times, not %d", d, n[d], want);
    }
    while (!(hits.on >> (kit * NDRUM) & 0x7FFu) && mute != 7)   /* stop in the middle of a flash */
        run_ms(1);
    held_btn |= 1u << B_PLAY;
    for (ms = 0; ms < 300; ms++) {
        run_ms(1);
        if (ms == 40)
            held_btn &= ~(1u << B_PLAY);
        as_asked("stopping");
    }
    for (d = 0; d < NDRUM; d++)
        if (d != mute || d != sel)
            CHECK(pin[BLACK_K[d]] == (d == mute ? 0 : d == sel ? 2 : PAT[d] != 0), "stopped again, drum %d is %d", d, pin[BLACK_K[d]]);
}

/* leave STEPS for another screen while keys flash: from its first picture on, the pins show what that screen shows with no hit at all */
static int slowest;
static int alike(void)                                   /* the lights now, and with no hits lit: the same? */
{
    const uint32_t b = lit_btn, k = lit_keys, d = dim_keys, on = hits.on;
    uint32_t k0, d0;
    hits.on = 0;
    leds();
    k0 = lit_keys, d0 = dim_keys;
    hits.on = on;
    plat_keys_dim(d);                                    /* (as it was) */
    plat_leds(b, k);
    return k == k0 && d == d0;
}
static void leave(int kit, int view, int part, int button)
{
    int ms, late = 0, seen = 0;
    ui.view = V_STEPS;
    ui.part = (uint8_t)kit;
    ui.sel[kit] = 7;
    run_ms(100);
    while (!(hits.on >> (kit * NDRUM) & 0x7Fu))
        run_ms(1);
    as_asked("before leaving");
    if (button >= 0)
        held_btn |= 1u << button;
    else {
        ui.view = (uint8_t)view;
        ui.part = (uint8_t)part;
    }
    for (ms = 0; ms < 700; ms++) {
        run_ms(1);
        if (ms == 40 && button >= 0)
            held_btn &= ~(1u << button);
        as_asked("after leaving");
        if (button >= 0 && ui.view == V_STEPS && ms < 80)
            continue;                                    /* (a button goes there on its release) */
        if (!seen++)
            late = ms;
        if (!alike()) {
            CHECK(ms - late < 40, "left %d ms ago, and hits still light its keys", ms - late);
            slowest = ms - late + 1 > slowest ? ms - late + 1 : slowest;
        }
    }
    if (button >= 0)
        CHECK(ui.view == view, "the button did not go to screen %d", view);
}
int main(void)
{
    static const uint8_t OUT[] = {V_LIVE, V_MUTES, V_PUNCH, V_SPEC, V_SONG, V_STRIP, V_LINE, V_GLO, V_REV, V_DLY, V_MASTER, V_WIRES, V_PERF};
    int kit, i;
    led_pos_init();
    fm1_input_init();
    for (i = 0; i < 3 * (int)FM1_NCOL; i++)              /* (the register's first words) */
        fm1_input_tick();
    boot();
    run_ms(300);
    for (kit = 0; kit < NKIT; kit++) {
        play(kit, V_STEPS, -1);
        play(kit, V_SOUND, -1);
        play(kit, V_EDIT, -1);
        play(kit, V_STEPS, 0);
        play(kit, V_SOUND, 7);
        play(kit, V_EDIT, 2);
    }
    seq.mute = 0;
    fill(0);
    fill(1);
    ui.view = V_STEPS;
    tap(B_PLAY);
    for (kit = 0; kit < NKIT; kit++) {
        for (i = 0; i < (int)sizeof OUT; i++)
            leave(kit, OUT[i], kit, -1);
        leave(kit, V_LIVE, kit, B_HOME);
        leave(kit, V_GLO, kit, B_GLO);
        for (i = NKIT; i < NPARTS; i++) {                /* the 303s' own steps */
            leave(kit, V_STEPS, i, -1);
            leave(kit, V_SOUND, i, -1);
        }
    }
    printf("%ld looks at the pins; a screen left shows its keys' hits for %d ms at most\nledpins: %s\n", looks, slowest, bad ? "FAILED" : "ok");
    return bad != 0;
}
