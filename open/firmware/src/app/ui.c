/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X user interface v2 (docs/plans/2026-10-03-ui.md): panel input, screens, the knob strip,
 * lists, questions, the readout, and the key lights.
 *
 * Grammar: ALGORITHM = part, PRESETS = pattern, SELECT = move (page / list row), KNOB 1-4 =
 * the four values in the knob strip (on every screen), SEL = open / run / yes, HOME = back.
 *
 * The screen is four bands (header, main top, main bottom, knob strip), each drawn into
 * Felucca's canvas and blitted only when its pixels changed: SPI time is the scarce thing.
 *
 * Keys: F3..G5; the 16 white keys are steps (HOME: patterns), the 11 black keys a drum
 * machine's tracks (HOME: part mutes). */
#include "x0x.h"
#include "../dsp/fastmath.h"
#include "../dsp/db10.h"
#include "../dsp/master.h"
#include "../dsp/mixer.h"                     /* MXS_* MXB_* (the strips, the bus compressor) */
#include "../dsp/fxslot.h"                    /* FXS_* (the send slots) */
#include "../dsp/fxins.h"                     /* FXI_* (the insert slots) */
#include "../dsp/bass303.h"                    /* BASS303_* (the 303's pages) */
#include "../seq/arp.h"
#include "../seq/tb3po.h"
#include "undo.c"

/* ================================================================ model === */
static const int8_t KEY_WHITE[NKEYS] = {0, -1, 1, -1, 2, -1, 3, 4, -1, 5, -1, 6, 7, -1, 8, -1, 9, -1, 10, 11, -1, 12, -1, 13, 14, -1, 15};
static const int8_t KEY_BLACK[NKEYS] = {-1, 0, -1, 1, -1, 2, -1, -1, 3, -1, 4, -1, -1, 5, -1, 6, -1, 7, -1, -1, 8, -1, 9, -1, -1, 10, -1};
static uint8_t WHITE_KEY[16], BLACK_KEY[11];

/* The screens, in groups: each page button has its own (GROUP), and pressing it again goes to the next */
enum { V_LIVE, V_SPEC, V_SONG, V_PUNCH, V_WIRES, V_REV, V_DLY, V_SLOTC, V_SLOTD, V_MUTES, V_SCENES, V_SOUND, V_MIX, V_STRIP,
       V_MASTER, V_EDIT, V_GLO, V_ARP, V_SCALE, V_LINE, V_STEPS, V_PERF, NVIEWS };
static const char *const VIEW_N[NVIEWS] = {"LIVE", "SPECTRUM", "SONG", "PUNCH", "WIRES", "REVERB", "DELAY", "SLOT C", "SLOT D", "MUTES",
                                           "SCENES", "SOUND", "MIXER", "CHANNEL", "MASTER", "EDIT", "SETUP", "ARP", "SCALE", "LINE", "STEPS",
                                           "PERFORMANCE"};
static const struct { uint8_t v, n; } GROUP[NB] = {
    [B_FX] = {V_PUNCH, 6}, [B_SEL] = {V_MUTES, 2}, [B_ENV] = {V_SOUND, 1}, [B_LFO] = {V_MIX, 3}, [B_EDIT] = {V_EDIT, 1},
    [B_GLO] = {V_GLO, 1}, [B_HOME] = {V_LIVE, 3}, [B_ARP] = {V_ARP, 3}, [B_SEQ] = {V_STEPS, 1}};
static const uint8_t ORDER[NPARTS] = {PART_303A, PART_303B, PART_808, PART_909};   /* the rack, top to bottom; the keys, left to right */
static const char *const PART_N[NPARTS] = {"909", "808", "303A", "303B"};
static const char *const PART_T[NPARTS] = {"909", "808", "303 A", "303 B"};

enum { O_NONE, O_ASK };                                /* a question in front of everything */
enum { ACT_NONE, ACT_SAVE, ACT_CLEAR_PART, ACT_CLEAR_PAT, ACT_COPY, ACT_RESET, ACT_ABOUT, ACT_SONG_INS,
       ACT_SONG_DEL, ACT_SONG_CLR, ACT_PERF, ACT_PERF_TEST };
enum { OV_NONE, OV_PAT, OV_COPY, OV_REC };             /* ui.over: HOME held: the patterns; SAVE held: where a copy goes; REC
                                                        * held: how it records */
typedef struct { uint8_t kind, a, b, c; } pref_t;      /* something a knob turns ("param refs" below) */

typedef struct {
    uint8_t view, part, prev_view;
    uint8_t sel[NKIT];
    uint8_t page[NVIEWS][NPARTS];      /* each screen's bank of knobs */
    uint8_t hpage[2][2];                  /* the held step's: a drum's, a 303's */
    uint8_t over;                      /* OV_* */
    uint8_t skins;                     /* GLO held: the skins and their colours */
    int8_t hb;                         /* the page button that goes back when it is let go, -1 none */
    uint8_t was;                       /* it was pressed on its own group: a tap is the next page */
    uint8_t latch;                     /* PUNCH: a press stays on */
    uint8_t dsol;                      /* MUTES: the black keys solo */
    uint8_t lastdrum;                  /* the drum machine last on screen: MUTES's black keys */
    int8_t dm_key;                     /* MUTES: the black key down, -1 none */
    uint8_t dm_kit, dm_solo, dm_was;   /* its machine; held on: a solo until let go; muted before the press */
    uint32_t dm_t;
    int8_t clip_part;                  /* EDIT's copy: this part's pattern clip_pat, -1 none */
    uint8_t clip_pat;
    uint8_t spage;                     /* the 16 steps the white keys show: 0 = 1-16 .. 3 = 49-64 */
    uint8_t pbank;                     /* the 16 patterns the white keys choose: 0 = 1-16, 1 = 17-32 */
    int8_t oct, aoct;                  /* the 303's keyboard; ARP's and SCALE's */
    uint8_t rec;
    uint8_t freeplay[NBASS];           /* FREE PLAY: the keys play the 303, nothing written (not saved) */
    uint8_t wpos[NPARTS];              /* step recording: the step each part writes next */
    uint8_t rlen;                      /* and how many steps a note takes, - 1 (it moves on by as many) */
    uint8_t rpage;                     /* REC held: its second four knobs */
    int8_t held_step;
    uint8_t step_edited;
    uint8_t step_preview;              /* the held step is sounding (only while stopped) */
    uint8_t step_created;              /* the press turned the held step on (its release keeps it) */
    int8_t hold_step;                  /* a drum machine: the step (white key) held, -1 none */
    uint8_t hold_created, hold_used;   /* drums: the press turned the step on; a knob used it */
    uint8_t lock_only;                 /* the held step was empty and got only p-locks: let go, it stays empty
                                        * (a trigless lock: the knob changes there, nothing plays) */
    uint8_t stepshow;                  /* the held step is on the screen, and on the knobs */
    uint32_t step_t;                   /* when it went down */
    uint8_t gen_stale[NBASS];          /* LINE's knobs changed since the line was written */
    uint32_t btn, keys, btn_used;
    int8_t chain_first;
    uint32_t enc_t[NE];
    uint8_t enc_run[NE];               /* quick detents in a row (acceleration waits for a spin) */
    char msg[32];
    uint32_t msg_until;
    int8_t touched;                    /* knob cell being turned (4 and up: another), -1 none */
    pref_t show;                       /* what it turns: the readout */
    uint32_t touch_until;
    int8_t show_step;                                 /* what is shown is the held step's (-1: no step was held) */
    uint8_t overlay;
    uint8_t list_sel;                  /* SETUP's line */
    uint8_t ask_act;
    uint16_t ask_arg;
    char ask_q[2][28];
    uint32_t frame;
    uint32_t dirty;
    uint32_t act_t;                    /* the last time anything was touched (autosave waits for quiet) */
    uint32_t saved_t;                  /* the last autosave */
    uint8_t last_autosave;             /* AUTOSAVE was just switched off: one more, which keeps that */
    uint8_t spring;                    /* the filter was turned with FX held: OFF as FX comes up */
    uint8_t fx_stay, fx_back;          /* FX came up under a finger on an effect: PUNCH stays until that is lifted; then where */
    uint32_t fx_t;                     /* the last time one was down */
    uint8_t lfo_keys;                  /* LFO held: what the black keys do is on the screen */
    uint32_t go_t;                     /* SEL let go of everything then */
    uint32_t notch_t;                  /* SELECT came to rest at OFF then */
    uint8_t help;                      /* the help card on screen: its button + 1, 0 none */
    uint32_t down_t[NB];               /* when each button went down */
    uint32_t turn_t;                   /* the last encoder turn */
    uint8_t song_sel;                  /* the SONG screen's bar */
} ui_t;
static ui_t ui;
/* something the project keeps changed: SAVE (or the autosave) has work to do */
static void mark_dirty(void) { ui.dirty = 1; }
#ifdef X0X_HOST
void ui_host_changed(void) { mark_dirty(); }        /* a test changed the project by itself: it has to be saved */
#endif

/* the encoders, read for the UI: a turn counts as being touched (the autosave waits for quiet) */
/* the panel worked over USB (rackproto.c PANEL), so that a test reaches what only a button does: up to two buttons
 * or keys at a time, each held for its own while and let go by itself, and turns of the knobs */
static struct { uint32_t t0, ms; uint8_t what, on; } rp_hold[2] X0X_POOL;   /* what: a button B_*, or 32 + key */
static int8_t rp_enc[NE] X0X_POOL;
static void rp_press(uint32_t what, uint32_t ms)
{
    int k = rp_hold[0].on ? 1 : 0;
    if (rp_hold[k].on || (what >= NB && (what < 32u || what >= 32u + NKEYS)))
        return;
    rp_hold[k].what = (uint8_t)what;
    rp_hold[k].t0 = plat_ms();
    rp_hold[k].ms = ms;
    rp_hold[k].on = 1;
}
static void rp_held(uint32_t *btn, uint32_t *keys)   /* each frame: what is held, over what the panel's own are */
{
    int k;
    for (k = 0; k < 2; k++) {
        if (!rp_hold[k].on) {
            rp_hold[k].what = 255;                    /* (its release has been read) */
            continue;
        }
        if (plat_ms() - rp_hold[k].t0 >= rp_hold[k].ms)
            rp_hold[k].on = 0;
        else if (rp_hold[k].what < 32u)
            *btn |= 1u << rp_hold[k].what;
        else
            *keys |= 1u << (rp_hold[k].what - 32u);
    }
}
static int32_t enc(int role)
{
    int32_t v = plat_enc(role) + rp_enc[role];
    rp_enc[role] = 0;
    if (v)
        ui.act_t = ui.turn_t = plat_ms();
    return v;
}

/* PERF (the performance screen and its test; see "performance" below) */
enum { PT_IDLE = -1, PT_DONE = 3 };
static struct {
    uint32_t t_ms, ticks, cyc, frames, prof[ENG_PROF_N], st[3];
    uint16_t mhz10;                    /* the CPU clock x 10; 0 = not known (no cycle counter) */
    uint8_t load, peak, stalls_on, have;
    uint16_t stage[ENG_PROF_N];        /* each stage's share of the CPU, x 10 (%) */
    uint16_t cps;                      /* the render's cycles per sample (cycle counter only) */
    uint8_t stall[3];                  /* fetch / read / write stall cycles, % */
    int8_t test, phase;                /* test: PT_IDLE, a scenario 0..2, PT_DONE (when phase is 4);
                                        * phase: 0 stop, 1 settle, 2 measure, 3 put back, 4 done */
    uint32_t test_t0;
    uint16_t res_load[3], res_cps[3];  /* per scenario: the render's share x 10, cycles per sample */
    uint8_t res_peak[3];
    pattern_t *pat;                    /* what the test changes, to put back */
    uint8_t ppat[NPARTS], song_on, ca, cb;
    uint32_t mute, solo;
    float bpm;
} perf = {.test = PT_IDLE};

static pattern_t *pat_of(int part) { return &proj.pat[seq.ppat[part]]; }
static pattern_t *cur_pat(void) { return pat_of(ui.part); }    /* the pattern the part on screen plays */
static int steps_view(void) { return ui.view == V_STEPS || ui.view == V_SOUND; }   /* the keys are the part's steps */
static int part_view(void) { return steps_view() || ui.view == V_EDIT || (ui.view >= V_ARP && ui.view <= V_LINE); }
static int arp_view(void) { return ui.view == V_ARP || ui.view == V_SCALE; }   /* the keys are a keyboard, the arpeggiator's */
static song_t *song(void) { return &proj.arr.song; }
static int is_303(void) { return ui.part == PART_303A || ui.part == PART_303B; }
static int is_drum(void) { return ui.part == PART_909 || ui.part == PART_808; }
/* the 303 on screen; on LINE with a drum machine picked, the first */
static int bidx(void) { return ui.part == PART_303B ? 1 : 0; }
static int kbd_on(void) { return is_303() && (ui.rec || ui.freeplay[bidx()]); }   /* the keys a keyboard */
static uint8_t kbd_held_note[NBASS];
static const uint8_t *arp_vals(int b)         /* 303 b's arpeggiator in the pattern it plays (arp_get), 0: all defaults */
{
    const int k = motion_find(proj.arr.lane, seq.ppat[PART_303A + b], PART_303A + b, T_ARP, (PART_303A + b) << 4, 0);
    return k < 0 ? 0 : proj.arr.lane[k].val;
}
static int held_note_of(const bpart_t *bp, int s);
static void sp_step(int s, int accent);       /* a step put on / off, to a screen reader */

/* ============================================================ text helpers === */
static char *put_s(char *b, const char *s)
{
    while (*s)
        *b++ = *s++;
    *b = 0;
    return b;
}
static char *put_i(char *b, int v)
{
    char t[12];
    int n = 0, neg = v < 0;
    uint32_t u = (uint32_t)(neg ? -v : v);
    do {
        t[n++] = (char)('0' + u % 10u);
        u /= 10u;
    } while (u);
    if (neg)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
    return b;
}
static const char *const NOTE_N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static char *put_note(char *b, int n)
{
    b = put_s(b, NOTE_N[(n % 12 + 12) % 12]);
    return put_i(b, n / 12 - 1);
}
static char *put_hex(char *b, uint32_t v, int digits)
{
    int i;
    for (i = digits - 1; i >= 0; i--)
        *b++ = "0123456789ABCDEF"[(v >> (4 * i)) & 15u];
    *b = 0;
    return b;
}

static void say_as(const char *a, const char *b, uint32_t flags)
{
    uint32_t n = 0;
    const char *s;
    for (s = a; *s && n < sizeof ui.msg - 1u; s++)
        ui.msg[n++] = *s;
    for (s = b; s && *s && n < sizeof ui.msg - 1u; s++)
        ui.msg[n++] = *s;
    ui.msg[n] = 0;
    ui.msg_until = plat_ms() + 1300u;
    ui.touched = -1;                              /* (the newest thing said is what shows) */
    ann_say(a, b, flags);                         /* and to a screen reader (announce.c) */
}
static void say(const char *a, const char *b) { say_as(a, b, ANN_NOW); }
/* something did not happen: a screen reader says it whole (what follows does not cut it off) */
static void warn(const char *a, const char *b) { say_as(a, b, ANN_NOW | ANN_KEEP); }

/* =============================================================== param refs === */
enum { R_NONE, R_ENG, R_SWING, R_DLEN, R_DRATE, R_BLEN, R_BRATE, R_BDIR, R_BTRANS, R_GEN,
       R_TEMPO, R_ACCENT, R_CLKOUT, R_NOTEOUT, R_PALETTE, R_SKIN, R_KEYLED, R_KEYSOUND, R_AUTOSAVE, R_ACT, R_SBAR, R_SPAT,
       R_SLEN, R_STALLS, R_HDR, R_TAPE, R_MIDICH, R_OUTLOUD, R_OUTPH, R_STOPECHO, R_SREP, R_BATT, R_USBFULL, R_FREEPLAY, R_CORES, R_CCOUT,
       R_MIXCH, R_BT, R_VLEN, R_REC,   /* R_REC: how it records (a: RC_*) */
       R_STEP, R_XF, R_LIVE, R_PART, R_ARP };   /* R_TAPE: the delay's one-knob TAPE (DIGI .. worn tape); R_STEP: the held step's own (a:
                                              * ST_*); R_XF: the crossfader; R_LIVE: the punch-ins' (a: LV_*); R_PART: SONG's part;
                                              * R_ARP: 303 a's arpeggiator (c: A_*) */
enum { ST_NOTE, ST_LEN, ST_SLIDE, ST_ACC, ST_VEL, ST_COND, ST_HITS, ST_MICRO, ST_RAMP, ST_RPITCH, NST };
enum { LV_REPLEN, LV_AMT, LV_AMT2, LV_ECHO };
enum { RC_MODE, RC_QUANT, RC_KEYS, RC_COUNT, RC_KNOBS, RC_STEP, RC_LEN };   /* (the first five: kept, proj.set.rec) */
enum { RM_NORMAL, RM_OVERDUB, RM_ADD };
#define PR(k, a, b, c) ((pref_t){(k), (a), (b), (c)})
#define NONE PR(R_NONE, 0, 0, 0)
/* MIDI CC (midicc.c) */
static uint8_t cc_hand X0X_POOL;       /* a knob or a list row is turning: what it changes goes out (CC OUT) */
static void cc_out_pref(pref_t r);
static void ed_mark(pref_t r);                /* editor.c: the rack protocol's change push */
static void cc_in_drain(void);
static void cc_snapshot(void);
static void cc_snap_tick(void);
static const x0x_param_t *step_desc(int k);   /* the held step's knobs ("the held step" below) */
static int step_get(int k);
static char *step_text(char *q, int k, int v);
static int trk_of(int part, int v);                 /* rec.c */
static int trk_step(int k);
static int trk_len(int k);
static int step_full(int k, int pat, int s);
static const x0x_param_t *live_desc(pref_t r);     /* perform.c */
static int live_get(pref_t r);
static void live_put(pref_t r, int v);
static int cursor(void);                      /* rec.c */
static int rec_len(void);
static void cursor_to(int s);
static void rec_fresh(void);
static int step_rec(void);
static int held_on(void);
static int held_any_step(void);
static int lockable(pref_t r);

static const char *const RATE_N[] = {"1/16", "1/16T", "1/32", "1/8T"};
static const char *const DIR_N[] = {"FWD", "REV", "PING", "RND"};
static const char *const ONOFF_N[] = {"OFF", "ON"};
static const char *const ROOT_N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const THEME_N[] = {"GREEN", "RED", "BLUE", "AMBER", "WHITE"};   /* the LED digits' colour */
enum { G_DENS, G_ACC, G_SLIDE, G_OCTS, G_ROOT, G_SCALE, G_BASE, G_MUT, NGEN };
static const x0x_param_t GEN_P[NGEN] = {
    {"DENS", 100, 70, 0}, {"ACCENT", 100, 40, 0}, {"SLIDE", 100, 25, 0}, {"OCTS", 2, 1, 0},
    {"ROOT", 11, 9, ROOT_N}, {"SCALE", NSCALES - 1, 0, SCALE_NAMES}, {"OCTAVE", 4, 1, 0},
    {"MUTATE", 16, 0, 0},
};
enum { SQ_SWING, SQ_DLEN, SQ_DRATE, SQ_BLEN, SQ_BRATE, SQ_BDIR, SQ_BTRANS, SQ_TEMPO, SQ_ACCENT, SQ_CLK, SQ_NOTES,
       SQ_THEME, SQ_KEYLED, SQ_KEYSOUND, SQ_AUTOSAVE, SQ_VLEN, NSQ };
static const char *const KEYSOUND_N[] = {"STOPPED", "ALWAYS"};
static const char *const LIGHTS_N[] = {"OFF", "ON", "KEYS"};   /* ON: the keys, and the unlit buttons glow */
static const x0x_param_t SEQ_P[NSQ] = {
    {"SWING", 100, 0, 0}, {"LENGTH", NSTEPS - 1, 15, 0}, {"RATE", 3, 0, RATE_N}, {"LENGTH", NSTEPS - 1, 15, 0},
    {"RATE", 3, 0, RATE_N}, {"PLAYS", 3, 0, DIR_N}, {"KEY", 48, 24, 0}, {"TEMPO", 255, 105, 0},
    {"ACCENT", 127, 88, 0}, {"CLOCK OUT", 1, 1, ONOFF_N}, {"NOTES OUT", 1, 0, ONOFF_N}, {"DIGITS", 4, 1, THEME_N},
    {"LIGHTS", 2, 1, LIGHTS_N}, {"KEY SOUND", 1, 0, KEYSOUND_N},
    {"AUTOSAVE", 1, 1, ONOFF_N}, {"DRUM LEN", NSTEPS - 1, 15, 0},
};
/* the skins (walnut.c; pixel.c: the other three) and their colours */
enum { SK_WW, SK_LV, SK_SM, SK_GR, NSKIN };
static const char *const SKIN_N[NSKIN] = {"WALNUT & WIRE", "LEVEL ONE", "SECOND SUMMER", "SIXTEEN TEETH"};
static const char *const LV_HUE[16] = {"MINT", "GREEN", "LIME", "YELLOW", "AMBER", "ORANGE", "RED", "ROSE", "PINK", "VIOLET",
                                     "INDIGO", "BLUE", "SKY", "TEAL", "SAND", "WHITE"};
static const char *const SM_HUE[5] = {"PINK", "BLUE", "GREEN", "ORANGE", "ULTRA"};
static const char *const GR_HUE[5] = {"PALLID", "BRUISE", "MOULD", "CLAY", "CHALK"};
static const x0x_param_t SKIN_P = {"SKIN", NSKIN - 1, 0, SKIN_N};
static const x0x_param_t HUE_P[NSKIN] = {{"COLOUR", 4, 0, THEME_N}, {"COLOUR", 15, 0, LV_HUE}, {"COLOUR", 4, 0, SM_HUE}, {"COLOUR", 4, 0, GR_HUE}};
/* proj.set.iface: bit 7 set (older projects may hold other numbers), the skin, its colour << 2, 64 = dark on light.
 * WALNUT & WIRE's colour is its digits' (proj.set.palette). */
static uint8_t skin_kept[NSKIN];                       /* each skin as it was left, until the power goes */
static int skin_of(int f) { return f & 0x80 ? f & 3 : SK_WW; }
static int hue_of(int f)
{
    const int k = skin_of(f), h = k ? f >> 2 & 15 : proj.set.palette;
    return h <= HUE_P[k].max ? h : 0;
}
static uint32_t skin_was, skin_seen, skin_ms;           /* as kept on the flash; as it was a moment ago, since when */
static int skin_now(void) { return skin_of(proj.set.iface); }
static int hue_now(void) { return hue_of(proj.set.iface); }
static void skin_set(int k)
{
    skin_kept[skin_now()] = proj.set.iface;
    proj.set.iface = (uint8_t)(0x80 | (skin_kept[k] & 0x7C) | k);
}
static void skin_hue(int h)
{
    if (skin_now())
        proj.set.iface = (uint8_t)((proj.set.iface & 0xC3) | h << 2);
    else
        proj.set.palette = (uint8_t)h;
}
static uint32_t skin_word(void)                        /* for project_skin_keep */
{
    uint32_t w = 5u << 28 | proj.set.iface | (uint32_t)(proj.set.palette & 15u) << 8;
    int k;
    for (k = 1; k < NSKIN; k++)
        w |= (uint32_t)(skin_kept[k] >> 2 & 31u) << (7 + 5 * k);
    return w;
}
static void skin_load(void)                            /* the project was loaded */
{
    const uint32_t w = project_skin();
    int k;
    for (k = 1; k < NSKIN; k++)
        skin_kept[k] = w ? (uint8_t)((w >> (7 + 5 * k) & 31u) << 2) : 0;
    skin_was = skin_seen = skin_word();
}
static const x0x_param_t ACT_P[] = {
    {"", 0, 0, 0}, {"SAVE PROJECT", 0, 0, 0}, {"CLEAR THIS PART", 0, 0, 0}, {"CLEAR PATTERN", 0, 0, 0},
    {"COPY PATTERN", 0, 0, 0}, {"FACTORY RESET", 0, 0, 0}, {"ABOUT", 0, 0, 0}, {"INSERT BAR", 0, 0, 0},
    {"DELETE BAR", 0, 0, 0}, {"CLEAR SONG", 0, 0, 0}, {"PERFORMANCE", 0, 0, 0}, {"RUN PERF TEST", 0, 0, 0},
};
static const x0x_param_t STALLS_P = {"STALLS", 1, 0, ONOFF_N};
static const x0x_param_t MIDICH_P[NPARTS] = {   /* 0 = OFF (no notes in or out), 1-16 */
    {"909 MIDI CH", 16, 10, 0}, {"808 MIDI CH", 16, 11, 0}, {"303A MIDI CH", 16, 2, 0}, {"303B MIDI CH", 16, 3, 0}};
static const char *const OUT_N[] = {"NORMAL", "LOUD"};
static const x0x_param_t OUT_P = {"OUTPUT", 1, 0, OUT_N};
static const char *const OUTPH_N[] = {"NORMAL", "FLIP R"};
static const char *const STOPECHO_N[] = {"FADE", "RING"};
static const x0x_param_t STOPECHO_P = {"STOP ECHOES", 1, 0, STOPECHO_N};
static const x0x_param_t OUTPH_P = {"OUT PHASE", 1, 0, OUTPH_N};
static const char *const USBA_N[] = {"FOLLOWS KNOB", "FULL"};
static const x0x_param_t USBA_P = {"USB AUDIO", 1, 0, USBA_N};
static const char *const CORES_N[] = {"ON", "OFF"};
static const x0x_param_t CORES_P = {"2ND CORE", 1, 0, CORES_N};   /* proj.set.one_core: at the next power-on */
static const char *const CCOUT_N[] = {"OFF", "KNOBS", "ALL"};
static const x0x_param_t CCOUT_P = {"CC OUT", 2, 0, CCOUT_N};       /* proj.set.cc_out: CC_OUT_* */
static const x0x_param_t MIXCH_P = {"MIX MIDI CH", 16, 1, 0};       /* 0 = OFF, 1-16 */
static const x0x_param_t BT_P = {"BLUETOOTH", 1, 1, ONOFF_N};     /* its value: how it stands (bt_text) */
static const x0x_param_t FREEPLAY_P = {"FREE PLAY", 1, 0, ONOFF_N};
static const x0x_param_t SREP_P = {"REPEAT", 7, 0, 0};    /* the bar plays 1-8 times */
static const char *const BATT_N[] = {"EMPTY", "1/3", "2/3", "FULL", "USB POWER", "..."};
static const x0x_param_t BATT_P = {"BATTERY", 5, 0, BATT_N};   /* read only (plat_battery) */
static const x0x_param_t SONG_P[] = {
    {"909", NPAT - 1, 0, 0}, {"808", NPAT - 1, 0, 0}, {"303A", NPAT - 1, 0, 0}, {"303B", NPAT - 1, 0, 0},
    {"LENGTH", NSONG, 0, 0},
};

/* the song's bar k exists from here on: a new bar repeats the one before (the first: what plays) */
static void song_fill(int k)
{
    song_t *sg = song();
    while (sg->len <= k && sg->len < NSONG) {
        song_bar_t *b = &sg->bar[sg->len];
        int p;
        if (sg->len)
            *b = sg->bar[sg->len - 1];
        else {
            for (p = 0; p < NPARTS; p++)
                b->pat[p] = seq.ppat[p];
            b->mute = 0;
        }
        sg->len++;
    }
}

/* how it records (rec.c): proj.set.rec, bit 7 set (older projects may hold anything), then the mode (0: OVERDUB), not
 * QUANTIZEd, the white keys, the count-in, the knobs */
static const uint8_t RS_AT[5] = {0, 2, 3, 5, 6}, RS_M[5] = {3, 1, 3, 1, 1};
static int rs_get(int k)
{
    const int v = proj.set.rec & 0x80 ? proj.set.rec >> RS_AT[k] & RS_M[k] : 0;
    return k == RC_MODE ? (v + 1) % 3 : k == RC_QUANT ? !v : v > 2 ? 0 : v;
}
static void rs_put(int k, int v)
{
    v = k == RC_MODE ? (v + 2) % 3 : k == RC_QUANT ? !v : v;
    proj.set.rec = (uint8_t)(0x80 | ((proj.set.rec & 0x80 ? proj.set.rec : 0) & ~(RS_M[k] << RS_AT[k])) | v << RS_AT[k]);
}
static const x0x_param_t *rec_desc(int k)
{
    static const char *const MN[3] = {"NORMAL", "OVERDUB", "ADD"}, *const KN[3] = {"STEPS", "VELOCITY", "ROLLS"},
                             *const NN[2] = {"ALL STEPS", "NOTES ONLY"};
    static const x0x_param_t D[RC_STEP] = {{"MODE", 2, 1, MN}, {"QUANTIZE", 1, 1, ONOFF_N}, {"KEYS", 2, 0, KN}, {"COUNT IN", 1, 0, ONOFF_N},
                                           {"KNOBS", 1, 0, NN}};
    static x0x_param_t s = {"STEP", 15, 0, 0};
    static const x0x_param_t l = {"LENGTH", 15, 0, 0};
    if (k == RC_STEP)
        s.max = (uint8_t)(rec_len() - 1);
    return k == RC_STEP ? &s : k == RC_LEN ? &l : &D[k];
}

