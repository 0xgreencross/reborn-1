/* SPDX-License-Identifier: GPL-3.0-only
 * Boot, audio ISR and main loop adapted from Felucca's main.c / audio.c, Copyright (C) 2026
 * Leo Kuroshita (@kurogedelic), Hugelton Instruments. */
/* X0X on the FM-1: boot (WDT first, boot-loop guard, guards), LCD, input (TIMER5 10 kHz),
 * audio (ALNK0), USB; then the main loop: UI at ~60 frames/s, input polled in between. */
extern uint32_t _data_start[], _data_end[], _data_load[], _bss_start[], _bss_end[];
extern uint32_t _pool_start[], _pool_end[], _rt_start[], _rt_end[], _rt_load[], _c1_start[], _c1_end[], _c1_load[],
    _hot_start[], _hot_end[], _hot_load[];

#include "../unpack.h"

/* --------------------------------------------------------------- audio --- */
/* X0X: 512-frame halves (11.6 ms; Felucca 256). The render runs inside the DMA's deadline, and a
 * busy pattern averaging ~80 % ran over it about one half in 300 (a heavy step): a dropped half.
 * Twice the half averages a heavy step over twice the time, for one more half of latency. */
#define HALF_FRAMES 512u                    /* I2S half buffer: 11.6 ms at 44.1 kHz */
#define HALF_WORDS (HALF_FRAMES * 2u)
#define REND_FRAMES 256u                    /* engine_render's most per call */
#if FELUCCA_UAC
_Static_assert(REND_FRAMES == UA_HALF, "usb.c sizes the USB audio ring band for this block");
#endif
static int32_t abuf[2u * HALF_WORDS] __attribute__((aligned(4)));

#define DBG_MAGIC 0x44424731u                       /* "DBG1": read with `fm1t memr` */
struct x0x_dbg {
    uint32_t magic, halves, max_us, nested, in_audio, late, timer_irqs, ui_frames;
    uint32_t last_us, cpu_q8, boots, stage;
    uint32_t crash_seen;                            /* the crash count already reported at a boot */
} x0x_dbg __attribute__((section(".noinit")));
static uint8_t safe_mode;
#if X0X_DEBUG
/* development: the slowest block since boot, taken apart (read over USB: tools/fm1_debug.py) */
extern volatile uint32_t eng_dbg_wait, eng_dbg_nsub;
extern uint8_t plat_vdc14_level, plat_sysvdd_level;   /* plat_fm1.c: PERF's supplies */
static volatile uint32_t dbg_tmr;                   /* 24 MHz ticks of TIMER5 nested in the render */
struct x0x_worst_s {
    uint32_t magic, us, wait, tmr, nsub, half_no, over90, over100, blocks, late_in;
} x0x_worst;
#endif                           /* two failed boots: no audio, USB on (safe_main) */

