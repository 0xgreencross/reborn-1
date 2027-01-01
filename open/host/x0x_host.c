/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X on the host: the whole app — UI, project, engine, sequencer, every DSP part — run
 * against a simulated FM-1 driven by a script. Audio goes to a WAV, the screen to PNGs,
 * the key / button lights to a text dump, MIDI out to a log. The device-only parts
 * (HAL, USB, OTA, flash driver) are replaced by plat.h implemented here.
 *
 *   x0x_host SCRIPT [OUTDIR]
 *
 * Script, one command per line (# comments):
 *   wait MS                      run the device for MS milliseconds
 *   press BTN | release BTN | tap BTN     (BTN: FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCT- OCT+)
 *   key K down|up | tapkey K     (K: 0..26 = F3..G5, or w0..w15 white keys, b0..b10 black keys)
 *   slowtap K                    a 60 ms tap of key K whose release the UI sees 400 ms late (a long frame)
 *   turn ENC N [MS]              (ENC: SELECT ALGO PRESET K1 K2 K3 K4; N detents, signed, MS apart, 80 = slow)
 *   page NAME                    its button, tapped until that page shows (LIVE SPECTRUM SONG PUNCH WIRES REVERB
 *                                DELAY SLOTC SLOTD MUTES SCENES SOUND MIXER CHANNEL MASTER EDIT SETUP LINE STEPS)
 *   part 909|808|303A|303B       ALGORITHM, turned to that part
 *   bank N                       OCT- / OCT+ to bank N of the page's knobs (0 the first)
 *   knob T V I N [MS]            the page's knob with that sound pot (its bank first), N detents
 *   setup NAME                   SETUP's line NAME, its spaces left out (SELECT)
 *   spin ENC N                   N detents at once (1 ms), exactly N (no knob acceleration)
 *   master N                     MASTER pot 0..4096
 *   param T V I VALUE            a sound pot (engine.h target, voice, index), as its knob would
 *   midi B0 B1 B2                incoming USB MIDI message (hex bytes)
 *   wav FILE | wavstop           start / stop recording the output
 *   load N                       the overload guard sees every block cost N% (-1: as measured)
 *   peakreset                    restart the output peak (expect peak_db_min / peak_db_max) and the FX
 *                                stem's (expect fxl_db_min, fxl_db_max, fxr_db_min, fxr_db_max)
 *   shot FILE.png                save the screen
 *   whole                        the screen is what a full redraw gives (nothing left stale) and has no pixel its
 *                                page forgot to paint: else a failure
 *   leds                         print the lit buttons and keys
 *   expect WHAT VALUE            check state (playing, pattern, cue, view-part, ...): exit 1 on mismatch;
 *                                VALUE "<N" / ">N" is a bound
 *   reboot                       save nothing; re-run boot from the simulated flash (persistence test)
 *   driven                       the factory sound with its effects on: compressor, RAT, echoes, room
 *   sndrev N                     mark the project's sound as revision N (a save then loads through
 *                                the migrations after N, as one saved by that firmware would)
 *   lane T V I S VALUE           set step S of the motion lane on sound pot T V I (in the part's
 *                                current pattern) to VALUE, making the lane if need be
 *   lanefill T V I A B           every step of that lane: A on the even ones, B on the odd
 *   midiclear                    forget the CCs sent (expect ccCH.N, ccouts, ccblockmax, notedrops)
 *   midirate N                   the computer takes N MIDI packets a second (0: as fast as they come)
 *   settrunc N                   the saved settings cut to N bytes (as an older firmware saved them)
 *   snapline B                   remember 303 B's line on the pattern shown (expect linechgB: 1 = it changed since)
 *   projimg FILE                 a project as the FM-1 holds it in RAM (fm1_debug peek of proj): saved
 *                                to the simulated flash and booted, as if it had been made here
 *   backup FILE                  a backup over USB (firmware/src/backup.c's image: the six project objects) written
 *                                to FILE (in OUTDIR), as tools/fm1_backup.py writes it (stopped: the unsaved saved
 *                                first)
 *   restore FILE                 a backup (FILE in OUTDIR, or a path with a /) put back as the device does once SEL
 *                                answers RESTORE FROM USB?: checked whole first; refused while playing (STOP FIRST)
 *                                or when damaged: nothing changes (expect restore_rc: 0, 10 playing, else damaged)
 *   backup_damage FILE [head]    a byte of a backup file changed (its middle; head: made Polly's, CRCs right)
 *   listen                       a screen reader listens (announce.c's HELLO, again every 2 s); each SAY is printed
 *                                ("said: ..."; "said!:" cuts off what was being said)
 *   where                        the reader asks for the whole screen
 *   said TEXT                    some SAY since the last "said" (or "listen") has TEXT in it: else a failure
 *   said_none                    nothing said since the last check (no reader: nothing is sent)
 */
#define X0X_HOST 1
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <time.h>
#ifdef __APPLE__
#include <libproc.h>
#include <unistd.h>
#endif
#define __attribute__(x)

/* ------------------------------------------------------------ screen --- */
static uint16_t fb[240 * 240];          /* RGB565, byte-swapped as the panel takes it (gfx.c) */
static struct { const uint16_t *px; uint32_t x, y, w, h; } lcd_way;   /* (tests: on the FM-1 a picture is still read after lcd_blit) */
static int lcd_late;
static void lcd_put(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px);
static void lcd_sync(void)
{
    if (lcd_way.px)
        lcd_put(lcd_way.x, lcd_way.y, lcd_way.w, lcd_way.h, lcd_way.px);
    lcd_way.px = 0;
}
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    uint16_t sc = (uint16_t)(((c >> 8) & 0xFFu) | ((c & 0xFFu) << 8));
    for (j = y; j < y + h && j < 240u; j++)
        for (i = x; i < x + w && i < 240u; i++)
            fb[j * 240u + i] = sc;
}
static uint32_t blits;
static void lcd_put(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px)
{
    uint32_t i, j;
    blits++;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            if (x + i < 240u && y + j < 240u)
                fb[(y + j) * 240u + x + i] = px[j * w + i];
}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px)
{
    lcd_sync();
    lcd_way.px = px;
    lcd_way.x = x;
    lcd_way.y = y;
    lcd_way.w = w;
    lcd_way.h = h;
    if (!lcd_late)
        lcd_sync();
}
#include "../firmware/src/gfx.c"

/* ---------------------------------------------------------- platform --- */
#include "../firmware/src/app/plat.h"
#include "../firmware/src/dsp/mixer.h"

static uint32_t now_ms, held_btn, held_keys, master = 2048;
static int32_t enc_acc[NE];
static uint32_t lit_btn, lit_keys, dim_keys;

uint32_t plat_ms(void) { return now_ms; }
uint32_t plat_buttons(void) { return held_btn; }
uint32_t plat_keys(void) { return held_keys; }
static uint32_t key_dn[NKEYS], key_len[NKEYS];   /* the keys' press and release times, as the FM-1's scan stamps them */
static void set_keys(uint32_t keys)
{
    uint32_t ch = keys ^ held_keys;
    for (int k = 0; k < NKEYS; k++)
        if (ch >> k & 1u) {
            if (keys >> k & 1u)
                key_dn[k] = now_ms;
            else
                key_len[k] = now_ms - key_dn[k];
        }
    held_keys = keys;
}
uint32_t plat_key_tap_ms(int k)
{
    if (k < 0 || k >= NKEYS)
        return 0xFFFFu;
    return held_keys >> k & 1u ? now_ms - key_dn[k] : key_len[k];
}
int32_t plat_enc(int role)
{
    int32_t v = enc_acc[role];
    enc_acc[role] = 0;
    return v;
}
uint32_t plat_master(void) { return master; }
static float usb_pk[10];                /* each USB channel's peak since the last look, 32768 = full scale */
static int usb_rec;                     /* "usbrec 1": a computer records */
uint32_t plat_usb_peaks(uint16_t *pk)
{
    uint32_t c;
    if (!usb_rec)
        return 0;
    for (c = 0; c < 10u; c++) {
        pk[c] = (uint16_t)(usb_pk[c] > 32767.0f ? 32767.0f : usb_pk[c]);
        usb_pk[c] = 0.0f;
    }
    return 10;
}
static float peak_fx[2];                /* the FX stem's (USB 9, 10) peaks, 16-bit full scale = 1 */
void plat_usb_stem(uint32_t ch, uint32_t nc, const float *l, const float *r, float g0, float g1, uint32_t n)
{
    uint32_t i;
    (void)g1;
#ifdef X0X_WEB
    web_stem(ch, l, nc == 2 ? r : 0, g0, n);
#endif
    for (i = 0; l && i < n; i++) {
        usb_pk[ch] = fmaxf(usb_pk[ch], fabsf(l[i] * g0));
        if (nc == 2 && r)
            usb_pk[ch + 1] = fmaxf(usb_pk[ch + 1], fabsf(r[i] * g0));
    }
    if ((ch & ~1u) != USB_CH_FX || nc != 1 || !l)        /* (each side by itself: engine.c mix_side) */
        return;
    for (i = 0; i < n; i++) {
        const float a = fabsf(l[i] * g0) / 32768.0f;
        if (a > peak_fx[ch & 1u])
            peak_fx[ch & 1u] = a;
    }
}
static int host_bt;                     /* Bluetooth: on or off, nobody connects */
void plat_bt_set(int on) { host_bt = on != 0; }
void plat_bt_short(int on) { (void)on; }
int plat_bt_state(void) { return host_bt ? PLAT_BT_READY : PLAT_BT_OFF; }
void plat_bt_name(char *b, uint32_t max) { snprintf(b, max, "ReBorn-1 0000"); }
static int sim_batt = 3;                /* a full battery; the command `battery`: 0-3 bars, 4 a USB host, -1 not read yet */
int plat_battery(void) { return sim_batt; }
#ifndef LED_TEE                         /* (tests/host/ledpins_test.c: what is asked for goes to the FM-1's own code too) */
#define LED_TEE(call)
#endif
void plat_leds(uint32_t b, uint32_t k)
{
    lit_btn = b;
    lit_keys = k;
    LED_TEE(dev_plat_leds(b, k));
}
static int glow_on = 1;                 /* the device's button glow (plat_glow); the lights printed are the bright ones */
void plat_glow(int on) { glow_on = on; LED_TEE(dev_plat_glow(on)); }
void plat_play_red(int red) { (void)red; LED_TEE(dev_plat_play_red(red)); }
void plat_keys_dim(uint32_t k) { dim_keys = k; LED_TEE(dev_plat_keys_dim(k)); }      /* dim keys: "o" in the leds print */      /* the device's PLAY colour: green, red while recording */

#define MQ 256
static uint32_t min_q[MQ], mi_w, mi_r;
static FILE *midi_log;
int plat_midi_in(uint32_t *pkt)
{
    if (mi_r == mi_w)
        return 0;
    *pkt = min_q[mi_r++ % MQ];
    return 1;
}
static uint32_t midi_out_count, clock_out_count, note_ons;
static uint8_t note_vel[16];                         /* the last note's velocity on each channel (expect notevelCH) */
/* the out queue, as usb.c's (64 packets): "midirate N" lets the computer take N packets a second (0: all of it,
 * every millisecond); what does not fit is dropped and counted (expect notedrops) */
#define HOST_MOQ 64
static uint32_t host_moq, midi_rate, midi_rate_acc, note_drops, cc_drops;
static int16_t cc_last[16][128];                     /* the last value of each CC sent, -1 none (expect ccCH.N) */
static uint32_t cc_outs, cc_block, cc_block_max;     /* CCs sent; in the block rendering now; the most in one */
static void cc_last_clear(void)
{
    int c, n;
    for (c = 0; c < 16; c++)
        for (n = 0; n < 128; n++)
            cc_last[c][n] = -1;
    cc_outs = cc_block_max = note_drops = cc_drops = 0;
}
int plat_midi_out_room(void) { return HOST_MOQ - (int)host_moq; }
void plat_midi_out_main(uint32_t pkt) { plat_midi_out(pkt); }
void plat_midi_out(uint32_t pkt)
{
    uint32_t st = (pkt >> 8) & 0xFF;
    if (host_moq >= HOST_MOQ) {
        if ((st & 0xF0) == 0x90 || (st & 0xF0) == 0x80)
            note_drops++;
        else if ((st & 0xF0) == 0xB0)
            cc_drops++;
        return;
    }
    host_moq++;
    if ((st & 0xF0) == 0xB0) {
        cc_last[st & 15][(pkt >> 16) & 0x7F] = (int16_t)((pkt >> 24) & 0x7F);
        cc_outs++;
        cc_block++;
    }
    midi_out_count++;
    if ((((pkt >> 8) & 0xF0) == 0x90) && ((pkt >> 24) & 0x7F)) {
        note_ons++;                                  /* the notes the sequence sent (expect noteons) */
        note_vel[st & 15] = (uint8_t)(pkt >> 24);
    }
    if (((pkt >> 8) & 0xFF) == 0xF8)
        clock_out_count++;
    else if (midi_log)
        fprintf(midi_log, "%u ms: %02X %02X %02X\n", now_ms, (pkt >> 8) & 0xFF, (pkt >> 16) & 0xFF, (pkt >> 24) & 0xFF);
}

/* flash: one buffer per object and the one before (storage.c's A/B copies), kept across a simulated
 * reboot; "tearsave N": the next save stops after N more object writes (a power cut mid-save) */
static void play_in_save(void);
static uint8_t store[OBJ_NOBJ][PLAT_STORE_MAX], store_prev[OBJ_NOBJ][PLAT_STORE_MAX];
static uint32_t store_mark[OBJ_NOBJ][256], store_marks[OBJ_NOBJ];
static int store_len[OBJ_NOBJ] = {-1, -1, -1, -1, -1, -1, -1}, store_prev_len[OBJ_NOBJ] = {-1, -1, -1, -1, -1, -1, -1};
static uint32_t store_writes, store_loud;             /* writes; those made while something was heard */
static float blk_peak;                               /* the last audio block's peak */
static int store_play = -1;                          /* object writes left before PLAY is pressed; -1 none */
static int store_tear = -1;                          /* object writes left before the cut; -1 none */
int plat_store_load(uint32_t obj, void *dst, uint32_t max)
{
    int n = store_len[obj];
    if (obj >= OBJ_NOBJ || n < 0)
        return -1;
    if ((uint32_t)n > max)
        n = (int)max;
    memcpy(dst, store[obj], (size_t)n);
    return n;
}
int plat_store_save(uint32_t obj, const void *src, uint32_t len)
{
    int again = (obj & PLAT_STORE_AGAIN) != 0;
    obj &= ~PLAT_STORE_AGAIN;
    if (obj >= OBJ_NOBJ || len > PLAT_STORE_MAX)
        return -1;
    if (store_tear == 0)
        return -1;                                   /* the power is off: nothing more is written */
    if (store_tear > 0)
        store_tear--;
    if (!again) {
        memcpy(store_prev[obj], store[obj], PLAT_STORE_MAX);
        store_prev_len[obj] = store_len[obj];
    }
    memcpy(store[obj], src, len);
    store_len[obj] = (int)len;
    store_marks[obj] = 0;
    store_writes++;
    if (store_play > 0 && !--store_play) {
        store_play = -1;
        play_in_save();
    }
    store_loud += blk_peak > 1e-3f;                  /* (on the FM-1 a write is a gap in the sound) */
    return 0;
}
/* a word beside an object, gone with its next save (storage.c's marks) */
int plat_store_mark(uint32_t obj, uint32_t v)
{
    if (obj >= OBJ_NOBJ || store_len[obj] < 0 || store_marks[obj] == 256u || store_tear == 0)
        return -1;
    store_mark[obj][store_marks[obj]++] = v;
    return 0;
}
int plat_store_marks_left(uint32_t obj)
{
    return obj >= OBJ_NOBJ || store_len[obj] < 0 ? -1 : 256 - (int)store_marks[obj];
}
int plat_store_marked(uint32_t obj, uint32_t *v)
{
    if (obj >= OBJ_NOBJ || !store_marks[obj])
        return -1;
    *v = store_mark[obj][store_marks[obj] - 1u];
    return 0;
}
int plat_store_load_prev(uint32_t obj, void *dst, uint32_t max)
{
    int n = obj < OBJ_NOBJ ? store_prev_len[obj] : -1;
    if (n < 0)
        return -1;
    if ((uint32_t)n > max)
        n = (int)max;
    memcpy(dst, store_prev[obj], (size_t)n);
    return n;
}

static uint32_t cpu_pct, cpu_peak;
static int load_force = -1;                      /* script "load N": the guard sees N%, -1 measured */
/* the second core, simulated: a job runs at once, in order (the split path, the same sums). With
 * X0X_HOST_THREADS it is a thread of its own, for the thread sanitizer (tests/run_cores.sh) */
static int cpu2_on;
#ifdef X0X_HOST_THREADS
#include <pthread.h>
#include <sched.h>
#define C2_TRIES 20000000
static pthread_mutex_t c2_m = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t c2_c = PTHREAD_COND_INITIALIZER;
static void (*c2_fn)(uint32_t);
static uint32_t c2_arg;
static int c2_part;
static void *c2_main(void *x)
{
    (void)x;
    pthread_mutex_lock(&c2_m);
    for (;;) {
        void (*fn)(uint32_t);
        while (!c2_fn)
            pthread_cond_wait(&c2_c, &c2_m);
        fn = c2_fn;
        pthread_mutex_unlock(&c2_m);
        fn(c2_arg);
        pthread_mutex_lock(&c2_m);
        c2_fn = 0;
        pthread_cond_broadcast(&c2_c);
    }
    return 0;
}
static void c2_run(void (*fn)(uint32_t), uint32_t arg)
{
    static int started;
    pthread_t t;
    if (!started && !pthread_create(&t, 0, c2_main, 0))
        started = 1;
    pthread_mutex_lock(&c2_m);
    c2_fn = fn;
    c2_arg = arg;
    c2_part = 0;
    pthread_cond_broadcast(&c2_c);
    pthread_mutex_unlock(&c2_m);
}
static void c2_mark(void)
{
    pthread_mutex_lock(&c2_m);
    c2_part = 1;
    pthread_cond_broadcast(&c2_c);
    pthread_mutex_unlock(&c2_m);
}
static void c2_wait_mark(void)
{
    pthread_mutex_lock(&c2_m);
    while (c2_fn && !c2_part)
        pthread_cond_wait(&c2_c, &c2_m);
    pthread_mutex_unlock(&c2_m);
}
static void c2_wait(void)
{
    pthread_mutex_lock(&c2_m);
    while (c2_fn)
        pthread_cond_wait(&c2_c, &c2_m);
    pthread_mutex_unlock(&c2_m);
}
#else
static void c2_run(void (*fn)(uint32_t), uint32_t arg) { fn(arg); }
#define C2_TRIES 1                                       /* (the second core's job runs whole, first: nothing comes later) */
static void c2_wait(void) {}
static void c2_mark(void) {}
static void c2_wait_mark(void) {}
#endif
int plat_cpu2_set(int on) { cpu2_on = on; return 0; }
int plat_cpu2_on(void) { return cpu2_on; }
int plat_cpu2_run(void (*fn)(uint32_t), uint32_t arg)
{
    if (!cpu2_on)
        return 0;
    c2_run(fn, arg);
    return 1;
}
int plat_cpu2_wait(void) { c2_wait(); return 0; }
void plat_cpu2_mark(void) { c2_mark(); }
int plat_cpu2_wait_mark(void) { c2_wait_mark(); return 0; }
void plat_cpu2_say(volatile uint32_t *at, uint32_t v) { __atomic_store_n(at, v, __ATOMIC_RELEASE); }
int plat_cpu2_take(cpu2_line_t w[2], uint32_t c, uint32_t bit)
{
    const uint32_t there = __atomic_load_n(&w[0].ready, __ATOMIC_ACQUIRE) | __atomic_load_n(&w[1].ready, __ATOMIC_ACQUIRE), had = w[c].mine;
    if (!(there & bit) || (had | __atomic_load_n(&w[1u - c].mine, __ATOMIC_SEQ_CST)) & bit)
        return 0;
    __atomic_store_n(&w[c].mine, had | bit, __ATOMIC_SEQ_CST);
    return !(__atomic_load_n(&w[1u - c].mine, __ATOMIC_SEQ_CST) & bit);
}
int plat_cpu2_see(const volatile uint32_t *a, const volatile uint32_t *b, uint32_t v)
{
    int i;
    for (i = 0; i < C2_TRIES; i++) {
        if (__atomic_load_n(a, __ATOMIC_ACQUIRE) >= v || __atomic_load_n(b, __ATOMIC_ACQUIRE) >= v)
            return 1;
#ifdef X0X_HOST_THREADS
        sched_yield();
#endif
    }
#ifdef X0X_HOST_THREADS
    fprintf(stderr, "a core waited in vain\n");            /* (on the FM-1 that ends after 2 ms, and the sound drops out: tests/host/vain.x0x) */
    exit(3);
#endif
    return 0;
}
#include "eq_unit.h"
void plat_eq_wait(void) {}
void dsp_poll(void) {}
int plat_cpu2_gave_up(void) { return 0; }
uint32_t plat_cpu2_bad(void) { return 0; }
uint32_t plat_bbox(uint32_t *w, uint32_t max) { (void)max; w[0] = 1; return 1; }
int plat_cpu2_barred(void) { return 0; }
int plat_vdc14_mv(void) { return 1600; }
int plat_sysvdd_mv(void) { return 1380; }
static int host_crash;                            /* "fakecrash": PERF shows a crash record */
int plat_last_crash(uint32_t v[5])
{
    static const uint32_t r[5] = {1, 0x03000470u, 0, 0x00001000u, 0x02007D80u};   /* fm1-x0x#21's first */
    for (int i = 0; i < 5; i++)
        v[i] = r[i];
    return host_crash;
}
uint32_t plat_cpu_pct(void) { return cpu_pct; }
uint32_t plat_xruns(void) { return 0; }
/* performance: no CPU counter here: the "cycles" are nanoseconds (plat_cycles_hz) */
static uint64_t host_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
}
void plat_perf_init(void) {}
uint32_t plat_cycles(void) { return (uint32_t)host_ns(); }
uint32_t plat_cycles_hz(void) { return 1000000000u; }
int plat_cycles_cpu(void) { return 0; }
uint32_t plat_ticks24(void) { return (uint32_t)(host_ns() * 24u / 1000u); }
uint32_t plat_irq_stack_used(void) { return 0; }
uint32_t plat_irq_stack_size(void) { return 0; }
uint32_t plat_cpu_peak_pct(void)
{
    uint32_t p = cpu_peak;
    cpu_peak = 0;
    return p;
}
int plat_stalls(uint32_t s[3]) { (void)s; return -1; }
void plat_stalls_enable(int on) { (void)on; }