static const x0x_param_t *pref_desc(pref_t r)
{
    switch (r.kind) {
    case R_ENG: return engine_param(r.a, r.b, r.c);
    case R_GEN: return &GEN_P[r.c % NGEN];
    case R_ARP: return &ARP_P[r.c % NARP];
    case R_SWING: return &SEQ_P[SQ_SWING];
    case R_DLEN: return &SEQ_P[SQ_DLEN];
    case R_DRATE: return &SEQ_P[SQ_DRATE];
    case R_VLEN: return &SEQ_P[SQ_VLEN];
    case R_BLEN: return &SEQ_P[SQ_BLEN];
    case R_BRATE: return &SEQ_P[SQ_BRATE];
    case R_BDIR: return &SEQ_P[SQ_BDIR];
    case R_BTRANS: return &SEQ_P[SQ_BTRANS];
    case R_TEMPO: return &SEQ_P[SQ_TEMPO];
    case R_ACCENT: return &SEQ_P[SQ_ACCENT];
    case R_CLKOUT: return &SEQ_P[SQ_CLK];
    case R_NOTEOUT: return &SEQ_P[SQ_NOTES];
    case R_PALETTE: return skin_now() ? &HUE_P[skin_now()] : &SEQ_P[SQ_THEME];
    case R_SKIN: return &SKIN_P;
    case R_KEYLED: return &SEQ_P[SQ_KEYLED];
    case R_KEYSOUND: return &SEQ_P[SQ_KEYSOUND];
    case R_AUTOSAVE: return &SEQ_P[SQ_AUTOSAVE];
    case R_ACT: return &ACT_P[r.a];
    case R_SBAR: {
        static x0x_param_t d = {"BAR", 0, 0, 0};
        d.max = (uint8_t)(song()->len < NSONG ? song()->len : NSONG - 1);
        return &d;
    }
    case R_SPAT: return &SONG_P[r.a % NPARTS];
    case R_MIDICH: return &MIDICH_P[r.a % NPARTS];
    case R_OUTLOUD: return &OUT_P;
    case R_OUTPH: return &OUTPH_P;
    case R_STOPECHO: return &STOPECHO_P;
    case R_USBFULL: return &USBA_P;
    case R_CORES: return &CORES_P;
    case R_CCOUT: return &CCOUT_P;
    case R_MIXCH: return &MIXCH_P;
    case R_BT: return &BT_P;
    case R_STEP: return step_desc(r.a);
    case R_XF:
    case R_LIVE: return live_desc(r);
    case R_PART: {
        static const char *const N[NPARTS] = {"303 A", "303 B", "808", "909"};
        static const x0x_param_t d = {"PART", NPARTS - 1, 0, N};
        return &d;
    }
    case R_FREEPLAY: return &FREEPLAY_P;
    case R_REC: return rec_desc(r.a);
    case R_SREP: return &SREP_P;
    case R_BATT: return &BATT_P;
    case R_SLEN: return &SONG_P[NPARTS];
    case R_STALLS: return &STALLS_P;
    case R_TAPE: {
        static const x0x_param_t d = {"TAPE", 127, 72, 0};
        return &d;
    }
    default: return 0;
    }
}

/* a drum's length: its own, or as long as its machine's pattern (track NDRUM, the accents: always that) */
static int drum_len(int kit, int v)
{
    int n = v < NDRUM ? engine_drum_len(kit, v) : 0;
    return n ? n : pat_of(kit)->drum[kit].len;
}
/* set to the pattern's own, the drum goes with it again, and follows it from then on */
static void drum_len_set(int kit, int v, int len)
{
    lane_t *L = proj.arr.lane;
    int k = motion_find(L, seq.ppat[kit], kit, T_DLEN, kit << 4, 0), j, any = 0;
    int val = len == pat_of(kit)->drum[kit].len ? (int)MOT_NONE : len;
    if (k < 0 && val == (int)MOT_NONE)
        return;
    if (k < 0 && (k = motion_alloc(L, seq.ppat[kit], kit, T_DLEN, kit << 4, 0)) < 0) {
        warn("MOTION FULL", 0);
        return;
    }
    L[k].val[v] = (uint8_t)val;
    for (j = 0; j < NDRUM; j++)
        any |= L[k].val[j] != MOT_NONE;
    if (!any)
        motion_clear(L, k);
}

/* a 303's arpeggiator: value i set (its default: MOT_NONE; all of them: no lane at all) */
static void arp_set(int b, int i, int v)
{
    lane_t *L = proj.arr.lane;
    const int p = PART_303A + b;
    int k = motion_find(L, seq.ppat[p], p, T_ARP, p << 4, 0), j;
    if (k < 0 && v == ARP_P[i].def)
        return;
    if (k < 0 && (k = motion_alloc(L, seq.ppat[p], p, T_ARP, p << 4, 0)) < 0) {
        warn("MOTION FULL", 0);
        return;
    }
    L[k].val[i] = (uint8_t)(v == ARP_P[i].def ? (int)MOT_NONE : v);
    for (j = 0; j < NARP && L[k].val[j] == MOT_NONE; j++)
        ;
    if (j == NARP)
        motion_clear(L, k);
    if (i == A_ON && v == ARP_OFF)                    /* what plays, ends */
        engine_arp(b, EA_CLEAR, 0, 0);
}

static int pref_get(pref_t r)
{
    switch (r.kind) {
    case R_ENG: return proj.sound.v[r.a][r.b][r.c];
    case R_SWING: return pat_of(PART_909)->swing;
    case R_DLEN: return pat_of(r.a)->drum[r.a].len - 1;
    case R_DRATE: return pat_of(r.a)->drum[r.a].rate;
    case R_VLEN: return drum_len(r.a, r.b) - 1;
    case R_BLEN: return pat_of(NKIT + r.a)->bass[r.a].len - 1;
    case R_BRATE: return pat_of(NKIT + r.a)->bass[r.a].rate;
    case R_BDIR: return pat_of(NKIT + r.a)->bass[r.a].dir;
    case R_BTRANS: return pat_of(NKIT + r.a)->bass[r.a].transpose;
    case R_ARP: return arp_get(arp_vals(r.a), r.c);
    case R_GEN: {
        const tb3po_cfg_t *g = &pat_of(NKIT + r.a)->bass[r.a].gen;
        switch (r.c) {
        case G_DENS: return g->density;
        case G_ACC: return g->accent;
        case G_SLIDE: return g->slide;
        case G_OCTS: return g->oct_range - 1;
        case G_ROOT: return g->root;
        case G_SCALE: return g->scale;
        case G_BASE: return g->base_oct;
        default: return g->mutate_bars;
        }
    }
    case R_TEMPO: return (int)(seq.bpm + 0.5f) - 20;
    case R_ACCENT: return seq.accent_q7;
    case R_CLKOUT: return seq.send_clock;
    case R_NOTEOUT: return seq.send_notes;
    case R_PALETTE: return hue_now();
    case R_SKIN: return skin_now();
    case R_KEYLED: return proj.set.keyled;
    case R_KEYSOUND: return proj.set.keysound;
    case R_AUTOSAVE: return !proj.set.autosave_off;
    case R_SBAR: return ui.song_sel;
    case R_SPAT: {
        const song_t *sg = song();
        int k = ui.song_sel < sg->len ? ui.song_sel : sg->len - 1;
        return k >= 0 ? sg->bar[k].pat[r.a] : seq.ppat[r.a];
    }
    case R_MIDICH: return seq.ch[r.a % NPARTS] == SEQ_CH_OFF ? 0 : seq.ch[r.a % NPARTS] + 1;
    case R_OUTLOUD: return proj.set.out_loud & 1;
    case R_OUTPH: return proj.set.out_loud >> 1 & 1;
    case R_STOPECHO: return proj.set.out_loud >> 2 & 1;
    case R_USBFULL: return proj.set.usb_full;
    case R_CORES: return proj.set.one_core;
    case R_CCOUT: return proj.set.cc_out <= CC_OUT_ALL ? proj.set.cc_out : CC_OUT_OFF;
    case R_MIXCH: return !proj.set.mix_ch ? 1 : proj.set.mix_ch > 16 ? 0 : proj.set.mix_ch;
    case R_BT: return !proj.set.ble_off;
    case R_STEP: return step_get(r.a);
    case R_XF:
    case R_LIVE: return live_get(r);
    case R_PART: {
        int i = 0;
        while (ORDER[i] != ui.part)
            i++;
        return i;
    }
    case R_FREEPLAY: return ui.freeplay[r.a];
    case R_REC: return r.a == RC_STEP ? cursor() : r.a == RC_LEN ? ui.rlen : rs_get(r.a);
    case R_SREP: return ui.song_sel < song()->len ? song()->bar[ui.song_sel].mute >> 5 : 0;
    case R_BATT: return plat_battery() < 0 ? 5 : plat_battery();
    case R_SLEN: return song()->len;
    case R_STALLS: return perf.stalls_on;
    case R_TAPE: return proj.sound.v[T_FX][1][0];       /* (fxbus's FX_DL_TAPE, which plays nothing) */
    default: return 0;
    }
}

static int8_t pref_fine;                               /* the tenths of a dB pref_set stores beside the knob (pref_db) */
/* An effect keeps its knobs: an insert's or a send slot's model that is switched off, or changed for another, finds them
 * as they were when it is chosen again. They are saved with the sound, in T_FINE's free voices 5-11 (zeros in an older
 * project: none), oldest first: the slot (1-16), the model, its knobs from MIX on. Only knobs that were moved take a
 * place, so turning MODEL past the others keeps theirs. Full, one goes whose slot has a newer one: with 14 slots each has
 * its last effect for sure. */
#define KEPT_N 15                                      /* (more than there are slots) */
#define KEPT_LEN (1 + FXI_NPOTS)
#define KEPT ((uint8_t *)&proj.sound + (T_FINE * NVOICES_MAX + 5) * NPARAMS_MAX)
#define DIST_KEPT proj.sound.v[T_FINE][11][15]         /* the type the master's DRIVE had when the knob was turned down to nothing */
typedef char kept_fits[KEPT_N * KEPT_LEN < 7 * NPARAMS_MAX && (int)FXS_NPOTS == (int)FXI_NPOTS && KEPT_N > (NPARTS + 2) * NINS + NSLOTS ? 1 : -1];
static void kept_drop(int n)
{
    int i;
    for (i = n * KEPT_LEN; i < KEPT_N * KEPT_LEN; i++)
        KEPT[i] = i < (KEPT_N - 1) * KEPT_LEN ? KEPT[i + KEPT_LEN] : 0;
}
static int kept_find(int from, int id, int model)      /* model 0: any */
{
    for (; from < KEPT_N; from++)
        if (KEPT[from * KEPT_LEN] == id && (!model || KEPT[from * KEPT_LEN + 1] == model))
            return from;
    return -1;
}
static void model_knobs(int t, int v, int b0, int was, int now)   /* that slot's MODEL went from was to now */
{
    const x0x_param_t *(*const desc)(int, int) = t == T_MIX ? fxins_param : fxslot_param;
    const int k0 = t == T_MIX ? (int)FXI_MIX : (int)FXS_P1;       /* (a send slot's LEVEL is the slot's own) */
    const int id = t == T_MIX ? 1 + (v - MIX_INS_V) * NINS + b0 / FXI_NPOTS : 15 + v - FX_SLOT_V;
    uint8_t *p = &proj.sound.v[t][v][b0];
    int k, n, moved = 0;
    if (was == now)
        return;
    if (was) {
        for (k = k0; k < FXI_NPOTS; k++)
            moved |= p[k] != desc(was, k)->def;
        if ((n = kept_find(0, id, was)) >= 0)          /* (an older firmware has been at the project) */
            kept_drop(n);
        if (moved) {
            if (KEPT[(KEPT_N - 1) * KEPT_LEN]) {
                for (n = 0; n < KEPT_N - 1 && KEPT[n * KEPT_LEN] != id && kept_find(n + 1, KEPT[n * KEPT_LEN], 0) < 0; n++)
                    ;
                kept_drop(n);
            }
            for (n = 0; KEPT[n * KEPT_LEN]; n++)
                ;
            n *= KEPT_LEN;
            KEPT[n] = (uint8_t)id;
            KEPT[n + 1] = (uint8_t)was;
            for (k = k0; k < FXI_NPOTS; k++)
                KEPT[n + 1 + k] = p[k];
        }
    }
    n = now ? kept_find(0, id, now) : -1;
    for (k = k0; k < FXI_NPOTS; k++) {
        const x0x_param_t *d = desc(now, k);
        const int x = n < 0 ? d->def : KEPT[n * KEPT_LEN + 1 + k];
        p[k] = (uint8_t)(x > d->max ? d->max : x);
        engine_set(t, v, b0 + k, p[k]);
    }
    if (n >= 0)
        kept_drop(n);
}

static void pref_set(pref_t r, int v)
{
    const x0x_param_t *d = pref_desc(r);
    int was;
    if (!d || r.kind == R_ACT)
        return;
    v = v < 0 ? 0 : v > d->max ? d->max : v;
    if (r.kind == R_ENG && r.a == T_FX && r.b == 1 && r.c == 0)
        r = PR(R_TAPE, 0, 0, 0);                    /* (the rack's address of the one-knob TAPE) */
    if (r.kind == R_XF || r.kind == R_LIVE) {
        live_put(r, v);
        return;
    }
    if (r.kind == R_PART) {
        ui.part = ORDER[v];
        return;
    }
    if (r.kind == R_REC && r.a >= RC_STEP) {
        if (r.a == RC_STEP)
            cursor_to(v);
        else
            ui.rlen = (uint8_t)v;
        return;
    }
    mark_dirty();
    switch (r.kind) {
    case R_REC:
        rs_put(r.a, v);
        if (r.a == RC_MODE)
            rec_fresh();
        break;
    case R_ENG:
        was = proj.sound.v[r.a][r.b][r.c];
        proj.sound.v[r.a][r.b][r.c] = (uint8_t)v;
        engine_fine_put(&proj.sound, r.a, r.b, r.c, pref_fine);
        engine_set(r.a, r.b, r.c, engine_snd(&proj.sound, r.a, r.b, r.c));
        if (r.a == T_MST && r.b == 0 && r.c == MST_COMP1) {        /* the macros: the details they set, for the list */
            engine_fine_put(&proj.sound, T_MST, 0, MST_THRESH, 0);
            engine_fine_put(&proj.sound, T_MST, 0, MST_MAKEUP, 0);
            master_comp1_pots(v, &proj.sound.v[T_MST][0][MST_THRESH], &proj.sound.v[T_MST][0][MST_RATIO],
                              &proj.sound.v[T_MST][0][MST_MAKEUP]);
        } else if (r.a == T_MST && r.b == 0 && r.c == MST_DJF)
            master_djf_pots(v, &proj.sound.v[T_MST][0][MST_MODE], &proj.sound.v[T_MST][0][MST_CUTOFF]);
        else if (r.a == T_MIX && r.b >= MIX_INS_V && r.c % FXI_NPOTS == FXI_MODEL)
            model_knobs(T_MIX, r.b, r.c, was, v);
        else if (r.a == T_FX && r.b >= FX_SLOT_V && r.b < FX_SLOT_V + NSLOTS && r.c == FXS_MODEL)
            model_knobs(T_FX, r.b, 0, was, v);
        break;
    case R_SWING: pat_of(PART_909)->swing = (uint8_t)v; break;
    case R_DLEN: pat_of(r.a)->drum[r.a].len = (uint8_t)(v + 1); break;
    case R_DRATE: pat_of(r.a)->drum[r.a].rate = (uint8_t)v; break;
    case R_VLEN: drum_len_set(r.a, r.b, v + 1); break;
    case R_BLEN: pat_of(NKIT + r.a)->bass[r.a].len = (uint8_t)(v + 1); break;
    case R_BRATE: pat_of(NKIT + r.a)->bass[r.a].rate = (uint8_t)v; break;
    case R_BDIR: pat_of(NKIT + r.a)->bass[r.a].dir = (uint8_t)v; break;
    case R_BTRANS: pat_of(NKIT + r.a)->bass[r.a].transpose = (uint8_t)v; break;
    case R_ARP: arp_set(r.a, r.c, v); break;
    case R_GEN: {
        tb3po_cfg_t *g = &pat_of(NKIT + r.a)->bass[r.a].gen;
        switch (r.c) {
        case G_DENS: g->density = (uint8_t)v; break;
        case G_ACC: g->accent = (uint8_t)v; break;
        case G_SLIDE: g->slide = (uint8_t)v; break;
        case G_OCTS: g->oct_range = (uint8_t)(v + 1); break;
        case G_ROOT: g->root = (uint8_t)v; break;
        case G_SCALE: g->scale = (uint8_t)v; break;
        case G_BASE: g->base_oct = (uint8_t)v; break;
        default: g->mutate_bars = (uint8_t)v; break;
        }
        if (r.c != G_MUT)                            /* the line stays: the settings are the next NEW / MUTATE's */
            ui.gen_stale[r.a] = 1;
        break;
    }
    case R_TEMPO: seq.bpm = (float)(v + 20); break;
    case R_ACCENT: seq.accent_q7 = (uint8_t)v; break;
    case R_CLKOUT: seq.send_clock = (uint8_t)v; break;
    case R_NOTEOUT: seq.send_notes = (uint8_t)v; break;
    case R_PALETTE: skin_hue(v); break;
    case R_SKIN: skin_set(v); break;
    case R_KEYLED: proj.set.keyled = (uint8_t)v; break;
    case R_KEYSOUND: proj.set.keysound = (uint8_t)v; break;
    case R_AUTOSAVE: proj.set.autosave_off = (uint8_t)!v; ui.last_autosave = (uint8_t)!v; break;
    case R_SBAR: ui.song_sel = (uint8_t)v; break;
    case R_SPAT:
        song_fill(ui.song_sel);
        song()->bar[ui.song_sel].pat[r.a] = (uint8_t)v;
        break;
    case R_MIDICH: engine_midi_let_go(r.a % NPARTS); seq.ch[r.a % NPARTS] = (uint8_t)(v ? v - 1 : SEQ_CH_OFF); break;
    case R_OUTLOUD: proj.set.out_loud = (uint8_t)((proj.set.out_loud & 6) | v); engine_out_loud(v); break;
    case R_OUTPH: proj.set.out_loud = (uint8_t)((proj.set.out_loud & 5) | v << 1); engine_out_flip(v); break;
    case R_STOPECHO: proj.set.out_loud = (uint8_t)((proj.set.out_loud & 3) | v << 2); engine_stop_ring(v); break;
    case R_USBFULL: proj.set.usb_full = (uint8_t)v; engine_usb_full(v); break;
    case R_CORES:
        proj.set.one_core = (uint8_t)v;
        say("AT THE NEXT POWER-ON", 0);
        break;
    case R_CCOUT: proj.set.cc_out = (uint8_t)v; project_apply_cc(); break;
    case R_MIXCH: proj.set.mix_ch = (uint8_t)(v ? v : 17); project_apply_cc(); break;
    case R_BT: {
        char nm[28];
        proj.set.ble_off = (uint8_t)!v;
        plat_bt_set(v);
        plat_bt_name(nm, sizeof nm);
        if (v && plat_bt_state() == PLAT_BT_WAIT)
            say("BLUETOOTH STARTS", "WHEN SILENT");
        else
            say(v ? "BLUETOOTH ON:" : "BLUETOOTH OFF", v ? nm : 0);
        break;
    }
    case R_FREEPLAY:
        ui.freeplay[r.a] = (uint8_t)v;
        if (!v && kbd_held_note[r.a]) {                /* a key still down: let it go */
            engine_key_off(r.a, kbd_held_note[r.a]);
            kbd_held_note[r.a] = 0;
        }
        break;
    case R_SREP:
        if (ui.song_sel < NSONG) {
            song_bar_t *b;
            song_fill(ui.song_sel);
            b = &song()->bar[ui.song_sel];
            b->mute = (uint8_t)((b->mute & 0x1Fu) | v << 5);
        }
        break;
    case R_TAPE: {                                    /* 0..15 the clean digital delay; above, tape, wearing */
        uint8_t ty = (uint8_t)(v >= 16), we = (uint8_t)(ty ? (v - 16) * 127 / 111 : proj.sound.v[T_FX][0][FX_DL_WEAR]);
        proj.sound.v[T_FX][1][0] = (uint8_t)v;
        proj.sound.v[T_FX][0][FX_DL_TYPE] = ty;
        proj.sound.v[T_FX][0][FX_DL_WEAR] = we;
        engine_set(T_FX, 0, FX_DL_TYPE, ty);
        engine_set(T_FX, 0, FX_DL_WEAR, we);
        break;
    }
    case R_STALLS:
        perf.stalls_on = (uint8_t)v;
        plat_stalls_enable(v);
        perf.have = 0;                                /* the next window starts the counts again */
        break;
    case R_SLEN:
        if (v > song()->len)
            song_fill(v - 1);
        else
            song()->len = (uint16_t)v;
        if (ui.song_sel > song()->len)
            ui.song_sel = (uint8_t)(song()->len < NSONG ? song()->len : NSONG - 1);
        break;
    default: break;
    }
    cc_out_pref(r);
    ed_mark(r);
}

/* a name in capitals (the engines' own are mixed case): two at a time */
static const char *caps_of(const char *n)
{
    static char t[2][24];
    static int w;
    char *q = t[w ^= 1];
    int i;
    for (i = 0; n[i] && i < 23; i++)
        q[i] = n[i] >= 'a' && n[i] <= 'z' ? (char)(n[i] - 32) : n[i];
    q[i] = 0;
    return q;
}

static const char *slot_name(int s)                    /* send slot C or D: its effect; empty, its letter */
{
    const x0x_param_t *d = engine_param(T_FX, FX_SLOT_V + s, FXS_MODEL);
    const int m = proj.sound.v[T_FX][FX_SLOT_V + s][FXS_MODEL];
    return m && d && d->names ? d->names[m > d->max ? d->max : m] : s ? "SEND D" : "SEND C";
}
/* a knob's label: whose it is, the page says */
static const char *pref_name(pref_t r)
{
    static const char *const LONG[][2] = {{"EnvMod", "ENV"}, {"DrvTyp", "TYPE"}, {"AccDec", "ACC DEC"}, {"P.Dpth", "DEPTH"}, {"Rev", "REVERB"},
                                          {"Dly", "DELAY"}, {"FDBK", "FEEDBACK"}, {"RELEAS", "RELEASE"}, {"LF BEL", "LF BELL"},
                                          {"HF BEL", "HF BELL"}, {"PREDLY", "PRE DELAY"}};
    const x0x_param_t *d = pref_desc(r);
    const char *n = d ? d->name : "";
    uint32_t i, k;
    if (r.kind == R_SPAT)
        return "PATTERN";
    if (r.kind != R_ENG)
        return n;
    if ((r.a == T_909 || r.a == T_808) && r.b == NDRUM)
        return r.a == T_909 && r.c == 1 ? "VELOCITY" : "ACCENT";   /* how much accents, and velocities, count */
    if (r.a == T_303 && r.c == BASS303_CUTOFF && (ui.over == OV_PAT || ui.view <= V_SPEC || ui.view == V_MUTES || ui.view == V_SCENES))
        return r.b ? "303B CUT" : "303A CUT";          /* (both basses' under the hands) */
    if (r.a == T_MIX && r.b < NPARTS) {
        if (ui.view == V_MIX && ui.over != OV_PAT)     /* the mixer: a channel a knob */
            return PART_T[r.b];
        switch (r.c) {
        case MX_LEVEL: return "LEVEL";
        case MX_REV: return "REVERB";
        case MX_DLY: return "DELAY";
        case MX_PAN: return "PAN";
        case MX_SND_C:
        case MX_SND_D: return slot_name(r.c == MX_SND_D);
        case MX_BUSB: return "BUS B";
        case MX_LF: return "LOW";
        case MX_MF: return "MID";
        case MX_HF: return "HIGH";
        case MX_HPF: return "LOW CUT";
        default: break;
        }
    } else if (r.a == T_FX && r.b >= FX_RET_V && r.b <= FX_BUSB_V)
        switch (r.c) {
        case MXS_LF: return "LOW";
        case MXS_MF: return "MID";
        case MXS_HF: return "HIGH";
        case MXS_HPF: return "LOW CUT";
        default: break;
        }
    else if (r.a == T_FX)
        switch (r.b * NPARAMS_MAX + r.c) {             /* (fxbus.h's parameter: engine.h) */
        case FX_RV_DECAY: return "DECAY";
        case FX_RV_TONE: case FX_DL_TONE: return "TONE";
        case FX_DL_TIME: return "TIME";
        case FX_DL_FDBK: return "FEEDBACK";
        case FX_RV_HPF: case FX_DL_HPF: return "LOW CUT";
        case FX_RV_LEVEL: case FX_DL_LEVEL: return "LEVEL";
        case FX_DL_WIDTH: return "WIDTH";
        case FX_COMP: return "GLUE";
        default: break;
        }
    for (i = 0; i < sizeof LONG / sizeof LONG[0]; i++) {
        for (k = 0; n[k] && n[k] == LONG[i][0][k]; k++)
            ;
        if (n[k] == LONG[i][0][k])
            return LONG[i][1];
    }
    return n;
}

/* a pan: a part's (MIX) or a drum voice's ("Pan", its last pot): drawn L / C / R, its arc from the middle */
static int is_pan(pref_t r)
{
    const x0x_param_t *d;
    if (r.kind != R_ENG)
        return 0;
    if (r.a == T_MIX)
        return r.b < NPARTS && r.c == MX_PAN;
    d = pref_desc(r);
    return (r.a == T_909 || r.a == T_808) && d && d->name[0] == 'P' && d->name[1] == 'a' && d->name[2] == 'n' &&
           !d->name[3];
}

/* the value, as a number and a unit ("-6" "dB"); a switch gives its name and no unit */
/* the master's DRIVE: its amount does nothing while its type (DIST, in the list) is off */
static int is_mst_drive(pref_t r) { return r.kind == R_ENG && r.a == T_FX && r.b == 0 && r.c == FX_DRIVE; }
static int mst_drive_off(void) { return !proj.sound.v[T_FX][0][FX_DIST]; }

/* tenths of a dB: "+1.2", "-14.0", "0": always the tenth, which a slow turn moves */
static void put_db(char *q, int t10)
{
    if (t10)
        *q++ = t10 > 0 ? '+' : '-';
    t10 = t10 < 0 ? -t10 : t10;
    q = put_i(q, t10 / 10);
    if (t10) {
        *q++ = '.';
        put_i(q, t10 % 10);
    }
}

static void pref_value_of(pref_t r, int v, char *num, char *unit)
{
    const x0x_param_t *d = pref_desc(r);
    int t10;
    *num = *unit = 0;
    if (r.kind == R_STEP && d && !d->names) {
        step_text(num, r.a, v);
        return;
    }
    if (r.kind == R_XF) {
        if (v == 0 || v >= 127)
            put_s(num, v ? "B" : "A");
        else
            put_s(put_i(num, v * 100 / 127), "% B");
        return;
    }
    if (!d || r.kind == R_ACT)
        return;
    if (d->names) {                                      /* (a value past the list, from a damaged or newer
                                                          * save, shows as the list's last) */
        put_s(num, d->names[v < 0 ? 0 : v > d->max ? d->max : v]);
        return;
    }
    if (r.kind == R_TAPE) {
        if (v < 16)
            put_s(num, "DIGI");
        else {
            put_i(num, (v - 16) * 100 / 111);
            put_s(unit, "%");
        }
        return;
    }
    if (is_pan(r)) {                                     /* L64 .. C .. R63 */
        if (v == 64)
            put_s(num, "C");
        else
            put_i(put_s(num, v < 64 ? "L" : "R"), v < 64 ? 64 - v : v - 64);
        return;
    }
    switch (r.kind) {
    case R_ENG:
        if (engine_db10(r.a, r.b, r.c, v, &t10)) {       /* a level, an EQ band, the master's: in dB */
            if (t10 == DB10_OFF)
                put_s(num, "OFF");
            else {
                put_db(num, t10 + (v == pref_get(r) ? engine_fine(&proj.sound, r.a, r.b, r.c) : 0));
                if (r.a == T_MST && r.c == MST_PUMP && num[0] == '+')
                    put_s(num, num + 1);               /* (how far it ducks: no plus) */
                put_s(unit, "dB");
            }
            return;
        }
        if (r.a == T_MST && r.b == 0) {                              /* the master formats itself: "-12dB" */
            char t[16], *q = t;
            engine_master_format(r.c, t);
            while (*q && (*q == '-' || *q == '.' || (*q >= '0' && *q <= '9')))
                q++;
            put_s(q == t ? num : unit, q);             /* (a word alone is the value) */
            if (q != t) {
                *q = 0;
                put_s(num, t);
            }
            return;
        }
        if (r.a == T_MIX && r.b < NPARTS) {
            put_i(num, v * 100 / 127);
            put_s(unit, "%");
            return;
        }
        if (r.a == T_FX && r.b == 0 && (r.c == FX_RV_HPF || r.c == FX_DL_HPF)) {   /* the low cuts: 30 .. 800 Hz */
            int hz = (int)(30.0f * fm_exp2f((float)v * (4.7369656f / 127.0f)) + 0.5f);
            put_i(num, hz < 100 ? hz : (hz + 5) / 10 * 10);
            put_s(unit, "Hz");
            return;
        }
        if (is_mst_drive(r) && mst_drive_off()) {
            put_s(num, "OFF");
            return;
        }
        put_i(num, v);
        return;
    case R_VLEN:
        if (v + 1 == pat_of(r.a)->drum[r.a].len && !engine_drum_len(r.a, r.b)) {   /* goes with its machine */
            put_s(num, "SAME");
            return;
        }
        /* fall through */
    case R_DLEN:
    case R_BLEN: put_i(num, v + 1); return;
    case R_BTRANS: {
        char *q = num;
        if (v > 24)
            *q++ = '+';
        put_i(q, v - 24);
        return;
    }
    case R_SWING: put_i(num, 50 + v / 4); put_s(unit, "%"); return;
    case R_GEN:
        if (r.c == G_OCTS || r.c == G_BASE)
            put_i(num, v + 1);
        else if (r.c == G_MUT) {
            if (!v)
                put_s(num, "OFF");
            else {
                put_i(num, v);
                put_s(unit, "bar");
            }
        } else {
            put_i(num, v);
            put_s(unit, "%");
        }
        return;
    case R_ARP:
        if (r.c == A_GATE || r.c == A_CHANCE)
            put_s(unit, "%");
        else if (r.c == A_HITS && !v) {
            put_s(num, "ALL");
            return;
        }
        put_i(num, r.c == A_GATE || r.c == A_CHANCE ? (v + 1) * 5 : v + (r.c == A_OCTS || r.c == A_STEPS));
        return;
    case R_TEMPO: put_i(num, v + 20); put_s(unit, "bpm"); return;
    case R_REC:
    case R_SBAR: put_i(num, v + 1); return;
    case R_SPAT: put_i(num, v + 1); return;
    case R_MIDICH:
    case R_MIXCH: if (v) put_i(num, v); else put_s(num, "OFF"); return;
    case R_BT: {
        static const char *const N[] = {"OFF", "WHEN STOPPED", "FAILED", "ON", "CONNECTED"};
        put_s(num, N[v ? plat_bt_state() : 0]);
        return;
    }
    case R_SREP: num[0] = 'x'; put_i(num + 1, v + 1); return;
    case R_SLEN: put_i(num, v); put_s(unit, "bar"); return;
    default: put_i(num, v); return;
    }
}
static int lock_step(void);
static int lock_of(pref_t r, int s);
static int pref_shown(pref_t r)                       /* a step held: its own value of r, where it has one */
{
    int k = lock_of(r, lock_step());
    return k >= 0 ? k : is_mst_drive(r) && mst_drive_off() ? 0 : pref_get(r);
}
static void pref_value(pref_t r, char *num, char *unit) { pref_value_of(r, pref_shown(r), num, unit); }

