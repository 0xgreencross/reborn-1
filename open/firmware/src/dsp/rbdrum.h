/* SPDX-License-Identifier: GPL-3.0-only */
/* ReBirth's drum voices, for the 808 (drum808.c) and the 909 (drum909.c): a C port of OpenRB-338's
 * crates/orb-engine/src/drums.rs (github.com/pingw33n/OpenRB-338, GPL-3.0), over ReBirth's own samples
 * (packed: rbsmp.h). One struct does its four voice classes: a sample, or two (the snares), an optional
 * one-pole low-pass, a gain that falls by `m` every second sample, held for `hold` blocks of 64.
 *
 * What ReBirth has no knob for is ours, and does nothing at its neutral place: a pitch for every sound,
 * a second decay, the attack's weight, a sweep, the drive stage and the sends. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "x0x_param.h"
#include "drum909_dsp.h"
#include "rbsmp.h"

/* the samples, in ReBirth's order (x0x_rb_samples.h) */
enum { RB8_BD, RB8_SD1, RB8_N1 = 6, RB8_CB = 10, RB8_CH, RB8_CL, RB8_CP, RB8_CY, RB8_HC, RB8_HT, RB8_LC, RB8_LT,
       RB8_MA, RB8_MC, RB8_MT, RB8_OH, RB8_RS, RB9_BD1, RB9_SD1 = 28, RB9_N1 = 33, RB9_LT = 36, RB9_MT, RB9_HT,
       RB9_RS, RB9_CP, RB9_CH, RB9_OH, RB9_CR, RB9_RD, RB_NSMP };

typedef struct {
    rbs_dec_t dec;
    int32_t pos, len;             /* source samples decoded, and in all */
    int16_t w[2];                 /* resampling: the two samples around the read position */
    uint16_t frac;                /* ... and its place between them, 0..255 */
    uint16_t primed;
} rbd_src_t;

/* The first RBD_HEAD samples of what the kits would play next, decoded ahead into memory the splash leaves (gfx.c): the hit, the
 * dearest moment there is, unpacks nothing. Same samples, and what isn't there is unpacked as ever. While a source reads from a head its
 * dec is: left RBD_IN_HEAD, p the head, acc how many are read */
#define RBD_HEAD 256
#define RBD_HEADS 24                  /* a kit: its eleven drums, and the snare's next noise */
#define RBD_IN_HEAD 255u
typedef struct { rbs_dec_t dec; int16_t s[RBD_HEAD]; } rbd_head_t;       /* dec: as it is behind them */
void rbd_heads_in(void *mem, void *cocks);   /* main loop, once: RBD_HEADS of them, on a word; and of RBD_COCK bytes (0: none) */
void rbd_heads_step(int k, int want); /* before a block: place k's sample is to be `want`; at most 64 samples' work (k < 0: only goes on) */

typedef struct {
    rbd_src_t a;
    float g, m, g2, c, y;         /* ReBirth's gain and its step, the noise's gain, the low-pass */
    float cg, cm;                 /* DECAY's cut: the gain it is at, and its step (1: none) */
    int32_t cut;                  /* ... the sample since the hit where its fade starts */
    float atk, atk_m;             /* the attack's weight, falling (0: none) */
    float swp, swp_m;             /* the sweep: the pitch's part above the note, falling (0: none) */
    float out, inv;               /* the machine's level; 1 / the hit's level (the drive works on the bare sound) */
    uint8_t hush;                 /* its track is muted: it fades out in ~4 ms, and back if that is taken back */
    float go, gr, gd;             /* `out` and the two sends as they play, gliding; go < 0: a new hit, at once */
    d9_shape_t shape;
    float crush[2];
    int32_t t, hold;              /* samples since the hit; blocks the gain is held */
    uint16_t step;                /* 24.8: source samples per output sample */
    uint8_t active, dual, filter, drive, ends;   /* ends: at the source's end only (ReBirth's pitched class) */
    rbd_src_t b;                  /* the snares' noise (dual). Last: a cocked drum does without */
} rbd_voice_t;
/* A COCKED DRUM: all a hit works out (its sample found, its pitch, its decay, its drive's curve) is the same from hit to hit until a pot
 * moves. So it is worked out beforehand, a drum a block, and lies ready; the hit itself copies it and sets its level. `v` is the
 * voice as it starts at a gain of 1 and with no pitch of the hit's own, f what the level is multiplied by, one after the other (the order is the sound's last bit) */
