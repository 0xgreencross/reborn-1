/* SPDX-License-Identifier: GPL-3.0-only */
/* ReBorn-1 mixer: a console laid out like a compact SSL desktop mixer (docs/EFFECTS_MIXER_PROPOSAL.md,
 * section 3). Building blocks only; the engine wires them (one strip per machine, four FX returns,
 * Bus B, the mix bus).
 *
 *  - Channel strip: DRIVE (a gentle, clean-at-0 saturation), a fixed high-pass, a 3-band EQ
 *    (LF 60 Hz and HF 3.5 kHz shelves; BELL makes them bells at 200 Hz and 5 kHz; fixed 700 Hz mid, +-15 dB), a one-knob
 *    compressor (2:1, program-dependent 8-30 ms attack, ~300 ms release, half the reduction made up),
 *    fader, pan, mute. Mono or stereo (linked detector). Neutral settings pass the input through
 *    sample for sample: a flat band, the HPF off, DRIVE 0 and COMP 0 cost nothing.
 *  - Bus compressor (VCA, feedback detector): BASIC mode = the desktop mixer's "essential" version
 *    (threshold, make-up, fixed 4:1, 30 ms attack, 100 ms or AUTO release, 50 Hz side-chain HPF); FULL adds ratio
 *    2/4/10, attack 0.1/0.3/1/3/10/30 ms, release 0.1/0.3/0.6/1.2 s/AUTO, side-chain high-pass, mix.
 *
 * All maths is fastmath (no libm), plain float, -ffp-contract=off: host and device agree. Knobs are
 * pots (x0x_param.h); coefficients are recomputed only when a pot changes. */
#pragma once
#include <stdint.h>
#include "x0x_param.h"
#include "declick.h"

/* ---- biquad (transposed direct form II) ---- */
typedef struct { float b0, b1, b2, a1, a2; } mx_bq_t;
typedef struct { float z1, z2; } mx_bqs_t;

/* ---- channel strip ---- */
enum {
    MXS_DRIVE,                 /* 0..127, 0 = clean */
    MXS_HPF,                   /* switch: off / on */
    MXS_LF, MXS_LF_BELL,       /* gain pot (64 = 0 dB, about +-15 dB, per band as SSL measured); shelf / bell */
    MXS_MF,                    /* gain pot, 700 Hz bell */
    MXS_HF, MXS_HF_BELL,       /* gain pot; shelf / bell */
    MXS_COMP,                  /* one knob: 0 = off .. 127 = threshold -30 dB */
    MXS_FADER,                 /* 0..127: 100 = 0 dB, 127 = +10 dB, 0 = off */
    MXS_PAN,                   /* 64 = centre (mono strips; stereo strips: balance) */
    MXS_MUTE,                  /* switch */
    MXS_NPARAMS
};
#define MX_NBANDS 3
#define MX_HPF_HZ 75.0f        /* 75 Hz, 12 dB/oct (user guide) */

typedef struct {
    uint8_t pot[MXS_NPARAMS];
    int8_t fine[MXS_FADER + 1]; /* LF, MF, HF and the fader: tenths of a dB beside the knob (db10.h) */
    uint16_t dirty;            /* the knobs of DRIVE..COMP moved, by bit: they play from the next stretch (declick.h) */
    uint8_t now[MXS_COMP + 1]; /* DRIVE..COMP as they play */
    uint8_t seen;              /* it has played */
    uint8_t stereo;
    /* EQ and HPF: coefficients, which ones run, state per side */
    mx_bq_t hpf, band[MX_NBANDS];
    uint8_t band_on[MX_NBANDS], hpf_on;
    uint16_t band_rest[MX_NBANDS];   /* a band back at 0 dB still runs this many samples: its state dies away first */
    float hpf_w;               /* HPF's share, gliding between 0 and 1 as it is switched */
    mx_bqs_t hs[2], bs[MX_NBANDS][2];
    /* drive */
    float drive, drv_in, drv_out;  /* how much of the driven signal plays, 0 = off .. 1; the gain into tanh, and after it */
    /* one-knob compressor (thresholds in dB, its gain reduction in mixer.c's GR_UNIT) */
    float thr_db, makeup_db, env_db, gr_w, a_rel;
    uint8_t comp_on;
    /* a stretch played in pieces (mx_strip_process_on): the compressor's gain and what is left of its 64 samples, how HPF runs
     * in it, it has begun; its samples so far. (A strip that grows takes room from the effects' memory: spare.) */
    float part_g;
    uint8_t left, hpf_run, part;
    uint16_t part_n;
    uint32_t spare[2];
    dck_t dck[2];
} mx_strip_t;

void mx_strip_init(mx_strip_t *s, int stereo);
int mx_strip_nparams(void);
const x0x_param_t *mx_strip_param(int i);
void mx_strip_set(mx_strip_t *s, int i, int v);
void mx_strip_set_fine(mx_strip_t *s, int i, int v, int fine);   /* and fine, tenths of a dB beside it */
/* in place: l (and r for a stereo strip) through drive, HPF, EQ, compressor. Pre-fader. */
void mx_strip_process(mx_strip_t *s, float *l, float *r, int n);
/* more: the stretch goes on in the next call (the same sound, whole or in pieces of 32 or a multiple) */
void mx_strip_process_on(mx_strip_t *s, float *l, float *r, int n, int more);
/* The same in three steps, so that the low cut and the EQ can be played by the chip's filter unit (hal/fm1_eq.h) while the core does something
 * else: mx_strip_begin plays what comes before them. 0: it has played all of it, nothing is left. 1: then the filters (mx_strip_eq says which;
 * mx_eq_side plays one side of them here), then mx_strip_end. */