/* -------------------------------------------------------------- app --- */
#include "../firmware/src/app/x0x.h"
#define ANN_NAME "ReBorn-1 " X0X_VERSION
#include "ann_words.h"                                  /* the words file's link (tools/gen_words.py) */
#include "../firmware/src/announce.c"
/* what the reader is told: the last SAY (expect said), every one to stdout with "said:" (listen) */
static char said_last[ANN_MAX + 1], said_log[16384];   /* said_log: every SAY since the last "said" check */
static uint32_t said_count, said_len;
static int said_print = 1, sim_listen;
static FILE *said_log_f;                                /* X0X_SAID_LOG=FILE: every SAY, for fm1-reader's audit */
#ifdef X0X_WEB
static void web_said(const uint8_t *p, uint32_t n);
#endif
static int ann_wire_send(const uint8_t *p, uint32_t n)
{
#ifdef X0X_WEB
    web_said(p, n);
#endif
    if (n >= 7u && p[4] == ANN_SAY) {
        uint32_t i, k = 0;
        for (i = 6; i + 1u < n && k < ANN_MAX; i++)
            said_last[k++] = (char)p[i];
        said_last[k] = 0;
        said_count++;
        if (said_len + k + 2u < sizeof said_log) {
            memcpy(said_log + said_len, said_last, k);
            said_len += k;
            said_log[said_len++] = '\n';
            said_log[said_len] = 0;
        }
#ifndef X0X_WEB
        if (said_print)
            printf("said%s: %s\n", (p[5] & ANN_NOW) ? "!" : "", said_last);
        if (said_log_f)
            fprintf(said_log_f, "%s\t%s\n", (p[5] & ANN_KEEP) ? "WARN" : "MSG", said_last);
#endif
    }
    return 0;
}
#include "../firmware/src/app/project.c"
#include "../firmware/src/app/ui.c"
/* the rack protocol: replies and pushes kept for the "rack" command and its expects */
static uint8_t rk_last[256];
static uint8_t rk_pl[128][40];                         /* the last push of each kind */
static uint32_t rk_last_n, rk_replies, rk_pushes, rk_states, rk_heads, rk_changed;
static void rk_host_reply(const uint8_t *p, uint32_t n)
{
    uint32_t i;
    rk_last_n = n < sizeof rk_last ? n : sizeof rk_last;
    memcpy(rk_last, p, rk_last_n);
    rk_replies++;
    printf("rack reply:");
    for (i = 0; i < n; i++)
        printf(" %02X", p[i]);
    printf("\n");
}
static int rk_host_push(const uint8_t *p, uint32_t n)
{
    uint32_t i;
    memcpy(rk_pl[p[4] & 127], p, n < 40 ? n : 40);
    if (p[4] == 59) {                                   /* PLAYHEAD: counted, not printed (one a step) */
        rk_heads++;
        if (!getenv("X0X_RACK_HEADS"))                  /* (web/rack/test_sim.cjs wants them) */
            return 0;
    }
    if (p[4] == 58 && !getenv("X0X_RACK_HEADS"))      /* METERS: the same */
        return 0;
    rk_pushes += p[4] == 56;
    rk_states += p[4] == 57;
    rk_changed += p[4] == 60;
    printf("rack push %d:", p[4]);
    for (i = 5; i + 1 < n; i++)
        printf(" %d", p[i]);
    printf("\n");
    return 0;
}
#ifdef X0X_WEB
#define rk_wire_reply(p, n) ((void)web_rack_out((p), (n)))
#define rk_wire_push(p, n) web_rack_out((p), (n))
#else
#define rk_wire_reply(p, n) rk_host_reply((p), (n))
#define rk_wire_push(p, n) rk_host_push((p), (n))
#endif
#include "../firmware/src/app/rackproto.c"
static void play_in_save(void) { seq_start(&seq); }

