/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X audio engine; see engine.h. */
#include <stddef.h>
#include "engine.h"
#include "plat.h"
#include "../seq/arp.h"
#include "../seq/tb3po.h"
#include "../dsp/drum909.h"
#include "../dsp/drum808.h"
#include "../dsp/bass303.h"
#include "../dsp/rb303.h"
#include "../dsp/fxbus.h"
#include "../dsp/master.h"
#include "../dsp/fxmem.h"
#include "../dsp/mixer.h"
#include "../dsp/db10.h"
#include "../dsp/fxslot.h"
#include "../dsp/fxins.h"
#include "../dsp/fastmath.h"
#include "../../hal/pi32_clear.h"
#include "../../hal/pi32_mix.h"

#define POOL X0X_POOL
X0X_RAM_CALL(rb303_render);
/* a block runs nearly everything here once, and the instruction cache holds 32 KB: what several parts use stays one copy */
#define NOINL __attribute__((noinline))

/* time per stage of the render, in plat_cycles() units (the CPU's cycles, or the 24 MHz timer):
 * running totals (wrapping; the PERF screen takes differences) and the frames rendered. */
volatile uint32_t eng_prof[ENG_PROF_N], eng_prof_frames;
#define PROF_T(v) uint32_t v = plat_cycles()
#define PROF_ADD(k, t0) (eng_prof[k] += plat_cycles() - (t0))

/* ---------------------------------------------------------------- state --- */
seq_t seq;
volatile uint8_t eng_step[NTRACKS];
volatile uint16_t eng_peak[NPARTS];
volatile uint8_t eng_hit[NKIT][NDRUM];
int16_t eng_scope[SCOPE_N];
volatile uint32_t eng_scope_w;
int16_t *volatile eng_hist;
volatile uint32_t eng_hist_w;

static drum909_t d909 POOL;
static drum808_t d808 POOL;
static bass303_t b303[NBASS] POOL;
/* the 303s' models (BASS_MODEL): RB-1, ReBirth's 303 (dsp/rb303.c, openrb-338's port), whose
 * Volume and Drive are b303's (bass303_post); or X0X, b303 alone (Open303 and its extras) */
static rb303_t rb[NBASS];
static uint8_t bass_model[NBASS];
static uint8_t bass_hush[NBASS];         /* muted: what sounds fades out (bass_render), until it is let back or a note is played */
static uint8_t bass_cut[NBASS];          /* its model has changed: what played ends in bass_render */
/* RB-1's level into bass303_post: its RMS at Volume 96 as the X0X model's (an open note, default
 * knobs, 0.35 against 0.186 of the raw voice; tools/voicebench measures both) */
#define RB_UNIT 1.9f
static const char *const MODEL_NAMES[] = {"RB-1", "RB-2"};
static const x0x_param_t MODEL_P = {"Model", 1, BASS_RB, MODEL_NAMES};
typedef char bass_model_index_ok[BASS_MODEL == BASS303_NPARAMS ? 1 : -1];
/* the pots RB-1 has, by bass303's index (-1: X0X only; Volume, Drive and DrvTyp: bass303_post) */
static const int8_t RB_KNOB[BASS303_NPARAMS] = {RB303_CUTOFF, RB303_RESO, RB303_ENVMOD, RB303_DECAY,
                                                RB303_ACCENT, RB303_WAVE, RB303_TUNE, -1, -1, -1, RB303_SLIDE, RB303_ACCDEC};

/* a note in a 303 part, by its model; slide: the step before slides into this one */
static uint32_t trig_n;                        /* notes and hits so far (stop_tick) */
static uint8_t stop_was, stop_held;            /* it was playing; the compressors hold */
static volatile uint32_t quiet_n = 1u << 30;   /* samples silent so far (power-on: nothing has sounded) */
/* a 303's step velocity is a level after the voice: from
 * silence it is there at once, else it glides in half a millisecond (no click from the note before, no loud start of a
 * soft one). 1 with no velocity set, and then the sound is untouched. Set between two renders, by the audio
 * interrupt; the renderer alone moves vel_g */
#define VEL_GLIDE 0.044338f                                 /* 1 - exp(-1 / (0.5 ms * 44.1 kHz)) */
static int bass_idle[NBASS];                                /* nothing sounded in the last render */
static float vel_g[NBASS] = {1.0f, 1.0f}, vel_t[NBASS] = {1.0f, 1.0f};
static float vel_gain(int vel) { return vel ? (float)vel * (1.0f / (float)VEL_PLAIN) : 1.0f; }
NOINL static void vel_apply(int k, float *o, uint32_t n)
{
    float g = vel_g[k], t = vel_t[k];
    if (g == 1.0f && t == 1.0f)
        return;
    g = pi32_mulg(o, g, t, VEL_GLIDE, (int)n);
    vel_g[k] = fm_fabsf(t - g) < 1e-4f ? t : g;
}
static void vel_set(int k, int vel)
{
    vel_t[k] = vel_gain(vel);
    if (bass_idle[k])
        vel_g[k] = vel_t[k];
}
/* An event inside a block cuts the voices at its sample, but only once it does something to them: the first thing that starts, ends or
 * sets a sound (cut_here) plays what came before it. A step without a note, the clock, a playhead cut nothing: wait_n are the samples that
 * have gone by uncut. (A cut with 22 drums ringing makes a block up to 11 points dearer.) */
static uint32_t wait_n;
static void cut_now(void);
static inline void cut_here(void) { if (wait_n) cut_now(); }
static void bass_on(int k, int note, int acc, int sl)       /* acc: STEP_ON */
{
    cut_here();
    trig_n++;
    bass_hush[k] = 0;
    vel_set(k, STEP_VEL(acc));
    acc = STEP_FLAG(acc);
    if (bass_model[k] == BASS_RB)
        rb303_note_on_legato(&rb[k], note - 36, acc, sl);   /* (MIDI 36 is its C at the Tune's centre) */
    else
        bass303_note_on(&b303[k], note, acc, sl);
}
/* A note's end inside a block cuts the 303s alone, where they are played, on either core: bass_render ends it at this sample (+ 1,
 * counted as late.n; 0: nothing waits). It waits no longer than wait_n: whatever cuts plays it too */
static uint16_t bass_end[NBASS];
static uint32_t late_n(void);
static void bass_off(int k)
{
    if (wait_n && !bass_end[k]) {
        bass_end[k] = (uint16_t)(late_n() + wait_n + 1u);
        return;
    }
    cut_here();
    rb303_note_off(&rb[k]);
    bass303_note_off(&b303[k]);
}
static fxbus_t fx POOL;
static master_t mst;
/* ReBorn-1: X0X's 2-second delay line is now the shared FX memory (dsp/fxmem.h): every effect that
 * needs echo memory takes a slice, and the digital/tape delay plays in what is left. With no other
 * user (today) it has all of it, as before. */
#define FX_AREA_BYTES (88200u * 2u)
static int16_t fx_area[FX_AREA_BYTES / 2u] POOL;
static fxmem_t fxm;
static motion_t mot;
static const sound_t *mot_base_snd;    /* the knobs' own values (the project's mirror) */
static uint8_t mot_playing;
static volatile uint8_t mot_on = 1;
static uint8_t mot_was_on = 1;
void engine_motion_enable(int on) { mot_on = (uint8_t)(on != 0); }   /* the ISR releases the knobs */
static volatile uint8_t mot_release_req;
void engine_motion_reset(void) { mot_release_req = 1; }   /* lanes changed under it (undo): knobs back */

/* overload guard: past the CPU (a block over 92%, or 85% on average) the two 303s drop their
 * oversampling (~12% of the CPU: a little aliasing on bright notes) and the drum voices end at
 * -50 dB instead of -60 (~2%); after 3 s back under 65% both return. The platform reports each
 * block's load after rendering it (engine_load, same context as engine_render); the change is
 * made at the start of the next block. Off during the PERF test, which measures the full cost.
 * If that isn't enough (a block over 96%, or 90% on average), the drums' tails give way, a step a block:
 * a drum fades out once it is 34 dB under its own start, then 31, 28 .. 16. A step comes back every
 * half second under 80%. A shorter tail in a crowd is hard to hear; a late block is a click in everything. */
#define GUARD_ON_LAST 92u
#define GUARD_ON_AVG 85u
#define GUARD_OFF 65u
#define GUARD_CALM_FRAMES (3u * 44100u)
#define THIN_MAX 7u
#define THIN_LAST 96u
#define THIN_AVG 90u
#define THIN_OFF 80u
static uint8_t guard_on, guard_applied, guard_enabled = 1, thin_n;
static uint32_t thin_calm;
int engine_guard_thin(void) { return thin_n; }
static uint32_t guard_avg_q8, guard_calm;
volatile uint32_t eng_guard_count;
void engine_guard_enable(int on) { guard_enabled = (uint8_t)(on != 0); }
int engine_guard_active(void) { return guard_on; }
float engine_fx_dl_wb(void) { return fx.dl_wb; }
int engine_fx_dl_ping(void) { return fx.dl_ping; }
uint32_t engine_load_pct(void) { return guard_avg_q8 >> 8; }   /* the sound's share of the CPU, averaged */
void engine_load(uint32_t pct, uint32_t frames)
{
    guard_avg_q8 = (guard_avg_q8 * 15u + pct * 256u) / 16u;
    if (!guard_enabled) {
        guard_on = 0;
        guard_calm = 0;
    } else if (!guard_on) {
        if (pct > GUARD_ON_LAST || guard_avg_q8 > GUARD_ON_AVG * 256u) {
            guard_on = 1;
            guard_calm = 0;
            eng_guard_count++;
        }
    } else if (pct >= GUARD_OFF || guard_avg_q8 >= GUARD_OFF * 256u) {
        guard_calm = 0;
    } else if ((guard_calm += frames) >= GUARD_CALM_FRAMES) {
        guard_on = 0;
    }
    if (!guard_on) {
        thin_n = 0;
    } else if (pct > THIN_LAST || guard_avg_q8 > THIN_AVG * 256u) {
        thin_n += thin_n < THIN_MAX;
        thin_calm = 0;
    } else if (pct >= THIN_OFF || guard_avg_q8 >= THIN_OFF * 256u) {
        thin_calm = 0;
    } else if (thin_n && (thin_calm += frames) >= FS / 2u) {
        thin_calm = 0;
        thin_n--;
    }
}
static void guard_apply(void)
{
    static const float THIN[THIN_MAX + 1u] = {0.0f, 0.02f, 0.028f, 0.04f, 0.056f, 0.08f, 0.11f, 0.16f};
    int k;
    rbd_thin = THIN[thin_n];
    if (guard_on == guard_applied)
        return;
    guard_applied = guard_on;
    for (k = 0; k < NBASS; k++)
        bass303_set_lite(&b303[k], guard_on);
    rbd_quiet = guard_on ? 3.2e-3f : RBD_QUIET;
}

/* mixer: per part Level, Rev send, Dly send (a drum machine's add to its voices' own sends) */
static const x0x_param_t MIX_P[MX_DRIVE] = {{"LEVEL", 127, 100, 0}, {"REV", 127, 0, 0}, {"DLY", 127, 0, 0},
                                            {"PAN", 127, 64, 0}};
/* the channel strips (one per part) and the mix-bus compressor: their state lives in the shared FX
 * memory (fxmem slot FXM_MIXER), the pool has no room. Defaults pass every sample through unchanged. */
#define FXM_MIXER 0
typedef struct { float cur, tgt; } glide_t;   /* (a mix gain gliding: below) */
typedef struct {
    mx_strip_t s[NPARTS];
    mx_buscomp_t bus;
    fxslot_t slot[NSLOTS];
    float snd[NSLOTS][256];            /* sends C and D, this stretch */
    fxins_t ins[NPARTS + 2][NINS];     /* each strip's insert slots, the mix bus's, Bus B's */
    mx_strip_t ret[NRET];              /* the FX return strips A..D (T_FX voices 4..7) */
    mx_strip_t busb;                   /* Bus B's strip (T_FX voice 8) */
    glide_t rg[NRET][2];               /* a return's fader x pan, L and R */
    glide_t rs[NRET][NRET + 2];        /* its sends: to FX A..D (mono), to Bus B (L, R) */
    glide_t bg[2];                     /* Bus B's fader x pan */
    glide_t bsg[NPARTS][2];            /* each part's send to Bus B, L and R (post-fader) */
    float ret_snd[NRET][NRET + 1];     /* a return's send pots, 0..1 (A..D, Bus B) */
    float busb_snd[NPARTS];            /* each part's Bus B send pot, 0..1 */
    uint32_t busb_hold;                /* samples Bus B still runs after its last send went to 0 */
    float al[256], ar[256], dl[256], dr[256];   /* returns, this stretch */
    float bl[256], br[256];            /* Bus B, this stretch */
} mixer_mem_t;
static mixer_mem_t *mxm;
#define FXM_SLOT0 1                    /* fxmem: the slots' echo memory */
#define FXM_INS0 (FXM_SLOT0 + NSLOTS)  /* then the inserts' (CHORUS, FLANGE), strip by strip */
#define NINS_ALL ((NPARTS + 2) * NINS)
static float mix_snd[NSLOTS][NPARTS];
static void slots_plan(void);
static uint8_t mix_lpot[NPARTS] = {100, 100, 100, 100}, mix_mute[NPARTS];
static int8_t mix_fine[NPARTS];                /* LEVEL's tenths of a dB beside its pot (db10.h) */
/* the mxm->ins row of T_MIX's insert voice v: a part's, the mix bus's (NPARTS), Bus B's; -1: the free voice */
static int ins_strip(int v)
{
    return v >= MIX_INS_V && v < MIX_INS_V + NPARTS ? v - MIX_INS_V : v == MIX_BUSINS_V ? NPARTS : v == MIX_BUSB_INS_V ? NPARTS + 1 : -1;
}
static int strip_index(int i) { return i == MX_MUTE ? MXS_MUTE : i - MX_DRIVE; }   /* T_MIX's -> mixer.h's */
static const x0x_param_t SEND_P[NSLOTS] = {{"SEND C", 127, 0, 0}, {"SEND D", 127, 0, 0}};
static const x0x_param_t BUSB_P = {"BUS B", 127, 0, 0};
/* a return strip's sends: to the reverb, the delay, slots C and D, Bus B */
static const x0x_param_t RET_SND_P[NRET + 1] = {{"TO REV", 127, 0, 0}, {"TO DLY", 127, 0, 0}, {"TO C", 127, 0, 0},
                                                {"TO D", 127, 0, 0}, {"TO BUS B", 127, 0, 0}};
/* the order the returns run in: C, D, the delay, the reverb; one sends only to those after it */
static const uint8_t RET_POS[NRET] = {3, 2, 0, 1};
int engine_ret_sends_to(int from, int to)
{
    return from >= 0 && from < NRET && to >= 0 && to < NRET && RET_POS[to] > RET_POS[from];
}
static const char *const PART_NAMES[NPARTS] = {"909", "808", "303 A", "303 B"};
static float mix_level[NPARTS], mix_rev[NPARTS], mix_dly[NPARTS];
/* pan: a balance law. Centre is full level on both sides (a centred mix is the mono one exactly);
 * turning toward a side fades the other out along a quarter cosine, the near side stays at 1 */
static float mix_pl[NPARTS] = {1, 1, 1, 1}, mix_pr[NPARTS] = {1, 1, 1, 1};

/* ------------------------------------------------------- command queue --- */
/* uint32 commands, single producer (main loop) / single consumer (audio ISR):
 * type:4 | a:8 | b:8 | c:12 */
enum { C_PARAM_T0 = 0, C_DRUM = 8, C_BON, C_BOFF, C_NOP, C_ARP };
#define CQ 1024u
static uint32_t cq[CQ];
static volatile uint32_t cq_w, cq_r;

#ifdef X0X_STRESS
void stress_drop(void);
#endif
static void cq_put(uint32_t type, uint32_t a, uint32_t b, uint32_t c)
{
    uint32_t w = cq_w;
    if (w - cq_r >= CQ) {              /* full: drop (a param flood; the mirror still has it) */
#ifdef X0X_STRESS
        stress_drop();
#endif
        return;
    }
    cq[w % CQ] = (type << 28) | ((a & 0xFFu) << 20) | ((b & 0xFFu) << 12) | (c & 0xFFFu);
    __asm__ volatile("" ::: "memory");
    cq_w = w + 1;
}

/* ------------------------------------------------------------ params --- */
/* Return fxbus.h's parameter at T_FX's voice v, index i (engine.h), or -1 if there is none. */
static int fx_param_at(int v, int i)
{
    const int k = v * NPARAMS_MAX + i;
    return v >= 0 && i >= 0 && i < NPARAMS_MAX && k < fxbus_nparams() ? k : -1;
}

int engine_nvoices(int t)
{
    switch (t) {
    case T_909: return DR_NUM + 1;
    case T_808: return D8_NUM + 1;
    case T_303: return NBASS;
    case T_FX: return FX_BUSB_V + 1;                     /* fxbus.h's (2 voices), the send slots, returns, Bus B */
    case T_MIX: return MIX_BUSB_INS_V + 1;              /* the parts, their inserts, the mix bus's, Bus B's */
    case T_MST: return 2;                               /* the master; the mix-bus compressor */
    default: return 1;
    }
}

int engine_nparams(int t, int v)
{
    switch (t) {
    case T_909: return drum909_nparams(v);
    case T_808: return drum808_nparams(v);
    case T_303: return BASS303_NPARAMS + 1;             /* bass303's and the model */
    case T_FX: {
        const int n = fxbus_nparams() - v * NPARAMS_MAX;
        if (v >= FX_SLOT_V && v < FX_SLOT_V + NSLOTS)
            return fxslot_npots();
        if (v >= FX_RET_V && v < FX_RET_V + NRET)
            return RT_NPARAMS;
        if (v == FX_BUSB_V)
            return MXS_NPARAMS;
        return v < 0 || n < 0 ? 0 : n > NPARAMS_MAX ? NPARAMS_MAX : n;
    }
    case T_MIX: return ins_strip(v) >= 0 ? NINS * FXI_NPOTS : v < NPARTS ? MX_NPARAMS : 0;   /* two inserts' pots, or a part's */
    case T_MST: return v == MST_BUS ? mx_buscomp_nparams() : master_nparams();
    default: return 0;
    }
}

const x0x_param_t *engine_param(int t, int v, int i)
{
    switch (t) {
    case T_909: return drum909_param(v, i);
    case T_808: return drum808_param(v, i);
    case T_303: return i == BASS_MODEL ? &MODEL_P : bass303_param(i);
    case T_FX:
        if (v >= FX_SLOT_V && v < FX_SLOT_V + NSLOTS)
            return fxslot_param(mot_base_snd ? mot_base_snd->v[T_FX][v][FXS_MODEL] : 0, i);   /* (the project's model:
                                                              * the engine's own may still be on its way) */
        if ((v >= FX_RET_V && v < FX_RET_V + NRET) || v == FX_BUSB_V)
            return i >= 0 && i < MXS_NPARAMS ? mx_strip_param(i)
                   : (v != FX_BUSB_V && i >= RT_SND_A && i < RT_NPARAMS) ? &RET_SND_P[i - RT_SND_A] : 0;
        return fxbus_param(fx_param_at(v, i));
    case T_MIX:
        if (v >= MIX_INS_V)
            return (ins_strip(v) >= 0 && i >= 0 && i < NINS * FXI_NPOTS)
                       ? fxins_param(mot_base_snd ? mot_base_snd->v[T_MIX][v][i / FXI_NPOTS * FXI_NPOTS + FXI_MODEL] : 0, i % FXI_NPOTS)
                       : 0;
        if (v >= NPARTS)
            return 0;
        return (i >= 0 && i < MX_DRIVE) ? &MIX_P[i] : (i == MX_SND_C || i == MX_SND_D) ? &SEND_P[i - MX_SND_C] :
                       i == MX_BUSB ? &BUSB_P :
                       (i < MX_NPARAMS) ? mx_strip_param(strip_index(i)) : 0;
    case T_MST: return v == MST_BUS ? mx_buscomp_param(i) : master_param(i);
    default: return 0;
    }
}

static const char *const RET_NAMES[NRET] = {"REV RET", "DLY RET", "C RET", "D RET"};
static const char *const INS_NAMES[NPARTS] = {"909 INS", "808 INS", "303A INS", "303B INS"};
static const char *const N909[DR_NUM + 1] = {"BD", "SD", "LT", "MT", "HT", "RS", "CP", "CH", "OH", "CR", "RD", "KIT"};
static const char *const N808[D8_NUM + 1] = {"BD", "SD", "LT", "MT", "HT", "RS", "CP", "CB", "CY", "OH", "CH", "KIT"};

const char *engine_voice_name(int t, int v)
{
    switch (t) {
    case T_909: return (v >= 0 && v <= DR_NUM) ? N909[v] : "";
    case T_808: return (v >= 0 && v <= D8_NUM) ? N808[v] : "";
    case T_303: return v ? "303 B" : "303 A";
    case T_MIX: return (v >= 0 && v < NPARTS) ? PART_NAMES[v] : (v >= MIX_INS_V && v < MIX_INS_V + NPARTS) ? INS_NAMES[v - MIX_INS_V]
                       : v == MIX_BUSINS_V ? "BUS INS" : v == MIX_BUSB_INS_V ? "BUS B INS" : "";
    case T_FX: return v >= FX_RET_V && v < FX_RET_V + NRET ? RET_NAMES[v - FX_RET_V] : v == FX_BUSB_V ? "BUS B" : "FX";
    case T_MST: return "MASTER";
    default: return "";
    }
}

#ifdef X0X_STRESS
void stress_param(int t, int v, int i, int val);         /* tests/stress.c: what the engine was last told */
void stress_drop(void);
#endif
/* the dB values: the parts' LEVEL and EQ, the returns' and Bus B's fader and EQ, the master's three */
static int fine_slot(int t, int v, int i)
{
    int k = -1;
    if (t == T_MIX && v >= 0 && v < NPARTS)
        k = i == MX_LEVEL ? 0 : i == MX_LF ? 1 : i == MX_MF ? 2 : i == MX_HF ? 3 : -1;
    else if (t == T_FX && v >= FX_RET_V && v <= FX_BUSB_V) {
        k = i == MXS_FADER ? 0 : i == MXS_LF ? 1 : i == MXS_MF ? 2 : i == MXS_HF ? 3 : -1;
        v += MIX_SLOTS - FX_RET_V;
    } else if (t == T_MST && v == 0) {
        k = i == MST_THRESH ? 0 : i == MST_MAKEUP ? 1 : i == MST_PUMP ? 2 : -1;
        v = 2 * MIX_SLOTS;
    }
    return k < 0 ? -1 : v * 4 + k;
}
typedef char fine_fits[(2 * MIX_SLOTS + 1) * 4 <= 12 * (NVOICES_MAX - 1) && FX_BUSB_V - FX_RET_V + 1 == MIX_SLOTS ? 1 : -1];
#define FINE_CELL(s, k) ((s)->v[T_FINE][1 + (k) / 12][4 + (k) % 12])
int engine_db10(int t, int v, int i, int pot, int *db10)
{
    const int k = fine_slot(t, v, i);
    if (k < 0)
        return 0;
    if (t == T_MST)
        *db10 = i == MST_THRESH ? db10_thresh(pot) : db10_gain24(pot);
    else
        *db10 = k & 3 ? db10_eq(pot) : t == T_MIX ? db10_level(pot) : db10_fader(pot);
    return 1;
}
int engine_fine(const sound_t *s, int t, int v, int i)
{
    const int k = fine_slot(t, v, i), f = k < 0 ? 0 : (int8_t)FINE_CELL(s, k);
    return f < -FINE_MAX || f > FINE_MAX ? 0 : f;
}
void engine_fine_put(sound_t *s, int t, int v, int i, int fine)
{
    const int k = fine_slot(t, v, i);
    if (k >= 0)
        FINE_CELL(s, k) = (uint8_t)(int8_t)fine;
}
int engine_fine_of(int v, int i, int *t, int *fv, int *fi)
{
    static const uint8_t MI[4] = {MX_LEVEL, MX_LF, MX_MF, MX_HF}, SI[4] = {MXS_FADER, MXS_LF, MXS_MF, MXS_HF},
                         TI[3] = {MST_THRESH, MST_MAKEUP, MST_PUMP};
    const int k = (v - 1) * 12 + i - 4;
    if (v < 1 || i < 4 || k > 2 * MIX_SLOTS * 4 + 2 || (k >= NPARTS * 4 && k < MIX_SLOTS * 4))
        return 0;
    *t = k < MIX_SLOTS * 4 ? T_MIX : k < 2 * MIX_SLOTS * 4 ? T_FX : T_MST;
    *fv = *t == T_MIX ? k / 4 : *t == T_FX ? FX_RET_V + k / 4 - MIX_SLOTS : 0;
    *fi = *t == T_MIX ? MI[k & 3] : *t == T_FX ? SI[k & 3] : TI[k & 3];
    return 1;
}
int engine_snd(const sound_t *s, int t, int v, int i)
{
    const int f = engine_fine(s, t, v, i);
    return f ? (s->v[t][v][i] & 127) | (f & 31) << 7 : s->v[t][v][i];
}

/* An event inside a block (a step, a note's end) cuts only the voices there. What they play before it waits in the parts' buffers (late.n samples from
 * late.at on, in the block), and the channels, the effects and the mix run once over the whole: a second pass over them made such a block up to 15
 * points dearer than its neighbours. Where an event does change a channel, an effect or the mix, late_mix plays what waits first: cut there, as ever. */