static void render_block(int32_t *o, uint32_t gap)  /* ALNK0: one half, measured */
{
    uint32_t t0 = fm1_ticks(), us, budget = HALF_FRAMES * 1000000u / FS;
    x0x_dbg.in_audio = 1;
    bbox.audio = 1;
    fm1_ic_share(0);                                /* the whole instruction cache is the sound's while it renders */
#if FELUCCA_UAC
    uac_render_start();
    bbox.audio = 2;
    if (gap)
        uac_refit();
#endif
    {
        uint32_t k;
        for (k = 0; k < HALF_FRAMES; k += REND_FRAMES) {
            const uint8_t quiet = gap == 1u || bt_quiet || (bbox.main_ms && fm1_ms - bbox.main_ms > 1000u && audio_cpu_pct > 90u);
#if FELUCCA_UAC
            bbox.audio = 3;
            ua_alone = quiet;
            uac_block();                            /* the USB step for the block; the stems tap during it */
#endif
            bbox.audio = 4;
            if (quiet) {
                /* silence: a flash erase has just ended, and this half is half played: the engine goes on with the next,
                 * whole (PLAY pressed meanwhile loses nothing); or the radio calibrates (ble_fm1.c), or a render past
                 * its time has kept the main loop out for a second: it gets one turn, or the watchdog would restart the
                 * FM-1 (one core, everything up) */
                uint32_t j;
                for (j = 0; j < 2u * REND_FRAMES; j++)
                    o[2u * k + j] = 0;
            } else
                engine_render(o + 2u * k, REND_FRAMES);
            bbox.audio = 5;
#if FELUCCA_UAC
            uac_tap(o + 2u * k, REND_FRAMES);       /* the USB audio input: the same master output */
#endif
            engine_volume(o + 2u * k, REND_FRAMES);     /* USB AUDIO FULL: the MASTER knob after the tap */
        }
    }
    us = (fm1_ticks() - t0) / FM1_TICKS_PER_US;
    fm1_ic_share(1);                                /* between the halves the screen fills one way only: in a silence it would drive the
                                                     * sound's code out, and the next hit would have to fetch it all */
#if X0X_DEBUG
    x0x_worst.magic = 0x57525354u;                  /* "WRST" */
    x0x_worst.blocks++;
    if (us * 100u > budget * 90u)
        x0x_worst.over90++;
    if (us > budget)
        x0x_worst.over100++;
    if (us > x0x_worst.us) {
        x0x_worst.us = us;
        x0x_worst.wait = eng_dbg_wait;
        x0x_worst.tmr = dbg_tmr;
        x0x_worst.nsub = eng_dbg_nsub;
        x0x_worst.half_no = x0x_dbg.halves;
    }
    eng_dbg_wait = eng_dbg_nsub = 0;
    dbg_tmr = 0;
#endif
    x0x_dbg.cpu_q8 = (x0x_dbg.cpu_q8 * 15u + (us * 256u) / budget) / 16u;
    audio_cpu_pct = (x0x_dbg.cpu_q8 * 100u) >> 8;
    if (us * 100u / budget > audio_peak_pct)
        audio_peak_pct = us * 100u / budget;        /* the PERF screen's peak (read and reset) */
    engine_load(us * 100u / budget, HALF_FRAMES);
    x0x_dbg.halves++;
    x0x_dbg.last_us = us;
    if (us > x0x_dbg.max_us)
        x0x_dbg.max_us = us;
    x0x_dbg.in_audio = 0;
    bbox.audio = 0;
    us = fm1_ticks() - t0;
    if (us > bbox.audio_max)
        bbox.audio_max = us;
}

/* A block that ends a little after its half has begun to play costs nothing: it is written from the front, ahead of
 * the DMA, and the next one starts late and catches up. So the half is acknowledged before the render (after it, the
 * next half's request went with it, and one block 4 % over dropped the whole next half: 11.6 ms of old sound).
 * More than HALF_LATE behind, the DMA would overtake: that half is let go, a dropout. */
#define HALF_TICKS (HALF_FRAMES * 10000u / (FS / 100u) * FM1_TICKS_PER_US)   /* a half, 24 MHz ticks */
#define HALF_LATE (HALF_TICKS * 2u / 5u)
void fm1_alnk0_irq(void)                            /* via isr_alnk0 (hal/fm1_isr.S) */
{
    uint32_t began = fm1_ticks();                   /* when the half now playing began */
    uint8_t p = fm1_audio_pending();
    fm1_audio_ack_aux(p);
    while (p & FM1_AUDIO_HALF) {
        uint32_t half = fm1_audio_free_half(), gap = flash_gap;
        int late;
        if (gap)
            flash_gap = gap == 1u ? 2u : 0u;
        fm1_audio_ack_half();
        render_block(&abuf[half * HALF_WORDS], gap);
        p = fm1_audio_pending();
        began += HALF_TICKS;
        /* the first half after a flash erase starts anywhere in the DMA's, and is silence: it is a dropout if anything
         * was heard before, and none if the erase fell into silence, as a save's does */
        if (gap == 1u)
            late = !engine_quiet_ms() && !engine_hushed();
        else
            late = (p & FM1_AUDIO_HALF) && (int32_t)(fm1_ticks() - began) > (int32_t)HALF_LATE;
        if (late) {
#if X0X_DEBUG
            x0x_worst.late_in++;
#endif
            x0x_dbg.late++;                         /* the DMA moved on while we rendered */
            audio_xruns++;
        }
        if ((p & FM1_AUDIO_HALF) && (late || gap == 1u)) {   /* begin again with the next whole half */
            fm1_audio_ack_half();
            break;
        }
    }
}
extern void isr_alnk0(void);

static void audio_init(void)
{
    uint32_t i;
    for (i = 0; i < 2u * HALF_WORDS; i++)
        abuf[i] = 0;
    fm1_audio_init(abuf, HALF_WORDS, isr_alnk0, 3);
}

static void audio_silence(void)                     /* IRQs off (flash erase): the DMA would loop stale audio */
{
    uint32_t i;
    for (i = 0; i < sizeof abuf / sizeof abuf[0]; i++)
        abuf[i] = 0;
}

