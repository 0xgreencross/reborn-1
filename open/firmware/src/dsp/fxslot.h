/* SPDX-License-Identifier: GPL-3.0-only */
/* ReBorn-1 send-effect slots (docs/EFFECTS_MIXER_PROPOSAL.md, section 5): each slot picks one model
 * and takes its echo memory from the shared FX memory (fxmem.h). Mono send in, stereo return out.
 *
 * Models so far:
 *  - PLATE: an EMT 140-style plate after Dattorro's plate structure (JAES 1997), run at half rate
 *    (22.05 kHz) with 16-bit lines, as small-chip reverbs do;
 *  - BBD: a bucket-brigade analogue delay after the Electro-Harmonix Deluxe Memory Man (two MN3005,
 *    8192 stages per side): the line really is 4096 samples clocked at the rate the TIME knob sets,
 *    so long delays get dark and gritty as the original does; compander-style soft clip, LFO
 *    (chorus/vibrato), feedback, stereo cross-feed;
 *  - ECHO: a Binson Echorec-style magnetic drum, made stereo: one record head and four playback heads
 *    at 1:2:3:4 spacing round a drum whose speed the TIME knob sets (the drum really is a ring of
 *    cells clocked at that speed, so slow drums get darker, as the original's head gap does). HEADS
 *    picks the head combination as the Echorec's selector does, SWELL feeds the heads back to the
 *    record head through the drum's soft magnetic saturation; odd heads lean left, even heads right;
 *  - TAPE: a Roland Space Echo-style tape loop on the same machinery: three playback heads at the
 *    RE-201's uneven spacing (1 : 1.96 : 2.85), its seven echo modes, heavier tape saturation, wow
 *    and flutter, and a stronger low cut in the feedback loop;
 *  - SPRING: a two-spring tank (one per side) after Valimaki, Parker and Abel's parametric spring
 *    reverb (JAES 2010): each spring is a delay loop with a cascade of allpasses that delays the lows
 *    more than the highs, so every round trip comes back as the falling "drip" chirp; run at 22.05 kHz;
 *  - HALL: a large-hall feedback delay network (8 lines, Hadamard mixing, per-line damping, Jot's
 *    absorption so the decay time is the same in every line) behind four input diffusers, 22.05 kHz;
 *  - GATED: the 80s gated reverb: the same network, long and dense, behind a gate that the send
 *    itself keys, so the room opens with each hit, holds, and then is cut off;
 *  - EP3: an Echoplex EP-3-style tape echo: one record head and one playback head that slides along
 *    the tape (moving it while echoes run bends their pitch, as on the original), the EP-3's
 *    preamp colour on the way in, repeats through tape saturation, wow and flutter; 22.05 kHz.
 *
 * Every reverb (PLATE, SPRING, HALL, GATED) has a low cut on its input before anything else: 120 Hz,
 * 24 dB/oct, so no low end goes into it. GATED's gate still listens to the whole send.
 *
 * Every pot is 0..127 (x0x_param.h). A slot's memory need depends only on its model. */
#pragma once
#include <stdint.h>
#include "x0x_param.h"
#include "declick.h"

enum { FXS_OFF, FXS_PLATE, FXS_BBD, FXS_ECHO, FXS_TAPE, FXS_SPRING, FXS_HALL, FXS_GATED, FXS_EP3, FXS_NMODELS };

enum {                          /* the pots every slot has */
    FXS_MODEL,                  /* switch: OFF / PLATE / BBD */
    FXS_LEVEL,                  /* return level: 100 = 0 dB (square law), as the mixer's */
    FXS_P1, FXS_P2, FXS_P3, FXS_P4,   /* the model's own (names: fxslot_param) */
    FXS_NPOTS
};

typedef struct { float z1, z2, x, y; } fxs_bqs_t;   /* state; the last sample in and out (bq_retune) */
typedef struct { float b0, b1, b2, a1, a2; } fxs_bq_t;

typedef struct {
    /* lines (offsets into the slot's memory, in samples) */
    uint32_t pre, ap_in[4], ap1[2], dl1[2], ap2[2], dl2[2];
    uint32_t len_pre, len_in[4], len_ap1[2], len_dl1[2], len_ap2[2], len_dl2[2];
    uint32_t w;                 /* the write position: every line is a ring indexed from w */
    float decay, damp, bw, lp[2], bwz, fb[2], pre_d, mod_d, lfo, lfo_inc;
    float dec_z[2], half_in, out_l0, out_r0, out_l1, out_r1;
    uint8_t phase;
} fxs_plate_t;