/* ---------------------------------------------------------- outputs --- */
static void png_write(const char *path)
{
    /* RGB PNG with stored (uncompressed) deflate blocks: no zlib needed */
    static uint8_t raw[240 * (1 + 240 * 3)];
    FILE *f = fopen(path, "wb");
    uint32_t crc_t[256], i, j, k, n = 0, a = 1, b = 0, pos, len = sizeof raw;
    uint8_t hdr[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (!f) {
        fprintf(stderr, "cannot write %s\n", path);
        return;
    }
    for (i = 0; i < 256; i++) {
        uint32_t c = i;
        for (k = 0; k < 8; k++)
            c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        crc_t[i] = c;
    }
    for (j = 0; j < 240; j++) {
        raw[n++] = 0;
        for (i = 0; i < 240; i++) {
            uint16_t p = fb[j * 240 + i];
            p = (uint16_t)((p >> 8) | (p << 8));
            raw[n++] = (uint8_t)(((p >> 11) & 31) * 255 / 31);
            raw[n++] = (uint8_t)(((p >> 5) & 63) * 255 / 63);
            raw[n++] = (uint8_t)((p & 31) * 255 / 31);
        }
    }
    for (i = 0; i < len; i++) {
        a = (a + raw[i]) % 65521;
        b = (b + a) % 65521;
    }
#define PUT32(v) do { uint8_t q_[4] = {(uint8_t)((v) >> 24), (uint8_t)((v) >> 16), (uint8_t)((v) >> 8), (uint8_t)(v)}; fwrite(q_, 1, 4, f); } while (0)
    fwrite(hdr, 1, 8, f);
    {
        uint8_t ih[17] = {'I', 'H', 'D', 'R', 0, 0, 0, 240, 0, 0, 0, 240, 8, 2, 0, 0, 0};
        uint32_t c = 0xFFFFFFFFu;
        PUT32(13u);
        fwrite(ih, 1, 17, f);
        for (i = 0; i < 17; i++)
            c = crc_t[(c ^ ih[i]) & 255] ^ (c >> 8);
        PUT32(~c);
    }
    {
        uint32_t nblk = (len + 65534) / 65535, zlen = 2 + len + nblk * 5 + 4, c = 0xFFFFFFFFu;
        uint8_t *z = malloc(zlen + 4), *q = z;
        memcpy(q, "IDAT", 4);
        q += 4;
        *q++ = 0x78;
        *q++ = 0x01;
        for (pos = 0; pos < len;) {
            uint32_t m = len - pos > 65535 ? 65535 : len - pos;
            *q++ = pos + m >= len ? 1 : 0;
            *q++ = (uint8_t)m;
            *q++ = (uint8_t)(m >> 8);
            *q++ = (uint8_t)~m;
            *q++ = (uint8_t)(~m >> 8);
            memcpy(q, raw + pos, m);
            q += m;
            pos += m;
        }
        *q++ = (uint8_t)(b >> 8);
        *q++ = (uint8_t)b;
        *q++ = (uint8_t)(a >> 8);
        *q++ = (uint8_t)a;
        PUT32(zlen);
        fwrite(z, 1, zlen + 4, f);
        for (i = 0; i < zlen + 4; i++)
            c = crc_t[(c ^ z[i]) & 255] ^ (c >> 8);
        PUT32(~c);
        free(z);
    }
    {
        uint8_t ie[4] = {'I', 'E', 'N', 'D'};
        uint32_t c = 0xFFFFFFFFu;
        PUT32(0u);
        fwrite(ie, 1, 4, f);
        for (i = 0; i < 4; i++)
            c = crc_t[(c ^ ie[i]) & 255] ^ (c >> 8);
        PUT32(~c);
    }
    fclose(f);
}

static FILE *wav;
static uint32_t wav_frames;
static float peak_out;
static void wav_open(const char *path)
{
    static const uint8_t h[44] = {0};
    wav = fopen(path, "wb");
    if (wav)
        fwrite(h, 1, 44, wav);
    wav_frames = 0;
}
static void wav_close(void)
{
    uint32_t bytes = wav_frames * 4, v;
    if (!wav)
        return;
    fseek(wav, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, wav);
    v = 36 + bytes;
    fwrite(&v, 4, 1, wav);
    fwrite("WAVEfmt ", 1, 8, wav);
    v = 16;
    fwrite(&v, 4, 1, wav);
    {
        uint16_t fmt[2] = {1, 2};
        uint32_t r[2] = {44100, 44100 * 4};
        uint16_t al[2] = {4, 16};
        fwrite(fmt, 2, 2, wav);
        fwrite(r, 4, 2, wav);
        fwrite(al, 2, 2, wav);
    }
    fwrite("data", 1, 4, wav);
    fwrite(&bytes, 4, 1, wav);
    fclose(wav);
    wav = 0;
}

/* --------------------------------------------------------- the device --- */
static double audio_due_ms;
static uint32_t ui_due;
static double render_ns_total, render_budget_ns_total;
/* instructions the kernel counted in engine_render (Felucca's tests/regress.c measure: the same
 * on every run, unlike wall time): per sample overall, and the worst block */
static uint64_t ins_total, ins_frames, ins_block_max;
/* the engine's stage timing (eng_prof, in plat_cycles() units: here nanoseconds), summed per block
 * while playing; printed with X0X_PROFILE=1 in the environment */
static uint64_t prof_tot[ENG_PROF_N];
static uint64_t instr_now(void)
{
#ifdef __APPLE__
    struct rusage_info_v4 ri;
    if (!proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t *)&ri))
        return ri.ri_instructions;
#endif
    return 0;
}

#include <time.h>
static double now_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1e9 + (double)t.tv_nsec;
}

static void boot(void);
void plat_restart(const char *why) { (void)why; boot(); }