/* ===================================================================== pages === */
/* A page's knobs come in banks of four (OCT- / OCT+). While a step is held, the banks are the step's own: how it
 * plays, then the part's sound knobs as p-locks. */
#define MAXPAGES 20
typedef struct {
    pref_t r[MAXPAGES][4];
    char title[MAXPAGES][12];
    int n;
} pages_t;
static pages_t pg;

static void add_page(const char *t, pref_t a, pref_t b, pref_t c, pref_t d)
{
    int k;
    if (pg.n >= MAXPAGES)
        return;
    pg.r[pg.n][0] = a;
    pg.r[pg.n][1] = b;
    pg.r[pg.n][2] = c;
    pg.r[pg.n][3] = d;
    for (k = 0; t[k] && k < 11; k++)
        pg.title[pg.n][k] = t[k];
    pg.title[pg.n][k] = 0;
    pg.n++;
}
/* n of a voice's parameters, by index, four a bank */
static void add_eng(const char *title, int t, int v, const uint8_t *i, int n)
{
    int k;
    pref_t r[4];
    for (k = 0; k < n || k & 3; k++) {
        r[k & 3] = k < n ? PR(R_ENG, t, v, i[k]) : NONE;
        if ((k & 3) == 3)
            add_page(title, r[0], r[1], r[2], r[3]);
    }
}
static int name_is(const x0x_param_t *d, const char *n)
{
    const char *a = d ? d->name : "";
    while (*a && *a == *n) {
        a++;
        n++;
    }
    return !*a && !*n;
}
static int find_i(int t, int v, const char *n)       /* the voice's parameter of that name, -1 none */
{
    int i;
    for (i = 0; i < engine_nparams(t, v); i++)
        if (name_is(engine_param(t, v, i), n))
            return i;
    return -1;
}
/* a drum's parameters in the order its knobs have them: TUNE, DECAY, the rest of the sound, the drive, then level, pan and sends */
static int drum_order(int t, int v, uint8_t *o)
{
    static const char *const LAST[6] = {"Drive", "Dist", "Level", "Pan", "Rev", "Dly"}, *const FIRST[2] = {"Tune", "Decay"};
    int n = 0, i, k;
    for (k = 0; k < 2; k++)
        if ((i = find_i(t, v, FIRST[k])) >= 0)
            o[n++] = (uint8_t)i;
    for (i = 0; i < engine_nparams(t, v) && n < NPARAMS_MAX; i++) {
        for (k = 0; k < 6 && !name_is(engine_param(t, v, i), LAST[k]); k++)
            ;
        if (k == 6 && !name_is(engine_param(t, v, i), FIRST[0]) && !name_is(engine_param(t, v, i), FIRST[1]))
            o[n++] = (uint8_t)i;
    }
    for (k = 0; k < 6 && n < NPARAMS_MAX; k++)
        if ((i = find_i(t, v, LAST[k])) >= 0)
            o[n++] = (uint8_t)i;
    return n;
}
/* an insert's knobs: its model and mix, then those the model has */
static void add_insert(const char *t, int v, int slot)
{
    uint8_t o[FXI_NPOTS] = {(uint8_t)(slot * FXI_NPOTS + FXI_MODEL), (uint8_t)(slot * FXI_NPOTS + FXI_MIX)};
    int n = 2, i;
    if (!proj.sound.v[T_MIX][v][slot * FXI_NPOTS + FXI_MODEL])
        n = 1;
    for (i = 0; i < 4 && n > 1; i++) {
        const x0x_param_t *d = engine_param(T_MIX, v, slot * FXI_NPOTS + FXI_P1 + i);
        if (d && !name_is(d, "-"))
            o[n++] = (uint8_t)(slot * FXI_NPOTS + FXI_P1 + i);
    }
    add_eng(t, T_MIX, v, o, n);
}
/* an effect's way back into the mix: its own channel strip and what it sends on */
static void add_return(int k)
{
    static const uint8_t A[] = {MXS_FADER, MXS_PAN, MXS_MUTE, MXS_COMP}, L[] = {MXS_LF_BELL, MXS_HF_BELL},
                         E[] = {MXS_LF, MXS_MF, MXS_HF, MXS_HPF};
    uint8_t o[NRET + 1];
    int n = 0, q;
    add_eng("RETURN", T_FX, FX_RET_V + k, A, 4);
    if (k != RET_B)
        add_eng("RETURN EQ", T_FX, FX_RET_V + k, E, 4);
    else
        add_eng("ECHO CUT", T_FX, FX_RET_V + k, E + 3, 1);
    add_eng("EQ SHAPE", T_FX, FX_RET_V + k, L, 2);
    for (q = 0; q < NRET; q++)                         /* only to the effects after it */
        if (engine_ret_sends_to(k, q))
            o[n++] = (uint8_t)(RT_SND_A + q);
    o[n++] = RT_BUSB;
    add_eng("SENDS ON", T_FX, FX_RET_V + k, o, n);
}

/* where a screen's bank is kept: per part on the part's screens, else one per screen */
static int held_on(void) { return ui.stepshow && held_any_step() >= 0; }
static uint8_t *page_of(int view)
{
    if (view == ui.view && held_on())
        return &ui.hpage[is_303()][view == V_SOUND];
    return &ui.page[view][view == V_SOUND || view == V_STRIP || (view >= V_ARP && view <= V_LINE) || view == V_EDIT ? ui.part : 0];
}

static void build_held(void)
{
    int p = ui.part;
    if (is_drum()) {
        uint8_t o[NPARAMS_MAX];
        int t = p == PART_909 ? T_909 : T_808, n = drum_order(t, ui.sel[p], o), i, m = 0;
        add_page("", PR(R_STEP, ST_VEL, 0, 0), PR(R_STEP, ST_COND, 0, 0), PR(R_STEP, ST_HITS, 0, 0), PR(R_STEP, ST_MICRO, 0, 0));
        add_page("", PR(R_STEP, ST_RAMP, 0, 0), PR(R_STEP, ST_RPITCH, 0, 0), PR(R_STEP, ST_ACC, 0, 0), NONE);
        for (i = 0; i < n; i++)                        /* (what a lane can hold) */
            if (lockable(PR(R_ENG, t, ui.sel[p], o[i])))
                o[m++] = o[i];
        add_eng("LOCK", t, ui.sel[p], o, m);
    } else {
        static const uint8_t O[] = {BASS303_CUTOFF, BASS303_RESO, BASS303_ENVMOD, BASS303_DECAY, BASS303_ACCENT, BASS303_WAVE,
                                    BASS303_DRIVE, BASS303_DRVTYPE, BASS303_SLIDE, BASS303_TUNE, BASS303_VOLUME, BASS303_ACCDEC};
        static const uint8_t M[] = {MX_LEVEL, MX_PAN, MX_REV, MX_DLY};
        add_page("", PR(R_STEP, ST_NOTE, 0, 0), PR(R_STEP, ST_LEN, 0, 0), PR(R_STEP, ST_SLIDE, 0, 0), PR(R_STEP, ST_ACC, 0, 0));
        add_page("", PR(R_STEP, ST_VEL, 0, 0), PR(R_STEP, ST_COND, 0, 0), PR(R_STEP, ST_HITS, 0, 0), PR(R_STEP, ST_MICRO, 0, 0));
        add_page("", PR(R_STEP, ST_RAMP, 0, 0), PR(R_STEP, ST_RPITCH, 0, 0), NONE, NONE);
        add_eng("LOCK", T_303, bidx(), O, sizeof O);
        add_eng("LOCK", T_MIX, p, M, sizeof M);
    }
}

static void build_pages(void)
{
    const int p = ui.part, b = bidx();
    int k;
    pg.n = 0;
    if (held_on()) {
        build_held();
    } else if (ui.over == OV_REC) {
        add_page("", PR(R_REC, RC_MODE, 0, 0), PR(R_REC, RC_QUANT, 0, 0), PR(R_REC, RC_KEYS, 0, 0), PR(R_REC, RC_COUNT, 0, 0));
        add_page("", PR(R_REC, RC_KNOBS, 0, 0), NONE, NONE, NONE);
    } else switch (ui.over == OV_PAT ? V_LIVE : ui.view) {
    case V_SOUND:
        if (is_drum()) {
            static const uint8_t KIT[2][2] = {{0, 1}, {1, 0}};   /* 909 Accent, Veloc; 808 Accent */
            uint8_t o[NPARAMS_MAX];
            const int t = p == PART_909 ? T_909 : T_808, n = drum_order(t, ui.sel[p], o);
            add_eng("", t, ui.sel[p], o, n);
            add_eng("ALL ACCENTS", t, NDRUM, KIT[p], p == PART_909 ? 2 : 1);
        } else {
            static const uint8_t O[] = {BASS303_CUTOFF, BASS303_RESO, BASS303_ENVMOD, BASS303_DECAY, BASS303_ACCENT, BASS303_WAVE,
                                        BASS303_DRIVE, BASS303_DRVTYPE, BASS303_SLIDE, BASS303_TUNE, BASS303_VOLUME, BASS303_ACCDEC,
                                        BASS_MODEL};
            static const uint8_t M[] = {MX_LEVEL, MX_PAN, MX_REV, MX_DLY};
            add_eng("", T_303, b, O, sizeof O);
            add_eng("", T_MIX, p, M, sizeof M);
        }
        break;
    case V_STEPS:
        if (is_drum()) {
            static const char *const C3[4] = {"Snappy", "Tone", "Pitch", "Attack"};
            const int t = p == PART_909 ? T_909 : T_808, v = ui.sel[p];
            int d = find_i(t, v, "Decay"), c = -1, a = find_i(t, v, "Tune"), l = find_i(t, v, "Level");
            for (k = 0; k < 4 && c < 0; k++)
                c = find_i(t, v, C3[k]);
            add_page("", a < 0 ? NONE : PR(R_ENG, t, v, a), d < 0 ? NONE : PR(R_ENG, t, v, d), c < 0 ? NONE : PR(R_ENG, t, v, c),
                     l < 0 ? NONE : PR(R_ENG, t, v, l));
        } else
            add_page("", PR(R_ENG, T_303, b, BASS303_CUTOFF), PR(R_ENG, T_303, b, BASS303_RESO), PR(R_ENG, T_303, b, BASS303_ENVMOD),
                     PR(R_ENG, T_303, b, BASS303_DECAY));
        if (step_rec()) {                             /* step recording: where, and how long a note */
            pg.r[0][0] = PR(R_REC, RC_STEP, 0, 0);
            pg.r[0][1] = PR(R_REC, RC_LEN, 0, 0);
        }
        break;
    case V_EDIT:
        if (is_drum())
            add_page("", PR(R_DLEN, p, 0, 0), PR(R_DRATE, p, 0, 0), PR(R_VLEN, p, ui.sel[p], 0), PR(R_SWING, 0, 0, 0));
        else {
            add_page("", PR(R_BLEN, b, 0, 0), PR(R_BRATE, b, 0, 0), PR(R_BDIR, b, 0, 0), PR(R_BTRANS, b, 0, 0));
            add_page("", PR(R_FREEPLAY, b, 0, 0), PR(R_SWING, 0, 0, 0), NONE, NONE);
        }
        break;
    case V_ARP:
        for (k = 0; k < A_SCALE; k += 4)
            add_page("", PR(R_ARP, b, 0, k), PR(R_ARP, b, 0, k + 1), PR(R_ARP, b, 0, k + 2), PR(R_ARP, b, 0, k + 3));
        /* fall through */
    case V_SCALE:
        add_page("", PR(R_ARP, b, 0, A_SCALE), PR(R_ARP, b, 0, A_ROOT), PR(R_ARP, b, 0, A_CHORD), PR(R_ARP, b, 0, A_TURN));
        break;
    case V_LINE:
        add_page("", PR(R_GEN, b, 0, G_DENS), PR(R_GEN, b, 0, G_ACC), PR(R_GEN, b, 0, G_SLIDE), PR(R_GEN, b, 0, G_OCTS));
        add_page("", PR(R_GEN, b, 0, G_ROOT), PR(R_GEN, b, 0, G_SCALE), PR(R_GEN, b, 0, G_BASE), PR(R_GEN, b, 0, G_MUT));
        break;
    case V_WIRES:
        add_page("", PR(R_ENG, T_MIX, p, MX_REV), PR(R_ENG, T_MIX, p, MX_DLY), PR(R_ENG, T_MIX, p, MX_SND_C), PR(R_ENG, T_MIX, p, MX_SND_D));
        break;
    case V_REV:
        add_page("REVERB", PR(R_ENG, T_FX, 0, FX_RV_DECAY), PR(R_ENG, T_FX, 0, FX_RV_TONE), PR(R_ENG, T_FX, 0, FX_RV_HPF),
                 PR(R_ENG, T_FX, 0, FX_RV_LEVEL));
        add_return(RET_A);
        break;
    case V_DLY:
        add_page("DELAY", PR(R_ENG, T_FX, 0, FX_DL_TIME), PR(R_ENG, T_FX, 0, FX_DL_FDBK), PR(R_ENG, T_FX, 0, FX_DL_TONE),
                 PR(R_ENG, T_FX, 0, FX_DL_LEVEL));
        add_page("TAPE", PR(R_TAPE, 0, 0, 0), PR(R_ENG, T_FX, FX_VOICE(FX_DL_WIDTH), FX_INDEX(FX_DL_WIDTH)), PR(R_ENG, T_FX, 0, FX_DL_HPF), NONE);
        add_page("DELAY EQ", PR(R_ENG, T_FX, FX_RET_V + RET_B, MXS_LF), PR(R_ENG, T_FX, FX_RET_V + RET_B, MXS_MF),
                 PR(R_ENG, T_FX, FX_RET_V + RET_B, MXS_HF), NONE);
        add_return(RET_B);
        break;
    case V_SLOTC:
    case V_SLOTD: {
        const int s = ui.view == V_SLOTD, v = FX_SLOT_V + s;
        static const uint8_t O[] = {FXS_MODEL, FXS_P1, FXS_P2, FXS_P3, FXS_LEVEL, FXS_P4};
        add_eng("", T_FX, v, O, proj.sound.v[T_FX][v][FXS_MODEL] ? 6 : 1);
        if (proj.sound.v[T_FX][v][FXS_MODEL])
            add_return(RET_C + s);
        break;
    }
    case V_MIX: {
        static const uint8_t ROW[6] = {MX_LEVEL, MX_PAN, MX_REV, MX_DLY, MX_SND_C, MX_SND_D};
        static const char *const N[6] = {"MIXER", "PAN", "REVERB", "DELAY", "SEND C", "SEND D"};
        for (k = 0; k < 6; k++)
            add_page(N[k], PR(R_ENG, T_MIX, ORDER[0], ROW[k]), PR(R_ENG, T_MIX, ORDER[1], ROW[k]), PR(R_ENG, T_MIX, ORDER[2], ROW[k]),
                     PR(R_ENG, T_MIX, ORDER[3], ROW[k]));
        break;
    }
    case V_STRIP: {
        static const uint8_t EQ[] = {MX_HPF, MX_LF, MX_MF, MX_HF}, SH[] = {MX_LF_BELL, MX_HF_BELL}, DY[] = {MX_COMP, MX_DRIVE, MX_PAN, MX_LEVEL},
                             SE[] = {MX_REV, MX_DLY, MX_SND_C, MX_SND_D}, RO[] = {MX_BUSB, MX_MUTE};
        add_eng("EQ", T_MIX, p, EQ, 4);
        add_eng("COMP", T_MIX, p, DY, 4);
        add_eng("SENDS", T_MIX, p, SE, 4);
        add_eng("EQ SHAPE", T_MIX, p, SH, 2);
        add_eng("ROUTE", T_MIX, p, RO, 2);
        add_insert("INSERT 1", MIX_INS_V + p, 0);
        add_insert("INSERT 2", MIX_INS_V + p, 1);
        break;
    }
    case V_MASTER: {
        static const uint8_t B1[] = {MXB_IN, MXB_THRESH, MXB_MAKEUP, MXB_RELEASE, MXB_RATIO, MXB_ATTACK, MXB_SCHPF, MXB_MIX, MXB_MODE},
                             C1[] = {MST_THRESH, MST_RATIO, MST_ATTACK, MST_RELEASE, MST_MAKEUP, MST_MIX, MST_PUMPSRC, MST_LIMIT},
                             BB[] = {MXS_FADER, MXS_PAN, MXS_MUTE, MXS_COMP, MXS_LF, MXS_MF, MXS_HF, MXS_HPF, MXS_LF_BELL, MXS_HF_BELL, MXS_DRIVE};
        add_page("MASTER", PR(R_ENG, T_FX, 0, FX_DRIVE), PR(R_ENG, T_MST, 0, MST_COMP1), PR(R_ENG, T_MST, 0, MST_PUMP), PR(R_ENG, T_MST, 0, MST_DJF));
        add_eng("BUS COMP", T_MST, MST_BUS, B1, sizeof B1);
        add_page("COLOUR", PR(R_ENG, T_MST, 0, MST_RESO), PR(R_ENG, T_FX, 0, FX_DIST), PR(R_ENG, T_FX, 0, FX_COMP), PR(R_ENG, T_FX, 0, FX_VOLUME));
        add_eng("COMP", T_MST, 0, C1, sizeof C1);
        add_insert("BUS INS 1", MIX_BUSINS_V, 0);
        add_insert("BUS INS 2", MIX_BUSINS_V, 1);
        add_eng("BUS B", T_FX, FX_BUSB_V, BB, sizeof BB);
        add_insert("BUS B INS 1", MIX_BUSB_INS_V, 0);
        add_insert("BUS B INS 2", MIX_BUSB_INS_V, 1);
        break;
    }
    case V_PUNCH:
        add_page("", PR(R_LIVE, LV_REPLEN, 0, 0), PR(R_LIVE, LV_AMT, 0, 0), PR(R_LIVE, LV_AMT2, 0, 0), PR(R_LIVE, LV_ECHO, 0, 0));
        break;
    case V_SCENES:
        add_page("", PR(R_XF, 0, 0, 0), PR(R_ENG, T_303, 0, BASS303_CUTOFF), PR(R_ENG, T_MST, 0, MST_PUMP), PR(R_ENG, T_303, 1, BASS303_CUTOFF));
        break;
    case V_SONG:
        add_page("", PR(R_SBAR, 0, 0, 0), PR(R_PART, 0, 0, 0), PR(R_SPAT, p, 0, 0), PR(R_SREP, 0, 0, 0));
        add_page("", PR(R_SLEN, 0, 0, 0), NONE, NONE, NONE);
        break;
    case V_PERF:
        add_page("", PR(R_STALLS, 0, 0, 0), NONE, NONE, NONE);
        break;
    case V_GLO:                                        /* KNOB 1 the line, KNOB 4 its value (as SELECT, ALGORITHM) */
        add_page("", NONE, NONE, NONE, NONE);
        break;
    default:
        add_page("", PR(R_ENG, T_303, 0, BASS303_CUTOFF), PR(R_ENG, T_MST, 0, MST_PUMP), PR(R_XF, 0, 0, 0), PR(R_ENG, T_303, 1, BASS303_CUTOFF));
        break;
    }
    if (*page_of(ui.view) >= pg.n)
        *page_of(ui.view) = (uint8_t)(pg.n - 1);
}

static int cur_page(void);
/* a step is held: its knobs. On SOUND those the screen has now, for that step alone */
static void held_show(void)
{
    const pref_t r = pg.r[cur_page()][0];
    int i;
    if (ui.stepshow || held_any_step() < 0)
        return;
    ui.stepshow = 1;
    build_pages();
    for (i = 0; ui.view == V_SOUND && i < pg.n; i++)
        if (pg.r[i][0].kind == r.kind && pg.r[i][0].a == r.a && pg.r[i][0].b == r.b && pg.r[i][0].c == r.c)
            *page_of(ui.view) = (uint8_t)i;
}

static int cur_page(void) { return ui.over == OV_PAT ? 0 : ui.over == OV_REC ? ui.rpage : *page_of(ui.view); }

/* ===================================================================== SETUP === */
static const pref_t SETUP[] = {
    {R_CLKOUT, 0, 0, 0}, {R_NOTEOUT, 0, 0, 0}, {R_MIDICH, PART_909, 0, 0}, {R_MIDICH, PART_808, 0, 0},
    {R_MIDICH, PART_303A, 0, 0}, {R_MIDICH, PART_303B, 0, 0}, {R_CCOUT, 0, 0, 0}, {R_MIXCH, 0, 0, 0},
    {R_OUTLOUD, 0, 0, 0}, {R_OUTPH, 0, 0, 0}, {R_USBFULL, 0, 0, 0}, {R_STOPECHO, 0, 0, 0},
    {R_KEYLED, 0, 0, 0}, {R_KEYSOUND, 0, 0, 0}, {R_PALETTE, 0, 0, 0}, {R_AUTOSAVE, 0, 0, 0}, {R_BT, 0, 0, 0},
    {R_ACT, ACT_SAVE, 0, 0}, {R_ACT, ACT_CLEAR_PAT, 0, 0}, {R_ACT, ACT_SONG_CLR, 0, 0}, {R_ACT, ACT_RESET, 0, 0},
    {R_ACT, ACT_PERF, 0, 0}, {R_CORES, 0, 0, 0}, {R_ACT, ACT_ABOUT, 0, 0}, {R_BATT, 0, 0, 0},
    {R_SKIN, 0, 0, 0}};
#define NSETUP ((int)(sizeof SETUP / sizeof SETUP[0]))
static int setup_on(void) { return ui.view == V_GLO && ui.overlay == O_NONE; }

/* ================================================================ questions === */
#ifdef X0X_HOST
static const char MEM_[6] = "MEM ";
#else
static const char MEM_[6] __attribute__((section(".rodata.gap"))) = "MEM ";  /* (app.ld puts it in a gap before the tables: with BETA 17.1's longer name they all stay where they were measured) */
#endif
static void ask(int act, int arg, const char *q1, const char *q2)
{
    ui.ask_act = (uint8_t)act;
    ui.ask_arg = (uint16_t)arg;
    put_s(ui.ask_q[0], q1);
    put_s(ui.ask_q[1], q2 ? q2 : "");
    ui.overlay = O_ASK;
}

/* part `part` of a pattern has something to play */
static int part_used(const pattern_t *pt, int part)
{
    int v, s;
    if (part < NKIT) {
        for (v = 0; v < NDRUM; v++)
            if (sm_any(pt->drum[part].hit[v]))
                return 1;
        return 0;
    }
    for (s = 0; s < NSTEPS; s++)
        if (bstep_gate(&pt->bass[part - NKIT].step[s]) != G_REST)
            return 1;
    return 0;
}

static int pattern_used(const pattern_t *pt)
{
    int v, s;
    for (v = 0; v < NDRUM; v++)
        if (sm_any(pt->drum[0].hit[v]) || sm_any(pt->drum[1].hit[v]))
            return 1;
    for (s = 0; s < NSTEPS; s++)
        if (bstep_gate(&pt->bass[0].step[s]) != G_REST || bstep_gate(&pt->bass[1].step[s]) != G_REST)
            return 1;
    return 0;
}

/* motion lanes of one part pattern: gone, and the knobs back to their own values */
static void clear_lanes(int pat, int part)
{
    int k;
    for (k = 0; k < NLANE; k++) {
        lane_t *l = &proj.arr.lane[k];
        if (l->used && l->pat == pat && l->part == part) {
            motion_clear(proj.arr.lane, k);
            if (l->t < NTARGETS)                      /* (T_PROB: no knob) */
                engine_put(&proj.sound, l->t, l->v, l->i);   /* (the one-knob COMP and FILTER: with the pots they set) */
        }
    }
}

/* part `part` of pattern src onto pattern dst as part `to` (the same kind of machine), its lanes too when it is the
 * same part (else only its drums' accents, its arpeggiator); 0 = done, -1 = lanes did not fit */
static int copy_part(int dst, int src, int part, int to)
{
    pattern_t *d = &proj.pat[dst];
    const pattern_t *a = &proj.pat[src];
    int k, rc = 0;
    if (part < NKIT) {
        d->drum[to] = a->drum[part];
        if (to == PART_909 && part == to)
            d->swing = a->swing;                      /* the 909 is the bar: its groove goes with it */
    } else
        d->bass[to - NKIT] = a->bass[part - NKIT];
    clear_lanes(dst, to);
    for (k = 0; k < NLANE; k++) {                     /* a copy lands on pattern dst: never copied again */
        const lane_t *l = &proj.arr.lane[k];
        int n, i;
        if (!l->used || l->pat != src || l->part != part || (part != to && l->t != T_DACC && l->t != T_ARP))
            continue;
        if ((n = motion_alloc(proj.arr.lane, dst, to, l->t, part == to ? l->v : to << 4 | (l->v & 15), l->i)) < 0) {
            rc = -1;
            break;
        }
        for (i = 0; i < NSTEPS; i++)
            proj.arr.lane[n].val[i] = l->val[i];
    }
    return rc;
}

static void clear_part(pattern_t *p, int part)
{
    int i;
    if (part < NKIT) {
        int w;
        for (w = 0; w < NSW; w++) {
            for (i = 0; i < NDRUM; i++)
                p->drum[part].hit[i][w] = 0;
            p->drum[part].accent[w] = 0;
        }
    } else {
        for (i = 0; i < NSTEPS; i++)
            p->bass[part - NKIT].step[i].flags = G_REST;
    }
}

static int perf_testing(void);
static void set_view(int v);
static void live_scenes_clear(void);
static void live_all_off(void);

/* ================================================================ undo === */
/* HOME + REC undoes, HOME + PLAY redoes (undo.c): everything after the settings is undoable, the
 * sound, the patterns, the song and the knob motion. A step is one gesture: what changed between
 * two quiet moments (UNDO_QUIET ms with nothing touched or held), or a whole recording pass. */
#define UNDO_QUIET 400u
#define UNDO_OFF __builtin_offsetof(project_t, sound)
static undo_t undo X0X_POOL;
static uint8_t undo_shadow[sizeof(project_t) - UNDO_OFF] X0X_POOL;
static uint8_t undo_lanes;             /* the last undo / redo touched the knob motion */

static void undo_start(void) { undo_init(&undo, (uint8_t *)&proj + UNDO_OFF, undo_shadow, sizeof undo_shadow); }

static void undo_tick(void)
{
    if (perf_testing() || (ui.rec && seq.playing) || ui.btn || ui.keys || plat_ms() - ui.act_t < UNDO_QUIET ||
        (ui.frame & 3u))
        return;
    undo_commit(&undo);
}

/* a run of the project changed under the engine: the sound's pots go to the engine again */
static void undo_changed(uint32_t off, uint32_t len)
{
    const uint32_t s0 = __builtin_offsetof(project_t, sound), s1 = s0 + sizeof(sound_t);
    const uint32_t l0 = __builtin_offsetof(project_t, arr) + __builtin_offsetof(arrange_t, lane);
    uint32_t a = off + UNDO_OFF, k;
    for (k = a; k < a + len; k++) {
        if (k >= s0 && k < s1) {
            uint32_t x = k - s0, t = x / (NVOICES_MAX * NPARAMS_MAX), v = (x / NPARAMS_MAX) % NVOICES_MAX,
                     i = x % NPARAMS_MAX;
            int ft, fv, fi;
            if ((int)v < engine_nvoices((int)t) && (int)i < engine_nparams((int)t, (int)v))
                engine_put(&proj.sound, (int)t, (int)v, (int)i);
            else if (t == T_FINE && engine_fine_of((int)v, (int)i, &ft, &fv, &fi))
                engine_put(&proj.sound, ft, fv, fi);  /* (a value's tenths of a dB) */
        } else if (k >= l0) {
            undo_lanes = 1;
        }
    }
}

/* what an undo step touched, in words: "909 P3", "SOUND", "SONG", "MOTION" */
static void undo_name(uint32_t lo, uint32_t hi, char *t)
{
    const uint32_t p0 = __builtin_offsetof(project_t, pat), a0 = __builtin_offsetof(project_t, arr),
                   l0 = a0 + __builtin_offsetof(arrange_t, lane);
    uint32_t a = lo + UNDO_OFF, b = hi + UNDO_OFF;
    if (b < p0) {
        put_s(t, "SOUND");
    } else if (a >= p0 && b < a0 && (a - p0) / sizeof(pattern_t) == (b - p0) / sizeof(pattern_t)) {
        uint32_t pi = (a - p0) / sizeof(pattern_t), x = (a - p0) % sizeof(pattern_t), y = (b - p0) % sizeof(pattern_t);
        int pa = (int)(x < __builtin_offsetof(pattern_t, bass) ? x / sizeof(dpart_t)
                       : x < __builtin_offsetof(pattern_t, free) ? NKIT + (x - __builtin_offsetof(pattern_t, bass)) / sizeof(bpart_t)
                       : NPARTS);
        int pb = (int)(y < __builtin_offsetof(pattern_t, bass) ? y / sizeof(dpart_t)
                       : y < __builtin_offsetof(pattern_t, free) ? NKIT + (y - __builtin_offsetof(pattern_t, bass)) / sizeof(bpart_t)
                       : NPARTS);
        char *q = put_s(t, pa == pb && pa < NPARTS ? PART_N[pa] : "PATTERN");
        put_i(put_s(q, " P"), (int)pi + 1);
    } else if (a >= p0 && b < a0) {
        put_s(t, "PATTERNS");
    } else if (a >= a0 && b < l0) {
        put_s(t, "SONG");
    } else if (a >= l0) {
        put_s(t, "MOTION");
    } else {
        put_s(t, "CHANGES");
    }
}