static struct { uint32_t at, n; uint16_t bar; uint8_t v9, v8, vb[2]; float *l, *r; } late POOL;   /* v..: what has sounded in it; bar: + 1, where one began in it */
static void late_mix(void);
static uint32_t late_n(void) { return late.n; }
static void apply_param(int t, int v, int i, int val)    /* ISR. val: the pot, and its tenths above it (engine_snd) */
{
    int fine = 0;
#ifdef X0X_STRESS
    stress_param(t, v, i, val);
#endif
    if (val > 127 && fine_slot(t, v, i) >= 0) {
        fine = ((val >> 7 & 31) ^ 16) - 16;
        val &= 127;
    }
    if (t != T_MST)                                       /* (the master comes after all of it) */
        cut_here();
    if (late.n && (t == T_FX || t == T_MIX))
        late_mix();
    switch (t) {
    case T_909: drum909_set(&d909, v, i, val); break;
    case T_808: drum808_set(&d808, v, i, val); break;
    case T_303:
        if (v < 0 || v >= NBASS)
            break;
        if (i == BASS_MODEL) {
            if (val != bass_model[v])
                bass_off(v), bass_cut[v] = 1;    /* a note does not move from one model to the other */
            bass_model[v] = (uint8_t)(val != 0);
            break;
        }
        bass303_set(&b303[v], i, val);
        if (i >= 0 && i < BASS303_NPARAMS && RB_KNOB[i] >= 0)
            rb303_set(&rb[v], RB_KNOB[i], val);
        break;
    case T_FX:
        if (v >= FX_SLOT_V && v < FX_SLOT_V + NSLOTS) {
            fxslot_t *sl;
            if (!mxm)
                break;
            sl = &mxm->slot[v - FX_SLOT_V];
            if (i == FXS_MODEL && val != sl->pot[FXS_MODEL]) {
                fxslot_set(sl, i, val);
                slots_plan();                    /* its memory: the delay line gives way */
            } else
                fxslot_set(sl, i, val);
            break;
        }
        if ((v >= FX_RET_V && v < FX_RET_V + NRET) || v == FX_BUSB_V) {
            if (!mxm)
                break;
            if (i >= 0 && i < MXS_NPARAMS)
                mx_strip_set_fine(v == FX_BUSB_V ? &mxm->busb : &mxm->ret[v - FX_RET_V], i, val, fine);
            else if (v != FX_BUSB_V && i >= RT_SND_A && i < RT_NPARAMS) {
                int k = i - RT_SND_A;
                mxm->ret_snd[v - FX_RET_V][k] =
                    (k == NRET || engine_ret_sends_to(v - FX_RET_V, k)) ? (float)val / 127.0f : 0.0f;
            }
            break;
        }
        fxbus_set(&fx, fx_param_at(v, i), val);
        break;
    case T_MIX:
        if (ins_strip(v) >= 0 && i >= 0 && i < NINS * FXI_NPOTS) {
            if (mxm) {
                fxins_t *in = &mxm->ins[ins_strip(v)][i / FXI_NPOTS];
                int was = in->pot[FXI_MODEL];
                fxins_set(in, i % FXI_NPOTS, val);
                if (i % FXI_NPOTS == FXI_MODEL && in->pot[FXI_MODEL] != was
                    && (fxins_mem_bytes(was) || fxins_mem_bytes(in->pot[FXI_MODEL])))
                    slots_plan();                    /* CHORUS, FLANGE: echo memory, the delay gives way */
            }
            break;
        }
        if (v < 0 || v >= NPARTS)
            break;
        if (i == MX_LEVEL || i == MX_MUTE) {
            if (i == MX_LEVEL) {
                mix_lpot[v] = (uint8_t)val;
                mix_fine[v] = (int8_t)fine;
            } else
                mix_mute[v] = (uint8_t)(val != 0);
            mix_level[v] = mix_mute[v] || !mix_lpot[v] ? 0.0f : mix_fine[v] ? fm_db2lin(0.1f * (float)(db10_level(mix_lpot[v]) + mix_fine[v]))
                           : (float)mix_lpot[v] * (float)mix_lpot[v] / (100.0f * 100.0f);   /* 100 = unity, square law */
            if (i == MX_MUTE && mxm)
                mx_strip_set(&mxm->s[v], MXS_MUTE, val);
        } else if (i == MX_SND_C || i == MX_SND_D) {
            mix_snd[i - MX_SND_C][v] = (float)val / 127.0f;
        } else if (i == MX_BUSB) {
            if (mxm)
                mxm->busb_snd[v] = (float)val / 127.0f;
        } else if (i >= MX_DRIVE && i < MX_NPARAMS) {
            if (mxm)
                mx_strip_set_fine(&mxm->s[v], strip_index(i), val, fine);
        } else if (i == MX_REV)
            mix_rev[v] = (float)val / 127.0f;
        else if (i == MX_DLY)
            mix_dly[v] = (float)val / 127.0f;
        else if (i == MX_PAN && v == PART_909)       /* a kit's: at its voices, the kick and the toms are mono */
            drum909_kit_pan(&d909, val);
        else if (i == MX_PAN && v == PART_808)
            drum808_kit_pan(&d808, val);
        else if (i == MX_PAN)
            x0x_pan_gains(val, &mix_pl[v], &mix_pr[v]);
        break;
    case T_MST:
        if (v == MST_BUS) {
            if (mxm)
                mx_buscomp_set(&mxm->bus, i, val);
        } else
            master_set_fine(&mst, i, val, fine);
        break;
    default: break;
    }
}

void engine_set(int t, int v, int i, int val) { cq_put((uint32_t)t, (uint32_t)v, (uint32_t)i, (uint32_t)val); }

/* the output's scale: Felucca's -6 dBFS ceiling of the 24-bit codec (2^22), or its full scale (LOUD); the
 * clamp keeps an over from wrapping (normal: the codec's own full scale, as before) */
static volatile float out_scale = 4194303.0f, out_lim = 2.0f;
void engine_out_loud(int on)
{
    out_scale = on ? 8388607.0f : 4194303.0f;
    out_lim = on ? 1.0f : 2.0f;
}

/* USB AUDIO FULL (#12): the render at full level, for the USB tap, and the MASTER knob after it, for
 * the speaker, headphones and line out (with the master's ~10 ms glide). The limiter then works at
 * full level too: turned down, the FM-1 plays what it sends, quieter. */
/* OUT PHASE: the right side turned over, for an output that plays the difference of the two (there, what is the same
 * on both cancels: a kick in the middle is thin, panned hard it is full). After the USB tap: USB is as it was */
static volatile int out_flip;
void engine_out_flip(int on) { out_flip = on; }

static volatile int usb_full;
static float vol_after = -1.0f;
void engine_usb_full(int on) { usb_full = on; }

void engine_volume(int32_t *out_lr, uint32_t n)
{
    float vol = (float)plat_master() / 4096.0f, v = vol_after < 0.0f ? vol : vol_after;
    uint32_t i;
    if (out_flip)
        for (i = 0; i < n; i++)
            out_lr[2u * i + 1u] = -out_lr[2u * i + 1u];
    if (!usb_full) {
        vol_after = -1.0f;
        return;
    }
    for (i = 0; i < n; i++) {
        if (v != vol) {
            v += (vol - v) * 0.0022651f;
            if (fm_fabsf(vol - v) < 1e-5f)
                v = vol;
        }
        out_lr[2u * i] = (int32_t)((float)out_lr[2u * i] * v);
        out_lr[2u * i + 1u] = (int32_t)((float)out_lr[2u * i + 1u] * v);
    }
    vol_after = v;
}

/* each drum voice's Level, Tune and Decay pots (255: none); tests/host/midicc_test.c checks them by name */
#define NO_POT 255u
static const uint8_t DRUM_POT[NKIT][NDRUM][3] = {
    {{3, 0, 2}, {4, 0, 3}, {2, 0, 1}, {2, 0, 1}, {2, 0, 1}, {0, 1, NO_POT}, {0, 1, 2}, {1, 2, 0}, {1, 2, 0},
     {1, 0, 2}, {1, 0, 2}},
    {{0, 3, 2}, {0, 3, 4}, {0, 1, 2}, {0, 1, 2}, {0, 1, 2}, {0, 1, 2}, {0, 1, 2}, {0, 1, 2}, {0, 2, 1},
     {0, 2, 1}, {0, 1, 2}}};

/* the drum machines' part of the factory mix. Every knob is at ReBirth's default but these: its kit is flat (each
 * level 100), here the kicks lead; and its 909's accent (32: three times the level) is made for its own two step
 * levels, ours has one */
static void drum_mix(sound_t *s)
{
    static const uint8_t L9[DR_NUM] = {115, 90, 80, 80, 80, 100, 70, 65, 55, 90, 90};
    int v;
    for (v = 0; v < DR_NUM; v++)
        s->v[T_909][v][DRUM_POT[0][v][0]] = L9[v];
    s->v[T_909][DR_KIT][0] = 16;
    s->v[T_808][D8_OH][0] = s->v[T_808][D8_CH][0] = 127;     /* (ReBirth's 808 hats are quiet) */
    s->v[T_808][D8_KIT][1] = 32;
}

void engine_sound_defaults(sound_t *s)
{
    int t, v, i;
    uint8_t *z = (uint8_t *)s;
    for (i = 0; i < (int)sizeof *s; i++)
        z[i] = 0;
    for (t = 0; t < NTARGETS; t++)
        for (v = 0; v < engine_nvoices(t) && v < NVOICES_MAX; v++)
            for (i = 0; i < engine_nparams(t, v) && i < NPARAMS_MAX; i++) {
                const x0x_param_t *p = engine_param(t, v, i);
                s->v[t][v][i] = p ? p->def : 0;
            }
    /* the factory mix, balanced by tools/mix_report.py: the 909's kick leads (drum_mix), a 303 line on top. Every effect starts off (the user's choice): no compressor, pump, drive, reverb or delay.
     * Each engine's own voicing (its pot defaults) is left as its original; only these are X0X's.
     * What an effect sounds like once it is turned up is set here all the same: the RAT on the 303s' DRIVE, tape
     * for the delay, the master's times. */
    drum_mix(s);
    s->v[T_MIX][PART_808][MX_LEVEL] = 112;
    for (v = 0; v < NBASS; v++) {                    /* acid: low cutoff, high resonance, a long sweep */
        s->v[T_303][v][BASS303_CUTOFF] = 48;
        s->v[T_303][v][BASS303_RESO] = 100;
        s->v[T_303][v][BASS303_ENVMOD] = 85;
        s->v[T_303][v][BASS303_ACCENT] = 100;
        s->v[T_303][v][BASS303_VOLUME] = 110;
        s->v[T_303][v][BASS303_DRIVE] = 0;
        s->v[T_303][v][BASS303_DRVTYPE] = 2;
        s->v[T_MIX][PART_303A + v][MX_LEVEL] = 86;   /* its accents peak 8 dB over the plain notes */
    }
    s->v[T_FX][0][FX_DL_TYPE] = 1;                   /* tape delay, dotted eighths */
    s->v[T_FX][1][0] = (uint8_t)(16 + s->v[T_FX][0][FX_DL_WEAR] * 111 / 127);   /* TAPE (ui.c R_TAPE): on, its wear */
    s->v[T_MST][0][MST_ATTACK] = 85;                 /* 10 ms: faster grabbed each kick hard enough to click */
    s->v[T_MST][0][MST_RELEASE] = 58;                /* 100 ms: it breathes with the beat */
    s->v[T_MST][0][MST_COMP1] = 0;                   /* COMP off, and the pots it sets */
    master_comp1_pots(0, &s->v[T_MST][0][MST_THRESH], &s->v[T_MST][0][MST_RATIO], &s->v[T_MST][0][MST_MAKEUP]);
}

/* the factory mix as it was, its effects on: the 303s through the RAT into the delay, a little room, and the master
 * squeezing and pumping. PERFORMANCE measures with it (ui.c), so that its loads are a real set's */
void engine_sound_driven(sound_t *s)
{
    int v;
    engine_sound_defaults(s);
    s->v[T_909][DR_CP][5] = 50;                      /* the clap in the room (90 drowned it) */
    for (v = 0; v < NBASS; v++) {
        s->v[T_303][v][BASS303_DRIVE] = 110;
        s->v[T_MIX][PART_303A + v][MX_LEVEL] = 74;   /* the RAT makes it dense: -5 dB (square law) */
        s->v[T_MIX][PART_303A + v][MX_DLY] = v ? 60 : 80;
        s->v[T_MIX][PART_303A + v][MX_REV] = 12;
    }
    s->v[T_MST][0][MST_RATIO] = 4;                   /* 4:1 */
    s->v[T_MST][0][MST_THRESH] = 64;                 /* -24 dB */
    s->v[T_MST][0][MST_MAKEUP] = 85;                 /* +16 dB: into the limiter */
    s->v[T_MST][0][MST_PUMP] = 21;                   /* 4 dB of 909-keyed pump */
    s->v[T_MST][0][MST_COMP1] = 95;                  /* the one-knob COMP's nearest to the squash above */
}

static int pot_is(const x0x_param_t *p, const char *n)
{
    int i = 0;
    while (p->name[i] && p->name[i] == n[i])
        i++;
    return p->name[i] == n[i];
}

void engine_sound_centre_drum_pans(sound_t *s)
{
    int t, v, i;
    for (t = T_909; t <= T_808; t++)
        for (v = 0; v < NDRUM && v < NVOICES_MAX; v++)
            for (i = 0; i < engine_nparams(t, v); i++)
                if (pot_is(engine_param(t, v, i), "Pan"))
                    s->v[t][v][i] = 64;
}

/* a sound from before the drum machines were ReBirth's: their knobs mean something else now, so each goes to the
 * factory mix's place. What means the same stays (Drive, Dist, the sends, the pans that are left, the 808's switches),
 * and a level keeps what was made of it: as far over or under the factory's as it was */
void engine_sound_rebirth_drums(sound_t *s)
{
    static const uint8_t WAS9[DR_NUM] = {61, 58, 52, 52, 52, 103, 122, 89, 60, 47, 42};
    static const char *const KEEP[6] = {"Drive", "Dist", "Rev", "Dly", "Pan", "Sound"};
    uint8_t lev[2][NDRUM];
    int t, v, i, k;
    for (t = 0; t < NKIT; t++)
        for (v = 0; v < NDRUM; v++)
            lev[t][v] = s->v[t ? T_808 : T_909][v][DRUM_POT[t][v][0]];
    for (t = T_909; t <= T_808; t++)
        for (v = 0; v <= NDRUM; v++)
            for (i = 0; i < engine_nparams(t, v); i++) {
                const x0x_param_t *p = engine_param(t, v, i);
                for (k = 0; k < 6 && !pot_is(p, KEEP[k]); k++)
                    ;
                if (k == 6)
                    s->v[t][v][i] = p->def;
            }
    drum_mix(s);
    for (t = 0; t < NKIT; t++)
        for (v = 0; v < NDRUM; v++) {
            uint8_t *l = &s->v[t ? T_808 : T_909][v][DRUM_POT[t][v][0]];
            const int was = t ? 64 : WAS9[v];
            i = (*l * lev[t][v] + was / 2) / was;
            *l = (uint8_t)(i > 127 ? 127 : i);
        }
    if (s->v[T_909][DR_BD][6] == 30)                 /* the old factory kick's drive, and the old kit's level */
        s->v[T_909][DR_BD][6] = 0;
    if (s->v[T_MIX][PART_909][MX_LEVEL] == 75)
        s->v[T_MIX][PART_909][MX_LEVEL] = engine_param(T_MIX, PART_909, MX_LEVEL)->def;
}

/* the reverb's low cut starts at 120 Hz: a sound at the old default (150 Hz, pot 62) or below 120 moves there */
void engine_sound_reverb_cut(sound_t *s)
{
    const uint8_t def = fxbus_param(FX_RV_HPF)->def;
    uint8_t *p = &s->v[T_FX][0][FX_RV_HPF];
    if (*p == 62 || *p < def)
        *p = def;
}

/* ATTACK the other way round: 0 starts at once, 127 swells in. Every drum keeps sounding as it did */
int engine_is_attack(int t, int v, int i)
{
    return (t == T_909 || t == T_808) && v < NDRUM && i < engine_nparams(t, v) && pot_is(engine_param(t, v, i), "Attack");
}
void engine_sound_attack(sound_t *s)
{
    int t, v, i;
    for (t = T_909; t <= T_808; t++)
        for (v = 0; v < NDRUM; v++)
            for (i = 0; i < engine_nparams(t, v); i++)
                if (engine_is_attack(t, v, i))
                    s->v[t][v][i] = (uint8_t)rbd_attack_turn(s->v[t][v][i]);
}

static int filter_place(float oct)                          /* octaves over 80 Hz */
{
    return (int)(fm_clampf(oct * (1.0f / 7.8138f), 0.0f, 1.0f) * 1023.0f);
}
void engine_303_filter(int b, float *env, int *now, int *peak)
{
    float e, lo, top;
    if (bass_model[b] == BASS_RB) {
        rb303_filter(&rb[b], &e, &lo, &top);
    } else {
        const bass303_t *s = &b303[b];
        const float c = fm_log2f(s->cutoff * (1.0f / 80.0f)) - s->env_scaler * s->env_offset;
        e = s->env_y;
        lo = c + s->env_scaler * e + s->accent_gain * s->rc2_y;
        top = c + s->env_scaler;
    }
    *env = e;
    *now = filter_place(lo);
    *peak = filter_place(top);
}

void engine_put(const sound_t *s, int t, int v, int i)
{
    engine_set(t, v, i, engine_snd(s, t, v, i));
    if (t == T_MST && v == 0 && i == MST_COMP1) {   /* the one-knob COMP and FILTER: the pots they set as saved */
        engine_set(t, v, MST_THRESH, engine_snd(s, t, v, MST_THRESH));
        engine_set(t, v, MST_RATIO, s->v[t][v][MST_RATIO]);
        engine_set(t, v, MST_MAKEUP, engine_snd(s, t, v, MST_MAKEUP));
    } else if (t == T_MST && v == 0 && i == MST_DJF) {
        engine_set(t, v, MST_MODE, s->v[t][v][MST_MODE]);
        engine_set(t, v, MST_CUTOFF, s->v[t][v][MST_CUTOFF]);
    }
}
void engine_apply_sound(const sound_t *s)
{
    int t, v, i;
    engine_set(T_MST, 0, MST_COMP1, s->v[T_MST][0][MST_COMP1]);   /* the macros first: the pots they set */
    engine_set(T_MST, 0, MST_DJF, s->v[T_MST][0][MST_DJF]);       /* follow as saved (a project's own sound) */
    for (t = 0; t < NTARGETS; t++)
        for (v = 0; v < engine_nvoices(t) && v < NVOICES_MAX; v++)
            for (i = 0; i < engine_nparams(t, v) && i < NPARAMS_MAX; i++)
                if (t != T_MST || i < MST_COMP1)
                    engine_set(t, v, i, engine_snd(s, t, v, i));
}

void engine_drum(int kit, int voice, float vel)
{
    cq_put(C_DRUM, (uint32_t)kit, (uint32_t)voice, (uint32_t)(vel * 4095.0f));
}
void engine_bass_on(int part, int note, int accent, int slide)
{
    note = note < 0 ? 0 : note > 127 ? 127 : note;     /* (a low step an octave or two down: the lowest, not the highest) */
    cq_put(C_BON, (uint32_t)part, (uint32_t)note, (uint32_t)((slide ? 1 : 0) | (accent & 255) << 1));
}
void engine_bass_off(int part) { cq_put(C_BOFF, (uint32_t)part, 0, 0); }

/* ------------------------------------------------------- sequencer sink --- */
/* ------------------------------------------------------ trig conditions --- */
/* Each step's condition is its T_PROB lane's byte (sequencer.h: a chance, A:B, NOT A:B, FILL, PRE, NEI, 1ST,
 * LST, MUTE-LINK, SCENE, ONE-SHOT). cond_step() evaluates the step's conditions, track by track in the
 * Elektron order (a drum machine's tracks left to right, then the next part: PRE and NEI read what came
 * before), as the step fires and before its locks are applied: a lock follows its trig (conditional locks,
 * motion_t.gate). The hits then read the result (prob_skip). Its state lives in .noinit (RAM is full):
 * engine_init clears it. */
#define NCTRK (NKIT * NDRUM + NBASS)           /* condition tracks: 909's 11, 808's 11, 303A, 303B */
typedef struct {
    uint8_t res[NPARTS][NDRUM];                /* 1: plays on the step firing now (no condition: 1) */
    uint8_t pre[NCTRK];                        /* the track's last evaluated condition: 0 false, 1 true, 2 none */
    uint32_t once[NCTRK][NSW];                 /* ONE-SHOT steps that have played since they were armed */
    uint32_t dice[NPARTS];                     /* DICE HOLD: the roll a part keeps (0: roll every pass) */
    uint32_t rng;
    uint8_t mic_k[NPARTS][NDRUM], rtg_k[NPARTS][NDRUM], vel_k[NPARTS][NDRUM], acc_k[NKIT][2];   /* the step lanes of the pattern
                                                * playing (0xFF none) */
    uint8_t early[NPARTS][NDRUM];              /* step + 1 whose condition went early (cond_step leaves it) */
    uint8_t own[NDRUM], ostep[NDRUM], onext[NDRUM];   /* s_step's drum machine: each drum's own length (0: the part's),
                                                * then the step it is on and its next (mot_own) */
} trig_t;
static trig_t trg X0X_NOINIT;
#define PA_DUMMY_N 1024
typedef struct {
    uint8_t fill_arm, fill_bar;
    volatile uint32_t bars;
    volatile uint8_t drop, drop_rel, let_go;
    volatile uint8_t unmute;                 /* every mute and solo off: at the bar, or with let_go now */
    uint32_t drop_mute, drop_vmute;
    volatile uint32_t gate_mask, crush_mask, oct_mask;
    volatile uint8_t gate_amt, crush_amt;
    uint32_t gph;                            /* samples into the 16th (GATE) */
    float crush_hold[NPARTS][2];
    uint8_t crush_n[NPARTS];
    volatile uint8_t build, build_rel;
    uint16_t build_steps;
    /* audio */
    volatile uint8_t pa_want, pa_amt;        /* PA_*: the effect asked for */
    uint8_t pa_mode, pa_phase;               /* phase: 0 running, 1 letting go (TAPE STOP: spinning up) */
    int16_t *pa_buf;
    uint32_t pa_len, pa_w, pa_n;             /* frames: the line, the write head, frames recorded */
    float pa_r, pa_speed, pa_fade, pa_lag;
    uint32_t pa_chunk, pa_cpos, pa_cstart;   /* REVERSE / FREEZE: the chunk, where in it, its start */
    uint32_t pa_clear;                       /* bytes of the line still to clear before the delay has it back */
    uint8_t plan_pend;                       /* a slot model changed meanwhile: laid out after the handback */
    int16_t dummy[PA_DUMMY_N];               /* the delay's line meanwhile */
} perf_t;
static perf_t pf X0X_NOINIT;
static void s_bar(void *x);
static void build_step(void);
static void slots_plan(void);

volatile uint8_t eng_fill;                    /* FILL on (the UI's: held, latched or for a pass) */
volatile uint8_t eng_scene_x;                 /* the scene crossfader, 0 = A .. 127 = B */
static int ctrk(int part, int v) { return part < NKIT ? part * NDRUM + v : NKIT * NDRUM + part - NKIT; }
static uint32_t trg_rand(uint32_t x)
{
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return x;
}
static const uint8_t *s_dlens(void *x, int kit)   /* seq_sink_t.dlens: the pattern's T_DLEN lane */
{
    int k = motion_find_in(&mot, seq.ppat[kit], kit, T_DLEN, kit << 4, 0);
    (void)x;
    return k < 0 ? 0 : mot.lane[k].val;
}
int engine_master_pot(int i) { return *(volatile uint8_t *)&mst.pot[i]; }
int engine_drum_len(int kit, int v)           /* (the main loop's too: outside a block there is no list, and it looks at every lane) */
{
    return seq_dlen(s_dlens(0, kit), v);
}
int engine_drum_step(int kit, int v)
{
    int len = engine_drum_len(kit, v);
    return len ? seq_dstep(seq_count[kit], len) : eng_step[kit];
}
/* one condition c on track (part, v) at step p: 1 = plays. Every condition but PRE and NEI is "evaluated"
 * and becomes the track's PRE (Elektron). A drum with a length of its own (len) counts its own passes: it is
 * on its part's step n; ahead: the hit plays early, before its step 1 has turned the part's pass over */