/* ------------------------------------------------------------ timer --- */
static uint8_t usb_due;
static __attribute__((noinline)) void tick_poll(void)
{
    usb_poll();
#if X0X_TRS
    uart_midi_poll();                               /* the TRS jack: same context, same queue */
#endif
}
static void (*const volatile tick_poll_far)(void) = tick_poll;
/* Runs from RAM (HOT, tools/build.py), what it calls inlined but the 2 kHz poll: 10,000 times a second, mostly nested
 * in a render whose code has taken the instruction cache, so from the flash each tick fetched its own again. */
void fm1_timer5_irq(void)
{
    static uint32_t sub, late;
    uint32_t tt0 = fm1_ticks(), pc = fm1_irq_reti();
    bbox.timer = 1;
    fm1_timer5_ack();
    x0x_dbg.timer_irqs++;
    if (x0x_dbg.in_audio)
        x0x_dbg.nested++;
    fm1_input_tick();
    key_stamp(fm1_ms);                              /* the keys' press and release times (plat_key_tap_ms) */
    /* 2 kHz: all USB SIE traffic lives here. This ISR now nests into the audio render (so the key
     * matrix keeps its rhythm, below); USB shares the MIDI queues with the audio ISR, so a poll that
     * falls inside the render waits for the first tick outside it, as it did before the nesting. */
    if (sub % 5u == 0u)
        usb_due = 1;
    if (usb_due && !x0x_dbg.in_audio) {
        usb_due = 0;
        bbox.timer = 2;
        tick_poll_far();
    }
#if FELUCCA_UAC
    /* The USB audio stream cannot wait for the render (one packet per 1 ms frame, a render takes up to ~11.6 ms): it runs
     * nested too. It touches only EP4 (INDEX is set on every access) and the consumer side of its ring, and usb_poll never
     * runs nested, so the two never interleave. And at 10 kHz: a 10-channel packet (900 B) takes ~0.65 ms on the bus and
     * TxPktRdy clears only when it has gone, so at 2 kHz the next packet often missed the next frame (macOS measured 89 %
     * of 44.1 kHz). Cheap while a packet waits: two SIE accesses */
    uac_service();
#endif
    if (++sub == 10u)
        sub = 0;
    {
        static uint32_t last, acc;
        uint32_t now = fm1_ticks();
        acc += now - last;
        last = now;
        while (acc >= 1000u * FM1_TICKS_PER_US) {
            acc -= 1000u * FM1_TICKS_PER_US;
            fm1_ms++;
        }
    }
    if (fm1_ms - bbox.main_ms > 2000u && fm1_ms - late > 500u) {   /* the main loop hangs: where? */
        late = fm1_ms;
        bbox.pc[bbox.npc++ & 3u] = pc;
    }
#if FELUCCA_UAC
    bbox.usb = uac.alt | (uint32_t)uac.go << 8 | (uint32_t)uac.flowing << 16 | (uint32_t)uac.queued << 24;
#endif
    bbox.timer = 0;
    tt0 = fm1_ticks() - tt0;
    if (tt0 > bbox.timer_max)
        bbox.timer_max = tt0;
#if X0X_DEBUG
    if (x0x_dbg.in_audio)
        dbg_tmr += tt0;
#endif
}
extern void isr_timer5(void);

/* ------------------------------------------------------------- boot --- */
#define BOOTGUARD_MAGIC 0x42475244u
struct bootguard_s bootguard __attribute__((section(".noinit")));   /* declared in x0x.c (ota_commit) */

static void hexs(char *b, uint32_t v)
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        b[i] = "0123456789ABCDEF"[(v >> (28u - 4u * i)) & 15u];
    b[8] = 0;
}

static void fm1_fault(const fm1_crash_t *c)
{
    char b[12];
    uint32_t t0;
    if (fm1_c1_on)
        fm1_cpu1_bar();                             /* a crash beside the second core: one core until power-off */
    fm1_audio_stop();
    lcd_fill(0, 0, 240, 240, RGB(160, 0, 0));
    draw_text_box(0, 8, 240, &FONT_S, "REBORN-1 CRASH", C_WHITE, 1);
    hexs(b, c->vec);
    draw_text_box(10, 40, 220, &FONT_S, b, C_WHITE, 0);
    hexs(b, c->pc);
    draw_text_box(10, 60, 220, &FONT_S, b, C_WHITE, 0);
    hexs(b, c->emu);
    draw_text_box(10, 84, 220, &FONT_S, b, C_WHITE, 0);
    hexs(b, c->dbg);
    draw_text_box(10, 102, 220, &FONT_S, b, C_WHITE, 0);
    hexs(b, c->rets);
    draw_text_box(10, 120, 220, &FONT_S, b, C_WHITE, 0);
    t0 = fm1_ticks();
    while ((uint32_t)(fm1_ticks() - t0) < 4000u * 1000u * FM1_TICKS_PER_US)
        ;
    fm1_reboot();
}