static void do_undo(int redo)
{
    uint32_t lo, hi;
    char t[24];
    undo_commit(&undo);                              /* what was just done is a step too */
    undo_lanes = 0;
    if (!(redo ? undo_redo : undo_undo)(&undo, undo_changed, &lo, &hi)) {
        say(redo ? "NOTHING TO REDO" : "NOTHING TO UNDO", 0);
        return;
    }
    if (undo_lanes)
        engine_motion_reset();
    if (ui.song_sel > song()->len)
        ui.song_sel = song()->len;
    build_pages();
    mark_dirty();
    cc_snapshot();                                   /* a controller's rings: the values as they are now */
    undo_name(lo, hi, t);
    say(redo ? "REDO " : "UNDO ", t);
}

/* Writing the flash stops the audio (the code and the samples are read from it, and a 4 KB erase takes tens of
 * ms, up to seven of them in a save), so a save waits for the stop, and then for the sound to end: the echoes
 * ring on after it, and the gaps chopped them up. Silent means for longer than the longest echo (2 s). SAVE
 * itself takes the first pause between two echoes (SAVE_PAUSE), the output held silent for the save, and waits
 * SAVE_PATIENCE at most (a drone), then the sound fades out for it and back in. */
#define SAVE_QUIET 2500u
#define SAVE_PAUSE 100u
#define SAVE_PATIENCE 6000u
static uint8_t save_wait;
static uint32_t save_t;                /* what the wait counts from: SAVE, or the stop after it */
static uint8_t save_hold;              /* a backup over USB is reading the flash (backup.c): saves wait */
static int save_clear(int force)       /* 1: a save now is not heard; force: make it so (asked again each frame) */
{
    if (engine_quiet_ms() >= SAVE_QUIET)
        return 1;
    engine_hush(force);
    return force && engine_hushed();
}
/* PLAY while a save runs (it takes up to half a second): what is left of it waits for the next stop */
static int save_gives_way(void) { return seq_busy(&seq) || plat_buttons() & 1u << B_PLAY; }
static void save_now(void)
{
    int rc = project_save(save_gives_way);
    engine_hush(0);
    if (rc == PROJ_LATER) {
        save_wait = 1;
        return;
    }
    save_wait = 0;
    if (rc)
        warn(rc == -7 ? "MEMORY FULL: NOT SAVED" : "SAVE FAILED", 0);
    else
        say("SAVED", 0);
    if (!rc)
        ui.dirty = ui.last_autosave = 0;              /* (AUTOSAVE's switch is saved with it: no last one of its own) */
}
static void save_project(void)
{
    if (seq_busy(&seq) || save_hold) {
        save_wait = 1;
        say(save_hold ? "SAVES AFTER THE BACKUP" : "SAVES WHEN STOPPED", 0);
        return;
    }
    if (save_clear(engine_quiet_ms() >= SAVE_PAUSE)) {
        save_now();
        return;
    }
    if (!save_wait)                                   /* (pressed again: the wait goes on) */
        save_t = plat_ms();
    save_wait = 1;
    if (engine_quiet_ms() < SAVE_PAUSE)
        say("SAVES WHEN SILENT", 0);
}

/* ============================================================ performance === */
/* PERF: what the FM-1 measures of itself, a window a second: the clock (the core's cycle counter
 * against the 24 MHz timer), the audio load and its peak, dropouts, stall cycles (when switched on),
 * and each stage's share of the CPU (the engine times them: engine.h ENG_PROF_N). PERF TEST plays
 * three patterns of its own (the factory loop, all four parts, a dense worst case) on the factory
 * sound, 1 s to settle and 3 s measured each, and keeps the table; then it puts back the project's
 * patterns, sound, tempo, mutes, chain and song mode. The project itself is never written. */
static const char *const PT_N[3] = {"FACTORY LOOP", "ALL FOUR", "WORST CASE"};
static pattern_t perf_bench[3];
static sound_t perf_snd;

static void perf_window(int force)
{
    uint32_t now = plat_ms(), t = plat_ticks24(), c = plat_cycles(), f = eng_prof_frames, st[3];
    uint32_t dt = t - perf.ticks, dc = c - perf.cyc, df = f - perf.frames, sum = 0;
    float ups;
    int k;
    if (!force && now - perf.t_ms < 1000u)
        return;
    perf.t_ms = now;
    if (perf.have && df) {
        if (plat_cycles_cpu() && dt >= 240u)
            perf.mhz10 = (uint16_t)(dc / (dt / 240u));          /* cycles per (dt / 24) us, x 10 */
        ups = plat_cycles_cpu() ? (float)perf.mhz10 * (100000.0f / 44100.0f) : (float)plat_cycles_hz() / 44100.0f;
        for (k = 0; k < ENG_PROF_N; k++) {
            uint32_t d = eng_prof[k] - perf.prof[k];
            sum += d;
            perf.stage[k] = (uint16_t)((float)d * 1000.0f / ((float)df * ups) + 0.5f);
        }
        perf.cps = plat_cycles_cpu() ? (uint16_t)(sum / df) : 0;
        perf.load = (uint8_t)plat_cpu_pct();
        perf.peak = (uint8_t)plat_cpu_peak_pct();
        if (plat_stalls(st) == 0 && dc)
            for (k = 0; k < 3; k++)
                perf.stall[k] = (uint8_t)((float)(st[k] - perf.st[k]) * 100.0f / (float)dc + 0.5f);
    } else {
        plat_cpu_peak_pct();
    }
    perf.ticks = t;
    perf.cyc = c;
    perf.frames = f;
    for (k = 0; k < ENG_PROF_N; k++)
        perf.prof[k] = eng_prof[k];
    if (plat_stalls(st) == 0)
        for (k = 0; k < 3; k++)
            perf.st[k] = st[k];
    perf.have = 1;
}

/* the test's patterns: 0 the factory loop (909 kick, clap, open hats; 303 A), 1 all four,
 * 2 everything dense */
static void perf_build(void)
{
    /* the tracks in key order (pattern.h): 909 BD SD LT MT HT RS CP CH OH CR RD, 808 ... CB CY OH CH */
    enum { DR_BD, DR_SD, DR_LT, DR_MT, DR_HT, DR_RS, DR_CP, DR_CH, DR_OH, DR_CR, DR_RD };
    enum { D8_BD, D8_SD, D8_LT, D8_MT, D8_HT, D8_RS, D8_CP, D8_CB, D8_CY, D8_OH, D8_CH };
    int i;
    for (i = 0; i < 3; i++) {
        pattern_t *p = &perf_bench[i];
        dpart_t *a = &p->drum[0], *b = &p->drum[1];
        pattern_init(p, 0x3B0u + 977u * (uint32_t)i, 0x5A1u + 613u * (uint32_t)i);
        tb3po_generate(&p->bass[0]);
        if (i)
            tb3po_generate(&p->bass[1]);
        a->hit[DR_BD][0] = 0x1111u;
        a->hit[DR_CP][0] = 0x1010u;
        a->hit[DR_OH][0] = 0x4444u;
        a->accent[0] = 0x0101u;
        if (i >= 1) {
            b->hit[D8_BD][0] = 0x1111u;
            b->hit[D8_CP][0] = 0x1010u;
            b->hit[D8_CH][0] = 0x1111u;
            b->hit[D8_OH][0] = 0x4444u;
            b->hit[D8_CB][0] = 0x0808u;
        }
        if (i == 2) {
            a->hit[DR_SD][0] = 0x1010u;
            a->hit[DR_CH][0] = 0xFFFFu;
            a->hit[DR_CR][0] = 0x0001u;
            a->hit[DR_RD][0] = 0x1111u;
            a->hit[DR_LT][0] = 0x4000u;
            a->accent[0] = 0x1111u;
            b->hit[D8_SD][0] = 0x1010u;
            b->hit[D8_CH][0] = 0xFFFFu;
            b->hit[D8_CY][0] = 0x0101u;
            b->hit[D8_LT][0] = 0x8080u;
        }
    }
}

static void perf_restore(void)
{
    int p;
    seq.pat = perf.pat;
    for (p = 0; p < NPARTS; p++) {
        seq.ppat[p] = perf.ppat[p];
        seq.pcue[p] = 0xFF;
    }
    seq.mute = perf.mute;
    seq.solo = perf.solo;
    seq.song_on = perf.song_on;
    seq_chain(&seq, perf.ca, perf.cb);
    seq.bpm = perf.bpm;
    engine_apply_sound(&proj.sound);
    engine_motion_enable(1);
    engine_guard_enable(1);
}

static void perf_test_start(void)
{
    int p;
    if (perf.test >= 0 && perf.phase != 4)
        return;
    perf.pat = seq.pat;
    for (p = 0; p < NPARTS; p++)
        perf.ppat[p] = seq.ppat[p];
    perf.mute = seq.mute;
    perf.solo = seq.solo;
    perf.song_on = seq.song_on;
    perf.ca = seq.chain_a;
    perf.cb = seq.chain_b;
    perf.bpm = seq.bpm;
    perf_build();
    if (seq.playing)
        seq_stop(&seq);
    perf.test = 0;
    perf.phase = 0;
    for (p = 0; p < 3; p++)
        perf.res_load[p] = perf.res_cps[p] = perf.res_peak[p] = 0;
}

static void perf_test_abort(void)
{
    seq_stop(&seq);
    perf.phase = 3;
    perf.test = 0;
    say("PERF TEST STOPPED", 0);
}

/* the test, one step a frame (the main loop): the transport changes take a block to land */
static void perf_test_tick(void)
{
    uint32_t now = plat_ms();
    int p;
    if (perf.test < 0 || perf.phase == 4)
        return;
    switch (perf.phase) {
    case 0:                                           /* stopped: swap in the test's patterns and sound */
        if (seq.playing || seq.req_stop)              /* (a pending stop would cancel the start below) */
            return;
        for (p = 0; p < NPARTS; p++) {
            seq.ppat[p] = 0;
            seq.pcue[p] = 0xFF;
        }
        seq.pat = perf_bench;
        seq.mute = 0;
        seq.solo = 0;
        seq.song_on = 0;
        seq_chain(&seq, 0, 0);
        seq.bpm = 125.0f;
        engine_sound_driven(&perf_snd);
        engine_apply_sound(&perf_snd);
        engine_motion_enable(0);
        engine_guard_enable(0);
        seq_start(&seq);
        perf.phase = 1;
        perf.test_t0 = now;
        break;
    case 1:                                           /* settle on the scenario's pattern */
        if (!seq.playing && now - perf.test_t0 > 200u) {
            perf_test_abort();
            return;
        }
        if (now - perf.test_t0 >= 1000u && seq.ppat[PART_909] == perf.test) {
            perf_window(1);
            perf.phase = 2;
            perf.test_t0 = now;
        }
        break;
    case 2:                                           /* measure 3 s */
        if (!seq.playing) {
            perf_test_abort();
            return;
        }
        if (now - perf.test_t0 >= 3000u) {
            int k;
            uint32_t sum = 0;
            perf_window(1);
            for (k = 0; k < ENG_PROF_N; k++)
                sum += perf.stage[k];
            perf.res_load[perf.test] = (uint16_t)sum;
            perf.res_peak[perf.test] = perf.peak;
            perf.res_cps[perf.test] = perf.cps;
            if (++perf.test < 3) {
                seq_cue(&seq, perf.test);
                perf.phase = 1;
                perf.test_t0 = now;
            } else {
                seq_stop(&seq);
                perf.phase = 3;
            }
        }
        break;
    default:                                          /* put everything back once stopped */
        if (seq.playing || seq.req_stop)
            return;
        perf_restore();
        perf.phase = 4;
        if (perf.test == 3) {
            perf.test = PT_DONE;
            say("PERF TEST DONE", 0);
        } else {
            perf.test = PT_IDLE;
        }
        break;
    }
}

static void set_view(int v);

static void run_action(int act, int arg)
{
    char t[28], *q;
    switch (act) {
    case ACT_SAVE: save_project(); break;
    case ACT_CLEAR_PART:
        clear_part(pat_of(arg), arg);
        clear_lanes(seq.ppat[arg], arg);
        mark_dirty();
        say("CLEARED ", PART_N[arg]);
        break;
    case ACT_CLEAR_PAT: {
        int i;
        for (i = 0; i < NPARTS; i++) {
            clear_part(pat_of(i), i);
            clear_lanes(seq.ppat[i], i);
        }
        mark_dirty();
        say("PATTERN CLEARED", 0);
        break;
    }
    case ACT_COPY: {                                  /* arg: the pattern to paste onto (all four parts, */
        int dst = arg & 0xFF, i, rc = 0;              /* each as it plays now) */
        for (i = 0; i < NPARTS; i++)
            if (seq.ppat[i] != dst)
                rc |= copy_part(dst, seq.ppat[i], i, i);
        mark_dirty();
        q = put_i(put_s(t, "P"), seq.ppat[PART_909] + 1);
        put_i(put_s(q, " PASTED TO P"), dst + 1);
        if (rc)
            warn("MOTION FULL: NOT ALL PASTED", 0);
        else
            say(t, 0);
        break;
    }
    case ACT_SONG_INS:
    case ACT_SONG_DEL: {
        song_t *sg = song();
        int k = ui.song_sel, i;
        if (k >= sg->len)
            break;
        if (act == ACT_SONG_INS && sg->len < NSONG) {
            for (i = sg->len; i > k; i--)
                sg->bar[i] = sg->bar[i - 1];
            sg->len++;
        } else if (act == ACT_SONG_DEL) {
            for (i = k; i + 1 < sg->len; i++)
                sg->bar[i] = sg->bar[i + 1];
            sg->len--;
        }
        mark_dirty();
        say(act == ACT_SONG_INS ? "BAR INSERTED" : "BAR DELETED", 0);
        break;
    }
    case ACT_SONG_CLR:
        song()->len = 0;
        ui.song_sel = 0;
        mark_dirty();
        say("SONG CLEARED", 0);
        break;
    case ACT_RESET:
        live_all_off();                               /* (a mute, a solo or a latched effect is not a new project) */
        project_defaults();
        live_scenes_clear();
        engine_apply_sound(&proj.sound);
        mark_dirty();
        cc_snapshot();
        say("FACTORY SOUND + PATTERNS", 0);
        break;
    case ACT_PERF:
        set_view(V_PERF);
        break;
    case ACT_PERF_TEST:
        perf_test_start();
        say("PERF TEST: 15 SECONDS", 0);
        break;
    case ACT_ABOUT:
        q = put_s(t, MEM_);
        q = put_s(put_i(q, project_mem_pct()), "% CPU ");
        put_s(put_i(q, (int)plat_cpu_pct()), "%");
        ask(ACT_NONE, 0, "REBORN-1 " X0X_VERSION, t);  /* (nothing to answer: OK) */
        break;
    default: break;
    }
}

/* ===================================================================== input === */
/* knob acceleration by speed: a slow turn is one step a detent (fine detail), a quick one up to 8,
 * so a fast half turn sweeps 0-127. Several detents in one read are a fast turn too. Small ranges
 * stay gentler; switches and lists never get here (turn_ref steps them one at a time). */
static uint8_t accel_off;              /* the host simulator's "spin": exact steps */
static int32_t accel(int role, int32_t s, int range)
{
    uint32_t now = plat_ms(), dt = now - ui.enc_t[role], a = (uint32_t)(s < 0 ? -s : s), m;
    ui.enc_t[role] = now;
    if (!a)
        return s;
    if (a > 1)
        dt /= a;                                      /* per detent */
    ui.enc_run[role] = (uint8_t)(dt < 60u ? (ui.enc_run[role] + a > 255u ? 255u : ui.enc_run[role] + a) : a);
    if (range <= 24 || accel_off || ui.enc_run[role] < 4u)
        return s;                                     /* a few clicks, however quick: one each */
    m = dt < 12u ? 8u : dt < 25u ? 5u : dt < 45u ? 3u : 1u;
    if (range < 100 && m > 3u)
        m = 3u;
    if (range > 150 && m > 1u)
        m *= 2u;                                      /* tempo and the other wide ones, when quick */
    return s * (int32_t)m;
}

static uint16_t lock_heard X0X_POOL;                  /* p-locks turned while stopped: the engine plays them, */
static uint8_t lock_ht X0X_POOL, lock_hv X0X_POOL;    /* these pots (bit: index) of this target and voice */
static void lock_release(void);
static void preview_off(void)                         /* the note a held step plays (step_preview: its 303 + 1) */
{
    if (ui.step_preview)
        engine_bass_off(ui.step_preview - 1);
    ui.step_preview = 0;
}

/* something was turned or chosen: it comes to the front of the screen for a second */
static void show(pref_t r, int k)
{
    ui.show = r;
    ui.touched = (int8_t)k;
    ui.show_step = (int8_t)held_any_step();
    ui.touch_until = plat_ms() + 1100u;
    ui.msg_until = 0;
}
static int showing(void)                              /* (a held step's value goes with the step: without it there is none to read) */
{
    return ui.touched >= 0 && (int32_t)(ui.touch_until - plat_ms()) > 0 && (ui.show_step < 0 || ui.show_step == held_any_step());
}

static void set_view(int v)
{
    preview_off();
    if (v != ui.view)
        ui.touched = -1;
    if (v == V_MUTES && v != ui.view)
        ui.dsol = 0;                                  /* (always opens in MUTE) */
    ui.view = (uint8_t)v;
    ui.held_step = -1;
    ui.hold_step = -1;
    ui.stepshow = 0;
    ui.overlay = O_NONE;
    if (v == V_SONG && ui.song_sel >= song()->len)
        ui.song_sel = (uint8_t)(song()->len ? song()->len - 1 : 0);
    build_pages();
}
static void set_part(int p)
{
    preview_off();
    ui.held_step = ui.hold_step = -1;
    ui.stepshow = 0;
    ui.part = (uint8_t)p;
    if (is_drum())
        ui.lastdrum = (uint8_t)p;
    ui.spage = 0;
    ui.touched = -1;
    build_pages();
}

/* a sound knob turned: record its lane (REC, playing), or let the knob win over the lane for a pass */
static void motion_touch(pref_t r)
{
    int part, k;
    if (r.kind != R_ENG || !seq.playing)
        return;
    part = engine_motion_part(r.a, r.b);
    k = motion_find(proj.arr.lane, seq.ppat[part], part, r.a, r.b, r.c);
    if (ui.rec) {
        engine_motion_notes(rs_get(RC_KNOBS));
        if (rs_get(RC_KNOBS)) {                       /* NOTES ONLY: the step that would take it has none */
            const int v = r.a == T_909 || r.a == T_808 ? r.b : 0;
            const int t = trk_of(part, v < NDRUM ? v : 0), s = trk_step(t), n = (s + 1) % trk_len(t);
            int i, any = part >= NKIT || (r.a < T_303 && v < NDRUM) ? step_full(t, seq.ppat[part], n) : 0;
            for (i = 0; !any && part < NKIT && (r.a > T_808 || v >= NDRUM) && i < NDRUM; i++)   /* (the whole machine's) */
                any = step_full(trk_of(part, i), seq.ppat[part], n);
            if (!any)
                return;
        }
        if (k < 0 && (k = motion_alloc(proj.arr.lane, seq.ppat[part], part, r.a, r.b, r.c)) < 0) {
            warn("MOTION FULL", 0);
            return;
        }
        engine_motion_rec(k);
    } else if (k >= 0) {
        engine_motion_hold(k);
    }
}

/* SAVE held + a sound knob: forget its motion in this pattern; 0 = it has none */
static int motion_forget(pref_t r)
{
    int part, k;
    if (r.kind != R_ENG)
        return 0;
    part = engine_motion_part(r.a, r.b);
    k = motion_find(proj.arr.lane, seq.ppat[part], part, r.a, r.b, r.c);
    if (k < 0)
        return 0;
    motion_clear(proj.arr.lane, k);
    engine_put(&proj.sound, r.a, r.b, r.c);
    mark_dirty();
    say("MOTION CLEARED: ", caps_of(pref_name(r)));
    return 1;
}

/* what a knob's lane plays now in this pattern, -1 none (the knob strip draws it) */
static int motion_now(pref_t r)
{
    int part;
    if (r.kind != R_ENG)
        return -1;
    part = engine_motion_part(r.a, r.b);
    return engine_motion_value(motion_find(proj.arr.lane, seq.ppat[part], part, r.a, r.b, r.c));
}
/* p-locks: a step held (one already there: a tap still toggles it) and a sound knob turned
 * give that step its own value, one step of the knob's lane (motion.h: the other steps keep the knob's) */
static int held_any_step(void)                        /* the step a white key holds, -1 none */
{
    if (!steps_view() || ui.overlay != O_NONE)
        return -1;
    return is_303() ? kbd_on() ? -1 : ui.held_step : ui.hold_step;
}
static int lock_step(void) { return held_any_step(); }
static int lockable(pref_t r) { return r.kind == R_ENG && engine_motion_part(r.a, r.b) == ui.part; }
static int lock_of(pref_t r, int s)                  /* step s's own value of r, -1 none */
{
    int k;
    if (s < 0 || !lockable(r))
        return -1;
    k = motion_find(proj.arr.lane, seq.ppat[ui.part], ui.part, r.a, r.b, r.c);
    return k >= 0 && proj.arr.lane[k].val[s] != MOT_NONE ? proj.arr.lane[k].val[s] : -1;
}
static void lock_turn(pref_t r, int e, int role)
{
    int s = lock_step(), part = ui.part, k, cur, nv;
    const x0x_param_t *d = pref_desc(r);
    lane_t *l;
    if (!d)
        return;
    if (!lockable(r)) {
        warn("NO P-LOCK: ", caps_of(pref_name(r)));
        return;
    }
    if (is_303())
        ui.step_edited = 1;                           /* its release keeps the step */
    else
        ui.hold_used = 1;
    k = motion_find(proj.arr.lane, seq.ppat[part], part, r.a, r.b, r.c);
    if (ui.btn & (1u << B_SAVE)) {                    /* SAVE + the knob: the step's lock goes */
        int j, any = 0;
        ui.btn_used |= 1u << B_SAVE;
        if (k < 0 || proj.arr.lane[k].val[s] == MOT_NONE)
            return;
        l = &proj.arr.lane[k];
        l->val[s] = MOT_NONE;
        for (j = 0; j < NSTEPS; j++)
            any |= l->val[j] != MOT_NONE;
        if (!any)
            motion_clear(proj.arr.lane, k);
        if (!seq.playing)
            engine_put(&proj.sound, r.a, r.b, r.c);
        mark_dirty();
        say("P-LOCK CLEARED: ", caps_of(pref_name(r)));
        return;
    }
    if (k < 0 && (k = motion_alloc(proj.arr.lane, seq.ppat[part], part, r.a, r.b, r.c)) < 0) {
        warn("MOTION FULL", 0);
        return;
    }
    l = &proj.arr.lane[k];
    cur = l->val[s] != MOT_NONE ? l->val[s] : proj.sound.v[r.a][r.b][r.c];
    e = d->names || d->max < 24 ? (e > 0 ? 1 : -1) : accel(role, e, d->max);
    nv = cur + e;
    nv = nv < 0 ? 0 : nv > d->max ? d->max : nv;
    l->val[s] = (uint8_t)nv;
    if (ui.lock_only != 2)
        ui.lock_only = 1;
    if (!seq.playing) {                               /* stopped: heard at once, until the step is let go */
        if (lock_heard && (lock_ht != r.a || lock_hv != r.b))
            lock_release();
        lock_ht = r.a;
        lock_hv = r.b;
        lock_heard |= (uint16_t)(1u << r.c);
        engine_set(r.a, r.b, r.c, nv);
    }
    mark_dirty();
}
static void lock_release(void)                        /* the step let go, however: the knobs' own values back */
{
    int i;
    for (i = 0; i < NPARAMS_MAX; i++)
        if (lock_heard >> i & 1u)
            engine_put(&proj.sound, lock_ht, lock_hv, i);
    if (lock_heard && seq.playing)
        engine_motion_reset();                        /* (PLAY came meanwhile: the lanes take theirs again) */
    lock_heard = 0;
}
/* Trig conditions (sequencer.h COND_*): the held step's KNOB 2 goes through them all, the chances first (in Elektron's
 * steps, 100 % = none); PRESETS jumps from one kind to the next, SELECT moves within the kind */
static const uint8_t COND_PCT[] = {1, 2, 4, 6, 9, 13, 19, 25, 33, 41, 50, 59, 67, 75, 81, 87, 91, 94, 96, 98, 99, 100};
#define NCOND_PCT ((int)sizeof COND_PCT)
enum { CT_NONE, CT_PCT, CT_AB, CT_NAB, CT_FILL, CT_NFILL, CT_PRE, CT_NPRE, CT_NEI, CT_NNEI, CT_1ST, CT_N1ST,
       CT_LST, CT_NLST, CT_MUTED, CT_PLAYING, CT_SCN_A, CT_SCN_B, CT_ONCE, NCT };
static int cond_type(int c)
{
    if (c <= 0 || (c >= 100 && c < PROB_COND)) return CT_NONE;
    if (c < 100) return CT_PCT;
    if (c < COND_NOT_AB) return CT_AB;
    if (c < COND_FILL) return CT_NAB;
    if (c < COND_MUTED) return CT_FILL + c - COND_FILL;
    if (c < COND_UNMUTED) return CT_MUTED;
    if (c < COND_SCENE_A) return CT_PLAYING;
    if (c < COND_END) return CT_SCN_A + c - COND_SCENE_A;
    return CT_NONE;
}
static int cond_first(int ct, int part)          /* a type's value when PRESETS lands on it */
{
    switch (ct) {
    case CT_NONE: return 100;
    case CT_PCT: return 50;
    case CT_AB: return PROB_COND;                 /* 1:2 */
    case CT_NAB: return COND_NOT_AB;
    case CT_MUTED: return COND_MUTED + (part == PART_909 ? PART_808 : PART_909);
    case CT_PLAYING: return COND_UNMUTED + (part == PART_909 ? PART_808 : PART_909);
    default: return ct < CT_MUTED ? COND_FILL + ct - CT_FILL : COND_SCENE_A + ct - CT_SCN_A;
    }
}
/* (a project from before BETA 7 can watch the break player, the fifth part: never muted) */
static const char *cond_part(int p) { return p < NPARTS ? PART_N[p] : "-"; }
static char *cond_text(char *q, int c)            /* "50%", "1:4", "NOT 1:4", "FILL", "IF 808 MUTED" .. */
{
    static const char *const N[] = {"FILL", "NOT FILL", "PRE", "NOT PRE", "NEI", "NOT NEI", "1ST", "NOT 1ST",
                                    "LAST", "NOT LAST"};
    int a, b, ct = cond_type(c);
    switch (ct) {
    case CT_NONE: return put_s(q, "100%");
    case CT_PCT: return put_s(put_i(q, c), "%");
    case CT_AB:
    case CT_NAB:
        prob_cond(c - (ct == CT_AB ? PROB_COND : COND_NOT_AB), &a, &b);
        return put_i(put_s(put_i(put_s(q, ct == CT_NAB ? "NOT " : ""), a), ":"), b);
    case CT_MUTED: return put_s(put_s(put_s(q, "IF "), cond_part(c - COND_MUTED)), " MUTED");
    case CT_PLAYING: return put_s(put_s(put_s(q, "IF "), cond_part(c - COND_UNMUTED)), " PLAYS");
    case CT_SCN_A: return put_s(q, "SCENE A");
    case CT_SCN_B: return put_s(q, "SCENE B");
    case CT_ONCE: return put_s(q, "ONE-SHOT");
    default: return put_s(q, N[ct - CT_FILL]);
    }
}
/* a held step's own lane of pseudo-target lt (T_MICRO, T_RTRG): its value now, and a new one (MOT_NONE: none) */
static int step_lane_get(int lt)
{
    int s = held_any_step(), part = ui.part, v = part << 4 | (is_drum() ? ui.sel[part] : 0);
    int k = motion_find(proj.arr.lane, seq.ppat[part], part, lt, v, 0);
    return k >= 0 && s >= 0 ? proj.arr.lane[k].val[s] : MOT_NONE;
}
/* step s of voice v of a part, in the pattern it plays: its value in the lane of pseudo-target lt */
static void lane_put(int part, int v, int lt, int s, int val)
{
    int k = motion_find(proj.arr.lane, seq.ppat[part], part, lt, part << 4 | v, 0), j, any = 0;
    if (val != MOT_NONE && k < 0 && (k = motion_alloc(proj.arr.lane, seq.ppat[part], part, lt, part << 4 | v, 0)) < 0) {
        warn("MOTION FULL", 0);
        return;
    }
    if (k < 0)
        return;
    proj.arr.lane[k].val[s] = (uint8_t)val;
    for (j = 0; j < NSTEPS; j++)
        any |= proj.arr.lane[k].val[j] != MOT_NONE;
    if (!any)
        motion_clear(proj.arr.lane, k);
    mark_dirty();
}
static void step_lane_put(int lt, int val)
{
    int s = held_any_step();
    if (s < 0)
        return;
    if (is_303())
        ui.step_edited = 1;
    else
        ui.hold_used = 1;
    ui.lock_only = 2;                                 /* the step itself edited: kept */
    lane_put(ui.part, is_drum() ? ui.sel[ui.part] : 0, lt, s, val);
}
/* velocity: every instrument's steps (a T_VEL lane). The lane that voice v of the part on screen has, or 0 */
static const uint8_t *vel_lane(int v)
{
    int k = motion_find(proj.arr.lane, seq.ppat[ui.part], ui.part, T_VEL, ui.part << 4 | v, 0);
    return k < 0 ? 0 : proj.arr.lane[k].val;
}
/* a drum's own accents (T_DACC): the lane that has drum v's in the pattern kit p plays, or 0; step s of it */
static const uint8_t *acc_lane(int p, int v)
{
    int k = motion_find(proj.arr.lane, seq.ppat[p], p, T_DACC, p << 4 | v / DACC_N, 0);
    return k < 0 ? 0 : proj.arr.lane[k].val;
}
static int acc_of(const uint8_t *l, int v, int s) { return l && l[s] != MOT_NONE ? l[s] >> (v % DACC_N) & 1 : 0; }
static int drum_acc(int p, int v, int s) { return acc_of(acc_lane(p, v), v, s); }
static int drum_acc_set(int p, int v, int s, int on)   /* 0: no lane left for it (MOTION FULL) */
{
    const uint8_t *l = acc_lane(p, v);
    const int was = l && l[s] != MOT_NONE ? l[s] : 0, now = on ? was | 1 << (v % DACC_N) : was & ~(1 << (v % DACC_N));
    if (now != was)
        lane_put(p, v / DACC_N, T_DACC, s, now ? now : (int)MOT_NONE);
    return drum_acc(p, v, s) == on;
}
static int vel_plain(void) { return is_drum() ? seq.accent_q7 : VEL_PLAIN; }   /* a step's that has none of its own */
static int vel_of(const uint8_t *l, int s) { return l && s >= 0 && s < NSTEPS && l[s] != MOT_NONE ? l[s] : 0; }
static int held_vel(void)                             /* the held step's */
{
    int v = vel_of(vel_lane(is_drum() ? ui.sel[ui.part] : 0), held_any_step());
    return v ? v : vel_plain();
}
/* ---- the held step: its own knobs (R_STEP) ---- */
#define NHITS 12
static const char *const HITS_N[NHITS] = {"1", "2 HITS", "3 HITS", "4 HITS", "6 HITS", "8 HITS", "FLAM", "2 IN 2", "3 IN 2", "4 IN 2",
                                          "6 IN 2", "8 IN 2"};   /* (IN 2: over two steps) */
