/* SPDX-License-Identifier: GPL-3.0-only */
/* Bluetooth MIDI on the FM-1: the glue between the BLE stack (ble/, Henri David's, from Optimist by way of fm1-base;
 * the radio in hal/fm1_ble*.h) and ReBorn-1. After fm1-base's device/bt_own.c (Charles Vestal, MPL-2.0).
 *
 * The FM-1 is the peripheral, one link at a time: a computer, tablet or phone connects to "ReBorn-1 XXXX" and gets
 * the MIDI the USB port has, both ways, and the rack protocol (app/rackproto.c). The stack has no task: it runs in the
 * radio's two interrupts, above the audio and below the 10 kHz timer, and meets the rest through rings with one
 * writer and one reader each:
 *   bm_q   notes, CCs ... in     BLE interrupts -> audio interrupt (plat_midi_in)
 *   bc_q   the transport in      the same, each let out at its sender's time (ble/ble_clock.c)
 *   br_q   rack requests in      BLE interrupts -> main loop (ed_service)
 *   bo_q   MIDI out              audio interrupt -> BLE interrupts
 *   bs_q   SysEx out             main loop, whole frames -> BLE interrupts
 *
 * The radio measures its own calibration at each start (~0.5 s): at power-on before the audio runs, else (switched on
 * in GLO later) while the pattern is stopped, with the render held. A start that crashed or hung is not tried again
 * before the next power-on. Part of the unity build. */
#ifndef BLE_DEVICE_NAME
#define BLE_DEVICE_NAME "ReBorn-1"
#endif
#define BLE_NAME_SEP " "
#define BLE_DIAG 0
/* the interval asked for: 15 ms, else 15..30, with a timeout of 2 s. Apple's hosts take nothing under 15 ms, no range
 * narrower than 15 ms but 15 itself, and no timeout under 2 s: a Mac refused the stack's own 7.5..11.25 ms, 1 s, and
 * stayed at 30 ms, too seldom for a quick clock in a busy band (measure/round13) */
#define BLE_CONN_MIN 12u
#define BLE_CONN_MAX 12u
#define BLE_CONN_TIMEOUT 200u
#define BLE_CONN_RETRY_MIN 12u
#define BLE_CONN_RETRY_MAX 24u
#define BLE_LL_ENC 1                              /* pairing (Just Works): Windows and Android may ask for it */
#define BLE_SMP_LEGACY 1
#define BLE_HW_IRQ_PRIO 4                         /* the audio 3, the timer 5: a new link is to be set up within 1.25 ms of its request */
#ifndef BLE_STACK_C
#define BLE_STACK_C "ble/ble_stack.c"             /* (tests/bt/ble_fm1_test.c: a stand-in) */
#endif
#include BLE_STACK_C
#include "ble/ble_clock.c"

enum { BT_OFF, BT_WAIT, BT_FAILED, BT_READY, BT_LINKED };   /* bt_state(): the last two advertising and connected */

/* ---- kept in the flash (OBJ_BLE): our address and the last device paired */
#define BT_MAGIC 0x31544252u                      /* "RBT1" */
static struct {
    uint32_t magic;
    uint8_t addr[6], bonded, pad;
    uint8_t rand[8], ltk[16];
    uint16_t ediv, pad2;
} bt_keep;
static volatile uint8_t bt_dirty;                 /* to be saved by the main loop, in silence */

/* ---- a start that never ended (RAM a reset keeps) */
#define BT_RUN 0x4E555242u
#define BT_BAD 0x44414242u
static uint32_t bt_run __attribute__((section(".noinit")));

static uint8_t bt_want, bt_up, bt_no;             /* switched on; the radio runs; the last start failed */
static volatile uint8_t bt_quiet;                 /* the render holds: the radio calibrates */
static volatile uint8_t bt_link, bt_midi;         /* connected; it listens to our MIDI */
static volatile uint8_t bt_gone;                  /* a link ended (the rack's subscription goes with it) */

/* ---- in */
#define BMQ 64u
#define BCQ_IN 64u                                /* (a second and more of clock at 140 BPM: after a gap of the radio they
                                                   * come all at once, and one lost here is a step out for good) */