typedef struct {
    const mx_bq_t *q[1 + MX_NBANDS];
    mx_bqs_t *z[2][1 + MX_NBANDS];
    float *x[2];
    volatile uint32_t *say;                               /* (or 0) what is told once it is done, and the number */
    uint16_t n;
    uint8_t nq, sides, v;
} mx_eqjob_t;
int mx_strip_neq(const mx_strip_t *s);                    /* filters that would be left to mx_strip_eq, both sides; 0: none */
int mx_strip_begin(mx_strip_t *s, float *l, float *r, int n);
void mx_strip_drive(mx_strip_t *s, float *l, float *r, int n);          /* mx_strip_begin's own part, once mx_strip_neq has said there are any */
void mx_strip_eq(mx_strip_t *s, float *l, float *r, int n, mx_eqjob_t *j);
void mx_eq_side(const mx_eqjob_t *j, int side);
void mx_eq_hiss(const mx_eqjob_t *j);                      /* always, before the unit gets it */
void mx_strip_end(mx_strip_t *s, float *l, float *r, int n);
void mx_strip_end_on(mx_strip_t *s, float *l, float *r, int n, int was, int more);    /* in pieces; was: it isn't the stretch's first */
int mx_strip_flat(const mx_strip_t *s);
int mx_strip_cost(const mx_strip_t *s);   /* what its stages take, in quarters of a percent of a core */
/* its input has been silent a while and it stops running: filters and detector let go, its knobs taken as set */
void mx_strip_rest(mx_strip_t *s);
/* the post-fader gains this block should glide to (fader x pan, 0 when muted) */
void mx_strip_fader(const mx_strip_t *s, float *gl, float *gr);

/* ---- bus compressor ---- */
enum {
    MXB_MODE,                  /* BASIC / FULL */
    MXB_THRESH,                /* 0..127: 0 dB .. -40 dB */
    MXB_MAKEUP,                /* 0..127: 0 .. +20 dB */
    MXB_RATIO,                 /* FULL: 2 / 4 / 10 */
    MXB_ATTACK,                /* FULL: 0.1 0.3 1 3 10 30 ms */
    MXB_RELEASE,               /* 0.1 0.3 0.6 1.2 s, AUTO (BASIC: 100 ms / AUTO only) */
    MXB_SCHPF,                 /* side-chain HPF: 50 Hz 1st order (the desk's; BASIC always) / off / 90 / 150 Hz */
    MXB_MIX,                   /* FULL: 0..127 wet share, 127 = all wet */
    MXB_IN,                    /* switch: bypassed / in */
    MXB_NPARAMS
};

typedef struct {
    uint8_t pot[MXB_NPARAMS];
    uint8_t dirty, seen;       /* (as the strip's) */
    float thr_lin, rho, bias, makeup, mix;
    float k_att, k_rel, k_a1, k_a2, k_l1, k_l2, k_leak;   /* the timing network, per sample */
    uint8_t autorel, on, schpf_on;
    mx_bq_t sc;
    mx_bqs_t scs[2];
    float v1, v2;              /* the timing capacitors' charge, in dB of gain reduction (v2: AUTO's big one) */
    float gr_view;
    float gr_pk, hold_v;        /* mx_buscomp_hold: the reduction's recent peak, and what is held of it */
    uint8_t hold_on;
    dck_t dck[2];
} mx_buscomp_t;

void mx_buscomp_init(mx_buscomp_t *c);
int mx_buscomp_nparams(void);
const x0x_param_t *mx_buscomp_param(int i);
void mx_buscomp_set(mx_buscomp_t *c, int i, int v);
void mx_buscomp_process(mx_buscomp_t *c, float *l, float *r, int n);
/* the same in pieces: mx_buscomp_run for each, then mx_buscomp_meter once with the largest it returned */
float mx_buscomp_run(mx_buscomp_t *c, float *l, float *r, int n);
void mx_buscomp_meter(mx_buscomp_t *c, float peak, int n);
void mx_buscomp_hold(mx_buscomp_t *c, int on);   /* 1: no letting go, as after a stop */

/* ---- helpers shared with the effects ---- */
void mx_bq_lowshelf(mx_bq_t *q, float hz, float db);
void mx_bq_highshelf(mx_bq_t *q, float hz, float db);
void mx_bq_lowshelf_q(mx_bq_t *q, float hz, float q_, float db);
void mx_bq_highshelf_q(mx_bq_t *q, float hz, float q_, float db);
/* matched designs (no cramping near Nyquist): the analog RBJ prototypes */
void mx_bq_peak_m(mx_bq_t *q, float hz, float q_, float db);
void mx_bq_lowshelf_m(mx_bq_t *q, float hz, float q_, float db);
void mx_bq_highshelf_m(mx_bq_t *q, float hz, float q_, float db);
void mx_bq_peak(mx_bq_t *q, float hz, float q_, float db);
void mx_bq_highpass(mx_bq_t *q, float hz, float q_);
void mx_bq_pass(const mx_bq_t *q, float *z, float *p, int n);     /* (no flush) */
void mx_blend(float *x, const float *y, float w, int n);           /* x += (y - x) w, n >= 1 */
void mx_bq_run(const mx_bq_t *q, mx_bqs_t *s, float *x, int n);
void mx_bq_run_on(const mx_bq_t *q, mx_bqs_t *s, float *x, int n, int more);   /* more: the stretch goes on in the next call */
float mx_bq_mag_db(const mx_bq_t *q, float hz);   /* |H| at hz, dB (tests, screens) */