static int hits_of(int r)                             /* a ratchet byte's place in HITS_N */
{
    int c = RT_COUNT(r) > RT_FLAM ? 0 : RT_COUNT(r);
    return c && c != RT_FLAM && (r & (int)RT_LONG) ? RT_FLAM + c : c;
}
#define BASS_GS_TIE 1000                              /* above any length */
static int bass_note_len(const bpart_t *bp, int s);
static int bass_slides_on(const bpart_t *bp, int s);
static int bass_gate_state(const bpart_t *bp, int s);
static void bass_gate_turn(bpart_t *bp, int s, int e);
static void bass_set_gate_state(bpart_t *bp, int s, int k);
static void held_note_by(int by);
static int held_note_of(const bpart_t *bp, int s)     /* the note heard at a step: a tie's is the one it holds */
{
    int k;
    for (k = 0; k < bp->len && bstep_gate(&bp->step[s]) == G_TIE; k++)
        s = s ? s - 1 : bp->len - 1;
    return bp->step[s].note;
}
static int slide_at(const bpart_t *bp, int s) { return (s + bass_note_len(bp, s) - 1) % (bp->len ? bp->len : 16); }   /* where its tail ends */
/* the conditions in KNOB 2's order, without what the break player, gone, had: a step that watches it stays as it is */
static int cond_nth(int i)
{
    if (i < NCOND_PCT)
        return COND_PCT[i];
    i += PROB_COND - NCOND_PCT;
    if (i >= COND_MUTED + NPARTS)
        i++;
    if (i >= COND_UNMUTED + NPARTS)
        i++;
    return i;
}
#define NCOND_ALL (NCOND_PCT + COND_END - PROB_COND - 2)
static int cond_place(int c)
{
    int i;
    for (i = 0; i < NCOND_ALL - 1 && cond_nth(i) < c; i++)
        ;
    return i;
}
static int held_ratchet(void)
{
    int r = step_lane_get(T_RTRG);
    return r == MOT_NONE ? 0 : r;
}
static const x0x_param_t *step_desc(int k)
{
    static const char *const RN[3] = {"FLAT", "RISE", "FALL"}, *const PN[3] = {"FLAT", "UP", "DOWN"};
    static const x0x_param_t D[NST] = {
        {"NOTE", 96, 24, 0}, {"LENGTH", NSTEPS, 1, 0}, {"SLIDE", 1, 0, ONOFF_N}, {"ACCENT", 1, 0, ONOFF_N}, {"VELOCITY", 127, 100, 0},
        {"CHANCE", NCOND_ALL - 1, NCOND_PCT - 1, 0}, {"RATCHET", NHITS - 1, 0, HITS_N}, {"TIMING", 48, 24, 0}, {"RAMP", 2, 0, RN},
        {"RAT PITCH", 2, 0, PN}};
    return &D[k];
}
static int step_get(int k)
{
    const int s = held_any_step();
    const bpart_t *bp = &cur_pat()->bass[bidx()];
    int v;
    if (s < 0)
        return 0;
    switch (k) {
    case ST_NOTE: return held_note_of(bp, s) - 12;
    case ST_LEN:
        v = bass_gate_state(bp, s);
        return v == BASS_GS_TIE ? 1 : v;
    case ST_SLIDE: return (bp->step[slide_at(bp, s)].flags & BS_SLIDE) != 0;
    case ST_ACC: return is_drum() ? drum_acc(ui.part, ui.sel[ui.part], s) : (bp->step[s].flags & BS_ACCENT) != 0;
    case ST_VEL: return held_vel();
    case ST_COND:
        v = step_lane_get(T_PROB);
        return cond_place(v == MOT_NONE ? 100 : v);
    case ST_HITS: return hits_of(held_ratchet());
    case ST_MICRO:
        v = step_lane_get(T_MICRO);
        return v == MOT_NONE ? 24 : v - MICRO_ZERO + 24;
    case ST_RAMP: return RT_VEL(held_ratchet()) % 3;
    default: return RT_PITCH(held_ratchet()) % 3;
    }
}
static char *step_text(char *q, int k, int v)         /* (the numbers; what has names is not asked here) */
{
    const bpart_t *bp = &cur_pat()->bass[bidx()];
    const int s = held_any_step();
    switch (k) {
    case ST_NOTE: return put_note(q, v + 12 + bp->transpose - 24);
    case ST_LEN:
        if (s < 0 || bstep_gate(&bp->step[s]) == G_REST)
            return put_s(q, "REST");
        if (bstep_gate(&bp->step[s]) == G_TIE)
            return put_s(q, "TIE");
        q = put_i(q, bass_note_len(bp, s));
        return bass_slides_on(bp, s) ? put_s(q, " SLIDE") : q;
    case ST_COND: return cond_text(q, cond_nth(v));
    case ST_MICRO:
        if (v > 24)
            *q++ = '+';
        return put_i(q, v - 24);
    default: return put_i(q, v);
    }
}
static void step_kept(void)                           /* the step itself edited: its release keeps it */
{
    if (is_303())
        ui.step_edited = 1;
    else
        ui.hold_used = 1;
    ui.lock_only = 2;
}
static void step_turn(int k, int e, int role)
{
    const int s = held_any_step(), d = e > 0 ? 1 : -1, reset = (ui.btn >> B_SAVE) & 1u;
    bpart_t *bp = &cur_pat()->bass[bidx()];
    const x0x_param_t *p = step_desc(k);
    int v = step_get(k), r = held_ratchet();
    if (s < 0)
        return;
    step_kept();
    if (reset)                                        /* SAVE + the knob: none of its own */
        ui.btn_used |= 1u << B_SAVE;
    v = reset ? k == ST_VEL ? vel_plain() : p->def : v + (k == ST_VEL ? accel(role, e, 127) : k == ST_NOTE ? e : d);
    v = v < 0 ? 0 : v > p->max ? p->max : v;
    switch (k) {
    case ST_NOTE:
        if (reset)
            v = held_note_of(bp, s) - 12;
        held_note_by(v + 12 - held_note_of(bp, s));
        break;
    case ST_LEN:
        if (reset)
            bass_set_gate_state(bp, s, 1);
        else
            bass_gate_turn(bp, s, d);
        break;
    case ST_SLIDE: {
        bstep_t *t = &bp->step[slide_at(bp, s)];
        t->flags = (uint8_t)((t->flags & ~BS_SLIDE) | (v ? BS_SLIDE : 0));
        break;
    }
    case ST_ACC:
        if (v == step_get(k))
            break;
        if (is_drum()) {                              /* this drum's own (ENV + the step: every drum's) */
            ui.hold_used = 1;
            ui.lock_only = 2;
            drum_acc_set(ui.part, ui.sel[ui.part], s, v);
        } else
            bp->step[s].flags ^= BS_ACCENT;
        break;
    case ST_VEL:                                      /* (back at the plain one: none of its own) */
        v = v < 1 ? 1 : v;
        step_lane_put(T_VEL, v == vel_plain() ? (int)MOT_NONE : v);
        break;
    case ST_COND:
        if (role == EN_SELECT && !reset) {
            const int a = cond_type(cond_nth(v)), b = cond_type(cond_nth(v - d));
            if (a != b && a + b != CT_NONE + CT_PCT)   /* (100 % is the chances' last) */
                break;
        }
        v = cond_nth(v);
        step_lane_put(T_PROB, v == 100 ? (int)MOT_NONE : v);
        break;
    case ST_MICRO: step_lane_put(T_MICRO, v == 24 ? (int)MOT_NONE : v - 24 + MICRO_ZERO); break;
    case ST_HITS:
        r = (r & ~(7 | (int)RT_LONG)) | (v > RT_FLAM ? (v - RT_FLAM) | (int)RT_LONG : v);
        step_lane_put(T_RTRG, v ? r : (int)MOT_NONE);
        break;
    default:                                          /* RAMP and RAT PITCH: a ratchet's, so without one there is none */
        if (!RT_COUNT(r)) {
            say("FIRST: RATCHET", 0);
            return;
        }
        r = k == ST_RAMP ? (r & ~(3 << 3)) | v << 3 : (r & ~(3 << 5)) | v << 5;
        step_lane_put(T_RTRG, r);
        break;
    }
    mark_dirty();
}
static void cond_kind(int e)                          /* PRESETS: the next or previous kind of condition */
{
    int v = step_lane_get(T_PROB), ct = cond_type(v == MOT_NONE ? 100 : v) + (e > 0 ? 1 : -1);
    ct = ct < 0 ? 0 : ct >= NCT ? NCT - 1 : ct;
    v = cond_first(ct, ui.part);
    step_lane_put(T_PROB, v == 100 ? (int)MOT_NONE : v);
    show(PR(R_STEP, ST_COND, 0, 0), 4);
}

/* a dB value e tenths up or down: the knob nearest to it, and what is left beside the knob (db10.h). 0: not one */
static int pref_db_step(pref_t r, int e)
{
    int v, k, at, to, top, low, best = 0;
    if (r.kind != R_ENG || !engine_db10(r.a, r.b, r.c, pref_get(r), &at) || at == DB10_OFF)
        return 0;                                      /* (up from OFF: the knob's own first step) */
    engine_db10(r.a, r.b, r.c, 127, &top);
    to = at + engine_fine(&proj.sound, r.a, r.b, r.c) + e;
    engine_db10(r.a, r.b, r.c, 0, &low);
    to = to > top ? top : low != DB10_OFF && to < low ? low : to;   /* (a level's lowest is OFF: below, by the knob) */
    for (v = k = 0; k < 128; k++) {
        engine_db10(r.a, r.b, r.c, k, &at);
        at = at > to ? at - to : to - at;
        if (!k || at < best) {
            best = at;
            v = k;
        }
    }
    engine_db10(r.a, r.b, r.c, v, &at);
    to -= at;
    if (to < -FINE_MAX || to > FINE_MAX) {             /* the lowest levels, over 3 dB from one position to the next: */
        v = pref_get(r) + (e > 0 ? 1 : -1);            /* by those; the lowest knob value, under it: there */
        to = 0;
    }
    pref_fine = (int8_t)to;
    pref_set(r, v);
    pref_fine = 0;
    return 1;
}
static void turn_ref(pref_t r, int e, int knob)
{
    const x0x_param_t *d = pref_desc(r);
    const int raw = e;
    if (!d || r.kind == R_ACT)
        return;
    if (d->names || d->max < 24)
        e = e > 0 ? 1 : -1;                          /* a switch: one detent, one position */
    else
        e = accel(knob, e, d->max);
    cc_hand = 1;
    if (is_mst_drive(r) && (e > 0 || !mst_drive_off())) {   /* the master's DRIVE: up from OFF it takes a type */
        int v = (mst_drive_off() ? 0 : pref_get(r)) + e;    /* (its last, or SAT; DIST, in the list), down at 0 */
        if (mst_drive_off())                                /* it is off again */
            pref_set(PR(R_ENG, T_FX, 0, FX_DIST), DIST_KEPT ? DIST_KEPT : 3);
        pref_set(r, v);
        if (v <= 0) {
            DIST_KEPT = proj.sound.v[T_FX][0][FX_DIST];
            pref_set(PR(R_ENG, T_FX, 0, FX_DIST), 0);
        }
    } else if (!is_mst_drive(r)) {
        if (r.kind == R_ENG && r.a == T_MST && r.b == MST_BUS && !proj.sound.v[T_MST][MST_BUS][MXB_MODE] &&
            (r.c == MXB_RATIO || r.c == MXB_ATTACK || r.c == MXB_SCHPF || r.c == MXB_MIX))
            pref_set(PR(R_ENG, T_MST, MST_BUS, MXB_MODE), 1);   /* the bus compressor's MODE FULL has these */
        if (e != raw || !pref_db_step(r, e))             /* slowly: what is in dB by 0.1 */
            pref_set(r, pref_get(r) + e);
    }
    cc_hand = 0;
    motion_touch(r);
}

static int rec_step(int track) { return eng_step[track]; }
#include "rec.c"

static void drum_key(int v)
{
    int k = ui.part;
    ui.sel[k] = (uint8_t)v;
    build_pages();
    /* KEY SOUND STOPPED (the default): while the pattern plays a black key only selects its track,
     * so choosing one to edit does not add a hit to the groove; stopped, it plays it, and with REC
     * on it always does (that is how drums are recorded) */
    if (proj.set.keysound || !seq.playing || ui.rec)
        engine_drum(k, v, (ui.btn & (1u << B_ENV)) ? 1.0f : 0.75f);
    if (ui.btn & (1u << B_ENV))
        ui.btn_used |= 1u << B_ENV;
    if (live_rec()) {
        int mic, ahead;
        if (ui.btn & (1u << B_ENV))
            sm_set(cur_pat()->drum[k].accent, engine_drum_len(k, v) ? rec_step(TRK_DRUM + k) : rec_now(trk_of(k, v), &mic, &ahead));
        drum_now(k, v, 0);
    } else if (step_rec()) {                          /* step recording: the drums of a step, until all keys are up */
        const int s = cursor();
        step_wipe(trk_of(k, v), seq.ppat[k], s);
        sm_set(cur_pat()->drum[k].hit[v], s);
        if (ui.btn & (1u << B_ENV))
            sm_set(cur_pat()->drum[k].accent, s);
        sp_step(s, 0);
    }
}

#define STEP_TAP_MS 300u
static uint32_t key_tap_ms;                            /* the key event's key: held this long (plat_key_tap_ms) */
/* a white key: a step, as on a 909. An empty one is on at once; a tap (a quick release) on one that is on accents
 * it, and on an accented one takes it off. Held, it stays as it is (its own knobs) */
static void drum_step_up(int s)
{
    const int p = ui.part, v = ui.sel[p];
    uint32_t *bits = cur_pat()->drum[p].hit[v];
    if (ui.hold_step != s)
        return;
    if (!ui.hold_created && !ui.hold_used && !ui.stepshow && key_tap_ms < STEP_TAP_MS) {
        const int up = !drum_acc(p, v, s) && drum_acc_set(p, v, s, 1);   /* (no room for the accent: off) */
        if (!up) {
            drum_acc_set(p, v, s, 0);
            sm_flip(bits, s);
        }
        mark_dirty();
        sp_step(s, up ? 2 : 0);
    }
    if (ui.hold_created && ui.lock_only == 1) {       /* only locks on an empty step: a trigless lock */
        sm_flip(bits, s);
        mark_dirty();
        say("TRIGLESS LOCK: TAP TO PLAY", 0);
    }
    lock_release();
    ui.hold_step = -1;
}
static int drum_step_down(int white)                  /* 1: the step is held */
{
    int k = ui.part, s = ui.spage * 16 + white;
    dpart_t *d = &cur_pat()->drum[k];
    uint32_t *bits = d->hit[ui.sel[k]];
    if (s >= NSTEPS)
        return 0;
    if (ui.btn & (1u << B_ENV)) {
        sm_flip(d->accent, s);
        ui.btn_used |= 1u << B_ENV;
        mark_dirty();
        sp_step(s, 1);
        return 0;
    }
    lock_release();                                   /* (another step was held) */
    ui.hold_step = (int8_t)s;
    ui.step_t = plat_ms();
    ui.stepshow = 0;
    ui.hold_used = 0;
    ui.lock_only = 0;
    ui.hold_created = !sm_get(bits, s);
    if (ui.hold_created) {
        drum_acc_set(k, ui.sel[k], s, 0);
        sm_flip(bits, s);
        mark_dirty();
        sp_step(s, 0);
    }
    return 1;
}

static int kbd_note(int k) { return 41 + k + 12 * ui.oct; }

static void bass_write(int b, int note, int gate)
{
    bpart_t *bp = &cur_pat()->bass[b];
    int len = bp->len ? bp->len : 16, w = ui.wpos[PART_303A + b] % len, i;
    uint8_t f = (uint8_t)gate;                        /* (MIDI in: with its accent) */
    if ((gate & BS_GATE_MASK) == G_NOTE) {
        if (ui.btn & (1u << B_ENV)) {
            f |= BS_ACCENT;
            ui.btn_used |= 1u << B_ENV;
        }
        if (ui.btn & (1u << B_LFO)) {
            f |= BS_SLIDE;
            ui.btn_used |= 1u << B_LFO;
        }
        step_wipe(NKIT * NDRUM + b, seq.ppat[PART_303A + b], w);   /* (what is left of an older note, too) */
        bp->step[w].note = (uint8_t)note;
        for (i = 1; i <= ui.rlen && w + i < len; i++) {   /* as long as LENGTH says */
            step_wipe(NKIT * NDRUM + b, seq.ppat[PART_303A + b], w + i);
            bp->step[w + i].flags = G_TIE;
        }
        if ((f & BS_SLIDE) && i > 1) {                /* (it slides from its end) */
            f &= (uint8_t)~BS_SLIDE;
            bp->step[w + i - 1].flags |= BS_SLIDE;
        }
    } else
        i = 1;
    bp->step[w].flags = f;
    ui.wpos[PART_303A + b] = (uint8_t)((w + i) % len);
    if (ui.part == PART_303A + b && step_rec())
        ui.spage = (uint8_t)(ui.wpos[ui.part] / 16);
    mark_dirty();
}

/* live recording (REC, playing): the note a key holds lasts as long as the key, as ties on the steps
 * the playhead reaches while it is down; a key played while another is held slides into it (the
 * held note's last step slides, as on SEQ). Stopped, a key played over another slides from the
 * step written before it. */
static struct {
    bpart_t *bp;                                      /* the line being written (none: 0) */
    uint8_t first, last;                              /* the note's step, its last tie so far */
    uint8_t midi;                                     /* held from MIDI: this note + 1; 0: by a key */
} kbd_rec[NBASS];

static int bass_own(int b, int s) { return kbd_rec[b].bp && kbd_rec[b].last == s && kbd_rec[b].first != s; }   /* the held note's tie */
static void kbd_rec_end(int b)
{
    bpart_t *bp = kbd_rec[b].bp;
    int len, s;
    if (!bp)
        return;
    len = bp->len ? bp->len : 16;                     /* the old ties after the new end: rests */
    for (s = (kbd_rec[b].last + 1) % len; s != kbd_rec[b].first && bstep_gate(&bp->step[s]) == G_TIE;
         s = (s + 1) % len)
        bp->step[s].flags = G_REST;
    kbd_rec[b].bp = 0;
}

static void kbd_rec_tick(void)                         /* each pass of the main loop */
{
    int b;
    for (b = 0; b < NBASS; b++) {
        bpart_t *bp = kbd_rec[b].bp;
        int s, len, held = kbd_rec[b].midi ? engine_midi_held(b) == kbd_rec[b].midi : kbd_held_note[b] != 0;
        if (!bp)
            continue;
        if (!ui.rec || !seq.playing || !held || bp != &pat_of(PART_303A + b)->bass[b]) {
            kbd_rec_end(b);
            continue;
        }
        len = bp->len ? bp->len : 16;
        s = rec_step(TRK_BASS0 + b) % len;
        if (s == kbd_rec[b].last || s == kbd_rec[b].first)
            continue;                                 /* (held round the whole line: it stops at its start) */
        if (rs_get(RC_MODE) == RM_ADD && bstep_gate(&bp->step[s]) != G_REST) {
            kbd_rec_end(b);                           /* ADD: up to the next note, which stays */
            continue;
        }
        bp->step[s].flags = G_TIE;
        kbd_rec[b].last = (uint8_t)s;
        mark_dirty();
    }
}

/* a note played into line bp of 303 b while the pattern plays, at step s; midi: the MIDI note + 1, 0 by a key */
static void bass_rec(int b, bpart_t *bp, int s, int n, int acc, int legato, int midi)
{
    int len = bp->len ? bp->len : 16, p;
    s %= len;
    p = (s + len - 1) % len;
    if (kbd_rec[b].bp == bp && kbd_rec[b].last == s && kbd_rec[b].first != s)
        kbd_rec[b].last = (uint8_t)p;                 /* (its tie on this step: this note's now) */
    if (legato && kbd_rec[b].bp == bp && kbd_rec[b].last == p)
        bp->step[p].flags |= BS_SLIDE;                /* the held note glides into this one */
    kbd_rec_end(b);
    if (bp == &pat_of(PART_303A + b)->bass[b]) {
        static const uint8_t L[4] = {T_PROB, T_MICRO, T_RTRG, T_VEL};
        int i;
        for (i = 0; i < 4; i++)                       /* the old note's own chance, timing .. */
            lane_put(PART_303A + b, 0, L[i], s, MOT_NONE);
    }
    bp->step[s].note = (uint8_t)n;
    bp->step[s].flags = (uint8_t)(G_NOTE | (acc ? BS_ACCENT : 0));
    kbd_rec[b].bp = bp;
    kbd_rec[b].first = kbd_rec[b].last = (uint8_t)s;
    kbd_rec[b].midi = (uint8_t)midi;
    mark_dirty();
}

/* a note played while stopped: the next step of the 303 on screen */
static void bass_rec_step(int b, int n, int acc, int legato)
{
    bpart_t *bp = &cur_pat()->bass[b];
    int len = bp->len ? bp->len : 16, p = (ui.wpos[PART_303A + b] % len + len - 1) % len;
    if (legato && bstep_gate(&bp->step[p]) != G_REST)
        bp->step[p].flags |= BS_SLIDE;                /* the step written before slides into this one */
    bass_write(b, n, G_NOTE | (acc ? BS_ACCENT : 0));
}

/* the notes that came in over MIDI, with REC on: recorded as the keys are (the engine has played them). Every
 * part on its own channel, whatever part is on screen; stopped, only the 303 on screen, step by step. On
 * SONG, REC writes the song: the patterns are left alone. A drum's velocity is only
 * its level, so it writes no accent (that would raise the whole step); ENV held does, as with the keys */
static void note_in_drain(void)
{
    uint32_t e;
    while (engine_note_take(&e)) {
        int part = NI_PART(e), n = NI_NOTE(e), s = NI_STEP(e), acc = NI_VEL(e) >= MIDI_ACCENT;
        pattern_t *pt = &proj.pat[NI_PAT(e)];
        if (!ui.rec || ui.view == V_SONG || perf_testing())
            continue;
        ui.act_t = plat_ms();                         /* (stopped: an undo step once it is quiet) */
        if (part < NKIT) {
            if (!NI_PLAYING(e) || !seq.playing)
                continue;
            drum_live(part, n, NI_PAT(e), s, engine_note_phase(), 0, 0);
            if (ui.btn & (1u << B_ENV)) {
                sm_set(pt->drum[part].accent, engine_drum_len(part, n) ? rec_step(TRK_DRUM + part) : s);
                ui.btn_used |= 1u << B_ENV;
            }
            mark_dirty();
        } else {
            int b = part - PART_303A, held = n;
            while (n < 12)                            /* (the notes a step can have) */
                n += 12;
            while (n > 108)
                n -= 12;
            if (NI_PLAYING(e) && seq.playing)
                bass_live(b, NI_PAT(e), s, e & NI_ARP ? 0 : engine_note_phase(), n, acc, NI_LEGATO(e), held + 1);   /* (an arpeggio's are on
                                                                                                                 * the step) */
            else if (!(e & NI_ARP) && !seq.playing && !count_in.on && ui.part == part)
                bass_rec_step(b, n, acc, NI_LEGATO(e));
        }
    }
}

static struct { uint32_t t; uint8_t on, b, s; } hold_len X0X_POOL;   /* step recording, SAVE held: the note lasts as its key */
static void hold_len_end(int b)
{
    bpart_t *bp = &pat_of(PART_303A + b)->bass[b];
    const int len = bp->len ? bp->len : 16, s = hold_len.s;
    const float st = (float)seq_step_q8(&seq, bp->rate) * (1000.0f / 256.0f / (float)FS);
    int n = (int)((float)(plat_ms() - hold_len.t) / st + 0.5f), i;
    char t[16];
    if (!hold_len.on || hold_len.b != b)
        return;
    hold_len.on = 0;
    if (!step_rec() || s >= len || bstep_gate(&bp->step[s]) != G_NOTE || ui.wpos[PART_303A + b] != (s + 1) % len)
        return;                                       /* (another note came after it) */
    n = n < 1 ? 1 : n > len - s ? len - s : n;
    for (i = 1; i < n; i++) {
        step_wipe(NKIT * NDRUM + b, seq.ppat[PART_303A + b], s + i);
        bp->step[s + i].flags = G_TIE;
    }
    cursor_to(s + n);
    put_i(put_s(t, "LENGTH "), n);
    say(t, 0);
}
static int bass_kbd_down(int key)                     /* the note: its key's release ends it */
{
    int b = bidx(), n = kbd_note(key), legato = kbd_held_note[b] != 0, acc = (ui.btn & (1u << B_ENV)) != 0;
    engine_key_on(b, n, acc, legato);
    kbd_held_note[b] = (uint8_t)n;
    if (step_rec()) {
        const int w = cursor();
        if (ui.btn & (1u << B_SAVE)) {                /* SAVE held: as long as the key */
            const int l = ui.rlen;
            ui.rlen = 0;
            bass_rec_step(b, n, acc, legato);
            ui.rlen = (uint8_t)l;
            hold_len.on = 1;
            hold_len.b = (uint8_t)b;
            hold_len.s = (uint8_t)w;
            hold_len.t = plat_ms();
        } else
            bass_rec_step(b, n, acc, legato);
    } else if (live_rec() && !engine_arp_keys(b))   /* (else what the arpeggiator plays is written: note_in_drain) */
        bass_now(b, n, acc, legato);
    return n;
}
static void bass_kbd_up(int b, int n)
{
    if (kbd_held_note[b] != n) {
        engine_arp(b, EA_UP, n, 0);                   /* (its arpeggiator has every key that is down) */
        return;
    }
    engine_key_off(b, n);
    kbd_held_note[b] = 0;
    hold_len_end(b);
    if (!kbd_rec[b].midi)
        kbd_rec_end(b);
}

/* how many steps the note at step s lasts: itself and the TIEs after it */
static int bass_note_len(const bpart_t *bp, int s)
{
    int len = bp->len ? bp->len : 16, n = 1;
    while (n < len && bstep_gate(&bp->step[(s + n) % len]) == G_TIE)
        n++;
    return n;
}

/* a step held, another pressed after it: the note lasts up to and including that one (TIEs in
 * between, the TIEs after it rests). Pressing its current last step again: back to one step. Only
 * forward, within the pattern. */
static void bass_tie_to(bpart_t *bp, int from, int to)
{
    int len = bp->len ? bp->len : 16, s, n;
    if (to <= from || to >= len || bstep_gate(&bp->step[from]) == G_REST)
        return;
    n = bass_note_len(bp, from);
    if (from + n - 1 == to)                           /* already ends there: one step */
        to = from;
    for (s = from + 1; s <= to; s++)
        bp->step[s].flags = G_TIE;
    for (; s < len && bstep_gate(&bp->step[s]) == G_TIE; s++)
        bp->step[s].flags = G_REST;
    ui.step_edited = 1;
    ui.lock_only = 2;                               /* (releasing the held step keeps it) */
    mark_dirty();
    {
        char t[16];
        put_i(put_s(t, "LENGTH "), bass_note_len(bp, from));
        say(t, 0);
    }
}

/* the held step's GATE knob walks REST, NOTE, a note 2, 3, ... steps long, TIE, and wraps.
 * State k: 0 REST, 1 NOTE, 2 and up a note k steps long, BASS_GS_TIE a tie. A length that would reach the
 * next note instead ties up to the step before it and sets SLIDE there, so it glides into that note
 * (the last length offered; a lower one clears that slide). Lengths stop at the pattern's end; TIE is
 * offered only after a step that sounds (a NOTE or a TIE) to tie to. */

/* steps from s to the next NOTE after it, or a large number when none is left in the pattern */
static int bass_next_note(const bpart_t *bp, int s)
{
    int len = bp->len ? bp->len : 16, d;
    for (d = 1; s + d < len; d++)
        if (bstep_gate(&bp->step[s + d]) == G_NOTE)
            return d;
    return 99;
}

/* the note at s, a NOTE, slides into the next note at its tail's end */
static int bass_slides_on(const bpart_t *bp, int s)
{
    int n = bass_note_len(bp, s);
    return bass_next_note(bp, s) == n && (bp->step[s + n - 1].flags & BS_SLIDE);
}

/* the states step s may take, in knob order; returns how many */
static int bass_gate_states(const bpart_t *bp, int s, int *k)
{
    int len = bp->len ? bp->len : 16, m = 0, n, d = bass_next_note(bp, s);
    k[m++] = 0;
    k[m++] = 1;
    for (n = 2; n <= d + 1 && (n <= d ? s + n - 1 < len : 1); n++)
        k[m++] = n;                                   /* n == d + 1: the slide into the next note */
    if (s > 0 && bstep_gate(&bp->step[s - 1]) != G_REST)
        k[m++] = BASS_GS_TIE;
    return m;
}

static int bass_gate_state(const bpart_t *bp, int s)
{
    int g = bstep_gate(&bp->step[s]);
    if (g == G_TIE)
        return BASS_GS_TIE;
    if (g == G_REST)
        return 0;
    return bass_note_len(bp, s) + bass_slides_on(bp, s);
}