void plat_restart(const char *why)                  /* nothing is saved; a barred second core may start again, as after a
                                                     * power-off (if GLO > 2ND CORE is on) */
{
    fm1_c1_bar.barred = 0;
    fm1_audio_stop();
    lcd_fill(0, 0, 240, 240, C_BLACK);
    draw_text_box(0, 110, 240, &FONT_S, why, C_WHITE, 1);
    fm1_delay_ms(20);
    usb_detach();
    fm1_delay_ms(30);
    bootguard.pending = 0;                          /* intentional reset: not a failed boot */
    fm1_reboot();
}

static void enter_uboot(const char *why)
{
    fm1_audio_stop();
    lcd_fill(0, 0, 240, 240, C_BLACK);
    draw_text_box(0, 110, 240, &FONT_S, why, C_WHITE, 1);
    fm1_delay_ms(20);
    usb_detach();
    fm1_delay_ms(30);
    bootguard.pending = 0;                          /* intentional reset: not a failed boot */
    fm1_enter_uboot();
}

/* SAFE MODE: X0X crashed (or hung) twice while starting. Nothing that makes sound runs: no audio,
 * no engine, no UI; USB is on, so the web installer (X0X, or the stock firmware) and M-UPGRADE can
 * reach it. PLAY tries X0X again. The chip's own update mode stays the last resort (fm1_cstart). */
static __attribute__((noinline)) void safe_main(void)
{
    char b[24];
    uint32_t t0, play, both, t_oct;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    draw_text_box(0, 18, 240, &FONT_B, "SAFE MODE", C_HI, 1);
    draw_text_box(0, 52, 240, &FONT_S, bootguard.failed >= 2u ? "IT CRASHED TWICE" : "ITS CODE IS DAMAGED", C_WHITE, 1);
    draw_text_box(0, 72, 240, &FONT_S, bootguard.failed >= 2u ? "WHILE STARTING." : "IN THE MEMORY.", C_WHITE, 1);
    draw_text_box(0, 102, 240, &FONT_S, "NO SOUND. USB IS ON:", C_WHITE, 1);
    draw_text_box(0, 122, 240, &FONT_S, "REINSTALL REBORN-1", C_WHITE, 1);
    draw_text_box(0, 142, 240, &FONT_S, "FROM THE COMPUTER.", C_WHITE, 1);
    draw_text_box(0, 172, 240, &FONT_S, "PLAY: TRY AGAIN", C_HI, 1);
    draw_text_box(0, 190, 240, &FONT_S, "HOLD OCT- + OCT+: UPDATE", C_GRAY, 1);
    if (fm1_crash.magic == FM1_CRASH_MAGIC) {
        b[0] = 'P';
        b[1] = 'C';
        b[2] = ' ';
        hexs(b + 3, fm1_crash.pc);
        draw_text_box(0, 208, 240, &FONT_S, b, C_GRAY, 1);
    }
    fm1_input_init();
    panel_init();
    usb_start();
    fm1_timer5_start(isr_timer5, 1);
    fm1_guard_lock_top();
    fm1_irq_enable_all();
    play = 1u << panel.btn[B_PLAY];
    both = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
    t0 = t_oct = fm1_ms;
    for (;;) {
        fm1_wdt_feed();
        usb_retry(fm1_ms);
        if (bootguard.pending && fm1_ms - t0 > 10000u)
            bootguard.pending = 0;                  /* safe mode itself is up: not another failed boot */
        if ((fm1_in.buttons & play) && fm1_ms - t0 > 500u) {
            bootguard.failed = 0;                   /* try X0X again, from scratch */
            bootguard.pending = 0;
            draw_text_box(0, 172, 240, &FONT_S, "STARTING REBORN-1...", C_HI, 1);
            usb_detach();
            fm1_delay_ms(30);
            fm1_reboot();
        }
        if ((fm1_in.buttons & both) != both)        /* OCT- + OCT+ held 5 s: the chip's update mode, as in X0X
                                                     * (fm1-x0x#20: with USB gone, the only way left) */
            t_oct = fm1_ms;
        else if (fm1_ms - t_oct > 5000u)
            enter_uboot("UBOOT");
        ota_service();
        if (usb.ota_req) {
            usb.ota_req = 0;
            if (flash_ok)
                ota_session();                      /* an install commits and resets; else back here */
        }
        if (usb.uboot_req)
            enter_uboot("UBOOT (USB)");
    }
}

