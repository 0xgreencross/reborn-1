/* SPDX-License-Identifier: GPL-3.0-only */
/* Send reverb (ROOM, X0X's own), synced delay and master stage. The delay and the master are a port
 * of 9W9's er99_dly_tick, master distortion and master_glue (GPL-3.0). See fxbus.h. */
#include "fxbus.h"
#include "../../hal/pi32_clear.h"
#include "../../hal/pi32_mix.h"
#include "../../hal/pi32_room.h"
#include "../../hal/pi32_fxcomp.h"

static void fx_room_coeffs(fxbus_t *f);
static void fx_room_set(fxbus_t *f, int decay, int tone);
static void fx_room_reset(fxbus_t *f);

/* 1/32 1/16T 1/16 1/8T 1/16. 1/8 1/4T 1/8. 1/4 1/2T 1/4. 1/2 1/2. (in beats) */
static const float fx_beats[13] = {
    0.125f, 1.0f / 6.0f, 0.25f, 1.0f / 3.0f, 0.375f, 0.5f, 2.0f / 3.0f,
    0.75f, 1.0f, 4.0f / 3.0f, 1.5f, 2.0f, 3.0f
};

/* ---- parameters ---- */
enum { CV_LIN, CV_EXP, CV_SW };
typedef struct {
    x0x_param_t ui;
    uint8_t curve, exp;
    float lo, hi;
} fx_pspec_t;

static const char *const fx_dist_names[8] = { "Off", "Diode", "Clip", "SAT", "BFZ", "PDIST", "Fold", "Crush" };
static const char *const fx_div_names[13] = {
    "1/32", "1/16T", "1/16", "1/8T", "1/16.", "1/8", "1/4T", "1/8.", "1/4", "1/2T", "1/4.", "1/2", "1/2."
};
static const char *const fx_type_names[2] = { "DIGI", "TAPE" };
static const char *const fx_onoff_names[2] = { "OFF", "ON" };

/* ReBorn-1: the reverb's low cut starts at 120 Hz, so the kick's low end stays out of it. This is the
 * pot's position nearest to that (121 Hz); fxbus_set makes it 120 exactly. */
#define FX_RV_HPF_120 54

/* pot defaults: the positions 9W9 seeds from its defaults (the engine itself
 * starts on the exact defaults) */
static const fx_pspec_t fx_p[FX_NPARAMS] = {
    [FX_VOLUME]   = { { "Volume", 127, 44, 0 }, CV_LIN, 0, 0.0f, 1.0f },
    [FX_DIST]     = { { "Dist", 7, 0, fx_dist_names }, CV_SW, 0, 0.0f, 0.0f },
    [FX_DRIVE]    = { { "Drive", 127, 41, 0 }, CV_EXP, X0X_EXP_DRIVE, 0.0f, 0.0f },
    [FX_COMP]     = { { "Comp", 127, 0, 0 }, CV_LIN, 0, 0.0f, 1.0f },
    [FX_RV_DECAY] = { { "RvDec", 127, 73, 0 }, CV_LIN, 0, 0.2f, 0.93f },
    [FX_RV_TONE]  = { { "RvTone", 127, 57, 0 }, CV_LIN, 0, 0.0f, 1.0f },
    [FX_RV_HPF]   = { { "RvHPF", 127, FX_RV_HPF_120, 0 }, CV_EXP, X0X_EXP_FX_HPF, 0.0f, 0.0f },
    [FX_RV_LEVEL] = { { "RvLvl", 127, 85, 0 }, CV_LIN, 0, 0.0f, 1.2f },
    [FX_DL_TIME]  = { { "DlTime", 12, 7, fx_div_names }, CV_SW, 0, 0.0f, 0.0f },
    [FX_DL_FDBK]  = { { "DlFdbk", 127, 52, 0 }, CV_LIN, 0, 0.0f, 0.85f },
    [FX_DL_TONE]  = { { "DlTone", 127, 51, 0 }, CV_LIN, 0, 0.0f, 1.0f },
    [FX_DL_LEVEL] = { { "DlLvl", 127, 85, 0 }, CV_LIN, 0, 0.0f, 1.2f },
    [FX_DL_HPF]   = { { "DlHPF", 127, 62, 0 }, CV_EXP, X0X_EXP_FX_HPF, 0.0f, 0.0f },
    [FX_DL_TYPE]  = { { "DlType", 1, 0, fx_type_names }, CV_SW, 0, 0.0f, 0.0f },
    [FX_DL_WEAR]  = { { "Wear", 127, 64, 0 }, CV_LIN, 0, 0.0f, 1.0f },
    /* X0X: PING-PONG's old switch. PING WIDTH replaced it (above 0: ping-pong); kept so the saved sounds'
     * layout stays, and read only by project.c's sound revision 6 */
    [FX_DL_PING]  = { { "Ping", 1, 0, fx_onoff_names }, CV_SW, 0, 0.0f, 0.0f },
    /* X0X: the one-knob TAPE (ui.c R_TAPE), kept with the sound so the knob reads back where it was
     * left. It sets DlType and Wear, which are what the delay plays; it plays nothing itself. */
    [FX_DL_TAPE]  = { { "Tape", 127, 72, 0 }, CV_SW, 0, 0.0f, 0.0f },
    [FX_DL_WIDTH] = { { "Width", 127, 20, 0 }, CV_LIN, 0, 0.0f, 1.0f },  /* X0X: ping-pong, 0 = off */
};

int fxbus_nparams(void) { return FX_NPARAMS; }

const x0x_param_t *fxbus_param(int i)
{
    return i >= 0 && i < FX_NPARAMS ? &fx_p[i].ui : 0;
}

int fxbus_get(const fxbus_t *f, int i)
{
    return i >= 0 && i < FX_NPARAMS ? f->pots[i] : 0;
}

static void fx_retime(fxbus_t *f)
{
    int32_t i = f->dl_div;
    if (i < 0) i = 0;
    if (i > 12) i = 12;
    const float bpm = f->bpm > 20.0f ? f->bpm : 120.0f;
    float ms = fx_beats[i] * 60000.0f / bpm;
    const float max_ms = (float)(f->dlen - 256) / D9_SR * 1000.0f;
    while (ms > max_ms)                 /* longer than the line (1/2. under 90 BPM): half of it, */
        ms *= 0.5f;                     /* which is still on the beat; cutting it short is not */
    f->dl_time_ms = ms;
}

static void fx_comp_prep(fxbus_t *f)
{
    const float a = f->comp;
    const float ratio = 2.0f + 3.0f * a;
    f->c_thr = 10.0f - 18.0f * a;
    f->c_slope = 1.0f - 1.0f / ratio;
    f->c_makeup = a * 2.2f + a * a * 6.6f;
}

/* Set ping-pong's width, w from 0 (every echo centred) to 1. An echo goes to its own side at dl_wa and
 * to the other at dl_wb, with dl_wa^2 + dl_wb^2 = 1 so that it keeps its power as it moves to the
 * centre. At full width they are exactly 1 and 0, so the delay sounds as it did before WIDTH. */
static void fx_dl_width(fxbus_t *f, float w)
{
    f->dl_ping = w > 0.0f;                            /* 0: no ping-pong, the echoes centred as 9W9's */
    if (w >= 1.0f) {
        f->dl_wa = 1.0f;
        f->dl_wb = 0.0f;
    } else {
        w = w < 0.0f ? 0.0f : w;
        f->dl_wa = fm_sqrtf(0.5f + 0.5f * w);
        f->dl_wb = fm_sqrtf(0.5f - 0.5f * w);
    }
}

/* ReBorn-1: the reverb's low cut, a 4th-order Butterworth high-pass (24 dB/oct) as two biquads */
static void fx_rv_lowcut(fxbus_t *f, float hz)
{
    d9_biquad_set(&f->rv_hp, D9_HP, hz, 0.5411961f);
    d9_biquad_set(&f->rv_hp2, D9_HP, hz, 1.3065630f);
}

static void fx_apply(fxbus_t *f, int i, float v)
{
    switch (i) {
    case FX_VOLUME: f->volume = v; break;
    case FX_DIST: f->dist_mode = (int32_t)v; break;
    case FX_DRIVE: f->drive = v; break;
    case FX_COMP: f->comp = v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); fx_comp_prep(f); break;
    case FX_RV_DECAY:
    case FX_RV_TONE:                             /* (once it plays, fx_room_move goes there) */
        if (!f->seen)
            fx_room_set(f, f->pots[FX_RV_DECAY], f->pots[FX_RV_TONE]);
        break;
    case FX_RV_HPF: fx_rv_lowcut(f, v); break;
    case FX_RV_LEVEL: f->rv_level = v; break;
    case FX_DL_TIME: f->dl_div = (int32_t)v; fx_retime(f); break;
    case FX_DL_FDBK: f->dl_fdbk = v; break;
    case FX_DL_TONE: f->dl_tone = v; break;
    case FX_DL_LEVEL: f->dl_level = v; break;
    case FX_DL_HPF: d9_biquad_set(&f->dl_hp, D9_HP, v, 0.7071f); break;
    case FX_DL_TYPE: f->dl_type = (int32_t)v; break;
    case FX_DL_WEAR: f->wear = v; break;
    case FX_DL_WIDTH: fx_dl_width(f, v); break;
    default: break;
    }
    if (i == FX_DIST || i == FX_DRIVE)
        d9_shape_prep(&f->shape, f->drive, f->dist_mode - 1);
}