static void bass_set_gate_state(bpart_t *bp, int s, int k)
{
    int len = bp->len ? bp->len : 16, i, n = k >= 2 && k != BASS_GS_TIE ? k : 1, d;
    bstep_t *st = &bp->step[s];
    if (bstep_gate(st) == G_NOTE && bass_slides_on(bp, s))      /* its old slide into the next note */
        bp->step[s + bass_note_len(bp, s) - 1].flags &= (uint8_t)~BS_SLIDE;
    for (i = s + 1; i < len && bstep_gate(&bp->step[i]) == G_TIE; i++)   /* its old tail: rests */
        bp->step[i].flags = G_REST;
    st->flags = (uint8_t)((st->flags & ~BS_GATE_MASK) | (k == BASS_GS_TIE ? G_TIE : k == 0 ? G_REST : G_NOTE));
    d = bass_next_note(bp, s);
    for (i = 1; i < n && i < d && s + i < len; i++)
        bp->step[s + i].flags = G_TIE;
    if (n > d)                                        /* reaches the next note: glide into it */
        bp->step[s + d - 1].flags |= BS_SLIDE;
}

/* the GATE knob turned by e on step s */
static void bass_gate_turn(bpart_t *bp, int s, int e)
{
    int k[NSTEPS + 3], m =bass_gate_states(bp, s, k), cur = bass_gate_state(bp, s), j = 0, i;
    for (i = 0; i < m; i++)                           /* its place in the list, or the last one below it */
        if (k[i] <= cur)
            j = i;
    bass_set_gate_state(bp, s, k[(j + (e > 0 ? 1 : m - 1)) % m]);
}

/* an edit sounds as the drum keys do (KEY SOUND): while stopped or recording, or always */
static int key_sounds(void) { return proj.set.keysound || !seq.playing || ui.rec; }
static int bass_step_down(int white)                  /* 1: the step is held */
{
    int b = bidx(), s = ui.spage * 16 + white;
    bpart_t *bp = &cur_pat()->bass[b];
    if (s >= NSTEPS)
        return 0;
    if (ui.held_step >= 0 && ui.held_step != s) {   /* a later step: the note's length */
        bass_tie_to(bp, ui.held_step, s);
        return 0;
    }
    if ((ui.btn & (1u << B_ENV)) && bstep_gate(&bp->step[s]) != G_REST) {   /* ENV + a step that is on: its accent */
        bp->step[s].flags ^= BS_ACCENT;
        ui.btn_used |= 1u << B_ENV;
        mark_dirty();
        sp_step(s, 1);
        return 0;
    }
    lock_release();                                   /* (another step was held) */
    preview_off();
    ui.held_step = (int8_t)s;                         /* an empty step is on at once: hold it to edit it */
    ui.step_t = plat_ms();
    ui.stepshow = 0;
    ui.step_edited = 0;
    ui.lock_only = 0;
    ui.step_created = bstep_gate(&bp->step[s]) == G_REST;
    if (ui.step_created) {
        bp->step[s].flags = G_NOTE;
        mark_dirty();
        sp_step(s, 0);
    }
    if (key_sounds()) {                               /* as the drum keys */
        ui.step_preview = (uint8_t)(b + 1);
        engine_bass_on(b, bp->step[s].note + bp->transpose - 24,
                       STEP_ON(bp->step[s].flags & BS_ACCENT, vel_of(vel_lane(0), s)), 0);
    }
    return 1;
}
static void bass_step_up(int s)
{
    bpart_t *bp = &cur_pat()->bass[bidx()];
    preview_off();
    if (ui.held_step != s)
        return;
    if (!ui.step_created && !ui.step_edited && !ui.stepshow && key_tap_ms < STEP_TAP_MS) {   /* a tap accents a note, */
        const int up = bstep_gate(&bp->step[s]) == G_NOTE && !(bp->step[s].flags & BS_ACCENT);
        if (up)
            bp->step[s].flags |= BS_ACCENT;
        else
            bp->step[s].flags = G_REST;                /* and takes an accented one, or a tie, off */
        mark_dirty();
        sp_step(s, up ? 2 : 0);
    }
    if (ui.step_created && ui.lock_only == 1) {       /* only locks on an empty step: a trigless lock */
        bp->step[s].flags = G_REST;
        mark_dirty();
        say("TRIGLESS LOCK: TAP TO PLAY", 0);
    }
    lock_release();
    ui.held_step = -1;
}

static int all_on(int w)                               /* every part plays pattern w */
{
    int p;
    for (p = 0; p < NPARTS; p++)
        if (seq.ppat[p] != w)
            return 0;
    return 1;
}

static const uint32_t MUTE_MASK[NPARTS] = {(1u << NDRUM) - 1u, ((1u << NDRUM) - 1u) << NDRUM, 1u << MUTE_BASS0,
                                           1u << (MUTE_BASS0 + 1)};
static int part_muted(int p) { return (seq.mute & MUTE_MASK[p]) == MUTE_MASK[p]; }

static int perf_testing(void) { return perf.test >= 0 && perf.phase != 4; }

/* the held 303 step's note, moved by `by` semitones (KNOB 1: one; OCT: twelve); a rest or a tie
 * becomes a note of its own */
static void held_note_by(int by)
{
    bpart_t *bp = &cur_pat()->bass[bidx()];
    bstep_t *st = &bp->step[ui.held_step];
    int n = held_note_of(bp, ui.held_step) + by;
    st->note = (uint8_t)(n < 12 ? 12 : n > 108 ? 108 : n);
    if (bstep_gate(st) != G_NOTE)
        st->flags = (uint8_t)((st->flags & ~BS_GATE_MASK) | G_NOTE);
    ui.step_edited = 1;
    ui.lock_only = 2;
    mark_dirty();
    if (key_sounds()) {                                /* as the drum keys: playing, the line is heard */
        engine_bass_on(bidx(), st->note + bp->transpose - 24, 0, 1);
        ui.step_preview = (uint8_t)(bidx() + 1);
    }
}

static void mute_part(int p)                         /* a whole part on / off (LIVE, MUTES) */
{
    if (part_muted(p)) {
        seq.mute_hand &= ~MUTE_MASK[p];               /* (before mute: a bar starting in between brings it back) */
        seq.mute &= ~MUTE_MASK[p];
    } else {
        seq.mute_hand |= MUTE_MASK[p];                /* it stays, whatever the song's next bars say */
        seq.mute |= MUTE_MASK[p];
    }
    if (seq.song_rec && seq.playing && seq.song_pos < song()->len) {   /* song recording: this bar too */
        seq.mute_hand &= ~MUTE_MASK[p];               /* (the song has it now) */
        song_bar_t *b = &song()->bar[seq.song_pos];
        int m = seq.solo ? seq_part_silent(&seq, p) : part_muted(p);
        b->mute = (uint8_t)(m ? b->mute | 1u << p : b->mute & ~(1u << p));
    }
    say(part_muted(p) ? "MUTED " : "UNMUTED ", PART_N[p]);
}
static int track_muted(int km, int v) { return (int)(seq.vmute >> (km * NDRUM + v) & 1u); }
static void mute_track(int km, int v)                /* one drum track on / off */
{
    seq.vmute ^= 1u << (km * NDRUM + v);
    say(track_muted(km, v) ? "MUTED " : "UNMUTED ", engine_voice_name(km ? T_808 : T_909, v));
}

/* SOLO (seq_silent says what is heard). A part's bit: a drum machine's is the whole kit's */
static uint32_t part_solo_bit(int p) { return p < NKIT ? SOLO_KIT(p) : MUTE_MASK[p]; }
static int part_soloed(int p) { return (seq.solo & part_solo_bit(p)) != 0; }
static int track_silent(int km, int v) { return (int)(seq_silent(&seq) >> (km * NDRUM + v) & 1u); }
static int track_soloed(int km, int v) { return (int)(seq.solo >> (km * NDRUM + v) & 1u); }
static int part_solo_any(int p) { return (seq.solo & (part_solo_bit(p) | MUTE_MASK[p])) != 0; }   /* it, or a drum of it */
static void solo_changed(void)                       /* song recording: this bar as it is heard now */
{
    int p;
    if (seq.song_rec && seq.playing && seq.song_pos < song()->len) {
        song_bar_t *b = &song()->bar[seq.song_pos];
        for (p = 0; p < NPARTS; p++)
            b->mute = (uint8_t)((seq.solo ? seq_part_silent(&seq, p) : part_muted(p)) ? b->mute | 1u << p : b->mute & ~(1u << p));
    }
}
static uint32_t solo_t[NPARTS] X0X_POOL;             /* a solo key's press, 0 none (a long hold is momentary) */
static void solo_part(int p)                         /* a whole part's solo on / off; solos add up */
{
    seq.solo ^= part_solo_bit(p);
    solo_changed();
    say(part_soloed(p) ? "SOLO " : "SOLO OFF: ", PART_N[p]);
}
static void solo_track(int km, int v)                /* one drum's */
{
    seq.solo ^= 1u << (km * NDRUM + v);
    solo_changed();
    say(track_soloed(km, v) ? "SOLO " : "SOLO OFF: ", engine_voice_name(km ? T_808 : T_909, v));
}
static void solo_key(int p, int down)                /* at once, on the press; held on: only for as long */
{
    const uint32_t now = plat_ms();
    if (down) {
        solo_part(p);
        solo_t[p] = now | 1u;
        return;
    }
    if (solo_t[p] && now - solo_t[p] >= 400u)
        solo_part(p);
    solo_t[p] = 0;
}
static void solo_clear(void)
{
    int p;
    for (p = 0; p < NPARTS; p++)
        solo_t[p] = 0;
    seq.solo = 0;
    solo_changed();
    say("ALL SOLOS OFF", 0);
}

#define FILTER PR(R_ENG, T_MST, 0, MST_DJF)
#define FILTER_OFF 64
static float seq_phase01(void) { return (float)seq_phase(&seq, TRK_DRUM) * (1.0f / 48.0f); }
static int fx_fingers(void);
#include "perform.c"

/* the punch-ins as they lie on the keys (OCT- and OCT+ have the other two) */
static const uint8_t PUNCH_B[11] = {PF_REPEAT, PF_PAGELOOP, PF_JUMPBACK, PF_REVERSE, PF_SEQREV, PF_TAPESTOP, PF_FREEZE, PF_GATE, PF_HALF,
                                    PF_DOUBLE, PF_SCRATCH};
static const uint8_t PUNCH_W[16] = {PF_LPF, PF_HPF, PF_BAND, PF_ACID, PF_KILLLO, PF_KILLMID, PF_KILLHI, PF_THROW, PF_ECHOFRZ, PF_WASH,
                                    PF_CRUSH, PF_DRIVE, PF_PUMP, PF_OCTUP, PF_BUILD, PF_DROP};

/* What each key's press did, for its release: that ends it whatever screen, part, bank or question shows by
 * then (a note, an effect or a mute whose release went to another screen stayed on for good) */
enum { KC_NONE, KC_FX, KC_LIVE, KC_CHAIN, KC_DSTEP, KC_KBD, KC_BSTEP, KC_DMUTE, KC_SDRUM, KC_ERASE, KC_ROLL, KC_ARP, KC_SCALE, KC_SOLO, KC_SCENE };
static uint8_t key_ctx[NKEYS] X0X_POOL, key_arg[NKEYS] X0X_POOL, key_pat[NKEYS] X0X_POOL;   /* key_pat: part, pattern */

static int fx_keys(void)                              /* a finger is on an effect */
{
    int k;
    for (k = 0; k < NKEYS; k++)
        if (key_ctx[k] == KC_FX)
            return 1;
    return (live.on & ~live.latched & (1u << PF_SHUFFLE | 1u << PF_SWINGKILL)) && ui.btn & (1u << B_OCTUP | 1u << B_OCTDN);
}
static int fx_fingers(void) { return (ui.btn >> B_FX & 1u) || fx_keys(); }
static void set_view(int v);
#define FX_STAY 300u                                  /* (a double tap's second press still finds PUNCH) */
static void fx_tick(void)
{
    if (live.echo_on && (live.echo_hold ? !fx_fingers() : ui.view != V_PUNCH && ui.hb < 0))
        echo_home();
    if (!ui.fx_stay || ui.hb >= 0)
        return;
    if (ui.view != V_PUNCH)
        ui.fx_stay = 0;
    else if (fx_keys())
        ui.fx_t = plat_ms();
    else if (plat_ms() - ui.fx_t >= FX_STAY) {
        ui.fx_stay = 0;
        set_view(ui.fx_back);
    }
}

static int black_held(int n)                          /* the lowest of black keys 1..n that is down, -1 none */
{
    int i;
    for (i = 0; i < n; i++)
        if (ui.keys >> BLACK_KEY[i] & 1u)
            return i;
    return -1;
}

static void dmute_end(void)                           /* MUTES: a drum held for its solo is let go */
{
    if (ui.dm_key >= 0 && ui.dm_solo)
        seq.solo &= ~(1u << (ui.dm_kit * NDRUM + ui.dm_key));
    if (ui.dm_solo)
        solo_changed();
    ui.dm_key = -1;
    ui.dm_solo = 0;
}
static void dmute_tick(void)                          /* its key down for a while: not a mute, a solo while it is held */
{
    const int v = ui.dm_key, bit = ui.dm_kit * NDRUM + v;
    if (v < 0 || ui.dm_solo || ui.dsol || plat_ms() - ui.dm_t < 350u)
        return;
    seq.vmute = (seq.vmute & ~(1u << bit)) | (uint32_t)ui.dm_was << bit;
    seq.solo |= 1u << bit;
    solo_changed();
    ui.dm_solo = 1;
    say("SOLO ", engine_voice_name(ui.dm_kit ? T_808 : T_909, v));
}

/* ARP and SCALE: all the keys are one keyboard. On ARP it plays the arpeggiator, whatever ARP says; on SCALE a key
 * puts its note into the scale, or takes it out (the root stays). A scale that is ours is copied to the first of the
 * user's own that is empty: the copy is changed */
static int arp_note(int k) { return 41 + k + 12 * ui.aoct; }
static int arp_held(void)                             /* a key is down on ARP */
{
    int k;
    for (k = 0; k < NKEYS; k++)
        if (key_ctx[k] == KC_ARP)
            return 1;
    return 0;
}
static void arp_hold_key(void)                        /* SEL */
{
    const int b = bidx(), on = !arp[b].hold;
    engine_arp(b, EA_HOLD, on, 0);
    say(on ? "HOLD ON" : "HOLD OFF", 0);
}
static int scale_key(int b, int n)                    /* 1: the scale has changed */
{
    const int id = arp_get(arp_vals(b), A_SCALE), bit = (n + 12 - arp_get(arp_vals(b), A_ROOT)) % 12;
    int u = id - NSCALES_MADE, m = scale_mask(id);
    char t[20], *q;
    if (!bit) {
        say("THE ROOT STAYS", 0);
        return 0;
    }
    if (u < 0) {
        for (u = 0; u < NUSER && scale_user(u); u++)
            ;
        if (u == NUSER) {
            warn("8 FULL: ", "PICK A USER SCALE");
            return 0;
        }
        arp_set(b, A_SCALE, NSCALES_MADE + u);
        if (arp_get(arp_vals(b), A_SCALE) != NSCALES_MADE + u)
            return 0;                                 /* (no lane left: said) */
    }
    m ^= 1 << bit;
    scale_user_set(u, m);
    mark_dirty();
    q = put_s(put_s(t, SCALE_NAMES[NSCALES_MADE + u]), m >> bit & 1 ? " + " : " - ");
    put_s(q, NOTE_N[n % 12]);
    say(t, 0);
    return 1;
}

static void key_up(int k)
{
    int c = key_ctx[k], a = key_arg[k], part = key_pat[k] >> 5, same;
    key_ctx[k] = KC_NONE;
    key_tap_ms = rp_hold[0].what == 32 + k ? plat_ms() - rp_hold[0].t0 : rp_hold[1].what == 32 + k ? plat_ms() - rp_hold[1].t0
                 : plat_key_tap_ms(k);
    same = part == ui.part && (key_pat[k] & 31) == seq.ppat[part];   /* the step it held is still that step */
    switch (c) {
    case KC_FX: live_up(a); break;
    case KC_LIVE: live_black(a, 0); break;
    case KC_SOLO: solo_key(a, 0); break;
    case KC_SCENE: live.scene_key = 0; break;
    case KC_CHAIN:
        if (ui.chain_first == a)
            ui.chain_first = -1;
        break;
    case KC_KBD: bass_kbd_up(part - PART_303A, a); break;
    case KC_ERASE: wipe_off(a); break;
    case KC_ROLL: roll.on = 0; break;
    case KC_SDRUM: {                                  /* step recording: the last drum key of the step up: on */
        int i, n = 0;
        for (i = 0; i < NKEYS; i++)
            n += key_ctx[i] == KC_SDRUM;
        if (!n && step_rec() && same)
            cursor_to(cursor() + ui.rlen + 1);
        break;
    }
    case KC_ARP: engine_arp(a >> 5, EA_UP, arp_note(a & 31), 0); break;
    case KC_SCALE: engine_bass_off(a); break;
    case KC_DMUTE:
        if (ui.dm_key == a)
            dmute_end();
        break;
    case KC_DSTEP:
        if (same)
            drum_step_up(a);
        else if (ui.hold_step == a)
            ui.hold_step = -1;
        break;
    case KC_BSTEP:
        if (same)
            bass_step_up(a);
        else {
            preview_off();
            if (ui.held_step == a)
                ui.held_step = -1;
        }
        break;
    default: break;
    }
}

static int key_down(int k, int *arg);
static void key_event(int k, int down)
{
    int a = 0;
    key_up(k);                                        /* (a press never finds the key's last one open) */
    if (down) {
        key_ctx[k] = (uint8_t)key_down(k, &a);
        key_arg[k] = (uint8_t)a;
        key_pat[k] = (uint8_t)(ui.part << 5 | (seq.ppat[ui.part] & 31));
    }
}

/* a pattern's key: cue it on every part, 1; with another pattern's key down: the chain between them, 0 */
static int pattern_key(int wp)
{
    if (ui.chain_first >= 0 && ui.chain_first != wp) {
        char t[16], *q = t;
        q = put_i(q, (ui.chain_first < wp ? ui.chain_first : wp) + 1);
        *q++ = '-';
        put_i(q, (ui.chain_first < wp ? wp : ui.chain_first) + 1);
        seq_chain(&seq, ui.chain_first, wp);
        say("CHAIN ", t);
        return 0;
    }
    ui.chain_first = (int8_t)wp;
    seq_chain(&seq, 0, 0);
    seq_cue(&seq, wp);
    return 1;
}

static int all_empty(void)                            /* nothing to copy: no part has a note */
{
    int i;
    for (i = 0; i < NPARTS; i++)
        if (part_used(pat_of(i), i))
            return 0;
    return 1;
}

static void answer(int yes)
{
    ui.overlay = O_NONE;
    if (ui.ask_act == ACT_NONE)
        return;
    if (yes)
        run_action(ui.ask_act, ui.ask_arg);
    else
        say("CANCELLED", 0);
}

static void tap_tempo(void);
static void transport_toggle(void);
static void rec_toggle(void);
/* a black key on a screen that has no use of its own for it: mutes, FILL, solos, tap tempo, QUANTISE */
static int live_key(int b, int *arg)
{
    static const uint8_t TO[11] = {PART_303A, PART_303B, PART_808, PART_909, 5, 0, 0, 0, 0, 0, 6};
    if (b >= 5 && b < 9) {
        solo_key(*arg = ORDER[b - 5], 1);
        return KC_SOLO;
    }
    if (b == 9) {
        tap_tempo();
        return KC_NONE;
    }
    live_black(TO[b], 1);
    *arg = TO[b];
    return KC_LIVE;
}

static void setup_do(void)                            /* SETUP: an action's line */
{
    const pref_t r = SETUP[ui.list_sel];
    if (r.kind != R_ACT)
        return;
    if (r.a == ACT_CLEAR_PAT)
        ask(ACT_CLEAR_PAT, 0, "CLEAR PATTERN?", "ALL FOUR PARTS");
    else if (r.a == ACT_RESET)
        ask(ACT_RESET, 0, "FACTORY RESET?", "SOUND PATTERNS SONG");
    else if (r.a == ACT_SONG_CLR)
        ask(ACT_SONG_CLR, 0, "CLEAR THE SONG?", 0);
    else
        run_action(r.a, 0);
}

static void line_new(int bend)
{
    bpart_t *bp = &pat_of(PART_303A + bidx())->bass[bidx()];
    char t[20];
    if (bend) {
        uint32_t r = bp->gen.seed ^ plat_ms();
        tb3po_mutate(bp, &r);
        say("LINE BENT", 0);
    } else {
        bp->gen.seed = tb3po_new_seed(plat_ms() ^ (ui.frame << 7));
        tb3po_generate(bp);
        put_hex(put_s(t, "NEW LINE "), bp->gen.seed & 0xFFFFu, 4);
        say(t, 0);
    }
    ui.gen_stale[bidx()] = 0;
    mark_dirty();
}

/* four white keys side by side: a button on the screen above them */
static void quad(int i)
{
    const int p = ui.part;
    char t[24];
    switch (ui.view) {
    case V_SCENES:
        if (i < 2)
            live_scene_store(i);
        else
            live_black(i == 2 ? 9 : 10, 1);
        break;
    case V_EDIT:
        if (i < 2)
            do_undo(i);
        else if (i == 3) {
            put_s(put_s(t, "CLEAR "), PART_N[p]);
            ask(ACT_CLEAR_PART, p, t, "IN THIS PATTERN?");
        } else if (ui.clip_part < 0) {
            ui.clip_part = (int8_t)p;
            ui.clip_pat = seq.ppat[p];
            put_i(put_s(put_s(t, PART_N[p]), " PATTERN "), ui.clip_pat + 1);
            say("COPIED ", t);
        } else {
            const int from = ui.clip_part;
            ui.clip_part = -1;
            if ((from < NKIT) != (p < NKIT))
                warn("NOT THE SAME KIND", 0);
            else {
                const int rc = copy_part(seq.ppat[p], ui.clip_pat, from, p);
                mark_dirty();
                if (rc)
                    warn("MOTION FULL: NOT ALL PASTED", 0);
                else
                    say("PASTED", 0);
            }
        }
        break;
    case V_LINE:
        if (i < 2)
            line_new(i);
        else if (i == 2)
            do_undo(0);
        else
            set_part(PART_303A + !bidx());
        break;
    case V_SONG:
        if (i == 0) {
            if (!song()->len) {
                song_fill(0);
                mark_dirty();
                say("BAR ADDED", 0);
            } else if (song()->len < NSONG) {
                run_action(ACT_SONG_INS, 0);
                ui.song_sel++;                        /* (the bar after: the one to change) */
            } else
                warn("SONG FULL", 0);
        } else if (i == 1) {
            run_action(ACT_SONG_DEL, 0);
            if (ui.song_sel && ui.song_sel >= song()->len)
                ui.song_sel--;
        } else if (i == 2) {
            song_fill(ui.song_sel);
            song()->bar[ui.song_sel].mute ^= (uint8_t)(1u << p);
            mark_dirty();
        } else if (seq.playing) {
            seq.song_on ^= 1;
            say(seq.song_on ? "SONG PLAYS" : "PATTERNS PLAY", 0);
        } else
            transport_toggle();                       /* (on this screen PLAY plays the song) */
        break;
    case V_MIX:
        if (ORDER[i] == p)
            set_view(V_STRIP);
        else
            set_part(ORDER[i]);
        break;
    case V_STRIP: set_part(ORDER[i]); break;
    case V_WIRES: set_view(V_REV + i); break;
    case V_GLO:
        if (i > 1)
            setup_do();
        break;
    default: break;
    }
}

/* a press: what it did (KC_*) */
static int key_down(int k, int *arg)
{
    const int w = KEY_WHITE[k], bl = KEY_BLACK[k], wp = w >= 0 ? ui.pbank * 16 + w : -1;   /* wp: a white key's pattern */
    int i;
    if (perf_testing())
        return KC_NONE;
    ui.btn_used |= ui.btn;                            /* a button held with a key: its own tap is off */
    if (ui.overlay == O_ASK) {                        /* the right half: yes, the left: no */
        if (w >= 0)
            answer(w > 7);
        return KC_NONE;
    }
    if (ui.btn & (1u << B_GLO)) {                     /* GLO held: black keys 1-4 the skin, 5 LEVEL ONE's light; white ones the colour */
        ui.skins = 1;
        if (bl >= 0 && bl < NSKIN)
            skin_set(bl);
        else if (bl == NSKIN && skin_now() == SK_LV)
            proj.set.iface ^= 64;
        else if (w >= 0 && w <= HUE_P[skin_now()].max)
            skin_hue(w);
        else
            return KC_NONE;
        mark_dirty();
        return KC_NONE;
    }
    if (ui.view == V_PERF) {
        if (w > 7)
            run_action(ACT_PERF_TEST, 0);
        return KC_NONE;
    }
    if (ui.over == OV_REC) {                          /* REC held: how it records; a drum's key erases that drum */
        if (w >= 0)
            rec_quad(w >> 2);
        else if (is_drum() && bl < NDRUM && erase_ok()) {
            wipe_on(*arg = trk_of(ui.part, bl));
            return KC_ERASE;
        }
        return KC_NONE;
    }
    if (ui.btn & (1u << B_HOME)) {                    /* HOME held: a pattern, with a black key 1-4 down for that part alone */
        ui.over = OV_PAT;
        if (w < 0)
            return KC_NONE;
        i = black_held(NPARTS);
        if (ui.view == V_SONG) {                      /* on SONG: the bar's pattern, or that part's in it */
            char t[24];
            int p;
            song_fill(ui.song_sel);
            for (p = 0; p < NPARTS; p++)
                if (i < 0 || p == ORDER[i])
                    song()->bar[ui.song_sel].pat[p] = (uint8_t)wp;
            mark_dirty();
            put_i(put_s(put_i(put_s(t, "BAR "), ui.song_sel + 1), ": PATTERN "), wp + 1);
            ann_say(t, 0, ANN_NOW);                   /* (the screen shows it) */
            return KC_NONE;
        }
        if (i >= 0) {
            seq_chain(&seq, 0, 0);
            seq_cue_part(&seq, ORDER[i], wp);
            return KC_NONE;
        }
        if (!pattern_key(wp))
            return KC_NONE;
        *arg = wp;
        return KC_CHAIN;
    }
    if ((ui.btn & (1u << B_SAVE)) && !(step_rec() && is_303())) {   /* SAVE held: the pattern copied there */
        if (w < 0 || all_on(wp))
            return KC_NONE;
        if (all_empty())
            say("NOTHING TO COPY", 0);                /* (never over notes) */
        else if (pattern_used(&proj.pat[wp])) {
            char t[24];
            put_s(put_i(put_s(t, "COPY OVER "), wp + 1), "?");
            ask(ACT_COPY, wp, t, "IT HAS NOTES");
        } else
            run_action(ACT_COPY, wp);
        return KC_NONE;
    }
    if (ui.view == V_PUNCH) {
        *arg = live_down(bl >= 0 ? PUNCH_B[bl] : PUNCH_W[w]);
        return *arg >= 0 ? KC_FX : KC_NONE;
    }
    if (ui.view == V_MUTES) {
        if (w >= 0) {
            if (w & 2) {
                solo_key(*arg = ORDER[w >> 2], 1);
                return KC_SOLO;
            }
            live_mute(ORDER[w >> 2]);
            return KC_NONE;
        }
        if (bl >= NDRUM)
            return KC_NONE;
        dmute_end();
        if (ui.dsol) {
            solo_track(ui.lastdrum, bl);
            return KC_NONE;
        }
        ui.dm_key = (int8_t)bl;
        ui.dm_kit = ui.lastdrum;
        ui.dm_t = plat_ms();
        ui.dm_was = (uint8_t)track_muted(ui.dm_kit, bl);
        mute_track(ui.dm_kit, bl);
        *arg = bl;
        return KC_DMUTE;
    }
    if (arp_view()) {
        i = bidx();
        if (ui.view == V_ARP) {
            engine_arp(i, EA_DOWN, arp_note(k), (ui.btn >> B_ENV & 1u) != 0);
            *arg = i << 5 | k;
            return KC_ARP;
        }
        scale_key(bidx(), arp_note(k));
        if (arp[i].n || !key_sounds())                /* (what plays has the new scale at once) */
            return KC_NONE;
        engine_bass_on(i, arp_note(k), 0, 0);
        *arg = i;
        return KC_SCALE;
    }
    if (kbd_on() && (steps_view() || ((ui.btn & (1u << B_LFO)) && (ui.prev_view == V_STEPS || ui.prev_view == V_SOUND)))) {
        *arg = bass_kbd_down(k);                      /* REC: the keys play and write notes; FREE PLAY: play. (ENV held: */
        return KC_KBD;                                /* accented; LFO: sliding) */
    }
    if (bl >= 0) {
        if (!is_drum() || !(steps_view() || ui.view == V_EDIT))
            return live_key(bl, arg);
        drum_key(bl);
        return step_rec() ? KC_SDRUM : KC_NONE;
    }
    if (pads_on())
        return pad_down(w) ? KC_ROLL : KC_NONE;
    if (steps_view() && is_drum() && step_rec() && !(ui.btn & (1u << B_ENV))) {   /* step recording: the step to write next; one */
        const int s = ui.spage * 16 + w;              /* that is on can be held for its knobs */
        if (s >= rec_len())
            return KC_NONE;
        cursor_to(s);
        if (!sm_get(cur_pat()->drum[ui.part].hit[ui.sel[ui.part]], s) || !drum_step_down(w))
            return KC_NONE;
        ui.hold_used = 1;                             /* (a tap leaves it as it is) */
        *arg = s;
        return KC_DSTEP;
    }
    if (steps_view()) {
        if (is_drum() ? drum_step_down(w) : bass_step_down(w)) {
            *arg = is_drum() ? ui.hold_step : ui.held_step;
            return is_drum() ? KC_DSTEP : KC_BSTEP;
        }
        return KC_NONE;
    }
    if (ui.view == V_LIVE || ui.view == V_SPEC) {
        if (!pattern_key(wp))
            return KC_NONE;
        *arg = wp;
        return KC_CHAIN;
    }
    if (ui.view == V_SCENES && w < 8 && live.scene_ok[w >> 2]) {   /* over one that is kept: only held */
        live.scene_key = (uint8_t)((w >> 2) + 1);
        live.scene_t = plat_ms();
        say("HOLD: REPLACE ", w > 3 ? "B" : "A");
        return KC_SCENE;
    }
    quad(w >> 2);
    return KC_NONE;
}