typedef struct {
    uint32_t len;               /* stages per side */
    uint32_t pos;               /* the bucket being clocked */
    float ph, inc, inc_tgt;     /* the BBD clock's phase per audio sample */
    float fb, mod, lfo, lfo_inc, width, cross;
    float last[2], prev[2];     /* the last two buckets read, per side, for reconstruction */
    fxs_bq_t aa, rc;            /* anti-alias and reconstruction low-passes (follow the clock) */
    fxs_bqs_t aas[2], rcs[2];
    float hold[2], fbk[2], dc[2];
} fxs_bbd_t;

typedef struct {
    uint32_t pos;               /* the drum cell under the record head */
    float ph, inc, inc_tgt;     /* drum cells per audio sample */
    float swell, wow, lfo, lfo_inc, tone, tz[2];
    float last[4], prev[4];     /* the last two cells under each playback head */
    float hp_z, hp_k, gl[4], gr[4], fbg[4];
    uint32_t off[4];            /* each playback head's distance behind the record head, in cells */
    float flut, fph, finc, drive;
    fxs_bq_t gap;               /* the head-gap loss: follows the drum speed */
    fxs_bqs_t gaps[1];
    float hold;
    float to[3][4];             /* where gl, gr and fbg are going */
    uint8_t moving;
} fxs_echo_t;

#define SPR_AP 24                /* allpasses per spring */
typedef struct {
    uint32_t len[2], w[2];      /* each spring's loop delay (samples at 22.05 kHz) and ring position */
    uint32_t to[2];             /* the delay LENGTH asks for */
    uint8_t tick;
    float ap[2][SPR_AP], a, fb, lp_k, lp[2], hp[2], ld[2], dc[2];
    float half_in, out_l0, out_r0, out_l1, out_r1;
    uint8_t phase;
} fxs_spring_t;

#define FDN_N 8
typedef struct {
    uint32_t base[FDN_N + 5], max[FDN_N + 5], len[FDN_N + 5], w[FDN_N + 5];   /* lines, 4 diffusers, predelay */
    float g[FDN_N], lp[FDN_N], damp, pre_n, pre_c;   /* (pre_c: the predelay as it plays) */
    uint16_t to[FDN_N];         /* the lengths SIZE asks for */
    uint8_t tick;
    float env, gate, hold_n, hold_c, rel_k;
    int room;                   /* ticks until a line wraps (fdn_half) */
    float half_in, out_l0, out_r0, out_l1, out_r1;
    uint8_t phase;
} fxs_fdn_t;

typedef struct {
    uint32_t w;                 /* the record head's position on the tape loop */
    float d, d_tgt;             /* the playback head's distance behind it, in samples at 22.05 kHz */
    float rep, tone, tz, hz, wob, lfo, fl;
    float half_in, out0, out1;
    uint8_t phase;
} fxs_ep3_t;

typedef struct {
    uint8_t pot[FXS_NPOTS];     /* the knobs as set */
    uint8_t now[FXS_NPOTS];     /* and as they play */
    uint8_t model;              /* the model the memory is laid out for */
    int16_t *mem;
    uint32_t mem_len;           /* samples */
    float level, lcur;          /* LEVEL as a gain, and as it plays */
    uint8_t seen;               /* it has played since it was laid out */
    fxs_bqs_t lcs[2];           /* the reverbs' low cut */
    union { fxs_plate_t plate; fxs_bbd_t bbd; fxs_echo_t echo; fxs_spring_t spring; fxs_fdn_t fdn; fxs_ep3_t ep3; } m;
    float fin;                  /* the send comes in over ~6 ms after a change of model: its lines start without a step */
    uint8_t dirty;              /* a knob has moved: it plays from the next stretch on (declick.h) */
    uint8_t more;               /* the stretch goes on in the next call: what ends one waits */
    uint8_t at;                 /* where in the stretch this run begins, its low five bits: the echoes' wobbles go in 32s */
    float last[2];              /* the return's last sample: a change of model eases out from there */
    dck_t dck[2];
} fxslot_t;

void fxslot_init(fxslot_t *s);
void fxslot_ease_in(fxslot_t *s);   /* after fxslot_attach while something plays: its send fades in */
int fxslot_npots(void);
const x0x_param_t *fxslot_param(int model, int i);
/* bytes of echo memory a model needs */
uint32_t fxslot_mem_bytes(int model);
/* the memory changed (or the model did): lay the model out in it, cleared */
void fxslot_attach(fxslot_t *s, int16_t *mem, uint32_t bytes);
void fxslot_set(fxslot_t *s, int i, int v);
/* adds the stereo return of the mono send `in` to out_l, out_r */
/* 1: it adds nothing (OFF, and what it last played has eased out) */
int fxslot_idle(const fxslot_t *s);
void fxslot_process(fxslot_t *s, const float *in, float *out_l, float *out_r, int n);
/* more: the stretch goes on in the next call (pieces of a multiple of 32: the same sound, whole or in pieces) */
void fxslot_process_on(fxslot_t *s, const float *in, float *out_l, float *out_r, int n, int more);