/* ------------------------------------------------- backup and restore --- */
/* backup.c's hooks: the project to a file and back over USB (tools/fm1_backup.py, web/backup/index.html) */
#if X0X_DEBUG
uint32_t rs_auto;                                   /* development: 1 answers the question yes, 2 no (fm1_debug poke) */
#endif
static int rs_fetch(uint32_t addr, uint8_t *dst, uint32_t n) { return ota_read(addr, dst, n); }
static int rs_note(uint32_t addr)                   /* (past the question: no session deadline, 3 tries) */
{
    uint8_t b[8];
    ota_deadline = 0;
    return ota_read(addr, b, 8);
}
static int rs_playing(void) { return seq_busy(&seq); }
static void rs_begin(void)                          /* a backup is coming: patient now (5 s a read, 2 min in all) */
{
    ota_try_ms = 5000u;
    ota_deadline = ota_now_ms() + 120000u;
}
static void rs_show(uint32_t pct)
{
    char b[8];
    uint32_t i = 0;
    if (pct >= 100u)
        b[i++] = '1';
    if (pct >= 10u)
        b[i++] = (char)('0' + pct / 10u % 10u);
    b[i++] = (char)('0' + pct % 10u);
    b[i++] = '%';
    b[i] = 0;
    if (!pct)
        lcd_fill(0, 0, 240, 240, C_BLACK);
    draw_text_box(0, 92, 240, &FONT_B, "RESTORE FROM USB", C_WHITE, 1);
    draw_text_box(0, 124, 240, &FONT_S, b, C_HI, 1);
}
static int rs_ask(void)                             /* SEL yes, HOME no; playing or 60 s: no */
{
    uint32_t t0 = fm1_ms, was = plat_buttons(), sel = 1u << B_SEL, home = 1u << B_HOME;
    int yes = -1;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    draw_text_box(0, 64, 240, &FONT_B, "RESTORE FROM USB?", C_WHITE, 1);
    draw_text_box(0, 92, 240, &FONT_S, "REPLACES THE PROJECT:", C_GRAY, 1);
    draw_text_box(0, 112, 240, &FONT_S, "SOUND, PATTERNS, SONG", C_GRAY, 1);
    draw_text_box(0, 150, 240, &FONT_B, "SEL  YES      HOME  NO", C_HI, 1);
    while (yes < 0 && fm1_ms - t0 < 60000u) {
        uint32_t b = plat_buttons(), down = b & ~was;
        fm1_wdt_feed();
        was = b;
        if (down & sel)
            yes = 1;
        else if ((down & home) || rs_playing())
            yes = 0;
#if X0X_DEBUG
        if (rs_auto)
            yes = rs_auto == 1u;
#endif
    }
    for (t0 = fm1_ms; plat_buttons() && fm1_ms - t0 < 3000u;)
        fm1_wdt_feed();                             /* let go first: the UI must not take the press as its own */
    return yes > 0;
}
static void rs_reload(void) { app_restored(); }
static int rs_rec_erase(void) { return ota_erase(RS_REC); }
static int rs_rec_prog(uint32_t off, const void *src, uint32_t n) { return ota_prog(RS_REC + off, src, n); }
static int rs_rec_read(uint32_t off, void *dst, uint32_t n) { return ota_fread(RS_REC + off, dst, n); }
static int bu_room(void)                            /* the SysEx ring empty: a frame goes in whole; -1: USB gone */
{
    if (!usb.config || usb.suspended)
        return -1;
    return so_w == so_r;
}
static int bu_send(const uint8_t *p, uint32_t n) { return ota_wire_send(p, n); }
static void bu_flush(void) { ui_flush(); }
static int bu_unsaved(void) { return ui_dirty(); }
static void bu_hold(int on) { ui_hold_saves(on); }

