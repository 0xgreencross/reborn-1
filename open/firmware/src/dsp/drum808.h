/* SPDX-License-Identifier: GPL-3.0-only */
/* The 808 drum part: ReBirth's TR-808 (OpenRB-338's crates/orb-engine/src/tr808.rs, a port to C over
 * dsp/rbdrum.c). Same samples, tables, gains, accent and hat choke; every knob ReBirth has does what it does
 * there. The knobs it lacks are ours (rbdrum.h) and leave the sound alone at their defaults.
 *
 * ELEVEN TRACKS, sixteen sounds, as the TR-808: LT/MT/HT switch Tom / Conga, RS Rim / Clave and CP Clap /
 * Maracas. Each of the sixteen keeps its own pots (a conga its decay when the switch goes back to tom), and a
 * track's knobs edit the sound its switch selects.
 *
 * The kick and the toms (and congas) are mono: they have no pan and go to both sides alike.
 *
 * Threading: drum808_trigger / drum808_set are called between render blocks. */
#pragma once
#include <stdint.h>
#include "x0x_param.h"
#include "rbdrum.h"

enum { D8_BD, D8_SD, D8_LT, D8_MT, D8_HT, D8_RS, D8_CP, D8_CB, D8_CY, D8_OH, D8_CH, D8_NUM, D8_KIT = D8_NUM };

/* the velocity of a step without an accent; 1.0 is one with it */
#define D8_VEL_NORMAL 0.502f

#define D8_MAX_PARAMS 10

struct drum808 {
    rbd_voice_t v[D8_NUM + 1];    /* one a track; the last: the kick's second voice (its hits alternate) */
    float pan_l[D8_NUM], pan_r[D8_NUM];
    float pan_lc[D8_NUM], pan_rc[D8_NUM];   /* gliding: now */
    float kit_l, kit_r;                   /* the whole kit's pan, over the voices that have one */
    float semis;                  /* the next hits' pitch (a ratchet's, OCTAVE UP's) */
    uint8_t bd_b, noise;          /* which of the kick's voices is next; the snare's noise counter */
    uint8_t sw[D8_NUM];           /* LT/MT/HT tom|conga, RS rim|clave, CP clap|maracas */
    uint8_t pots[2][D8_NUM + 1][D8_MAX_PARAMS];   /* by the switch (the pan and the switch: the first set's) */
};
typedef struct drum808 drum808_t;

void drum808_init(drum808_t *d);
int drum808_next(const drum808_t *d, int k);
void drum808_cock(const drum808_t *d, int k);      /* before a block: have k's next hit worked out (rbd_cock_t) */
void drum808_trigger(drum808_t *d, int track, float vel); /* vel 0..1, 1.0 = accent */
void drum808_pitch(drum808_t *d, float semis);   /* the hits from here on, off their Tune by this much */
/* ADDS this block (mono, n <= 256) into the dry bus and the reverb / delay send buses */
void drum808_render(drum808_t *d, float *dry, float *rev, float *dly, int n);
/* stereo: each track placed by its PAN into dry_l / dry_r (sends mono); all centred, both are
 * drum808_render's dry exactly */
void drum808_hush(drum808_t *d, uint32_t tracks);   /* these tracks were muted: fade what sounds of them */
void drum808_render_st(drum808_t *d, float *dry_l, float *dry_r, float *rev, float *dly, int n);
void drum808_kit_pan(drum808_t *d, int pot);   /* the mixer's PAN: the kick and the toms stay in the middle */
void drum808_pan_settle(drum808_t *d);   /* every pan to its target at once (the kit is silent: no zipper) */
int drum808_nparams(int track);                           /* D8_KIT = kit-wide */
const x0x_param_t *drum808_param(int track, int i);
void drum808_set(drum808_t *d, int track, int i, int value);
int drum808_get(const drum808_t *d, int track, int i);

/* true while any voice is still sounding */
int drum808_active(const drum808_t *d);
int drum808_cost(const drum808_t *d);     /* what all that sound cost (rbd_cost) */
