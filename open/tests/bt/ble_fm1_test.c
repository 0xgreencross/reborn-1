/* SPDX-License-Identifier: GPL-3.0-only */
/* Bluetooth's glue (firmware/src/ble_fm1.c) and the rack protocol's two wires (app/rackwire.c), over a stand-in for the
 * stack: what comes in reaches the audio interrupt or the rack, the clock at its sender's pace; what goes out keeps its
 * order, whole SysEx frames never broken by a note; a start that crashed is not tried again; a link gone takes its
 * subscription with it. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
#define X0X_POOL
static volatile uint32_t fm1_ms;

/* ---- the stand-in */
#include "ble_util.h"
struct ble_rf_trims { uint8_t x106[2], x107[7], x108[20], x187[68]; };
static int conn, ready, enabled, held, started, crash, key_set;
static uint8_t init_addr[6];
#define BLE_API static
BLE_API int ble_connected(void) { return conn; }
BLE_API int ble_midi_ready(void) { return ready; }
BLE_API void ble_enable(int on) { enabled = on; }
BLE_API void ble_init(const uint8_t a[6], uint8_t r) { (void)r; memcpy(init_addr, a, 6); }
BLE_API uint8_t ble_gap_name(const uint8_t **p) { *p = (const uint8_t *)"ReBorn-1 ABCD"; return 13; }
BLE_API void ble_host_set_key(const uint8_t r[8], uint16_t e, const uint8_t l[16]) { (void)r, (void)e, (void)l; key_set++; }
static uint8_t fm1_rf_cal_on;
static void fm1_ble_crumb_boot(void) {}
static void fm1_ble_irq_attach(uint32_t p) { (void)p; }
static void fm1_ble_irqs_hold(int h) { held = h; }
static uint32_t rng = 7;
static uint32_t fm1_ble_rng32(void) { return rng = rng * 1103515245u + 12345u; }
static uint32_t fm1_ticks(void) { return fm1_ms * 24000u; }
static void fm1_delay_us(uint32_t n) { (void)n; }
#include <setjmp.h>
static jmp_buf died;
static void ble_hw_wl82_start(const struct ble_rf_trims *t)
{
    (void)t;
    if (crash)
        longjmp(died, 1);
    started++;
}
enum { OBJ_BLE = 8 };
static uint8_t flash[128];
static int flash_n = -1, saves;
static int plat_store_load(uint32_t o, void *d, uint32_t max)
{
    (void)o;
    if (flash_n > 0)
        memcpy(d, flash, (uint32_t)flash_n < max ? (uint32_t)flash_n : max);
    return flash_n;
}
static int plat_store_save(uint32_t o, const void *s, uint32_t n) { (void)o; memcpy(flash, s, n); flash_n = (int)n; saves++; return 0; }
#define BLE_STACK_C "ble_util.h"
static uint16_t ble_ll_interval(void) { return 24; }   /* 30 ms, a Mac's */
#include "ble_fm1.c"

/* ---- the rack's side */
#define SXQ 128u
static volatile uint32_t so_w, so_r;
static struct { uint8_t config, suspended; } usb;
static int usb_sent;
static int ota_wire_send(const uint8_t *p, uint32_t n) { (void)p; usb_sent++; so_w += (n + 2u) / 3u; return 0; }
static uint8_t rk_from, rk_subs[2], rk_sub;
static void rk_drop(uint32_t l) { rk_subs[l] = 0; rk_sub = rk_subs[0] | rk_subs[1]; }
static uint8_t got[64][16];
static uint32_t ngot, got_n[64];
static uint32_t reply_len = 20;
static void rk_wire_reply(const uint8_t *p, uint32_t n);
static void rk_handle(const uint8_t *a, uint32_t n)
{
    uint8_t f[160];
    uint32_t i;
    memcpy(got[ngot % 64u], a, n);
    got_n[ngot++ % 64u] = n;
    if (a[0] == 51)
        rk_subs[rk_from] = a[1];
    f[0] = 0xF0;
    for (i = 1; i < reply_len - 1u; i++)
        f[i] = (uint8_t)(i & 127u);
    f[reply_len - 1u] = 0xF7;
    rk_wire_reply(f, reply_len);
}
#include "app/rackwire.c"

