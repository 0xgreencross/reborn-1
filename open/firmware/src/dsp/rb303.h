/* SPDX-License-Identifier: GPL-3.0-only */
/* ReBorn-1's "RB" bass voice: a C port of openrb-338's TB-303 engine (github.com/pingw33n/openrb-338,
 * crates/orb-engine/src/tb303.rs and tables/mod.rs at 17625d8, GPL-3.0), which reimplements the
 * "ReBirth 2.0 sound" of ReBirth RB-338 2.01 (Propellerhead). See docs/LICENSES_TO_CLEAR.md.
 *
 * What is the same: the 2.0 engine's arithmetic - control values once per 64-sample block (cutoff
 * smoother, pitch glide, amp, envelope, accent envelope), the filter coefficients interpolated
 * between two resonance rows and ramped every 2 samples, and the per-sample voice (oscillator,
 * one-pole pre-filter, 2-pole resonant low-pass, DC blocker); the note-on / note-off constants.
 * What is different, and why (the host test, tests/host/run_rb303.sh, measures both builds):
 *  - The FM-1's FPU is single precision and the image may hold no soft double. The host test's
 *    exact build (RB303_REAL double, RB303_HOST_LIBM) keeps the original's double arithmetic and
 *    matches openrb-338 bit for bit. The device build nulls against it to below -80 dB (about
 *    -110 dB typical) because the float code is ARRANGED to follow the double result:
 *     . the values that feed back through f32 state (cutoff smoother, envelope, accent envelope,
 *       amp) and the cutoff that picks the filter entry are float-float;
 *     . the phase is float-float (the original's double sum of f32 steps is exact);
 *     . the filter entry is computed so nothing cancels (expm1, sin(pi w)), not as written;
 *     . the coefficient ramps are start + n * step, not 32 accumulated float adds;
 *     . the note-on values (x^64 of a double) are per-knob tables, rb303_note.h.
 *  - No 152 KB filter table: the FM-1 has no room for it. The two entries a block needs are
 *    computed from the table's formula. The pitch table is one octave (3 KB, rb303_pitch.h):
 *    every other entry is that octave times a power of two, exactly.
 *  - Only the 2.0 sound (not "Vintage"), and no sequencer: the engine's sequencer calls note_on /
 *    note_off. Events take effect at the next 64-sample block, as in the original.
 */
#pragma once
#include <stdint.h>

#ifndef RB303_REAL
#define RB303_REAL float
#endif
#define RB303_BLOCK 64

enum { RB303_TUNE, RB303_CUTOFF, RB303_RESO, RB303_ENVMOD, RB303_DECAY, RB303_ACCENT, RB303_WAVE,
       RB303_SLIDE, RB303_ACCDEC,       /* ours: ReBirth has neither knob; 21 and 7 are its own fixed times */
       RB303_NKNOBS };

typedef struct {
    uint8_t knob[RB303_NKNOBS];     /* 0..127 (WAVE: 0 saw, 1 square) */
    uint8_t retrig, slide;
    float phase, env, env_decay;
    uint32_t pitch_target, pitch;
    float acc_amount, acc_env, acc_coef;
    float cs1, cs2;
    float amp_in, amp_fb, gate, amp;
    float y1, y2, s, o;
    float coefs[4];
    float buf[RB303_BLOCK];         /* the block being played out */
    int pos;                        /* next sample of buf; RB303_BLOCK = render a new block */
} rb303_t;

void rb303_init(rb303_t *v);
void rb303_set(rb303_t *v, int knob, int value);
/* semis: semitones from the C at Tune's centre (65.4 Hz), as a pattern note + 12*up - 12*down;
 * slide: this step slides into the next (the next note-on then does not retrigger). */
void rb303_note_on(rb303_t *v, int semis, int accent, int slide);
/* The same note-on for a sequencer that says whether the PREVIOUS step slid into this one (X0X's
 * and live MIDI's legato), and that does the holding itself: no retrigger and a glide when
 * slid_into, and a later note_off always closes the gate. */
void rb303_note_on_legato(rb303_t *v, int semis, int accent, int slid_into);
void rb303_note_off(rb303_t *v);
void rb303_render(rb303_t *v, float *out, int n);
/* The gate is shut and the amp has settled on its denormal-offset floor (1e-6 a block makes it
 * 1.5e-5): what still comes out is the original's residue, ~-100 dB raw, which a drive after
 * the voice would lift into hearing. The engine writes silence then. */
int rb303_silent(const rb303_t *v);
/* for a picture: the envelope, 0..1; the filter's cutoff now and at the envelope's top, in octaves over 80 Hz (the filter
 * table's: 0.4 / 1602 of the sample rate times 1602^place, without what the resonance takes off) */
void rb303_filter(const rb303_t *v, float *env, float *now, float *top);
