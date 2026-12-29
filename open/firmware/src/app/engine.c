/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X audio engine; see engine.h. */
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
    uint32_t i;
    if (g == 1.0f && t == 1.0f)
        return;
    for (i = 0; i < n; i++) {
        g += (t - g) * VEL_GLIDE;
        o[i] *= g;
    }
    vel_g[k] = fm_fabsf(t - g) < 1e-4f ? t : g;
}
static void vel_set(int k, int vel)
{
    vel_t[k] = vel_gain(vel);
    if (bass_idle[k])
        vel_g[k] = vel_t[k];
}
static void bass_on(int k, int note, int acc, int sl)       /* acc: STEP_ON */
{
    trig_n++;
    bass_hush[k] = 0;
    vel_set(k, STEP_VEL(acc));
    acc = STEP_FLAG(acc);
    if (bass_model[k] == BASS_RB)
        rb303_note_on_legato(&rb[k], note - 36, acc, sl);   /* (MIDI 36 is its C at the Tune's centre) */
    else
        bass303_note_on(&b303[k], note, acc, sl);
}
static void bass_off(int k)
{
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
    int k = motion_find(mot.lane, seq.ppat[kit], kit, T_DLEN, kit << 4, 0);
    (void)x;
    return k < 0 ? 0 : mot.lane[k].val;
}
int engine_master_pot(int i) { return *(volatile uint8_t *)&mst.pot[i]; }
int engine_drum_len(int kit, int v) { return seq_dlen(s_dlens(0, kit), v); }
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
    for (k = 0; k < NLANE; k++) {
        const lane_t *l = &mot.lane[k];
        if (!l->used || l->t < T_PROB || l->part != t || l->pat != seq.ppat[t] || (l->v >> 4) != t ||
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
    for (k = 0; k < NLANE; k++) {
        const lane_t *l = &mot.lane[k];
        if (l->used && l->t == T_PROB && l->part == t && l->pat == seq.ppat[t] && l->v == (t << 4 | v))
            c = l->val[step];
    }
    trg.res[t][v] = (uint8_t)(c == MOT_NONE ? 1 : cond_eval(t, v, c, step, t < NKIT ? engine_drum_len(t, v) : 0,
                                                                  t < NKIT ? seq_count[t] + 1 : 0,
                                                                  seq_wraps(&seq, t, step)));
    trg.early[t][v] = (uint8_t)(step + 1);
    if (!trg.res[t][v] || !mot_on)
        return;
    for (k = 0; k < NLANE; k++) {                 /* its locks: what its step will apply */
        const lane_t *l = &mot.lane[k];
        if (l->used && l->t == pt && l->part == t && l->pat == seq.ppat[t] && l->v == pv && l->val[step] != MOT_NONE)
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
    arp_lane[b] = (uint8_t)motion_find(mot.lane, arp_pat[b], PART_303A + b, T_ARP, (PART_303A + b) << 4, 0);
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
    key_plain[b] = (uint8_t)!engine_arp_keys(b);
    if (key_plain[b])
        engine_bass_on(b, note, acc, legato);
    else
        engine_arp(b, EA_DOWN, note, acc);
}
void engine_key_off(int b, int note)
{
    engine_arp(b, EA_UP, note, 0);
    if (key_plain[b])
        engine_bass_off(b);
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
    uint32_t i;
    float pk = part_peak[p];
    for (i = 0; i < n; i++) {
        float a = fm_fabsf(x[i]) * g;
        if (a > pk)
            pk = a;
    }
    part_peak[p] = pk;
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
__attribute__((noinline)) static void add_glide(float *dst, const float *src, glide_t *g, uint32_t n)
{
    uint32_t i;
    float c = g->cur, t = g->tgt;
    if (c == t) {
        if (c != 0.0f)
            for (i = 0; i < n; i++)
                dst[i] += src[i] * c;
        return;
    }
    for (i = 0; i < n; i++) {
        c += (t - c) * GLIDE_A;
        dst[i] += src[i] * c;
    }
    if (fm_fabsf(t - c) < 1e-5f)
        c = t;
    g->cur = c;
}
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
NOINL static void buf_clear(float *x, uint32_t n)
{
    while (n--)
        *x++ = 0.0f;
}
NOINL static void buf_add(float *d, const float *x, uint32_t n)
{
    while (n--)
        *d++ += *x++;
}
NOINL static void buf_mid(float *d, const float *l, const float *r, uint32_t n)   /* (l in the middle: l exactly) */
{
    while (n--)
        *d++ = (*l++ + *r++) * 0.5f;
}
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

NOINL static void slot_sends(int p, const float *m, uint32_t n)
{
    int k;
    for (k = 0; k < NSLOTS; k++)
        if (mxm->slot[k].model != FXS_OFF)
            add_glide(mxm->snd[k], m, &mix_glide[p][GL_SC + k], n);
}

/* A part whose voices have ended plays on through its strip and inserts for a moment: filters ring out and an insert's
 * echo ends, where stopping them with the voice cut them off (and kept what they held for the next hit). Then they are
 * put to rest. 1: run the part's chain this stretch. */
#define PART_TAIL 11025                                    /* 0.25 s */
static int16_t part_tail[NPARTS];
NOINL static int part_on(int p, int sounds, uint32_t n)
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
static float dry_l[256], dry_r[256], rev[256], dly[256], t0[256], t1[256], t2[256], tr[256], mono[256], mono2[256];   /* mono2: the second core's */

/* a glide applied in place to a buffer that started at zero: buf * c is 0 + buf * c exactly, so this
 * is add_glide(zeros, buf) to the bit (the same steps of c) */
__attribute__((noinline)) static void scale_glide(float *buf, glide_t *g, uint32_t n)
{
    uint32_t i;
    float c = g->cur, t = g->tgt;
    if (c == t) {
        for (i = 0; i < n; i++)
            buf[i] *= c;
        return;
    }
    for (i = 0; i < n; i++) {
        c += (t - c) * GLIDE_A;
        buf[i] *= c;
    }
    if (fm_fabsf(t - c) < 1e-5f)
        c = t;
    g->cur = c;
}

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
__attribute__((noinline)) static void bass_render(int b, uint32_t n)
{
    float *o = bass_buf[b];
    uint32_t i;
    if (bass_model[b] == BASS_RB) {
        rb303_render_ram(&rb[b], o, (int)n);                  /* (silent too: its state moves on) */
        bass_idle[b] = rb303_silent(&rb[b]);
        if (bass_idle[b]) {
            for (i = 0; i < n; i++)
                o[i] = 0.0f;
        } else {
            for (i = 0; i < n; i++)
                o[i] *= RB_UNIT;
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

/* which 303s the second core takes this stretch (bit b): the first has the 909, the second the 808,
 * and each 303 that sounds goes where there is less to do. The weights are rough costs: a drum voice 2,
 * a 303 7, an insert 9 (18 on a drum machine). The sound is the same whoever renders what */
#define W_303 7
#define W_INS 9                         /* an insert on a mono part; twice that in stereo */
static int ins_cost(int p)
{
    int k, w = 0;
    for (k = 0; k < NINS; k++)
        w += fxins_off(&mxm->ins[p][k]) ? 0 : W_INS;
    return w;
}
static uint32_t bass_split(void)
{
    int n9 = drum909_active(&d909), n8 = drum808_active(&d808), c0 = 2 * n9, c1 = 2 * n8, b;
    uint32_t m = 0;
    c0 += n9 ? 2 * ins_cost(PART_909) : 0;
    c1 += n8 ? 2 * ins_cost(PART_808) : 0;
    for (b = NBASS - 1; b >= 0; b--) {
        int w = (bass_model[b] == BASS_RB ? rb303_silent(&rb[b]) : b303[b].idle) ? 0 : W_303 + ins_cost(PART_303A + b);
        if (c1 < c0 + w) {
            m |= 1u << b;
            c1 += w;
        } else
            c0 += w;
    }
    return m;
}

/* the second core's job (or the first's, after its own part, with one core): the 808 into t0..tr
 * and the 303s bass_split gave it (arg bits 9 up); arg bit 8: not timed (the cycle counter is the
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
                uint32_t k = pf.pa_clear > 8192u ? 8192u : pf.pa_clear, off = fxm.flex_len - pf.pa_clear, j;
                uint8_t *z = (uint8_t *)fxmem_flex(&fxm) + off;
                for (j = 0; j < k; j++)
                    z[j] = 0;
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
/* a return strip, after its effect made (l, r): EQ, fader and pan in place, then its sends (post-fader)
 * to the effects after it and to Bus B; m: scratch for the mono send */
static void ret_strip(int k, float *l, float *r, float *m, uint32_t n)
{
    mx_strip_t *s = &mxm->ret[k];
    float gl, gr;
    int to, any = 0;
    mx_strip_process(s, l, r, (int)n);
    mx_strip_fader(s, &gl, &gr);
    glide_set(&mxm->rg[k][0], gl);
    glide_set(&mxm->rg[k][1], gr);
    scale_glide(l, &mxm->rg[k][0], n);
    scale_glide(r, &mxm->rg[k][1], n);
    for (to = 0; to < NRET; to++) {
        glide_set(&mxm->rs[k][to], mxm->ret_snd[k][to]);
        any |= mxm->rs[k][to].cur != 0.0f || mxm->rs[k][to].tgt != 0.0f;
    }
    if (any) {
        buf_mid(m, l, r, n);
        for (to = 0; to < NRET; to++) {
            float *dst = to == RET_A ? rev : to == RET_B ? dly
                         : mxm->slot[to - RET_C].model != FXS_OFF ? mxm->snd[to - RET_C] : 0;
            if (dst && engine_ret_sends_to(k, to))
                add_glide(dst, m, &mxm->rs[k][to], n);
        }
    }
    glide_set(&mxm->rs[k][NRET], mxm->ret_snd[k][NRET]);
    glide_set(&mxm->rs[k][NRET + 1], mxm->ret_snd[k][NRET]);
    if (busb_on) {
        add_glide(mxm->bl, l, &mxm->rs[k][NRET], n);
        add_glide(mxm->br, r, &mxm->rs[k][NRET + 1], n);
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
static void echo_fade(float *l, float *r, uint32_t n)
{
    const float d = ECHO_STEP;
    float g = echo_g;
    uint32_t i;
    for (i = 0; i < n; i++) {
        g = fm_clampf(g + d, 0.0f, 1.0f);
        l[i] *= g;
        r[i] *= g;
    }
}
NOINL static float peak_of(const float *l, const float *r, uint32_t n)
{
    float pk = 0.0f;
    uint32_t i;
    for (i = 0; i < n; i++)
        pk = fm_maxf(pk, fm_maxf(fm_fabsf(l[i]), fm_fabsf(r[i])));
    return pk;
}
NOINL static void stem_out(uint32_t ch, uint32_t nc, const float *l, const float *r, float g0, float g1, uint32_t n)
{
    plat_usb_stem(ch, nc, l, r, g0 * hush_at, g1 * (hush_at + hush_step * (float)n), n);
}

static float *ret_buf[NRET][2];               /* where each return plays, before it is mixed */
static void slot_ret(int b, uint32_t n)       /* send slot C or D into its buffers */
{
    float *l = ret_buf[RET_C + b][0], *r = ret_buf[RET_C + b][1];
    buf_clear(l, n);
    buf_clear(r, n);
    fxslot_process(&mxm->slot[b], mxm->snd[b], l, r, (int)n);
    if (stop_fade && echo_model(mxm->slot[b].model))
        echo_fade(l, r, n);
}
static void room_delay(float *al, float *ar, float *dl, float *dr, uint32_t n)   /* both returns, into al ar */
{
    if (!stop_fade && ret_neutral(RET_A) && ret_neutral(RET_B)) {   /* X0X's: room, then the delay onto it */
        fxbus_ret_room(&fx, rev, al, ar, (int)n);
        fxbus_ret_delay_add(&fx, dly, al, ar, (int)n);
        return;
    }
    fxbus_ret_delay(&fx, dly, dl, dr, (int)n);
    if (stop_fade)
        echo_fade(dl, dr, n);
    ret_strip(RET_B, dl, dr, mono, n);
    fxbus_ret_room(&fx, rev, al, ar, (int)n);
    ret_strip(RET_A, al, ar, mono, n);
    buf_add(al, dl, n);
    buf_add(ar, dr, n);
}
/* The returns on both cores: while none feeds another (nothing then waits for another) or Bus B (which adds them up in
 * their order), each can play anywhere, into buffers of its own; the first core mixes them afterwards in the order one
 * core uses. rets_split: the ones for the second core (bit: RET_A..D), whatever leaves the longer side shortest by
 * these rough costs; the delay is always the first core's. 0: one after the other on the first. It does not look at
 * how many cores there are, so the sound is the same to the bit either way. */
static uint32_t rets_split(void)
{
    static const uint8_t COST[FXS_NMODELS] = {0, 10, 7, 7, 9, 8, 11, 10, 8};   /* FXS_: OFF PLATE BBD ECHO TAPE SPRING .. */
    uint32_t w[NRET], m, best = 0, most = ~0u;
    int k, to, any = 0;
    if (busb_on || fx.dirty)                          /* (a knob of the room and one of the delay: one record) */
        return 0;
    w[RET_A] = fx.room.quiet >= FX_RM_QUIET ? 1u : 8u;
    w[RET_B] = fx.dl_quiet >= fx.dlen ? 1u : 5u;
    for (k = 0; k < NSLOTS; k++)
        w[RET_C + k] = fxslot_idle(&mxm->slot[k]) ? 0u : COST[mxm->slot[k].model];
    for (k = 0; k < NRET; k++) {
        any += w[k] > 1u;
        for (to = 0; to < NRET; to++)
            if (mxm->ret_snd[k][to] > 0.0f || mxm->rs[k][to].cur > 0.0f || mxm->rs[k][to].tgt > 0.0f)
                return 0;
    }
    if (any < 2)
        return 0;
    for (m = 1; m < 1u << NRET; m++) {
        uint32_t here = 0, there = 0;
        if (m >> RET_B & 1u)
            continue;
        for (k = 0; k < NRET; k++)
            *(m >> k & 1u ? &there : &here) += w[k];
        here = here > there ? here : there;
        if (here < most) {
            most = here;
            best = m;
        }
    }
    return best;
}
static void rets_run(uint32_t which, float *m, uint32_t n)   /* m: a buffer to work in, the core's own */
{
    int k;
    for (k = 0; k < NRET; k++) {
        float *l = ret_buf[k][0], *r = ret_buf[k][1];
        if (!(which >> k & 1u))
            continue;
        if (k == RET_A) {
            fxbus_ret_room(&fx, rev, l, r, (int)n);
        } else if (k == RET_B) {
            fxbus_ret_delay(&fx, dly, l, r, (int)n);
            if (stop_fade)
                echo_fade(l, r, n);
        } else if (fxslot_idle(&mxm->slot[k - RET_C])) {
            continue;
        } else {
            slot_ret(k - RET_C, n);
        }
        if (k >= RET_C || !ret_neutral(k))
            ret_strip(k, l, r, m, n);
    }
}
static void rets_job(uint32_t arg) { rets_run(arg >> 8, mono2, arg & 0xFFu ? arg & 0xFFu : 256u); }

/* a stem's 1.0 in 16-bit USB steps: 15 dB under full scale, OUT LOUD or not (an accented 909 kick peaks at
 * 2.4 and a full kit in 16ths just over 4, and the stems have no limiter: at the main's scale they clipped) */
#define STEM_UNIT 5793.0f
/* What each part does alone: its strip, inserts and PERFORM effects, its level and its USB stem, on whichever core
 * played it. Then the first core mixes the parts, always in the same order, so the sound is the same to the bit. */
static uint8_t part_live[NPARTS];          /* it is in this stretch's mix */
/* a mono part (a 303): its stem has its level, no pan (*sg is the last stretch's) */
NOINL static void mono_chain(int p, float *x, int sounds, uint32_t ch, float *sg, uint32_t n)
{
    const float g = mix_level[p];
    part_live[p] = (uint8_t)part_on(p, sounds, n);
    if (!part_live[p]) {
        stem_out(ch, 1, 0, 0, STEM_UNIT, STEM_UNIT, n);
        mix_settle(p);
    } else {
        mx_strip_process(&mxm->s[p], x, 0, (int)n);
        strip_inserts(p, x, 0, n);
        perf_part(p, x, 0, n);
        stem_out(ch, 1, x, 0, *sg * STEM_UNIT, g * STEM_UNIT, n);
        mix_targets(p, g);
        meter(p, x, g, n);
    }
    *sg = g;
}
static void mono_mix(int p, const float *x, uint32_t n)
{
    if (!part_live[p])
        return;
    add_glide(dry_l, x, &mix_glide[p][GL_L], n);
    add_glide(dry_r, x, &mix_glide[p][GL_R], n);
    add_glide(rev, x, &mix_glide[p][GL_REV], n);
    add_glide(dly, x, &mix_glide[p][GL_DLY], n);
    slot_sends(p, x, n);
    busb_feed(p, x, 0, n);
}
static void bass_part(int b, uint32_t n)
{
    bass_render(b, n);
    mono_chain(PART_303A + b, bass_buf[b], !bass_idle[b], USB_CH_BASS1 + (uint32_t)b, &stem_g[b], n);
}
static void kit8_chain(uint32_t n)                     /* t0 tr: the 808; mono2: both sides, for its sends */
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
    mx_strip_process(&mxm->s[PART_808], t0, tr, (int)n);
    strip_inserts(PART_808, t0, tr, n);
    perf_part(PART_808, t0, tr, n);
    mix_targets(PART_808, mix_level[PART_808]);
    buf_mid(mono2, t0, tr, n);                        /* the kit send */
    scale_glide(t0, &mix_glide[PART_808][GL_L], n);
    scale_glide(tr, &mix_glide[PART_808][GL_R], n);
    stem_out(USB_CH_808, 2, t0, tr, STEM_UNIT, STEM_UNIT, n);
}

static void core2_job(uint32_t arg)
{
    uint32_t n = arg & 0xFFu ? arg & 0xFFu : 256u, i, timed = !(arg & 0x100u), pt = timed ? plat_cycles() : 0;
    int b;
    d808_was_active = (uint8_t)drum808_active(&d808);
    if (d808_was_active) {                                /* silent, it does nothing (and is not mixed) */
        for (i = 0; i < n; i++)
            t0[i] = t1[i] = t2[i] = tr[i] = 0.0f;
        drum808_render_st(&d808, t0, tr, t1, t2, (int)n);
    } else
        drum808_pan_settle(&d808);
    kit8_chain(n);
    if (timed)
        PROF_ADD(PR_808, pt);
    for (b = 0; b < NBASS; b++)
        if (arg >> (9 + b) & 1u)
            bass_part(b, n);
}
static void render_sub(float *out_l, float *out_r, uint32_t n)
{
    int b, on2;
    uint32_t arg = n & 0xFFu, i, pt, there = plat_cpu2_on() ? bass_split() : 0;
    bass_buf[0] = out_l;
    bass_buf[1] = out_r;
    {   /* the beat for the inserts' PUMP: a 16th's length x 4, and where this stretch starts in the bar */
        float spb = (float)(seq_step_q8(&seq, RATE_16) >> 8) * 4.0f;
        if (spb > 0.0f)
            fxins_clock(spb, (float)pf.gph / spb);
    }
    arg |= there << 9;
    on2 = plat_cpu2_run(core2_job, arg | 0x100u);
    buf_clear(dry_l, n);
    buf_clear(dry_r, n);
    buf_clear(rev, n);
    buf_clear(dly, n);
    busb_plan(n);
    for (b = 0; b < NSLOTS; b++)
        if (mxm->slot[b].model != FXS_OFF)
            buf_clear(mxm->snd[b], n);
    {   /* the 909, straight into the mix: L, R and its voices' sends, then scaled in place */
        PROF_T(p9);
        if (!part_on(PART_909, drum909_active(&d909), n)) {
            drum909_render(&d909, mono, mono, mono, (int)n);   /* writes nothing; advances the noise */
            drum909_pan_settle(&d909);                    /* silent: pans move at once, no glide */
            mix_settle(PART_909);
            stem_out(USB_CH_909, 2, 0, 0, STEM_UNIT, STEM_UNIT, n);
        } else {
            drum909_render_st(&d909, dry_l, dry_r, rev, dly, (int)n);
            mx_strip_process(&mxm->s[PART_909], dry_l, dry_r, (int)n);   /* its channel strip (voice sends: pre) */
            strip_inserts(PART_909, dry_l, dry_r, n);
            perf_part(PART_909, dry_l, dry_r, n);
            mix_targets(PART_909, mix_level[PART_909]);
            buf_mid(mono, dry_l, dry_r, n);               /* the kit send: the whole machine, both sides */
            scale_glide(dry_l, &mix_glide[PART_909][GL_L], n);   /* (the part's PAN: in the kit's voices) */
            scale_glide(dry_r, &mix_glide[PART_909][GL_R], n);
            scale_glide(rev, &mix_glide[PART_909][GL_VREV], n);
            scale_glide(dly, &mix_glide[PART_909][GL_VDLY], n);
            stem_out(USB_CH_909, 2, dry_l, dry_r, STEM_UNIT, STEM_UNIT, n);   /* the mix holds only the 909 so far */
            busb_feed(PART_909, dry_l, dry_r, n);
            kit_sends(PART_909, mono, n);
        }
        PROF_ADD(PR_909, p9);
    }
    for (b = 0; b < NBASS; b++)
        if (!(there >> b & 1u)) {
            PROF_T(pb);
            bass_part(b, n);
            PROF_ADD(PR_303A + b, pb);
        }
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
    if (part_live[PART_808]) {
        busb_feed(PART_808, t0, tr, n);
        buf_add(dry_l, t0, n);
        buf_add(dry_r, tr, n);
        add_glide(rev, t1, &mix_glide[PART_808][GL_VREV], n);
        add_glide(dly, t2, &mix_glide[PART_808][GL_VDLY], n);
        kit_sends(PART_808, mono2, n);
    }
    for (b = 0; b < NBASS; b++)
        mono_mix(PART_303A + b, bass_buf[b], n);
    {
        PROF_T(pfx);
        float *al = mxm->al, *ar = mxm->ar;
        uint32_t two = rets_split();
        ret_buf[RET_A][0] = al;
        ret_buf[RET_A][1] = ar;
        ret_buf[RET_B][0] = mxm->dl;
        ret_buf[RET_B][1] = mxm->dr;
        for (b = 0; b < NSLOTS; b++) {                /* (what the parts were in, when two run at once) */
            ret_buf[RET_C + b][0] = two ? b ? out_l : t0 : al;
            ret_buf[RET_C + b][1] = two ? b ? out_r : tr : ar;
        }
        buf_clear(t1, n);                             /* t1 t2 (free now): the FX stem, every return */
        buf_clear(t2, n);
        if (two) {
            int there2 = plat_cpu2_run(rets_job, (n & 0xFFu) | two << 8);
            rets_run(~two, mono, n);
            if (!there2 || plat_cpu2_wait())          /* one core (or the second failed): here */
                rets_run(two, mono, n);
        }
        for (b = 0; b < NSLOTS; b++) {                /* the returns in their order: C, D, the delay, the reverb */
            float **s = ret_buf[RET_C + b];
            if (fxslot_idle(&mxm->slot[b]))
                continue;
            if (!two) {
                slot_ret(b, n);
                ret_strip(RET_C + b, s[0], s[1], mono, n);
            }
            buf_add(dry_l, s[0], n);
            buf_add(dry_r, s[1], n);
            buf_add(t1, s[0], n);
            buf_add(t2, s[1], n);
        }
        if (two) {
            buf_add(al, mxm->dl, n);
            buf_add(ar, mxm->dr, n);
        } else {
            room_delay(al, ar, mxm->dl, mxm->dr, n);
        }
        buf_add(t1, al, n);
        buf_add(t2, ar, n);
        for (i = 0; i < n; i++) {
            out_l[i] = dry_l[i] + al[i];
            out_r[i] = dry_r[i] + ar[i];
        }
        if (busb_on) {                                /* Bus B: its strip, its inserts, back into the mix */
            float gl, gr;
            mx_strip_process(&mxm->busb, mxm->bl, mxm->br, (int)n);
            strip_inserts(NPARTS + 1, mxm->bl, mxm->br, n);
            mx_strip_fader(&mxm->busb, &gl, &gr);
            glide_set(&mxm->bg[0], gl);
            glide_set(&mxm->bg[1], gr);
            add_glide(out_l, mxm->bl, &mxm->bg[0], n);
            add_glide(out_r, mxm->br, &mxm->bg[1], n);
        }
        fxbus_tail_st(&fx, out_l, out_r, (int)n);
        stem_out(USB_CH_FX, 2, t1, t2, STEM_UNIT, STEM_UNIT, n);
        PROF_ADD(PR_FX, pfx);
    }
    pf.gph += n;                                  /* GATE: samples into the bar */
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
static void stop_tick(uint32_t n)
{
    const float was = echo_g;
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
void engine_render(int32_t *out_lr, uint32_t n)
{
    static float out_l[256], out_r[256];
    uint32_t done = 0, i;
    float vol = usb_full ? 1.0f : (float)plat_master() / 4096.0f;   /* (FULL: engine_volume) */
    float pk;
    int p;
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
        i = eng_prof_frames >> 8 & 1u;                 /* (one 303's settings looked up a block) */
        arp_look((int)i);
        for (p = 0; p < NBASS; p++)
            arp_echo[p] -= arp_echo[p] != 0;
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
    while (done < n) {
        uint32_t k = arp_until(&seq, seq_until_event(&seq, n - done));
        render_sub(out_l + done, out_r + done, k);
        hush_at += hush_step * (float)k;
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
        pk = peak_of(out_l, out_r, n);
        strip_inserts(NPARTS, out_l, out_r, n);           /* the mix bus: its inserts, its compressor, the master */
        mx_buscomp_process(&mxm->bus, out_l, out_r, (int)n);
        master_process_st(&mst, out_l, out_r, (int)n, vol);
        perf_audio(out_l, out_r, n);                   /* PERFORM: TAPE STOP, REVERSE, FREEZE, SCRATCH */
        quiet_n = pk < 1e-4f && peak_of(out_l, out_r, n) < 1e-3f ? (quiet_n < 1u << 30 ? quiet_n + n : quiet_n) : 0u;
        if (hush_a != 1.0f || hush_b != 1.0f)
            for (i = 0; i < n; i++) {
                float g = hush_a + hush_step * (float)i;
                out_l[i] *= g;
                out_r[i] *= g;
            }
        hush_n = hush_a == 0.0f && hush_b == 0.0f ? hush_n + n : 0u;
        if (click_n)
            click_add(out_l, out_r, n, 0.3f * vol);
        PROF_ADD(PR_MST, pt);
    }
    for (i = 0; i < n; i++) {
        float l = out_l[i], r = out_r[i];            /* (out_scale: NORMAL 2^22, Felucca's; LOUD 2^23) */
        l = l > out_lim ? out_lim : l < -out_lim ? -out_lim : l;
        r = r > out_lim ? out_lim : r < -out_lim ? -out_lim : r;
        out_lr[2u * i] = (int32_t)(l * out_scale);
        out_lr[2u * i + 1u] = (int32_t)(r * out_scale);
        if (i & 1u)
            eng_scope[eng_scope_w++ & (SCOPE_N - 1u)] = (int16_t)(fm_clampf(out_l[i] + out_r[i], -2.0f, 2.0f) * 16383.5f);
    }
    {   /* the spectrum screen's history: what the USB recording gets, in mono (it only reads the sound) */
        int16_t *h = eng_hist;
        if (h) {
            uint32_t w = eng_hist_w;
            for (i = 0; i < n; i++) {
                int32_t s = ((out_lr[2u * i] >> 1) + (out_lr[2u * i + 1u] >> 1) + 128) >> 8;
                h[w++ & (EH_N - 1u)] = (int16_t)(s > 32767 ? 32767 : s);
            }
            eng_hist_w = w;
        }
    }
    for (p = 0; p < NPARTS; p++) {                      /* meters: peak hold, ~300 ms decay at the UI */
        uint32_t q = (uint32_t)(fm_minf(part_peak[p], 1.0f) * 32767.0f);
        if (q > eng_peak[p])
            eng_peak[p] = (uint16_t)q;
        part_peak[p] = 0.0f;
    }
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
        z = (uint8_t *)&pf;
        for (i = 0; i < sizeof pf; i++)
            z[i] = 0;
    }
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
