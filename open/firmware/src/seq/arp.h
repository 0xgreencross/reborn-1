/* SPDX-License-Identifier: GPL-3.0-only */
/* ReBorn-1's arpeggiator: one for each 303.
 *
 * Its notes come from the keys held on it (the panel's, MIDI's), or from the pattern's steps (ARP at STEPS: each note
 * of the line is the root of a chord until the next note or rest). One key is the root of CHORD, built from the
 * scale's own notes; several play as they are, moved onto the scale. The settings are 16 bytes that belong to the
 * 303's pattern: a T_ARP lane's first 16 values (engine.h), MOT_NONE = the default, so they are saved, copied, undone
 * and cleared with the pattern.
 *
 * Its clock is the sequencer's: every slot of RATE lies on the bar's grid (seq_ticks), swung with it. Stopped, it
 * runs by itself at the tempo, from the first key. ISR only, but for the pure parts (arp_param, arp_get, arp_chord,
 * arp_walk), which the screens use too. */
#pragma once
#include <stdint.h>
#include "sequencer.h"
#include "../dsp/x0x_param.h"

enum { A_ON, A_STYLE, A_RATE, A_OCTS, A_GATE, A_ACC, A_SLIDE, A_CHANCE, A_HITS, A_STEPS, A_SHIFT, A_START, A_SCALE, A_ROOT, A_CHORD, A_TURN,
       NARP };
enum { ARP_OFF, ARP_KEYS, ARP_STEPS };       /* A_ON */
extern const x0x_param_t ARP_P[NARP];
int arp_get(const uint8_t *set, int i);      /* set: a T_ARP lane's values, 0 = none (all defaults) */

#define ARP_NKEYS 8                          /* keys held at once; one more is not heard */
#define ARP_NCHORD 12
/* the chord of these n keys (in the order they were played): its notes, low to high (PLAYED: as played); how many */
int arp_chord(const uint8_t *set, const uint8_t *key, int n, uint8_t *out);

typedef struct {
    uint32_t i;                              /* notes since it started again */
    uint32_t slot;                           /* slots of the grid since then */
    uint32_t rng, used[2];                   /* SHUFFLE: the notes this round has had */
    uint8_t at;                              /* WALK: where it is */
} arp_walk_t;
#define ARP_ACC 1
#define ARP_SLIDE 2                          /* it glides into the next note */
/* one slot on: 0 = a rest, 1 = *note, its *flags (ARP_ACC, ARP_SLIDE) */
int arp_walk(arp_walk_t *w, const uint8_t *set, const uint8_t *chord, int n, int *note, int *flags);

typedef struct {
    uint8_t key[ARP_NKEYS], down[ARP_NKEYS]; /* the keys that play, and whether each is still down (HOLD keeps them) */
    uint8_t nk, hold, acc;
    uint8_t src, src_acc;                    /* STEPS: the line's note + 1, 0 none; STEP_ON as it came */
    uint8_t chord[ARP_NCHORD], n;
    volatile uint8_t sounding;               /* note + 1 */
    uint8_t slid, kick, off_on;
    arp_walk_t w;
    uint32_t next, off;                      /* the next slot of the grid; when the note ends (1/256 ticks) */
} arp_t;
extern arp_t arp[NBASS];

void arp_init(void);
void arp_key(int b, int note, int down, int acc);
void arp_hold(int b, int on);                /* off: the keys no longer down let go */
void arp_let_go(int b);                      /* every key, down or held */
void arp_move(int b, int semis);             /* the keys held, an octave on */
void arp_step(int b, int note, int acc);     /* STEPS: the line's note; -1: its rest */
uint32_t arp_until(const seq_t *s, uint32_t n);
void arp_run(const seq_t *s, uint32_t k);    /* k samples on, after seq_advance */
static inline int arp_keys_on(int b) { return arp[b].nk != 0; }

/* the engine's (a test's) */
const uint8_t *arp_set_of(int b);            /* the settings of the pattern 303 b plays, 0 none */
void arp_note_on(int b, int note, int acc, int slide, int keys);   /* acc: STEP_ON; keys: from keys, not the line */
void arp_note_off(int b);