/* The knobs' groups: what each stage reads. A knob that moves is stored, and taken over by its stage when the next
 * stretch starts, which hears the old setting for one sample more (declick.h). */
#define FX_RV_KNOBS (1u << FX_RV_DECAY | 1u << FX_RV_TONE | 1u << FX_RV_HPF | 1u << FX_RV_LEVEL)
#define FX_TAIL_KNOBS (1u << FX_VOLUME | 1u << FX_DIST | 1u << FX_DRIVE | 1u << FX_COMP)
#define FX_ALL ((1u << FX_NPARAMS) - 1u)
#define FX_DL_KNOBS (FX_ALL & ~(FX_RV_KNOBS | FX_TAIL_KNOBS))
static void fx_take_over(fxbus_t *f, int i);
static void fx_sync(fxbus_t *f, uint32_t knobs)
{
    uint32_t m = f->dirty & knobs;
    if (!m)                                       /* (nothing written: both cores may be here) */
        return;
    f->dirty &= ~knobs;
    for (int i = 0; m; ++i, m >>= 1)
        if (m & 1u)
            fx_take_over(f, i);
}

/* the reverb and the delay are about to run on two cores: neither writes what the other reads */
void fxbus_part(fxbus_t *f)
{
    fx_sync(f, FX_RV_KNOBS);                      /* (all that fxbus_ret_room does with them) */
    f->dl_dirty |= f->dirty & FX_DL_KNOBS;
    f->dirty &= ~FX_DL_KNOBS;
}

void fxbus_set(fxbus_t *f, int i, int value)
{
    if (i < 0 || i >= FX_NPARAMS)
        return;
    const fx_pspec_t *s = &fx_p[i];
    if (value < 0) value = 0;
    if (value > s->ui.max) value = s->ui.max;
    f->pots[i] = (uint8_t)value;
    f->dirty |= 1u << i;
    if (!f->seen)
        fx_sync(f, FX_ALL);
}

static void fx_take_over(fxbus_t *f, int i)
{
    const fx_pspec_t *s = &fx_p[i];
    const int value = f->pots[i];
    float v;
    if (s->curve == CV_EXP)
        v = i == FX_RV_HPF && value == FX_RV_HPF_120 ? 120.0f : x0x_pot_exp[s->exp][value];
    else if (s->curve == CV_SW)
        v = (float)value;
    else
        v = s->lo + (s->hi - s->lo) * ((float)value / 127.0f);
    fx_apply(f, i, v);
}

void fxbus_set_bpm(fxbus_t *f, float bpm)
{
    if (bpm > 20.0f && bpm != f->bpm) {
        f->bpm = bpm;
        fx_retime(f);
    }
}

void fxbus_init(fxbus_t *f, int16_t *dly_buf, int dly_len)
{
    uint8_t *p = (uint8_t *)f;
    for (unsigned i = 0; i < sizeof(*f); ++i)
        p[i] = 0;
    pi32_clear(dly_buf, (uint32_t)dly_len * 2u);
    f->dbuf = dly_buf;
    f->dlen = dly_len;

    f->rv_level = 0.8f;
    f->rv_cur = -1.0f;
    fx_rv_lowcut(f, 120.0f);
    fx_room_reset(f);

    f->dl_div = 7;
    f->bpm = 120.0f;
    f->dl_fdbk = 0.35f; f->dl_tone = 0.4f; f->dl_level = 0.8f;
    fx_retime(f);
    f->dcur = f->dl_time_ms * 0.001f * D9_SR;
    d9_biquad_set(&f->dl_hp, D9_HP, 150.0f, 0.7071f);
    f->dl_quiet = dly_len;
    f->dl_type = 0;
    f->wear = 64.0f / 127.0f;
    fx_dl_width(f, 20.0f / 127.0f);

    f->comp = 0.0f;
    f->drive = 2.0f;
    f->dist_mode = 0;
    f->volume = 0.35f;
    d9_shape_prep(&f->shape, f->drive, -1);
    fx_comp_prep(f);
    f->c_drel = d9_exp_small(-1.0f / (0.035f * D9_SR));
    f->c_atk = d9_exp_small(-1.0f / (0.003f * D9_SR));
    f->c_rel = d9_exp_small(-1.0f / (0.120f * D9_SR));

    for (int i = 0; i < FX_NPARAMS; ++i)
        f->pots[i] = fx_p[i].ui.def;
    fx_room_set(f, f->pots[FX_RV_DECAY], f->pots[FX_RV_TONE]);
}

/* ReBorn-1: the delay's line moves (the shared FX memory gave it a new slice): clear it, start over,
 * and refit the time to the new length. Cuts the tail, as changing a slot's effect does. */
void fxbus_set_delay_mem(fxbus_t *f, int16_t *dly_buf, int dly_len)
{
    pi32_clear(dly_buf, (uint32_t)dly_len * 2u);
    f->dbuf = dly_buf;
    f->dlen = dly_len;
    f->w = 0;
    f->dl_quiet = dly_len;
    fx_retime(f);
    if (f->dcur > (float)(dly_len - 256))
        f->dcur = f->dl_time_ms * 0.001f * D9_SR;
}

/* ===================================================================== */
/* Delay (er99_dly_tick), adds its return into out                        */
/* ===================================================================== */
static inline float fx_psin(uint32_t ph)                 /* parabolic sine of a turn */
{
    const float x = (float)(int32_t)ph * (1.0f / 2147483648.0f);
    return 4.0f * x * (1.0f - fm_fabsf(x));
}

/* ===================================================================== */
/* ROOM (X0X): diffusers into an 8-line feedback delay network            */
/* ===================================================================== */
/* The design, its storage format and its measured costs: docs/plans/2026-10-15-room-reverb.md. */

/* The lines' lengths (fxbus.h). Primes, so no two lines have a resonance in common below the sample
 * rate, spread over about an octave (25.5 .. 50.9 ms); the shortest is just above the shortest comb
 * of the former CLASSIC reverb (9W9's), so the room sounds the same size. All are equal modulo 16, so
 * every line's read starts at the same place in a block (fx_rm_fetch_all).
 *
 * Their order, and the input's signs (fx_rm_net), decide which lines the mix adds and subtracts at
 * each stage, and so how echoes that took different paths of about the same length add up. That sets
 * how regularly the early tail beats on a held partial; this order beats less than the lengths in
 * rising order, and won a blind test against them on toms, 303 and crashes. */
static const int32_t fx_rm_len[FX_RM_N] = { FX_RM_L0, FX_RM_L1, FX_RM_L2, FX_RM_L3,
                                            FX_RM_L4, FX_RM_L5, FX_RM_L6, FX_RM_L7 };
_Static_assert(FX_RM_L0 <= FX_RM_LMAX && FX_RM_L1 <= FX_RM_LMAX && FX_RM_L2 <= FX_RM_LMAX &&
               FX_RM_L3 <= FX_RM_LMAX && FX_RM_L4 <= FX_RM_LMAX && FX_RM_L5 <= FX_RM_LMAX &&
               FX_RM_L7 <= FX_RM_LMAX, "FX_RM_LMAX: the longest line (FX_RM_QUIET)");
/* The input diffusers (fxbus.h): allpasses in series, which fill in the first 100 ms. */
static const int32_t fx_rm_dif_len[4] = { FX_RM_D0, FX_RM_D1, FX_RM_D2, FX_RM_D3 };
static const float fx_rm_dif_gain[4] = { FX_RM_G0, FX_RM_G1, FX_RM_G2, FX_RM_G3 };
#define FX_RM_DSCALE 2048.0f                /* the diffusers' int16 units: 1.0 is 2048 */
/* Emphasis around the lines' storage: the network's input is pre-emphasized after the diffusers,
 * x - FX_RM_EMPH x[-1], and its outputs are de-emphasized, y + FX_RM_EMPH y[-1]. The network is linear,
 * so the two cancel, except on the lines' rounding noise, which only the de-emphasis filters: the
 * noise moves down in frequency, away from the top of low tails, where it is heard as fizz (on toms at
 * the default low cut, about 4 dB less at 4 to 12 kHz), and rises below. */
#define FX_RM_EMPH 0.8f
/* A block quieter than this is stored as silence: -120 dB at the outputs, since the pre-emphasis scales
 * the lines' low frequencies, where a tail ends, by 1 - FX_RM_EMPH. */
#define FX_RM_TINY (1e-6f * (1.0f - FX_RM_EMPH))

static inline fx_room_t *fx_rm(fxbus_t *f) { return &f->room; }

/* Return 2^e as a float (e within the normal range). */
static inline float fx_pow2i(int32_t e)
{
    fm_bits_t b;
    b.u = (uint32_t)(127 + e) << 23;
    return b.f;
}
/* 1.5 2^k. Adding it to a small x leaves x / 2^(k - 23), rounded to nearest, in the sum's low bits
 * (fx_rm_commit's rounding). */
#define FX_MAGIC_BITS(k) (((uint32_t)(127 + (k)) << 23) | 0x400000u)

/* Quantize line j's finished block (stage[j]) into the line's ring, at its write block, as 8-bit
 * block-float. Choose the step, 2^e / 128, so the block's peak is under 127.5 steps; round each
 * sample to the nearest step; store the 16 mantissas and e. Store a block whose peak is below
 * FX_RM_TINY as zeros. Return whether the stored block is nonzero. */
