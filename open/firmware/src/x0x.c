/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X firmware for the M-VAVE FM-1: one compilation unit for the platform and the app
 * (Felucca's layout: the HAL is header-only, so everything that touches it is here).
 * The DSP (dsp/), the sequencer (seq/) and the audio engine (app/engine.c) are separate
 * units compiled at -O2 by tools/build.py; this one is -Os. Order matters. */
#include <stdint.h>
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
static void fm1__frame(void);
static void (*const volatile input_frame_far)(void) = fm1__frame;   /* (the timer's tick runs from RAM: main_fm1.c) */
#define FM1_INPUT_FRAME() input_frame_far()
#include "fm1_input.h"
#include "fm1_timer.h"
#include "fm1_audio.h"
#include "fm1_adc.h"
#include "fm1_lcd_hw.h"
#include "fm1_eq.h"
#define FM1_C1_IDLE() fm1_eq_poll()
#include "fm1_cpu1.h"
static inline __attribute__((always_inline)) void flash_erase_hook(void);   /* below, after usb.c */
#define FL_ERASE_HOOK() flash_erase_hook()
#include "fm1_flash.h"
#include "fm1_clock.h"      /* 360 MHz, whichever boot loader started us */
#include "fm1_flash_ok.h"   /* the flash parts the storage may use (FM1B_FLASH_JEDEC_OK) */
#include "fm1_xip.h"
#include "fm1_cacheram.h"
#include "fm1_icways.h"
static uint8_t cacheram_ok;     /* the USB ring's room is there (fm1_cstart); without it no USB audio */
#include "fm1_perf.h"

#include "libc.c"
#include "lcd.c"
#include "gfx.c"

static volatile uint32_t fm1_ms;  /* milliseconds since boot (TIMER4-based, TIMER5 ISR) */
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
static inline int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

#include "app/plat.h"

#define FELUCCA_OTA 1             /* M-UPGRADE update entry: keeps the web installer working */
#ifndef X0X_CDC
#define X0X_CDC 0                 /* USB serial console off: one plain MIDI interface */
#endif
#define FELUCCA_CDC X0X_CDC
#ifndef X0X_UAC
#define X0X_UAC 1                 /* USB audio input: the master output, recordable over the cable */
#endif
#define FELUCCA_UAC X0X_UAC
/* ReBorn-1: the USB audio input carries 10 channels, main L R and every machine's own outputs
 * (usb.c channel map, plat.h USB_CH_*). The ring (1216 frames x 20 B) lives in six of the flash
 * data cache's eight ways (app.ld .uac_ram, hal/fm1_cacheram.h): main RAM is full, and only the cores touch it. */
#ifndef UAC_CH
#define UAC_CH 10u                 /* (a test build may set fewer: tools/build.py X0X_EXTRA_CFLAGS) */
#endif
#define UA_N 1216u
#define UA_PRIME 540u
#define UA_MID 320
#define UA_RING_ATTR __attribute__((section(".uac_ram")))
#define UA_RING_OK cacheram_ok
#define UA_TAB_ATTR __attribute__((section(".pool")))
int plat_cpu2_run(void (*fn)(uint32_t), uint32_t arg);   /* app/plat.h */
int plat_cpu2_wait(void);
#define UA_SHARE(fn, arg) plat_cpu2_run(fn, arg)
int plat_cpu2_ahead(void (*fn)(uint32_t));
#define UA_AHEAD(fn) plat_cpu2_ahead(fn)
#define UA_SHARE_WAIT() plat_cpu2_wait()
#ifndef FELUCCA_ID
#define FELUCCA_ID "FM-1_900"     /* package identity (tools/build.py) */
#endif
/* The black box: where each part of the program is, in RAM a reset keeps. After a watchdog reset (a hang) the next
 * boot sets the last one aside, and the rack protocol reads it (RK_CRASH): it says what hung. */
#define BBOX_MAGIC 0x584F4242u     /* "BBOX" */
typedef struct {
    uint32_t magic;
    uint8_t flash, audio, timer, main;   /* flash: 1 erasing 2 its USB poll 3 programming; audio: 1..6 (render_block); timer:
                                          * 1 on, 2 usb_poll, 3 uac_service; main: 1 UI, 2 a save's step */
    uint32_t main_ms;                    /* the main loop last came round */
    uint32_t erases, polls;              /* sectors erased; USB polls in the last erase */
    uint32_t timer_max, audio_max;       /* the longest interrupts, 24 MHz ticks */
    uint32_t pc[4];                      /* the main loop late: where the timer broke in, 0.5 s apart */
    uint32_t npc;
    uint32_t usb;                        /* uac alt, go, flowing, queued (a byte each), as the timer last saw them */
    uint32_t step;                       /* the erase's USB poll: how far (1..8) << 24, the packets it queued << 16,
                                          * what it last read */
    uint32_t seen[4];                    /* the last value at steps 3, 4, 5, 6 */
} bbox_t;
static volatile bbox_t bbox __attribute__((section(".noinit")));
static bbox_t bbox_last;                 /* the run before, if the watchdog ended it (magic set) */
#define UAC_MARK(k, v) uac_mark((k), (v))
static inline __attribute__((always_inline)) void uac_mark(uint32_t k, uint32_t v)
{
    bbox.step = k << 24 | (k == 8u ? (bbox.step + (1u << 16)) & 0xFF0000u : bbox.step & 0xFF0000u);
    if (k >= 3u && k <= 6u)
        bbox.seen[k - 3u] = v;
}
#include "usb.c"
#ifndef X0X_TRS
#define X0X_TRS 1                 /* MIDI IN on the TRS jack */
#endif
#if X0X_TRS
#include "midi_uart.c"
#endif

/* While a sector is erased or a page programmed nothing renders and no interrupt runs. The output is silent by then (a save waits
 * for it: ui.c save_clear), so the USB stream carries on with silence and the host sees no break; the audio
 * ISR reads flash_gap to pick up again (main_fm1.c): 1 = the flash was just busy, 2 = one half later. */
static volatile uint8_t flash_gap;
static volatile uint8_t flash_short;     /* a few bytes are programmed while it plays (storage.c st_mark): no silence for it, USB sends on */
static inline __attribute__((always_inline)) void flash_erase_hook(void)   /* runs from RAM: no calls, no constants in flash */
{
    const uint32_t live = flash_short;
    if (!live)
        flash_gap = 1;
#if FELUCCA_UAC
    if (!live) {
        bbox.flash = 2;
        bbox.polls++;
    }
    uac_erase_poll(live);                               /* (without it the host found a 1 ms frame empty: a tick in the recording) */
    if (!live)
        bbox.flash = 1;
#endif
}

static uint8_t flash_ok;          /* a known flash part at boot (fm1_flash_ok.h) */
static void audio_silence(void);
static int st_read(uint32_t off, void *dst, uint32_t n)   /* 256-byte IRQ-off windows: audio keeps up */
{
    uint8_t *d = dst;
    while (n) {
        uint32_t k = n > 256u ? 256u : n, f = irq_save();
        int rc = FL_FAR(fl_read_ram)(off, d, k);
        irq_restore(f);
        if (rc)
            return rc;
        off += k;
        d += k;
        n -= k;
    }
    return 0;
}
static int st_erase(uint32_t off)
{
    uint32_t took;
    if (!FL_STORE_OK(off, 0x1000u))
        return -8;
    audio_silence();
    bbox.erases++;
    bbox.polls = bbox.step = 0;
    bbox.flash = 1;
    {
        int rc = fl_erase4k(off, &took);
        bbox.flash = (uint8_t)(rc ? 0x80 - rc : 0);
        return rc;
    }
}
static void st_live(void);           /* below, after storage.c */
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    if (!FL_STORE_OK(off, n))
        return -8;
#if FELUCCA_UAC
    if (flash_short) {                                  /* a mark: one page, while it plays; USB's next packets put by first */
        uint32_t took, f = irq_save();
        int rc;
        st_live();
        rc = FL_FAR(fl_change_ram)(off, src, n, &took);
        irq_restore(f);
        return rc;
    }
#endif
    return fl_write(off, src, n);
}
#include "storage.c"
/* USB's next packets, put by in st_buf: it is free while a mark is written (st_mark's reads fill it afresh, before and after) */
static void st_live(void)
{
#if FELUCCA_UAC
    _Static_assert(sizeof st_buf >= 3u * UA_MAXF * UAC_FB, "over 3 ms, the most a page takes");
    uac_live_take((int16_t *)(void *)st_buf, sizeof st_buf / UAC_FB);
#endif
}

