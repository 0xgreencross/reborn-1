/* SPDX-License-Identifier: GPL-3.0-only */
/* ReBorn-1 insert-effect slots (docs/EFFECTS_MIXER_PROPOSAL.md, section 4): two on every channel strip
 * and two on the mix bus. Each slot picks one model; it works in place on the strip's signal (mono or
 * stereo), after the strip's EQ and compressor and before its fader. No echo memory: their state is
 * small and lives with the strips (fxmem slot 0).
 *
 * Models so far:
 *  - CLIP: a loudness clipper (KClip / Standard Clip type): DRIVE into a clipper whose KNEE runs from a
 *    hard clip to a tanh curve, with first-order antiderivative anti-aliasing (Parker, Zavalishin and
 *    Le Bivic, DAFx16) instead of oversampling, then a CEILING and an output TRIM;
 *  - FATTEN: a one-knob fattener in the style of the Sausage Fattener: FAT drives up to +30 dB into a
 *    fast compressor and a saturator, with the level made up so turning it up does not just get
 *    louder; COLOR tilts the added harmonics darker or brighter; GAIN sets the output.
 *
 *  Dynamics (stereo-linked detectors; OUT is 64 = 0 dB, +-24 dB):
 *  - CH COMP: a console channel compressor-gate (the SSL channel's dynamics): THRESH, RATIO 1:1..INF,
 *    RELEASE 0.1..4 s, 3 ms attack, half the reduction made up automatically; GATE: an expander/gate
 *    under -60..0 dBFS (0 = off), 40 dB range;
 *  - FET: an 1176-style FET limiter: INPUT drives into a fixed threshold, RATIO 4/8/12/20/ALL (all buttons
 *    in: very hard, faster, a little crunch), SPEED sets attack 20..800 us and release 50 ms..1.1 s
 *    together, and the FET's odd-harmonic colour grows with the reduction;
 *  - OPTO: an LA-2A-style optical leveller: PEAK RED, GAIN, COMP / LIMIT, and EMPHASIS (the side-chain's
 *    high-frequency boost). A 10 ms attack and the photocell's two-stage release (~60 ms, then 1..5 s,
 *    longer after long, hard reduction), with the tube stage's gentle second harmonic;
 *  - VARI-MU: a variable-mu tube compressor (Fairchild 660/670 style): INPUT, TIME 1..6 (the six time
 *    constants, 5 and 6 program dependent), OUT, TUBE colour; its ratio grows with the level;
 *  - VCA: a dbx 160-style RMS compressor: THRESH, RATIO 1:1..INF and past it to -1:1 (louder in, quieter
 *    out), OUT, OVEREASY (soft knee) switch;
 *  - TRANS: a transient designer (SPL style): ATTACK and SUSTAIN +-, level independent, OUT;
 *  - LISTEN: a talkback "listen mic" squash: SQUASH drives into a very hard, very fast compressor,
 *    TONE high-passes what comes out, DIRT adds its grit, OUT.
 *
 *  EQ and colour (64 = flat on every gain pot):
 *  - CH EQ: a console channel EQ: LF shelf 80 Hz, a swept MF bell (200 Hz..7 kHz) and its gain, HF shelf
 *    10 kHz, each +-15 dB, matched designs (no cramping near 20 kHz);
 *  - TUBE EQ: a passive program EQ (Pultec EQP-1A style) at 60 Hz and 10 kHz: LOW BOOST and LOW ATTEN
 *    together give its famous low-end trick (the boost below, the cut a little above it), HIGH BOOST a
 *    broad bell, HIGH ATTEN a shelf cut; then its tube make-up stage;
 *  - TAPE: tape saturation: DRIVE into the tape (pre- and de-emphasis around a soft saturator, so the
 *    highs squash first), the playback head's BUMP at ~60 Hz, HF LOSS, OUT;
 *  - CONSOLE: console summing colour: DRIVE, CHARACTER from a clean VCA desk (odd, symmetric) to a
 *    transformer desk (even harmonics, thicker lows), TONE tilt, OUT.
 *  Pedals (no oversampling: they are fierce on purpose):
 *  - RAT: DIST (op-amp gain whose bandwidth narrows as it rises), hard diode clipping, FILTER (the RAT's
 *    sweeping low-pass, darker clockwise), VOLUME, and TURBO (LED clipping: louder, looser);
 *  - SCREAM: a Tube Screamer: DRIVE boosts the mids only (720 Hz high-pass in its gain), soft clipping,
 *    TONE, LEVEL;
 *  - MUFF: a Big Muff: two clipping stages (SUSTAIN), the mid-scooped TONE blend, VOLUME.
 *
 *  The fattener family (one or two knobs that do a lot):
 *  - CRUSH (Camel Crusher style): TUBE and MECH distortion, a one-knob COMP, a low-pass FILTER;
 *  - OTT: three-band (88 Hz, 2.5 kHz) upward and downward compression: DEPTH, TIME, UPWARD, DOWNWARD;
 *  - DEVIL (Devil-Loc style): CRUSH (a huge, fast squash that distorts), DARKNESS, VOLUME;
 *  - DECAP (Decapitator style): DRIVE, STYLE A (tape), E (bright desk), N (transformer), T (triode),
 *    P (pentode), TONE tilt, PUNISH (+20 dB); the level is held about steady;
 *  - TRASH: DRIVE, TYPE (fuzz, tube, rectify, fold), FILTER (a band-pass before it), OUT;
 *  - PUMP (Kickstart style): ducks to the tempo as if a kick keyed it: DEPTH, SHAPE, RATE (1/4, 1/8,
 *    1/2, a bar), OFFSET; fxins_clock gives it the beat;
 *  - PUNCH (Supercharger GT style): COMPRESS with a tube stage, CHARACTER (neutral, driven, bright, dark), OUT;
 *  - SATURN: three-band saturation: DRIVE, STYLE (tape, tube, warm, amp, clip), LOW / HIGH balance, OUT;
 *  - ONEKNOB: one AMOUNT knob, TYPE: LOUDER, BRIGHTER, PHATTER, PUMPER, FILTER, DRIVE.
 *
 *  Modulation and lo-fi:
 *  - CHORUS: the Juno-60's BBD chorus: MODE I (0.51 Hz), II (0.86 Hz), I+II (9.75 Hz, shallow), 1.66..5.35 ms,
 *    the two sides in opposite phase; WIDTH, HISS (the BBD's noise);
 *  - FLANGE: RATE, DEPTH, FEEDBACK (64 = none, either sign), MANUAL (0.2..5 ms);
 *  - PHASER: RATE, DEPTH, FEEDBACK, STAGES (4, 6, 8, 12 all-passes);
 *  - AUTOFILT: a state-variable filter with an envelope: CUTOFF, RESO, ENV (+-), TYPE (LP, BP, HP);
 *  - SP12: the SP-1200's sound: 26.04 kHz, 12 bits, no anti-alias filter on the way in; FILTER (its
 *    4-pole output low-pass, 127 = off), DRIVE into the converter, OUT;
 *  - BITS: a bit crusher: BITS 16..1, RATE 44.1 kHz..400 Hz (sample and hold), OUT;
 *  - TREMOLO: RATE (free) or SYNC to the tempo (1/4, 1/8, 1/16), DEPTH, SHAPE (sine, triangle, square, pan).
 *  CHORUS and FLANGE need echo memory (2 KB): fxins_mem_bytes says how much, the engine lays it out in the
 *  shared FX memory and hands it over with fxins_attach; without it they pass the signal through.
 *
 * Every pot is 0..127 (x0x_param.h). */