D9_INLINE int fx_rm_commit(fx_room_t *rm, int j)
{
    const float *v = rm->stage[j];
    const int32_t blk = rm->base[j] + rm->wblk[j];
    int8_t *m = rm->man + blk * FX_RM_BLK;

    /* Find the peak: the largest of the samples' bits with the sign cleared (non-negative floats
     * order as their bits do), as four running maxima so the compares don't wait on each other. */
    uint32_t p0 = 0, p1 = 0, p2 = 0, p3 = 0;
    D9_UNROLL_ALL
    for (int k = 0; k < FX_RM_BLK; k += 4) {
        fm_bits_t c0, c1, c2, c3;
        c0.f = v[k]; c1.f = v[k + 1]; c2.f = v[k + 2]; c3.f = v[k + 3];
        c0.u &= 0x7FFFFFFFu; c1.u &= 0x7FFFFFFFu; c2.u &= 0x7FFFFFFFu; c3.u &= 0x7FFFFFFFu;
        p0 = c0.u > p0 ? c0.u : p0;
        p1 = c1.u > p1 ? c1.u : p1;
        p2 = c2.u > p2 ? c2.u : p2;
        p3 = c3.u > p3 ? c3.u : p3;
    }
    p0 = p1 > p0 ? p1 : p0;
    p2 = p3 > p2 ? p3 : p2;
    const uint32_t peak = p2 > p0 ? p2 : p0;

    const fm_bits_t tiny = { .f = FX_RM_TINY };
    if (D9_UNLIKELY(peak < tiny.u)) {         /* (rare: keep the usual case's path straight) */
        for (int k = 0; k < FX_RM_BLK; ++k)
            m[k] = 0;
        rm->exp[blk] = 0;
        return 0;
    }
    /* Take e from the peak's exponent field: 2^(e-1) <= peak < 2^e puts the peak at 64 .. 128 steps.
     * A peak of 127.5 steps or more would round to 128, so it takes the next e: that is a mantissa
     * field of 0x7F0000 or more (127.5 / 64 = 1 + 0x7F0000 / 2^23), which the added 2^16 carries into
     * the exponent field. */
    const int32_t e = (int32_t)((peak + (1u << 16)) >> 23) - 126;
    /* Round to the nearest step: the last mantissa bit of 1.5 2^(e+16) is worth one step, so the
     * low byte of v[k] + magic is the rounded mantissa. */
    const fm_bits_t magic = { .u = FX_MAGIC_BITS(e + 16) };
    D9_UNROLL_ALL
    for (int k = 0; k < FX_RM_BLK; ++k) {
        fm_bits_t q;
        q.f = v[k] + magic.f;
        m[k] = (int8_t)(uint8_t)q.u;
    }
    rm->exp[blk] = (int8_t)e;
    return 1;
}

/* Decode samples [from, to) of block blk into dst (from < to), each mantissa times the block's step
 * times c (the line's damper input gain, folded into the step once a block rather than applied per
 * sample). from and to are constants wherever this is used, so the loop unrolls completely. Each
 * mantissa is loaded a sample ahead of its use, which lets the compiler pair each conversion with
 * the store before it (fewer cycles on the device; the same values). */
D9_INLINE void fx_rm_unpack(const fx_room_t *rm, int32_t blk, int32_t from, int32_t to, float c, float *dst)
{
    const int8_t *m = rm->man + blk * FX_RM_BLK;
    const float step = fx_pow2i(rm->exp[blk] - 7) * c;           /* 2^e / 128, times c */
    int32_t mk = m[from];
    D9_UNROLL_ALL
    for (int32_t k = from; k < to - 1; ++k) {
        const int32_t next = m[k + 1];
        *dst++ = (float)mk * step;
        mk = next;
    }
    *dst = (float)mk * step;
}

/* Decode line j's next 16 reads into read[j]. A line writes one sample and reads one each sample, the
 * read L behind the write. When a block of writes begins, with L = 16 (nblk - 1) + 16 - off, the read
 * is at offset off of the block about to be written: that block still holds the samples written
 * nblk blocks before, and must be read before its commit. The 16 reads take the rest of it and the
 * start of the next block, the oldest. */
D9_INLINE void fx_rm_fetch(fx_room_t *rm, int j, int32_t off)
{
    const int32_t nblk = rm->nblk[j];
    int32_t b = rm->wblk[j];
    fx_rm_unpack(rm, rm->base[j] + b, off, FX_RM_BLK, rm->c[j], rm->read[j]);
    if (++b == nblk)
        b = 0;
    fx_rm_unpack(rm, rm->base[j] + b, 0, off, rm->c[j], rm->read[j] + FX_RM_BLK - off);
}

/* Fetch the next 16 reads of all eight lines. Every length is the same modulo 16 (checked here), so
 * off is one constant for all of them: the two decodes are straight code, and the loop over the lines
 * is kept rolled so that one copy of that code serves all eight. */
#define FX_RM_OFF(l) ((FX_RM_BLK - (l) % FX_RM_BLK) % FX_RM_BLK)
_Static_assert(FX_RM_OFF(FX_RM_L1) == FX_RM_OFF(FX_RM_L0) && FX_RM_OFF(FX_RM_L2) == FX_RM_OFF(FX_RM_L0) &&
               FX_RM_OFF(FX_RM_L3) == FX_RM_OFF(FX_RM_L0) && FX_RM_OFF(FX_RM_L4) == FX_RM_OFF(FX_RM_L0) &&
               FX_RM_OFF(FX_RM_L5) == FX_RM_OFF(FX_RM_L0) && FX_RM_OFF(FX_RM_L6) == FX_RM_OFF(FX_RM_L0) &&
               FX_RM_OFF(FX_RM_L7) == FX_RM_OFF(FX_RM_L0), "ROOM's lengths: all the same modulo 16");
_Static_assert(FX_RM_OFF(FX_RM_L0) != 0,
               "ROOM's lengths: not a multiple of 16 (fx_rm_unpack needs from < to)");
D9_NOINLINE void fx_rm_fetch_all(fx_room_t *rm)
{
#ifdef __PI32V2__
    /* The same in one go: read[] is one row after the other, and each sample is stored a turn late (the first store is the
     * last of stage[], stored as it is) */
    const int off = FX_RM_OFF(FX_RM_L0);
    float *d = &rm->read[0][0] - 1, o = *d, t;
    const uint16_t *at = rm->base;
    const float *c = rm->c;
    D9_NO_UNROLL
    for (int j = 0; j < FX_RM_N; ++j, ++at) {
        const int32_t base = at[0], w = at[2 * FX_RM_N];        /* (base[j], wblk[j]) */
        int32_t blk = base + w, n = FX_RM_BLK - off;
        const float g = *c++;
        const int8_t *m = rm->man + blk * FX_RM_BLK + off;
        float k = fx_pow2i(rm->exp[blk] - 7) * g;
        int32_t v = *m++;
        PI32_BYTES(n, m, v, t, o, d, k);
        blk = w + 1 == at[FX_RM_N] ? base : blk + 1;            /* (nblk[j]) */
        m = rm->man + blk * FX_RM_BLK;
        k = fx_pow2i(rm->exp[blk] - 7) * g;
        n = off;
        v = *m++;
        PI32_BYTES(n, m, v, t, o, d, k);
    }
    *d = o;
#else
    D9_NO_UNROLL
    for (int j = 0; j < FX_RM_N; ++j)
        fx_rm_fetch(rm, j, FX_RM_OFF(FX_RM_L0));
#endif
}

/* Commit all eight lines' finished blocks, and move each line's write on a block. Return whether any
 * block was nonzero. */
D9_NOINLINE int fx_rm_commit_all(fx_room_t *rm, const float (*v)[FX_RM_BLK])
{
    int heard = 0;
#ifdef __PI32V2__
    /* fx_rm_commit for each line, one after the other in memory: x is always the next sample */
    const uint32_t *pv = (const uint32_t *)v[0];
    uint16_t *at = rm->base;
    const uint32_t sign = 0x7FFFFFFFu;
    D9_NO_UNROLL
    for (int j = 0; j < FX_RM_N; ++j, ++at) {
        const int32_t w = at[2 * FX_RM_N], blk = at[0] + w;     /* (wblk[j], base[j]) */
        int8_t *m = rm->man + blk * FX_RM_BLK;
        int32_t e = 0;
        uint32_t peak = 0, x, t;
        int n = FX_RM_BLK;
        const uint32_t *p = pv;
        x = *p++;
        PI32_PEAK(n, p, x, t, peak, sign);
        const fm_bits_t tiny = { .f = FX_RM_TINY };
        fm_bits_t magic = { .u = 0x7F000000u };                 /* (its low byte, and that of any sample this small plus it: 0) */
        if (peak >= tiny.u) {
            e = (int32_t)((peak + (1u << 16)) >> 23) - 126;
            magic.u = FX_MAGIC_BITS(e + 16);
            heard = 1;
        }
        n = FX_RM_BLK;
        x = *pv++;
        PI32_LOW8(n, pv, x, t, m, magic.f);
        --pv;
        rm->exp[blk] = (int8_t)e;
        at[2 * FX_RM_N] = (uint16_t)(w + 1 == at[FX_RM_N] ? 0 : w + 1);
    }
#else
    (void)v;                                                    /* (stage) */
    for (int j = 0; j < FX_RM_N; ++j) {
        heard |= fx_rm_commit(rm, j);
        if (++rm->wblk[j] == rm->nblk[j])
            rm->wblk[j] = 0;
    }
#endif
    return heard;
}