/* the main loop: the host's backup and restore requests (ota.c's framing; ota_service hands them over) */
static void backup_service(uint32_t req)
{
    if (req == 11u && ota_dec[2] == BU_REQ && bu_rd32(ota_dec + 6) == BU_MAGIC && flash_ok)
        bu_start();                                 /* a backup to the host: streamed by bu_step, playing on */
    bu_step();
    if (req == 15u && ota_dec[2] == RS_REQ && flash_ok) {
        uint32_t len = ota_rd32(ota_dec + 6), crc = ota_rd32(ota_dec + 10);
        int begun = 0, rc;
        if (bu.on)
            bu_stop();                              /* (a backup streaming: given up) */
        ota_try_ms = 300u;                          /* its head first: a host that does not answer costs a second */
        ota_deadline = ota_now_ms() + 3000u;
        rc = restore_rx(len, crc, &begun);
        ota_try_ms = 5000u;
        ota_deadline = 0;
        if (begun && rc)
            ui_redraw();                            /* (restored: app_restored drew it all again) */
        (rc ? ui_warn : ui_say)(!rc ? "RESTORED FROM USB" : rc == RS_E_PLAYING ? "STOP FIRST, THEN RESTORE"
                                : rc == RS_E_NO ? "NOT RESTORED" : "RESTORE FAILED", 0);
#if X0X_DEBUG
        rs_auto = 0;
#endif
    }
}