#define BRQ 16u
#ifndef RKQ_LAST
#define RKQ_LAST 75u                              /* (usb.c's; a test has none) */
#endif
#define BRQ_LEN 11u                               /* as usb.c RKQ_LEN */
static uint32_t bm_q[BMQ] X0X_POOL;
static volatile uint32_t bm_w, bm_r;
static struct { uint32_t pkt, at, ts; } bc_q[BCQ_IN] X0X_POOL;
static volatile uint32_t bc_w, bc_r;
static uint8_t br_q[BRQ][BRQ_LEN + 1u] X0X_POOL;
static volatile uint32_t br_w, br_r;
static bj_t bt_bj;
static bf_t bt_bf;

static struct { uint8_t b[BRQ_LEN], n, on; } bt_sx;   /* the SysEx coming in, from its command on */
static void bt_sx_byte(uint32_t c)
{
    static const uint8_t HEAD[4] = {0xF0, 0x7D, 0x46, 0x4C};
    if (c == 0xF0u)
        bt_sx.on = 1, bt_sx.n = 0;                /* on: 1-4 the header matched so far, 5 inside */
    else if (!bt_sx.on)
        return;
    else if (c >= 0x80u) {
        if (c == 0xF7u && bt_sx.on == 5u && bt_sx.n && bt_sx.b[0] >= 40u && bt_sx.b[0] <= RKQ_LAST && br_w - br_r < BRQ) {
            uint8_t *q = br_q[br_w % BRQ];
            uint32_t i;
            q[0] = bt_sx.n;
            for (i = 0; i < bt_sx.n; i++)
                q[1u + i] = bt_sx.b[i];
            RING_PUBLISH();
            br_w++;
        }
        bt_sx.on = 0;
    } else if (bt_sx.on < 4u)
        bt_sx.on = c == HEAD[bt_sx.on] ? (uint8_t)(bt_sx.on + 1u == 4u ? 5u : bt_sx.on + 1u) : 0u;
    else if (bt_sx.n < BRQ_LEN)
        bt_sx.b[bt_sx.n++] = (uint8_t)c;
    else
        bt_sx.on = 0;                             /* longer than any request */
}

BLE_API void ble_app_midi_in(uint32_t pkt, uint16_t ts, uint16_t last_ts)
{
    static const uint8_t SX[4] = {3, 1, 2, 3};    /* CIN 4..7: the bytes of a SysEx packet */
    uint32_t cin = pkt & 15u, st = pkt >> 8 & 0xFFu, i;
    (void)last_ts;
    if (cin >= 4u && cin <= 7u && !(cin == 5u && st >= 0xF1u && st != 0xF7u)) {
        for (i = 0; i < SX[cin - 4u]; i++)
            bt_sx_byte(pkt >> (8u + 8u * i) & 0xFFu);
        return;
    }
    if (st == 0xF8u || (st >= 0xFAu && st <= 0xFCu)) {
        uint32_t now = fm1_ms, raw;
        (void)bj_hold(&bt_bj, now, ts, ble_ll_interval() * 5u / 4u + 4u, &raw);
        if (bc_w - bc_r < BCQ_IN) {
            bc_q[bc_w % BCQ_IN].pkt = pkt & ~0xF0u;
            bc_q[bc_w % BCQ_IN].at = now;
            bc_q[bc_w % BCQ_IN].ts = ts;
            RING_PUBLISH();
            bc_w++;
        }
        return;
    }
    if (bm_w - bm_r < BMQ) {
        bm_q[bm_w % BMQ] = pkt & ~0xF0u;          /* cable 0, as from USB */
        RING_PUBLISH();
        bm_w++;
    }
}
static int bt_midi_in(uint32_t *pkt)              /* the audio interrupt: 1 = got one */
{
    while (bc_r != bc_w) {
        uint32_t p = bc_q[bc_r % BCQ_IN].pkt, ts = bc_q[bc_r % BCQ_IN].ts, tick = (p >> 8 & 0xFFu) == 0xF8u;
        if (!(tick && bf_played(&bt_bf, &bt_bj, fm1_ms, ts)) && !bj_due(&bt_bj, fm1_ms, bc_q[bc_r % BCQ_IN].at, ts))
            break;
        RING_PUBLISH();
        bc_r++;
        if (!tick)
            bf_stop(&bt_bf, &bt_bj);                      /* (Start, Stop: what was played ahead no longer counts) */
        else if (!bf_tick(&bt_bf, &bt_bj, fm1_ms, ts))
            continue;
        *pkt = p;
        return 1;
    }
    if (bt_link && bf_miss(&bt_bf, &bt_bj, fm1_ms)) {
        *pkt = 0xF80Fu;
        return 1;
    }
    if (bm_r == bm_w)
        return 0;
    *pkt = bm_q[bm_r % BMQ];
    RING_PUBLISH();
    bm_r++;
    return 1;
}
static const uint8_t *bt_request(uint32_t *n)     /* the main loop: the oldest rack request, or 0; bt_request_done */
{
    const uint8_t *q = br_q[br_r % BRQ];
    if (br_r == br_w)
        return 0;
    *n = q[0];
    return q + 1;
}
static void bt_request_done(void)
{
    RING_PUBLISH();
    br_r++;
}

