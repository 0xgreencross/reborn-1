/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* The groovebox: two bass machines, an 808-style and a 909-style drum
 * machine, per-machine step sequencers, a mixer and a send delay. */
#ifndef GROOVE_H
#define GROOVE_H
#include <stdint.h>
#include "bass.h"
#include "drums.h"

#define GROOVE_MAX_STEPS 64
#define GROOVE_SUBBLOCK 16
enum { M_BASS1, M_BASS2, M_DRUM808, M_DRUM909, GROOVE_MACHINES };
enum { STEP_GATE = 1, STEP_ACCENT = 2, STEP_SLIDE = 4 };
enum mix_param { MIX_LEVEL, MIX_PAN, MIX_DELAY, MIX_DRIVE, MIX_MUTE, MIX_PARAMS };
enum delay_param { DELAY_TIME, DELAY_FEEDBACK, DELAY_TONE, DELAY_PARAMS };
/* Which signal goes out over USB (stereo transport). */
enum { OUT_MAIN, OUT_BASS1, OUT_BASS2, OUT_DRUM808, OUT_DRUM909, OUT_DELAY };
/* USB multi-out: 10 interleaved 16-bit channels per frame. */
enum { USB_MAIN_L, USB_MAIN_R, USB_BASS1, USB_BASS2, USB_808_L, USB_808_R,
       USB_909_L, USB_909_R, USB_FX_L, USB_FX_R, GROOVE_USB_CHANNELS };

struct bass_step { uint8_t note, octave, flags; };  /* note 0..12, octave 0..2 */

struct machine_seq {
    uint8_t length, step;
    float swing;                    /* 0..1 => 50%..75% */
    float clock;                    /* samples into the current step */
    float gate_left;                /* bass: samples until note off */
};

#ifndef GROOVE_DELAY_FRAMES
#define GROOVE_DELAY_FRAMES 44100   /* 1 s; the FM-1 build can shrink this */
#endif

struct groove {
    float rate, bpm, master;
    uint8_t playing, output_select;
    struct bass_voice bass[2];
    struct drum_kit kit[2];
    struct machine_seq seq[GROOVE_MACHINES];
    struct bass_step bass_pat[2][GROOVE_MAX_STEPS];
    uint8_t drum_pat[2][DRUM_VOICES][GROOVE_MAX_STEPS];   /* 0 off, 1 on, 2 accent */
    float mix[GROOVE_MACHINES][MIX_PARAMS];
    float delay_param[DELAY_PARAMS];
    int16_t delay_buf[2][GROOVE_DELAY_FRAMES];
    uint32_t delay_pos;
    float delay_lp[2];
    float bus[GROOVE_MACHINES][2][GROOVE_SUBBLOCK];   /* raw machine outputs, L/R */
    int8_t current_step[GROOVE_MACHINES];  /* for the UI; -1 when stopped */
};

void groove_init(struct groove *g, float rate);
void groove_demo(struct groove *g);
void groove_play(struct groove *g, int on);
void groove_set_bpm(struct groove *g, float bpm);
void groove_set_swing(struct groove *g, unsigned machine, float swing);
void groove_set_length(struct groove *g, unsigned machine, unsigned steps);
void groove_set_mix(struct groove *g, unsigned machine, unsigned param, float value);
void groove_set_delay(struct groove *g, unsigned param, float value);
void groove_set_bass_step(struct groove *g, unsigned which, unsigned step,
                          unsigned note, unsigned octave, unsigned flags);
void groove_set_drum_step(struct groove *g, unsigned kit, unsigned voice,
                          unsigned step, unsigned value);
/* Interleaved stereo float output, frames any size. usb, when not NULL,
 * receives GROOVE_USB_CHANNELS interleaved int16 samples per frame: the main
 * mix, each bass (mono, post-fader), each drum machine and the FX return
 * (stereo, post-fader). Main L/R matches lr. */
void groove_render(struct groove *g, float *lr, int16_t *usb, unsigned frames);
#endif