static void fm1_main(void)
{
    int32_t knob = 512 * 16;
    uint32_t last_frame = 0, k;
    {
        uint32_t f = irq_save();
        fm1_vdc14_raise(7);                         /* M-VAVE's own supplies before anything loads them: */
        fm1_sysvdd_raise(15);                       /* 1.60 V, then 1.38 V (fm1_sys.h) */
        (void)fm1_power_stock();                    /* and the rest of its power setup: the 1.3 V rail on the DC-DC. On
                                                     * the linear regulator the boot loader leaves it on, the FM-1
                                                     * hung within seconds of the radio's start with both cores */
        plat_vdc14_level = (uint8_t)fm1_vdc14();
        plat_sysvdd_level = (uint8_t)fm1_sysvdd();
        plat_power_regs = fm1_power_regs();
        if (!bootguard.failed)                      /* V16's boot loader leaves 320 MHz (fm1_clock.h). After a start that */
            (void)fm1_clock_stock();                /* failed, the clock as it was: the change could be why */
        flash_ok = FM1B_FLASH_JEDEC_OK(FL_FAR(fl_jedec_ram)());   /* a known 1 MiB part, else RAM only */
        irq_restore(f);
        if (flash_ok) {
            rs_boot();                              /* a restore's commit cut short by a power loss: finished */
            fl_plain_window_init();                 /* what lies outside the image, read as plaintext through XIP */
            ota_boot_cleanup();
        }
    }
    lcd_init();
    palette_set(1);
    lcd_fill(0, 0, 240, 240, C_BLACK);              /* black until the boot splash (app/splash.c) */
    if (x0x_dbg.magic != DBG_MAGIC) {
        memset(&x0x_dbg, 0, sizeof x0x_dbg);
        x0x_dbg.magic = DBG_MAGIC;
    }
    if (safe_mode)
        safe_main();                                /* never returns */
    if (fm1_crash.magic == FM1_CRASH_MAGIC && fm1_crash.count != x0x_dbg.crash_seen) {
        char b[16];                                 /* a crash since the last boot: say so, a moment */
        x0x_dbg.crash_seen = fm1_crash.count;
        b[0] = 'P';
        b[1] = 'C';
        b[2] = ' ';
        hexs(b + 3, fm1_crash.pc);
        draw_text_box(0, 176, 240, &FONT_S, fm1_crash.core == 1 ? "THE SECOND CORE CRASHED"
                      : "RESTARTED AFTER A CRASH", RGB(255, 80, 60), 1);
        draw_text_box(0, 196, 240, &FONT_S, b, C_GRAY, 1);
        fm1_wdt_feed();
        fm1_delay_ms(2500);
        fm1_wdt_feed();
    }
    x0x_dbg.boots++;
    x0x_dbg.max_us = 0;
    fm1_input_init();
    fm1_adc_init();
    panel_init();
    led_pos_init();
    plat_perf_init();
    {   /* the drum samples outside the image (tools/gen_rb_samples.py), if the installer put them there */
        uint32_t at, n, crc;
        int k, bad = 0;
        for (k = 0; k < RBD_EXT; k++) {
            rbd_ext_info(k, &at, &n, &crc);
            if (flash_ok && st_crc32(fm1_xip_ptr(at), n) == crc)
                rbd_ext_set(k, fm1_xip_ptr(at));
            else
                bad = 1;
        }
        if (bad)
            draw_text_box(0, 196, 240, &FONT_S, "SOME DRUMS MISSING: REINSTALL", RGB(255, 80, 60), 1), fm1_delay_ms(2500);
    }
    engine_init(proj.pat, &proj.arr.song, proj.arr.lane, &proj.sound);
    if (project_load() != 0)
        project_defaults();                         /* nothing saved yet (or another format) */
    engine_apply_sound(&proj.sound);
    seq.bpm = (float)proj.set.bpm_x10 / 10.0f;
    seq.accent_q7 = proj.set.accent_q7;
    project_apply_io();                             /* clock and notes out, the MIDI channels, the output */
    if (plat_cpu2_barred() && !proj.set.one_core) { /* it crashed (or was given up) with two cores: one from now on */
        proj.set.one_core = 1;
        project_save_settings();                    /* written now, on one core, not in the session that crashed;
                                                     * GLO > 2ND CORE turns it back on */
    }
    if (!proj.set.one_core && !bootguard.failed)    /* after a failed start, one core (as Melodee) */
        plat_cpu2_set(1);                           /* the second core: at power-on, before the audio and the
                                                     * timers, as Melodee starts it (started later, it does not
                                                     * reach its entry); if it does not answer, one core */
    bt_boot(bootguard.failed != 0);                 /* (project_apply_io said whether it is on) */
    if (bt_state() == BT_WAIT) {                    /* the radio measures itself: before the audio and the timers, the
                                                     * second core up but idle, as M-VAVE's firmware does it */
        fm1_wdt_feed();
        bt_radio();
        fm1_wdt_feed();
        cpu2_from = 400u;                           /* the second core's first job, ms (Optimist's docs/DUAL-CORE.md:
                                                     * with the power setup, what ended its crashes) */
    }
    audio_init();
    usb_start();
#if X0X_TRS
    uart_midi_init();                               /* before TIMER5: it read-modify-writes port H too */
#endif
    /* above ALNK0 (3): the key / encoder / LED matrix is scanned one column per tick and must keep
     * its rhythm. Below the audio (as Felucca has it), a render that takes most of its 5.8 ms half
     * buffer stopped the scan for milliseconds: fast encoder turns lost their steps, and the column
     * lit when the render began stayed lit through it, so the LEDs flickered with the audio load. */
    fm1_timer5_start(isr_timer5, 5);                /* (Bluetooth between them, 4: ble_fm1.c) */
    fm1_guard_lock_top();
    fm1_irq_enable_all();
    fm1_delay_ms(30);
    if ((fm1_in.buttons & 3u) == 3u)
        panel_setup();                              /* OCT- + OCT+ held at power-on */
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui_init();
    {   /* the boot splash: 3 s, drawn live; the audio and USB are already running */
        uint32_t t0 = fm1_ms, t = t0, d;
        while (ui_splash_frame(fm1_ms - t0)) {
            d = fm1_ms - t;                             /* how smooth it was: read over USB (plat_bbox) */
            t += d;
            splash_n++;
            if (d > splash_max)
                splash_max = (uint16_t)d;
            fm1_wdt_feed();
            usb_retry(fm1_ms);
        }
        ui_splash_end();
    }

    for (;;) {
        fm1_wdt_feed();
        bbox.main_ms = fm1_ms;
        usb_retry(fm1_ms);
        if (fm1_ms > 30000u && bootguard.pending) {     /* a crash or hang in the first 30 s counts */
            bootguard.pending = 0;
            bootguard.failed = 0;
        }
        {
            int32_t b = fm1_adc_read(FM1_ADC_BATT);     /* the battery: a slow average (plat_battery) */
            if (b > 0)
                batt_raw = batt_avg(batt_raw, b);
        }
        {
            int32_t a = fm1_adc_read(FM1_ADC_MASTER);
            if (a >= 0) {
                uint32_t k10;
                knob += (a * 16 - knob) / 8;
                k10 = (uint32_t)(knob / 16);
                master_q12 = (k10 * k10) >> 8;           /* 0 .. ~4096 */
            }
        }
        {   /* OCT- + OCT+ held 5 s: update mode (Felucca's, unchanged) */
            static uint32_t t0, shown;
            uint32_t both = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
            if ((fm1_in.buttons & both) != both) {
                if (shown)
                    ui_say("UPDATE MODE CANCELLED", 0);
                shown = 0;
                t0 = fm1_ms;
            } else if (fm1_ms - t0 > 2000u && fm1_ms - t0 <= 5000u) {
                uint32_t left = (5000u - (fm1_ms - t0) + 999u) / 1000u;
                if (left != shown) {
                    char d[4] = {(char)('0' + left), '.', '.', 0};
                    ui_say("UPDATE MODE IN ", d);
                    shown = left;
                }
            } else if (fm1_ms - t0 > 5000u) {
                enter_uboot("UBOOT");
            }
        }
        {   /* a screen reader's SysEx (announce.c), before the editor and the updater look */
            const uint8_t *p;
            uint32_t n;
            if (ota_frame_get(&p, &n) && ann_frame(p, n, fm1_ms))
                ota_frame_done();
        }
        bt_poll(!seq_busy(&seq) && engine_quiet_ms() >= SAVE_QUIET && !save_hold);
        ed_service();                               /* the editor's and the rack protocol's SysEx */
        backup_service(ota_service());              /* M-UPGRADE handshake; backup and restore */
        if (usb.ota_req) {
            usb.ota_req = 0;
            seq_stop(&seq);
            if (flash_ok)
                ota_session();                      /* returns only if nothing was committed */
            lcd_fill(0, 0, 240, 240, C_BLACK);
            ui_init();
        }
        if (usb.uboot_req)
            enter_uboot("UBOOT (USB)");
#if X0X_CDC
        cdc_task();
#endif
        if (fm1_ms - last_frame >= 16u) {           /* ~60 frames/s at most; input in between */
            last_frame = fm1_ms;
            x0x_dbg.ui_frames++;
            ui_frame();
        } else {
            ui_input_only();
        }
    }
}