typedef struct { float f[3]; rbd_voice_t v; } rbd_cock_t;
#define RBD_COCK offsetof(rbd_cock_t, v.b)          /* what one takes where they wait; a snare's noise is in its noise's place */
extern uint8_t rbd_cock_ok[RBD_HEADS];   /* place k (as in the heads) holds what the next hit plays. A pot moved, its head filled anew, its noise gone on: 0 */
int rbd_cock_go(int k, int noise);       /* is place k to be worked out now? noise: its noise's place, or -1 */
void rbd_cock_put(int k, int noise, const rbd_cock_t *c);
/* a hit on `v` at the level g, out of c, or (0) out of place k */
void rbd_fire(rbd_voice_t *v, const rbd_cock_t *c, int k, int noise, float g);

/* what a voice costs, in thousands of instructions a block as the simulator counts them (engine.c core_split): more
 * for a part of the sample kept at a lower rate, a second sample (the snares), another pitch, the drive */
#define RBD_COST 21
static inline int rbd_cost(const rbd_voice_t *v)
{
    return !v->active ? 0 : RBD_COST + (v->a.dec.rate ? 5 : 0) + (v->dual ? 16 : 0) + (v->step != 256u || v->swp > 0.0f ? 7 : 0) + (v->drive ? 10 : 0);
}

/* where a voice goes: a block's L and R (r 0: mono), and the sends */
typedef struct {
    float *l, *r, *rev, *dly;
    float srev, sdly;
    float pl, pr, dpl, dpr;       /* the pan where the block starts, and its glide per sample */
} rbd_bus_t;

/* a hit. Set the rest (dual, filter, m, ...) after it: it starts from ReBirth's plain sample voice */
void rbd_start(rbd_voice_t *v, int sample, float gain, float m, int32_t hold);
void rbd_noise(rbd_voice_t *v, int sample, float g2);
void rbd_render(rbd_voice_t *v, const rbd_bus_t *b, int n);
extern int rbd_cut[2];            /* a voice's pieces end here too, samples from where the render starts (0: nowhere). Between two renders */
int rbd_heads_want(int k, int want);   /* is place k to be filled anew (and can it be: nothing else is being filled)? */
int rbd_head_used(const rbd_voice_t *v, int n, int k);       /* does one of these voices still read place k? */

#define RBD_QUIET 9.8304e-4f
extern float rbd_thin;            /* 0, or: a voice under this part of its own start fades out in ~15 ms (the guard's) */
extern float rbd_quiet;           /* a voice whose gain fell under this ends (ReBirth's 3e-8 x 2^15; the 808's
                                   * and the 909's alike; the overload guard raises it) */

/* the pots that are ours, at a hit: 64 (or 127, 0) is neutral */
void rbd_pitch(rbd_voice_t *v, int step, int pot, float semis);   /* step: ReBirth's own (256 = as recorded);
                                   * pot: an octave each way from 64; semis: the hit's (a ratchet's) */
void rbd_decay(rbd_voice_t *v, int pot, float least);   /* 127: as recorded; below: shorter (as recorded up
                                   * to where it fades, so as loud), to `least` ms. Call it after rbd_pitch */
void rbd_short(rbd_voice_t *v, int pot, int knee, float at, float least);   /* a decay of ReBirth's own, which
                                   * stops far from short: under `knee` on down from `at` ms to `least` */
/* ATTACK: 0 the hardest hit, at once; 64 as recorded; 127 the slowest swell. What the hit is made with counts the other way
 * (as ReBirth's own ATTACK does, and as our pot did up to BETA 16: a saved one is turned round by this too) */
static inline int rbd_attack_turn(int pot) { return pot <= 0 ? 127 : pot >= 127 ? 0 : 128 - pot; }
void rbd_attack(rbd_voice_t *v, int pot);
void rbd_sweep(rbd_voice_t *v, int pot);            /* 0: as recorded; above: falls into its note */
void rbd_drive(rbd_voice_t *v, int drive, int dist);   /* drive 0: off */

/* the bare samples, from the start, at most RBS_MAX at a time: its length, and the decoder set up */
/* the samples outside the image (X0X_RB_EXT): where they should be in the flash; the caller found them there */
#define RBD_EXT 2
void rbd_ext_info(int k, uint32_t *at, uint32_t *len, uint32_t *crc);
void rbd_ext_set(int k, const uint8_t *p);
int rbd_sample(int i, rbs_dec_t *d);
void rbd_sample_read(rbs_dec_t *d, int16_t *out, int n);