/* what isn't cleared at start (.noinit) holds anything after a power-on: here too, always the same (X0X_RUBBISH: other) */
static void rubbish(void)
{
#if defined(__linux__) && !defined(__EMSCRIPTEN__)
    extern uint8_t __start_x0x_noinit[], __stop_x0x_noinit[];
    static uint8_t been;
    uint32_t x = getenv("X0X_RUBBISH") ? (uint32_t)strtoul(getenv("X0X_RUBBISH"), 0, 0) : 0x2545F491u;
    uint8_t *z;
    for (z = __start_x0x_noinit; !been && z < __stop_x0x_noinit; z++) {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        *z = (uint8_t)x;
    }
    been = 1;
#endif
}
static void boot(void)
{
    rubbish();
    engine_init(proj.pat, &proj.arr.song, proj.arr.lane, &proj.sound);
    if (project_load() != 0)
        project_defaults();
    engine_apply_sound(&proj.sound);
    seq.bpm = (float)proj.set.bpm_x10 / 10.0f;
    seq.accent_q7 = proj.set.accent_q7;
    project_apply_io();                             /* clock and notes out, the MIDI channels, the output */
    if (getenv("X0X_SKIN"))                         /* the whole script in one skin: proj.set.iface (ui.c skin_now) */
        proj.set.iface = (uint8_t)strtol(getenv("X0X_SKIN"), 0, 0);
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui_init();
    if (getenv("X0X_SPLASH_DIR")) {                 /* the boot splash, a PNG every 40 ms (app/splash.c) */
        char p[400];
        uint32_t ms;
        for (ms = 0; ms < 3600u; ms += 40u) {
            if (!ui_splash_frame(ms)) {
                ui_splash_end();
                ui_frame();
            }
            snprintf(p, sizeof p, "%s/splash_%04u.png", getenv("X0X_SPLASH_DIR"), (unsigned)ms);
            png_write(p);
        }
    } else if (!getenv("X0X_NO_HEADS"))
        ui_heads_in();
}

static float gr_most;                               /* the most the master took back, dB, since peakreset */
static void run_ms(uint32_t ms)
{
    static int32_t blk[512];
    uint32_t i;
    for (i = 0; i < ms; i++) {
        now_ms++;
        while (audio_due_ms <= (double)now_ms) {      /* 256-frame half buffers, as the I2S DMA */
            double t0 = now_ns(), dt;
            uint32_t k;
            uint64_t i0 = instr_now(), di;
            uint32_t pr0[ENG_PROF_N];
            for (k = 0; k < ENG_PROF_N; k++)
                pr0[k] = eng_prof[k];
            cc_block = 0;
            engine_render(blk, 256);
            for (int j = 0; j < 512; j++)
                usb_pk[j & 1] = fmaxf(usb_pk[j & 1], fabsf((float)blk[j] / 128.0f));
            if (cc_block > cc_block_max)
                cc_block_max = cc_block;
            engine_volume(blk, 256);
            gr_most = fmaxf(gr_most, fabsf(engine_gr_db()));
#ifdef X0X_WEB
            web_audio(blk, 256);                         /* the browser build: to the AudioWorklet */
#endif
            di = instr_now() - i0;
            dt = now_ns() - t0;
            if (seq.playing) {                           /* the cost that matters: while it plays */
                for (k = 0; k < ENG_PROF_N; k++)
                    prof_tot[k] += (uint32_t)(eng_prof[k] - pr0[k]);
                ins_total += di;
                ins_frames += 256;
                if (di > ins_block_max)
                    ins_block_max = di;
            }
            render_ns_total += dt;
            render_budget_ns_total += 256.0 * 1e9 / 44100.0;
            cpu_pct = (uint32_t)(100.0 * dt / (256.0 * 1e9 / 44100.0));
            if (cpu_pct > cpu_peak)
                cpu_peak = cpu_pct;
#ifdef X0X_WEB
            engine_load(load_force >= 0 ? (uint32_t)load_force : 0u, 256);   /* a browser's timing is not the FM-1's */
#else
            engine_load(load_force >= 0 ? (uint32_t)load_force : cpu_pct, 256);
#endif
            for (blk_peak = 0.0f, k = 0; k < 256; k++) {
                float l = (float)blk[2 * k] / 8388608.0f, r = (float)blk[2 * k + 1] / 8388608.0f;
                int16_t s[2];
                blk_peak = fmaxf(blk_peak, fmaxf(fabsf(l), fabsf(r)));
                if (fabsf(l) > peak_out)
                    peak_out = fabsf(l);
                if (fabsf(r) > peak_out)
                    peak_out = fabsf(r);
                s[0] = (int16_t)(l * 32767.0f);
                s[1] = (int16_t)(r * 32767.0f);
                if (wav) {
                    fwrite(s, 2, 2, wav);
                    wav_frames++;
                }
            }
            audio_due_ms += 256.0 * 1000.0 / 44100.0;
        }
        if (!midi_rate)                                  /* the computer took what was sent */
            host_moq = 0;
        else
            for (midi_rate_acc += midi_rate; midi_rate_acc >= 1000u; midi_rate_acc -= 1000u)
                host_moq -= host_moq > 0;
        if (sim_listen && now_ms % 2000u == 0) {        /* the reader's HELLO, as web/reader sends it */
            static const uint8_t HELLO[] = {ANN_H0, ANN_H1, ANN_H2, ANN_HELLO, ANN_VER};
            ann_frame(HELLO, sizeof HELLO, now_ms);
        }
        rk_push();                                       /* the rack protocol's pushes, as ed_service */
        if (now_ms >= ui_due) {
            ui_due = now_ms + 16;
            ui_frame();
        } else {
            ui_input_only();
        }
    }
}

/* ---------------------------------------------------------- script --- */
static const char *const BTN_N[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ",
                                      "PLAY", "REC", "OCT-", "OCT+"};