static int cond_eval(int part, int v, int c, int p, int len, int32_t n, int ahead)
{
    int g = ctrk(part, v), r, a, b;
    uint32_t bars = !len ? (uint16_t)(seq.t[part].bars + ahead) : n > 0 ? (uint32_t)n / (uint32_t)len : 0;
    if (c <= 0 || c == 100 || c >= COND_END)
        return 1;                                 /* no condition: not evaluated */
    if (c < 100) {
        uint32_t x;
        if (trg.dice[part])                       /* DICE HOLD: the same roll every pass, per track and step */
            x = trg_rand(trg.dice[part] ^ (uint32_t)(g * 64 + p + 1) * 0x9E3779B9u);
        else
            x = trg.rng = trg_rand(trg.rng ? trg.rng : 0x2545F491u);
        r = x % 100u < (uint32_t)c;
    } else if (c < COND_NOT_AB) {
        prob_cond(c - PROB_COND, &a, &b);
        r = (int)(bars % (uint32_t)b) == a - 1;
    } else if (c < COND_FILL) {
        prob_cond(c - COND_NOT_AB, &a, &b);
        r = (int)(bars % (uint32_t)b) != a - 1;
    } else if (c <= COND_NNEI && c >= COND_PRE) {   /* read, not evaluated */
        int q = c <= COND_NPRE ? trg.pre[g] : g > 0 ? trg.pre[g - 1] : 2;
        return (c == COND_PRE || c == COND_NEI) ? q == 1 : q != 1;
    } else if (c < COND_MUTED) {
        switch (c) {
        case COND_FILL: r = eng_fill || pf.fill_bar; break;
        case COND_NFILL: r = !eng_fill && !pf.fill_bar; break;
        case COND_1ST: r = bars == 0; break;
        case COND_N1ST: r = bars != 0; break;
        default:                                  /* COND_LST, COND_NLST */
            r = (len ? seq_drum_last(&seq, part, len, n) : seq_part_last(&seq, part)) == (c == COND_LST);
            break;
        }
    } else if (c < COND_UNMUTED) {
        r = seq_part_muted(&seq, c - COND_MUTED);
    } else if (c < COND_SCENE_A) {
        r = !seq_part_muted(&seq, c - COND_UNMUTED);
    } else if (c == COND_SCENE_A) {
        r = eng_scene_x < 64;
    } else if (c == COND_SCENE_B) {
        r = eng_scene_x >= 64;
    } else {                                      /* COND_ONCE */
        r = !sm_get(trg.once[g], p);
        sm_set(trg.once[g], p);
    }
    trg.pre[g] = (uint8_t)r;
    return r;
}
/* the step p part t fires now: its tracks' conditions (from its pattern's T_PROB lanes) */
static void cond_step(int t, int p)
{
    uint8_t c[NDRUM];
    int k, v, nv = t < NKIT ? NDRUM : 1;
    const uint8_t *lens;
    int32_t n;
    if ((unsigned)t >= NPARTS || (unsigned)p >= NSTEPS)
        return;
    lens = t < NKIT ? s_dlens(0, t) : 0;
    n = t < NKIT ? seq_count[t] : 0;
    for (v = 0; v < NDRUM; v++) {
        int len = seq_dlen(lens, v);
        trg.own[v] = (uint8_t)len;
        trg.ostep[v] = (uint8_t)(len ? seq_dstep(n, len) : p);
        trg.onext[v] = (uint8_t)(len ? seq_dstep(n + 1, len) : p);
        c[v] = MOT_NONE;
        if (trg.early[t][v] != trg.ostep[v] + 1)
            trg.res[t][v] = 1;
        trg.mic_k[t][v] = trg.rtg_k[t][v] = trg.vel_k[t][v] = 0xFF;
    }
    if (t < NKIT)
        trg.acc_k[t][0] = trg.acc_k[t][1] = 0xFF;
    if (seq.t[t].bars == 0 && p == 0)             /* PLAY or a new pattern: its one-shots armed again */
        for (v = 0; v < nv; v++)
            for (k = 0; k < NSW; k++)
                trg.once[ctrk(t, v)][k] = 0;
    for (k = mot.head[t]; k != MOT_END; k = mot.next[k]) {   /* (motion_index: the part's lanes in use) */
        const lane_t *l = &mot.lane[k];
        if (l->t < T_PROB || l->pat != seq.ppat[t] || (l->v >> 4) != t ||
            (l->v & 15) >= nv)
            continue;
        if (l->t == T_PROB)
            c[l->v & 15] = l->val[trg.ostep[l->v & 15]];
        else if (l->t == T_MICRO)
            trg.mic_k[t][l->v & 15] = (uint8_t)k;
        else if (l->t == T_RTRG)
            trg.rtg_k[t][l->v & 15] = (uint8_t)k;
        else if (l->t == T_VEL)
            trg.vel_k[t][l->v & 15] = (uint8_t)k;
        else if (l->t == T_DACC && t < NKIT)
            trg.acc_k[t][l->v & 1] = (uint8_t)k;
    }
    for (v = 0; v < nv; v++) {
        if (trg.early[t][v] == trg.ostep[v] + 1) {   /* it played early: evaluated then */
            trg.early[t][v] = 0;
            continue;
        }
        if (trg.own[v])                           /* (its length turned since: that step is not next any more) */
            trg.early[t][v] = 0;
        if (c[v] != MOT_NONE)
            trg.res[t][v] = (uint8_t)cond_eval(t, v, c[v], trg.ostep[v], trg.own[v], n, 0);
    }
}
/* seq_sink_t.steptime: track v's step `step` in the pattern part t plays: micro-timing, ratchet, velocity and accent */
static int lane_at(int k, int t, int v, int lt, int step)
{
    const lane_t *l;
    if (k >= NLANE)
        return MOT_NONE;
    l = &mot.lane[k];
    if (!l->used || l->t != lt || l->part != t || (l->v & 15) != v)
        return MOT_NONE;                          /* (cleared or reused since the step) */
    return l->val[step];
}
static int s_steptime(void *x, int t, int v, int step)
{
    int m, r, q, a = MOT_NONE;
    (void)x;
    if ((unsigned)t >= NPARTS || (unsigned)v >= NDRUM || (unsigned)step >= NSTEPS)
        return 0;
    m = lane_at(trg.mic_k[t][v], t, v, T_MICRO, step);
    r = lane_at(trg.rtg_k[t][v], t, v, T_RTRG, step);
    q = lane_at(trg.vel_k[t][v], t, v, T_VEL, step);
    q = q == MOT_NONE ? 0 : q < 1 ? 1 : q > 127 ? 127 : q;
    m = m == MOT_NONE ? 0 : m - MICRO_ZERO;
    m = m < -24 ? -24 : m > 24 ? 24 : m;
    if (t < NKIT)
        a = lane_at(trg.acc_k[t][v / DACC_N], t, v / DACC_N, T_DACC, step);
    a = a == MOT_NONE ? 0 : a >> (v % DACC_N) & 1;
    return (m & 0xFF) | ((r == MOT_NONE ? 0 : r) << 8) | q << 16 | a << 23;
}
/* seq_sink_t.early: track v's hit of `step` plays before its step: its condition and its own locks now */
static void s_early(void *x, int t, int v, int step)
{
    int k, c = MOT_NONE, pt = t == PART_909 ? T_909 : t == PART_808 ? T_808 : T_303, pv = t < NKIT ? v : t - PART_303A;
    (void)x;
    if ((unsigned)t >= NPARTS || (unsigned)step >= NSTEPS)
        return;
    for (k = mot.head[t]; k != MOT_END; k = mot.next[k]) {
        const lane_t *l = &mot.lane[k];
        if (l->t == T_PROB && l->pat == seq.ppat[t] && l->v == (t << 4 | v))
            c = l->val[step];
    }
    trg.res[t][v] = (uint8_t)(c == MOT_NONE ? 1 : cond_eval(t, v, c, step, t < NKIT ? engine_drum_len(t, v) : 0,
                                                                  t < NKIT ? seq_count[t] + 1 : 0,
                                                                  seq_wraps(&seq, t, step)));
    trg.early[t][v] = (uint8_t)(step + 1);
    if (!trg.res[t][v] || !mot_on)
        return;
    for (k = mot.head[t]; k != MOT_END; k = mot.next[k]) {   /* its locks: what its step will apply */
        const lane_t *l = &mot.lane[k];
        if (l->t == pt && l->pat == seq.ppat[t] && l->v == pv && l->val[step] != MOT_NONE)
            motion_early(&mot, k, step);          /* (a stop before the step hands the knob back) */
    }
}
/* motion_t.own: the step a drum with a length of its own is on (cond_step has just worked them out) */
static int mot_own(void *x, int part, int t, int v, int *next, int *pass)
{
    (void)x;
    if (part >= NKIT || t != (part == PART_909 ? T_909 : T_808) || v >= NDRUM || !trg.own[v])
        return -1;
    *next = trg.onext[v];
    *pass = trg.own[v];
    return trg.ostep[v];
}
static int prob_skip(int part, int v) { return !trg.res[part][v]; }   /* ISR: 1 = this hit does not play */
/* motion_t.gate: a lock on a track whose condition said no is not heard on that step */
static int mot_gate(void *x, int t, int v, int i)
{
    (void)x;
    (void)i;
    switch (t) {
    case T_909: return v >= NDRUM || trg.res[PART_909][v];
    case T_808: return v >= NDRUM || trg.res[PART_808][v];
    case T_303: return trg.res[PART_303A + (v & 1)][0];
    default: return 1;
    }
}
void engine_trig_rearm(void)                  /* RELOAD: every one-shot armed again (main loop: a word at a time) */
{
    int g, k;
    for (g = 0; g < NCTRK; g++)
        for (k = 0; k < NSW; k++)
            trg.once[g][k] = 0;
}
void engine_dice(int part, int hold)          /* DICE HOLD on (a fresh roll) or off */
{
    if ((unsigned)part < NPARTS)
        trg.dice[part] = hold ? ((trg.rng = trg_rand(trg.rng + 0x9E3779B9u * (uint32_t)(part + 1))) | 1u) : 0;
}
int engine_dice_held(int part) { return (unsigned)part < NPARTS && trg.dice[part] != 0; }
static void s_drum(void *x, int kit, int v, float vel);
static int s_drum_x(void *x, int kit, int v, float vel, int pitch);
static int s_drum_seq(void *x, int kit, int v, float vel)
{
    if (prob_skip(kit, v))
        return 0;
    if (pf.oct_mask >> kit & 1u)
        return s_drum_x(x, kit, v, vel, 12);      /* OCTAVE UP (cond already rolled) */
    s_drum(x, kit, v, vel);
    return 1;
}
static void s_drum(void *x, int kit, int v, float vel)
{
    cut_here();
    trig_n++;
    (void)x;
    if (v == 0)                          /* BD (both kits' track 1): the master's PUMP key */
        master_key(&mst, kit, vel);
    if ((unsigned)kit < NKIT && (unsigned)v < NDRUM)   /* MIX's drum pages: the track's meter jumps */
        eng_hit[kit][v] = (uint8_t)(vel >= 1.0f ? 255 : (int)(vel * 255.0f));
    if (kit == 0)
        drum909_trigger(&d909, v, vel);
    else                                 /* the 808's unaccented hit sits at D8_VEL_NORMAL, not at our 909 level */
        drum808_trigger(&d808, v, vel >= 0.999f ? 1.0f : vel * (D8_VEL_NORMAL / D9_VEL_NORMAL));
}
/* ------------------------------------------------------- arpeggiator --- */
/* seq/arp.c's side here: its settings (the T_ARP lane of the pattern the 303 plays), its notes into the voice, out on
 * MIDI, and to the main loop to record. ISR, but for the engine_key and engine_arp calls */
static uint8_t arp_lane[NBASS] = {0xFF, 0xFF}, arp_pat[NBASS];   /* the lane found last (0xFF none), in which pattern */
static uint8_t arp_midi[NBASS], arp_echo[NBASS];                 /* the note out on MIDI, + 1; blocks it may come back in */
static volatile uint8_t arp_off_rec;                             /* step recording: what comes in plays as it is */
static uint8_t key_plain[NBASS];                                 /* main loop: the key down went to the voice itself */

static void arp_look(int b)
{
    arp_pat[b] = seq.ppat[PART_303A + b];
    arp_lane[b] = (uint8_t)motion_find_in(&mot, arp_pat[b], PART_303A + b, T_ARP, (PART_303A + b) << 4, 0);
}
const uint8_t *arp_set_of(int b)
{
    const lane_t *l;
    if (arp_pat[b] != seq.ppat[PART_303A + b])
        arp_look(b);
    l = &mot.lane[arp_lane[b] % NLANE];
    return arp_lane[b] < NLANE && l->used && l->t == T_ARP && l->part == PART_303A + b && l->pat == arp_pat[b] ? l->val : 0;
}
static int arp_mode(int b) { return arp_get(arp_set_of(b), A_ON); }
static int s_arped(void *x, int b)
{
    (void)x;
    return arp_keys_on(b) || arp_mode(b) == ARP_STEPS;
}
static void s_midi(void *x, uint8_t st, uint8_t d1, uint8_t d2);
static void note_in_put(int part, int note, int vel, int legato, uint32_t more);
static void arp_midi_off(int b)
{
    if (arp_midi[b] && seq.ch[TRK_BASS0 + b] != SEQ_CH_OFF)
        s_midi(0, (uint8_t)(0x80 | seq.ch[TRK_BASS0 + b]), (uint8_t)(arp_midi[b] - 1u), 0);
    arp_midi[b] = 0;
}
void arp_note_on(int b, int note, int acc, int slide, int keys)
{
    const int part = PART_303A + b, n = note + (pf.oct_mask >> part & 1u ? 12 : 0);
    if (seq.playing && seq_silent(&seq) >> (MUTE_BASS0 + b) & 1u) {
        arp_note_off(b);
        return;
    }
    bass_on(b, n, acc, slide);
    if (seq.send_notes && seq.ch[TRK_BASS0 + b] != SEQ_CH_OFF) {
        const uint8_t was = arp_midi[b];
        s_midi(0, (uint8_t)(0x90 | seq.ch[TRK_BASS0 + b]), (uint8_t)n, seq_bass_midi_vel(acc));
        if (was != n + 1)                             /* (legato: the new note first) */
            arp_midi_off(b);
        arp_midi[b] = (uint8_t)(n + 1);
        arp_echo[b] = 6;
    }
    if (keys && seq.playing && arp_mode(b) != ARP_STEPS)
        note_in_put(part, note, STEP_FLAG(acc) ? 127 : 90, slide, NI_ARP);
}
void arp_note_off(int b)
{
    bass_off(b);
    arp_midi_off(b);
}
/* a key of 303 b, the panel's or MIDI's, to the arpeggiator. STEPS: REC takes the key's own note, not what comes of it */
static void arp_key_in(int b, int note, int down, int acc)
{
    if (down && seq.playing && arp_mode(b) == ARP_STEPS)
        note_in_put(PART_303A + b, note, STEP_FLAG(acc) ? 127 : 90, arp_keys_on(b), 0);
    arp_key(b, note, down, acc);
}
void engine_arp(int b, int op, int note, int acc)
{
    cq_put(C_ARP, (uint32_t)b, (uint32_t)(note < 0 ? 0 : note > 127 ? 127 : note), (uint32_t)(op | (acc & 255) << 4));
}
static int key_mode(int b)                            /* main loop: ARP on 303 b's pattern */
{
    const int k = motion_find(mot.lane, seq.ppat[PART_303A + b], PART_303A + b, T_ARP, (PART_303A + b) << 4, 0);
    return k < 0 ? ARP_OFF : arp_get(mot.lane[k].val, A_ON);
}
int engine_arp_keys(int b) { return !arp_off_rec && key_mode(b) != ARP_OFF; }
void engine_key_on(int b, int note, int acc, int legato)
{
    const uint8_t was = key_plain[b];
    key_plain[b] = (uint8_t)!engine_arp_keys(b);
    if (key_plain[b]) {
        engine_bass_on(b, note, acc, legato);
        return;
    }
    if (was)                                          /* a key still down from before the arpeggiator took over (step */
        engine_bass_off(b);                           /* recording, then PLAY): its note ends here, no release would find it */
    engine_arp(b, EA_DOWN, note, acc);
}
void engine_key_off(int b, int note)
{
    engine_arp(b, EA_UP, note, 0);
    if (key_plain[b])
        engine_bass_off(b);
    key_plain[b] = 0;
}
void engine_arp_bypass(int on) { arp_off_rec = (uint8_t)on; }

static void s_bon(void *x, int p, int note, int acc, int sl)
{
    if (s_arped(x, p)) {                              /* its arpeggiator's: the keys held go first */
        if (arp_mode(p) == ARP_STEPS)
            arp_step(p, prob_skip(PART_303A + p, 0) ? -1 : note, acc);
        return;
    }
    if (prob_skip(PART_303A + p, 0))                  /* skipped: a rest */
        bass_off(p);
    else
        bass_on(p, note + (pf.oct_mask >> (PART_303A + p) & 1u ? 12 : 0), acc, sl);
}
static void s_boff(void *x, int p)
{
    (void)x;
    if (!arp[p].sounding)                             /* (the arpeggio's note has its own end) */
        bass_off(p);
}
static void s_midi(void *x, uint8_t st, uint8_t d1, uint8_t d2)
{
    uint32_t cin = st >= 0xF0 ? 0x0Fu : (uint32_t)(st >> 4);
    (void)x;
    plat_midi_out(cin | ((uint32_t)st << 8) | ((uint32_t)d1 << 16) | ((uint32_t)d2 << 24));
}
static void s_step(void *x, int t, int p)
{
    (void)x;
    eng_step[t] = (uint8_t)p;
    if (t == PART_909)
        build_step();                                 /* BUILD: its roll and filter ride the 909's steps */
    cond_step(t, p);                                  /* first: the locks below follow the conditions */
    if (t >= TRK_BASS0 && arp[t - TRK_BASS0].src &&   /* ARP at STEPS: a rest ends what the line's last note began */
        (arp_mode(t - TRK_BASS0) != ARP_STEPS || seq_silent(&seq) >> (MUTE_BASS0 + t - TRK_BASS0) & 1u ||
         bstep_gate(&seq.pat[seq.ppat[t]].bass[t - TRK_BASS0].step[p]) == G_REST))
        arp_step(t - TRK_BASS0, -1, 0);
    if (mot_on)
        motion_step(&mot, t, seq.ppat[t], p, seq_next_step(&seq, t, p), seq_part_len(&seq, t));
}

/* --------------------------------------------------------------- motion --- */
static int mot_base(void *x, int t, int v, int i)
{
    (void)x;
    if (t >= NTARGETS)
        return 100;                                   /* T_PROB: always */
    return mot_base_snd ? mot_base_snd->v[t][v][i] : 0;
}
static void cc_motion(int t, int v, int i, int val);
/* the master's one-knob COMP and FILTER set other pots; back at the project's own value, those are the
 * project's too (they may have been set by hand after the knob) */
static void master_details(int t, int v, int i)
{
    static const uint8_t K[2][3] = {{MST_THRESH, MST_RATIO, MST_MAKEUP}, {MST_MODE, MST_CUTOFF, MST_CUTOFF}};
    int k;
    if (t != T_MST || v != 0 || (i != MST_COMP1 && i != MST_DJF) || !mot_base_snd)
        return;
    for (k = 0; k < 3; k++)
        apply_param(T_MST, 0, K[i == MST_DJF][k], engine_snd(mot_base_snd, T_MST, 0, K[i == MST_DJF][k]));
}
static void mot_apply(void *x, int t, int v, int i, int val)
{
    (void)x;
    if (t < NTARGETS) {                               /* (T_PROB and the step lanes: cond_step reads them) */
        apply_param(t, v, i, mot_base_snd && val == mot_base_snd->v[t][v][i] ? engine_snd(mot_base_snd, t, v, i) : val);
        if (t == T_MST && mot_base_snd && val == mot_base_snd->v[t][v][i])
            master_details(t, v, i);
        cc_motion(t, v, i, val);                      /* CC OUT ALL: what the lane plays goes out too */
    }
}

int engine_motion_part(int t, int v)
{
    switch (t) {
    case T_909: return PART_909;
    case T_808: return PART_808;
    case T_303: return PART_303A + (v & 1);
    case T_MIX: return v < NPARTS ? v : PART_909;
    case T_PROB:
    case T_MICRO:
    case T_RTRG:
    case T_VEL:
    case T_DACC:
    case T_ARP:
    case T_DLEN: return (v >> 4) < NPARTS ? v >> 4 : PART_909;
    default: return PART_909;                     /* FX, master: the bar */
    }
}
int engine_motion_value(int k) { return motion_value(&mot, k); }
void engine_motion_notes(int on) { mot.notes = (uint8_t)on; }
void engine_motion_rec(int k) { motion_req_rec(&mot, k); }
int engine_motion_wrote(void)
{
    int w = mot.wrote;
    if (w)
        mot.wrote = 0;
    return w;
}
void engine_motion_hold(int k) { motion_req_hold(&mot, k); }
static int s_cond_ok(void *x, int part, int v)
{
    (void)x;
    return (unsigned)part < NPARTS && (unsigned)v < NDRUM ? trg.res[part][v] : 1;
}
static void s_hit(void *x, int kit, int v, float vel, int pitch);
static void s_bass_raw(void *x, int p, int note, int acc, int sl)
{
    if (s_arped(x, p)) {
        if (arp_mode(p) == ARP_STEPS)
            arp_step(p, note, acc);
        return;
    }
    bass_on(p, note + (pf.oct_mask >> (PART_303A + p) & 1u ? 12 : 0), acc, sl);
}
static int s_key(void *x, int kit, float vel, int again)         /* a kick that is muted, or soloed away: it still pumps */
{
    (void)x;
    if (!again && prob_skip(kit, 0))
        return 0;
    master_key(&mst, kit, vel);
    return 1;
}
static const seq_sink_t SINK = {s_drum_seq, s_bon, s_boff, s_midi, s_step, 0, s_steptime, s_early, s_drum_x,
                                s_cond_ok, s_hit, s_bass_raw, s_bar, s_arped, s_dlens, s_key};

/* ------------------------------------------------------------- MIDI CC --- */
/* The fixed CC map (engine.h). A part's CCs on its own channel, the mixer's, the FX's and the master's on
 * MIX MIDI CH. In: the ISR passes each CC to the main loop through a ring (ui.c midicc.c sets it as its
 * knob). Out: the main loop sends what is changed by hand, the ISR what the lanes play (ALL), notes first. */
static const uint8_t BASS_CC[BASS303_NPARAMS] = {16, 17, 18, 19, 20, 21, 24, 25, 22, 26, 23, 27};
static const uint8_t DRUM_CC0[3] = {102, 20, 70};       /* voice 1's Level, Tune, Decay; voice k: + k */
/* a hit off its Tune by `pitch` semitones (a ratchet's, OCTAVE UP's) */
static void drum_pitched(void *x, int kit, int v, float vel, int pitch)
{
    cut_here();
    if (kit)
        drum808_pitch(&d808, (float)pitch);
    else
        drum909_pitch(&d909, (float)pitch);
    s_drum(x, kit, v, vel);
    if (kit)
        drum808_pitch(&d808, 0.0f);
    else
        drum909_pitch(&d909, 0.0f);
}
static int s_drum_x(void *x, int kit, int v, float vel, int pitch)
{
    if (pitch != 12 && prob_skip(kit, v))         /* (12: OCTAVE UP from s_drum_seq, rolled there) */
        return 0;
    if (pitch != 12 && (pf.oct_mask >> kit & 1u))
        pitch += 12;
    drum_pitched(x, kit, v, vel, pitch);
    return 1;
}
static void s_hit(void *x, int kit, int v, float vel, int pitch)   /* the beat repeat's: what played, again */
{
    if ((unsigned)kit < NKIT && (pf.oct_mask >> kit & 1u))
        pitch += 12;
    drum_pitched(x, kit, v, vel, pitch);
}
static const uint8_t KIT_ACCENT[NKIT] = {0, 1};         /* the kit's Accent pot */
static const uint8_t MIX_CC[MX_NPARAMS] = {7, 91, 93, 10};   /* a part's level, sends, pan (0: the strip's, no CC) */
#define MIX_LEVEL_CC 102                                /* MIX MIDI CH: the parts' levels, 102-105 */
static const struct { uint8_t cc, t, v, i; } MIXCH_MAP[] = {   /* MIX MIDI CH; the aliases last */
    {16, T_FX, 0, FX_DRIVE},       {17, T_MST, 0, MST_COMP1},    {18, T_MST, 0, MST_PUMP},
    {19, T_MST, 0, MST_DJF},       {71, T_MST, 0, MST_RESO},     {20, T_FX, 0, FX_RV_DECAY},
    {21, T_FX, 0, FX_RV_TONE},     {22, T_FX, 0, FX_DL_TIME},    {23, T_FX, 0, FX_DL_FDBK},
    {24, T_FX, 0, FX_DL_TONE},     {25, T_FX, 1, 0},             {74, T_MST, 0, MST_DJF}};
#define MIXCH_SENT 11                                   /* the entries before the aliases */
static volatile uint8_t cc_mode POOL, cc_mix POOL;      /* CC OUT; MIX MIDI CH 0-15 (SEQ_CH_OFF: none) */
void engine_cc_config(int mode, int mix_ch)
{
    cc_mode = (uint8_t)mode;
    cc_mix = (uint8_t)mix_ch;
}
int engine_cc_chan(int role) { return role < NPARTS ? seq.ch[role] : cc_mix; }