struct bootguard_s { uint32_t magic, failed, pending; };
extern struct bootguard_s bootguard;
#define OTA_SCRATCH st_buf          /* (every save and load fills it afresh; none runs while a loader is staged) */
_Static_assert(sizeof st_buf >= 0x800u, "ota_stage");
#include "ota.c"
static uint32_t ota_now_ms(void) { return fm1_ms; }
static void ota_idle(void) { fm1_wdt_feed(); }
static int ota_in_area(uint32_t off, uint32_t n) { return FL_IN(off, n, OTA_AREA, OTA_AREA + OTA_AREA_LEN); }
static int ota_erase(uint32_t off)
{
    uint32_t took;
    if (!ota_in_area(off, 0x1000u) || (off & 0xFFFu))
        return -8;
    audio_silence();
    return fl_erase4k(off, &took);
}
static int ota_prog(uint32_t off, const void *p, uint32_t n)
{
    if (!ota_in_area(off, n))
        return -8;
    return fl_write(off, p, n);
}
static int ota_fread(uint32_t off, void *p, uint32_t n) { return st_read(off, p, n); }
static void ota_show(uint32_t step, int32_t code)
{
    static const char *const STEP[] = {"", "PACKAGE", "CHECK HEAD", "LOADER", "CONFIRM", "RESTART"};
    lcd_fill(0, 0, 240, 240, C_BLACK);
    draw_text_box(0, 92, 240, &FONT_S, "UPDATE", C_WHITE, 1);
    if (step < 9u) {
        draw_text_box(0, 124, 240, &FONT_S, STEP[step < 6u ? step : 0], C_HI, 1);
        return;
    }
    draw_text_box(0, 124, 240, &FONT_S, code == 1 ? "DRY RUN OK" : "FAILED", C_HI, 1);
    fm1_delay_ms(1500);
}
static void ota_commit(const uint8_t *parm)
{
    bootguard.pending = 0;                              /* intentional reset */
    bootguard.failed = 0;                               /* a new install starts with a clean slate */
    usb_detach();
    fm1_delay_ms(30);
    fm1_enter_update(parm);
}

#include "app/x0x.h"
#define ANN_NAME "ReBorn-1 " X0X_VERSION
#include "ann_words.h"            /* the link to X0X's words file (tools/gen_words.py, from firmware/words.tsv) */
#include "announce.c"             /* the screen as text for a screen reader (web/reader) */
static int ann_wire_send(const uint8_t *p, uint32_t n)   /* never waits: no room (nobody reading), not sent */
{
    if (!usb.config || usb.suspended || SXQ - (so_w - so_r) < (n + 2u) / 3u)
        return -1;
    return ota_wire_send(p, n);
}
#include "ble_fm1.c"              /* Bluetooth MIDI */
#include "app/panel.c"
#include "app/batt.h"
#include "app/plat_fm1.c"
#include "app/project.c"
#include "app/ui.c"
static void rk_wire_reply(const uint8_t *p, uint32_t n);
static int rk_wire_push(const uint8_t *p, uint32_t n);
#include "app/rackproto.c"     /* ReBorn-1: the external display's protocol (web/rack/PROTOCOL.md) */
#include "app/rackwire.c"       /* ... over USB and Bluetooth */
#include "app/editor.c"
#include "backup.c"               /* the project to a file and back, over USB (hooks: main_fm1.c) */
#include "app/main_fm1.c"