static const char *const ENC_N[NE] = {"SELECT", "ALGO", "PRESET", "K1", "K2", "K3", "K4"};
static const int WHITE_K[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const int BLACK_K[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};

static int find_name(const char *const *t, int n, const char *s)
{
    int i;
    for (i = 0; i < n; i++)
        if (!strcmp(t[i], s))
            return i;
    return -1;
}

static int key_of(const char *s)
{
    if (s[0] == 'w')
        return WHITE_K[atoi(s + 1) & 15];
    if (s[0] == 'b')
        return BLACK_K[atoi(s + 1) % 11];
    return atoi(s);
}

static bpart_t line_snap[NBASS];                  /* "snapline" */
static pattern_t pat_snap[NPAT];                  /* "snapproj": the patterns, for "expect projsame" */
/* ------------------------------------------- backup / restore over USB --- */
/* backup.c's image, made and taken from the simulated store (the device's side and its safety: tests/backup_test.c) */
static int restore_rc = -1;
static uint32_t sim_crc32(uint32_t c, const uint8_t *p, size_t n)
{
    c = ~c;
    while (n--) {
        int k;
        c ^= *p++;
        for (k = 0; k < 8; k++)
            c = c & 1u ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    }
    return ~c;
}
static void sim_wr32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }
static uint32_t sim_rd32(const uint8_t *p) { return p[0] | p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static const uint8_t SIM_OBJ[6] = {OBJ_SET, OBJ_SOUND, OBJ_PAT0, OBJ_PAT1, OBJ_SONG, OBJ_MOTION};
static uint8_t sim_img[16 + 6 * (8 + PLAT_STORE_MAX) + 4];
static int sim_backup(const char *path)
{
    size_t n = 16;
    FILE *f;
    int i;
    if (!seq.playing)
        ui_flush();
    memcpy(sim_img, "X0XB", 4);
    sim_img[4] = 1, sim_img[5] = 0, sim_img[6] = 6, sim_img[7] = 0;
    sim_wr32(sim_img + 8, (uint32_t)ui_dirty());
    sim_wr32(sim_img + 12, sim_crc32(0, sim_img, 12));
    for (i = 0; i < 6; i++) {
        uint32_t o = SIM_OBJ[i], len = store_len[o] > 0 ? (uint32_t)store_len[o] : 0;
        uint8_t *r = sim_img + n;
        r[0] = (uint8_t)o, r[1] = 0, r[2] = (uint8_t)len, r[3] = (uint8_t)(len >> 8);
        memcpy(r + 8, store[o], len);
        sim_wr32(r + 4, sim_crc32(0, r + 8, len));
        n += 8 + len;
    }
    sim_wr32(sim_img + n, sim_crc32(0, sim_img, n));
    n += 4;
    if (!(f = fopen(path, "wb")))
        return -1;
    fwrite(sim_img, 1, n, f);
    fclose(f);
    return 0;
}
static int sim_restore(const char *path)
{
    size_t n, pos = 16;
    FILE *f = fopen(path, "rb");
    int i;
    if (!f)
        return 1;
    n = fread(sim_img, 1, sizeof sim_img, f);
    fclose(f);
    if (seq.playing || seq.req_stop)
        return 10;                                /* STOP FIRST */
    if (n < 16 + 6 * 8 + 4 || memcmp(sim_img, "X0XB", 4) || sim_img[4] != 1 || sim_img[5] || sim_img[6] != 6 ||
        sim_img[7] || sim_rd32(sim_img + 12) != sim_crc32(0, sim_img, 12))
        return 3;
    for (i = 0; i < 6; i++) {                     /* all checked before anything changes */
        const uint8_t *r = sim_img + pos;
        uint32_t len = r[2] | r[3] << 8;
        if (pos + 8 + len + 4 > n || r[0] != SIM_OBJ[i] || r[1] || len > PLAT_STORE_MAX)
            return 4;
        if (sim_rd32(r + 4) != sim_crc32(0, r + 8, len))
            return 5;
        pos += 8 + len;
    }
    if (pos + 4 != n || sim_rd32(sim_img + pos) != sim_crc32(0, sim_img, pos))
        return 6;
    pos = 16;
    for (i = 0; i < 6; i++) {
        const uint8_t *r = sim_img + pos;
        uint32_t o = SIM_OBJ[i], len = r[2] | r[3] << 8;
        memcpy(store_prev[o], store[o], PLAT_STORE_MAX);   /* (the copy before: the project as it was) */
        store_prev_len[o] = store_len[o];
        memcpy(store[o], r + 8, len);
        store_len[o] = len ? (int)len : -1;       /* (an empty object: none, as storage.c's st_load) */
        pos += 8 + len;
    }
    app_restored();
    return 0;
}

static int view_named(const char *n)                     /* a page by its name, its spaces left out ("SLOTC") */
{
    int v;
    for (v = 0; v < NVIEWS; v++) {
        const char *a = VIEW_N[v], *b = n;
        while (*a && (*a == ' ' || *a == *b))
            b += *a++ != ' ';
        if (!*a && !*b)
            return v;
    }
    return -1;
}

/* the "whole" command */
static int screen_whole(int at)
{
    static uint16_t was[240 * 240];
    int i, r, stale = 0, holes = 0, sx = 0, sy = 0, hx = 0, hy = 0;
    cv_holes = 1;
    for (r = 0; r < 4; r++) {                             /* what is due first; then all of it again */
        if (r == 3) {
            memcpy(was, fb, sizeof fb);
            w_reset();
        }
        w_look();
        while (w_send())
            ;
    }
    cv_holes = 0;
    for (i = 0; i < 240 * 240; i++) {
        if (fb[i] == 0x1FF8u && !holes++) {
            hx = i % 240;
            hy = i / 240;
        }
        if (fb[i] != was[i] && !stale++) {
            sx = i % 240;
            sy = i / 240;
        }
    }
    if (stale || holes)
        printf("line %d: view %s: %d stale pixels (the first %d,%d), %d unpainted (%d,%d)  FAIL\n", at, VIEW_N[ui.view], stale, sx, sy, holes, hx, hy);
    return stale || holes;
}

static int expect(const char *what, const char *val)
{
    int got;
    if (!strcmp(what, "playing"))
        got = seq.playing;
    else if (!strcmp(what, "restore_rc"))          /* the last restore: 0 done, 10 playing (STOP FIRST), else refused */
        got = restore_rc;
    else if (!strcmp(what, "dirty"))
        got = ui_dirty();
    else if (!strcmp(what, "pattern"))
        got = seq.ppat[PART_909] + 1;
    else if (!strcmp(what, "cue"))
        got = seq_cue_of(&seq, PART_909) + 1;
    else if (!strncmp(what, "ppat", 4))            /* ppatP: part P's pattern, 1-based */
        got = seq.ppat[atoi(what + 4) % NPARTS] + 1;
    else if (!strcmp(what, "dlwb"))                /* ping-pong: an echo's share on the other side, x 1000 */
        got = (int)(engine_fx_dl_wb() * 1000.0f + 0.5f);
    else if (!strcmp(what, "dlping"))              /* ping-pong on (PING WIDTH above 0) */
        got = engine_fx_dl_ping();
    else if (!strcmp(what, "perftest"))            /* -1 idle, 0..2 running, 3 done */
        got = perf.test;
    else if (!strncmp(what, "perfres", 7))         /* perfresK: scenario K's share of the CPU x 10 */
        got = perf.res_load[atoi(what + 7) % 3];
    else if (!strncmp(what, "linechg", 7)) {       /* linechgB: 303 B's steps differ from snapline B */
        int b = atoi(what + 7) % NBASS;
        got = memcmp(cur_pat()->bass[b].step, line_snap[b].step, sizeof line_snap[b].step) != 0;
    } else if (!strcmp(what, "guard"))               /* the overload guard: 1 engaged */
        got = engine_guard_active();
    else if (!strcmp(what, "guardthin"))             /* how far the drums' tails give way to it, 0..7 */
        got = engine_guard_thin();
    else if (!strcmp(what, "guardcount"))
        got = (int)eng_guard_count;
    else if (!strcmp(what, "patptr"))              /* 1: the sequencer plays the project's patterns */
        got = seq.pat == proj.pat;
    else if (!strcmp(what, "songon"))
        got = seq.song_on;
    else if (!strcmp(what, "songlen"))
        got = proj.arr.song.len;
    else if (!strcmp(what, "songpos"))
        got = seq.song_pos + 1;
    else if (!strncmp(what, "songbar", 7)) {       /* songbarK.P: bar K (1-based) part P's pattern, 1-based; P 5 = mutes */
        int k, q;
        sscanf(what, "songbar%d.%d", &k, &q);
        got = q < NPARTS ? proj.arr.song.bar[k - 1].pat[q] + 1 : proj.arr.song.bar[k - 1].mute;
    } else if (!strcmp(what, "lanes"))
        got = motion_count(proj.arr.lane);
    else if (!strncmp(what, "motion", 6)) {        /* motionT.V.I: what that knob's lane plays now (-1 none) */
        int t, v, i, part;
        sscanf(what, "motion%d.%d.%d", &t, &v, &i);
        part = engine_motion_part(t, v);
        got = engine_motion_value(motion_find(proj.arr.lane, seq.ppat[part], part, t, v, i));
    } else if (!strncmp(what, "laneval", 7)) {     /* lanevalT.V.I.S: the lane's value on step S (255 none, -1 no lane) */
        int t, v, i, st, part, k;
        sscanf(what, "laneval%d.%d.%d.%d", &t, &v, &i, &st);
        part = engine_motion_part(t, v);
        k = motion_find(proj.arr.lane, seq.ppat[part], part, t, v, i);
        got = k < 0 ? -1 : proj.arr.lane[k].val[st];
        if (k >= 0 && getenv("X0X_LANEDUMP")) {
            int j;
            for (j = 0; j < 16; j++)
                printf(" %d", proj.arr.lane[k].val[j]);
            printf("  (lane %d)\n", k);
        }
    }
    else if (!strncmp(what, "playhead", 8))        /* playheadT: track T's step (1-based) */
        got = eng_step[atoi(what + 8)] + 1;
    else if (!strncmp(what, "drumlen", 7) || !strncmp(what, "drumstep", 8)) {   /* drumlenK.V: kit K voice V's own
                                                    * length, 0 = its part's; drumstepK.V: the step it is on (1-based) */
        int k = 0, v = 0, len = what[4] == 'l';
        sscanf(what + (len ? 7 : 8), "%d.%d", &k, &v);
        got = len ? engine_drum_len(k, v) : engine_drum_step(k, v) + 1;
    }
    else if (!strncmp(what, "patfree", 7))         /* patfreeN: word N of the pattern's cells nothing uses any more */
        got = (int)proj.pat[0].free[atoi(what + 7) % 9];
    else if (!strncmp(what, "insmem", 6))         /* insmemS.K: 1 if strip S's insert K has its memory */
        got = engine_ins_has_mem(atoi(what + 6), strchr(what, '.') ? atoi(strchr(what, '.') + 1) : 0);
    else if (!strcmp(what, "mempct"))
        got = project_mem_pct();
    else if (!strcmp(what, "part"))
        got = ui.part;
    else if (!strcmp(what, "help"))                 /* the help card's button + 1, 0 none */
        got = ui.help;
    else if (!strcmp(what, "rec"))
        got = ui.rec;
    else if (!strcmp(what, "wpos"))                 /* step recording: the step to write next (1-based), of the part shown */
        got = ui.wpos[ui.part] + 1;
    else if (!strncmp(what, "recset", 6))           /* recsetK: how it records: 0 mode (0 NORMAL 1 OVERDUB 2 ADD), 1 quantize, 2 the
                                                     * white keys, 3 count-in, 4 knobs */
        got = rs_get(atoi(what + 6));
    else if (!strcmp(what, "skin"))                 /* 0 WALNUT & WIRE .. 3 SIXTEEN TEETH; its colour; dark on light */
        got = skin_now();
    else if (!strcmp(what, "hue"))
        got = hue_now();
    else if (!strcmp(what, "light"))
        got = proj.set.iface >> 6 & 1;
    else if (!strcmp(what, "skins"))                /* GLO held: the skins and colours are on the screen */
        got = ui.skins;
    else if (!strcmp(what, "listsel"))            /* SETUP's line, -1 another screen */
        got = setup_on() ? ui.list_sel : -1;
    else if (!strcmp(what, "sel"))                  /* the selected track of the part on screen */
        got = ui.sel[ui.part];
    else if (!strncmp(what, "knobdef", 7)) {        /* knobdefK: knob K (1-4) on this page at its power-on value */
        pref_t r = pg.r[cur_page()][(atoi(what + 7) - 1) & 3];
        const x0x_param_t *d = pref_desc(r);
        got = d && pref_get(r) == d->def;
    } else if (!strcmp(what, "projsame"))           /* 1: the patterns are as at the last snapproj */
        got = memcmp(proj.pat, pat_snap, sizeof pat_snap) == 0;
    else if (!strncmp(what, "scenepot", 8)) {        /* scenepotN.T.V.I: a pot of scene A (0) or B (1) */
        int n = 0, t = 0, v = 0, i = 0;
        sscanf(what + 8, "%d.%d.%d.%d", &n, &t, &v, &i);
        got = live_scene[n & 1].v[t][v][i];
    } else if (!strcmp(what, "scenes"))              /* PERFORM's scenes stored: bit 0 A, bit 1 B */
        got = live.scene_ok[0] | live.scene_ok[1] << 1;
    else if (!strcmp(what, "over"))                 /* over the page: 0 nothing, 1 the patterns (HOME), 2 copy to (SAVE) */
        got = ui.over;
    else if (!strcmp(what, "overlay"))              /* 0 none, 2 a question */
        got = ui.overlay == O_ASK ? 2 : 0;
    else if (!strcmp(what, "readout"))              /* the knob just turned is over the page, large */
        got = showing();
    else if (!strcmp(what, "readval"))              /* the value it shows, before it is put in words */
        got = pref_shown(ui.show);
    else if (!strcmp(what, "filtline"))             /* the filter as the pictures of it draw it (64: off) */
        got = filter_drawn();
    else if (!strcmp(what, "held"))                 /* the held step on the screen, 1-16.., 0 none */
        got = held_on() ? held_any_step() + 1 : 0;
    else if (!strcmp(what, "page"))                 /* the view's page, 0 the first */
        got = cur_page();
    else if (!strcmp(what, "view")) {               /* the page, by name */
        if (view_named(val) != ui.view) {
            printf("FAIL expect view == %s, got %s\n", val, VIEW_N[ui.view]);
            return 1;
        }
        return 0;
    }
    else if (!strcmp(what, "tempo"))
        got = (int)(seq.bpm + 0.5f);
    else if (!strcmp(what, "clocks_out"))
        got = (int)clock_out_count;
    else if (!strcmp(what, "ducked"))               /* the master's compressor and PUMP: the most taken back, whole dB */
        got = (int)(gr_most + 0.5f);
    else if (!strcmp(what, "noteons"))
        got = (int)note_ons;
    else if (!strncmp(what, "notevel", 7))         /* the last note's velocity on channel CH (1-16) */
        got = note_vel[(atoi(what + 7) - 1) & 15];
    else if (!strcmp(what, "notedrops"))           /* note packets the full out queue dropped */
        got = (int)note_drops;
    else if (!strcmp(what, "ccouts"))              /* CCs sent since the start (or midiclear) */
        got = (int)cc_outs;
    else if (!strcmp(what, "ccblockmax"))          /* the most CCs one audio block sent */
        got = (int)cc_block_max;
    else if (!strncmp(what, "cc", 2) && what[2] >= '0' && what[2] <= '9') {   /* ccCH.N: the last value of CC N
                                                                                * sent on channel CH (1-16), -1 none */
        int c = 1, n = 0;
        sscanf(what, "cc%d.%d", &c, &n);
        got = cc_last[(c - 1) & 15][n & 127];
    } else if (!strcmp(what, "ccoutset"))          /* GLO's CC OUT: 0 OFF, 1 KNOBS, 2 ALL */
        got = proj.set.cc_out;
    else if (!strcmp(what, "mixchset"))            /* MIX MIDI CH as saved: 0 the default (1), 1-16, 17 OFF */
        got = proj.set.mix_ch;
    else if (!strcmp(what, "store_writes"))
        got = (int)store_writes;
    else if (!strcmp(what, "store_marks"))         /* the skins kept since the settings were saved */
        got = (int)store_marks[OBJ_SET];
    else if (!strcmp(what, "store_loud"))          /* objects written while something was heard */
        got = (int)store_loud;
    else if (!strcmp(what, "peak_db_max")) {
        double db = 20.0 * log10(peak_out > 1e-9f ? peak_out : 1e-9f);
        if (db > atof(val)) {
            printf("FAIL expect peak <= %s dBFS, got %.1f\n", val, db);
            return 1;
        }
        printf("  ok peak %.1f dBFS\n", db);
        return 0;
    } else if (!strncmp(what, "fx", 2) && (what[2] == 'l' || what[2] == 'r') && !strncmp(what + 3, "_db_m", 5)) {
        /* fxl_db_max / fxl_db_min / fxr_...: the FX stem's left / right peak since peakreset */
        float pk = peak_fx[what[2] == 'r'];
        double db = 20.0 * log10(pk > 1e-9f ? pk : 1e-9f);
        int mx = what[8] == 'a';
        if (mx ? db > atof(val) : db < atof(val)) {
            printf("FAIL expect %s %s, got %.1f\n", what, val, db);
            return 1;
        }
        printf("  ok %s %.1f dBFS\n", what, db);
        return 0;
    } else if (!strcmp(what, "peak_db_min")) {
        double db = 20.0 * log10(peak_out > 1e-9f ? peak_out : 1e-9f);
        if (db < atof(val)) {
            printf("FAIL expect peak >= %s dBFS, got %.1f\n", val, db);
            return 1;
        }
        printf("  ok peak %.1f dBFS\n", db);
        return 0;
    } else if (!strncmp(what, "hit", 3)) {         /* hitK.V.S: kit K voice V step S set */
        int k, v, s;
        sscanf(what, "hit%d.%d.%d", &k, &v, &s);
        got = sm_get(proj.pat[seq.ppat[k]].drum[k].hit[v], s);
    } else if (!strncmp(what, "dacc", 4)) {        /* daccK.V.S: kit K voice V's own accent on step S */
        int k, v, s;
        sscanf(what, "dacc%d.%d.%d", &k, &v, &s);
        got = drum_acc(k, v, s);
    } else if (!strncmp(what, "light", 5)) {       /* lightN: white key N's light: 0 off, 1 dim, 2 bright */
        const int k = WHITE_K[atoi(what + 5) & 15];
        got = lit_keys >> k & 1u ? 2 : (int)(dim_keys >> k & 1u);
    } else if (!strncmp(what, "black", 5)) {       /* blackN: black key N's light, as lightN */
        const int k = BLACK_K[atoi(what + 5) % 11];
        got = lit_keys >> k & 1u ? 2 : (int)(dim_keys >> k & 1u);
    } else if (!strncmp(what, "accent", 6)) {      /* accentK.S: kit K's accent row, step S */
        int k, s;
        sscanf(what, "accent%d.%d", &k, &s);
        got = sm_get(proj.pat[seq.ppat[k]].drum[k].accent, s);
    } else if (!strncmp(what, "accb", 4)) {        /* accbB.S: 303 B step S accented */
        int b, s;
        sscanf(what, "accb%d.%d", &b, &s);
        got = (proj.pat[seq.ppat[PART_303A + b]].bass[b].step[s].flags & BS_ACCENT) != 0;
    } else if (!strncmp(what, "gate", 4)) {        /* gateB.S: 303 B step S gate */
        int b, s;
        sscanf(what, "gate%d.%d", &b, &s);
        got = bstep_gate(&proj.pat[seq.ppat[PART_303A + b]].bass[b].step[s]);
    } else if (!strncmp(what, "slide", 5)) {       /* slideB.S: 303 B step S slides into the next */
        int b, s;
        sscanf(what, "slide%d.%d", &b, &s);
        got = (proj.pat[seq.ppat[PART_303A + b]].bass[b].step[s].flags & BS_SLIDE) != 0;
    } else if (!strncmp(what, "note", 4)) {
        int b, s;
        sscanf(what, "note%d.%d", &b, &s);
        got = proj.pat[seq.ppat[PART_303A + b]].bass[b].step[s].note;
    } else if (!strncmp(what, "sound", 5)) {       /* soundT.V.I */
        int t, v, i;
        sscanf(what, "sound%d.%d.%d", &t, &v, &i);
        got = proj.sound.v[t][v][i];
    } else if (!strncmp(what, "arpkeys", 7)) {     /* arpkeysB: the keys 303 B's arpeggiator plays */
        got = arp[atoi(what + 7) & 1].nk;
    } else if (!strncmp(what, "arpcount", 8)) {    /* arpcountB: the notes it has played since it started again */
        got = (long)arp[atoi(what + 8) & 1].w.i;
    } else if (!strncmp(what, "arpnote", 7)) {     /* arpnoteB: what it sounds now, -1 nothing */
        got = arp[atoi(what + 7) & 1].sounding - 1;
    } else if (!strncmp(what, "arp", 3)) {         /* arpB.I: its setting I (seq/arp.h A_*) in the pattern it plays */
        int b, i;
        sscanf(what, "arp%d.%d", &b, &i);
        got = arp_get(arp_vals(b & 1), i);
    } else if (!strncmp(what, "userscale", 9)) {   /* userscaleK: the user's scale K (0-7), 0 empty */
        got = scale_user(atoi(what + 9));
    } else if (!strcmp(what, "lanes")) {           /* the pool's lanes in use */
        got = motion_count(proj.arr.lane);
    } else if (!strcmp(what, "mute"))
        got = (int)seq.mute;
    else if (!strcmp(what, "solo"))                 /* seq.solo */
        got = (int)seq.solo;
    else if (!strcmp(what, "silent"))               /* what is not heard: mutes and solos together */
        got = (int)seq_silent(&seq);
    else if (!strcmp(what, "vmute"))                /* drum tracks muted on their own (bit kit * 11 + track) */
        got = (int)seq.vmute;
    else if (!strncmp(what, "rackbyte", 8))        /* rackbyteK: byte K of the last rack reply after its cmd (0 = first arg) */
        got = 5 + atoi(what + 8) < (int)rk_last_n ? rk_last[5 + atoi(what + 8)] : -1;
    else if (!strncmp(what, "rackpush.", 9)) {       /* rackpush.CMD.K: byte K of the last push CMD */
        int c = 0, k = 0;
        sscanf(what + 9, "%d.%d", &c, &k);
        got = k < 34 ? rk_pl[c & 127][5 + k] : -1;
    } else if (!strcmp(what, "swing"))              /* the pattern's swing, 0..100 */
        got = cur_pat()->swing;
    else if (!strcmp(what, "perfon"))             /* PERFORM's effects on (bit PF_*); the latched ones */
        got = (int)live.on;
    else if (!strcmp(what, "perflatched"))
        got = (int)live.latched;
    else if (!strcmp(what, "rackreplies"))
        got = (int)rk_replies;
    else if (!strcmp(what, "rackpushes"))
        got = (int)rk_pushes;
    else if (!strcmp(what, "rackstates"))
        got = (int)rk_states;
    else if (!strcmp(what, "rackchanged"))
        got = (int)rk_changed;
    else if (!strcmp(what, "rackheads"))
        got = (int)rk_heads;
    else if (!strcmp(what, "bpm10"))
        got = (int)(seq.bpm * 10.0f + 0.5f);
    else if (!strncmp(what, "snd", 3)) {           /* sndT_V_I: a stored sound value */
        int t = 0, v = 0, i = 0;
        sscanf(what + 3, "%d_%d_%d", &t, &v, &i);
        got = proj.sound.v[t % NTARGETS][v % NVOICES_MAX][i % NPARAMS_MAX];
    } else {
        printf("FAIL unknown expect %s\n", what);
        return 1;
    }
    if (val[0] == '<' || val[0] == '>') {          /* a bound: "<30", ">0" */
        int lim = (int)strtol(val + 1, 0, 0);
        if (val[0] == '<' ? got >= lim : got <= lim) {
            printf("FAIL expect %s %s, got %d\n", what, val, got);
            return 1;
        }
        printf("  ok %s == %d (%s)\n", what, got, val);
        return 0;
    }
    if (got != (int)strtol(val, 0, 0)) {
        printf("FAIL expect %s == %s, got %d\n", what, val, got);
        return 1;
    }
    printf("  ok %s == %d\n", what, got);
    return 0;
}

#ifndef X0X_WEB
int main(int argc, char **argv)
{
    FILE *sc;
    char line[512], out[400];
    const char *dir = argc > 2 ? argv[2] : ".";
    int lineno = 0, fails = 0;
    if (argc < 2) {
        fprintf(stderr, "usage: x0x_host SCRIPT [OUTDIR]\n");
        return 2;
    }
    sc = fopen(argv[1], "r");
    if (!sc) {
        perror(argv[1]);
        return 2;
    }
    snprintf(out, sizeof out, "%s/midi_out.txt", dir);
    midi_log = fopen(out, "w");
    if (getenv("X0X_SAID_LOG")) {                        /* a reader listens from the start, quietly: the log only */
        said_log_f = fopen(getenv("X0X_SAID_LOG"), "a");
        sim_listen = 1;
        said_print = 0;
    }
    cc_last_clear();
    boot();
    if (sim_listen) {
        static const uint8_t HELLO[] = {ANN_H0, ANN_H1, ANN_H2, ANN_HELLO, ANN_VER};
        ann_frame(HELLO, sizeof HELLO, now_ms);
    }
    while (fgets(line, sizeof line, sc)) {
        char cmd[32] = {0}, a[256] = {0}, b[64] = {0}, c[64] = {0}, line_d[64] = {0}, line_e[64] = {0};
        lineno++;
        if (line[0] == '#' || sscanf(line, "%31s %255s %63s %63s %63s %63s", cmd, a, b, c, line_d, line_e) < 1)
            continue;
        if (!strcmp(cmd, "wait"))
            run_ms((uint32_t)atoi(a));
        else if (!strcmp(cmd, "press") || !strcmp(cmd, "release") || !strcmp(cmd, "tap")) {
            int i = find_name(BTN_N, NB, a);
            if (i < 0) {
                printf("line %d: no button %s\n", lineno, a);
                return 2;
            }
            if (cmd[0] != 'r')
                held_btn |= 1u << i;
            if (cmd[0] == 't')
                run_ms(40);
            if (cmd[0] != 'p')
                held_btn &= ~(1u << i);
            run_ms(cmd[0] == 't' ? 40 : 2);
        } else if (!strcmp(cmd, "key") || !strcmp(cmd, "tapkey") || !strcmp(cmd, "slowtap")) {
            int k = key_of(a);
            if (cmd[0] == 't') {
                set_keys(held_keys | 1u << k);
                run_ms(60);
                set_keys(held_keys & ~(1u << k));
                run_ms(30);
            } else if (cmd[0] == 's') {                  /* a 60 ms tap whose release the UI sees 400 ms late (a long
                                                           * frame or a flash write between) */
                set_keys(held_keys | 1u << k);
                run_ms(2);
                now_ms += 60;
                set_keys(held_keys & ~(1u << k));
                now_ms += 400;
                run_ms(30);
            } else {
                if (!strcmp(b, "down"))
                    set_keys(held_keys | 1u << k);
                else
                    set_keys(held_keys & ~(1u << k));
                run_ms(2);
            }
        } else if (!strcmp(cmd, "page")) {               /* its button, tapped until the page shows */
            int b, v = view_named(a), n = 0;
            for (b = 0; b < NB && !(v >= GROUP[b].v && v < GROUP[b].v + GROUP[b].n); b++)
                ;
            if (v < 0 || b == NB) {
                printf("line %d: no page %s\n", lineno, a);
                return 2;
            }
            for (; ui.view != v && n < 8; n++) {
                if (ui.view == V_PUNCH && b == B_SEL)
                    b = B_HOME;                      /* (SEL is LATCH there) */
                else if (ui.view == V_LIVE)
                    for (b = 0; !(v >= GROUP[b].v && v < GROUP[b].v + GROUP[b].n); b++)
                        ;
                held_btn |= 1u << b;
                run_ms(40);
                held_btn &= ~(1u << b);
                run_ms(40);
            }
        } else if (!strcmp(cmd, "bank") || !strcmp(cmd, "knob")) {
            /* bank N: OCT- / OCT+ to the page's bank N. knob T V I N [MS]: that sound pot's bank, then its knob N
             * detents (MS apart; without MS all at once, exactly N) */
            int to = atoi(a), i = 0, k = 0, n = atoi(line_d), b1 = atoi(b), c1 = atoi(c);
            if (held_any_step() >= 0 && !held_on())
                run_ms(240);                          /* (a step held: its own banks, once they show) */
            if (cmd[0] == 'k') {
                for (i = 0; i < pg.n * 4; i++)
                    if (pg.r[i / 4][i & 3].kind == R_ENG && pg.r[i / 4][i & 3].a == to && pg.r[i / 4][i & 3].b == b1 && pg.r[i / 4][i & 3].c == c1)
                        break;
                k = i & 3;
                to = i / 4;
            }
            if (to >= pg.n) {
                printf("line %d: not on this page: %s\n", lineno, line);
                return 2;
            }
            while (cur_page() != to) {
                const int o = held_any_step() >= 0 && !is_drum() ? B_SEL : cur_page() < to ? B_OCTUP : B_OCTDN;
                held_btn |= 1u << o;
                run_ms(20);
                held_btn &= ~(1u << o);
                run_ms(20);
            }
            if (cmd[0] == 'k' && !line_e[0]) {
                enc_acc[EN_K1 + k] += n;
                accel_off = 1;
                run_ms(1);
                accel_off = 0;
            } else if (cmd[0] == 'k')
                for (; n; n -= n > 0 ? 1 : -1) {
                    enc_acc[EN_K1 + k] += n > 0 ? 1 : -1;
                    run_ms((uint32_t)atoi(line_e));
                }
        } else if (!strcmp(cmd, "setup")) {               /* SETUP's line, by its name with no spaces: SELECT turned to it */
            int i, n;
            const char *x, *y;
            for (i = 0; i < NSETUP; i++) {
                for (x = pref_name(SETUP[i]), y = a; *x && (*x == ' ' || *x == *y); x++)
                    y += *x != ' ';
                if (!*x && !*y)
                    break;
            }
            if (i == NSETUP || !setup_on()) {
                printf("line %d: no line %s\n", lineno, a);
                return 2;
            }
            for (n = i - ui.list_sel; n; n -= n > 0 ? 1 : -1) {
                enc_acc[EN_SELECT] += n > 0 ? 1 : -1;
                run_ms(80);
            }
        } else if (!strcmp(cmd, "part")) {               /* ALGORITHM, turned to the part */
            int p, i, n;
            for (p = 0; p < NPARTS && strcmp(PART_N[p], a); p++)
                ;
            if (p == NPARTS) {
                printf("line %d: no part %s\n", lineno, a);
                return 2;
            }
            for (i = n = 0; i < NPARTS; i++)
                n += (ORDER[i] == p ? i : 0) - (ORDER[i] == ui.part ? i : 0);
            for (; n; n -= n > 0 ? 1 : -1) {
                enc_acc[EN_ALGO] += n > 0 ? 1 : -1;
                run_ms(80);
            }
        } else if (!strcmp(cmd, "turn")) {
            int e = find_name(ENC_N, NE, a), n = atoi(b), s = n > 0 ? 1 : -1;
            if (e < 0) {
                printf("line %d: no encoder %s\n", lineno, a);
                return 2;
            }
            {
                uint32_t gap = c[0] ? (uint32_t)atoi(c) : 80u;   /* turn ENC N [MS]: a detent every MS */
                for (; n; n -= s) {                   /* (80 ms, the default: no acceleration) */
                    enc_acc[e] += s;
                    run_ms(gap);
                }
            }
        } else if (!strcmp(cmd, "spin")) {              /* spin ENC N: all N detents at once, exactly N */
            int e = find_name(ENC_N, NE, a);
            if (e < 0) {
                printf("line %d: no encoder %s\n", lineno, a);
                return 2;
            }
            enc_acc[e] += atoi(b);
            accel_off = 1;                              /* a test's exact values, not a hand's speed */
            run_ms(1);
            accel_off = 0;
        } else if (!strcmp(cmd, "param")) {             /* param T V I VALUE: a sound pot, as a knob would set it */
            int t = atoi(a), v = atoi(b), i = atoi(c), val = atoi(line_d);
            if (t < 0 || t >= NTARGETS || v < 0 || v >= NVOICES_MAX || i < 0 || i >= NPARAMS_MAX) {
                printf("line %d: no param %d %d %d\n", lineno, t, v, i);
                return 2;
            }
            proj.sound.v[t][v][i] = (uint8_t)val;
            engine_set(t, v, i, val);
            run_ms(1);
        } else if (!strcmp(cmd, "arp")) {               /* arp B I VALUE: 303 B's arpeggiator, as its knob would */
            pref_set(PR(R_ARP, atoi(a) & 1, 0, atoi(b)), atoi(c));
            run_ms(1);
        } else if (!strcmp(cmd, "driven")) {            /* the factory mix with its effects on (they start off) */
            engine_sound_driven(&proj.sound);
            ui_host_changed();
            engine_apply_sound(&proj.sound);
            run_ms(1);
        } else if (!strcmp(cmd, "rack")) {              /* rack CMD ARGS..: a rack-protocol request, as the web app sends it */
            uint8_t f[16];
            int k = 0, x, off = 0, used;
            const char *q = line + 4;
            while (k < (int)sizeof f && sscanf(q + off, "%d%n", &x, &used) == 1) {
                f[k++] = (uint8_t)x;
                off += used;
            }
            if (k)
                rk_handle(f, (uint32_t)k);
            run_ms(1);
        } else if (!strcmp(cmd, "fillmarks")) {       /* fillmarks N: as after N choices of a skin since the settings were saved */
            while (store_marks[OBJ_SET] && store_marks[OBJ_SET] < (uint32_t)atoi(a) && store_marks[OBJ_SET] < 256u) {
                store_mark[OBJ_SET][store_marks[OBJ_SET]] = store_mark[OBJ_SET][store_marks[OBJ_SET] - 1u];
                store_marks[OBJ_SET]++;
            }
        } else if (!strcmp(cmd, "usbrec"))
            usb_rec = atoi(a);
        else if (!strcmp(cmd, "master"))
            master = (uint32_t)atoi(a);
        else if (!strcmp(cmd, "midiclear")) {
            cc_last_clear();
        } else if (!strcmp(cmd, "midirate")) {
            midi_rate = (uint32_t)atoi(a);
        } else if (!strcmp(cmd, "settrunc")) {        /* the saved settings cut to N bytes: as a firmware before
                                                       * the last ones were added saved them */
            if (store_len[OBJ_SET] > atoi(a))
                store_len[OBJ_SET] = atoi(a);
        } else if (!strcmp(cmd, "midi")) {
            uint32_t s = (uint32_t)strtoul(a, 0, 16), d1 = (uint32_t)strtoul(b, 0, 16), d2 = (uint32_t)strtoul(c, 0, 16);
            uint32_t cin = s >= 0xF0 ? 0x0F : s >> 4;
            min_q[mi_w++ % MQ] = cin | s << 8 | d1 << 16 | d2 << 24;
        } else if (!strcmp(cmd, "wav")) {
            snprintf(out, sizeof out, "%s/%s", dir, a);
            wav_open(out);
        } else if (!strcmp(cmd, "snapline")) {
            int b = atoi(a) % NBASS;
            line_snap[b] = cur_pat()->bass[b];
        } else if (!strcmp(cmd, "load"))              /* load N: every block costs N% (the guard's input) */
            load_force = atoi(a);
        else if (!strcmp(cmd, "peakreset")) {
            peak_out = gr_most = 0.0f;
            peak_fx[0] = peak_fx[1] = 0.0f;
        } else if (!strcmp(cmd, "wavstop"))
            wav_close();
        else if (!strcmp(cmd, "shot")) {
            snprintf(out, sizeof out, "%s/%s", dir, a);
            png_write(out);
        } else if (!strcmp(cmd, "battery")) {          /* battery N: plat_battery() */
            sim_batt = atoi(a);
        } else if (!strcmp(cmd, "skin")) {             /* skin N [COLOUR] */
            skin_set(atoi(a) & 3);
            skin_hue(atoi(b));
        } else if (!strcmp(cmd, "whole")) {
            fails += screen_whole(lineno);
        } else if (!strcmp(cmd, "leds")) {
            int i;
            printf("  leds: buttons");
            for (i = 0; i < NB; i++)
                if (lit_btn >> i & 1u)
                    printf(" %s", BTN_N[i]);
            printf(" | white");
            for (i = 0; i < 16; i++)
                printf("%c", (lit_keys >> WHITE_K[i] & 1u) ? '#' : (dim_keys >> WHITE_K[i] & 1u) ? 'o' : '.');
            printf(" black");
            for (i = 0; i < 10; i++)
                printf("%c", (lit_keys >> BLACK_K[i] & 1u) ? '#' : (dim_keys >> BLACK_K[i] & 1u) ? 'o' : '.');
            printf("\n");
        } else if (!strcmp(cmd, "expect"))
        {
            const int bad = expect(a, b);
            if (bad)
                printf("  (line %d: %s)\n", lineno, line);
            fails += bad;
        }
        else if (!strcmp(cmd, "projimg")) {
            FILE *f;
            snprintf(out, sizeof out, "%s", a);
            if (!(f = fopen(out, "rb")) || fread(&proj, 1, sizeof proj, f) != sizeof proj) {
                fprintf(stderr, "projimg: %s is not a %zu-byte project image\n", a, sizeof proj);
                return 1;
            }
            fclose(f);
            project_save(0);
            memset(&proj, 0, sizeof proj);
            boot();
        } else if (!strcmp(cmd, "storedump") || !strcmp(cmd, "storeload")) {   /* the simulated flash, whole */
            FILE *f;
            int o, ld = cmd[5] == 'l';
            if (!(f = fopen(a, ld ? "rb" : "wb"))) {
                fprintf(stderr, "%s: cannot open %s\n", cmd, a);
                return 1;
            }
            for (o = 0; o < OBJ_NOBJ; o++) {
                int32_t n = store_len[o];
                if (ld && o >= OBJ_SCENES && fread(&n, 4, 1, f) != 1) {   /* a dump from before ReBorn-1's scenes */
                    for (; o < OBJ_NOBJ; o++)
                        store_len[o] = -1;
                    break;
                } else if (ld && o >= OBJ_SCENES ? fread(store[o], 1, PLAT_STORE_MAX, f) != PLAT_STORE_MAX : 0) {
                    fprintf(stderr, "%s: %s is short\n", cmd, a);
                    return 1;
                } else if (ld && o >= OBJ_SCENES) {
                    store_len[o] = n;
                    continue;
                }
                if (ld ? fread(&n, 4, 1, f) != 1 || fread(store[o], 1, PLAT_STORE_MAX, f) != PLAT_STORE_MAX
                       : fwrite(&n, 4, 1, f) != 1 || fwrite(store[o], 1, PLAT_STORE_MAX, f) != PLAT_STORE_MAX) {
                    fprintf(stderr, "%s: %s is short\n", cmd, a);
                    return 1;
                }
                store_len[o] = n;
            }
            fclose(f);
            if (ld) {                                    /* boot on it */
                memset(&proj, 0, sizeof proj);
                boot();
            }
        } else if (!strcmp(cmd, "noise")) {             /* noise SEED: every step and lane random (no room to save) */
            uint32_t r = (uint32_t)atoi(a) | 1u, i;
            uint8_t *raw = (uint8_t *)proj.pat;
            for (i = 0; i < sizeof proj.pat + sizeof proj.arr; i++) {
                r ^= r << 13;
                r ^= r >> 17;
                r ^= r << 5;
                raw[i] = (uint8_t)r;
            }
            for (i = 0; i < NPAT; i++) {
                int k;
                for (k = 0; k < NKIT; k++) {
                    proj.pat[i].drum[k].len = 64;
                    proj.pat[i].drum[k].rate = 0;
                }
                for (k = 0; k < NBASS; k++) {
                    proj.pat[i].bass[k].len = 64;
                    proj.pat[i].bass[k].rate = 0;
                    proj.pat[i].bass[k].dir = 0;
                }
            }
            proj.arr.song.len = 0;
            for (i = 0; i < NLANE; i++)
                proj.arr.lane[i].used = 0;
        } else if (!strcmp(cmd, "cpu2")) {              /* cpu2 0|1: the simulated second core */
            plat_cpu2_set(atoi(a));
        } else if (!strcmp(cmd, "fillrandom")) {        /* fillrandom SEED: every pattern's drum hits at random
                                                         * (they pack badly: the stream spans several objects) */
            uint32_t r = (uint32_t)atoi(a) * 2654435761u + 1u, p, k, v, w;
            for (p = 0; p < NPAT; p++)
                for (k = 0; k < NKIT; k++)
                    for (v = 0; v < NDRUM; v++)
                        for (w = 0; w < NSW; w++) {
                            r ^= r << 13, r ^= r >> 17, r ^= r << 5;
                            proj.pat[p].drum[k].hit[v][w] = r;
                        }
            mark_dirty();
        } else if (!strcmp(cmd, "snapproj")) {
            memcpy(pat_snap, proj.pat, sizeof pat_snap);
        } else if (!strcmp(cmd, "fakecrash")) {
            host_crash = 1;
        } else if (!strcmp(cmd, "sndrev")) {           /* sndrev N: the project's sound as revision N (saved so) */
            proj.set.snd_rev = (uint8_t)atoi(a);
            live_sc.rev = (uint8_t)atoi(a);            /* (PERFORM's scenes too) */
        } else if (!strcmp(cmd, "lane")) {             /* lane T V I S VALUE: one step of a lane, as recorded */
            int t = atoi(a), v = atoi(b), i = atoi(c), st = atoi(line_d), val = atoi(line_e), part, k = -1;
            if (line_e[0] && st >= 0 && st < NSTEPS) {
                part = engine_motion_part(t, v);
                k = motion_find(proj.arr.lane, seq.ppat[part], part, t, v, i);
                if (k < 0)
                    k = motion_alloc(proj.arr.lane, seq.ppat[part], part, t, v, i);
            }
            if (k < 0) {
                printf("line %d: no lane %d %d %d step %d\n", lineno, t, v, i, st);
                return 2;
            }
            proj.arr.lane[k].val[st] = (uint8_t)val;
        } else if (!strcmp(cmd, "lanefill")) {         /* lanefill T V I A B: a lane's every step, A on the even
                                                         * ones and B on the odd (a busy lane) */
            int t = atoi(a), v = atoi(b), i = atoi(c), part = engine_motion_part(t, v), k, st;
            k = motion_find(proj.arr.lane, seq.ppat[part], part, t, v, i);
            if (k < 0 && (k = motion_alloc(proj.arr.lane, seq.ppat[part], part, t, v, i)) < 0) {
                printf("line %d: no lane %d %d %d\n", lineno, t, v, i);
                return 2;
            }
            for (st = 0; st < NSTEPS; st++)
                proj.arr.lane[k].val[st] = (uint8_t)atoi(st & 1 ? line_e : line_d);
        } else if (!strcmp(cmd, "tearsave")) {          /* tearsave N: the next save stops after N object writes */
            store_tear = atoi(a);
        } else if (!strcmp(cmd, "playsave")) {          /* playsave N: PLAY comes during the save, after N object writes */
            store_play = atoi(a);
        } else if (!strcmp(cmd, "reboot")) {
            store_tear = -1;                            /* the power back */
            memset(&proj, 0, sizeof proj);
            boot();
        } else if (!strcmp(cmd, "backup") || !strcmp(cmd, "restore")) {
            if (strchr(a, '/'))
                snprintf(out, sizeof out, "%s", a);
            else
                snprintf(out, sizeof out, "%s/%s", dir, a);
            if (cmd[0] == 'b') {
                if (sim_backup(out)) {
                    printf("line %d: cannot write %s\n", lineno, out);
                    return 2;
                }
            } else {                                       /* (the device's message after it: main_fm1.c) */
                restore_rc = sim_restore(out);
                ui_say(!restore_rc ? "RESTORED FROM USB" : restore_rc == 10 ? "STOP FIRST, THEN RESTORE"
                       : "RESTORE FAILED", 0);
            }
        } else if (!strcmp(cmd, "backup_damage")) {     /* a byte of a backup file changed; head: made Polly's */
            FILE *bf;
            snprintf(out, sizeof out, "%s/%s", dir, a);
            if ((bf = fopen(out, "r+b"))) {
                long n;
                fseek(bf, 0, SEEK_END);
                n = ftell(bf);
                if (!strcmp(b, "head") && n <= (long)sizeof sim_img) {
                    fseek(bf, 0, SEEK_SET);
                    if (fread(sim_img, 1, (size_t)n, bf) == (size_t)n) {
                        memcpy(sim_img, "PLYB", 4);
                        sim_wr32(sim_img + 12, sim_crc32(0, sim_img, 12));
                        sim_wr32(sim_img + n - 4, sim_crc32(0, sim_img, (size_t)n - 4));
                        fseek(bf, 0, SEEK_SET);
                        fwrite(sim_img, 1, (size_t)n, bf);
                    }
                } else {
                    int c;
                    fseek(bf, n / 2, SEEK_SET);
                    c = fgetc(bf);
                    fseek(bf, n / 2, SEEK_SET);
                    fputc(c ^ 1, bf);
                }
                fclose(bf);
            }
        } else if (!strcmp(cmd, "listen")) {
            static const uint8_t HELLO[] = {ANN_H0, ANN_H1, ANN_H2, ANN_HELLO, ANN_VER};
            sim_listen = 1;
            said_len = 0;
            said_log[0] = 0;
            ann_frame(HELLO, sizeof HELLO, now_ms);
            run_ms(40);
        } else if (!strcmp(cmd, "speakdump")) {        /* every screen's text for a screen reader, to stdout */
            speak_dump();
        } else if (!strcmp(cmd, "where")) {
            static const uint8_t WHERE[] = {ANN_H0, ANN_H1, ANN_H2, ANN_WHERE};
            ann_frame(WHERE, sizeof WHERE, now_ms);
            run_ms(40);
        } else if (!strcmp(cmd, "said_none")) {
            if (said_count) {
                printf("line %d: said_none: %u said\n", lineno, said_count);
                fails++;
            }
        } else if (!strcmp(cmd, "said")) {
            char *t = line + 4, *e;
            while (*t == ' ')
                t++;
            e = t + strlen(t);
            while (e > t && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' '))
                *--e = 0;
            if (!strstr(said_log, t)) {
                printf("line %d: said \"%s\": not said (since the last check: %s)\n", lineno, t,
                       said_len ? said_log : "nothing\n");
                fails++;
            }
            said_len = 0;
            said_log[0] = 0;
            said_count = 0;                             /* (said_none: nothing since this check) */
        } else if (!strcmp(cmd, "echo"))
            printf("%s", line + 5);
        else {
            printf("line %d: unknown command %s\n", lineno, cmd);
            return 2;
        }
    }
    wav_close();
    if (midi_log)
        fclose(midi_log);
    printf("host: %u ms simulated, %u blits, render %.1f%% of real time (host CPU)%s\n", now_ms, blits,
           render_budget_ns_total > 0 ? 100.0 * render_ns_total / render_budget_ns_total : 0.0,
           fails ? ", EXPECTATIONS FAILED" : "");
    if (getenv("X0X_PROFILE")) {
        static const char *const N[ENG_PROF_N] = {"909", "808", "303A", "303B", "FX", "MASTER", "SEQ"};
        uint64_t tot = 0;
        int k;
        for (k = 0; k < ENG_PROF_N; k++)
            tot += prof_tot[k];
        printf("profile (share of the render, ns per sample):");
        for (k = 0; k < ENG_PROF_N; k++)
            printf(" %s %.1f%% (%.1f)", N[k], tot ? 100.0 * (double)prof_tot[k] / (double)tot : 0.0,
                   ins_frames ? (double)prof_tot[k] / (double)ins_frames : 0.0);
        printf("\n");
    }
    if (ins_frames && ins_total)
        printf("host: playing, %.0f instructions / sample (mean), %.0f in the worst block\n",
               (double)ins_total / (double)ins_frames, (double)ins_block_max / 256.0);
    return fails ? 1 : 0;
}
#endif /* X0X_WEB */