int engine_cc_param(int role, int cc, int *t, int *v, int *i)
{
    uint32_t k;
    int p = -1, kit;
    *v = 0;
    if (role < NPARTS)
        for (k = 0; k < MX_NPARAMS; k++)
            if (MIX_CC[k] && MIX_CC[k] == cc) {
                *t = T_MIX;
                *v = role;
                *i = (int)k;
                return 1;
            }
    switch (role) {
    case PART_909:
    case PART_808:
        kit = role == PART_808;
        *t = kit ? T_808 : T_909;
        if (cc == 12) {
            *v = NDRUM;
            *i = KIT_ACCENT[kit];
            return 1;
        }
        for (k = 0; k < 3; k++)
            if (cc >= DRUM_CC0[k] && cc < DRUM_CC0[k] + NDRUM && DRUM_POT[kit][cc - DRUM_CC0[k]][k] != NO_POT) {
                *v = cc - DRUM_CC0[k];
                *i = DRUM_POT[kit][*v][k];
                return 1;
            }
        return 0;
    case PART_303A:
    case PART_303B:
        *t = T_303;
        *v = role - PART_303A;
        p = cc == 74 ? BASS303_CUTOFF : cc == 71 ? BASS303_RESO : cc == 75 ? BASS303_DECAY : -1;   /* the aliases */
        for (k = 0; p < 0 && k < BASS303_NPARAMS; k++)
            if (BASS_CC[k] == cc)
                p = (int)k;
        *i = p;
        return p >= 0;
    default:
        if (cc >= MIX_LEVEL_CC && cc < MIX_LEVEL_CC + NPARTS) {
            *t = T_MIX;
            *v = cc - MIX_LEVEL_CC;
            *i = MX_LEVEL;
            return 1;
        }
        for (k = 0; k < sizeof MIXCH_MAP / sizeof MIXCH_MAP[0]; k++)
            if (MIXCH_MAP[k].cc == cc) {
                *t = MIXCH_MAP[k].t;
                *v = MIXCH_MAP[k].v;
                *i = MIXCH_MAP[k].i;
                return 1;
            }
        return 0;
    }
}

int engine_cc_of(int t, int v, int i, int *role)
{
    uint32_t k;
    switch (t) {
    case T_MIX:
        *role = v;
        return v >= 0 && v < NPARTS && i >= 0 && i < MX_NPARAMS && MIX_CC[i] ? MIX_CC[i] : -1;
    case T_303:
        *role = PART_303A + (v & 1);
        return i >= 0 && i < BASS303_NPARAMS ? BASS_CC[i] : -1;
    case T_909:
    case T_808: {
        int kit = t == T_808;
        *role = kit;
        if (v == NDRUM)
            return i == KIT_ACCENT[kit] ? 12 : -1;
        if (v < 0 || v >= NDRUM)
            return -1;
        for (k = 0; k < 3; k++)
            if (DRUM_POT[kit][v][k] == i)
                return DRUM_CC0[k] + v;
        return -1;
    }
    default:
        *role = NPARTS;
        for (k = 0; k < MIXCH_SENT; k++)
            if (MIXCH_MAP[k].t == t && MIXCH_MAP[k].v == v && MIXCH_MAP[k].i == i)
                return MIXCH_MAP[k].cc;
        return -1;
    }
}

static int cc_scaled(int t, int v, int i, int val)       /* a pot's value as 0..127 */
{
    const x0x_param_t *d = engine_param(t, v, i);
    int max = d && d->max ? d->max : 127;
    return (val * 127 + max / 2) / max;
}
static void cc_put(int ch, int cc, int val, int isr)
{
    uint32_t pkt = 0x0Bu | (uint32_t)(0xB0 | ch) << 8 | (uint32_t)cc << 16 | (uint32_t)val << 24;
    if (isr)
        plat_midi_out(pkt);
    else
        plat_midi_out_main(pkt);
}
/* a parameter's CC out, on its part's channel or MIX MIDI CH (a part's level also on MIX MIDI CH's 102-105):
 * the packets sent, 0 none */
static int cc_out(int t, int v, int i, int val, uint32_t *key, int isr)
{
    int role, cc = engine_cc_of(t, v, i, &role), ch, x, n = 0;
    if (cc < 0)
        return 0;
    x = cc_scaled(t, v, i, val);
    x = x < 0 ? 0 : x > 127 ? 127 : x;
    ch = engine_cc_chan(role);
    if (ch < 16) {
        cc_put(ch, cc, x, isr);
        *key = (uint32_t)ch << 16 | (uint32_t)cc << 8 | (uint32_t)x;
        n++;
    }
    if (t == T_MIX && i == MX_LEVEL && cc_mix < 16) {
        cc_put(cc_mix, MIX_LEVEL_CC + v, x, isr);
        if (!n)
            *key = (uint32_t)cc_mix << 16 | (uint32_t)(MIX_LEVEL_CC + v) << 8 | (uint32_t)x;
        n++;
    }
    return n;
}
#define CC_ROOM 16                                      /* the out queue keeps this much for the notes */
int engine_cc_send(int t, int v, int i, int val)
{
    uint32_t key;
    if (cc_mode == CC_OUT_OFF || plat_midi_out_room() < CC_ROOM + 2)
        return 0;
    return cc_out(t, v, i, val, &key, 0);
}

/* ALL: the lanes' CCs, at most CC_LANES_BLOCK a block and only with room for the notes left; the last
 * CC_ECHO_N sent, so a DAW sending them back is not taken for a hand on the knob */
#define CC_LANES_BLOCK 4
#define CC_ECHO_N 16u
static uint8_t cc_lanes_sent POOL;
static volatile uint32_t cc_echo[CC_ECHO_N] POOL;
static uint8_t cc_echo_w POOL;
static void cc_motion(int t, int v, int i, int val)    /* ISR */
{
    uint32_t key = 0;
    int n;
    if (cc_mode != CC_OUT_ALL || cc_lanes_sent + (t == T_MIX && i == MX_LEVEL ? 2 : 1) > CC_LANES_BLOCK ||
        plat_midi_out_room() < CC_ROOM + 2)
        return;                                         /* (a level goes out twice: its part's 7 and 102-105) */
    n = cc_out(t, v, i, val, &key, 1);
    if (n) {
        cc_lanes_sent = (uint8_t)(cc_lanes_sent + n);
        cc_echo[cc_echo_w++ % CC_ECHO_N] = key | 1u << 24;
    }
}
int engine_cc_echo(uint32_t pkt)
{
    uint32_t key = (pkt >> 8 & 15u) << 16 | (pkt >> 16 & 0x7Fu) << 8 | (pkt >> 24 & 0x7Fu) | 1u << 24, k;
    if (cc_mode != CC_OUT_ALL)
        return 0;
    for (k = 0; k < CC_ECHO_N; k++)
        if (cc_echo[k] == key)
            return 1;
    return 0;
}

/* the CCs that came in, for the main loop (raw USB-MIDI packets); full, the newest is dropped */
#define CC_INQ 32u
static volatile uint32_t cc_inq[CC_INQ] POOL;
static volatile uint8_t cc_in_w POOL, cc_in_r POOL;
static void cc_in_put(uint32_t pkt)
{
    uint8_t w = cc_in_w;
    if ((uint8_t)(w - cc_in_r) >= CC_INQ)
        return;
    cc_inq[w % CC_INQ] = pkt;
    __asm__ volatile("" ::: "memory");
    cc_in_w = (uint8_t)(w + 1u);
}
int engine_cc_take(uint32_t *pkt)
{
    uint8_t r = cc_in_r;
    if (r == cc_in_w)
        return 0;
    *pkt = cc_inq[r % CC_INQ];
    __asm__ volatile("" ::: "memory");
    cc_in_r = (uint8_t)(r + 1u);
    return 1;
}

/* ---------------------------------------------------------------- MIDI in --- */
static volatile uint8_t bass_held[NBASS];   /* note held from MIDI, plus 1 (0: none), for legato = slide */
int engine_midi_held(int b)
{
    const arp_t *a = &arp[b];
    int k;
    if (!a->nk)
        return bass_held[b];
    if (key_mode(b) != ARP_STEPS)
        return a->sounding;                           /* (what is recorded: the arpeggio's notes) */
    for (k = a->nk; k-- > 0;)                         /* STEPS: the keys' own */
        if (a->down[k])
            return a->key[k] + 1;
    return 0;
}
/* a part's MIDI channel is about to change: its held notes' offs would not find it any more */
void engine_midi_let_go(int part)
{
    int k = part - PART_303A;
    if (k >= 0 && k < NBASS)
        engine_arp(k, EA_CLEAR, 0, 0);
    if (k >= 0 && k < NBASS && bass_held[k]) {
        bass_held[k] = 0;
        engine_bass_off(k);
    }
}

/* the notes that came in, for the main loop to record (ui.c note_in_drain), with the step they fell on: by
 * the time the main loop looks, the next one may play. Full, the newest is dropped */
#define NOTE_INQ 32u
static volatile uint32_t note_inq[NOTE_INQ] POOL;
static volatile uint8_t note_in_w POOL, note_in_r POOL;
static volatile uint8_t note_inph[NOTE_INQ] POOL;      /* how far into that step, 48ths */
static uint8_t note_ph POOL;
int engine_note_phase(void) { return note_ph; }
static void note_in_put(int part, int note, int vel, int legato, uint32_t more)
{
    uint8_t w = note_in_w;
    if ((uint8_t)(w - note_in_r) >= NOTE_INQ)
        return;
    note_inq[w % NOTE_INQ] = (uint32_t)part | (uint32_t)note << 3 | (uint32_t)vel << 10 |
                             ((part < NKIT ? (uint32_t)engine_drum_step(part, note) : eng_step[part]) & 63u) << 17 |
                             (seq.ppat[part] & 31u) << 23 | (seq.playing ? 1u << 28 : 0u) | (legato ? 1u << 29 : 0u) | more;
    note_inph[w % NOTE_INQ] = (uint8_t)seq_phase(&seq, part);
    __asm__ volatile("" ::: "memory");
    note_in_w = (uint8_t)(w + 1u);
}
int engine_note_take(uint32_t *n)
{
    uint8_t r = note_in_r;
    if (r == note_in_w)
        return 0;
    *n = note_inq[r % NOTE_INQ];
    note_ph = note_inph[r % NOTE_INQ];
    __asm__ volatile("" ::: "memory");
    note_in_r = (uint8_t)(r + 1u);
    return 1;
}

static void midi_in(uint32_t pkt)
{
    uint8_t st = (uint8_t)(pkt >> 8), d1 = (uint8_t)(pkt >> 16) & 0x7F, d2 = (uint8_t)(pkt >> 24) & 0x7F;
    uint8_t ch = st & 0x0F, ty = st & 0xF0;
    int k, v;
    switch (st) {
    case 0xF8: seq_ext_clock(&seq); return;
    case 0xFA: seq_start(&seq); return;
    case 0xFB: seq_continue(&seq); return;
    case 0xFC:                                      /* stopped already: what a note left ringing fades (stop_tick) */
        stop_was |= !seq.playing && !quiet_n;
        seq_stop(&seq);
        return;
    default: break;
    }
    if (ty == 0xB0) {
        if (d1 == 120 || d1 == 123) {                   /* all sound / notes off: the part's MIDI-held notes */
            for (k = 0; k < NBASS; k++)
                if (seq.ch[TRK_BASS0 + k] == ch) {
                    arp_let_go(k);
                    if (bass_held[k])
                        bass_off(k);
                    bass_held[k] = 0;
                }
        } else
            cc_in_put(pkt);                             /* the main loop's (ui.c midicc.c) */
        return;
    }
    if (ty == 0x90 && d2 == 0)
        ty = 0x80;
    if (ty == 0x90)
        eng_notes_in++;
    for (k = 0; k < NKIT; k++)                          /* each part on its own channel (GLO): the drum */
        if (seq.ch[k] == ch && ty == 0x90) {             /* machines on GM drum notes */
            static const uint8_t GM[NDRUM] = {36, 38, 41, 45, 50, 37, 39, 42, 46, 49, 51};
            static const uint8_t GM8[NDRUM] = {36, 38, 41, 45, 50, 37, 39, 56, 49, 46, 42};
            for (v = 0; v < NDRUM; v++)
                if ((k ? GM8 : GM)[v] == d1) {
                    s_drum(0, k, v, (float)d2 / 127.0f);
                    note_in_put(PART_909 + k, v, d2, 0, 0);
                }
        }
    for (k = 0; k < NBASS; k++)                         /* the 303s: overlapping notes slide */
        if (seq.ch[TRK_BASS0 + k] == ch) {
            if (ty == 0x90 && !arp_off_rec && arp_mode(k) != ARP_OFF) {
                if (arp_echo[k] && arp_midi[k] == d1 + 1u)
                    arp_echo[k] = 0;                    /* (its own note, sent back by the computer) */
                else
                    arp_key_in(k, d1, 1, d2 >= MIDI_ACCENT);
            } else if (ty == 0x90) {
                bass_on(k, d1, d2 >= MIDI_ACCENT, bass_held[k] != 0);
                note_in_put(PART_303A + k, d1, d2, bass_held[k] != 0, 0);
                bass_held[k] = (uint8_t)(d1 + 1u);
            } else if (ty == 0x80 && bass_held[k] == d1 + 1u) {
                bass_off(k);
                bass_held[k] = 0;
            } else if (ty == 0x80)
                arp_key_in(k, d1, 0, 0);
        }
}

/* ---------------------------------------------------------------- render --- */
static void drain(void)
{
    uint32_t r = cq_r, pkt;
    int guard = 64;
    while (r != cq_w) {
        uint32_t c = cq[r % CQ], type = c >> 28, a = (c >> 20) & 0xFFu, b = (c >> 12) & 0xFFu, v = c & 0xFFFu;
        r++;
        if (type < 8u)
            apply_param((int)type, (int)a, (int)b, (int)v);
        else if (type == C_DRUM)
            s_drum(0, (int)a, (int)b, (float)v / 4095.0f);
        else if (type == C_BON && a < NBASS)
            bass_on((int)a, (int)b, (int)(v >> 1), (int)(v & 1u));
        else if (type == C_BOFF && a < NBASS)
            bass_off((int)a);
        else if (type == C_ARP && a < NBASS)
            switch (v & 15u) {
            case EA_UP:
            case EA_DOWN: arp_key_in((int)a, (int)b, (v & 15u) == EA_DOWN, (int)(v >> 4)); break;
            case EA_HOLD: arp_hold((int)a, (int)b); break;
            case EA_OCT: arp_move((int)a, (int)b - 64); break;
            default: arp_let_go((int)a); break;
            }
    }
    cq_r = r;
    while (guard-- && plat_midi_in(&pkt))
        midi_in(pkt);
}

static float part_peak[NPARTS];
__attribute__((noinline)) static void meter(int p, const float *x, float g, uint32_t n)
{
    part_peak[p] = fm_maxf(part_peak[p], pi32_loudest(x, x, (int)n) * g);      /* (g: not below 0) */
}

/* dry into L and R by the part's pan; the sends stay mono (the reverb and delay make the width) */
/* a mix gain that glides to its target (one pole, ~10 ms) instead of stepping each block, which
 * zippered on quick turns of LEVEL, PAN or a send. cur < 0: never used, takes the target at once
 * (no fade-in at boot); settled, cur IS the target, so the product is the unsmoothed one exactly */
#define GLIDE_A 0.0022651f                                /* 1 - exp(-1 / (10 ms * 44.1 kHz)) */
static void glide_set(glide_t *g, float t)
{
    g->tgt = t;
    if (g->cur < 0.0f)
        g->cur = t;
}
/* more: the stretch goes on in the next call, and its end is looked at there */
__attribute__((noinline)) static void add_glide_on(float *dst, const float *src, glide_t *g, uint32_t n, int more)
{
    float c = g->cur, t = g->tgt;
    if (c == t) {
        if (c != 0.0f)
            pi32_addk(dst, src, c, (int)n);
        return;
    }
    c = pi32_addg(dst, src, c, t, GLIDE_A, (int)n);
    if (!more && fm_fabsf(t - c) < 1e-5f)
        c = t;
    g->cur = c;
}
static void add_glide(float *dst, const float *src, glide_t *g, uint32_t n) { add_glide_on(dst, src, g, n, 0); }
/* each part's gains: dry left and right, its reverb and delay sends, and (drums) the voices' own sends */
enum { GL_L, GL_R, GL_REV, GL_DLY, GL_VREV, GL_VDLY, GL_SC, GL_SD, GL_N };
#define GL_INIT {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}
static glide_t mix_glide[NPARTS][GL_N] = {GL_INIT, GL_INIT, GL_INIT, GL_INIT};
static void mix_targets(int p, float g)                     /* g: the part level */
{
    glide_set(&mix_glide[p][GL_L], g * mix_pl[p]);
    glide_set(&mix_glide[p][GL_R], g * mix_pr[p]);
    glide_set(&mix_glide[p][GL_REV], g * mix_rev[p]);
    glide_set(&mix_glide[p][GL_DLY], g * mix_dly[p]);
    glide_set(&mix_glide[p][GL_VREV], g);
    glide_set(&mix_glide[p][GL_VDLY], g);
    glide_set(&mix_glide[p][GL_SC], g * mix_snd[0][p]);
    glide_set(&mix_glide[p][GL_SD], g * mix_snd[1][p]);
    if (p == PART_909 || p == PART_808) {                   /* stereo: Bus B taps after level and pan */
        glide_set(&mxm->bsg[p][0], mxm->busb_snd[p]);
        glide_set(&mxm->bsg[p][1], mxm->busb_snd[p]);
    } else {
        glide_set(&mxm->bsg[p][0], g * mix_pl[p] * mxm->busb_snd[p]);
        glide_set(&mxm->bsg[p][1], g * mix_pr[p] * mxm->busb_snd[p]);
    }
}
/* a silent part's gains move at once: glides run only while the part sounds, so without this a send or a
 * level turned down (or reset) in silence let the next hit's start through at its old gain */
static void buf_clear(float *x, uint32_t n) { pi32_zero(x, (int)n); }
static void buf_add(float *d, const float *x, uint32_t n) { pi32_sum(d, d, x, (int)n); }
static void buf_mid(float *d, const float *l, const float *r, uint32_t n) { pi32_mid(d, l, r, (int)n); }   /* (l in the middle: l exactly) */
NOINL static void mix_settle(int p)
{
    int i;
    for (i = 0; i < GL_N; i++)
        mix_glide[p][i].cur = -1.0f;                        /* (glide_set: the next sound starts at its target) */
    mxm->bsg[p][0].cur = mxm->bsg[p][1].cur = -1.0f;
}
/* sends C and D of a part's mono signal (a drum machine: its kit sum), when a slot is in use */
/* a strip's insert slots (p = NPARTS: the mix bus's), in place after its EQ and compressor */
NOINL static void strip_inserts(int p, float *l, float *r, uint32_t n)
{
    int k;
    for (k = 0; k < NINS; k++)
        fxins_process(&mxm->ins[p][k], l, r, (int)n);
}

static uint8_t slot_from POOL;                                   /* 1: slot C's are apart (sends_c) */
NOINL static void slot_sends(int p, const float *m, uint32_t n)
{
    int k;
    for (k = slot_from; k < NSLOTS; k++)
        if (mxm->slot[k].model != FXS_OFF)
            add_glide(mxm->snd[k], m, &mix_glide[p][GL_SC + k], n);
}

/* A part whose voices have ended plays on through its strip and inserts for a moment: filters ring out and an insert's
 * echo ends, where stopping them with the voice cut them off (and kept what they held for the next hit). Then they are
 * put to rest. 1: run the part's chain this stretch. */
#define PART_TAIL 11025                                    /* 0.25 s */
static int16_t part_tail[NPARTS];
static int part_on(int p, int sounds, uint32_t n)
{
    int k;
    if (sounds) {
        part_tail[p] = mx_strip_flat(&mxm->s[p]) ? 0 : PART_TAIL;
        for (k = 0; k < NINS; k++)
            if (!fxins_off(&mxm->ins[p][k]))
                part_tail[p] = PART_TAIL;
        return 1;
    }
    if (part_tail[p] <= 0)
        return 0;
    part_tail[p] = (int16_t)(part_tail[p] - (int)n);
    if (part_tail[p] > 0)
        return 1;
    mx_strip_rest(&mxm->s[p]);
    for (k = 0; k < NINS; k++)
        fxins_rest(&mxm->ins[p][k]);
    return 0;
}

#if X0X_DEBUG
/* development: what one block cost, for the worst-block record (main_fm1.c render_block) */
volatile uint32_t eng_dbg_wait, eng_dbg_nsub;  /* 24 MHz ticks waiting for core 1, stretches */
#endif

/* the mix of one stretch between two events: dry left and right, the reverb and delay sends;
 * t0..tr the 808's scratch, mono the 909's kit send */
static float dry_l[256], dry_r[256], rev[256], dly[256], tr[256], mono[256], mono2[256];   /* mono2: the second core's */
static float t0[256] POOL;
static float t1[256] X0X_NOINIT, t2[256] X0X_NOINIT;            /* (engine_init clears them) */

/* a glide applied in place to a buffer that started at zero: buf * c is 0 + buf * c exactly, so this
 * is add_glide(zeros, buf) to the bit (the same steps of c) */
__attribute__((noinline)) static void scale_glide_on(float *buf, glide_t *g, uint32_t n, int more)
{
    float c = g->cur, t = g->tgt;
    if (c == t) {
        pi32_mulk(buf, c, (int)n);
        return;
    }
    c = pi32_mulg(buf, c, t, GLIDE_A, (int)n);
    if (!more && fm_fabsf(t - c) < 1e-5f)
        c = t;
    g->cur = c;
}
static void scale_glide(float *buf, glide_t *g, uint32_t n) { scale_glide_on(buf, g, n, 0); }

/* a 303 into its buffer. Either core renders it: it touches this 303 only */
static float *bass_buf[NBASS];
static float bass_last[NBASS];            /* its last sample; a change of model eases out from it (declick.h) */
static dck_t bass_dck[NBASS];
/* a mute's gain, 1 to 0 and back in ~4 ms, on a part's samples */
NOINL static void mute_gate(float *g, int off, float *x, uint32_t n)
{
    const float to = off ? 0.0f : 1.0f, d = off ? -1.0f / 176.0f : 1.0f / 176.0f;
    uint32_t i;
    float c = *g;
    if (c == 1.0f && !off)
        return;
    for (i = 0; i < n; i++) {
        c += d;
        if (off ? c < 0.0f : c > 1.0f)
            c = to;
        x[i] *= c;
    }
    *g = c;
}
static float bass_mg[NBASS] = {1.0f, 1.0f};
/* What is muted stops at once: the sequencer plays no new hits of it, and what sounds is faded out here. Asked every
 * block; a hit played by hand on a muted part is heard (it clears its own hush). */
static uint32_t muted_was;
static void mutes_apply(void)
{
    uint32_t now = seq_silent(&seq);
    int b;
    if (now == muted_was)
        return;
    if ((now ^ muted_was) & ((1u << NDRUM) - 1u))
        drum909_hush(&d909, now & ((1u << NDRUM) - 1u));
    if ((now ^ muted_was) >> NDRUM & ((1u << NDRUM) - 1u))
        drum808_hush(&d808, now >> NDRUM & ((1u << NDRUM) - 1u));
    for (b = 0; b < NBASS; b++)
        if ((now ^ muted_was) >> (MUTE_BASS0 + b) & 1u)
            bass_hush[b] = (uint8_t)(now >> (MUTE_BASS0 + b) & 1u);
    muted_was = now;
}
__attribute__((noinline)) static void bass_piece(int b, uint32_t at, uint32_t n)      /* the samples from `at` on */
{
    float *o = bass_buf[b] + at;
    if (!n) {                                         /* (it has played already, all of it) */
        bass_idle[b] = 1;
        return;
    }
    if (bass_model[b] == BASS_RB) {
        rb303_render_ram(&rb[b], o, (int)n);                  /* (silent too: its state moves on) */
        bass_idle[b] = rb303_silent(&rb[b]);
        if (bass_idle[b]) {
            pi32_zero(o, (int)n);
        } else {
            pi32_mulk(o, RB_UNIT, (int)n);
            bass303_post(&b303[b], o, (int)n);
        }
    } else {
        bass_idle[b] = b303[b].idle;                      /* idle: the render writes zeros */
        bass303_render(&b303[b], o, (int)n);
    }
    if (!bass_idle[b])
        vel_apply(b, o, n);
    mute_gate(&bass_mg[b], bass_hush[b], o, n);
    if (bass_cut[b]) {
        bass_cut[b] = 0;
        dck_hit(&bass_dck[b], bass_last[b], o[0]);
    }
    if (bass_dck[b].o != 0.0f || bass_dck[b].e != 0.0f) {
        dck_run(&bass_dck[b], o, (int)n);
        bass_idle[b] = 0;
    }
    bass_last[b] = bass_idle[b] ? 0.0f : o[n - 1];
}
/* (the drums' pieces end there as well: the same numbers as if they were cut, without a second pass) */
static void drums_cut(uint32_t at)
{
    int b;
    for (b = 0; b < NBASS; b++)
        rbd_cut[b] = bass_end[b] > at + 1u ? (int)(bass_end[b] - 1u - at) : 0;
}
static void bass_render(int b, uint32_t at, uint32_t n)
{
    const uint32_t end = at + n;
    for (;;) {                                        /* up to where a note ends (bass_off): both 303s in the same pieces */
        uint32_t k = end + 1u;
        int c;
        for (c = 0; c < NBASS; c++)
            if (bass_end[c] > at + 1u && bass_end[c] < k + 1u)
                k = bass_end[c] - 1u;
        if (k > end)
            break;
        bass_piece(b, at, k - at);
        if (bass_end[b] == k + 1u) {
            rb303_note_off(&rb[b]);
            bass303_note_off(&b303[b]);
        }
        at = k;
        if (k == end)
            return;
        late.vb[b] |= !bass_idle[b];
    }
    bass_piece(b, at, end - at);
}