/* ---- out */
#define BOQ 64u
#define BSQ 128u
#define BS_REPLY 54u                              /* the longest reply (rackproto.c rk_out[160]), packets */
static uint32_t bo_q[BOQ] X0X_POOL, bs_q[BSQ] X0X_POOL;
static uint16_t bo_ms[BOQ] X0X_POOL;
static volatile uint32_t bo_w, bo_r, bs_w, bs_r;
static uint8_t bt_from_sx, bt_in_sx;              /* the packet peeked is bs_q's; a frame of it is half sent */
static uint32_t bt_out_ms;                        /* the last packet's time: a BLE packet's times never go back */

static void bt_midi_out(uint32_t pkt)             /* beside midi_out_event (usb.c): the audio interrupt, or the main loop
                                                   * with the interrupts off */
{
    if (bt_midi && bo_w - bo_r < BOQ) {
        bo_q[bo_w % BOQ] = pkt;
        bo_ms[bo_w % BOQ] = (uint16_t)fm1_ms;
        RING_PUBLISH();
        bo_w++;
    }
}
static int bt_midi_out_room(void) { return bt_midi ? (int)(BOQ - (bo_w - bo_r)) : (int)BOQ; }
/* a whole SysEx frame, from the main loop; never waits. keep: packets to leave free (a push leaves a reply's room).
 * 0 = queued, -1 = no room, or nobody listens */
static int bt_sysex(const uint8_t *p, uint32_t n, uint32_t keep)
{
    uint32_t w = bs_w, i;
    if (!bt_midi || BSQ - (w - bs_r) < (n + 2u) / 3u + keep)
        return -1;
    for (i = 0; i < n; i += 3u) {
        uint32_t k = n - i;
        bs_q[w++ % BSQ] = (k > 3u ? 4u : 4u + k) | (uint32_t)p[i] << 8 | (k > 1u ? (uint32_t)p[i + 1u] << 16 : 0u) |
                          (k > 2u ? (uint32_t)p[i + 2u] << 24 : 0u);
    }
    RING_PUBLISH();
    bs_w = w;                                     /* the frame whole: the interrupts never see half of one */
    return 0;
}
static int bt_reply_room(void) { return BSQ - (bs_w - bs_r) >= BS_REPLY; }

BLE_API int ble_app_midi_peek(uint32_t *pkt, uint32_t *t_ms)
{
    uint32_t now = fm1_ms, t;
    if (bo_r != bo_w && !bt_in_sx) {
        *pkt = bo_q[bo_r % BOQ];
        t = now - (uint16_t)((uint16_t)now - bo_ms[bo_r % BOQ]);
        bt_from_sx = 0;
    } else if (bs_r != bs_w) {
        *pkt = bs_q[bs_r % BSQ];
        t = now;
        bt_from_sx = 1;
    } else
        return 0;
    if ((int32_t)(t - bt_out_ms) < 0)
        t = bt_out_ms;
    *t_ms = bt_out_ms = t;
    return 1;
}
BLE_API void ble_app_midi_pop(void)
{
    if (bt_from_sx) {
        bt_in_sx = (bs_q[bs_r % BSQ] & 15u) == 4u;
        RING_PUBLISH();
        bs_r++;
    } else {
        RING_PUBLISH();
        bo_r++;
    }
}

BLE_API void ble_app_state(void)                  /* BLE interrupts, or the main loop with them held */
{
    uint8_t link = (uint8_t)(ble_connected() != 0), midi = (uint8_t)(ble_midi_ready() != 0);
    if (!midi) {                                  /* nothing stale for the next one */
        bo_r = bo_w;
        bs_r = bs_w;
        bt_in_sx = bt_from_sx = 0;
        if (bt_midi)
            bt_gone = 1;
    }
    if (!link)
        bt_sx.on = 0;
    bt_link = link;
    bt_midi = midi;
}
BLE_API void ble_app_bond(const uint8_t rand[8], uint16_t ediv, const uint8_t ltk[16])
{
    ble_cpy(bt_keep.rand, rand, 8);
    ble_cpy(bt_keep.ltk, ltk, 16);
    bt_keep.ediv = ediv;
    bt_keep.bonded = 1;
    bt_dirty = 1;
}
BLE_API void ble_app_peer_id(const uint8_t irk[16], const uint8_t addr[6], uint8_t addr_rand)
{
    (void)irk, (void)addr, (void)addr_rand;       /* (a device that comes back is known by EDIV and Rand) */
}

