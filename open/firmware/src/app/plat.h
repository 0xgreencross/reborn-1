/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X platform interface: everything the app needs from the hardware.
 *
 * The device implementation (plat_fm1.c) wraps Felucca's HAL and panel map; the
 * host implementation (host/plat_host.c) is a simulator fed by a script, which is
 * what lets the whole app — UI, sequencer, engines — run and be tested on a Mac.
 * Drawing goes through Felucca's lcd_fill / lcd_blit (lcd.c on the device, a
 * framebuffer on the host) and gfx.c on top. */
#pragma once
#include <stdint.h>

/* big zero-initialised buffers go in the .pool RAM region on the device */
#ifdef X0X_HOST
#define X0X_POOL
#if defined(__linux__) && !defined(__EMSCRIPTEN__)
#define X0X_NOINIT __attribute__((section("x0x_noinit")))   /* (x0x_host.c fills it with rubbish first, as a power-on may) */
#else
#define X0X_NOINIT
#endif
#else
#define X0X_POOL __attribute__((section(".pool")))
#define X0X_NOINIT __attribute__((section(".noinit")))   /* not zeroed at power-on: its owner clears it */
#endif

/* panel controls, by printed label (Felucca's panel.c map turns these into matrix ids; Felucca
 * calls the second button SCL, the panel prints SEL) */
enum { B_FX, B_SEL, B_ENV, B_LFO, B_EDIT, B_GLO, B_HOME, B_SAVE, B_ARP, B_SEQ, B_PLAY, B_REC,
       B_OCTDN, B_OCTUP, NB };
enum { EN_SELECT, EN_ALGO, EN_PRESET, EN_K1, EN_K2, EN_K3, EN_K4, NE };

#define NKEYS 27                       /* F3 .. G5 */

uint32_t plat_ms(void);
uint32_t plat_buttons(void);           /* held: bit B_* */
uint32_t plat_keys(void);              /* held: bit k = key k (0 = F3) */
uint32_t plat_key_tap_ms(int k);       /* key k: how long it has been held, or was at its last release, timed by
                                        * the key scan (a slow frame or a flash write does not lengthen it) */
int32_t plat_enc(int role);            /* detents since the last call, + = clockwise; EN_* */
uint32_t plat_master(void);            /* MASTER pot, 0..4096 gain Q12 */
int plat_battery(void);                /* 0..3 bars, 4 = powered by a USB host, -1 = not read yet */
void plat_leds(uint32_t buttons, uint32_t keys);   /* lit: bit B_*, bit key */
void plat_glow(int on);                /* the unlit buttons glow dimly, readable in the dark (call before plat_leds) */
void plat_keys_dim(uint32_t keys);     /* these keys light dim (a second level; call before plat_leds) */
void plat_play_red(int red);           /* PLAY lights green; red (its other LED) while recording (before plat_leds) */

/* ReBorn-1 USB multi-out (audio ISR, from the engine's render): one stretch of a machine's own output
 * to USB channels ch.. (0-based: 2 Bass 1, 3 Bass 2, 4-5 808, 6-7 909, 8-9 FX; 0-1 are the main
 * output), nc of them, l / r (l NULL: silent), gain ramping g0..g1 (1.0: the main output's full
 * scale). The stretches of a block add up to the block. */
enum { USB_CH_BASS1 = 2, USB_CH_BASS2 = 3, USB_CH_808 = 4, USB_CH_909 = 6, USB_CH_FX = 8 };
void plat_usb_stem(uint32_t ch, uint32_t nc, const float *l, const float *r, float g0, float g1, uint32_t n);

/* USB MIDI, 4-byte USB-MIDI event packets (cable 0) */
int plat_midi_in(uint32_t *pkt);       /* 1 = got one (called from the audio ISR) */
void plat_midi_out(uint32_t pkt);      /* queue one (audio ISR) */
void plat_midi_out_main(uint32_t pkt); /* the same from the main loop (the interrupts held off while it queues) */
int plat_midi_out_room(void);          /* packets the out queue still takes */

/* Bluetooth MIDI (ble_fm1.c): the same MIDI as USB's, both ways, and the rack protocol */
enum { PLAT_BT_OFF, PLAT_BT_WAIT, PLAT_BT_FAILED, PLAT_BT_READY, PLAT_BT_LINKED };
void plat_bt_set(int on);
void plat_bt_short(int on);            /* no data length extension: a test (ble/ble_ll.c) */
int plat_bt_state(void);               /* WAIT: it starts when the pattern stops; FAILED: not before the next power-on */
uint32_t plat_usb_peaks(uint16_t *pk);     /* while a computer records: each USB channel's peak of the last ~20 ms, 0..32767, and how many
                                            * there are; 0: nobody records. Main loop: reads what was already written */
void plat_bt_name(char *b, uint32_t max);   /* as other devices list it; empty before the first start */