/* Who does what this stretch, by what it costs: ticks of the 24 MHz timer for 256 samples, as the parts took on the FM-1
 * (2026-12-30; the inserts' by fx_costs.h). They are fixed numbers, so the same project is shared alike every time. The
 * first core has the 909's channel, the second the 808; the 303s go where the busier core ends up with
 * least, the second also taking some of the 909's voices (many drums ringing at once were the peaks of the load).
 * Bits 0, 1: the 303s that are the second core's; bits 16 up: the 909's voices that are. Those are summed apart, so they
 * are picked alike with one core: the sound is the same, whoever renders what */
#include "fx_costs.h"
#define W_MIX 3200                      /* the first core's own: the buffers, the sends, putting the 909 together, and the timer's interrupts */
#define W_V9 88                         /* the drums' voices, for a unit of rbd_cost */
#define W_V8 87
#define W_RB 3050                       /* ReBirth's 303, resting too: it works on, unheard */
#define W_303 10400                     /* X0X's, oversampled */
#define W_CHAN 3700                     /* a machine's channel: its strip flat, its sends, its USB channels */
#define W_QUARTER 348                   /* a quarter of a percent (fx_costs.h) */
static int chan_cost(int p)             /* a part's channel, a 303's in mono */
{
    const uint8_t *c = p >= PART_303A ? FX_INS_MONO : FX_INS_COST;
    int k, w = (p >= PART_303A ? W_CHAN / 2 : W_CHAN) + mx_strip_cost(&mxm->s[p]) * W_QUARTER;
    for (k = 0; k < NINS; k++)
        w += fxins_off(&mxm->ins[p][k]) ? 0 : c[mxm->ins[p][k].now[FXI_MODEL] % FXI_NMODELS] * W_QUARTER;
    return w;
}
static int tail_cost(int p)             /* what comes after its filters */
{
    int k, w = 900 + (mxm->s[p].comp_on ? (mxm->s[p].stereo ? 7 : 8) * W_QUARTER : 0);
    for (k = 0; k < NINS; k++)
        w += fxins_off(&mxm->ins[p][k]) ? 0 : FX_INS_COST[mxm->ins[p][k].now[FXI_MODEL] % FXI_NMODELS] * (p < PART_303A ? W_QUARTER : W_QUARTER / 2);
    return w;
}
/* the same, if it runs in the coming stretch: also silent, while it rings out (part_on). Without that the core still at the
 * 909's effects got both 303s too, just after the last notes */
static int chan_now(int p, int sounds, uint32_t n) { return sounds || part_tail[p] > (int)n ? chan_cost(p) : 0; }
/* The channels' low cut and EQ in the chip's filter unit (plat_eq_start). It takes about twice as long as a core would, but the core goes on
 * meanwhile: with the next part's voice, then with the last one's compressor and inserts. So a part is played in three steps, voice and DRIVE,
 * filters, the rest, and each core (row 0 the first, 1 the second) has at most one part at its filters. Whether a part's filters go to the unit
 * (eq_use) is settled before anything is played, by what everything costs and never by what is done first: the unit rounds finer than a core,
 * and the same project has to sound the same every time, with one core or two. */
#define EQ_MIN 96u                      /* a shorter stretch isn't worth it */
#define W_EQ 740                        /* the unit, a filter over 256 samples: ticks as below */
typedef struct { mx_eqjob_t j, own; int8_t at; } eq_row_t;
static eq_row_t eq_row[2] = {{.at = -1}, {.at = -1}};
static uint8_t eq_use;                  /* bit: part */
/* (Only the parts': in the returns and Bus B the heavy setups took more with the unit than without on the FM-1, fc8890e, 2026-12-31.) */
/* Where there is nothing to do meanwhile, and the other core doesn't want the unit: it has the right side's filters but the first, and the core
 * the rest. Bits as above */
static uint8_t eq_half;
static int eq_worth(const mx_strip_t *s, int meanwhile)
{
    const int q = mx_strip_neq(s) * W_EQ;
    return q && meanwhile * 4 >= q * 3;
}
/* a strip's filters, after mx_strip_begin has said 1. use: by the unit, if there is one; 1: they are under way */
static int eq_go(eq_row_t *c, mx_strip_t *s, float *l, float *r, uint32_t n, int use, int half)
{
    int k;
    mx_strip_eq(s, l, r, (int)n, &c->j);
    if (half && !use && c->j.sides == 2 && c->j.nq > 1) {
        mx_eqjob_t *const j = &c->j;
        mx_bq_run(j->q[0], j->z[1][0], r, (int)n);
        j->sides = 1;
        j->x[0] = r;
        j->nq--;
        for (k = 0; k < j->nq; k++) {
            j->q[k] = j->q[k + 1];
            j->z[0][k] = j->z[1][k + 1];
        }
        mx_eq_hiss(j);
        use = plat_eq_start(j);
        if (!use)
            mx_eq_side(j, 0);
        mx_strip_eq(s, l, r, (int)n, &c->own);
        mx_eq_side(&c->own, 0);
        if (use)
            plat_eq_wait();
        return 0;
    }
    if (use) {
        mx_eq_hiss(&c->j);
        if (plat_eq_start(&c->j))
            return 1;
    }
    for (k = 0; k < c->j.sides; k++)
        mx_eq_side(&c->j, k);
    return 0;
}
/* n samples, m of them still to be played by the voices (late); chans: and what follows them. For the voices alone, 0 */
static uint32_t core_split(uint32_t n, uint32_t m_, int chans)
{
#define OF_M(x) ((x) * (int)m_ / (int)n)
#define CHAN(p, on) (chans ? chan_now(p, on, n) : 0)
    const int n9 = OF_M(drum909_cost(&d909) * W_V9), n8 = OF_M(drum808_cost(&d808) * W_V8), c0 = n9 + CHAN(PART_909, n9 | (chans && late.v9)),
              c1 = n8 + CHAN(PART_808, n8 | (chans && late.v8));
    int w[NBASS], voice[NBASS], b, least = 1 << 30, give = 0;
    uint32_t m, best = 0;
    for (b = 0; b < NBASS; b++) {
        const int rbm = bass_model[b] == BASS_RB;
        const int off = rbm ? rb303_silent(&rb[b]) : b303[b].idle;
        voice[b] = off ? 0 : OF_M((rbm ? W_RB : W_303) + bass303_drive_cost(&b303[b]) * 118);
        w[b] = (off ? (rbm ? OF_M(W_RB) : 0) : voice[b]) + CHAN(PART_303A + b, !off || (chans && late.vb[b]));
    }
    for (m = 0; m < 1u << NBASS; m++) {                   /* the way whose busier core has least */
        int d0 = c0 + (chans ? W_MIX : 0), d1 = c1, g;
        for (b = 0; b < NBASS; b++)
            *(m >> b & 1u ? &d1 : &d0) += w[b];
        g = d0 > d1 ? (d0 - d1) / 2 : 0;
        g = g > n9 / 2 ? n9 / 2 : g < OF_M(RBD_COST * W_V9) * 2 / 3 ? 0 : g;   /* (from there on one voice evens it out better than none, with the buffers it takes) */
        d0 = d0 - g > d1 + g ? d0 - g : d1 + g;
        if (d0 < least) {
            least = d0;
            best = m;
            give = g;
        }
    }
    if (give)
        give = give * (int)n / (int)m_;                   /* (its voices' costs: as over the whole) */
    if (!chans)
        return best | drum909_pick(&d909, give ? give / W_V9 + RBD_COST / 2 : 0) << 16;
    eq_use = 0;
    for (b = 0; n >= EQ_MIN && b < 2; b++) {              /* each core's parts in their order: whose filters go to the unit */
        const int kit = b ? PART_808 : PART_909;
        int i, v = 0, before = 0;
        for (i = 0; i < NBASS; i++)
            v += (int)(best >> i & 1u) == b ? voice[i] : 0;
        if ((b ? n8 : n9) && v && eq_worth(&mxm->s[kit], v)) {
            eq_use |= (uint8_t)(1u << kit);
            before = tail_cost(kit);
        }
        for (i = 0; i < NBASS; i++)
            if ((int)(best >> i & 1u) == b && voice[i]) {
                v -= voice[i];
                if (eq_worth(&mxm->s[PART_303A + i], before + v)) {
                    eq_use |= (uint8_t)(1u << (PART_303A + i));
                    before = tail_cost(PART_303A + i);
                } else
                    before = 0;
            }
    }
    eq_half = 0;
    if (n >= EQ_MIN && !eq_use)                           /* (one of the two: the busier's) */
        eq_half = (uint8_t)(1u << (n9 >= n8 ? PART_909 : PART_808));
    return best | drum909_pick(&d909, give ? give / W_V9 + RBD_COST / 2 : 0) << 16;
}

/* the second core's job (or the first's, after its own part, with one core): the 808 into t0..tr
 * and the 303s core_split gave it (arg bits 9, 10; bits 16 up: the 909 voices it does first); arg bit 8: not timed (the cycle counter is the
 * first core's). Nothing here is mixed: the first core does that afterwards, in one core's order */
static uint8_t d808_was_active;

/* a drum machine's mix, from its render (L, R, voice sends; mono, its kit send) */
__attribute__((noinline)) static void kit_sends(int b, const float *m, uint32_t n)
{
    add_glide(rev, m, &mix_glide[b][GL_REV], n);
    add_glide(dly, m, &mix_glide[b][GL_DLY], n);
    slot_sends(b, m, n);
    meter(b, m, mix_level[b], n);
}

/* one stretch: the 909 (into the mix, in place) here while the second core renders the 808, the
 * 303s on whichever has less to do; then those are mixed in, in the order one core always used (909, 808, 303 A,
 * 303 B): the same sums either way */
static float stem_g[NBASS];                                 /* a 303's last stem gain (its level) */
/* -------------------------------------------------------------- PERFORM --- */
/* The live layer's engine side (ui perform.c): FILL for a bar, DROP, GATE, CRUSH, OCTAVE UP, BUILD, and the
 * audio effects on the main mix (TAPE STOP, REVERSE, FREEZE, SCRATCH), which borrow the digital delay's line
 * while held (the user's choice: the main mix only, the echo pauses). In .noinit; engine_init clears it. */

#define DROP_VMUTE ((((1u << NDRUM) - 1u) & ~1u) | ((((1u << NDRUM) - 1u) & ~1u) << NDRUM))
#define KICK_VMUTE (1u | 1u << NDRUM)             /* the rest of vmute (~DROP_VMUTE reads as a ROM address to build.py) */
#define DROP_MUTE ((1u << MUTE_BASS0) | (1u << (MUTE_BASS0 + 1)))
static void perf_let_go(void)                /* DROP and BUILD, let go: at the bar, or once stopped */
{
    if (pf.drop_rel) {                       /* the mutes DROP made go; those made meanwhile stay */
        seq.mute = (seq.mute & ~DROP_MUTE) | (pf.drop_mute & DROP_MUTE);
        seq.vmute = (seq.vmute & KICK_VMUTE) | (pf.drop_vmute & DROP_VMUTE);
        seq.drop = 0;
        pf.drop_rel = 0;
    }
    if (pf.build_rel) {
        pf.build = pf.build_rel = 0;
        apply_param(T_MST, 0, MST_DJF, mot_base_snd ? mot_base_snd->v[T_MST][0][MST_DJF] : 64);
        master_details(T_MST, 0, MST_DJF);
    }
}
/* every mute and solo off. While DROP is on its own stay, and nothing comes back after them; a song's bar that has just
 * begun (bar) keeps the parts it is silent in */
static void perf_unmute(int bar)
{
    const int drop = pf.drop || pf.drop_rel;
    uint32_t m = 0;
    int p;
    if (bar && seq.song_on && seq.song && !seq.song_rec && seq.song_pos < seq.song->len)
        for (p = 0; p < NPARTS; p++)
            if (seq.song->bar[seq.song_pos].mute >> p & 1u)
                m |= seq_part_mask(p);
    pf.drop_mute = m;
    pf.drop_vmute = 0;
    seq.mute_hand = 0;
    seq.mute = m | (drop ? seq.mute & DROP_MUTE : 0u);
    seq.vmute = drop ? seq.vmute & DROP_VMUTE : 0u;
    seq.solo = 0;
    pf.unmute = 0;
}
static void s_bar(void *x)                   /* the bar starts: FILL for a bar, DROP and BUILD let go */
{
    (void)x;
    pf.bars++;
    if (late.n + wait_n)
        late.bar = (uint16_t)(late.n + wait_n + 1u);  /* (what waits is in the last bar) */
    else
        pf.gph = 0;
    if (pf.fill_arm == 1) {
        pf.fill_bar = 1;
        pf.fill_arm = 2;
    } else if (pf.fill_arm == 2) {
        pf.fill_bar = 0;
        pf.fill_arm = 0;
    }
    if (pf.unmute)
        perf_unmute(1);                      /* (before the bar's first hits) */
    perf_let_go();
}
void engine_fill_next_bar(void) { pf.fill_arm = 1; }
int engine_fill_bar(void) { return pf.fill_bar; }
int engine_bar_wrapped(void)                 /* main loop: 1 once after each bar start */
{
    static uint32_t seen;
    uint32_t b = pf.bars;
    int r = b != seen;
    seen = b;
    return r;
}
void engine_perf_drop(int on)                /* everything but the kicks, until the bar after the release */
{
    if (on && !pf.drop) {
        if (!pf.drop_rel) {                  /* (pressed again before the bar: the mutes to put back are kept) */
            pf.drop_mute = seq.mute;
            pf.drop_vmute = seq.vmute;
        }
        pf.drop_rel = 0;
        pf.drop = 1;
        seq.vmute |= DROP_VMUTE;
        seq.mute |= DROP_MUTE;
        seq.drop = DROP_VMUTE | DROP_MUTE;   /* (over the solos too) */
    } else if (!on && pf.drop) {
        pf.drop = 0;
        pf.drop_rel = 1;
    }
}
void engine_perf_gate(uint32_t parts, int amt) { pf.gate_amt = (uint8_t)amt; pf.gate_mask = parts; }
void engine_perf_crush(uint32_t parts, int amt) { pf.crush_amt = (uint8_t)amt; pf.crush_mask = parts; }
void engine_perf_octave(uint32_t parts) { pf.oct_mask = parts; }
void engine_perf_build(int on)
{
    if (on) {
        pf.build_steps = 0;
        pf.build_rel = 0;
        pf.build = 1;
    } else if (pf.build)
        pf.build_rel = 1;
}
void engine_perf_clear(void)
{
    if (pf.drop) {
        pf.drop = 0;
        pf.drop_rel = 1;
    }
    if (pf.drop_rel) {                       /* (the mutes are the caller's) */
        pf.drop_mute = 0;
        pf.drop_vmute = 0;
    }
    if (pf.build)
        pf.build_rel = 1;
    pf.let_go = 1;
}
void engine_perf_now(void) { pf.let_go = 1; }  /* (what is let go already does not wait for the bar) */
void engine_perf_unmute(int now)
{
    pf.unmute = 1;
    if (now)
        pf.let_go = 1;
}
int engine_unmuting(void) { return pf.unmute; }
static void build_step(void)                 /* the 909's step: BUILD's snare roll and its rising filter */
{
    int st = pf.build_steps++, base = mot_base_snd ? mot_base_snd->v[T_MST][0][MST_DJF] : 64, f;
    if (!pf.build)
        return;
    f = base + (st * 56) / 48;               /* three bars to the top */
    apply_param(T_MST, 0, MST_DJF, f > 122 ? 122 : f);
    if (st >= 16 || !(st & 1))               /* eighths, then sixteenths */
        s_drum(0, 0, 1, 0.3f + 0.7f * (float)(st < 32 ? st : 32) / 32.0f);   /* 909 SD */
}
/* a part's sound after its channel strip: GATE, CRUSH */
static void perf_part(int p, float *l, float *r, uint32_t n)
{
    uint32_t i;
    if (pf.gate_mask >> p & 1u) {
        uint32_t L = seq_step_q8(&seq, RATE_16) >> 8, ph = pf.gph, on = L * (64u + pf.gate_amt / 2u) / 256u;
        for (i = 0; i < n; i++, ph++) {
            float g;
            uint32_t q = L ? ph % L : 0;
            g = q < on ? 1.0f : 0.0f;
            if (q < 44u)
                g = (float)q / 44.0f;        /* 1 ms in */
            else if (q >= on && q < on + 44u)
                g = 1.0f - (float)(q - on) / 44.0f;
            l[i] *= g;
            if (r)
                r[i] *= g;
        }
    }
    if (pf.crush_mask >> p & 1u) {
        int hold = 1 + pf.crush_amt / 9;
        float steps = (float)(1 << (12 - pf.crush_amt / 13));
        for (i = 0; i < n; i++) {
            if (++pf.crush_n[p] >= hold) {
                pf.crush_n[p] = 0;
                pf.crush_hold[p][0] = (float)(int)(l[i] * steps) / steps;
                if (r)
                    pf.crush_hold[p][1] = (float)(int)(r[i] * steps) / steps;
            }
            l[i] = pf.crush_hold[p][0];
            if (r)
                r[i] = pf.crush_hold[p][1];
        }
    }
}
void engine_perf_audio(int mode, int amt)    /* main loop: an audio effect on (PA_*) or off */
{
    pf.pa_amt = (uint8_t)amt;
    pf.pa_want = (uint8_t)mode;
}
static float pa_get(uint32_t back, float f, int ch)   /* the line `back` + f frames before the write head */
{
    uint32_t L = pf.pa_len, a = (pf.pa_w + 2u * L - back) % L, b = (a + L - 1u) % L;
    return ((float)pf.pa_buf[2u * a + (uint32_t)ch] * (1.0f - f) + (float)pf.pa_buf[2u * b + (uint32_t)ch] * f) *
           (1.0f / 32768.0f);
}
static float pa_at(uint32_t k, int ch) { return (float)pf.pa_buf[2u * (k % pf.pa_len) + (uint32_t)ch] * (1.0f / 32768.0f); }
static uint32_t pa_chunk_len(uint32_t beat)  /* REVERSE's and FREEZE's chunk, as KNOB 1 has it */
{
    uint32_t c = pf.pa_mode == PA_FREEZE ? beat / (pf.pa_amt < 43 ? 4u : pf.pa_amt < 86 ? 2u : 1u)
                                         : beat / (pf.pa_amt < 64 ? 2u : 1u);
    if (c > pf.pa_len / 2u - 1u)
        c = pf.pa_len / 2u - 1u;
    return c < 256u ? 256u : c;
}
static void pa_start(uint32_t beat)
{
    pf.pa_w = pf.pa_n = 0;
    pf.pa_speed = 1.0f;
    pf.pa_fade = 0.0f;
    pf.pa_lag = 0.0f;
    pf.pa_r = 0.0f;
    pf.pa_cpos = pf.pa_cstart = 0;
    pf.pa_phase = 0;
    pf.pa_mode = pf.pa_want;
    pf.pa_chunk = pa_chunk_len(beat);
}
static void perf_audio(float *l, float *r, uint32_t n)
{
    uint32_t i, beat = seq_step_q8(&seq, RATE_16) / 256u * 4u, want = pf.pa_want;
    if (pf.pa_mode == PA_OFF) {
        if (want != PA_OFF) {                /* borrow the delay's line (or keep it, not yet given back) */
            if (!pf.pa_clear)
                fxbus_set_delay_mem(&fx, pf.dummy, PA_DUMMY_N);
            pf.pa_buf = (int16_t *)fxmem_flex(&fxm);   /* (always: STOP ECHOES may be clearing the line, not we) */
            pf.pa_len = fxm.flex_len / 4u;
            pf.pa_clear = 0;
            pa_start(beat);
        } else {
            if (pf.pa_clear) {               /* the line cleared a piece a block, then the delay has it back */
                uint32_t k = pf.pa_clear > 8192u ? 8192u : pf.pa_clear, off = fxm.flex_len - pf.pa_clear;
                pi32_clear((uint8_t *)fxmem_flex(&fxm) + off, k);
                pf.pa_clear -= k;
                if (!pf.pa_clear) {
                    fxbus_set_delay_mem(&fx, (int16_t *)fxmem_flex(&fxm), (int)(fxm.flex_len / 2u));
                    if (pf.plan_pend) {
                        pf.plan_pend = 0;
                        slots_plan();
                    }
                }
            }
            return;
        }
    } else if (want != pf.pa_mode)
        pf.pa_phase = 1;                     /* letting go: TAPE STOP spins up, the rest fade to the live mix; */
    for (i = 0; i < n; i++) {                /* another one asked for starts after it */
        float dl = l[i], dr = r[i], wl, wr, mix;
        int32_t a = (int32_t)(dl * 32767.0f), b = (int32_t)(dr * 32767.0f);
        uint32_t w = pf.pa_w;
        if (pf.pa_mode != PA_FREEZE || pf.pa_n < pf.pa_len / 2u) {   /* (FREEZE: its first beat, then no more) */
            pf.pa_buf[2u * w] = (int16_t)(a > 32767 ? 32767 : a < -32768 ? -32768 : a);
            pf.pa_buf[2u * w + 1u] = (int16_t)(b > 32767 ? 32767 : b < -32768 ? -32768 : b);
        }
        switch (pf.pa_mode) {
        case PA_TAPESTOP: {                  /* the reader slows to a stop (over the amount), then on release
                                              * spins up again and hands back to the live mix. pa_r: how far it
                                              * is behind the live mix, frames */
            float t = 0.15f + (float)pf.pa_amt / 127.0f * 1.35f;   /* seconds to a stop */
            float most = (float)(pf.pa_n < pf.pa_len - 2u ? pf.pa_n : pf.pa_len - 2u);
            if (!pf.pa_phase)
                pf.pa_speed -= 1.0f / (t * (float)FS);
            else
                pf.pa_speed += 1.0f / (0.25f * (float)FS);
            if (pf.pa_speed < 0.0f)
                pf.pa_speed = 0.0f;
            if (pf.pa_speed > 1.0f)
                pf.pa_speed = 1.0f;
            pf.pa_r += 1.0f - pf.pa_speed;
            if (pf.pa_r > most)
                pf.pa_r = most;
            {
                float g = pf.pa_speed < 0.5f ? pf.pa_speed * 2.0f : 1.0f;   /* slowing to nothing: quieter, */
                uint32_t k = (uint32_t)pf.pa_r;                             /* no held sample (DC) at the end */
                wl = pa_get(k, pf.pa_r - (float)k, 0) * g;
                wr = pa_get(k, pf.pa_r - (float)k, 1) * g;
            }
            if (pf.pa_phase && pf.pa_speed >= 1.0f)
                pf.pa_fade += 1.0f / 441.0f; /* up to speed: 10 ms to the live mix */
            break;
        }
        case PA_REVERSE: {                   /* each chunk played backwards while the next is recorded */
            uint32_t c = pf.pa_chunk, q = pf.pa_cpos;
            if (pf.pa_n < c) {               /* (nothing recorded yet: the live mix, faded out at the chunk's end) */
                float g = c - pf.pa_n < 88u ? (float)(c - pf.pa_n) / 88.0f : 1.0f;
                wl = dl * g;
                wr = dr * g;
            } else {
                float g = 1.0f;
                if (q < 88u)
                    g = (float)q / 88.0f;
                else if (c - q < 88u)
                    g = (float)(c - q) / 88.0f;
                wl = pa_at(pf.pa_cstart + c - 1u - q, 0) * g;
                wr = pa_at(pf.pa_cstart + c - 1u - q, 1) * g;
            }
            if (++pf.pa_cpos >= c) {
                uint32_t nc = pa_chunk_len(beat);
                pf.pa_cpos = 0;
                if (pf.pa_n + 1u >= nc)      /* the length KNOB 1 has now (when that much is recorded) */
                    pf.pa_chunk = nc;
                pf.pa_cstart = (w + pf.pa_len + 1u - pf.pa_chunk) % pf.pa_len;   /* the chunk just recorded */
            }
            if (pf.pa_phase)
                pf.pa_fade += 1.0f / 220.0f;
            break;
        }
        case PA_FREEZE: {                    /* the first chunk after the press, again and again */
            uint32_t c = pf.pa_chunk;
            if (pf.pa_n < c) {
                float g = c - pf.pa_n < 44u ? (float)(c - pf.pa_n) / 44.0f : 1.0f;
                wl = dl * g;
                wr = dr * g;
            } else {
                uint32_t q = pf.pa_cpos;
                float g = q < 44u ? (float)q / 44.0f : c - q < 44u ? (float)(c - q) / 44.0f : 1.0f;
                wl = pa_at(q, 0) * g;
                wr = pa_at(q, 1) * g;
                if (++pf.pa_cpos >= c) {
                    uint32_t nc = pa_chunk_len(beat);
                    pf.pa_cpos = 0;
                    if (pf.pa_n + 1u >= nc)
                        pf.pa_chunk = nc;
                }
            }
            if (pf.pa_phase)
                pf.pa_fade += 1.0f / 220.0f;
            break;
        }
        default: {                           /* PA_SCRATCH: the reader chases a lag the amount sets (KNOB 1) */
            float target = (float)pf.pa_amt / 127.0f * (float)beat;
            uint32_t k;
            if (target > (float)pf.pa_len * 0.9f)
                target = (float)pf.pa_len * 0.9f;
            if (target > (float)pf.pa_n)
                target = (float)pf.pa_n;
            pf.pa_lag += (target - pf.pa_lag) * 0.0008f;   /* the platter's inertia */
            k = (uint32_t)pf.pa_lag;
            wl = pa_get(k, pf.pa_lag - (float)k, 0);
            wr = pa_get(k, pf.pa_lag - (float)k, 1);
            if (pf.pa_phase)
                pf.pa_fade += 1.0f / 441.0f;
            break;
        }
        }
        pf.pa_w = (w + 1u) % pf.pa_len;
        if (pf.pa_n < 0x7FFFFFFFu)
            pf.pa_n++;
        mix = pf.pa_fade < 1.0f ? pf.pa_fade : 1.0f;
        l[i] = wl + (dl - wl) * mix;
        r[i] = wr + (dr - wr) * mix;
        if (pf.pa_fade >= 1.0f) {            /* handed back: clear the line, then the delay has it */
            pf.pa_mode = PA_OFF;
            pf.pa_clear = fxm.flex_len;
            break;
        }
    }
}