/* ---- start and stop */
static void bt_boot(int bad)                      /* once, before the vectors are locked; bad: the last start failed */
{
    fm1_ble_crumb_boot();
    bt_no = bad || bt_run == BT_RUN || bt_run == BT_BAD; /* a start did not end, and the power has been on since */
    bt_run = bt_run == BT_RUN || bt_run == BT_BAD ? BT_BAD : 0;
    fm1_ble_irq_attach(BLE_HW_IRQ_PRIO);
    fm1_ble_irqs_hold(1);
}
static void bt_radio(void)                        /* ~0.5 s: the radio up, calibrated, advertising */
{
    /* the SDK board's constants: crystal load, PA bias, no per-rate gains. The rest is measured (fm1_rf_cal_on) */
    static const struct ble_rf_trims TRIMS = {{0x0B, 0x0B}, {1, 7, 4, 7, 11, 1, 7}, {0}, {0}};
    if (bt_up)
        return;
    bt_run = BT_RUN;
    if (plat_store_load(OBJ_BLE, &bt_keep, sizeof bt_keep) != (int)sizeof bt_keep || bt_keep.magic != BT_MAGIC ||
        bt_keep.addr[5] >> 6 != 3u) {
        ble_zero((uint8_t *)&bt_keep, sizeof bt_keep);
        bt_keep.magic = BT_MAGIC;
    }
    fm1_rf_cal_on = 1;
    ble_hw_wl82_start(&TRIMS);
    if (!bt_keep.addr[5]) {                       /* the first time: a random static address (Core Vol 6 Part B
                                                   * 1.3.2.1), kept from then on; the name ends in its last digits */
        uint32_t a = fm1_ble_rng32() ^ fm1_ticks() * 2654435761u, b;
        fm1_delay_us(50);
        b = fm1_ble_rng32() ^ fm1_ticks() * 2246822519u;
        ble_cpy(bt_keep.addr, (const uint8_t *)&a, 4);
        bt_keep.addr[4] = (uint8_t)b;
        bt_keep.addr[5] = (uint8_t)(b >> 8 | 0xC0u);
        bt_dirty = 1;
    }
    ble_init(bt_keep.addr, 1);
    if (bt_keep.bonded)
        ble_host_set_key(bt_keep.rand, bt_keep.ediv, bt_keep.ltk);
    bt_up = 1;
    ble_enable(1);                                /* (the interrupts are held) */
    fm1_ble_irqs_hold(0);
    bt_run = 0;
}
static void bt_set(int on)                        /* GLO > BLUETOOTH, and at power-on */
{
    bt_want = (uint8_t)(on != 0);
    if (!on && bt_no) {
        bt_no = 0;                                /* off and on again: another try */
        bt_run = 0;
    }
    if (bt_up) {
        fm1_ble_irqs_hold(1);
        ble_enable(on);
        fm1_ble_irqs_hold(0);
    }
}
static int bt_state(void)
{
    return !bt_want ? BT_OFF : bt_no ? BT_FAILED : !bt_up ? BT_WAIT : bt_midi ? BT_LINKED : BT_READY;
}
static uint32_t bt_name(char *b, uint32_t max)    /* "ReBorn-1 1A2B"; nothing before the first start */
{
    const uint8_t *p;
    uint32_t n = bt_up ? ble_gap_name(&p) : 0u, i;
    for (i = 0; i < n && i + 1u < max; i++)
        b[i] = (char)p[i];
    b[i] = 0;
    return i;
}
/* the main loop's turn. silent: stopped and nothing sounds */
static void bt_poll(int silent)
{
    if (bt_want && !bt_up && !bt_no && silent) {  /* switched on after the start: the render holds meanwhile */
        bt_quiet = 1;
        bt_radio();
        bt_quiet = 0;
    }
    if (bt_dirty && silent) {
        bt_dirty = 0;
        (void)plat_store_save(OBJ_BLE, &bt_keep, sizeof bt_keep);
    }
}