/* Set each line's loop gain and damper for the decay times t_dc (at DC) and t_ny (at Nyquist), in
 * seconds, and the outputs' filter.
 *
 * A line of length L has loop gain g = 10^(-3 L / t_dc), so every line decays at t_dc at DC. Its
 * damper (one-pole) then sets one more frequency. A reference line of the lines' mean length has its
 * damper set by t_ny at Nyquist; each line's damper matches the reference's decay at 3 kHz instead
 * (its response there relative to DC: the reference's to the power L / L_ref). Matched at Nyquist,
 * lines of different lengths drift apart in between when t_dc / t_ny is large (by up to 2.3x at the
 * longest, darkest setting), and the network's modes on the slowest lines ring on; matched at 3 kHz,
 * they keep within 1.15x below 5 kHz. */
#define FX_RM_LREF \
    ((float)(FX_RM_L0 + FX_RM_L1 + FX_RM_L2 + FX_RM_L3 + FX_RM_L4 + FX_RM_L5 + FX_RM_L6 + FX_RM_L7) / FX_RM_N)
#define FX_RM_COS_M 0.9100351f                                         /* cos(2 pi 3000 / 44100) */
static void fx_room_times(fx_room_t *rm, float t_dc, float t_ny)
{
    /* the reference's damper, and its response at 3 kHz relative to DC, squared, as log2 */
    const float sref = FX_RM_LREF * (1.0f / D9_SR);
    const float gn = fm_minf(1.0f, fm_exp2f(-9.9657843f * sref / t_ny               /* 3 log2(10) */
                                            + 9.9657843f * sref / t_dc));
    const float ar = (1.0f - gn) / (1.0f + gn);
    const float lq2 = fm_log2f((1.0f - ar) * (1.0f - ar) / (1.0f - 2.0f * ar * FX_RM_COS_M + ar * ar));
    float g_sum = 0.0f, a_sum = 0.0f;
    for (int j = 0; j < FX_RM_N; ++j) {
        const float sec = (float)fx_rm_len[j] * (1.0f / D9_SR);
        const float g = fm_exp2f(-9.9657843f * sec / t_dc);
        /* the pole a whose response at 3 kHz relative to DC, squared, is r: (1 - a)^2 = r (1 - 2 a cos + a^2),
         * the smaller root, in the form that stays exact as r -> 1 (no damping: a = 0) */
        const float r = fm_exp2f(lq2 * (float)fx_rm_len[j] * (1.0f / FX_RM_LREF));
        const float qa = 1.0f - r, qb = 1.0f - r * FX_RM_COS_M;
        rm->a[j] = qa / (qb + fm_sqrtf(qb * qb - qa * qa));
        rm->c[j] = g * 0.35355339f * (1.0f - rm->a[j]);              /* with the mix's 1/sqrt(8) */
        g_sum += g;
        a_sum += rm->a[j];
    }
    /* The outputs are sums of the damped lines (fx_rm_net), so they carry the dampers and the loop
     * gain. Undo the lines' mean damper on them (y = s - tap_a s[-1]), and their mean loop gain and
     * the mix's 1/sqrt(8) (tap_k), so that they sound like the lines themselves (within a fraction of
     * a dB in every band). */
    rm->tap_a = a_sum * 0.125f;
    rm->tap_k = 22.627417f / (g_sum * (1.0f - rm->tap_a));          /* sqrt 8 / (mean g (1 - tap_a)) */
}

/* Set ROOM's decay and output gain from RvDec and RvTone. The knobs map to the decay times t_dc and
 * t_ny, and to the output gain out_gain, by polynomials fitted to the decay as heard of the former
 * CLASSIC reverb (9W9's) and to its loudness over the knobs' range, so that settings carry over (the
 * design doc has the method). */
static void fx_room_coeffs(fxbus_t *f)
{
    const float x = (float)f->rv_now[0] * (1.0f / 127.0f);
    const float y = (float)f->rv_now[1] * (1.0f / 127.0f);
    const float t_dc = fm_expf(-1.7984f + x * (1.1228f + x * (-0.6857f + x * 2.1048f)) + 0.0597f * y);
    const float t_ny = fm_minf(t_dc, fm_expf(-2.0520f - 0.6055f * x - 0.1850f * y + 1.2173f * x * y
                                             + 0.2419f * y * y + 0.5170f * x * x));
    fx_room_t *const rm = fx_rm(f);
    fx_room_times(rm, t_dc, t_ny);
    rm->out_gain = 1.8963f + 0.3712f * x + 0.1889f * y;
}

static void fx_room_set(fxbus_t *f, int decay, int tone)
{
    f->rv_now[0] = (uint8_t)decay;
    f->rv_now[1] = (uint8_t)tone;
    fx_room_coeffs(f);
}
/* DECAY and TONE go to where they are set RV_STRIDE detents a stretch: in one jump (over USB, a lock) the dampers and
 * the outputs' filter changed under a loud tail, which was heard as a click */
#define RV_STRIDE 2
static int fx_toward(int from, int to)
{
    return to > from + RV_STRIDE ? from + RV_STRIDE : to < from - RV_STRIDE ? from - RV_STRIDE : to;
}
static void fx_room_move(fxbus_t *f)
{
    const int d = f->pots[FX_RV_DECAY], t = f->pots[FX_RV_TONE];
    if (f->rv_now[0] != d || f->rv_now[1] != t)
        fx_room_set(f, fx_toward(f->rv_now[0], d), fx_toward(f->rv_now[1], t));
}

/* Set ROOM's state as at power-on, in a cleared struct: lay out the rings, and start each line's read
 * L samples behind its write. */
static void fx_room_reset(fxbus_t *f)
{
    fx_room_t *rm = fx_rm(f);
    int32_t base = 0;
    for (int j = 0; j < FX_RM_N; ++j) {
        const int32_t len = fx_rm_len[j];
        rm->base[j] = (uint16_t)base;
        rm->nblk[j] = (uint16_t)FX_RM_NB(len);
        rm->wblk[j] = 0;
        base += FX_RM_NB(len);
    }
    rm->pos = 0;
    rm->quiet = FX_RM_QUIET;
}

/* Run the dampers of lines j .. j + 3 over samples [pos, pos + m) of the block, then the first two
 * stages of the mix over their outputs, into stage[j .. j + 3].
 *
 * Each damper is a one-pole lowpass, z = a z + in. Its input gain (the loop gain, the mix's 1/sqrt(8)
 * and 1 - a) is already in the reads (fx_rm_unpack's c), so a multiply and an add remain per sample.
 *
 * The mix is an 8-point Walsh-Hadamard transform: three stages of sums and differences. The first two
 * combine lines only within a group of four, so they are done here, while the four dampers' outputs
 * are in registers; fx_rm_net does the third. The lines go in two groups of four because all eight in
 * one loop run out of registers. */
D9_INLINE void fx_rm_damp4(fx_room_t *rm, int j, int32_t pos, int m)
{
    const float *r0 = &rm->read[j][pos], *r1 = &rm->read[j + 1][pos], *r2 = &rm->read[j + 2][pos],
                *r3 = &rm->read[j + 3][pos];
    float *s0 = &rm->stage[j][pos], *s1 = &rm->stage[j + 1][pos], *s2 = &rm->stage[j + 2][pos],
          *s3 = &rm->stage[j + 3][pos];
    const float a0 = rm->a[j], a1 = rm->a[j + 1], a2 = rm->a[j + 2], a3 = rm->a[j + 3];
    float z0 = rm->lp[j], z1 = rm->lp[j + 1], z2 = rm->lp[j + 2], z3 = rm->lp[j + 3];
    for (int t = 0; t < m; ++t) {
        z0 = a0 * z0 + r0[t];
        z1 = a1 * z1 + r1[t];
        z2 = a2 * z2 + r2[t];
        z3 = a3 * z3 + r3[t];
        const float p0 = z0 + z1, p1 = z0 - z1, p2 = z2 + z3, p3 = z2 - z3;
        s0[t] = p0 + p2;
        s1[t] = p1 + p3;
        s2[t] = p0 - p2;
        s3[t] = p1 - p3;
    }
    rm->lp[j] = z0; rm->lp[j + 1] = z1; rm->lp[j + 2] = z2; rm->lp[j + 3] = z3;
}

/* Run the network over samples [pos, pos + m) of the block: the dampers and the mix, with the input
 * xin (scaled already) added to each line at its sign, into stage; and add the outputs, times lvl, into out and out_r.
 * Nothing here reads what it writes: a line's reads were written at least 16 samples before. */