/* Bus B: runs while anything sends to it, and 2 s after (its compressor lets go) */
#define BUSB_HOLD 88200u
static int busb_on;                                         /* this stretch */
static void busb_plan(uint32_t n)
{
    int p, live = 0;
    for (p = 0; p < NPARTS; p++)
        live |= mxm->busb_snd[p] > 0.0f;
    for (p = 0; p < NRET; p++)
        live |= mxm->ret_snd[p][NRET] > 0.0f;
    if (live)
        mxm->busb_hold = BUSB_HOLD;
    else
        mxm->busb_hold = mxm->busb_hold > n ? mxm->busb_hold - n : 0u;
    busb_on = mxm->busb_hold > 0u;
    if (busb_on) {
        buf_clear(mxm->bl, n);
        buf_clear(mxm->br, n);
    }
}
/* a part's send to Bus B: l, r after its level and pan (stereo parts), or its mono signal (r = 0) */
NOINL static void busb_feed(int p, const float *l, const float *r, uint32_t n)
{
    if (!busb_on)
        return;
    add_glide(mxm->bl, l, &mxm->bsg[p][0], n);
    add_glide(mxm->br, r ? r : l, &mxm->bsg[p][1], n);
}
static void parts_there(void);
/* a return strip, after its effect made (l, r): EQ, fader and pan in place, then its sends (post-fader)
 * to the effects after it and to Bus B; m: scratch for the mono send */
/* o: from there in the stretch, l and r already; more: it goes on in the next call */
static void ret_strip(int k, float *l, float *r, float *m, uint32_t o, uint32_t n, int more)
{
    mx_strip_t *s = &mxm->ret[k];
    float gl, gr;
    int to, any = 0;
    mx_strip_process_on(s, l, r, (int)n, more);
    if (!o) {
        mx_strip_fader(s, &gl, &gr);
        glide_set(&mxm->rg[k][0], gl);
        glide_set(&mxm->rg[k][1], gr);
        for (to = 0; to < NRET + 2; to++)
            glide_set(&mxm->rs[k][to], mxm->ret_snd[k][to < NRET ? to : NRET]);
    }
    scale_glide_on(l, &mxm->rg[k][0], n, more);
    scale_glide_on(r, &mxm->rg[k][1], n, more);
    for (to = 0; to < NRET; to++) {
        any |= mxm->rs[k][to].cur != 0.0f || mxm->rs[k][to].tgt != 0.0f;
    }
    if (k == RET_C && (any || busb_on))
        parts_there();
    if (any) {
        buf_mid(m, l, r, n);
        for (to = 0; to < NRET; to++) {
            float *dst = to == RET_A ? rev : to == RET_B ? dly
                         : mxm->slot[to - RET_C].model != FXS_OFF ? mxm->snd[to - RET_C] : 0;
            if (dst && engine_ret_sends_to(k, to))
                add_glide_on(dst + o, m, &mxm->rs[k][to], n, more);
        }
    }
    if (busb_on) {
        add_glide_on(mxm->bl + o, l, &mxm->rs[k][NRET], n, more);
        add_glide_on(mxm->br + o, r, &mxm->rs[k][NRET + 1], n, more);
    }
}
/* a return that changes nothing: flat, unity, centred, no sends (the mix is then X0X's, bit for bit) */
static int ret_neutral(int k)
{
    mx_strip_t *s = &mxm->ret[k];
    int to;
    if (!mx_strip_flat(s))
        return 0;
    if (s->pot[MXS_MUTE] || s->pot[MXS_FADER] != 100 || s->pot[MXS_PAN] != 64)
        return 0;
    if ((mxm->rg[k][0].cur >= 0.0f && mxm->rg[k][0].cur != 1.0f) || (mxm->rg[k][1].cur >= 0.0f && mxm->rg[k][1].cur != 1.0f))
        return 0;                                 /* (cur < 0: never run, nothing to glide from) */
    for (to = 0; to < NRET + 2; to++)
        if (mxm->rs[k][to].cur != 0.0f || mxm->rs[k][to].tgt != 0.0f || (to <= NRET && mxm->ret_snd[k][to] > 0.0f))
            return 0;
    s->seen = 1;                                  /* (heard as it is: a knob turned from here on glides) */
    return 1;
}

/* Saving stops the audio (a flash erase runs with interrupts off), so the main loop saves only when nothing is
 * heard (ui.c save_clear). engine_quiet_ms: how long nothing has been: the mix under -80 dBFS before the master,
 * whose makeup would lift it, and the output under -60. engine_hush: fade everything out for a save that cannot
 * wait, the USB stems too, and back in after it. */
static volatile uint32_t hush_n;               /* samples since the fade out ended */
static volatile uint8_t hush_req;
static float hush_a = 1.0f, hush_b = 1.0f;     /* this block's gain, from and to */
static float hush_at, hush_step;               /* the stems': at this stretch's start, a sample's step */
volatile uint32_t eng_notes_in;                /* MIDI notes that came in */
uint32_t engine_quiet_ms(void) { return quiet_n / 44u; }
void engine_hush(int on) { hush_req = (uint8_t)(on != 0); }
int engine_hushed(void) { return hush_n >= HUSH_FRAMES; }
/* STOP: the echoes left ringing were lifted by the compressors, which let go once the drums had stopped (a kick's
 * echo came out near full level). So the compressors hold until something new sounds, or nothing does; and the
 * echoes (the delay, and the slots' echo models) fade out over STOP_FADE samples and stay out as long, unless
 * GLO > STOP ECHOES lets them ring. Reverbs ring on either way. */
#define STOP_FADE 13230u                       /* 0.3 s */
static volatile uint8_t stop_ring;             /* STOP ECHOES: RING */
static uint8_t stop_fade, echo_up = 1;         /* the echoes are faded, or fading; on their way back up */
static uint32_t stop_n;                        /* samples since the stop, up to STOP_FADE */
static uint32_t trig_at;                       /* trig_n as the stop found it */
static float echo_g = 1.0f;                    /* the echoes' gain */
void engine_stop_ring(int on) { stop_ring = (uint8_t)(on != 0); }
static void stop_tick(uint32_t n);
static int echo_model(int m) { return m == FXS_BBD || m == FXS_ECHO || m == FXS_TAPE || m == FXS_EP3; }
/* an echo's return, faded: from echo_g on. Down in STOP_FADE samples; back up at once for PLAY or a new note */
#define ECHO_STEP (echo_up ? 1.0f / 256.0f : -1.0f / (float)STOP_FADE)
static float echo_at[NRET];                    /* a return's, played in pieces: where the last one left it */
static void echo_fade(int k, float *l, float *r, uint32_t o, uint32_t n)
{
    const float d = ECHO_STEP;
    float g = o ? echo_at[k] : echo_g;
    uint32_t i;
    for (i = 0; i < n; i++) {
        g = fm_clampf(g + d, 0.0f, 1.0f);
        l[i] *= g;
        r[i] *= g;
    }
    echo_at[k] = g;
}
static float peak_of(const float *l, const float *r, uint32_t n) { return pi32_loudest(l, r, (int)n); }
NOINL static void stem_out(uint32_t ch, uint32_t nc, const float *l, const float *r, float g0, float g1, uint32_t n)
{
    plat_usb_stem(ch, nc, l, r, g0 * hush_at, g1 * (hush_at + hush_step * (float)n), n);
}

static float *ret_buf[NRET][2];               /* where each return plays, before it is mixed */
/* The returns and Bus B on both cores. Each plays into buffers of its own, and the first core mixes them afterwards, always
 * in the same order: C, D, the delay, the reverb, Bus B. One that sends to another plays before it on the same core, so
 * the sound is the same to the bit however they are shared. rets_split: the ones for the second core (bit: RET_A..D),
 * whatever leaves the longer side shortest by what they cost (fx_costs.h); Bus B is always the first core's. */
static uint32_t ins_cost(int p, int k)
{
    const fxins_t *s = &mxm->ins[p][k];
    return FX_INS_COST[s->pot[FXI_MODEL]] + (s->pot[FXI_MODEL] == FXI_OTT ? 6u : 0u);    /* (OTT on a sudden hit, where it counts: its level runs through its curve then) */
}
static int heard(const float *x, uint32_t n)
{
    while (n--)
        if (*x++ != 0.0f)
            return 1;
    return 0;
}
/* The returns, Bus B, the mix and the mix's end in slices: each step plays the stretch in pieces of RET_N samples, and what comes after it starts
 * as soon as its first piece is there, on the other core. rets_plan makes both cores' timetables from what each step costs; rets_slices goes
 * through one, waiting for a piece it needs where the timetable was wrong. ret_done says how many pieces of each have played, a line of it for each
 * core to write. Whoever plays a piece, each step sees every sample in order: the same sound. */
#define RET_N 64u
#define RET_PLACES (NRET + 1)                                /* the returns in their order, then Bus B */
#define ST_MIX RET_PLACES                                    /* the mix, left and right */
#define ST_TAIL (ST_MIX + 2)                                 /* the mix's end: the FX page's, two inserts, the bus compressor, the master */
#define RET_STEPS (ST_TAIL + 5)
#define ST_PRE RET_STEPS                                     /* the second core's first, whole: the parts into the mix and the sends (parts_pre) */
#define ST_SC (ST_PRE + 1)                                   /* the first core's: slot C's sends (sends_c). They read mono2, which the second core's returns write over */
#define ST_FX (ST_SC + 1)                                   /* and the next: the FX stem's two sides, whole, once they are mixed, by whichever core is through first (rets_plan) */
static uint8_t fx_late POOL;                                     /* they wait for that */
static uint8_t parts_late POOL;                                   /* the parts are mixed in there */
static volatile uint32_t ret_done[2][16] __attribute__((aligned(64)));
static uint8_t tail_go, tail_fx;                             /* the slices are the mix's end alone (tail_run); the FX page's end is in it */
#define TT (tail_go ? 1 : parts_late ? 2 : 0)
static struct { uint16_t w[RET_STEPS], needs[RET_STEPS + 1], n, took; uint8_t p[2][RET_STEPS * 4 + 2]; } ret_tt[3] X0X_NOINIT;
                                    /* the timetables (1: the mix's end alone, 2: with parts_late; engine_init clears them) and what they were made from; p: step | piece << 4 | how many more pieces with it << 6; 0xFF: the end */
static uint8_t rets_plain;                                   /* the reverb's and the delay's strips that change nothing (bit) */
#define RETS_SLICED 0x100u
#define W_PRE 9u                                              /* ST_PRE */
#define W_SIDE 8u                                             /* a side of the mix with its Dist */
#define W_FXS 2u                                              /* and its USB stem */
#define RETS_ONE 0x200u                                      /* in slices, the mix and its end with them */
/* slot C may have begun before the parts were mixed: they come first where both go (the same sum, and never both cores at it) */
static void parts_there(void)
{
    if (parts_late)
        plat_cpu2_see(&ret_done[0][ST_PRE], &ret_done[1][ST_PRE], 4u);
}
static uint32_t ret_have(int i) { return ret_done[0][i] > ret_done[1][i] ? ret_done[0][i] : ret_done[1][i]; }
/* w: what a piece of each step costs (0: it has none); nd: which steps must have played the same piece before it (bits, only earlier ones). The core
 * that is free first takes, of the pieces that could start soonest, the one with most to come after it */
NOINL static uint32_t rets_plan(const uint16_t *w, const uint16_t *nd, uint32_t n);
static uint32_t rets_plan(const uint16_t *w, const uint16_t *nd, uint32_t n)
{
    const int tt = TT, np = (int)((n + RET_N - 1u) / RET_N);
    uint32_t end[RET_STEPS][4], t[2] = {0, 0}, from[RET_STEPS], after[RET_STEPS], top[RET_STEPS];
    int next[RET_STEPS], at[2] = {0, 0}, i, j, c, left = 0, same = ret_tt[tt].n == n;
    uint32_t alone = (1u << RET_PLACES) - 1u;                /* the places that feed none and are fed by none: in longer pieces, which cost less */
    for (i = 0; i < RET_STEPS; i++) {
        ret_done[0][i] = 0;
        ret_done[1][i] = w[i] ? 0u : 4u;                     /* (nothing there: played) */
        same &= ret_tt[tt].w[i] == w[i] && ret_tt[tt].needs[i] == nd[i];
        ret_tt[tt].w[i] = w[i];
        ret_tt[tt].needs[i] = nd[i];
        next[i] = w[i] ? 0 : np;
        left += w[i] ? np : 0;
        after[i] = top[i] = 0;
        from[i] = nd[i] >> ST_PRE & 1u ? W_PRE * (uint32_t)np : 0;
        if (!w[i])
            alone &= ~(1u << i);
        else if (i < RET_PLACES && nd[i] & (1u << ST_PRE) - 1u)
            alone &= ~(nd[i] | 1u << i);
    }
    ret_done[0][ST_PRE] = 0;
    ret_done[0][ST_SC] = 0;
    ret_done[1][ST_PRE] = ret_done[1][ST_SC] = parts_late ? 0u : 4u;
    fx_late = w[ST_MIX] != 0;
    for (i = 0; i < 2; i++) {
        ret_done[0][ST_FX + i] = 0;
        ret_done[1][ST_FX + i] = fx_late ? (uint32_t)np - 1u : 4u;   /* (as if it were a last piece: it waits for the mix's) */
    }
    if (same)                                                /* (it takes half a percent: only when something has changed) */
        return ret_tt[tt].took;
    ret_tt[tt].n = (uint16_t)n;
    for (i = RET_STEPS - 1; i >= 0; i--) {                   /* the longest way from a piece's start to the end: its own and what waits for it, */
        after[i] += w[i];                                    /* and the dearest step on it once more for each piece to come */
        top[i] = top[i] > w[i] ? top[i] : w[i];
        for (j = 0; j < i; j++)
            if (nd[i] >> j & 1u) {
                after[j] = after[j] > after[i] ? after[j] : after[i];
                top[j] = top[j] > top[i] ? top[j] : top[i];
            }
    }
    if (parts_late) {
        ret_tt[tt].p[1][at[1]++] = ST_PRE | 3u << 6;
        t[0] = 2u * (uint32_t)np;                            /* (the first core: sends_c) */
        t[1] = W_PRE * (uint32_t)np;
    }
    while (left) {
        uint32_t least = ~0u, most = 0;
        int best = 0, k, m = 1;
        c = t[1] < t[0];
        for (i = 0; i < RET_STEPS; i++) {
            uint32_t at_ = from[i] > t[c] ? from[i] : t[c], len;
            if (at_ > least || (k = next[i]) == np)
                continue;
            for (j = 0; j < i; j++)
                if (nd[i] >> j & 1u && w[j]) {
                    if (next[j] <= k)
                        break;
                    at_ = end[j][k] > at_ ? end[j][k] : at_;
                }
            len = after[i] + (uint32_t)(np - 1 - k) * top[i];
            if (j == i && (at_ < least || (at_ == least && len > most))) {
                least = at_;
                most = len;
                best = i;
            }
        }
        k = next[best];
        if (alone >> best & 1u) {                            /* whole, the last one of each core in halves: what comes after starts sooner */
            for (i = j = 0; i < RET_PLACES; i++)
                j += (alone >> i & 1u) && !next[i];
            m = j > 2 ? np : 2;
            m = m > np - k ? np - k : m;
        }
        ret_tt[tt].p[c][at[c]++] = (uint8_t)(best | k << 4 | (m - 1) << 6);
        t[c] = from[best] = least + w[best] * (uint32_t)m;
        next[best] += m;
        left -= m;
        for (; m; m--)
            end[best][k++] = t[c];
    }
    for (i = 0; fx_late && i < 2; i++) {
        c = t[1] < t[0];
        if (at[c] < RET_STEPS * 4 + 1)                       /* (else slices_run plays it) */
            ret_tt[tt].p[c][at[c]++] = (uint8_t)((ST_FX + i) | (np - 1) << 4);
        t[c] += 8u * W_FXS * (uint32_t)np;
    }
    ret_tt[tt].p[0][at[0]] = ret_tt[tt].p[1][at[1]] = 0xFF;
    return ret_tt[tt].took = (uint16_t)((t[0] > t[1] ? t[0] : t[1]) / (uint32_t)np);
}
static void tail_steps(uint16_t *w, uint16_t *nd, uint32_t first);
NOINL static uint32_t rets_split(uint32_t used, uint32_t n, int one);
/* one: the block's one stretch, and nothing happens at its end: the mix and its end may come with the returns */
static uint32_t rets_split(uint32_t used, uint32_t n, int one)
{
    uint32_t w[NRET], loud[NRET], tied[NRET] = {0, 0, 0, 0}, m, best = 0, most = ~0u;
    int k, to, any = 0, feeds = 0;
    const uint32_t bus = busb_on ? 14u + ins_cost(NPARTS + 1, 0) + ins_cost(NPARTS + 1, 1) : 0u;
    for (k = 0; k < NRET; k++) {
        w[k] = !(used >> k & 1u) ? 0u : 1u + (k == RET_A ? 30u : k == RET_B ? 20u : FX_SLOT_COST[mxm->slot[k - RET_C].model])
                                        + (uint32_t)mx_strip_cost(&mxm->ret[k]);
        for (to = 0; to < NRET + busb_on; to++)
            if (mxm->ret_snd[k][to] > 0.0f || mxm->rs[k][to].cur > 0.0f || mxm->rs[k][to].tgt > 0.0f
                || (to == NRET && (mxm->rs[k][NRET + 1].cur > 0.0f || mxm->rs[k][NRET + 1].tgt > 0.0f)))
                tied[k] |= 1u << to;
        feeds |= tied[k] != 0;
        loud[k] = w[k];
    }
    if (fx.room.quiet >= FX_RM_QUIET && !parts_late && !heard(rev, n))  /* (the first hit after a silence wakes it; not known yet with parts_late) */
        w[RET_A] = 2u;
    if (fx.dl_quiet >= fx.dlen && !parts_late && !heard(dly, n))
        w[RET_B] = 2u;
    for (k = 0; k < NRET; k++)
        any += w[k] > 2u;
    rets_plain = (uint8_t)(ret_neutral(RET_A) << RET_A | ret_neutral(RET_B) << RET_B);
    if ((any < 2 || feeds) && (stop_fade || rets_plain != 3))   /* (as it always sounded) */
        rets_plain = 0;
    for (m = 0; m < 1u << NRET; m++) {
        uint32_t here = bus, there = 0;
        for (k = 0; k < NRET; k++) {
            *(m >> k & 1u ? &there : &here) += w[k];
            if (tied[k] & (m >> k & 1u ? ~m & 31u : m))      /* what it sends to is on the other core */
                break;
        }
        here = here > there ? here : there;
        if (k == NRET && here < most) {
            most = here;
            best = m;
        }
    }
    best = fx.seen ? best & used : 0;                    /* (the very first stretch: the room and the delay both say so) */
    if (fx.dirty)
        fxbus_part(&fx);
    if ((feeds || one) && fx.seen && n > RET_N) {
        uint16_t c[RET_STEPS] = {0}, nd[RET_STEPS] = {0};    /* in eighths of the weights above */
        uint32_t t[RET_PLACES], all = 0;
        for (m = 0; m < RET_PLACES; m++) {                   /* what feeds it, and what adds to the same buffer before it */
            k = m == NRET ? NRET : m < 2 ? RET_C + (int)m : NRET - 1 - (int)m;
            c[m] = (uint16_t)(8u * (m == NRET ? bus : loud[k]));         /* (as if it sounds: a timetable that stays as it is costs nothing) */
            t[m] = m == NRET ? 0u : (tied[k] >> RET_C & 3u) | (tied[k] >> RET_B & 1u) << 2 | (tied[k] >> RET_A & 1u) << 3 | (tied[k] >> NRET & 1u) << NRET;
            for (k = 0; k < (int)m; k++)
                nd[m] |= (uint16_t)(((t[k] >> m & 1u) | ((t[k] & t[m]) != 0)) << k);
            all |= (uint32_t)(c[m] != 0) << m;
        }
        if (one) {
            c[ST_MIX] = c[ST_MIX + 1] = 8u * W_SIDE;
            nd[ST_MIX] = nd[ST_MIX + 1] = (uint16_t)all;
            const uint8_t was = parts_late;
            uint16_t nl[RET_STEPS];
            tail_fx = 1;
            tail_steps(c, nd, 3u << ST_MIX);
            for (m = 0; m < RET_STEPS; m++)                   /* (slot C waits for the parts only where it goes on: ret_strip) */
                nl[m] = (uint16_t)(nd[m] | (m >= ST_TAIL ? 0u : (m ? 1u << ST_PRE : 0u) | 1u << ST_SC));
            parts_late = 1;                                   /* (made while the reverb and the delay still sleep, not in the block that wakes them) */
            rets_plan(c, nl, n);
            parts_late = was;
            if (!was)
                rets_plan(c, nd, n);
            return RETS_ONE;
        }
        if (rets_plan(c, nd, n) * 17u < most * 8u * 16u)     /* (a piece costs a little more than its part of the whole) */
            return RETS_SLICED;
    }
    return best;
}
/* the return at place i of that order, or Bus B (after them): the samples o to o + n of the stretch; more: it goes on. A
 * return's strip and its sends come with it. m: a buffer to work in, the core's own */