static void rec_toggle(void)
{
    ui.rec = !ui.rec;
    if (ui.rec) {
        ui.wpos[ui.part] = 0;
        rec_fresh();
        if (step_rec())
            ui.spage = 0;
    }
    say(!ui.rec ? "RECORD OFF" : seq.playing || !steps_view() ? "RECORD ON" : "STEP RECORD", 0);
}
static void transport_toggle(void)
{
    if (seq.playing)
        seq_stop(&seq);
    else if (count_in.on)
        count_in.on = 0;
    else if (ui.rec && rs_get(RC_COUNT) && !seq.ext && ui.view != V_SONG && !seq_busy(&seq)) {
        rec_drop();
        count_in.on = 1;                              /* four clicks, then it plays (rec_tick) */
        count_in.beat = 0;
        count_in.stops = seq.stops;
        count_in.t0 = plat_ms();
    } else {
        seq.song_start = ui.song_sel < song()->len ? ui.song_sel : 0;
        seq_start(&seq);
    }
}

static int in_group(int b) { return (unsigned)(ui.view - GROUP[b].v) < GROUP[b].n; }
static void oct_down(int up)
{
    const int d = up ? 1 : -1;
    char t[20];
    ui.btn_used |= ui.btn;
    if (ui.over == OV_REC) {                          /* REC held: its other knobs */
        ui.rpage ^= 1;
    } else if (ui.over || (ui.btn & (1u << B_HOME | 1u << B_SAVE)) || ui.view == V_LIVE || ui.view == V_SPEC) {
        ui.pbank = (uint8_t)up;                       /* the patterns the white keys have */
        if (!ui.over)
            say(up ? "PATTERNS 17-32" : "PATTERNS 1-16", 0);
    } else if (ui.view == V_PUNCH) {
        live_down(up ? PF_SWINGKILL : PF_SHUFFLE);
    } else if (ui.view == V_MUTES) {
        ui.dsol = (uint8_t)up;
    } else if (kbd_on() && (ui.btn & (1u << B_LFO | 1u << B_ENV))) {   /* the 303's keyboard: LFO + OCT a tie, ENV + OCT a rest */
        bass_write(bidx(), 0, (ui.btn & (1u << B_LFO)) ? G_TIE : G_REST);
    } else if (kbd_on() && steps_view()) {
        ui.oct = (int8_t)(ui.oct + d);
        ui.oct = ui.oct < -2 ? -2 : ui.oct > 3 ? 3 : ui.oct;
        put_i(put_s(t, "OCTAVE "), ui.oct);
        say(t, 0);
    } else if (arp_view() && (arp_held() || (ui.btn & (1u << B_ENV)))) {   /* a key down: all that plays an octave on */
        const int o = ui.aoct + d;
        if (o >= -2 && o <= 3) {
            ui.aoct = (int8_t)o;
            engine_arp(bidx(), EA_OCT, 64 + 12 * d, 0);
        }
        put_i(put_s(t, "OCTAVE "), ui.aoct);
        say(t, 0);
    } else if (held_any_step() >= 0 && !is_drum()) {  /* a held 303 step: its note an octave up or down (SEL: its next knobs) */
        held_note_by(12 * d);
        show(PR(R_STEP, ST_NOTE, 0, 0), 0);
    } else if (ui.view == V_STEPS && !held_on()) {
        const int p = ui.spage + d;
        ui.spage = (uint8_t)(p < 0 ? 0 : p > NSTEPS / 16 - 1 ? NSTEPS / 16 - 1 : p);
        put_i(put_s(put_i(put_s(t, "STEPS "), ui.spage * 16 + 1), "-"), ui.spage * 16 + 16);
        ann_say(t, 0, ANN_NOW);                       /* (the header's lights show it) */
    } else {                                          /* the knobs' next four */
        held_show();
        *page_of(ui.view) = (uint8_t)((cur_page() + d + pg.n) % pg.n);
        ui.touched = -1;
    }
}

static void btn_down(int b)
{
    const uint32_t m = 1u << b;
    if (perf_testing()) {                             /* the test owns the transport: HOME or PLAY stop it */
        if ((b == B_HOME || b == B_PLAY) && perf.phase != 3)
            perf_test_abort();
        ui.btn_used |= m;
        return;
    }
    if (ui.overlay == O_ASK && b != B_PLAY) {         /* SEL: yes; any other button: no */
        ui.btn_used |= m;
        answer(b == B_SEL);
        return;
    }
    if (b != B_GLO && (ui.btn & (1u << B_GLO))) {     /* GLO held + a button: that button's card */
        ui.btn_used |= m | 1u << B_GLO;
        ui.help = (uint8_t)(b + 1);
        return;
    }
    switch (b) {
    case B_PLAY:
        if (ui.btn & (1u << B_HOME)) {               /* HOME + PLAY: redo */
            ui.btn_used |= 1u << B_HOME;
            do_undo(1);
        } else {
            if (ui.btn & (1u << B_REC)) {            /* REC + PLAY: live recording, whatever REC was */
                rec_held = 1;
                if (!ui.rec)
                    rec_toggle();
            }
            transport_toggle();
        }
        return;
    case B_REC:
        if (ui.btn & (1u << B_HOME)) {               /* HOME + REC: undo */
            ui.btn_used |= 1u << B_HOME;
            do_undo(0);
        } else if (ui.btn & (1u << B_SAVE)) {        /* SAVE + REC: clear this part (asks) */
            char t[24];
            ui.btn_used |= 1u << B_SAVE;
            put_s(put_s(t, "CLEAR "), PART_N[ui.part]);
            ask(ACT_CLEAR_PART, ui.part, t, "IN THIS PATTERN?");
        } else {
            rec_was = ui.rec;
            rec_held = 0;
            rec_toggle();                             /* (at once, for the timing; its hold puts it back) */
            return;
        }
        rec_held = 1;
        return;
    case B_OCTUP:
    case B_OCTDN: oct_down(b == B_OCTUP); return;
    default: break;
    }
    if (b == B_SEQ && (ui.btn & (1u << B_HOME))) {    /* HOME + SEQ: tap tempo (its release does nothing) */
        ui.btn_used |= m | 1u << B_HOME;
        tap_tempo();
        return;
    }
    if ((b == B_SEL && (ui.btn & (1u << B_HOME))) || (b == B_HOME && (ui.btn & (1u << B_SEL)))) {
        ui.btn_used |= 1u << B_HOME | 1u << B_SEL;    /* HOME + SEL, either first: everything back */
        live_all_back();
        return;
    }
    if (b == B_SEL && (ui.btn & (1u << B_SAVE))) {    /* SAVE + SEL: every solo off */
        ui.btn_used |= m | 1u << B_SAVE;
        solo_clear();
        return;
    }
    if (b == B_FX && ui.fx_stay) {                    /* PUNCH stayed under an effect's key: as if FX had never come up */
        ui.fx_stay = 0;
        ui.hb = (int8_t)b;
        ui.was = 0;
        ui.prev_view = ui.fx_back;
        return;
    }
    if (b == B_SEL && ui.over == OV_REC) {            /* REC + SEL: the whole part erased, while it is held */
        int i;
        ui.btn_used |= m;
        if (erase_ok())
            for (i = 0; i < (is_drum() ? NDRUM : 1); i++)
                wipe_on(trk_of(ui.part, i));
        return;
    }
    if (b == B_SEL && (ui.view == V_PUNCH || (ui.btn & (1u << B_FX)))) {   /* let go of all that stays on; nothing does: */
        ui.btn_used |= ui.btn | m;                                    /* LATCH, what is on stays (on PUNCH, where it shows) */
        if (live_loose()) {
            live_let_go();
            ui.latch = 0;                             /* (as it was before any of it) */
            ui.go_t = plat_ms() | 1u;
            return;
        }
        if (ui.view != V_PUNCH || (ui.go_t && plat_ms() - ui.go_t < 700u))
            return;                                   /* (a second press in the heat of it is no LATCH) */
        ui.latch ^= 1;
        if (ui.latch)
            live.latched |= live.on;
        say(ui.latch ? "PUNCH-INS STAY ON" : "PUNCH-INS: HOLD", 0);
        return;
    }
    if (b == B_SEL && arp_view()) {                   /* HOLD: the notes stay as the keys come up; off lets go */
        ui.btn_used |= m;
        arp_hold_key();
        return;
    }
    if (b == B_SEL && held_any_step() >= 0) {         /* a step held: its next four knobs */
        ui.btn_used |= m;
        held_show();
        *page_of(ui.view) = (uint8_t)((cur_page() + 1) % pg.n);
        ui.touched = -1;
        return;
    }
    if (b == B_SEL && step_rec()) {   /* step recording: a rest */
        ui.btn_used |= m;
        step_rest();
        return;
    }
    ui.hb = (int8_t)b;
    ui.was = (uint8_t)in_group(b);
    ui.prev_view = ui.view;
    if (b != B_HOME && b != B_SAVE && !ui.was)
        set_view(GROUP[b].v);                         /* at once: held, only for as long */
}
static void btn_up(int b)
{
    const int tap = plat_ms() - ui.down_t[b] < 350u && !(ui.btn_used >> b & 1u);
    if (b == B_OCTUP || b == B_OCTDN) {
        live_up(b == B_OCTUP ? PF_SWINGKILL : PF_SHUFFLE);
        return;
    }
    if (b == B_REC || b == B_SEL)
        wipe_off(-1);
    if (b == B_FX && ui.spring) {                     /* the filter turned with FX held */
        ui.spring = 0;
        filter_home();
    }
    if (ui.over == (b == B_HOME ? OV_PAT : b == B_SAVE ? OV_COPY : b == B_REC ? OV_REC : 255)) {   /* (also when another button came after it) */
        ui.over = OV_NONE;
        build_pages();
    }
    if (ui.hb != b)
        return;
    ui.hb = -1;
    if (b == B_SAVE) {
        if (tap)
            save_project();
    } else if (tap && ui.was)
        set_view(GROUP[b].v + (ui.view - GROUP[b].v + 1) % GROUP[b].n);
    else if (tap && b == B_HOME)
        set_view(V_LIVE);
    else if (!tap && !ui.was && b != B_HOME && ui.overlay == O_NONE && ui.view != V_PERF) {
        if (b == B_FX && ui.view == V_PUNCH && fx_keys()) {   /* a finger is on an effect: its screen and knobs stay */
            ui.fx_stay = 1;
            ui.fx_back = ui.prev_view;
            ui.fx_t = plat_ms();
        } else
            set_view(ui.prev_view);
    }
    build_pages();
}

/* what a button held on does: HOME the patterns, SAVE where to copy; any of them, unused, its help card */
static void hold_tick(uint32_t btn)
{
    const uint32_t now = plat_ms();
    int i;
    ui.lfo_keys = (btn >> B_LFO & 1u) && ui.view == V_MIX && ui.hb == B_LFO && now - ui.down_t[B_LFO] >= 200u && !ui.help &&
                  !(kbd_on() && (ui.prev_view == V_STEPS || ui.prev_view == V_SOUND));
    if (ui.skins && (!(btn >> B_GLO & 1u) || (int32_t)(ui.turn_t - ui.down_t[B_GLO]) > 0 || ui.overlay == O_ASK))
        ui.skins = 0;
    if (ui.help) {
        if (!(btn >> (ui.help - 1) & 1u) || ui.keys || (int32_t)(ui.turn_t - ui.down_t[ui.help - 1]) > 0 || ui.overlay == O_ASK)
            ui.help = 0;
        return;
    }
    if ((btn >> B_REC & 1u) && !rec_held && !ui.over && btn == 1u << B_REC && ui.overlay == O_NONE && !perf_testing() &&
        !ui.keys && now - ui.down_t[B_REC] >= 350u)
        rec_menu();                                   /* REC held: how it records */
    if (ui.hb < 0 || ui.overlay == O_ASK || perf_testing() || !(btn >> ui.hb & 1u))
        return;
    i = ui.hb;
    if (now - ui.down_t[i] >= 200u && !ui.over && held_any_step() < 0) {
        if (i == B_HOME)
            ui.over = OV_PAT;
        else if (i == B_SAVE && !(ui.btn_used >> B_SAVE & 1u) && !(step_rec() && is_303()))
            ui.over = OV_COPY;
        else if (i == B_GLO && !(ui.btn_used >> B_GLO & 1u)) {
            ui.skins = 1;
            ui.btn_used |= 1u << B_GLO;               /* its release only goes back */
        }
        if (ui.over)
            build_pages();
    }
    if (btn == 1u << i && i != B_FX && !ui.keys && !(ui.btn_used & btn) && now - ui.down_t[i] >= 700u) {
        ui.help = (uint8_t)(i + 1);
        ui.btn_used |= btn;                           /* its release only goes back */
    }
}

/* tap tempo (LIVE: black key 10; anywhere HOME + SEQ): from the third tap in a row, the tempo, from the last four
 * gaps; a pause of two seconds starts over. Playing, each of those taps also takes every part to the nearest
 * quarter (seq_sync), so the beat lands on the tap. One or two taps change nothing: a stray press, or
 * the first two of a count-in, leave the tempo and the beat alone. Acts on the press, for timing. */
#define TAP_MIN 3
#define TAP_RESET 2000u
#define TAP_N 5
static void tap_tempo(void)
{
    static uint32_t t[TAP_N];
    static uint8_t n;
    uint32_t now = plat_ms();
    int i;
    if (seq.ext) {
        warn("FOLLOWS MIDI CLOCK", 0);
        return;
    }
    if (n && now - t[n - 1] > TAP_RESET)
        n = 0;
    if (n == TAP_N) {
        for (i = 1; i < TAP_N; i++)
            t[i - 1] = t[i];
        n--;
    }
    t[n++] = now;
    show(PR(R_TEMPO, 0, 0, 0), 4);
    if (n < TAP_MIN)
        return;
    if (seq.playing)
        seq_sync(&seq);
    if (now > t[0]) {
        float bpm = 60000.0f * (float)(n - 1) / (float)(now - t[0]);
        bpm = bpm < 20.0f ? 20.0f : bpm > 275.0f ? 275.0f : bpm;
        seq.bpm = (float)(int)(bpm + 0.5f);
        mark_dirty();
    }
}

/* PRESETS: the next pattern. It sits beside the four knobs, so one stray click must never take the pattern away under
 * someone's hands: only HOME held follows it at once (all four parts). On LIVE and SPECTRUM it moves all four, on a
 * part's screens that part, and there the first click only says what it will do; a second one the same way, soon after,
 * does it.
 * On the others it moves nothing. */
#define PRESET_ARM 1500u
static uint32_t preset_t X0X_POOL;                     /* the last click that counted */
static int8_t preset_dir X0X_POOL;                     /* its way; 0 none */
static uint8_t preset_part X0X_POOL;
static void preset_turn(int32_t e)
{
    const int home = (ui.btn & (1u << B_HOME)) != 0, dir = e > 0 ? 1 : -1, own = !home && part_view();
    const int part = own ? ui.part : PART_909, c = seq_cue_of(&seq, part);
    const int from = c >= 0 ? c : seq.ppat[part];
    const uint8_t who = own ? (uint8_t)part : 255;
    int p = from + dir, i, used;
    char t[40], *q = t;
    p = p < 0 ? 0 : p >= NPAT ? NPAT - 1 : p;
    if (!home && !own && ui.view != V_LIVE && ui.view != V_SPEC) {
        say("HOLD HOME + PRESETS: PATTERN", 0);
        return;
    }
    if (!home) {
        const int32_t n = e < 0 ? -e : e;
        const int armed = preset_dir == dir && preset_part == who && plat_ms() - preset_t < PRESET_ARM;
        preset_t = plat_ms();
        preset_dir = (int8_t)dir;
        preset_part = who;
        if (!armed && n < 2) {
            q = put_s(put_s(put_s(q, "TURN ON: "), own ? PART_N[part] : "ALL"), " TO ");
            put_i(q, p + 1);
            say(t, 0);
            return;
        }
    }
    seq_chain(&seq, 0, 0);
    if (own) {
        used = part_used(&proj.pat[p], part);
        q = put_i(put_s(put_s(q, PART_N[part]), " PATTERN "), p + 1);
    } else {
        used = pattern_used(&proj.pat[p]);
        q = put_i(put_s(q, "PATTERN "), p + 1);
        for (i = 1; i < NPARTS; i++) {                 /* a part that was somewhere else: say where its notes are */
            const int ci = seq_cue_of(&seq, i), w = ci >= 0 ? ci : seq.ppat[i];
            if (w != from && w != p) {
                q = put_i(put_s(put_s(put_s(q, " ("), PART_N[i]), " WAS "), w + 1);
                q = put_s(q, ")");
                used = 1;                              /* (that counts for more than EMPTY; both don't fit) */
                break;
            }
        }
    }
    if (!used)
        put_s(q, " (EMPTY)");
    if (own)
        seq_cue_part(&seq, part, p);
    else
        seq_cue(&seq, p);
    if (!ui.over)
        say(t, 0);
    ui.pbank = (uint8_t)(p / 16);                     /* the white keys: the bank it is in */
}

/* SAVE + a knob: forget its motion; with none, back to its value at power-on */
static void knob_reset(pref_t r)
{
    const x0x_param_t *d = pref_desc(r);
    if (r.kind == R_LIVE && r.a == LV_ECHO) {
        echo_home();
        show(r, 5);
        return;
    }
    if (!d || motion_forget(r))
        return;
    cc_hand = 1;
    if (is_mst_drive(r)) {                            /* (its power-on state is off) */
        pref_set(PR(R_ENG, T_FX, 0, FX_DIST), 0);
        DIST_KEPT = 0;
    }
    pref_set(r, d->def);
    cc_hand = 0;
    motion_touch(r);
    show(r, 5);
}
/* SELECT: the filter. OFF is a notch: a turn stops there, and goes on after a rest */
#define NOTCH_MS 250u
static void filter_turn(int e)
{
    const int was = pref_get(FILTER) - FILTER_OFF;
    int now;
    if (!was && ui.notch_t && plat_ms() - ui.notch_t < NOTCH_MS) {
        ui.notch_t = plat_ms();                       /* (still the same turn) */
        return;
    }
    ui.notch_t = 0;
    turn_ref(FILTER, e, EN_SELECT);
    now = pref_get(FILTER) - FILTER_OFF;
    if (was && (!now || (was < 0) != (now < 0))) {
        if (now) {
            cc_hand = 1;
            pref_set(FILTER, FILTER_OFF);
            cc_hand = 0;
        }
        ui.notch_t = plat_ms() | 1u;
    }
    show(FILTER, 5);
}
static void bpm_turn(int e, int coarse)
{
    float bpm = seq.bpm + (coarse ? (float)accel(EN_SELECT, e, 200) : (float)e * 0.5f);
    seq.bpm = bpm < 20.0f ? 20.0f : bpm > 275.0f ? 275.0f : bpm;
    mark_dirty();
    show(PR(R_TEMPO, 0, 0, 0), 4);
}
static void setup_move(int d)
{
    const int s = ui.list_sel + d;
    ui.list_sel = (uint8_t)(s < 0 ? 0 : s >= NSETUP ? NSETUP - 1 : s);
}

static void knob_turn(int i, int e)
{
    pref_t r;
    if (setup_on() && !ui.over) {                     /* KNOB 1 the line, KNOB 4 its value */
        if (i == 0)
            setup_move(e > 0 ? 1 : -1);
        else if (i == 3)
            turn_ref(SETUP[ui.list_sel], e, EN_K1 + 3);
        return;
    }
    if ((ui.btn & (1u << B_HOME)) && !ui.over && held_any_step() < 0) {   /* HOME held: LIVE's knobs, from the first click */
        ui.over = OV_PAT;
        build_pages();
    }
    held_show();
    r = pg.r[cur_page()][i];
    ui.msg_until = 0;
    if (r.kind == R_NONE)
        return;
    if (r.kind == R_STEP)
        step_turn(r.a, e, EN_K1 + i);
    else if (lock_step() >= 0)
        lock_turn(r, e, EN_K1 + i);
    else if (ui.btn & (1u << B_SAVE)) {
        ui.btn_used |= 1u << B_SAVE;
        knob_reset(r);
        return;
    } else
        turn_ref(r, e, EN_K1 + i);
    build_pages();                                    /* (another model: its own knobs) */
    if (ui.msg_until && ui.overlay == O_NONE && (r.kind == R_STEP || lock_step() >= 0))
        return;                                       /* (it could not: said) */
    if (ui.view != V_SONG || i > 1)
        show(pg.r[cur_page()][i].kind == r.kind ? r : pg.r[cur_page()][i], i);
}

static void input(void)
{
    uint32_t btn = plat_buttons(), keys = plat_keys(), ch, i;
    int e;
    rp_held(&btn, &keys);
    cc_in_drain();                                     /* MIDI in's CCs: as their knobs (midicc.c) */
    engine_arp_bypass(ui.rec && !seq.playing);
    note_in_drain();                                   /* MIDI in's notes: recorded (REC) */
    rec_tick();                                        /* the count-in; what waits for its step; erasing */
    kbd_rec_tick();                                    /* live recording: a held 303 note's ties */
    if (ui.msg_until && (int32_t)(ui.msg_until - plat_ms()) <= 0)
        ui.msg_until = 0;
    ch = btn ^ ui.btn;
    if (btn || keys || btn != ui.btn || keys != ui.keys)
        ui.act_t = plat_ms();                         /* held or changed: being played */
    for (i = 0; i < NB; i++) {
        const uint32_t m = 1u << i;
        if (!(ch & m))
            continue;
        if (btn & m) {
            ui.btn_used &= ~m;
            ui.down_t[i] = plat_ms();
            btn_down((int)i);
            ui.btn |= m;
        } else {
            btn_up((int)i);
            ui.btn &= ~m;
        }
    }
    ch = keys ^ ui.keys;
    ui.keys = keys;
    hold_tick(btn);
    for (i = 0; i < NKEYS; i++)
        if (ch & (1u << i))
            key_event((int)i, (keys >> i) & 1u);
    if (held_any_step() >= 0 && plat_ms() - ui.step_t >= 220u)
        held_show();                                  /* the step held on: it is on the screen */
    build_pages();
    if (!seq.playing && !seq.req_start)                /* PLAY plays what is on screen: the song on SONG, */
        seq.song_on = ui.view == V_SONG;               /* else the patterns; playing, it keeps going */
    seq.song_rec = (uint8_t)(seq.song_on && ui.rec);  /* the song + REC: the song is being written */
    if (ui.overlay == O_ASK || perf_testing()) {      /* a question, the test: the knobs wait */
        for (i = 0; i < NE; i++)
            enc((int)i);
        return;
    }
    if (lock_heard && lock_step() < 0)
        lock_release();                               /* (the screen or the part changed under the step) */
    dmute_tick();
    fx_tick();
    live_tick();
    for (i = 0; i < NE; i++) {
        if ((e = enc((int)i)) == 0)
            continue;
        if (!(ui.btn & (1u << B_SAVE)))
            ui.btn_used |= ui.btn;                    /* a button held with a turn: its own tap is off */
        if (i >= EN_K1 && i < EN_K1 + 4u) {
            knob_turn((int)i - EN_K1, e);
        } else if (i == EN_SELECT) {                  /* SELECT: the filter; SETUP: the line; a held step: its chance */
            if (ui.btn & (1u << B_HOME))
                bpm_turn(e, 1);
            else if (held_any_step() >= 0) {
                step_turn(ST_COND, e, EN_SELECT);
                show(PR(R_STEP, ST_COND, 0, 0), 4);
            } else if (setup_on())
                setup_move(e > 0 ? 1 : -1);
            else if (ui.btn & (1u << B_SAVE)) {
                ui.btn_used |= 1u << B_SAVE;
                knob_reset(FILTER);
            } else {
                filter_turn(e);
                ui.spring |= (uint8_t)(ui.btn >> B_FX & 1u);
            }
        } else if (i == EN_ALGO) {                    /* ALGORITHM: the part; a held step: its micro-timing */
            if (ui.btn & (1u << B_HOME)) {            /* HOME held: the swing, beside the tempo */
                turn_ref(PR(R_SWING, 0, 0, 0), e, EN_ALGO);
                show(PR(R_SWING, 0, 0, 0), 4);
            } else if (held_any_step() >= 0) {
                step_turn(ST_MICRO, e, EN_ALGO);
                show(PR(R_STEP, ST_MICRO, 0, 0), 4);
            } else if (setup_on())
                turn_ref(SETUP[ui.list_sel], e, EN_ALGO);
            else if (ui.view == V_PUNCH)
                live_target(e);
            else {
                int p = pref_get(PR(R_PART, 0, 0, 0)) + (e > 0 ? 1 : -1);
                set_part(ORDER[p < 0 ? 0 : p >= NPARTS ? NPARTS - 1 : p]);
            }
        } else if (i == EN_PRESET) {
            if (held_any_step() >= 0)
                cond_kind(e);
            else
                preset_turn(e);
        }
    }
}

/* ================================================================== drawing === */
static uint8_t spl_on;                         /* the boot splash has the whole canvas (splash.c) */
#include "walnut_px.c"
#include "walnut.c"
#include "pixel.c"
/* ===================================================================== LEDs === */
/* The drums' hits, for their keys: a drum struck lights its key for HIT_MS. What is struck shows in eng_hit, which the engine
 * sets and this lets fall (fall: once a frame, as the part meters do); what this leaves there is odd and lower than the hit
 * was, so the next one is seen also if it is as hard. Looked at between the frames too: a busy screen takes longer than a step. */
#define HIT_MS 50u
static void leds(void);
static struct {
    uint32_t on;                                      /* lit now, bit kit * NDRUM + drum */
    uint8_t was[NKIT * NDRUM], t[NKIT * NDRUM];       /* eng_hit as left here; when struck, in 4 ms */
} hits X0X_NOINIT;                                    /* (ui_init clears it) */
static void hits_look(int fall)
{
    const uint8_t now = (uint8_t)(plat_ms() >> 2);
    const uint32_t had = hits.on;
    int i;
    for (i = 0; i < NKIT * NDRUM; i++) {
        volatile uint8_t *const h = &eng_hit[0][0] + i;
        int x = *h;
        const int new = x != hits.was[i];
        if (new) {
            hits.on |= 1u << i;
            hits.t[i] = now;
        } else if ((uint8_t)(now - hits.t[i]) > HIT_MS / 4u)
            hits.on &= ~(1u << i);
        if (new || (fall && x)) {
            x -= (fall ? x >> 3 : 0) + 1;
            *h = hits.was[i] = (uint8_t)(x > 1 ? (x - 1) | 1 : 0);
        }
    }
    if (hits.on != had && seq.playing)
        leds();
}
/* a drum's black key where they choose the drum: 0 dark, 1 dim, 2 bright. Stopped: the chosen one bright, the others with hits
 * dim. Playing: each bright as it is heard, the chosen one dim between its hits. Muted: dark, the chosen one blinks */