/* persistent storage (Felucca storage.c objects: A/B sectors, CRC, torn-write safe) */
int plat_store_load(uint32_t obj, void *dst, uint32_t max);   /* bytes loaded, < 0 = none / bad */
int plat_store_save(uint32_t obj, const void *src, uint32_t len);   /* 0 = ok */
#define PLAT_STORE_AGAIN 0x100u        /* | obj: over the current copy, so the one before it stays */
int plat_store_load_prev(uint32_t obj, void *dst, uint32_t max);   /* the copy before the current one, < 0 = none */
int plat_store_mark(uint32_t obj, uint32_t v);        /* a word kept beside the object at once, playing or not, until its next save: 0 = done */
int plat_store_marked(uint32_t obj, uint32_t *v);     /* 0 = *v is the last one since the object was saved */
int plat_store_marks_left(uint32_t obj);              /* how many more fit until then, < 0: there is no copy to put one by */
#define PLAT_STORE_MAX 3840u           /* bytes per object */
enum { OBJ_SET, OBJ_SOUND, OBJ_PAT0, OBJ_PAT1, OBJ_PANEL, OBJ_SONG, OBJ_MOTION, OBJ_SCENES, OBJ_NOBJ,
       OBJ_BLE = OBJ_NOBJ };           /* Bluetooth's address and pairing: the FM-1's, not the project's (no backup) */
/* flash: OBJ_SET 0xFC000; SOUND / PAT0 / PAT1 / SONG 0x97000.. (2 sectors each); OBJ_PANEL 0xDC000,
 * OBJ_MOTION 0xDE000 (all inside Felucca's data area, 0x97000..0xDFFFF) */

void plat_restart(const char *why);      /* a clean restart; what is not saved is lost */

/* audio load in % of the render budget, and xruns since boot (device: from the ISR) */
uint32_t plat_cpu_pct(void);
/* the second core: the 909 and 808 render there while the first renders the rest (engine.c) */
int plat_cpu2_set(int on);             /* main loop: 0 = done; -1 = it did not start (one core) */
int plat_cpu2_on(void);
uint32_t plat_bbox(uint32_t *w, uint32_t max);   /* words that tell why it last restarted (x0x.c bbox_t) */
int plat_cpu2_run(void (*fn)(uint32_t), uint32_t arg);   /* ISR: 1 = the second core has it */
int plat_cpu2_wait(void);              /* ISR: 0 = done; -1 = it failed (and is off): do the job here */
void plat_cpu2_mark(void);             /* in a job, on the second core: its first part is done */
int plat_cpu2_wait_mark(void);         /* ISR: as plat_cpu2_wait, for that part only */
/* ISR, or in a job: this core has got so far; 1 = either core has got to v (waits for it, up to 2 ms; 0 = it never came) */
void plat_cpu2_say(volatile uint32_t *at, uint32_t v);
int plat_cpu2_see(const volatile uint32_t *a, const volatile uint32_t *b, uint32_t v);
/* pieces of work (bits) for whichever core has time. A core's own line: what it has put there, what it takes, what it has done. take: 1 if the piece is
 * there and now this core's (c) alone. Both at the same moment may both get 0: whoever waits for the other looks for what nobody has done */
typedef struct { volatile uint32_t ready, mine, done; } cpu2_line_t;
int plat_cpu2_take(cpu2_line_t w[2], uint32_t c, uint32_t bit);
int plat_cpu2_gave_up(void);           /* why it is off: 0 no, 1 it read a wrong job (fm1-x0x#10), 2 one did not finish */
uint32_t plat_cpu2_bad(void);          /* wrong jobs it saw (0 on a unit that runs both cores) */
int plat_cpu2_barred(void);            /* 1: since power-on it was given up, or core 0 crashed beside it */
/* the chip's filter unit (hal/fm1_eq.h): plays the filters of a mx_eqjob_t (mixer.h) while the core that asks does something else, one job a
 * core. plat_eq_start: 0 = there is no unit, the caller's to do. plat_eq_wait: until this core's job is done */
int plat_eq_start(const void *job);
void plat_eq_wait(void);
int plat_vdc14_mv(void);               /* VDC14 as set at start, mV (PERF) */
int plat_sysvdd_mv(void);              /* SYSVDD (the core) as set at start, mV (PERF) */
int plat_last_crash(uint32_t v[5]);    /* 1: a crash since power-on (vec, pc, emu, dbg, rets as its red screen) */
uint32_t plat_xruns(void);

/* performance (the PERF screen; firmware/hal/fm1_perf.h): a counter for timing stages, the CPU's
 * clock cycles when its counter runs, else the 24 MHz timer; which one it is; the 24 MHz timer;
 * the highest half-buffer load since the last call, %; the stall counters (fetch, read, write:
 * 0 = read, -1 = off), and switching them on (experimental: see fm1_perf.h) */
void plat_perf_init(void);
uint32_t plat_cycles(void);
int plat_cycles_cpu(void);
uint32_t plat_cycles_hz(void);           /* the counter's rate when it is not the CPU's */
uint32_t plat_ticks24(void);
uint32_t plat_cpu_peak_pct(void);
uint32_t plat_irq_stack_used(void);      /* the deepest the interrupts' stack has gone, bytes (0: unknown) */
uint32_t plat_irq_stack_size(void);
int plat_stalls(uint32_t s[3]);
void plat_stalls_enable(int on);
