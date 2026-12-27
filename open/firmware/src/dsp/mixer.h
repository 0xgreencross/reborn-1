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
    /* one-knob compressor (dB domain) */
    float thr_db, makeup_db, env_db, gr_db, a_rel;
    uint8_t comp_on;
    /* fader and pan, gliding */
    float g_l, g_r, gc_l, gc_r;
    float gr_view;             /* gain reduction for the meter, dB */
    dck_t dck[2];
} mx_strip_t;

void mx_strip_init(mx_strip_t *s, int stereo);
int mx_strip_nparams(void);
const x0x_param_t *mx_strip_param(int i);
void mx_strip_set(mx_strip_t *s, int i, int v);
void mx_strip_set_fine(mx_strip_t *s, int i, int v, int fine);   /* and fine, tenths of a dB beside it */
/* in place: l (and r for a stereo strip) through drive, HPF, EQ, compressor. Pre-fader. */
void mx_strip_process(mx_strip_t *s, float *l, float *r, int n);
int mx_strip_flat(const mx_strip_t *s);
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
void mx_bq_run(const mx_bq_t *q, mx_bqs_t *s, float *x, int n);
float mx_bq_mag_db(const mx_bq_t *q, float hz);   /* |H| at hz, dB (tests, screens) */