static int drum_light(int p, int i, int blink)
{
    const int mu = track_silent(p, i), play = seq.playing;
    if (!mu && play && (hits.on >> (p * NDRUM + i) & 1u))
        return 2;
    if (i == ui.sel[p])
        return mu && !blink ? 0 : play ? 1 : 2;
    return !mu && !play && sm_any(cur_pat()->drum[p].hit[i]);
}
static __attribute__((noinline)) void key_light(uint32_t *kd, int key, int bright) { kd[bright != 0] |= 1u << key; }
static __attribute__((noinline)) void drum_lights(uint32_t *kd, int blink)
{
    int i, v;
    for (i = 0; i < NDRUM && i < 11; i++)
        if ((v = drum_light(ui.part, i, blink)) != 0)
            key_light(kd, BLACK_KEY[i], v > 1);
}
static void leds(void)
{
    static uint32_t used_at;                          /* the bank's patterns with notes, looked through once a frame (this runs twice) */
    static uint16_t used;
    uint32_t b = 0, kd[2] = {0, 0}, i;                /* the buttons; the keys that are dim, bright */
    const int blink = (ui.frame & 8u) != 0, p = ui.part;
#define W(n, v) key_light(kd, WHITE_KEY[n], v)
#define B(n, v) key_light(kd, BLACK_KEY[n], v)
    if (count_in.on ? blink : seq.playing && eng_step[TRK_DRUM] % 4 == 0)
        b |= 1u << B_PLAY;
    if (ui.rec)
        b |= 1u << B_REC;
    for (i = 0; i < NB; i++)
        if (in_group((int)i) || ui.hb == (int)i)
            b |= 1u << i;
    if (seq.solo && blink)                            /* blinking: a solo is on */
        b |= 1u << B_SEL;
    if (live.latched || filter_on() || live.echo_on)                  /* blinking: something stays on, FX + SEL lets go of it */
        b = blink ? b | 1u << B_FX : b & ~(1u << B_FX);
    if (ui.view == V_STEPS ? ui.spage : ui.over == OV_REC ? ui.rpage : ui.over || ui.view <= V_SPEC ? ui.pbank : ui.view == V_MUTES && ui.dsol)
        b |= 1u << B_OCTUP;
    if (ui.dirty && blink && ui.view == V_GLO)
        b |= 1u << B_SAVE;
    if (!proj.set.keyled) {
        /* (LIGHTS OFF: only the keys pressed) */
    } else if (ui.overlay == O_ASK) {
        for (i = 0; i < 16; i++)
            W(i, i > 7 && blink);
    } else if (ui.skins) {
        for (i = 0; i <= (uint32_t)HUE_P[skin_now()].max; i++)
            W(i, (int)i == hue_now());
        for (i = 0; i < NSKIN + (skin_now() == SK_LV); i++)
            B(i, (int)i == skin_now() || (i == NSKIN && (proj.set.iface & 64)));
    } else if (ui.over == OV_REC) {                   /* REC held: the modes, QUANTIZE; the drums, to erase */
        for (i = 0; i < 16; i++)
            W(i, i < 12u ? (int)(i >> 2) == rs_get(RC_MODE) : rs_get(RC_QUANT));
        for (i = 0; is_drum() && i < NDRUM && i < 11u; i++)
            B(i, sm_any(cur_pat()->drum[p].hit[i]));
    } else if (pads_on()) {                           /* the white keys: how hard, or how many hits */
        for (i = 0; i < 16; i++)
            if (pads_on() == 1 || (i & 7) < 6)
                W(i, 0);
        drum_lights(kd, blink);
    } else {
        const int own = steps_view() || ui.view == V_EDIT, pats = ui.over || ui.view == V_LIVE || ui.view == V_SPEC;
        if (pats && used_at != (ui.frame << 1 | 1u) + ((uint32_t)ui.pbank << 24)) {
            used_at = (ui.frame << 1 | 1u) + ((uint32_t)ui.pbank << 24);
            for (used = 0, i = 0; i < 16; i++)
                used |= (uint16_t)(pattern_used(&proj.pat[ui.pbank * 16 + (int)i]) << i);
        }
        if (pats)                                     /* the patterns: with notes dim, the one playing, the next one blinks */
            for (i = 0; i < 16; i++) {
                const int n = ui.pbank * 16 + (int)i;
                if (seq_cue_of(&seq, p) == n) {
                    if (blink)
                        W(i, 1);
                } else if (seq.ppat[p] == n)
                    W(i, 1);
                else if (used >> i & 1u)
                    W(i, 0);
            }
        if (ui.over)
            for (i = 0; i < NPARTS; i++)
                B(i, ui.keys >> BLACK_KEY[i] & 1u);
        else if (ui.view == V_PUNCH) {
            for (i = 0; i < 16; i++)
                W(i, (live.on >> PUNCH_W[i] & 1u) && (blink || !(live.latched >> PUNCH_W[i] & 1u)));   /* (left on: blinks) */
            for (i = 0; i < 11; i++)
                B(i, (live.on >> PUNCH_B[i] & 1u) && (blink || !(live.latched >> PUNCH_B[i] & 1u)));
        } else if (ui.view == V_MUTES) {
            for (i = 0; i < NDRUM && i < 11u; i++)
                B(i, !track_silent(ui.lastdrum, (int)i));
            for (i = 0; i < 16; i++)
                W(i, i & 2 ? part_soloed(ORDER[i >> 2]) : !part_muted(ORDER[i >> 2]));
        } else if (arp_view()) {                      /* the scale: its notes dim, its root (SCALE: all of them) bright; */
            const uint8_t *s = arp_vals(bidx());      /* ARP: what it plays now */
            const int m = scale_mask(arp_get(s, A_SCALE)), on = arp[bidx()].sounding - 1;
            for (i = 0; i < NKEYS; i++) {
                const int n = arp_note((int)i), g = (n + 12 - arp_get(s, A_ROOT)) % 12;
                if (n == on || (m >> g & 1 && (ui.view == V_SCALE ? g || blink : !g && on < 0)))
                    kd[1] |= 1u << i;
                else if (m >> g & 1)
                    kd[0] |= 1u << i;
            }
        } else if (kbd_on() && steps_view()) {        /* the keyboard: its Cs dim, to find your place */
            for (i = 0; i < NKEYS; i++)
                if (i % 12u == 7u)                    /* F3 = 0: C4 = 7, C5 = 19 */
                    kd[0] |= 1u << i;
        } else {
            if (is_drum() && own)
                drum_lights(kd, blink);
            else if (ui.view != V_PERF) {             /* mutes, FILL, solos, the beat, QUANTISE */
                for (i = 0; i < NPARTS; i++) {
                    if ((engine_unmuting() && part_muted(ORDER[i])) || (live.mute_pending && ((live.mute_pend ^ seq.mute) & MUTE_MASK[ORDER[i]]))) {
                        if (blink)
                            B(i, 1);
                    } else
                        B(i, !part_muted(ORDER[i]));
                    B(5 + i, part_soloed(ORDER[i]));
                }
                B(4, eng_fill);
                B(9, seq.playing && eng_step[TRK_DRUM] % 4 == 0);
                B(10, live.quantise);
            }
            if (steps_view()) {
                const int env = (ui.btn & (1u << B_ENV)) != 0, dr = is_drum();
                const uint8_t *al = dr && !env ? acc_lane(p, ui.sel[p]) : 0;
                const int ph = is_drum() ? engine_drum_step(p, ui.sel[p]) : eng_step[TRK_BASS0 + bidx()];
                for (i = 0; i < 16; i++) {            /* the steps, as a 909's: on dim, accented bright (a
                                                       * 303's ties dim), the one playing bright, dark if it is accented.
                                                       * ENV held: the accents alone, bright */
                    const int s = step_of((int)i), in = s < steps_len();
                    int on, acc;
                    if (dr) {
                        on = in && sm_get(env ? cur_pat()->drum[p].accent : cur_pat()->drum[p].hit[ui.sel[p]], s);
                        acc = on && (env || acc_of(al, ui.sel[p], s));
                    } else {
                        const bstep_t *st = &cur_pat()->bass[bidx()].step[s];
                        const int g = in ? bstep_gate(st) : G_REST;
                        acc = g == G_NOTE && (st->flags & BS_ACCENT);
                        on = env ? acc || g == G_TIE : g != G_REST;
                    }
                    if (step_rec() && s == cursor()) {   /* step recording: the step to write blinks */
                        on = blink;
                        acc = 1;
                    }
                    if (seq.playing && s == ph) {
                        on = !acc;
                        acc = on;
                    }
                    if (on)
                        W(i, acc);
                }
            } else if (ui.view == V_GLO || ui.view == V_PERF) {
                for (i = 8; i < 16; i++)
                    if (ui.view == V_PERF || SETUP[ui.list_sel].kind == R_ACT)
                        W(i, 1);
            } else if (ui.view == V_MIX || ui.view == V_STRIP) {
                for (i = 0; i < 16; i++)
                    W(i, ORDER[i >> 2] == p);
            } else if (ui.view == V_SCENES || ui.view == V_LINE || ui.view == V_SONG || ui.view == V_EDIT || ui.view == V_WIRES)
                for (i = 0; i < 16; i++)
                    W(i, 0);
        }
    }
#undef W
#undef B
    kd[1] |= ui.keys;
    plat_keys_dim(kd[0] & ~kd[1]);
    plat_glow(proj.set.keyled == 1);
    plat_play_red(ui.rec);                           /* PLAY green; red while recording */
    plat_leds(b, kd[1]);
}

/* ============================================================ screen reader === */
/* The screen as text for a screen reader on the computer (announce.c; web/reader): a screen or a page
 * once it settles, with its knobs; a knob's value as it turns; what a button did (say); the help cards;
 * questions; a list's rows; steps put on and off; play and stop. WHERE (the reader asks, or it has just
 * started listening) is everything on the screen. Nothing is built while no reader listens. */
static struct {
    uint32_t ctx;                      /* the screen, hashed: a change is said */
    char knob[ANN_MAX + 1];            /* the readout said last */
    int16_t list_sel, list_v;
    int8_t playing, pat;
    uint8_t started;
} sp X0X_POOL;
static char sp_buf[ANN_MAX + 1] X0X_POOL;
static uint32_t sp_n;

static void sp_cat(const char *s)
{
    while (*s && sp_n < ANN_MAX)
        sp_buf[sp_n++] = *s++;
    sp_buf[sp_n] = 0;
}
static void sp_int(int v)
{
    char b[12];
    put_i(b, v);
    sp_cat(b);
}
static void sp_value(pref_t r)                        /* "64", "-6 DB", "OFF" */
{
    char num[16], unit[8];
    pref_value(r, num, unit);
    sp_cat(num);
    if (unit[0]) {
        sp_cat(" ");
        sp_cat(unit);
    }
}
static void sp_row(pref_t r)                          /* SETUP's line or a knob: "DECAY 64" */
{
    if (r.kind == R_NONE)
        return;
    sp_cat(caps_of(pref_name(r)));
    if (r.kind == R_ACT)
        return;
    sp_cat(" ");
    sp_value(r);
}

/* where we are: the screen, the knobs' owner, the four knobs */
static void sp_screen(void)
{
    int i;
    const int pgi = cur_page();
    if (held_on()) {
        sp_cat(PART_N[ui.part]);
        sp_cat(" STEP ");
        sp_int(held_any_step() + 1);
    } else {
        if (part_view() || ui.view == V_STRIP || ui.view == V_WIRES) {
            sp_cat(PART_N[ui.view >= V_ARP && ui.view <= V_LINE ? PART_303A + bidx() : ui.part]);
            sp_cat(" ");
        }
        sp_cat(VIEW_N[ui.view]);
        if (kbd_on() && steps_view())
            sp_cat(ui.rec ? " KEYS" : " FREE PLAY");
        if (is_drum() && (steps_view() || ui.view == V_EDIT)) {
            sp_cat(". ");
            sp_cat(engine_voice_name(ui.part == PART_909 ? T_909 : T_808, ui.sel[ui.part]));
        }
    }
    if (pg.title[pgi][0]) {
        sp_cat(". ");
        sp_cat(pg.title[pgi]);
    }
    for (i = 0; i < 4; i++)
        if (pg.r[pgi][i].kind != R_NONE) {
            sp_cat(i ? ", " : ": ");
            sp_row(pg.r[pgi][i]);
        }
}

/* the steps the white keys show, on: "STEPS 1-16 ON: 1 5 9 13" */
static void sp_steps(void)
{
    int c, any = 0, len = steps_len();
    if (!steps_view() || (!is_drum() && !is_303()))
        return;
    sp_cat(". STEPS ");
    sp_int(ui.spage * 16 + 1);
    sp_cat("-");
    sp_int(ui.spage * 16 + 16);
    sp_cat(" ON:");
    for (c = 0; c < 16; c++) {
        int s = step_of(c), on;
        if (s >= len)
            break;
        on = is_drum() ? sm_get(cur_pat()->drum[ui.part].hit[ui.sel[ui.part]], s)
                       : bstep_gate(&cur_pat()->bass[bidx()].step[s]) != G_REST;
        if (on) {
            sp_cat(" ");
            sp_int(s + 1);
            any = 1;
        }
    }
    if (!any)
        sp_cat(" NONE");
}

/* SETUP's line with where it is: "CC OUT KNOBS, 7 OF 25" */
static void sp_list_row(void)
{
    const pref_t r = SETUP[ui.list_sel];
    sp_row(r);
    if (r.kind == R_ACT)
        sp_cat(", ACTION");
    sp_cat(", ");
    sp_int(ui.list_sel + 1);
    sp_cat(" OF ");
    sp_int(NSETUP);
}

/* what is in front: a help card, a question, the patterns, SETUP, or the screen */
static void sp_front(int all)
{
    sp_n = 0;
    sp_buf[0] = 0;
    if (ui.help) {
        int k;
        sp_cat(BTN_LABEL[ui.help - 1]);
        sp_cat(" BUTTON: ");
        sp_cat(HELP[ui.help - 1][0]);
        for (k = 1; k < 5; k++)
            if (HELP[ui.help - 1][k]) {
                static const char *const WHO[5] = {"", ". BLACK KEYS: ", ". WHITE KEYS: ", ". KNOBS: ", ". AGAIN: "};
                sp_cat(WHO[k]);
                sp_cat(HELP[ui.help - 1][k]);
            }
    } else if (ui.overlay == O_ASK) {
        sp_cat(ui.ask_q[0]);
        if (ui.ask_q[1][0]) {
            sp_cat(" ");
            sp_cat(ui.ask_q[1]);
        }
        if (ui.ask_act != ACT_NONE)
            sp_cat(". WHITE KEYS 9-16: YES. 1-8: NO");
    } else if (ui.skins) {
        sp_cat("SKIN: ");
        sp_cat(SKIN_N[skin_now()]);
        sp_cat(". COLOUR: ");
        sp_cat(HUE_P[skin_now()].names[hue_now()]);
        sp_cat(". BLACK KEYS 1-4: SKIN. WHITE KEYS: COLOUR");
    } else if (ui.over == OV_REC) {
        sp_cat("RECORD. WHITE KEYS: NORMAL, OVERDUB, ADD, QUANTIZE. BLACK KEYS: ERASE. ");
        sp_screen();
    } else if (ui.over) {
        sp_cat(ui.over == OV_COPY ? "COPY TO: PATTERNS " : "PATTERNS ");
        sp_int(ui.pbank * 16 + 1);
        sp_cat("-");
        sp_int(ui.pbank * 16 + 16);
    } else if (setup_on()) {
        sp_cat("SETUP. ");
        sp_list_row();
    } else {
        sp_screen();
        if (all)
            sp_steps();
    }
}

/* the readout as said ("STEP 5 BD  TUNE 37"); empty when there is none */
static void sp_readout(void)
{
    sp_n = 0;
    sp_buf[0] = 0;
    if (!showing() || ui.overlay != O_NONE)
        return;
    if (held_any_step() >= 0) {
        sp_cat("STEP ");
        sp_int(held_any_step() + 1);
        sp_cat(" ");
    }
    sp_row(ui.show);
}

static uint32_t sp_ctx_sig(void)
{
    uint32_t h = 2166136261u;
#define MIXIN(v) (h = (h ^ (uint32_t)(v)) * 16777619u)
    MIXIN(ui.view);
    MIXIN(ui.part);
    MIXIN(cur_page());
    MIXIN(ui.overlay);
    MIXIN(ui.help);
    MIXIN(ui.sel[ui.part]);
    MIXIN(kbd_on());
    MIXIN(ui.over);
    MIXIN(ui.skins ? proj.set.iface << 8 | hue_now() << 1 | 1 : 0);
    MIXIN(ui.pbank);
    MIXIN(held_on() ? held_any_step() + 1 : 0);
    MIXIN(ui.overlay == O_ASK ? ui.ask_act : 0);
#undef MIXIN
    return h;
}

/* a step a key just put on or took off: "STEP 5 ON", "STEP 5 ON C3", "STEP 5 ACCENT". accent: 1 the machine's or the
 * 303's turned, 2 this step's put on */
static void sp_step(int s, int accent)
{
    char t[32], *q;
    if (!ann_on())
        return;
    q = put_i(put_s(t, "STEP "), s + 1);
    if (accent == 2)
        put_s(q, " ACCENT");
    else if (is_drum()) {
        const dpart_t *d = &cur_pat()->drum[ui.part];
        if (accent)
            put_s(q, sm_get(d->accent, s) ? " ACCENT" : " NO ACCENT");
        else
            put_s(q, sm_get(d->hit[ui.sel[ui.part]], s) ? " ON" : " OFF");
    } else if (is_303()) {
        const bpart_t *bp = &cur_pat()->bass[bidx()];
        if (accent)
            put_s(q, (bp->step[s].flags & BS_ACCENT) ? " ACCENT" : " NO ACCENT");
        else if (bstep_gate(&bp->step[s]) == G_REST)
            put_s(q, " OFF");
        else
            put_note(put_s(q, " ON "), held_note_of(bp, s) + bp->transpose - 24);
    }
    ann_say(t, 0, ANN_NOW);
}

static int strcmp_s(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a != *b;
}

static void speak(void)
{
    uint32_t now = plat_ms(), c;
    int where = ann_where();
    if (!ann_on()) {
        sp.started = 0;
        return;
    }
    if (!sp.started || where) {                       /* everything on the screen */
        sp.started = 1;
        sp.ctx = sp_ctx_sig();
        sp_readout();
        put_s(sp.knob, sp_buf);
        sp.list_sel = ui.list_sel;
        sp.playing = (int8_t)seq.playing;
        sp.pat = (int8_t)seq.ppat[part_view() ? ui.part : PART_909];
        sp_front(1);
        ann_say(sp_buf, 0, ANN_NOW);
        return;
    }
    if (seq.playing != sp.playing) {
        sp.playing = (int8_t)seq.playing;
        ann_say(seq.playing ? "PLAY" : "STOP", 0, ANN_NOW);
    }
    {
        int pat = seq.ppat[part_view() ? ui.part : PART_909];
        if (pat != sp.pat) {
            char t[8];
            sp.pat = (int8_t)pat;
            put_i(put_s(t, "P"), pat + 1);
            ann_later(t, 0, 150u, now);
        }
    }
    c = sp_ctx_sig();
    if (c != sp.ctx) {                                /* a new screen, page, card or list: said when it settles */
        sp.ctx = c;
        sp_readout();                                 /* (a readout left from the page before is not news) */
        put_s(sp.knob, sp_buf);
        sp.list_sel = ui.list_sel;
        sp.list_v = setup_on() ? (int16_t)pref_get(SETUP[ui.list_sel]) : 0;
        sp_front(0);
        ann_later(sp_buf, ANN_NOW, 200u, now);
        return;
    }
    if (setup_on()) { /* a row moved to, or its value changed */
        pref_t r = SETUP[ui.list_sel];
        int v = r.kind == R_ACT ? 0 : pref_shown(r);
        if (ui.list_sel != sp.list_sel || v != sp.list_v) {
            sp.list_sel = ui.list_sel;
            sp.list_v = (int16_t)v;
            sp_n = 0;
            sp_list_row();
            ann_later(sp_buf, ANN_NOW, 120u, now);
        }
        return;
    }
    sp_readout();                                     /* a knob turning */
    if (sp_n && strcmp_s(sp_buf, sp.knob))
        ann_later(sp_buf, ANN_NOW, 120u, now);
    put_s(sp.knob, sp_buf);
}


#ifdef X0X_HOST
/* every screen, page, list row, value name and help card as a screen reader gets them (the "speakdump" command):
 * KIND <tab> the text sent (fm1-reader/tools/audit.mjs puts it in words with web/words/ and checks it) */
static void sp_print(const char *kind, const char *t) { printf("%s\t%s\n", kind, t); }
static void speak_dump(void)
{
    static const uint8_t views[] = {V_STEPS, V_SOUND, V_EDIT, V_STRIP, V_WIRES, V_LINE, V_ARP, V_SCALE, V_LIVE, V_SPEC, V_SONG, V_PUNCH, V_REV, V_DLY,
                                    V_SLOTC, V_SLOTD, V_MUTES, V_SCENES, V_MIX, V_MASTER, V_PERF};
    ui_t keep = ui;
    int v, p, q, i, b, x, held;
    for (v = 0; v < (int)sizeof views; v++)
        for (p = 0; p < NPARTS; p++)
            for (held = 0; held < (v < 2 ? 2 : 1); held++) {
                ui.view = views[v];
                ui.part = (uint8_t)p;
                ui.overlay = O_NONE;
                ui.over = ui.help = 0;
                if ((ui.view >= V_ARP && ui.view <= V_LINE && !is_303()) || (v > 7 && p))
                    continue;
                ui.hold_step = ui.held_step = (int8_t)(held ? 4 : -1);
                ui.stepshow = (uint8_t)held;
                build_pages();
                for (q = 0; q < pg.n; q++) {
                    *page_of(ui.view) = (uint8_t)q;
                    sp_front(1);
                    sp_print("SCREEN", sp_buf);
                    for (i = 0; i < 4; i++) {
                        const pref_t r = pg.r[q][i];
                        const x0x_param_t *d = pref_desc(r);
                        if (r.kind == R_NONE)
                            continue;
                        show(r, i);
                        sp_readout();
                        sp_print("KNOB", sp_buf);
                        ui.touched = -1;
                        if (d && (d->names || r.kind == R_STEP))
                            for (x = 0; x <= d->max; x++) {
                                char num[28], unit[8];
                                pref_value_of(r, x, num, unit);
                                put_s(put_s(put_s(put_s(put_s(sp_buf, caps_of(pref_name(r))), " "), num), " "), unit);
                                sp_print("VALUE", sp_buf);
                            }
                    }
                }
                *page_of(ui.view) = 0;
            }
    ui.hold_step = ui.held_step = -1;
    ui.stepshow = 0;
    for (b = 0; b < NB; b++) {
        ui.help = (uint8_t)(b + 1);
        sp_front(0);
        sp_print("HELP", sp_buf);
    }
    ui.help = 0;
    for (ui.over = OV_PAT; ui.over <= OV_REC; ui.over++) {
        build_pages();
        sp_front(0);
        sp_print("SCREEN", sp_buf);
    }
    ui.over = 0;
    ui.view = V_GLO;
    build_pages();
    for (i = 0; i < NSETUP; i++) {
        const x0x_param_t *d = pref_desc(SETUP[i]);
        ui.list_sel = (uint8_t)i;
        sp_front(0);
        sp_print("ROW", sp_buf);
        if (d && d->names && SETUP[i].kind != R_ACT)
            for (x = 0; x <= d->max; x++) {
                char num[28], unit[8];
                pref_value_of(SETUP[i], x, num, unit);
                put_s(put_s(put_s(put_s(put_s(sp_buf, caps_of(pref_name(SETUP[i]))), " "), num), " "), unit);
                sp_print("VALUE", sp_buf);
            }
    }
    ui = keep;
    build_pages();
}
#endif

#include "midicc.c"

#include "splash.c"

static uint8_t draw_at;
void ui_init(void)
{
    int i;
    for (i = 0; i < NKEYS; i++) {
        if (KEY_WHITE[i] >= 0)
            WHITE_KEY[KEY_WHITE[i]] = (uint8_t)i;
        if (KEY_BLACK[i] >= 0)
            BLACK_KEY[KEY_BLACK[i]] = (uint8_t)i;
    }
    for (i = 0; i < (int)sizeof hits; i++)
        ((uint8_t *)&hits)[i] = 0;
    skin_load();
    if (project_skin_apart())
        mark_dirty();
    ui.aoct = -1;                                     /* (its keys: F2 on) */
    live_init();
    ui.view = ui.prev_view = V_LIVE;
    ui.part = PART_909;
    ui.over = ui.stepshow = 0;
    ui.hpage[0][1] = 2;                             /* a step held on SOUND: the knobs on the screen, for it alone */
    ui.hpage[1][1] = 3;
    ui.hb = ui.dm_key = ui.clip_part = -1;
    ui.held_step = -1;
    ui.hold_step = -1;
    ui.chain_first = -1;
    ui.touched = -1;
    ui.overlay = O_NONE;
    w_reset();
    draw_at = 0;                                    /* (a frame begun before: begun again) */
    build_pages();
    undo_start();                                   /* the project as loaded is where undo stops */
    cc_snapshot();                                  /* (loaded: a controller's rings catch up) */
}

/* AUTOSAVE: changes are saved by themselves while the pattern is stopped, nothing has been touched or played
 * over MIDI for AUTOSAVE_QUIET ms and nothing is heard any more (save_clear), at most every AUTOSAVE_GAP ms.
 * A sound that never ends (tape hiss, an endless echo) is faded out for it after AUTOSAVE_DRONE ms. Only the
 * objects that changed are written (project.c), usually one or two sectors. */
#define AUTOSAVE_QUIET 4000u
#define AUTOSAVE_GAP 20000u
#define AUTOSAVE_DRONE 60000u
/* The skin stays as it was chosen, whatever comes next: kept SKIN_KEEP ms after the last choice, playing or not. Before the
 * project was ever saved there is nothing to keep it by: then the project is saved, as soon as it is stopped and silent. */
#define SKIN_KEEP 300u
#define SKIN_ROOM 128                                  /* fewer choices than this still fit: room is made at the next stop */
static uint8_t skin_low;                               /* 1: so few, 2: none (asked once a choice: it reads the flash) */
static void skin_room(void)
{
    const int left = plat_store_marks_left(OBJ_SET);
    skin_low = left < 0 || left >= SKIN_ROOM ? 0 : left ? 1 : 2;
}
static void skin_keep(void)
{
    const uint32_t w = skin_word(), now = plat_ms();
    if (w != skin_seen) {
        skin_seen = w;
        skin_ms = now;
    }
    if ((w == skin_was && !skin_low) || now - skin_ms < SKIN_KEEP || save_hold)
        return;
    if (w != skin_was && skin_low < 2) {
        const int rc = project_skin_keep(w);
        if (!rc)
            skin_was = w;
        skin_room();
        if (!rc)
            return;
    }
    if (seq_busy(&seq) || ui.rec || perf_testing() || ui.overlay == O_ASK)
        return;
    if (w == skin_was) {                              /* room for the next ones: no hurry, once nothing is heard by itself */
        if (engine_quiet_ms() < SAVE_QUIET || plat_buttons() & 1u << B_PLAY)
            return;
        skin_room();                                  /* (saved meanwhile: there is) */
        if (skin_low)
            (void)project_skin_renew(w);
        skin_low = 0;                                 /* (failed: the next choice asks again) */
        return;
    }
    if (!save_clear(engine_quiet_ms() >= SAVE_PAUSE))
        return;
    if (skin_low && project_skin_renew(w) == 0) {
        skin_was = w;
        skin_low = 0;
        engine_hush(0);
        return;
    }
    skin_low = 0;
    if (project_save(save_gives_way) != PROJ_LATER) {
        (void)project_skin_keep(w);                   /* (the other skins' colours) */
        skin_was = w;                                 /* (failed: a skin is not worth trying on and on) */
    }
    engine_hush(0);
}
static void autosave(void)
{
    static uint32_t notes, idle_t;                    /* idle_t: the last time it played, or a MIDI note came */
    uint32_t now = plat_ms(), idle;
    if (seq_busy(&seq) || eng_notes_in != notes) {
        notes = eng_notes_in;
        idle_t = now;
    }
    if (seq_busy(&seq) || save_hold) {
        save_t = now;
        engine_hush(0);
        return;
    }
    if (save_wait) {                                  /* SAVE pressed while playing or sounding: once it is silent */
        if (save_clear(engine_quiet_ms() >= SAVE_PAUSE || now - save_t >= SAVE_PATIENCE))
            save_now();
        return;
    }
    idle = now - ui.act_t < now - idle_t ? now - ui.act_t : now - idle_t;
    if (!ui.dirty || (proj.set.autosave_off && !ui.last_autosave) || ui.rec || perf_testing() ||
        ui.overlay == O_ASK || idle < AUTOSAVE_QUIET || (ui.saved_t && now - ui.saved_t < AUTOSAVE_GAP)) {
        engine_hush(0);
        return;
    }
    if (!save_clear(idle >= AUTOSAVE_DRONE))
        return;
    ui.saved_t = now;
    ui.last_autosave = 0;
    switch (project_save(save_gives_way)) {
    case 0:
        ui.dirty = 0;
        say("AUTOSAVED", 0);
        break;
    case -7:
        warn("MEMORY FULL: NOT SAVED", 0);
        break;
    case PROJ_LATER:
        ui.saved_t = 0;
        break;
    default:
        break;
    }
    engine_hush(0);
}

/* A frame, part by part. The sound leaves the main loop little of the CPU in a dense pattern, and a whole frame
 * between two looks at the controls made a knob a quarter of a second late: from DRAW_SPLIT percent on, each turn of
 * the loop reads them and draws one part. */
#define DRAW_SPLIT 55u
static uint8_t draw_at;                               /* the part to draw next, 0: no frame begun */
/* draw_at 1: what has changed is found (walnut_px.c); from 2 on: each turn paints and sends one rectangle of it */
/* A key between two parts may open another page: the frame begins again, or one page's knobs stand in the other's
 * picture until the next frame. */
static uint32_t draw_what(void)
{
    return ui.view | (uint32_t)ui.over << 8 | (uint32_t)ui.part << 16 | (uint32_t)(uint8_t)(held_on() ? held_any_step() : -1) << 24;
}
static void draw_step(void)
{
    static uint32_t what;
    if (draw_at == 2 && what != draw_what())
        draw_at = 1;
    if (draw_at == 1) {
        what = draw_what();
        w_look();
        draw_at = 2;
        return;
    }
    if (w_send())
        return;
    leds();
    speak();
    ann_tick(plat_ms());
    cc_snap_tick();
    ui.frame++;
    draw_at = 0;
}

void ui_frame(void)
{
    uint32_t i;
    if (draw_at) {                                    /* one is still being drawn */
        ui_input_only();
        return;
    }
    input();
    undo_tick();
    if (engine_motion_wrote())
        mark_dirty();                                 /* (a recorded step lands after the turn that asked for it) */
    if (seq.playing && (seq.song_rec || pat_of(PART_303A)->bass[0].gen.mutate_bars || pat_of(PART_303B)->bass[1].gen.mutate_bars))
        mark_dirty();                                 /* the sequencer writes these itself: the song, MUTATE's lines */
    skin_keep();
    autosave();
    perf_test_tick();
    if (ui.view == V_PERF && !perf_testing())
        perf_window(0);
    for (i = 0; i < NPARTS; i++)
        eng_peak[i] = (uint16_t)(eng_peak[i] - (eng_peak[i] >> 3));
    hits_look(1);                                     /* the drum tracks' hits fall as the part meters do */
    spx_tick();
    draw_at = 1;
    leds();
    do
        draw_step();
    while (draw_at && engine_load_pct() < DRAW_SPLIT);
}

/* between frames: the controls, and the next part of a frame still being drawn */
void ui_input_only(void)
{
    input();
    hits_look(0);
    if (draw_at)
        draw_step();
}
int ui_dirty(void) { return ui.dirty != 0; }
void ui_say(const char *a, const char *b) { say(a, b); }
void ui_warn(const char *a, const char *b) { warn(a, b); }

/* ---- backup and restore over USB (backup.c) ---- */
/* a backup, stopped: what is not saved yet saved first (the flash is what it sends); ui_dirty() after it says
 * whether it worked */
void ui_flush(void)
{
    if (engine_motion_wrote())
        mark_dirty();
    if (!seq_busy(&seq) && ui.dirty && project_save(0) == 0) {
        ui.dirty = 0;
        save_wait = 0;
    }
}
void ui_hold_saves(int on) { save_hold = (uint8_t)(on != 0); }
void ui_redraw(void)
{
    lcd_fill(0, 0, 240, 240, C_BLACK);
    w_reset();
}
/* a restore wrote the project: all of it from the flash again, as at power-on (stopped: a restore is refused while
 * playing); undo starts over from it */
void app_restored(void)
{
    project_flash_changed();
    if (project_load() != 0)
        project_defaults();                      /* (as at power-on: a project that does not load whole) */
    engine_apply_sound(&proj.sound);
    seq.bpm = (float)proj.set.bpm_x10 / 10.0f;
    seq.accent_q7 = proj.set.accent_q7;
    {
        int k;
        for (k = 0; k < NPARTS; k++)
            engine_midi_let_go(k);              /* (their channels may change: a held note's off would not find it) */
    }
    project_apply_io();
    engine_motion_reset();
    save_wait = 0;
    ui.dirty = 0;
    ui.song_sel = 0;
    ui_redraw();
    ui_init();
}