D9_INLINE void fx_rm_net(fx_room_t *rm, const float *xin, int32_t pos, int m, float *out, float *out_r,
                         float lvl)
{
    const float tap_a = rm->tap_a;
    float zl = rm->tap_zl, zr = rm->tap_zr, el = rm->emph_l, er = rm->emph_r;
    fx_rm_damp4(rm, 0, pos, m);
    fx_rm_damp4(rm, 4, pos, m);
    for (int t = 0; t < m; ++t) {
        /* sample t of the eight lines, one block apart in stage */
        float *col = &rm->stage[0][pos + t];
        const float b0 = col[0], b1 = col[FX_RM_BLK], b2 = col[2 * FX_RM_BLK], b3 = col[3 * FX_RM_BLK];
        const float b4 = col[4 * FX_RM_BLK], b5 = col[5 * FX_RM_BLK];
        const float b6 = col[6 * FX_RM_BLK], b7 = col[7 * FX_RM_BLK];

        /* Do the mix's last stage, and add the input at each line's sign (+ + - + + - - +). */
        const float x = xin[t];
        col[0] = (b0 + b4) + x;
        col[FX_RM_BLK] = (b1 + b5) + x;
        col[2 * FX_RM_BLK] = (b2 + b6) - x;
        col[3 * FX_RM_BLK] = (b3 + b7) + x;
        col[4 * FX_RM_BLK] = (b0 - b4) + x;
        col[5 * FX_RM_BLK] = (b1 - b5) - x;
        col[6 * FX_RM_BLK] = (b2 - b6) - x;
        col[7 * FX_RM_BLK] = (b3 - b7) + x;

        /* Add the outputs: two of the mix's rows, before the input is added. L is row 1
         * (+ - + - + - + -), b1 + b5; R is row 6 (+ + - - - - + +), b2 - b6. Each has the lines' mean
         * damper undone (fx_room_times), then is de-emphasized (FX_RM_EMPH). */
        const float sl = b1 + b5, sr = b2 - b6;
        el = (sl - tap_a * zl) + FX_RM_EMPH * el;
        er = (sr - tap_a * zr) + FX_RM_EMPH * er;
        out[t] += el * lvl;
        out_r[t] += er * lvl;
        zl = sl;
        zr = sr;
    }
    rm->tap_zl = zl;
    rm->tap_zr = zr;
    rm->emph_l = el;
    rm->emph_r = er;
}

/* Run fx_rm_net over a whole block, or over part of one. Each is its own function so that the compiler
 * keeps more of it in registers; the whole-block one has its counts as constants. */
D9_NOINLINE void fx_rm_net_blk(fx_room_t *rm, const float *xin, float *out, float *out_r, float lvl)
{
#ifdef __PI32V2__
    /* fx_rm_net's sums in passes that fit the registers, in place in read[] (which is over after the dampers), so that is where
     * fx_rm_commit_all finds the block. A store that comes a sample late begins one place before its line: it stores what was
     * there, or that is put back. */
    float tap[2][FX_RM_BLK];
    float (*const l)[FX_RM_BLK] = rm->read;
    D9_NO_UNROLL
    for (int j = 0; j < FX_RM_N; j += 2) {
        float *A = l[j], *B = l[j + 1] - 1, a = A[0], b = B[1], d = B[0], s, z0 = rm->lp[j], z1 = rm->lp[j + 1];
        const float c0 = rm->a[j], c1 = rm->a[j + 1];
        D9_NO_UNROLL
        for (int i = 0; i < FX_RM_BLK / 4; ++i)
            PI32_DAMP2X4(A, B, a, b, s, d, z0, z1, c0, c1);
        *B = d;
        rm->lp[j] = z0; rm->lp[j + 1] = z1;
    }
    {                                                           /* the lines 0, 2, 4, 6 */
        float *S = l[0], *D = l[4] - 1, *Q = l[2] - 1, *T = l[6], *R = tap[1], u = l[0][0], v = l[2][0], y = *D, x = 0.0f,
              b0, b2 = 0.0f, b4, b6 = 0.0f;
        const float *X = xin;
        const float q = *Q;
        PI32_MIX4X16(PI32_MIX4_EVEN, S, D, Q, T, R, X, u, v, y, x, b0, b2, b4, b6);
        *D = y;
        *Q = (b2 + b6) - x;
        l[1][FX_RM_BLK - 1] = q;
    }
    {                                                           /* 1, 3, 5, 7 */
        float *S = l[3], *D = l[7] - 1, *Q = l[5] - 1, *T = l[1], *R = tap[0], u = l[1][0], v = l[3][0], y = *D, x = 0.0f,
              b0, b2 = 0.0f, b4, b6 = 0.0f;
        const float *X = xin;
        const float q = *Q;
        PI32_MIX4X16(PI32_MIX4_ODD, S, D, Q, T, R, X, u, v, y, x, b0, b2, b4, b6);
        *D = y;
        *Q = (b2 - b6) - x;
        l[4][FX_RM_BLK - 1] = q;
    }
    const float ta = rm->tap_a, em = FX_RM_EMPH;
    D9_NO_UNROLL
    for (int j = 0; j < 2; ++j) {                               /* the outputs */
        const float *R = tap[j];
        float *O = j ? out_r : out, *z = &rm->tap_zl + j, *ez = &rm->emph_l + j;
        float s = *R++, u = *O, t, e = (s - ta * *z) + em * *ez;
        D9_NO_UNROLL
        for (int i = 0; i < FX_RM_BLK / 3; ++i)
            PI32_OUT3(R, O, s, u, e, t, ta, em, lvl);
        *O = u + e * lvl;
        *z = s; *ez = e;
    }
#else
    fx_rm_net(rm, xin, 0, FX_RM_BLK, out, out_r, lvl);
#endif
}
D9_NOINLINE void fx_rm_net_part(fx_room_t *rm, const float *xin, int32_t pos, int m, float *out, float *out_r,
                                float lvl)
{
    fx_rm_net(rm, xin, pos, m, out, out_r, lvl);
}

/* Run one diffuser, an allpass, on one sample x, and return its output:
 * bo = buf[p]; v = x + g bo; buf[p] = v; return bo - g v.
 * buf is int16, in the diffusers' units; *pp is the place p in buf[0 .. len), moved on by one. */
D9_INLINE float fx_rm_ap(int16_t **pp, int16_t *buf, int32_t len, float g, float x)
{
    int16_t *const p = *pp;
    const float bo = (float)*p;
    const float v = x + g * bo;
    int32_t q = (int32_t)v;                                     /* toward zero: nothing small circulates */
    q = q < -32767 ? -32767 : q;
    q = q > 32767 ? 32767 : q;
    *p = (int16_t)q;
    *pp = p + 1 == buf + len ? buf : p + 1;                     /* wrap by a select, not a branch */
    return bo - g * v;
}

/* Add ROOM's return for in[0 .. n) into out and out_r (ROOM is always stereo: fxbus_process gives it a
 * right side to discard, so that the network has no test per sample). Work in chunks that end at the
 * lines' block boundaries, each phase over a whole chunk before the next (fewer values live at once:
 * the FPU's registers are the integer ones):
 *   - at the start of a block, fetch the lines' next 16 reads;
 *   - high-pass and diffuse the input;
 *   - run the network;
 *   - when the block is full, commit it to the rings.
 * The high-pass and the diffusers are written out here rather than as inline helpers: as helpers, the
 * same code compiled (device clang) to 5 to 17 more instructions here, with more spills. */