#pragma once
#include <stdint.h>
#include "x0x_param.h"
#include "mixer.h"
#include "declick.h"

enum { FXI_OFF, FXI_CLIP, FXI_FATTEN,
       FXI_CHCOMP, FXI_FET, FXI_OPTO, FXI_VARIMU, FXI_VCA, FXI_TRANS, FXI_LISTEN,   /* dynamics */
       FXI_CHEQ, FXI_TUBEEQ, FXI_TAPESAT, FXI_CONSOLE,                             /* EQ and colour */
       FXI_RAT, FXI_SCREAM, FXI_MUFF,                                              /* pedals */
       FXI_CRUSH, FXI_OTT, FXI_DEVIL, FXI_DECAP, FXI_TRASH, FXI_PUMP, FXI_PUNCH, FXI_SATURN, FXI_ONEKNOB,
                                                                                   /* the fattener family */
       FXI_CHORUS, FXI_FLANGE, FXI_PHASER, FXI_AUTOFILT, FXI_SP12, FXI_BITS, FXI_TREMOLO,   /* modulation, lo-fi */
       FXI_NMODELS };

enum {                          /* the pots every insert has */
    FXI_MODEL,                  /* switch */
    FXI_MIX,                    /* dry / wet: 127 = all effect (parallel blend below that) */
    FXI_P1, FXI_P2, FXI_P3, FXI_P4,   /* the model's own (names: fxins_param) */
    FXI_NPOTS
};

