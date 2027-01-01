/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X app: the project (everything that is saved) and the app-level entry points.
 * Included by the unity build after gfx.c, so drawing helpers are in scope. */
#pragma once
#include <stdint.h>
#include "plat.h"
#include "engine.h"
#include "../seq/pattern.h"
#include "../seq/sequencer.h"
#include "../seq/tb3po.h"
#include "../seq/motion.h"
#include "../dsp/fxbus.h"            /* FX_* param indices (the send pages) */

#ifndef X0X_VERSION                     /* a release build passes its own (tools/build.py --release) */
#define X0X_VERSION "BETA 17.1"
#endif
#define PROJ_MAGIC 0x50305830u           /* "0X0P" */
#define PROJ_FORMAT 1u
#define PROJ_STEREO 2u
#define PROJ_SND_REV 14u                 /* 1: the 909 SD has a DECAY pot (index 3; LEVEL.. moved up one);
                                          * 2: the master's one-knob COMP and FILTER, the delay's TAPE;
                                          * 3: the 909 BD has sends (REV, DLY at 8, 9; PAN moved to 10);
                                          * 4: the 808 BD too (REV, DLY at 7, 8; PAN moved to 9);
                                          * 5: the break's FILTER (pot 2, 64 = off; was unused, 0);
                                          * 6: PING WIDTH (FX_DL_WIDTH; was unused, 0) replaces
                                          *    PING-PONG's switch (FX_DL_PING): on = 127, off = 0;
                                          * 7: the 303's drive rescaled (its DRIVE and VOLUME pots);
                                          * 8: ReBorn-1's channel strips (MIX 4..12) and bus compressor
                                          *    (MASTER voice 1): their defaults (zeros would cut the EQ);
                                          * 9: the send slots (FX voices 2, 3): OFF, LEVEL 100;
                                          * 10: the insert slots (MIX voices 5..10): OFF, MIX 127;
                                          * 11: the FX return strips (FX voices 4..7), Bus B (FX voice 8,
                                          *     its inserts MIX voice 11, the parts' sends MIX 15);
                                          * 12: ReBirth's 808 and 909: their knobs' new meanings; no PAN on
                                          *     the kicks and the toms;
                                          * 13: the reverb's low cut is steeper and starts at 120 Hz (was 150);
                                          * 14: the drums' ATTACK turned round: 0 at once, 127 the slowest */

typedef struct {
    uint32_t magic, format;
    uint8_t palette, keyled, clk_out, notes_out;   /* keyled: 0 off, 1 keys and the buttons' glow, 2 keys only */
    uint16_t bpm_x10;
    uint8_t accent_q7, keysound;         /* black drum keys sound: 0 = only when stopped or recording, 1 = always */
    uint8_t autosave_off;                /* 0: save by itself while stopped and idle (ui.c autosave) */
    uint8_t rec;                         /* how it records (ui.c rs_get): bit 7 set; else (an older project: once the
                                          * screen's brightness) as at first */
    uint8_t stereo;                      /* the pans the sound has: 0 none (saved mono), 1 the parts', 2 the
                                          * drum voices' too (PROJ_STEREO); a load centres what is missing */
    uint8_t snd_rev;                     /* the sound's layout (PROJ_SND_REV): 0 = before the 909 SD's DECAY */
    uint8_t midi_ch[5];                  /* each part's MIDI channel (in and out): 0 = its default (an older
                                          * project), 1-16, 17 = OFF */
    uint8_t out_loud;                    /* bit 0: the output 6 dB hotter (the codec's full scale); bit 1: OUT PHASE;
                                          * bit 2: STOP ECHOES RING (0: they fade out) */
    uint8_t usb_full;                    /* 1: USB audio at full level, the MASTER knob for the FM-1's own outputs */
    uint8_t one_core;                    /* 1: the second core stays off (GLO > 2ND CORE, or after it crashed
                                          * beside it); applies at the next power-on. Older projects: 0, two */
    uint8_t cc_out;                      /* CC OUT: 0 OFF, 1 KNOBS, 2 ALL (CC_OUT_*). Older projects: 0, off */
    uint8_t mix_ch;                      /* MIX MIDI CH: 0 = its default (1), 1-16, 17 = OFF */
    uint8_t ble_off;                     /* 1: Bluetooth off (GLO > BLUETOOTH). Older projects: 0, on */
    uint8_t iface;                       /* the skin and its colour (ui.c skin_now): bit 7 set; else WALNUT & WIRE */
} settings_t;

/* the song and the motion lanes: one blob, split across OBJ_SONG and OBJ_MOTION */
typedef struct {
    song_t song;
    lane_t lane[NLANE];
} arrange_t;

typedef struct {
    settings_t set;
    sound_t sound;
    pattern_t pat[NPAT];
    arrange_t arr;
} project_t;

extern project_t proj;

void project_defaults(void);
int project_load(void);                  /* 0 = loaded; else defaults are in place */
void project_scenes_bind(void *p, uint32_t len);   /* PERFORM scenes: byte 1, 2 = A, B stored */
int project_scenes_load(void);           /* 0 = loaded into the bound buffer */
int project_reload_sound(void);          /* PERFORM RELOAD: the saved sound again (0 = loaded) */
/* 0 = saved and verified; -7 = too much to fit (nothing written); PROJ_LATER = give_way (0: none; asked before each
 * object) said to stop: what is stored so far is good, the next save goes on */
#define PROJ_LATER (-20)
int project_save(int (*give_way)(void));
int project_save_settings(void);         /* the settings alone (proj.set as it is): 0 = saved */
/* the skin (ui.c skin_word), kept at once beside the saved settings; -1: nothing saved yet to keep it by, or no room */
int project_skin_keep(uint32_t w);
int project_skin_renew(uint32_t w);                  /* room for the next ones: the settings as saved, written again */
uint32_t project_skin(void);             /* as loaded or last kept; 0: none */
int project_skin_apart(void);            /* 1: the settings proper do not say so yet */
void project_apply_io(void);             /* the settings into the sequencer and the engine: MIDI, the output */
void project_apply_cc(void);             /* CC OUT and MIX MIDI CH into the engine */
int project_mem_pct(void);
void project_flash_changed(void);        /* a restore wrote the flash: the next save writes every object */               /* how full the room for patterns, song and motion is, % */

void ui_init(void);
int ui_splash_frame(uint32_t ms);              /* boot splash (app/splash.c): 0 once it is over */
void ui_splash_end(void);
void ui_heads_in(void);
void ui_frame(void);
void ui_input_only(void);
int ui_dirty(void);
void ui_host_changed(void);                               /* host tests only */
void ui_say(const char *a, const char *b);
void ui_warn(const char *a, const char *b);   /* ui_say for what did not happen: a screen reader says it whole */
/* backup and restore over USB (backup.c) */
void ui_flush(void);                     /* stopped: the unsaved changes saved now (a backup takes the flash's) */
void ui_hold_saves(int on);              /* 1: no save until 0 (a backup streams the flash) */
void ui_redraw(void);                    /* the whole screen drawn again at the next frame */
void app_restored(void);                 /* a restore wrote the project: loaded again, as at power-on */