static int fails;
static void check(const char *what, int ok) { printf("%-70s %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }
static void sx_in(const uint8_t *p, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i += 3) {
        uint32_t k = n - i, c = k > 3 ? 4 : 4 + k;
        ble_app_midi_in(c | p[i] << 8 | (k > 1 ? p[i + 1] << 16 : 0) | (k > 2 ? (uint32_t)p[i + 2] << 24 : 0), 0, 0);
    }
}
static uint32_t sx_out(uint8_t *o, uint32_t max)   /* one whole frame taken by the stack; 0: something else came */
{
    uint32_t n = 0, pkt, t, i;
    while (ble_app_midi_peek(&pkt, &t)) {
        uint32_t c = pkt & 15u, k = c == 4u ? 3u : c - 4u;
        if (c < 4u || c > 7u)
            return 0;
        ble_app_midi_pop();
        for (i = 0; i < k && n < max; i++)
            o[n++] = (uint8_t)(pkt >> (8u + 8u * i));
        if (c != 4u)
            break;
    }
    return n;
}

int main(void)
{
    uint8_t o[256];
    uint32_t pkt, t, i, n, last;
    static const uint8_t HELLO[] = {0xF0, 0x7D, 0x46, 0x4C, 40, 1, 0xF7};
    static const uint8_t SET[] = {0xF0, 0x7D, 0x46, 0x4C, 43, 1, 2, 3, 4, 0xF7};
    static const uint8_t SUB[] = {0xF0, 0x7D, 0x46, 0x4C, 51, 5, 0xF7};
    static const uint8_t OTHER[] = {0xF0, 0x7E, 0x46, 0x4C, 43, 1, 2, 0xF7}, LONG[24] = {0xF0, 0x7D, 0x46, 0x4C, 43};
    static const uint8_t UPD[] = {0xF0, 0x7D, 0x46, 0x4C, 11, 1, 0xF7};

    /* ---- starting */
    bt_run = 0xDEADBEEF;                          /* RAM noise at power-on */
    bt_boot(0);
    bt_set(1);
    check("on, not started: waits", bt_state() == BT_WAIT && held);
    bt_poll(0);
    check("not while something sounds", !started);
    bt_poll(1);
    check("starts in silence, advertises, interrupts let go", started == 1 && enabled && !held && bt_state() == BT_READY && !bt_quiet);
    check("a random static address, saved", (init_addr[5] >> 6) == 3 && saves == 1 && !bt_run);
    bt_poll(1);
    check("one start, one save", started == 1 && saves == 1);
    bt_set(0);
    check("off", !enabled && !held && bt_state() == BT_OFF);
    bt_set(1);
    check("on again without a new start", enabled && started == 1);

    /* ---- in */
    conn = 1, ble_app_state();
    ready = 1, ble_app_state();
    check("linked", bt_state() == BT_LINKED);
    ble_app_midi_in(0x7F3C9009u, 5, 5);
    check("a note reaches the audio interrupt", bt_midi_in(&pkt) && pkt == 0x7F3C9009u && !bt_midi_in(&pkt));
    sx_in(HELLO, sizeof HELLO), sx_in(OTHER, sizeof OTHER), sx_in(LONG, sizeof LONG), sx_in(UPD, sizeof UPD), sx_in(SET, sizeof SET);
    check("SysEx is not MIDI for the engine", !bt_midi_in(&pkt));
    bt_rack_service();
    check("the rack's requests, no others", ngot == 2 && got_n[0] == 2 && got[0][0] == 40 && got_n[1] == 5 && got[1][0] == 43 && got[1][4] == 4);
    check("replies whole, back over Bluetooth", sx_out(o, sizeof o) == 20 && o[0] == 0xF0 && o[19] == 0xF7 && sx_out(o, sizeof o) == 20 && !usb_sent);
    /* sixteen long requests at once: none lost, none answered without room */
    ngot = 0, reply_len = 160;
    for (i = 0; i < 16; i++)
        sx_in(SET, sizeof SET);
    for (i = 0, n = 0; i < 40 && n < 16; i++) {
        bt_rack_service();
        while (sx_out(o, sizeof o) == 160)
            n++;
    }
    check("16 requests back to back: 16 replies of 160 bytes", ngot == 16 && n == 16);
    /* the clock: sent every 20 ms, arriving in clumps of 40 */
    for (i = 0; i < 100; i++) {
        fm1_ms = 10000 + i * 40;
        ble_app_midi_in(0xF80F, (uint16_t)((i * 40) & 8191), 0);
        ble_app_midi_in(0xF80F, (uint16_t)((i * 40 - 20) & 8191), 0);
        if (i < 99)
            while (bt_midi_in(&pkt)) ;
    }
    for (n = 0; bt_midi_in(&pkt); n++) ;
    check("clock not due stays, clock due goes", n > 0 && bc_r != bc_w);
    fm1_ms += 500;
    while (bt_midi_in(&pkt)) ;
    check("all of it in the end", bc_r == bc_w);

    /* ---- out */
    fm1_ms = 65530;                               /* across the ring's 16-bit milliseconds */
    bt_midi_out(0x7F3C9009u);
    fm1_ms = 65540;
    check("a note's own time", ble_app_midi_peek(&pkt, &t) && pkt == 0x7F3C9009u && t == 65530);
    ble_app_midi_pop();
    for (i = 0; i < 10; i++)
        o[i] = (uint8_t)i;
    o[0] = 0xF0, o[9] = 0xF7;
    check("a frame queued", bt_sysex(o, 10, 0) == 0);
    ble_app_midi_peek(&pkt, &t), ble_app_midi_pop();
    bt_midi_out(0x003C8008u);
    n = 1;
    while (ble_app_midi_peek(&pkt, &t) && (pkt & 15) != 8)
        ble_app_midi_pop(), n++;
    check("a note waits for the frame's end", n == 4 && (pkt & 15) == 8);
    ble_app_midi_pop();
    for (i = 0; i < 5000; i++) {                  /* times never go back, whatever is mixed */
        last = bt_out_ms;
        fm1_ms += rng % 3;
        if (fm1_ble_rng32() >> 16 & 1) bt_midi_out(0x003C8008u);
        if (fm1_ble_rng32() >> 16 & 1) (void)bt_sysex(o, 10, 0);
        if (ble_app_midi_peek(&pkt, &t)) {
            if ((int32_t)(t - last) < 0 || t > fm1_ms)
                break;
            ble_app_midi_pop();
        }
    }
    check("the times out never go back", i == 5000);
    while (ble_app_midi_peek(&pkt, &t)) ble_app_midi_pop();

    /* ---- pushes over both */
    usb.config = 1, usb_sent = 0, so_r = so_w, reply_len = 20;
    check("nobody subscribed: kept", rk_wire_push(o, 10) < 0);
    sx_in(SUB, sizeof SUB);
    bt_rack_service();
    (void)sx_out(got[0], 160);
    check("Bluetooth alone", rk_wire_push(o, 10) == 0 && !usb_sent && sx_out(got[0], 16) == 10);
    rk_subs[0] = 1;
    check("both", rk_wire_push(o, 10) == 0 && usb_sent == 1 && sx_out(got[0], 16) == 10);
    so_w = so_r + SXQ, usb_sent = 0;
    check("one full: neither gets it", rk_wire_push(o, 10) < 0 && bs_r == bs_w);
    fm1_ms += 1500;
    (void)rk_wire_push(o, 10);
    check("a second without room: let go, the other goes on", !rk_subs[0] && rk_subs[1] == 5 && rk_wire_push(o, 10) == 0);
    for (n = 0; rk_wire_push(o, 10) == 0; n++) ;
    check("pushes leave a reply's room", bt_reply_room() && n > 5);
    conn = ready = 0, ble_app_state();
    bt_rack_service();
    check("the link gone: its subscription and its queue too", !rk_subs[1] && bs_r == bs_w && bt_sysex(o, 10, 0) < 0);

    /* ---- pairing kept; a start that crashes */
    {
        uint8_t r[8] = {1}, k[16] = {2};
        ble_app_bond(r, 77, k);
        bt_poll(1);
        bt_up = 0, memset(&bt_keep, 0, sizeof bt_keep);
        n = init_addr[0];
        bt_poll(1);
        check("the pairing and the address come back", key_set == 1 && bt_keep.ediv == 77 && init_addr[0] == n && saves == 2);
    }
    bt_up = 0, crash = 1;
    if (!setjmp(died))
        bt_poll(1);
    bt_quiet = 0, crash = 0, started = 0;
    bt_boot(0);
    bt_poll(1);
    check("a start that crashed is not tried again", !started && bt_state() == BT_FAILED);
    bt_boot(0);
    check("nor after another reset", bt_state() == BT_FAILED);
    bt_set(0), bt_set(1), bt_poll(1);
    check("off and on in GLO: another try", started == 1 && bt_state() == BT_READY);
    printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