typedef struct {
    float x1[2];                /* the last input, per side (the antiderivative's step) */
    float drive, knee, ceil, trim;
} fxi_clip_t;

typedef struct {
    float env, drive, att, rel, color, gain, makeup;
    float lo[2];                /* the tilt's one-pole split, before the saturator */
} fxi_fat_t;

typedef struct {
    float e[3];                 /* detector states (meaning per model) */
    float k[6];                 /* their coefficients */
    float thr, slope, knee, makeup, out, in, color, gthr;
    float hp[2], hk;            /* a one-pole high-pass, per side (side-chain or output) */
    uint8_t mode;
} fxi_dyn_t;

typedef struct {
    mx_bq_t q[4];               /* up to four biquads (mixer.h's designs) */
    float z[4][2][4];           /* their state, per side, and their last sample in and out (retune) */
    float a[8];                 /* the model's numbers */
    float st[2][4];             /* one-pole states, per side */
    uint8_t on[4];
} fxi_flt_t;

typedef struct {
    float st[2][8];             /* filter and band states, per side */
    float e[6];                 /* envelopes (OTT: per band) */
    float a[12];                /* the model's numbers */
    mx_bq_t q[2];
    float z[2][2][4];
    uint8_t sel, on_tone;
} fxi_fx2_t;

typedef struct {
    float ap[2][12];            /* PHASER's all-passes, per side */
    float st[2][4];             /* filter states, per side */
    float fb[2];                /* feedback, per side */
    float a[10];
    float ph, ph2, env, hold[2];
    uint32_t rnd;
    uint16_t w, cnt;
} fxi_mod_t;
#define FXI_MOD_LEN 512         /* CHORUS, FLANGE: samples of echo per side (11.6 ms) */

typedef struct {
    uint8_t pot[FXI_NPOTS];     /* the knobs as set */
    uint8_t now[FXI_NPOTS];     /* and as they play: taken over when the next stretch starts (declick.h) */
    uint8_t dirty, seen, warm;  /* a knob has moved; it has played since fxins_init;
                                 * stretches it still runs unheard, so its envelopes find the level first */
    uint8_t mem_model;          /* the model mem was attached for */
    float mix;
    int16_t *mem;               /* echo memory (fxins_attach), or 0 */
    uint32_t mem_len;           /* its bytes */
    union { fxi_clip_t clip; fxi_fat_t fat; fxi_dyn_t dyn; fxi_flt_t flt; fxi_fx2_t fx2; fxi_mod_t mod; } m;
    dck_t dck[2];
} fxins_t;

void fxins_init(fxins_t *s);
int fxins_npots(void);
const x0x_param_t *fxins_param(int model, int i);
void fxins_set(fxins_t *s, int i, int v);
/* in place; r = 0 for a mono strip */
void fxins_process(fxins_t *s, float *l, float *r, int n);
/* a piece of a stretch: it starts `at` samples after the place fxins_clock gave (PUMP, PUMPER and a synced TREMOLO
 * follow the beat; before 0: an earlier stretch); more: the next call goes on with the same stretch */
void fxins_process_at(fxins_t *s, float *l, float *r, int n, int at, int more);
/* 1: it passes everything through (OFF or MIX 0), and nothing is on its way */
int fxins_off(const fxins_t *s);
/* its input has been silent a while and it stops running: what it remembers is let go, its knobs taken as set */
void fxins_rest(fxins_t *s);
/* the echo memory model needs (bytes, 0 = none), and handing it over (cleared here; 0 = taken away) */
uint32_t fxins_mem_bytes(int model);
void fxins_attach(fxins_t *s, int16_t *mem, uint32_t bytes);
/* the tempo, for PUMP: samples per beat and where the next block starts, in beats from the bar's start */
void fxins_clock(float spb, float pos);