static inline __attribute__((always_inline)) void ret_fx(int k, uint32_t o, uint32_t n, int more);
NOINL static void ret_play(int i, float *m, uint32_t o, uint32_t n, int more)
{
    const int k = i < 2 ? RET_C + i : NRET - 1 - i;     /* C, D, the delay, the reverb: RET_POS */
    if (i == NRET) {
        float *const l = mxm->bl + o, *const r = mxm->br + o;
        mx_strip_process_on(&mxm->busb, l, r, (int)n, more);
        for (i = 0; i < NINS; i++)
            fxins_process_at(&mxm->ins[NPARTS + 1][i], l, r, (int)n, (int)o, more);
        return;
    }
    ret_fx(k, o, n, more);
    if (!(rets_plain >> k & 1u))
        ret_strip(k, ret_buf[k][0] + o, ret_buf[k][1] + o, m, o, n, more);
}
/* its effect alone */
static inline __attribute__((always_inline)) void ret_fx(int k, uint32_t o, uint32_t n, int more)
{
    float *const l = ret_buf[k][0] + o, *const r = ret_buf[k][1] + o;
    if (k == RET_A) {
        fxbus_ret_room_on(&fx, rev + o, l, r, (int)n, more);
    } else if (k == RET_B) {
        fxbus_ret_delay_on(&fx, dly + o, l, r, (int)n, more);
    } else {
        buf_clear(l, n);
        buf_clear(r, n);
        fxslot_process_on(&mxm->slot[k - RET_C], mxm->snd[k - RET_C] + o, l, r, (int)n, more);
    }
    if (stop_fade && (k == RET_B || (k != RET_A && echo_model(mxm->slot[k - RET_C].model))))
        echo_fade(k, l, r, o, n);
}
static void rets_run(uint32_t which, float *m, uint32_t n)
{
    int i;
    for (i = 0; i < NRET; i++)
        if (which >> (i < 2 ? RET_C + i : NRET - 1 - i) & 1u)
            ret_play(i, m, 0, n, 0);
}
static uint8_t tail_with[5];
static int tail_at;                                       /* where in the block fxins_clock's place is: its last stretch */
static float *tail_l, *tail_r, tail_vol, tail_bus, tail_mst, tail_pk;   /* (.._bus, _mst: the meters, once a block; _pk: the peak before it) */
static void tail_part(uint32_t i, uint32_t o, uint32_t k, int more)
{
    float *const l = tail_l + o, *const r = tail_r + o;
    uint32_t from = i;
    while (from && !tail_with[from - 1u])
        from--;
    for (; from <= i; from++)
        if (from == 0) {
            if (tail_fx)
                fxbus_tail_st(&fx, l, r, (int)k, 2, more);
            tail_pk = fm_maxf(tail_pk, peak_of(l, r, k));
        } else if (from <= NINS)
            fxins_process_at(&mxm->ins[NPARTS][from - 1u], l, r, (int)k, (int)o - tail_at, more);
        else if (from == NINS + 1u)
            tail_bus = fm_maxf(tail_bus, mx_buscomp_run(&mxm->bus, l, r, (int)k));
        else
            tail_mst = fm_maxf(tail_mst, master_run(&mst, l, r, (int)k, tail_vol));
}
static void mix_piece(uint32_t c, uint32_t o, uint32_t n, int more);
static void fx_stem(uint32_t c, uint32_t o, uint32_t n);
static void parts_pre(uint32_t n);
static void sends_c(uint32_t n);
static void ret_slice(int c, uint32_t e, uint32_t n)
{
    const uint32_t i = e & 15u, k = e >> 4 & 3u, end = k + 1u + (e >> 6), o = k * RET_N, most = end * RET_N - o, m = n - o < most ? n - o : most;
    const int more = n - o > most;
    if (i < RET_PLACES)
        ret_play((int)i, c ? mono2 : mono, o, m, more);
    else if (i < ST_TAIL)
        mix_piece(i - ST_MIX, o, m, more);
    else if (i == ST_PRE)
        parts_pre(n);
    else if (i >= ST_FX)
        fx_stem(i - ST_FX, 0, n);
    else
        tail_part(i - ST_TAIL, o, m, more);
    plat_cpu2_say(&ret_done[c][i], end);
}
/* core c's timetable. A piece it needs that never comes (the other core has given up): it stops there */
static void rets_slices(uint32_t arg)
{
    const uint32_t c = arg >> 16, n = arg & 0xFFFFu;
    const int tt = TT;
    const uint8_t *p = ret_tt[tt].p[c];
    for (; *p != 0xFF; p++) {
        const uint32_t i = *p & 15u, k = *p >> 4 & 3u;
        uint32_t j, needs = i < ST_FX ? ret_tt[tt].needs[i] : 1u << (ST_MIX + i - ST_FX);
        int there = !k || plat_cpu2_see(&ret_done[0][i], &ret_done[1][i], k);
        for (j = 0; there && needs; j++, needs >>= 1)
            if (needs & 1u)
                there = plat_cpu2_see(&ret_done[0][j], &ret_done[1][j], k + 1u);
        if (!there)
            break;
        ret_slice((int)c, *p, n);
    }
}
/* both timetables, and what the second core left, had it failed (or with one core: all of it) */
NOINL static void slices_run(uint32_t n)
{
    uint32_t i;
    int b;
    if (n > RET_N && plat_cpu2_on()) {
        const int on2 = plat_cpu2_run(rets_slices, 1u << 16 | n);
        if (parts_late) {
            sends_c(n);
            plat_cpu2_say(&ret_done[0][ST_SC], 4u);
        }
        rets_slices(n);
        if (on2)
            plat_cpu2_wait();
    }
    if (!ret_have(ST_PRE))
        ret_slice(0, ST_PRE | 3u << 6, n);
    parts_late = 0;
    for (i = 0; i * RET_N < n; i++)
        for (b = 0; b < RET_STEPS; b++)
            if (ret_have(b) <= i)
                ret_slice(0, (uint32_t)b | i << 4, n);
    for (b = ST_FX; b < ST_FX + 2; b++)
        if (ret_have(b) < i)
            ret_slice(0, (uint32_t)b | (i - 1u) << 4, n);
    fx_late = 0;
}
static void rets_job(uint32_t arg) { rets_run(arg >> 8, mono2, arg & 0xFFu ? arg & 0xFFu : 256u); }

/* a stem's 1.0 in 16-bit USB steps: 15 dB under full scale, OUT LOUD or not (an accented 909 kick peaks at
 * 2.4 and a full kit in 16ths just over 4, and the stems have no limiter: at the main's scale they clipped) */
#define STEM_UNIT 5793.0f
/* What each part does alone: its strip, inserts and PERFORM effects, its level and its USB stem, on whichever core
 * played it. Then the first core mixes the parts, always in the same order, so the sound is the same to the bit. */
static uint8_t part_live[NPARTS];          /* it is in this stretch's mix */
static void mono_chain(int p, float *x, uint32_t n)     /* what comes after its strip */
{
    const float g = mix_level[p];
    strip_inserts(p, x, 0, n);
    perf_part(p, x, 0, n);
    mix_targets(p, g);
    meter(p, x, g, n);
}
static void kit8_chain(uint32_t n);
static void kit9_chain(uint32_t n);
static float *part_l(int p) { return p == PART_909 ? dry_l : p == PART_808 ? t0 : bass_buf[p - PART_303A]; }
static float *part_r(int p) { return p == PART_909 ? dry_r : p == PART_808 ? tr : 0; }
/* a part after its filters; eq: they were played apart */
static void part_rest(int p, int eq, uint32_t n)
{
    if (eq)
        mx_strip_end(&mxm->s[p], part_l(p), part_r(p), (int)n);
    if (p == PART_909)
        kit9_chain(n);
    else if (p == PART_808)
        kit8_chain(n);
    else
        mono_chain(p, bass_buf[p - PART_303A], n);
}
/* The parts' USB stems: whichever core is through with its parts first takes them, one after the other (each part's is there once all else it does
 * is done, and is read before the parts are mixed) */
static cpu2_line_t stem_w[2] POOL;
static void stem_play(int p, uint32_t n)
{
    if (p < PART_303A || p >= PART_303A + NBASS)      /* a kit (the mix holds only the 909 so far) */
        stem_out(p == PART_909 ? USB_CH_909 : USB_CH_808, 2, part_l(p), part_r(p), STEM_UNIT, STEM_UNIT, n);
    else {                                            /* a mono part: its level, no pan (stem_g: the last stretch's) */
        const float g = mix_level[p];
        stem_out(USB_CH_BASS1 + (uint32_t)(p - PART_303A), 1, part_l(p), 0, stem_g[p - PART_303A] * STEM_UNIT, g * STEM_UNIT, n);
        stem_g[p - PART_303A] = g;
    }
}
static void stems_take(uint32_t c, uint32_t n)
{
    int p;
    for (p = 0; p < NPARTS; p++)
        if (plat_cpu2_take(stem_w, c, 1u << p)) {
            stem_play(p, n);
            plat_cpu2_say(&stem_w[c].done, stem_w[c].done | 1u << p);
        }
}
static void stem_there(const eq_row_t *c, int p)
{
    cpu2_line_t *const w = &stem_w[c - eq_row];
    plat_cpu2_say(&w->ready, w->ready | 1u << p);
}
/* A part whose voice has been played (p < 0: none): its strip and all that follows, or those of the part before it on this core, while the unit
 * has this one's filters */
static void part_go(eq_row_t *c, int p, uint32_t n)
{
    float *l = p < 0 ? 0 : part_l(p), *r = p < 0 ? 0 : part_r(p);
    const int eq = p >= 0 && mx_strip_begin(&mxm->s[p], l, r, (int)n), was = c->at;
    int on = 0;
    if (was >= 0)
        plat_eq_wait();
    c->at = -1;
    if (eq && (on = eq_go(c, &mxm->s[p], l, r, n, eq_use >> p & 1, eq_half >> p & 1)) != 0)
        c->at = (int8_t)p;
    if (was >= 0) {
        part_rest(was, 1, n);
        stem_there(c, was);
    }
    if (p >= 0 && !on) {
        part_rest(p, eq, n);
        stem_there(c, p);
    }
}
/* The 808 and the 303s into the mix (dry_l, dry_r, Bus B) and into the sends (rev, dly, C, D): two jobs that share no
 * buffer, each adding the parts up in the order one core always used, so they can run at once */
static void parts_dry(uint32_t n)
{
    int b;
    if (part_live[PART_808]) {
        busb_feed(PART_808, t0, tr, n);
        buf_add(dry_l, t0, n);
        buf_add(dry_r, tr, n);
    }
    for (b = 0; b < NBASS; b++) {
        const int p = PART_303A + b;
        if (!part_live[p])
            continue;
        add_glide(dry_l, bass_buf[b], &mix_glide[p][GL_L], n);
        add_glide(dry_r, bass_buf[b], &mix_glide[p][GL_R], n);
        busb_feed(p, bass_buf[b], 0, n);
    }
}
static void parts_send(uint32_t n)
{
    int b;
    if (part_live[PART_808]) {
        add_glide(rev, t1, &mix_glide[PART_808][GL_VREV], n);
        add_glide(dly, t2, &mix_glide[PART_808][GL_VDLY], n);
        kit_sends(PART_808, mono2, n);
    }
    for (b = 0; b < NBASS; b++) {
        const int p = PART_303A + b;
        if (!part_live[p])
            continue;
        add_glide(rev, bass_buf[b], &mix_glide[p][GL_REV], n);
        add_glide(dly, bass_buf[b], &mix_glide[p][GL_DLY], n);
        slot_sends(p, bass_buf[b], n);
    }
}
static void parts_pre(uint32_t n)
{
    slot_from = 1;
    parts_send(n);
    slot_from = 0;
    parts_dry(n);
}
static void sends_c(uint32_t n)
{
    int p;
    for (p = PART_808; p < NPARTS; p++)
        if (part_live[p])
            add_glide(mxm->snd[0], p == PART_808 ? mono2 : bass_buf[p - PART_303A], &mix_glide[p][GL_SC], n);
}
static void bass_part(eq_row_t *c, int b, uint32_t n)
{
    const int p = PART_303A + b;
    bass_render(b, late.n, n - late.n);
    bass_idle[b] &= !late.vb[b];
    part_live[p] = (uint8_t)part_on(p, !bass_idle[b], n);
    if (part_live[p])
        part_go(c, p, n);
    else {
        stem_out(USB_CH_BASS1 + (uint32_t)b, 1, 0, 0, STEM_UNIT, STEM_UNIT, n);
        mix_settle(p);
        stem_g[b] = mix_level[p];
    }
}
static void kit8_go(eq_row_t *c, uint32_t n)
{
    part_live[PART_808] = (uint8_t)part_on(PART_808, d808_was_active, n);
    if (!part_live[PART_808]) {
        stem_out(USB_CH_808, 2, 0, 0, STEM_UNIT, STEM_UNIT, n);
        mix_settle(PART_808);
        return;
    }
    if (!d808_was_active) {
        buf_clear(t0, n);
        buf_clear(t1, n);
        buf_clear(t2, n);
        buf_clear(tr, n);
    }
    part_go(c, PART_808, n);
}
static void kit8_chain(uint32_t n)                     /* t0 tr: the 808; mono2: both sides, for its sends */
{
    strip_inserts(PART_808, t0, tr, n);
    perf_part(PART_808, t0, tr, n);
    mix_targets(PART_808, mix_level[PART_808]);
    buf_mid(mono2, t0, tr, n);                        /* the kit send */
    scale_glide(t0, &mix_glide[PART_808][GL_L], n);
    scale_glide(tr, &mix_glide[PART_808][GL_R], n);
}

/* the 909's voices of `which`, apart: into the returns' buffers, free until rets_split */
NOINL static void dry_clear(uint32_t at, uint32_t n)
{
    buf_clear(dry_l + at, n);
    buf_clear(dry_r + at, n);
    buf_clear(rev + at, n);
    buf_clear(dly + at, n);
}
NOINL static void share909(uint32_t which, uint32_t at, uint32_t n)
{
    buf_clear(mxm->al + at, n);
    buf_clear(mxm->ar + at, n);
    buf_clear(mxm->dl + at, n);
    buf_clear(mxm->dr + at, n);
    drum909_render_some(&d909, which, mxm->al + at, mxm->ar + at, mxm->dl + at, mxm->dr + at, (int)n);
}
NOINL static void share909_add(uint32_t at, uint32_t n)
{
    buf_add(dry_l + at, mxm->al + at, n);
    buf_add(dry_r + at, mxm->ar + at, n);
    buf_add(rev + at, mxm->dl + at, n);
    buf_add(dly + at, mxm->dr + at, n);
}
/* the 808's voices from `at` on; 1: they sound, or have in what waits before it. Silent, they do nothing (and are not mixed) */
NOINL static int voices808(uint32_t at, uint32_t n)
{
    float *const x[4] = {t0, tr, t1, t2};
    const int on = drum808_active(&d808);
    uint32_t i;
    if (!n)
        return late.v8;
    if (on || late.v8) {
        const uint32_t from = late.v8 ? at : 0u;
        for (i = 0; i < 4u; i++)
            buf_clear(x[i] + from, at + n - from);
    }
    if (on)
        drum808_render_st(&d808, t0 + at, tr + at, t1 + at, t2 + at, (int)n);
    else
        drum808_pan_settle(&d808);
    return on || late.v8;
}
/* Voices alone, late.n samples from here on (arg: how many; the rest as core2_job's), either core's share */
static void voices_job(uint32_t arg)
{
    const uint32_t at = late.n, n = arg & 0xFFu;
    int b;
    if (arg >> 16)
        share909(arg >> 16, at, n);
    d808_was_active = (uint8_t)voices808(at, n);
    for (b = 0; b < NBASS; b++)
        if (arg >> (9 + b) & 1u)
            bass_render(b, at, n);
}
static void core2_job(uint32_t arg)
{
    uint32_t n = arg & 0xFFu ? arg & 0xFFu : 256u, timed = !(arg & 0x100u), pt = timed ? plat_cycles() : 0;
    int b;
    eq_row[1].at = -1;                                    /* (a core that was given up in the middle leaves its row) */
    if (arg >> 16) {                                      /* first what the first core waits for */
        share909(arg >> 16, late.n, n - late.n);
        plat_cpu2_mark();
    }
    d808_was_active = (uint8_t)voices808(late.n, n - late.n);
    kit8_go(&eq_row[1], n);
    if (timed)
        PROF_ADD(PR_808, pt);
    for (b = 0; b < NBASS; b++)
        if (arg >> (9 + b) & 1u)
            bass_part(&eq_row[1], b, n);
    part_go(&eq_row[1], -1, n);
    stems_take(1, n);
}
static void kit9_chain(uint32_t n)                     /* the 909, in the mix (dry_l, dry_r), after its strip */
{
    strip_inserts(PART_909, dry_l, dry_r, n);
    perf_part(PART_909, dry_l, dry_r, n);
    mix_targets(PART_909, mix_level[PART_909]);
    buf_mid(mono, dry_l, dry_r, n);               /* the kit send: the whole machine, both sides */
    scale_glide(dry_l, &mix_glide[PART_909][GL_L], n);   /* (the part's PAN: in the kit's voices) */
    scale_glide(dry_r, &mix_glide[PART_909][GL_R], n);
    scale_glide(rev, &mix_glide[PART_909][GL_VREV], n);
    scale_glide(dly, &mix_glide[PART_909][GL_VDLY], n);
    busb_feed(PART_909, dry_l, dry_r, n);
    kit_sends(PART_909, mono, n);
}
/* one side of the mix, on either core: the returns in their order (C, D, the delay, the reverb) onto the parts, Bus B,
 * and the FX stem, every return. arg: frames, 0x10000 the right side */
static uint8_t rets_used;
static uint8_t dist_done[2];                             /* the FX page's Dist has been on that side already */
NOINL static void fx_stem(uint32_t c, uint32_t o, uint32_t n) { stem_out(USB_CH_FX + c, 1, (c ? t2 : t1) + o, 0, STEM_UNIT, STEM_UNIT, n); }
/* the samples o to o + n of it; more: it goes on */
static void mix_piece(uint32_t c, uint32_t o, uint32_t n, int more)
{
    float *d = (c ? dry_r : dry_l) + o, *t = (c ? t2 : t1) + o, *a = ret_buf[RET_A][c] + o, *to = bass_buf[c] + o;
    int b;
    buf_clear(t, n);
    for (b = RET_C; b < NRET; b++)
        if (rets_used >> b & 1u) {
            buf_add(d, ret_buf[b][c] + o, n);
            buf_add(t, ret_buf[b][c] + o, n);
        }
    buf_add(a, ret_buf[RET_B][c] + o, n);
    buf_add(t, a, n);
    pi32_sum(to, d, a, (int)n);                           /* (out is where D played) */
    if (busb_on)
        add_glide_on(to, (c ? mxm->br : mxm->bl) + o, &mxm->bg[c], n, more);
    if (!fx_late)
        fx_stem(c, o, n);
    dist_done[c] = (uint8_t)fxbus_dist_early(&fx, (int)c | (o || more ? 2 : 0), to, (int)n);
}
static void mix_side(uint32_t arg) { mix_piece(arg >> 16, 0, arg & 0xFFFFu, 0); }
/* An event is coming in n samples: the voices up to there, and no more. Everything else follows with the rest (render_sub, late_mix) */
NOINL static void voices_wait(float *out_l, float *out_r, uint32_t n)
{
    const uint32_t at = late.n, split = core_split(n, n, 0), there = plat_cpu2_on() ? split & 0xFFu : 0, some = split >> 16;
    const int n9 = drum909_active(&d909);
    int b, on2;
    if (!at) {
        late.l = out_l;
        late.r = out_r;
    }
    bass_buf[0] = late.l;
    bass_buf[1] = late.r;
    drums_cut(at);
    on2 = plat_cpu2_run(voices_job, n | there << 9 | some << 16);
    dry_clear(at, n);
    drum909_render_some(&d909, ~some, dry_l + at, dry_r + at, rev + at, dly + at, (int)n);   /* (silent: only its noise goes on) */
    if (!n9)
        drum909_pan_settle(&d909);
    for (b = 0; b < NBASS; b++)
        if (!(there >> b & 1u))
            bass_render(b, at, n);
    if (!on2 || plat_cpu2_wait())
        voices_job(n | there << 9 | some << 16);
    if (some)
        share909_add(at, n);
    late.v9 |= n9 != 0;
    late.v8 |= d808_was_active;
    for (b = 0; b < NBASS; b++)
        late.vb[b] |= !bass_idle[b];
    late.n = at + n;                                      /* (last: the voices started from it) */
    bass_end[0] = bass_end[1] = 0;
}
static uint32_t rets_go(uint32_t n, int one)
{
    uint32_t used = 1u << RET_A | 1u << RET_B;
    int b;
    for (b = 0; b < NSLOTS; b++)
        used |= (uint32_t)!fxslot_idle(&mxm->slot[b]) << (RET_C + b);
    rets_used = (uint8_t)used;
    return rets_split(used, n, one);
}
/* whole: the block is this one stretch; 2: and nothing happens at its end (engine_render), so that the mix's end may come with it. 1: it has */
NOINL static int render_sub(float *out_l, float *out_r, uint32_t n, int whole)
{
    int b, on2;
    uint32_t two = 0;
    const uint32_t at = late.n, m = n - at;               /* the voices still to play */
    uint32_t arg = n & 0xFFu, pt, split = core_split(n, m, 1), there = plat_cpu2_on() ? split & 0xFFu : 0;
    const uint32_t some = m ? split >> 16 : 0;
    const int n9 = drum909_active(&d909) | late.v9;       /* (before the second core has any of it) */
    bass_buf[0] = out_l;
    bass_buf[1] = out_r;
    {   /* the beat for the inserts' PUMP: a 16th's length x 4, and where this stretch starts in the bar */
        float spb = (float)(seq_step_q8(&seq, RATE_16) >> 8) * 4.0f;
        if (spb > 0.0f)
            fxins_clock(spb, (float)pf.gph / spb);
    }
    arg |= there << 9;
    drums_cut(at);
    for (b = 0; b < 2; b++)
        stem_w[b].ready = stem_w[b].mine = stem_w[b].done = 0;
    on2 = plat_cpu2_run(core2_job, arg | 0x100u | some << 16);
    dry_clear(at, m);
    busb_plan(n);
    for (b = 0; b < NSLOTS; b++)
        if (mxm->slot[b].model != FXS_OFF)
            buf_clear(mxm->snd[b], n);
    {   /* the 909, straight into the mix: L, R and its voices' sends, then scaled in place */
        PROF_T(p9);
        if (!part_on(PART_909, n9, n)) {
            if (m)
                drum909_render(&d909, mono, mono, mono, (int)m);   /* writes nothing; advances the noise */
            drum909_pan_settle(&d909);                    /* silent: pans move at once, no glide */
            mix_settle(PART_909);
            stem_out(USB_CH_909, 2, 0, 0, STEM_UNIT, STEM_UNIT, n);
        } else {
            if (m)
                drum909_render_some(&d909, ~some, dry_l + at, dry_r + at, rev + at, dly + at, (int)m);
            if (some) {
                if (!on2 || plat_cpu2_wait_mark()) {
                    on2 = 0;
                    share909(some, at, m);
                }
                share909_add(at, m);
            }
            part_go(&eq_row[0], PART_909, n);             /* its channel (voice sends: before it) */
        }
        PROF_ADD(PR_909, p9);
    }
    for (b = 0; b < NBASS; b++)
        if (!(there >> b & 1u)) {
            PROF_T(pb);
            bass_part(&eq_row[0], b, n);
            PROF_ADD(PR_303A + b, pb);
        }
    part_go(&eq_row[0], -1, n);
    parts_late = whole == 2 && n > RET_N && plat_cpu2_on() && fx.seen && fxbus_tail_ready(&fx) && mxm->slot[0].model != FXS_OFF
                 && ((fx.room.quiet < FX_RM_QUIET && fx.dl_quiet < fx.dlen)        /* asleep: only where it changes nothing who wakes (rets_plain) */
                     || mxm->slot[1].model != FXS_OFF || (!stop_fade && ret_neutral(RET_A) && ret_neutral(RET_B)));
    if (parts_late)                                       /* (then nothing in the returns' timetable hangs on what the parts sound like: it is made */
        two = rets_go(n, 1);                              /* while the second core is still at them or takes the USB stems) */
    stems_take(0, n);
    pt = plat_cycles();
#if X0X_DEBUG
    eng_dbg_nsub++;
    {
        uint32_t w0 = plat_ticks24();
        int failed = on2 && plat_cpu2_wait();
        eng_dbg_wait += plat_ticks24() - w0;
        if (failed)
            on2 = 0;
    }
    if (!on2)
#else
    if (!on2 || plat_cpu2_wait())
#endif
        core2_job(arg);                                   /* one core (or the second failed): here */
    else
        PROF_ADD(PR_808, pt);                             /* what the first core waited for the second */
    for (b = 0; b < NPARTS; b++)                      /* one both reached for, and neither has */
        if ((stem_w[0].ready | stem_w[1].ready) & ~(stem_w[0].done | stem_w[1].done) & 1u << b)
            stem_play(b, n);
    if (!parts_late) {
        on2 = plat_cpu2_run(parts_send, n);
        parts_dry(n);
        if (!on2 || plat_cpu2_wait())
            parts_send(n);
    }
    {
        PROF_T(pfx);
        float *al = mxm->al, *ar = mxm->ar;
        ret_buf[RET_A][0] = t0;                       /* (what the parts were in; slot C may begin before they are mixed) */
        ret_buf[RET_A][1] = tr;
        ret_buf[RET_B][0] = mxm->dl;
        ret_buf[RET_B][1] = mxm->dr;
        for (b = 0; b < NSLOTS; b++) {
            ret_buf[RET_C + b][0] = b ? out_l : al;
            ret_buf[RET_C + b][1] = b ? out_r : ar;
        }
        if (busb_on) {                                /* back into the mix */
            float gl, gr;
            mx_strip_fader(&mxm->busb, &gl, &gr);
            glide_set(&mxm->bg[0], gl);
            glide_set(&mxm->bg[1], gr);
        }
        if (!parts_late)
            two = rets_go(n, whole == 2 && plat_cpu2_on() && fxbus_tail_ready(&fx));
        if (two >= RETS_SLICED) {
            slices_run(n);
            if (two == RETS_ONE) {
                PROF_ADD(PR_FX, pfx);
                pf.gph = late.bar ? n - (late.bar - 1u) : pf.gph + n;
                bass_end[0] = bass_end[1] = 0;
                late.n = late.bar = late.v9 = late.v8 = late.vb[0] = late.vb[1] = 0;
                return 1;
            }
        } else {
            on2 = two && plat_cpu2_run(rets_job, (n & 0xFFu) | two << 8);
            rets_run(rets_used & ~two, mono, n);
            if (busb_on)                              /* (what feeds it has played: rets_split) */
                ret_play(NRET, mono, 0, n, 0);
            if (two && (!on2 || plat_cpu2_wait()))    /* one core (or the second failed): here */
                rets_run(two, mono, n);
        }
        on2 = plat_cpu2_run(mix_side, 1u << 16 | n);
        mix_side(n);
        if (!on2 || plat_cpu2_wait())
            mix_side(1u << 16 | n);
        tail_fx = whole && dist_done[0] & dist_done[1];   /* (then it is the first of the mix's end: tail_run) */
        if (!tail_fx)
            fxbus_tail_st(&fx, out_l, out_r, (int)n, dist_done[0] & dist_done[1], 0);
        PROF_ADD(PR_FX, pfx);
    }
    pf.gph = late.bar ? n - (late.bar - 1u) : pf.gph + n;   /* GATE: samples into the bar */
    bass_end[0] = bass_end[1] = 0;
    late.n = late.bar = late.v9 = late.v8 = late.vb[0] = late.vb[1] = 0;
    return 0;
}
static void cut_now(void)
{
    const uint32_t k = wait_n;
    wait_n = 0;
    voices_wait(tail_l + late.at, tail_r + late.at, k);
}
/* what waits, mixed now, up to where the voices are */
static void late_mix(void)
{
    const uint32_t n = late.n;
    tail_at = (int)late.at;
    render_sub(late.l, late.r, n, 0);
    late.at += n;
    hush_at += hush_step * (float)n;
}