#ifdef __PI32V2__
/* The four diffusers over x[0 .. n), two at a time (fx_rm_ap). x[-1] is stored as it is, x[n] read. */
D9_NOINLINE void fx_rm_dif4(fx_room_t *rm, float *x, int n)
{
    const int32_t lo = -32767, hi = 32767;
    int16_t *buf = rm->dif;
    D9_NO_UNROLL
    for (int j = 0; j < 4; j += 2) {
        const float g = fx_rm_dif_gain[j];                      /* (two in a row share it) */
        const int32_t l0 = fx_rm_dif_len[j], l1 = fx_rm_dif_len[j + 1];
        float *X = x - 1;
        float o = X[0], in = x[0], c, d, t, v;
        int i0 = rm->dif_pos[j], i1 = rm->dif_pos[j + 1];
        for (int k = n; k > 0;) {
            int m = l0 - i0;                                    /* up to where a line begins again */
            m = l1 - i1 < m ? l1 - i1 : m;
            m = k < m ? k : m;
            k -= m;
            int16_t *p0 = buf + i0, *p1 = buf + l0 + i1 - 1;
            i0 += m; i1 += m;
            int32_t h = *p0, q = *p1;
            if (m & 1)
                PI32_AP2(X, in, o, p0, p1, h, q, c, d, t, v, g, lo, hi);
            for (m >>= 1; m > 0; --m) {
                PI32_AP2(X, in, o, p0, p1, h, q, c, d, t, v, g, lo, hi);
                PI32_AP2(X, in, o, p0, p1, h, q, c, d, t, v, g, lo, hi);
            }
            *p1 = (int16_t)q;
            i0 = i0 == l0 ? 0 : i0;
            i1 = i1 == l1 ? 0 : i1;
        }
        *X = o;
        rm->dif_pos[j] = (int16_t)i0; rm->dif_pos[j + 1] = (int16_t)i1;
        buf += l0 + l1;
    }
}
#endif
static float fx_room_gain(const fxbus_t *f)
{
    return f->rv_level * f->room.out_gain * 0.35355339f * f->room.tap_k;   /* 1/sqrt(8): the taps' sum */
}
static void fx_room(fxbus_t *f, const float *in, float *out, float *out_r, int n, const float lvl)
{
    fx_room_t *const rm = fx_rm(f);
    int late = 0;
    if (!f->rvp.on)
        f->rvp.idle = rm->quiet >= FX_RM_QUIET;
    f->rvp.on = f->rvp.more;
    if (f->rvp.idle) {
        int any = 0;
        for (int i = 0; i < n; ++i)
            any |= in[i] != 0.0f;
        if (!any) {                         /* silent in, silent lines: 0 out */
            f->rvp.skip = f->rvp.more ? f->rvp.skip + n : 0;
            return;
        }
        f->rvp.idle = 0;                    /* what was silent so far in this stretch, now. It gives zeros: they go where this */
        late = f->rvp.skip;                 /* piece begins, as whoever mixes has the pieces before it already */
        in -= late;
        n += late;
        f->rvp.skip = 0;
    }
    int32_t pos = rm->pos, quiet = rm->quiet;

    for (int i0 = 0; i0 < n;) {
        DSP_POLL();
        const int to = i0 < late ? late - i0 < n - late ? late : i0 + n - late : n;
        const int m = to - i0 < FX_RM_BLK - pos ? to - i0 : FX_RM_BLK - pos, o0 = i0 < late ? 0 : i0 - late;
#ifdef __PI32V2__
        float xb[2 * FX_RM_BLK + 1], *const xin = (float *)(((uintptr_t)xb + 67) & ~(uintptr_t)63);    /* (PI32_MIX4X16; one place before and after: fx_rm_dif4) */
#else
        float xin[FX_RM_BLK];
#endif

        if (pos == 0)
            fx_rm_fetch_all(rm);

        /* High-pass the input into xin, in the diffusers' units (d9_biquad_tick, with its state held
         * in registers). */
        {
            d9_biquad_t *h = &f->rv_hp;
            const float b0 = h->b0 * FX_RM_DSCALE, b1 = h->b1 * FX_RM_DSCALE, b2 = h->b2 * FX_RM_DSCALE;
            const float a1 = h->a1, a2 = h->a2;
            float x1 = h->x1, x2 = h->x2, y1 = h->y1 * FX_RM_DSCALE, y2 = h->y2 * FX_RM_DSCALE;
            D9_UNROLL(4)
            for (int t = 0; t < m; ++t) {
                const float x = in[i0 + t], y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
                x2 = x1; x1 = x;
                y2 = y1; y1 = y;
                xin[t] = y;
            }
            h->x1 = x1; h->x2 = x2; h->y1 = y1 * (1.0f / FX_RM_DSCALE); h->y2 = y2 * (1.0f / FX_RM_DSCALE);
        }
        {                                   /* its second half, in place, in the diffusers' units */
            d9_biquad_t *h = &f->rv_hp2;
            const float b0 = h->b0, b1 = h->b1, b2 = h->b2, a1 = h->a1, a2 = h->a2;
            float x1 = h->x1, x2 = h->x2, y1 = h->y1, y2 = h->y2;
            D9_UNROLL(4)
            for (int t = 0; t < m; ++t) {
                const float x = xin[t], y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
                x2 = x1; x1 = x;
                y2 = y1; y1 = y;
                xin[t] = y;
            }
            h->x1 = x1; h->x2 = x2; h->y1 = y1; h->y2 = y2;
        }

        /* Run the four input diffusers in series, in place, then pre-emphasize (FX_RM_EMPH). All four
         * run on a sample before the next sample, so that it stays in a register between them. */
#ifdef __PI32V2__
        {
            xin[-1] = 0.0f;
            fx_rm_dif4(rm, xin, m);
            const float *X = xin;
            float *S = xin - 1, x = *X++, t = FX_RM_EMPH * rm->emph_x, d, y = 0.0f;
            const float e = FX_RM_EMPH, k = 0.35355339f / FX_RM_DSCALE;
            int n1 = m;
            rm->emph_x = xin[m - 1];
            PI32_EMPH(n1, X, S, x, t, d, y, e, k);
            *S = y;
        }
#else
        {
            int16_t *const d0 = rm->dif, *const d1 = d0 + fx_rm_dif_len[0], *const d2 = d1 + fx_rm_dif_len[1],
                    *const d3 = d2 + fx_rm_dif_len[2];
            int16_t *p0 = d0 + rm->dif_pos[0], *p1 = d1 + rm->dif_pos[1], *p2 = d2 + rm->dif_pos[2],
                    *p3 = d3 + rm->dif_pos[3];
            float xp = rm->emph_x;
            for (int t = 0; t < m; ++t) {
                float x = xin[t];
                x = fx_rm_ap(&p0, d0, fx_rm_dif_len[0], fx_rm_dif_gain[0], x);
                x = fx_rm_ap(&p1, d1, fx_rm_dif_len[1], fx_rm_dif_gain[1], x);
                x = fx_rm_ap(&p2, d2, fx_rm_dif_len[2], fx_rm_dif_gain[2], x);
                x = fx_rm_ap(&p3, d3, fx_rm_dif_len[3], fx_rm_dif_gain[3], x);
                xin[t] = (x - FX_RM_EMPH * xp) * (0.35355339f / FX_RM_DSCALE);
                xp = x;
            }
            rm->emph_x = xp;
            rm->dif_pos[0] = (int16_t)(p0 - d0); rm->dif_pos[1] = (int16_t)(p1 - d1);
            rm->dif_pos[2] = (int16_t)(p2 - d2); rm->dif_pos[3] = (int16_t)(p3 - d3);
        }
#endif

        const float (*blk)[FX_RM_BLK] = rm->stage;
        if (pos == 0 && m == FX_RM_BLK) {
            fx_rm_net_blk(rm, xin, out + o0, out_r + o0, lvl);
#ifdef __PI32V2__
            blk = rm->read;
#endif
        } else
            fx_rm_net_part(rm, xin, pos, m, out + o0, out_r + o0, lvl);
        pos += m;
        i0 += m;

        if (pos == FX_RM_BLK) {
            pos = 0;
            quiet = fx_rm_commit_all(rm, blk) ? 0 : quiet + 1;   /* (the input is in the blocks: fx_rm_net) */
            if (quiet == FX_RM_QUIET) {     /* idle from here: clear the dampers, taps, emphasis, diffusers */
                for (int j = 0; j < FX_RM_N; ++j)
                    rm->lp[j] = 0.0f;
                rm->tap_zl = rm->tap_zr = rm->emph_x = rm->emph_l = rm->emph_r = 0.0f;
                for (int k = 0; k < FX_RM_DIF_TOTAL; ++k)
                    rm->dif[k] = 0;
            }
        }
    }
    rm->pos = (uint8_t)pos;
    rm->quiet = quiet;
}

/* y[i] = the line at m d[i] samples behind w + i, interpolated */
D9_NOINLINE void dl_read(const int16_t *buf, int32_t len, int32_t w, const float *d, float m, float *y, int n)
{
    const float flen = (float)len;
    const float *const end = d + n;
    const int32_t last = len - 1;
    do {
        float rp = (float)w - m * *d++;
        if (rp < 0.0f)
            {
                if (D9_UNLIKELY(rp < -4.0f * flen))             /* (a place that never was: this ends all the same) */
                    rp = 0.0f;
                do rp += flen; while (D9_UNLIKELY(rp < 0.0f));
            }
        int32_t i = FM_IDX((int32_t)rp, 0x7FFFFFFF);
        const float fr = rp - (float)i;
        const int16_t *p = buf + i;
        int32_t s0, s1;
        if (D9_UNLIKELY(i >= last)) {                           /* the line's end: its beginning follows */
            s0 = i > last ? buf[0] : *p;
            s1 = buf[i > last];
        } else
            s0 = p[0], s1 = p[1];
        const float b0 = (float)s0 * (1.0f / 2048.0f), b1 = (float)s1 * (1.0f / 2048.0f);
        *y++ = b0 + (b1 - b0) * fr;
        ++w;
        w = w >= len ? 0 : w;
    } while (d != end);
}
/* o[] += y[] g */
D9_NOINLINE void dl_out(float *o, const float *y, float g, int n)
{
    D9_UNROLL(4)
    for (int i = 0; i < n; ++i)
        o[i] += y[i] * g;
}
#define DL_CHUNK 32

/* out_r 0: 9W9's mono delay. Else both sides get the echo, or with PING the left reads at the time and
 * the right at twice it, the loop fed from the right: echoes alternate L R L R, one time apart, as far
 * apart as the width puts them (fx_dl_width). The line holds both, so PING needs twice the time
 * to fit (a 2 s line: 1 s); past that it plays centred. */