void fm1_cstart(void)
{
    uint32_t *s, *d, p3, src, wdt;
    fm1_cpu1_halt();                                /* a second core left running by the reset would read
                                                     * the RAM cleared below (Jangada, fm1-x0x#10) */
    fm1_time_init();
    fm1_reset_reason();
    p3 = fm1_boot.p3_rst;
    src = fm1_boot.rst_src;
    wdt = fm1_boot.wdt_con;
    fm1_wdt_arm(0x0D);
    if (bootguard.magic != BOOTGUARD_MAGIC) {
        bootguard.magic = BOOTGUARD_MAGIC;
        bootguard.failed = 0;
        bootguard.pending = 0;
    }
    if (bootguard.pending)
        bootguard.failed++;
    bootguard.pending = 1;
    if (bootguard.failed >= 4u) {                   /* safe mode failed too: the chip's own update mode */
        bootguard.failed = 0;
        bootguard.pending = 0;
        fm1_enter_uboot();
    }
    p3 |= (bootguard.failed >= 2u) << 8;            /* two failed boots: safe mode (kept past the .bss clear) */
    fm1_irq_init();
    irq_stack_mark();                               /* before any interrupt: PERF's IRQ STACK */
    main_stack_mark();
    for (d = _bss_start; d < _bss_end; d++)
        *d = 0;
    for (d = _pool_start; d < _pool_end; d++)
        *d = 0;
    for (s = _data_load, d = _data_start; d < _data_end; s++, d++)
        *d = *s;
    for (s = _rt_load, d = _rt_start; d < _c1_start; s++, d++)
        *d = *s;
    for (s = _c1_load, d = _c1_start; d < _c1_end; s++, d++)
        *d = *s;                                    /* the second core's loop (fm1_cpu1.h) */
    /* the audio's busiest code (HOT, tools/build.py). Safe mode needs none of it and doesn't unpack it; if it doesn't
     * come out as it was packed, this is safe mode, where the FM-1 can be installed again */
    if (!(p3 >> 8 & 1u) &&
        (unpack16((const uint16_t *)(const void *)(_hot_load + 1), (uint16_t *)(void *)_hot_start, (const uint16_t *)(const void *)_hot_end) ||
         st_crc32(_hot_start, (uint32_t)(_hot_end - _hot_start) * 4u) != _hot_load[0]))
        p3 |= 1u << 8;
    if (!(p3 >> 8 & 1u))                            /* (safe mode goes without: if this ever is what fails, the FM-1 starts) */
        cacheram_ok = (uint8_t)fm1_cacheram_open();
    fm1_ic_open();
    if (bbox.magic == BBOX_MAGIC && (p3 & 4u))      /* the watchdog: keep where it hung */
        bbox_last = bbox;
    for (d = (uint32_t *)(uintptr_t)&bbox; d < (uint32_t *)(uintptr_t)(&bbox + 1); d++)
        *d = 0;
    bbox.magic = BBOX_MAGIC;
    fm1_mailbox_clear();
    fm1_guard_enable(FM1_GUARD_STACK | FM1_GUARD_WRITE | FM1_GUARD_BUS | FM1_GUARD_PC);
    safe_mode = (uint8_t)(p3 >> 8);
    fm1_boot.p3_rst = (uint8_t)p3;
    fm1_boot.rst_src = src;
    fm1_boot.wdt_con = (uint8_t)wdt;
    fm1_main();
    for (;;)
        ;
}
