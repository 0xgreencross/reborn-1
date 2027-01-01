/* SPDX-License-Identifier: GPL-3.0-only */
/* The 909 drum part: ReBirth's TR-909 (OpenRB-338's crates/orb-engine/src/tr909.rs, a port to C over
 * dsp/rbdrum.c). Same samples, tables, gains, accent and hat choke; every knob ReBirth has does what it does
 * there. The knobs it lacks are ours (rbdrum.h) and leave the sound alone at their defaults.
 *
 * The kick and the toms are mono: they have no pan and go to both sides alike.
 *
 * Threading: drum909_trigger / drum909_set are called between render blocks. */
#pragma once
#include <stdint.h>
#include "x0x_param.h"
#include "rbdrum.h"

enum { DR_BD, DR_SD, DR_LT, DR_MT, DR_HT, DR_RS, DR_CP, DR_CH, DR_OH, DR_CR, DR_RD, DR_NUM, DR_KIT = DR_NUM };

#define DR_MAX_PARAMS 11         /* most params any voice (or the kit) has */

/* the velocity of a step without an accent; 1.0 is one with it */
#define D9_VEL_NORMAL (88.0f / 127.0f)

struct drum909 {
    rbd_voice_t v[DR_NUM + 1];    /* one a track; the last: the kick's second voice (its hits alternate) */
    float pan_l[DR_NUM], pan_r[DR_NUM];   /* each voice's pan (x0x_pan_gains) */
    float pan_lc[DR_NUM], pan_rc[DR_NUM]; /* where the gains are now, gliding to pan_l/r */
    float kit_l, kit_r;                   /* the whole kit's pan, over the voices that have one */
    float semis;                  /* the next hits' pitch (a ratchet's, OCTAVE UP's) */
    uint8_t bd_b, noise;          /* which of the kick's voices is next; the snare's noise counter */
    uint8_t pots[DR_NUM + 1][DR_MAX_PARAMS];
};
typedef struct drum909 drum909_t;

void drum909_init(drum909_t *d);
int drum909_next(const drum909_t *d, int k);
void drum909_cock(const drum909_t *d, int k);      /* before a block: have k's next hit worked out (rbd_cock_t) */
void drum909_trigger(drum909_t *d, int voice, float vel);
void drum909_pitch(drum909_t *d, float semis);   /* the hits from here on, off their Tune by this much */
void drum909_render(drum909_t *d, float *dry, float *rev, float *dly, int n);
/* stereo: each voice placed by its PAN into dry_l / dry_r (sends mono); all centred, both are
 * drum909_render's dry exactly */
void drum909_hush(drum909_t *d, uint32_t tracks);   /* these tracks were muted: fade what sounds of them */
void drum909_render_st(drum909_t *d, float *dry_l, float *dry_r, float *rev, float *dly, int n);
/* the same on two cores: some of the voices (a bit each) into buffers of their own. drum909_cost: what all that sound
 * cost (rbd_cost); drum909_pick: sounding voices worth `most` or less */
void drum909_render_some(drum909_t *d, uint32_t which, float *dry_l, float *dry_r, float *rev, float *dly, int n);
int drum909_cost(const drum909_t *d);
uint32_t drum909_pick(const drum909_t *d, int most);
void drum909_kit_pan(drum909_t *d, int pot);   /* the mixer's PAN: the kick and the toms stay in the middle */
void drum909_pan_settle(drum909_t *d);   /* every pan to its target at once (the kit is silent: no zipper) */
int drum909_nparams(int voice);
const x0x_param_t *drum909_param(int voice, int i);
void drum909_set(drum909_t *d, int voice, int i, int value);
int drum909_get(const drum909_t *d, int voice, int i);

/* true while any voice is still sounding (for a caller that wants to skip work) */
int drum909_active(const drum909_t *d);