/* the echoes' lines emptied, so nothing comes back out of them */
static void echo_clear(void)
{
    int k;
    if (pf.pa_mode == PA_OFF && !pf.pa_clear) {       /* (PERFORM has the delay's line: it clears it itself) */
        fxbus_set_delay_mem(&fx, pf.dummy, PA_DUMMY_N);
        pf.pa_clear = fxm.flex_len;
    }
    for (k = 0; k < NSLOTS; k++)
        if (echo_model(mxm->slot[k].model))
            fxslot_attach(&mxm->slot[k], (int16_t *)fxmem_ptr(&fxm, FXM_SLOT0 + k), fxm.len[FXM_SLOT0 + k]);
}
/* a block's end: the stop, and what ends its hold and its fade */
static void stop_hold(uint32_t n)
{
    if (stop_was && !seq.playing) {
        stop_held = 1;
        stop_n = 0;
        stop_fade |= !stop_ring;                      /* (from where the gain is, had PLAY only just raised it) */
    }
    stop_was = seq.playing;
    if (stop_held) {
        if (stop_n < STOP_FADE) {                     /* a hit still on its way at the stop is no new one */
            stop_n += n;
            trig_at = trig_n;
        }
        if (seq.playing || trig_n != trig_at) {
            stop_held = 0;
        } else if (quiet_n > 110250u) {               /* 2.5 s of silence */
            stop_held = 0;
            if (stop_fade)
                echo_clear();                         /* (what the last sounds' tails sent since the fade) */
        }
    }
    master_hold(&mst, stop_held);
    mx_buscomp_hold(&mxm->bus, stop_held);
}
static void stop_tick(uint32_t n)
{
    const float was = echo_g;
    stop_hold(n);
    if (!stop_fade)
        return;
    echo_g = fm_clampf(was + (float)n * ECHO_STEP, 0.0f, 1.0f);   /* (as echo_fade went) */
    echo_up = !stop_held;
    if (echo_g <= 0.0f && was > 0.0f)
        echo_clear();
    if (echo_up && echo_g >= 1.0f)
        stop_fade = 0;
}

#define CLICK_N 1320u
static volatile uint16_t click_n POOL;                 /* samples left of it */
static volatile uint8_t click_hi POOL;
void engine_click(int hi)
{
    click_hi = (uint8_t)(hi ? 8 : 16);                /* half a period: 2.8 or 1.4 kHz */
    click_n = CLICK_N;
}
__attribute__((noinline)) static void click_add(float *l, float *r, uint32_t n, float vol)
{
    uint32_t i, c = click_n;
    for (i = 0; i < n && c; i++, c--) {
        const float a = (c & click_hi ? vol : -vol) * (float)c / (float)CLICK_N;
        l[i] += a;
        r[i] += a;
    }
    click_n = (uint16_t)c;
    quiet_n = 0;
}
/* The mix's end on both cores: the FX page's compressor (when the block is one stretch), the two inserts, the bus compressor
 * and the master, one after the other, in the returns' slices: whoever has each piece, each sees every sample in order: the
 * same sound, and no later. (RET_N is a multiple of DCK_SEG: a knob's strides fall where they fell.) */
/* its steps, what they cost and what each waits for; first: what the first one does */
static void tail_steps(uint16_t *w, uint16_t *nd, uint32_t first)
{
    const uint32_t c[5] = {tail_fx ? (fx.comp > 0.001f ? 12u : 3u) : 0u, ins_cost(NPARTS, 0) * 3u / 4u, ins_cost(NPARTS, 1) * 3u / 4u,
                           mxm->bus.on ? 12u : 0u, 7u + (mst.comp_on ? 7u : 0u) + (mst.mode ? 5u : 0u)};
    uint32_t i;
    for (i = 0; i < 5u; i++) {                        /* (one that costs nothing goes with the next) */
        w[ST_TAIL + i] = (uint16_t)(8u * c[i]);
        nd[ST_TAIL + i] = (uint16_t)first;
        if (c[i])
            first = 1u << (ST_TAIL + i);
        tail_with[i] = c[i] != 0;
    }
}
NOINL static void tail_run(uint32_t n)
{
    uint16_t w[RET_STEPS] = {0}, nd[RET_STEPS] = {0};
    tail_go = 1;
    tail_steps(w, nd, 0);
    rets_plan(w, nd, n);
    slices_run(n);
    tail_go = 0;
}
static void sound_guard(int b, uint32_t n);
static void end_job(uint32_t arg);
#define BAD_BITS 0x49800000                                 /* 2^20: as whole numbers, inf and the invalid ones are above */
static int32_t *end_lr;
/* the block's samples from..to (arg: from << 16 | to) as they go out, and the spectrum screen's history: what the USB recording gets, in mono */
static void out_part(uint32_t arg)
{
    const uint32_t from = arg >> 16, to = arg & 0xFFFFu, n = to - from;
    int32_t *const o = end_lr + 2u * from;
    int16_t *const h = eng_hist;
    uint32_t i, w = eng_hist_w + from;
    pi32_out(o, tail_l + from, out_scale, out_lim, (int)n);  /* (out_scale: NORMAL 2^22, Felucca's; LOUD 2^23) */
    pi32_out(o + 1, tail_r + from, out_scale, out_lim, (int)n);
    for (i = 0; h && i < n; i++) {
        int32_t s = ((o[2u * i] >> 1) + (o[2u * i + 1u] >> 1) + 128) >> 8;
        h[w++ & (EH_N - 1u)] = (int16_t)(s > 32767 ? 32767 : s);
    }
}
/* the next hits' first moments, unpacked before they are wanted: a place a block is looked at */
static __attribute__((noinline)) void heads_go(void)
{
    static uint8_t k;
    const rbd_voice_t *v;
    int w;
    k = (uint8_t)(k + 1u < RBD_HEADS ? k + 1u : 0u);
    _Static_assert(D8_NUM + 1 == RBD_HEADS / 2 && DR_NUM + 1 == RBD_HEADS / 2, "a place a drum, and the noise");
    v = k < RBD_HEADS / 2 ? d808.v : d909.v;
    w = k < RBD_HEADS / 2 ? drum808_next(&d808, k) : drum909_next(&d909, k - RBD_HEADS / 2);
    rbd_heads_step(rbd_heads_want(k, w) && !rbd_head_used(v, RBD_HEADS / 2, k) ? k : -1, w);
    if (k < RBD_HEADS / 2)
        drum808_cock(&d808, k);
    else
        drum909_cock(&d909, k - RBD_HEADS / 2);
}


void engine_render(int32_t *out_lr, uint32_t n)
{
    static float out_l[256], out_r[256];
    uint32_t done = 0, i;
    float vol = usb_full ? 1.0f : (float)plat_master() / 4096.0f;   /* (FULL: engine_volume) */
    float pk;
    int p, ended = 0;
    if (n > 256u)
        n = 256u;
    eng_prof_frames += n;
    cc_lanes_sent = 0;
    if ((mot_was_on && !mot_on) || mot_release_req) {   /* motion off, or its lanes replaced: knobs back */
        mot_release_req = 0;
        motion_release(&mot);
    }
    mot_was_on = mot_on;
    guard_apply();
    hush_a = hush_b;                                     /* a fade takes one block (5.8 ms) */
    hush_b = hush_req ? 0.0f : 1.0f;
    hush_at = hush_a;
    hush_step = (hush_b - hush_a) / (float)n;
    {
        PROF_T(pt);
        motion_index(&mot);
        i = eng_prof_frames >> 8 & 1u;                 /* (one 303's settings looked up a block) */
        arp_look((int)i);
        for (p = 0; p < NBASS; p++)
            arp_echo[p] -= arp_echo[p] != 0;
        heads_go();
        drain();
        if (mot_on)
            motion_tick(&mot, n);
        fxbus_set_bpm(&fx, seq_tempo_steady(&seq));   /* (an external clock's, held steady: #51) */
        seq_advance(&seq, 0, &SINK);
        arp_run(&seq, 0);
        PROF_ADD(PR_SEQ, pt);
    }
    if (hush_req && seq.playing && quiet_n) {            /* PLAY in a save's silence: heard from its first sample */
        hush_req = 0;
        hush_at = hush_a = hush_b = 1.0f;
        hush_step = 0.0f;
    }
    mutes_apply();
    tail_l = out_l;
    tail_r = out_r;
    tail_vol = vol;
    tail_bus = tail_mst = tail_pk = 0.0f;
    late.at = 0;
    while (done < n) {
        /* (one sample further than the block goes: k > n, nothing happens at its end either) */
        uint32_t k = arp_until(&seq, seq_until_event(&seq, n - done + 1u));
        const int calm = k > n - done && (seq.playing || (!stop_was && !mot_playing && !stop_held)) && !pf.let_go && !pf.build_rel
                         && hush_a == 1.0f && hush_b == 1.0f;
        k = k > n - done ? n - done : k;
        if (done + k < n)
            wait_n += k;                                  /* (cut_here) */
        else {
            const uint32_t from = late.at;
            wait_n = 0;
            tail_at = (int)from;
            if (calm && seq.playing)
                stop_hold(n);                             /* (PLAY: nothing is held any more when the mix's end comes with it) */
            ended = render_sub(out_l + from, out_r + from, n - from, from ? 0 : 1 + calm);
        }
        {
            PROF_T(pt);
            seq_advance(&seq, k, &SINK);
            arp_run(&seq, k);
            PROF_ADD(PR_SEQ, pt);
        }
        done += k;
    }
    if (mot_playing && !seq.playing)                     /* stopped: every knob back to its own value */
        motion_release(&mot);
    if (!seq.playing || pf.let_go) {
        pf.let_go = 0;
        if (pf.unmute)
            perf_unmute(0);
        perf_let_go();                                   /* (no bar comes: DROP and BUILD end now) */
    }
    mot_playing = seq.playing;
    stop_tick(n);
    {
        PROF_T(pt);
        if (!ended)
            tail_run(n);
        tail_fx = 0;
        mx_buscomp_meter(&mxm->bus, tail_bus, (int)n);
        master_meter(&mst, tail_mst, (int)n);
        pk = tail_pk;
        perf_audio(out_l, out_r, n);                   /* PERFORM: TAPE STOP, REVERSE, FREEZE, SCRATCH */
        PROF_ADD(PR_MST, pt);
    }
    {   /* out, each core half of the block, and the second one the guard's look at what is remembered: a bad block goes out anew, silent */
        const int plain = hush_a == 1.0f && hush_b == 1.0f && !click_n;
        const uint32_t half = n >= 64u ? n / 2u & ~7u : 0u;
        int on2 = 0;
        union { float f; int32_t i; } v, w;
        v.f = pk;
        end_lr = out_lr;
        if (plain)
            on2 = plat_cpu2_run(end_job, half << 16 | n);
        w.f = peak_of(out_l, out_r, n);
        quiet_n = pk < 1e-4f && w.f < 1e-3f ? (quiet_n < 1u << 30 ? quiet_n + n : quiet_n) : 0u;
        if (hush_a != 1.0f || hush_b != 1.0f)
            for (i = 0; i < n; i++) {
                float g = hush_a + hush_step * (float)i;
                out_l[i] *= g;
                out_r[i] *= g;
            }
        hush_n = hush_a == 0.0f && hush_b == 0.0f ? hush_n + n : 0u;
        if (click_n)
            click_add(out_l, out_r, n, 0.3f * vol);
        if (!plain)
            on2 = plat_cpu2_run(end_job, half << 16 | n);
        if (half)
            out_part(half);
        for (i = 1; i < n;) {
            const uint32_t at = eng_scope_w & (SCOPE_N - 1u), room = SCOPE_N - at, left = (n - i + 1u) / 2u, m = left < room ? left : room;
            pi32_scope(&eng_scope[at], out_l + i, out_r + i, (int)m);
            eng_scope_w += m;
            i += 2u * m;
        }
        if (!on2 || plat_cpu2_wait())
            end_job(half << 16 | n);
        sound_guard(v.i >= BAD_BITS || w.i >= BAD_BITS, n);
        if (eng_hist)
            eng_hist_w += n;
    }
    for (p = 0; p < NPARTS; p++) {                      /* meters: peak hold, ~300 ms decay at the UI */
        uint32_t q = (uint32_t)(fm_minf(part_peak[p], 1.0f) * 32767.0f);
        if (q > eng_peak[p])
            eng_peak[p] = (uint16_t)q;
        part_peak[p] = 0.0f;
    }
    motion_index_end(&mot);
}

/* lay out the shared FX memory for the slots' models (the mixer's state first, never moving); the
 * delay line takes what is left. Regions that moved are cleared and re-attached; a plan that doesn't
 * fit (the delay keeps at least 0.5 s) turns the new model OFF. ISR or init. */
#define FX_FLEX_MIN (22050u * 2u)
static void slots_plan(void)
{
    uint32_t want[FXM_INS0 + NINS_ALL], moved = 0;
    int k;
    if (pf.pa_mode != PA_OFF || pf.pa_clear) {        /* PERFORM has the delay's line: after it is back */
        pf.plan_pend = 1;
        return;
    }
    want[0] = sizeof(mixer_mem_t);
    for (k = 0; k < NSLOTS; k++)
        want[1 + k] = fxslot_mem_bytes(mxm->slot[k].pot[FXS_MODEL]);
    for (k = 0; k < NINS_ALL; k++)
        want[FXM_INS0 + k] = fxins_mem_bytes(mxm->ins[k / NINS][k % NINS].pot[FXI_MODEL]);
    if (fxmem_plan(&fxm, want, FXM_INS0 + NINS_ALL, FX_FLEX_MIN, &moved) < 0) {
        for (k = 0; k < NSLOTS; k++)
            if (mxm->slot[k].model != mxm->slot[k].pot[FXS_MODEL])
                fxslot_set(&mxm->slot[k], FXS_MODEL, mxm->slot[k].model);   /* back to the model that fits */
        for (k = 0; k < NINS_ALL; k++) {                  /* an insert that wanted memory it has not got: OFF */
            fxins_t *in = &mxm->ins[k / NINS][k % NINS];
            if (fxins_mem_bytes(in->pot[FXI_MODEL]) > (in->mem_model == in->pot[FXI_MODEL] ? in->mem_len : 0u))
                fxins_set(in, FXI_MODEL, FXI_OFF);
        }
        return;
    }
    for (k = 0; k < NINS_ALL; k++) {
        fxins_t *in = &mxm->ins[k / NINS][k % NINS];
        if ((moved >> (FXM_INS0 + k) & 1u) || in->mem_model != in->pot[FXI_MODEL] || (in->mem && !fxm.len[FXM_INS0 + k]))
            fxins_attach(in, (int16_t *)fxmem_ptr(&fxm, FXM_INS0 + k), fxm.len[FXM_INS0 + k]);
    }
    for (k = 0; k < NSLOTS; k++)
        if ((moved >> (FXM_SLOT0 + k) & 1u) || mxm->slot[k].model != mxm->slot[k].pot[FXS_MODEL]) {
            fxslot_attach(&mxm->slot[k], (int16_t *)fxmem_ptr(&fxm, FXM_SLOT0 + k), fxm.len[FXM_SLOT0 + k]);
            fxslot_ease_in(&mxm->slot[k]);
        }
    if (moved >> FXMEM_MAX & 1u)
        fxbus_set_delay_mem(&fx, (int16_t *)fxmem_flex(&fxm), (int)(fxm.flex_len / 2u));
}

/* everything that sounds, as at the start: no knob set yet, nothing remembered */
static void sound_init(void)
{
    int p;
    drum909_init(&d909);
    drum808_init(&d808);
    bass303_init(&b303[0]);
    bass303_init(&b303[1]);
    rb303_init(&rb[0]);
    rb303_init(&rb[1]);
    fxmem_init(&fxm, fx_area, FX_AREA_BYTES);
    {
        uint32_t want[1] = {sizeof(mixer_mem_t)}, moved;
        fxmem_plan(&fxm, want, 1, 0, &moved);         /* (fits: a few hundred bytes of 176 KB) */
        mxm = (mixer_mem_t *)fxmem_ptr(&fxm, FXM_MIXER);
        {
            uint8_t *z = (uint8_t *)mxm;
            uint32_t i;
            for (i = 0; i < sizeof *mxm; i++)
                z[i] = 0;
        }
        for (p = 0; p < NPARTS; p++)
            mx_strip_init(&mxm->s[p], p == PART_909 || p == PART_808);
        mx_buscomp_init(&mxm->bus);
        for (p = 0; p < NSLOTS; p++)
            fxslot_init(&mxm->slot[p]);
        for (p = 0; p <= NPARTS + 1; p++) {
            int k;
            for (k = 0; k < NINS; k++)
                fxins_init(&mxm->ins[p][k]);
        }
        for (p = 0; p < NRET; p++) {
            int k;
            mx_strip_init(&mxm->ret[p], 1);
            mxm->rg[p][0].cur = mxm->rg[p][1].cur = -1.0f;
            for (k = 0; k < NRET + 2; k++)
                mxm->rs[p][k].cur = 0.0f;
        }
        mx_strip_init(&mxm->busb, 1);
        mxm->bg[0].cur = mxm->bg[1].cur = -1.0f;
    }
    fxbus_init(&fx, (int16_t *)fxmem_flex(&fxm), (int)(fxm.flex_len / 2u));
    master_init(&mst);
    muted_was = 0;
    for (p = 0; p < NBASS; p++) {
        bass_mg[p] = 1.0f;
        bass_hush[p] = bass_cut[p] = 0;
        bass_last[p] = bass_dck[p].o = bass_dck[p].e = 0.0f;
    }
    for (p = 0; p < NPARTS; p++)
        part_tail[p] = 0;
}

/* ----------------------------------------------------- the sound's guard --- */
/* A filter, an effect or the master remembers what it played: one invalid number (or one far beyond any sound) in there
 * and every sample after it is invalid too, for good; at the output that is silence or full level. No block that holds
 * one goes out: it is silent, and the sound starts anew from the project's own knobs, so the next one plays. Read each
 * block: what goes into the mix's end, what comes out, and all the bus compressor and the master remember. The rest,
 * which may be bad without being heard (a muted channel), a quarter a block. */
static uint8_t bad_turn, bad_wait;
static uint16_t bad_count;                                 /* times it had to */
uint32_t engine_sound_restarts(void) { return bad_count; }
static int bad(const void *from, const void *to)           /* (small whole numbers among them never count as bad) */
{
    const float *x = from;
    const int n = (int)((const float *)to - x), h = (n + 1) / 2;
    union { float f; int32_t i; } v;
    v.f = pi32_loudest(x, x + n - h, h);
    return v.i >= BAD_BITS;
}
#define BAD(o, first, last) bad(&(o)->first, &(o)->last + 1)   /* the fields first..last */
static int bad_strip(const mx_strip_t *s) { return BAD(s, hpf, dck); }
static int bad_ins(const fxins_t *f)                       /* (not two whole numbers of the modulation effects') */
{
    const char *m = (const char *)&f->m;
    return BAD(f, mix, mix) || bad(m, m + offsetof(fxi_mod_t, rnd)) || bad(m + offsetof(fxi_mod_t, cnt) + 2, f + 1);
}
static int bad_voices(const rbd_voice_t *v, int n)
{
    int b = 0;
    for (; n > 0; n--, v++)
        b |= BAD(v, g, cm) || BAD(v, atk, crush);
    return b;
}
static int bad_rest(uint32_t turn)
{
    int k, b = 0;
    switch (turn & 3u) {
    case 0:
        for (k = 0; k < NBASS; k++)
            b |= BAD(&b303[k], cutoff, dcb_y1) || BAD(&rb[k], phase, env_decay) || BAD(&rb[k], acc_amount, buf);
        return b || bad_voices(d909.v, DR_NUM + 1) || BAD(&d909, pan_l, semis) || bad(bass_last, bass_last + NBASS)
               || bad(bass_dck, bass_dck + NBASS) || bad(bass_mg, bass_mg + NBASS);
    case 1:
        for (k = 0; k < NSLOTS; k++)
            b |= BAD(&mxm->slot[k], level, dck);
        return b || bad_voices(d808.v, D8_NUM + 1) || BAD(&d808, pan_l, semis) || BAD(&fx, rv_cur, dl_hp) || BAD(&fx, dcur, tape_hp)
               || BAD(&fx, dl_wa, comp) || BAD(&fx, shape.k, c_rel) || BAD(&fx.room, stage, out_gain);
    case 2:
        for (k = 0; k < NPARTS; k++)
            b |= bad_strip(&mxm->s[k]);
        for (k = 0; k < NRET; k++)
            b |= bad_strip(&mxm->ret[k]);
        return b || bad_strip(&mxm->busb) || BAD(mxm, rg, busb_snd) || bad(mix_glide, mix_glide + NPARTS)
               || bad(pf.crush_hold, pf.crush_hold + NPARTS) || BAD(&pf, pa_r, pa_lag);
    default:
        for (k = 0; k < NINS_ALL; k++)
            b |= bad_ins(&mxm->ins[k / NINS][k % NINS]);
        return b;
    }
}
static void sound_restart(void)
{
    const sound_t *s = mot_base_snd;
    int t, v, i;
    bad_count += bad_count < 0xFFFFu;
    bad_wait = 4;
    pf.pa_mode = PA_OFF;                                  /* (an effect of PERFORM's still held starts anew as well) */
    pf.pa_clear = 0;
    pf.plan_pend = 0;
    pf.pa_r = pf.pa_speed = pf.pa_fade = pf.pa_lag = 0.0f;
    for (i = 0; i < NPARTS; i++) {
        pf.crush_hold[i][0] = pf.crush_hold[i][1] = 0.0f;
        for (t = 0; t < GL_N; t++)
            mix_glide[i][t].cur = -1.0f;
    }
    sound_init();
    for (i = 0; i < NBASS; i++)
        bass303_set_lite(&b303[i], guard_applied);
    if (s) {                                              /* (engine_apply_sound's order) */
        apply_param(T_MST, 0, MST_COMP1, s->v[T_MST][0][MST_COMP1]);
        apply_param(T_MST, 0, MST_DJF, s->v[T_MST][0][MST_DJF]);
        for (t = 0; t < NTARGETS; t++)
            for (v = 0; v < engine_nvoices(t) && v < NVOICES_MAX; v++)
                for (i = 0; i < engine_nparams(t, v) && i < NPARAMS_MAX; i++)
                    if (t != T_MST || i < MST_COMP1)
                        apply_param(t, v, i, engine_snd(s, t, v, i));
    }
    mot_release_req = 1;                                  /* what the motion lanes play: from the next block on */
}
/* (inv_env grows without end in silence, by design: it is only read over a level that sets it first) */
static int bad_master(void) { return BAD(&mst, thr_db, gain) || BAD(&mst, env_slow, ldck); }
static uint8_t end_bad POOL;
/* the second core's at the block's end: the look at the memories, and its half of the block goes out */
static void end_job(uint32_t arg)
{
    end_bad = (uint8_t)(bad_master() || BAD(&mxm->bus, thr_lin, dck) || bad_rest(bad_turn));
    out_part(arg);
}
/* b: the block, or what went into the mix's end, is bad */
static void sound_guard(int b, uint32_t n)
{
    bad_turn++;
    if (bad_wait)
        bad_wait--;
    if (!(b | end_bad))
        return;
    buf_clear(tail_l, n);
    buf_clear(tail_r, n);
    out_part(n);
    if (!bad_wait)
        sound_restart();
}

void engine_init(pattern_t *patterns, song_t *song, lane_t *lanes, const sound_t *base)
{
    int p;
    {
        uint8_t *z = (uint8_t *)&trg;                 /* .noinit: cleared here */
        uint32_t i;
        for (i = 0; i < sizeof trg; i++)
            z[i] = 0;
        for (p = 0; p < NPARTS; p++)
            for (i = 0; i < NDRUM; i++)
                trg.res[p][i] = 1;                    /* every step plays, until a condition says */
        for (p = 0; p < NCTRK; p++)
            trg.pre[p] = 2;
        z = (uint8_t *)ret_tt;                        /* (all of it: what ST_PRE needs is never written. Left from an older build or a power-on, the cores waited for it in vain, 2 ms at a time) */
        for (i = 0; i < sizeof ret_tt; i++)
            z[i] = 0;
        z = (uint8_t *)&pf;
        for (i = 0; i < sizeof pf; i++)
            z[i] = 0;
        for (i = 0; i < 256u; i++)
            t1[i] = t2[i] = 0.0f;
    }
    sound_init();
    seq_init(&seq, patterns);
    seq.song = song;
    scale_bind(patterns);
    arp_init();
    motion_init(&mot, lanes);
    mot.base = mot_base;
    mot.apply = mot_apply;
    mot.gate = mot_gate;
    mot.own = mot_own;
    mot_base_snd = base;
    for (p = 0; p < NPARTS; p++) {
        mix_level[p] = 1.0f;
        mix_rev[p] = mix_dly[p] = 0.0f;
        mix_snd[0][p] = mix_snd[1][p] = 0.0f;
    }
}

int engine_ins_has_mem(int strip, int k)
{
    if (!mxm || strip < 0 || strip >= NPARTS + 2 || k < 0 || k >= NINS) return 0;
    return mxm->ins[strip][k].mem != 0;
}
float engine_gr_db(void) { return mst.gr_view; }
float engine_bus_gr_db(void) { return mxm->bus.gr_view; }
void engine_master_format(int i, char *buf) { master_format(&mst, i, buf); }
