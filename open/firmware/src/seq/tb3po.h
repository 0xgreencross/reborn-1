/* SPDX-License-Identifier: GPL-3.0-only */
/* TB-3PO: generative 303 lines. A port of schwung-tb3po's generator (itself a port
 * of the Phazerville Hemisphere Suite TB_3PO applet, (c) djphazer and contributors,
 * GPL-3.0). The random draws happen in the same order as schwung-tb3po's
 * generate_pattern / mutate_pattern, so a seed and settings give the same line on
 * both. */
#pragma once
#include "pattern.h"

/* The scales, the arpeggiator's (arp.h) and TB-3PO's: 12 bits, bit n = the note n semitones over the root (bit 0
 * always). The first six are schwung-tb3po's, in its order, as saved projects count them; the last NUSER are the
 * user's own, kept in the project (scale_user) */
#define NSCALES_MADE 47
#define NUSER 8
#define NSCALES (NSCALES_MADE + NUSER)
#define SCALE_CHROMATIC 6
extern const char *const SCALE_NAMES[NSCALES];
void scale_bind(pattern_t *patterns);     /* where the user's are: rsv[0..1] of patterns 1-8, free until BETA 14 */
int scale_mask(int id);                   /* an empty scale of the user's: MINOR */
int scale_user(int k);                    /* user scale k as stored, 0 = empty */
void scale_user_set(int k, int mask);
int scale_len(int mask);
int scale_deg(int mask, int d);           /* its note d (0 = the root), in semitones; past the last, octaves up */

void tb3po_defaults(tb3po_cfg_t *g, uint32_t seed);
/* write a whole line (len steps) from g (g->seed) */
void tb3po_generate(bpart_t *b);
/* re-roll ~25 % of the steps, continuing the line's random stream from *rng
 * (pass the part's running state; 0 = start from the seed) */
void tb3po_mutate(bpart_t *b, uint32_t *rng);
/* a new seed from any entropy (time, key presses) */
uint32_t tb3po_new_seed(uint32_t entropy);