static void fx_delay(fxbus_t *f, const float *in, float *out, float *out_r, int n)
{
    const float target = f->dl_time_ms * 0.001f * D9_SR;
    const int32_t len = f->dlen;
    const int tape = f->dl_type == 1;
    int first = !f->dlp.on, late = 0;
    if (first)
        f->dlp.idle = f->dl_quiet >= len;
    f->dlp.on = f->dlp.more;
    if (f->dlp.idle) {
        int any = 0;
        for (int i = 0; i < n; ++i)
            any |= in[i] != 0.0f;
        if (!any && f->dlp.more) {
            f->dlp.skip += n;
            return;
        }
        late = f->dlp.skip;                 /* what was silent so far in this stretch, now (as in fx_room) */
        in -= late;
        n += late;
        f->dlp.skip = 0;
        f->dlp.idle = 0;
        first = 1;
        if (!any) {
            /* the line is all zeros: nothing to read, but time moves on */
            f->w = (f->w + n) % len;
            /* the time slew, sample by sample as 9W9 runs it: in float it stalls
             * ~1 sample short of the target (the step rounds away), and that
             * stalled value is where 9W9's echoes land. It stops at once
             * when it has stalled, so an idle line costs nothing. */
            {
                float dc = f->dcur;
                for (int i = 0; i < n; ++i) {
                    const float nd = dc + (target - dc) * 0.0008f;
                    if (nd == dc)
                        break;
                    dc = nd;
                }
                f->dcur = dc;
            }
            f->wow_ph += d9_inc(0.5f) * (uint32_t)n;
            f->flut_ph += d9_inc(6.1f) * (uint32_t)n;
            return;
        }
    }
    int16_t *buf = f->dbuf;
    const float flen = (float)len;
    if (first)
        f->dlp.held = out_r && f->dl_ping && 2.0f * fm_maxf(f->dcur, target) + 4.0f < flen;
    const int ping = f->dlp.held;
    const float lvl = f->dl_level;
    /* each side's share of its own tap (y on the left, y2 on the right), and with PING narrowed, of the
     * other's: without PING, or at full width, the delay plays as it did before the width */
    const float la = ping ? lvl * f->dl_wa : lvl, lb = ping ? lvl * f->dl_wb : 0.0f;
    /* TAPE: wow (0.5 Hz) and flutter (6.1 Hz) on the read, a darker loop,
     * saturation and a 30 Hz DC block inside it, feedback up to 1.15 */
    const float wear = f->wear;
    const float depth = 0.1f + 1.9f * wear;                      /* x nominal; 1 at wear ~0.5 */
    const float wow_a = 1.5f * D9_MS * depth, flut_a = 0.15f * D9_MS * depth;
    const float fdbk = tape ? f->dl_fdbk * (1.15f / 0.85f) : f->dl_fdbk;
    const float tc = tape ? (0.06f + f->dl_tone * 0.6f) * (0.6f - 0.3f * wear) : 0.06f + f->dl_tone * 0.6f;
    int32_t quiet = f->dl_quiet;
    int32_t w = f->w;
    float dcur = f->dcur, lp = f->lp;

    /* In passes over chunks shorter than the echo, so that nothing is read that the chunk itself writes: each pass keeps
     * its values in registers (one loop for everything spilled them on every sample) */
    for (int i0 = 0, m; i0 < n; i0 += m) {
        float x[DL_CHUNK], d[DL_CHUNK], y[DL_CHUNK], yr[DL_CHUNK];
        const float *y2 = y;
        DSP_POLL();
        const int32_t room = (int32_t)(fm_minf(dcur, target) - (tape ? wow_a + flut_a : 0.0f)) - 2;
        const int to = i0 < late ? late - i0 < n - late ? late : i0 + n - late : n, o0 = i0 < late ? 0 : i0 - late;
        m = to - i0 < DL_CHUNK ? to - i0 : DL_CHUNK;
        m = m > room ? (room < 1 ? 1 : room) : m;
        {
            d9_biquad_t *const h = &f->dl_hp;
            const float b0 = h->b0, b1 = h->b1, b2 = h->b2, a1 = h->a1, a2 = h->a2;
            float x1 = h->x1, x2 = h->x2, y1 = h->y1, y2_ = h->y2;
            D9_UNROLL(4)
            for (int i = 0; i < m; ++i) {
                const float v = in[i0 + i], u = b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2_;
                x2 = x1; x1 = v;
                y2_ = y1; y1 = u;
                x[i] = u;
            }
            h->x1 = x1; h->x2 = x2; h->y1 = y1; h->y2 = y2_;
        }
        D9_UNROLL(4)
        for (int i = 0; i < m; ++i)
            d[i] = dcur += (target - dcur) * 0.0008f;
        if (tape) {
            const uint32_t wow_i = d9_inc(0.5f), flut_i = d9_inc(6.1f);
            uint32_t wp = f->wow_ph, fp = f->flut_ph;
            for (int i = 0; i < m; ++i) {
                wp += wow_i;
                fp += flut_i;
                d[i] = d[i] + wow_a * fx_psin(wp) + flut_a * fx_psin(fp);
            }
            f->wow_ph = wp;
            f->flut_ph = fp;
        }
        dl_read(buf, len, w, d, 1.0f, y, m);
        if (ping) {
            dl_read(buf, len, w, d, 2.0f, yr, m);
            y2 = yr;
        }
        if (tape) {
            const float g = 1.0f + 1.5f * wear, inv_g = 1.0f / g;
            float hp = f->tape_hp;
            for (int i = 0; i < m; ++i) {
                lp += (y2[i] * fdbk - lp) * tc;
                if (fm_fabsf(lp) < 1e-20f) lp = 0.0f;
                float s = d9_tanh(lp * g) * inv_g;               /* tape saturation holds the loop */
                hp += (s - hp) * 0.0042725f;                      /* 30 Hz: no DC latch-up past unity */
                x[i] += s - hp;
            }
            f->tape_hp = hp;
        } else {
            for (int i = 0; i < m; ++i) {
                lp += (y2[i] * fdbk - lp) * tc;
                if (fm_fabsf(lp) < 1e-20f) lp = 0.0f;
                x[i] += lp;
            }
        }
        for (int i = 0; i < m; ++i) {
            int32_t k = (int32_t)(x[i] * 2048.0f);               /* 12-bit, toward zero */
            k = k > 32767 ? 32767 : k;
            k = k < -32767 ? -32767 : k;
            buf[w] = (int16_t)k;
            if (D9_UNLIKELY(++w >= len)) w = 0;
            quiet = (k == 0 && in[i0 + i] == 0.0f) ? quiet + 1 : 0;
        }
        dl_out(out + o0, y, la, m);
        if (out_r)
            dl_out(out_r + o0, y2, la, m);
        if (lb != 0.0f) {
            dl_out(out + o0, y2, lb, m);
            dl_out(out_r + o0, y, lb, m);
        }
    }
    if (tape && !f->dlp.more)
        f->tape_hp = fm_flush(f->tape_hp);
    f->w = w;
    f->dcur = dcur;
    f->lp = lp;
    f->dl_quiet = quiet;
}
X0X_RAM_CALL(fx_room);
X0X_RAM_CALL(fx_delay);

/* what DIST's curve makes of silence, to be taken away: three of them are off by a few millionths there, and a compressor
 * on the mix would lift that until a stop never got quiet. (The crusher holds samples: it has none.) */
static float fx_shape_zero(fxbus_t *f)
{
    return f->shape.type == 6 ? 0.0f : d9_shape(&f->shape, 0.0f, f->crush_st);
}

/* ===================================================================== */
/* Master: distortion, glue (master_glue), volume                         */
/* ===================================================================== */
void fxbus_process(fxbus_t *f, const float *dry, const float *rev, const float *dly, float *out, int n)
{
    if (n > 256)
        n = 256;
    float discard[256];                           /* ROOM's right side, unused in mono */
    for (int i = 0; i < n; ++i) {
        out[i] = dry[i];
        discard[i] = 0.0f;
    }
    fx_sync(f, FX_ALL);
    fx_room_move(f);
    fx_room_ram(f, rev, out, discard, n, fx_room_gain(f));
    fx_delay_ram(f, dly, out, 0, n);

    if (f->dist_mode >= 1) {
        const float k = f->drive, z = fx_shape_zero(f);
        for (int i = 0; i < n; ++i)
            out[i] = (d9_shape(&f->shape, out[i] * k, f->crush_st) - z) * 0.7f;
    }
    if (f->comp > 0.001f) {
        const float thr = f->c_thr, slope = f->c_slope, makeup = f->c_makeup;
        const float drel = f->c_drel, atk = f->c_atk, rel = f->c_rel;
        float det = f->comp_det, env = f->comp_env_db;
        for (int i = 0; i < n; ++i) {
            const float in = out[i];
            const float mag = fm_fabsf(in);
            det = mag > det ? mag : det * drel;
            const float in_db = det > 1e-9f ? 6.0205999f * fm_log2f(det) : -120.0f;
            const float over = in_db - thr;
            float gr = 0.0f;
            if (over >= 3.0f)
                gr = -over * slope;
            else if (over > -3.0f) {
                const float t = over + 3.0f;
                gr = -(t * t) * (1.0f / 12.0f) * slope;
            }
            env = gr + (env - gr) * (gr < env ? atk : rel);
            out[i] = in * fm_db2lin(env + makeup);
        }
        f->comp_det = det;
        f->comp_env_db = env;
    }
    const float vol = f->volume;
    for (int i = 0; i < n; ++i)
        out[i] *= vol;
}

/* X0X stereo: 9W9's chain on L and R. The distortion runs on each side; the glue compressor reads
 * the louder side and moves both together, so the image holds */
static void fxbus_tail(fxbus_t *f, float *out_l, float *out_r, int n);
static void fxbus_tail_rest(fxbus_t *f, float *out_l, float *out_r, int n);

void fxbus_process_st(fxbus_t *f, const float *dry_l, const float *dry_r, const float *rev, const float *dly,
                      float *out_l, float *out_r, int n)
{
    if (n > 256)
        n = 256;
    for (int i = 0; i < n; ++i) {
        out_l[i] = dry_l[i];
        out_r[i] = dry_r[i];
    }
    fx_sync(f, FX_ALL);
    fx_room_move(f);
    fx_room_ram(f, rev, out_l, out_r, n, fx_room_gain(f));
    fx_delay_ram(f, dly, out_l, out_r, n);
    fxbus_tail(f, out_l, out_r, n);
}

/* the same, and the reverb and delay returns on their own in ret_l / ret_r (ReBorn-1: the FX pair
 * of the USB multi-out, before the bus's distortion, compressor and volume) */
void fxbus_process_st_ret(fxbus_t *f, const float *dry_l, const float *dry_r, const float *rev, const float *dly,
                          float *out_l, float *out_r, float *ret_l, float *ret_r, int n)
{
    if (n > 256)
        n = 256;
    for (int i = 0; i < n; ++i)
        ret_l[i] = ret_r[i] = 0.0f;
    fx_sync(f, FX_ALL);
    fx_room_move(f);
    fx_room_ram(f, rev, ret_l, ret_r, n, fx_room_gain(f));
    fx_delay_ram(f, dly, ret_l, ret_r, n);
    for (int i = 0; i < n; ++i) {
        out_l[i] = dry_l[i] + ret_l[i];
        out_r[i] = dry_r[i] + ret_r[i];
    }
    fxbus_tail(f, out_l, out_r, n);
}

/* ReBorn-1's return strips: the reverb's and the delay's returns apart (each into a zeroed pair), and
 * the master section after the mix (X0X's drive, comp, volume) on its own. fxbus_process_st_ret is
 * fxbus_ret_room, fxbus_ret_delay, out = dry + (room + delay), fxbus_tail_st. */
void fxbus_ret_room(fxbus_t *f, const float *rev, float *l, float *r, int n) { fxbus_ret_room_on(f, rev, l, r, n, 0); }
void fxbus_ret_room_on(fxbus_t *f, const float *rev, float *l, float *r, int n, int more)
{
    if (n > 256)
        n = 256;
    pi32_zero(l, n);
    pi32_zero(r, n);
    const int first = !f->rvp.on;
    if (first) {
        fx_sync(f, FX_RV_KNOBS);
        fx_room_move(f);
        if (!f->seen)
            f->seen = 1;
    }
    f->rvp.more = more;
    const float t = fx_room_gain(f);
    float g = f->rv_cur < 0.0f ? t : f->rv_cur;
    if (first)
        f->rvp.held = g != t;
    if (!f->rvp.held)
        fx_room_ram(f, rev, l, r, n, t);
    else {                                        /* DECAY, TONE or LEVEL moved: the gain glides, ~5 ms */
        fx_room_ram(f, rev, l, r, n, 1.0f);
        for (int i = 0; i < n; ++i) {
            g += (t - g) * 0.0045f;
            l[i] *= g;
            r[i] *= g;
        }
        if (!more && fm_fabsf(t - g) < 1e-5f * t + 1e-9f)
            g = t;
    }
    f->rv_cur = g;
}

void fxbus_ret_delay(fxbus_t *f, const float *dly, float *l, float *r, int n) { fxbus_ret_delay_on(f, dly, l, r, n, 0); }
void fxbus_ret_delay_on(fxbus_t *f, const float *dly, float *l, float *r, int n, int more)
{
    if (n > 256)
        n = 256;
    pi32_zero(l, n);
    pi32_zero(r, n);
    f->dlp.more = more;
    fxbus_ret_delay_add(f, dly, l, r, n);
    f->dlp.more = 0;
}

/* the delay's knobs and state, as fx_delay leaves them after one sample with the old setting; run again from here it
 * writes the same place in the line */
typedef struct { d9_biquad_t hp; int32_t w, quiet; float dcur, lp, tape_hp; uint32_t wow, flut; } fx_dl_state_t;

void fxbus_ret_delay_add(fxbus_t *f, const float *dly, float *l, float *r, int n)
{
    if (n > 256)
        n = 256;
    if (n <= 0)
        return;
    const int more = f->dlp.more;
    if (!f->dlp.on && ((f->dirty & FX_DL_KNOBS) || f->dl_dirty)) {
        const fx_dl_state_t s = {f->dl_hp, f->w, f->dl_quiet, f->dcur, f->lp, f->tape_hp, f->wow_ph, f->flut_ph};
        const float l0 = l[0], r0 = r[0];
        float a = 0.0f, b = 0.0f;
        f->dlp.more = 0;
        fx_delay_ram(f, dly, &a, &b, 1);
        f->dlp.more = more;
        f->dl_hp = s.hp;
        f->w = s.w; f->dl_quiet = s.quiet; f->dcur = s.dcur; f->lp = s.lp; f->tape_hp = s.tape_hp;
        f->wow_ph = s.wow; f->flut_ph = s.flut;
        fx_sync(f, FX_DL_KNOBS);
        for (uint32_t i = 0, m = f->dl_dirty; m; ++i, m >>= 1)
            if (m & 1u)
                fx_take_over(f, (int)i);
        f->dl_dirty = 0;
        fx_delay_ram(f, dly, l, r, n);
        dck_hit(&f->ddck[0], a, l[0] - l0);
        dck_hit(&f->ddck[1], b, r[0] - r0);
    } else
        fx_delay_ram(f, dly, l, r, n);
    if (!f->seen)
        f->seen = 1;
    dck_run_on(&f->ddck[0], l, n, more);
    dck_run_on(&f->ddck[1], r, n, more);
}

void fxbus_tail_st(fxbus_t *f, float *out_l, float *out_r, int n, int dist_done, int more)
{
    if (n > 256)
        n = 256;
    if (n <= 0)
        return;
    if (dist_done < 2 && (f->dirty & FX_TAIL_KNOBS)) {   /* (2: a knob that moved since waits for the next block) */
        const float env = f->comp_env_db, det = f->comp_det;
        const float c[4] = {f->crush_st[0], f->crush_st[1], f->crush_str[0], f->crush_str[1]};
        float a = out_l[0], b = out_r[0];
        fxbus_tail(f, &a, &b, 1);
        f->comp_env_db = env; f->comp_det = det;
        f->crush_st[0] = c[0]; f->crush_st[1] = c[1]; f->crush_str[0] = c[2]; f->crush_str[1] = c[3];
        fx_sync(f, FX_TAIL_KNOBS);
        fxbus_tail(f, out_l, out_r, n);
        dck_hit(&f->tdck[0], a, out_l[0]);
        dck_hit(&f->tdck[1], b, out_r[0]);
    } else if (dist_done)
        fxbus_tail_rest(f, out_l, out_r, n);
    else
        fxbus_tail(f, out_l, out_r, n);
    if (!f->seen)                                /* (the delay may be reading it, on the other core) */
        f->seen = 1;
    dck_run_on(&f->tdck[0], out_l, n, more);
    dck_run_on(&f->tdck[1], out_r, n, more);
}

/* the distortion on one side */
static void fxbus_dist(fxbus_t *f, float *o, int n, float *st)
{
    if (f->dist_mode >= 1) {
        const float z = fx_shape_zero(f);
        d9_shape_run(&f->shape, o, n, f->drive, z != 0.0f ? 1.0f : 0.7f, st);
        if (z != 0.0f)
            for (int i = 0; i < n; ++i)
                o[i] = (o[i] - z) * 0.7f;
    }
}
/* the same before fxbus_tail_st, by whichever core has that side: 1 = done, and fxbus_tail_st must hear of it. Not while a knob
 * waits to be taken over (both sides get the same answer: only fxbus_tail_st takes it) */
int fxbus_tail_ready(const fxbus_t *f) { return !(f->dirty & FX_TAIL_KNOBS); }
int fxbus_dist_early(fxbus_t *f, int side, float *o, int n)
{
    if (n <= 0 || ((f->dirty & FX_TAIL_KNOBS) && !(side & 2)))      /* (side + 2: a piece of what is already under way) */
        return 0;
    fxbus_dist(f, o, n, side & 1 ? f->crush_str : f->crush_st);
    return 1;
}

static void fxbus_tail(fxbus_t *f, float *out_l, float *out_r, int n)
{
    fxbus_dist(f, out_l, n, f->crush_st);
    fxbus_dist(f, out_r, n, f->crush_str);
    fxbus_tail_rest(f, out_l, out_r, n);
}
static void fxbus_tail_rest(fxbus_t *f, float *out_l, float *out_r, int n)
{
    if (f->comp > 0.001f) {
        const float thr = f->c_thr, slope = f->c_slope, makeup = f->c_makeup;
        const float drel = f->c_drel, atk = f->c_atk, rel = f->c_rel;
        float det = f->comp_det, env = f->comp_env_db;
        int n0 = n;
        /* in passes, each with all it needs in registers; under the knee no logarithm is needed to know it is under */
        const float rest = 0.999f * fm_db2lin(thr - 3.0f);
        float *l = out_l, *r = out_r, t[65];
        while (n0 > 0) {
            const int m = n0 < 64 ? n0 : 64;
            float top;
            det = pi32_fxdet(t, l, r, m, det, drel, &top);
            if (top >= rest) {
                pi32_fxlog2(t, t, m);
                for (int i = 0; i < m; ++i) {
                    const float over = 6.0205999f * t[i] - thr;
                    float gr = 0.0f;
                    if (over >= 3.0f)
                        gr = -over * slope;
                    else if (over > -3.0f) {
                        const float u = over + 3.0f;
                        gr = -(u * u) * (1.0f / 12.0f) * slope;
                    }
                    env = gr + (env - gr) * (gr < env ? atk : rel);
                    t[i] = (env + makeup) * 0.166096405f;
                }
            } else                                        /* gr = 0 */
                for (int i = 0; i < m; ++i) {
                    env = env * rel;
                    t[i] = (env + makeup) * 0.166096405f;
                }
            pi32_fxgain(l, r, t, m, f->volume);
            l += m;
            r += m;
            n0 -= m;
        }
        f->comp_det = det;
        f->comp_env_db = env;
        return;                                       /* (the volume is in the last pass) */
    }
    const float vol = f->volume;
    pi32_mulk(out_l, vol, n);
    pi32_mulk(out_r, vol, n);
}
