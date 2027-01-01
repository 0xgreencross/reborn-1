/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X sequencer: runs in the audio ISR, sample accurate.
 *
 * The engine renders a block like this:
 *     while (n) {
 *         k = seq_until_event(&seq, n);       // samples until the next due event (>= 1)
 *         render k samples;
 *         seq_advance(&seq, k, &sink);        // moves time, fires the events now due
 *         n -= k;
 *     }
 * so a step lands on its exact sample, and engine code never sees time.
 *
 * Four parts, each with its own step counter (lengths and rates may differ):
 * 909, 808, 303 A, 303 B. Each part plays its own
 * pattern (ppat[part]); track t is part t. The 909 part's length defines the bar: cued
 * patterns (or the next one of a chain, or the song's next bar) start when it wraps, and a
 * part whose pattern changed restarts on step 1 while the others keep running.
 *
 * Song: one entry per bar, each part's pattern and the part mutes. song_on plays it (and
 * loops); song_on + song_rec writes the live state (cues, mutes) into it from song_start on.
 *
 * Drums with a length of their own (seq_sink_t.dlens, 1-64): such a drum steps with its part, at its part's
 * rate and swing, and goes round after its own number of steps: step n mod its length, n counting the part's
 * steps since PLAY or the pattern's start. It starts again on step 1 with the pattern, never at the bar. Its
 * locks, conditions, micro-timing and ratchets are its own steps'; the accents stay the part's.
 *
 * Clock: internal (BPM) or external (24 ppqn MIDI clock, fed with seq_ext_clock()).
 *
 * Swing delays every second 16th (909 shuffle: 0 = straight, 100 = 75 %).
 *
 * Swing must never move a part off the beat, however it is turned while playing. So each step has a
 * grid slot, where it falls with no swing; an odd step plays late by the swing, an even one on its
 * slot; and the next step is always scheduled from this step's slot, never from when this step
 * played. A step's lateness then can't carry over to the step after: neither a swing changed between
 * two steps nor two odd steps in a row (a random 303) can leave a part off its grid. To get back to
 * the grid, each part remembers the offset it gave its pending step (swing_delay) and undoes exactly
 * that, rather than working it out again from the current swing, which goes wrong whenever the swing
 * has changed since.
 *
 * Which steps are odd follows the order a part plays them: forward and ping-pong count by position
 * (an odd-length pattern keeps the same groove on every pass), reverse from the step it starts on,
 * random by the steps played since the start. The internal and the external clock use the same
 * rule, so the two agree.
 *
 * 303 semantics (as the TB-303 and Open303's sequencer):
 *   NOTE  plays; the gate falls at half the step, unless the step slides (BS_SLIDE)
 *         or the next step is a TIE, in which case it is held through.
 *   TIE   continues the sounding note (no retrigger); same gate rule.
 *   slide a NOTE following a step with BS_SLIDE glides from the held note
 *         (note_on with slide = 1, envelopes not retriggered).
 *   REST  releases.
 */
#pragma once
#include <stdint.h>
#include "pattern.h"

#define FS 44100u
#define TRK_DRUM 0                    /* + kit: 0 = 909, 1 = 808 */
#define TRK_BASS0 NKIT
#define NTRACKS (NKIT + NBASS)
/* mute bits: kit k voice v = k * NDRUM + v; then 303 A, 303 B; the next one is free (the break player's, until
 * BETA 6: the solo bits after it stay where the rack protocol has them) */
#define MUTE_BASS0 (NKIT * NDRUM)
#define MUTE_FREE (MUTE_BASS0 + NBASS)

#define SOLO_KIT(k) (1u << (MUTE_FREE + 1 + (k)))
#define SOLO_BITS (MUTE_FREE + 1 + NKIT)
/* the mute bits of part p (a drum machine: all its voices) */
static inline uint32_t seq_part_mask(int p)
{
    return p < NKIT ? ((1u << NDRUM) - 1u) << (p * NDRUM) : 1u << (MUTE_BASS0 + p - NKIT);
}

#define NSONG 192
#define SEQ_CH_OFF 0xFFu
/* a step's chance (the T_PROB lanes): 1-100 = that percentage, PROB_COND + k = the cycle k in the order
 * 1:2 2:2 1:3 2:3 3:3 1:4 ... 8:8 (A:B: on the A-th of every B passes of the part's pattern) */
#define PROB_COND 101
#define PROB_NCOND 35                    /* 2 + 3 + ... + 8 */
static inline void prob_cond(int k, int *a, int *b)
{
    int n = 2;
    while (k >= n) {
        k -= n;
        n++;
    }
    *a = k + 1;
    *b = n;
}
/* the trig conditions after the cycles (ReBorn-1; every Elektron condition, then three of ours). A value
 * names one condition; the byte is the T_PROB lane's, so an older project (1-135) reads the same */
#define COND_NOT_AB 136                  /* + k: NOT A:B, every pass but the A-th of B (k as PROB_COND's) */
enum {
    COND_FILL = COND_NOT_AB + PROB_NCOND,   /* 171: while FILL is on */
    COND_NFILL,                          /* while it is off */
    COND_PRE, COND_NPRE,                 /* this track's last evaluated condition was true (false) */
    COND_NEI, COND_NNEI,                 /* the neighbour track's (the one before) */
    COND_1ST, COND_N1ST,                 /* the first pass since PLAY or a pattern change (every other) */
    COND_LST, COND_NLST,                 /* the last pass before this part's pattern changes (every other) */
    COND_MUTED,                          /* + part: only while that part is muted (5 values: the fifth is free, and
                                          * a step that has it never plays) */
    COND_UNMUTED = COND_MUTED + 5,       /* + part: only while it plays (the fifth: always) */
    COND_SCENE_A = COND_UNMUTED + 5,     /* the scene crossfader nearer A */
    COND_SCENE_B,                        /* nearer B */
    COND_ONCE,                           /* one-shot: once, then not until re-armed (PLAY, a pattern change, RELOAD) */
    COND_END                             /* 194: the first unused value (MOT_NONE, 255, = none) */
};
#define SONG_REP(b) (((b)->mute >> 5) + 1)    /* a bar plays 1-8 times: mute's bits 5-7 (the parts use 0-3; 4 is free) */
#define SONG_PARTS 5                      /* a bar's bytes, as stored: the fifth is free */
typedef struct {
    uint8_t pat[SONG_PARTS];          /* each part's pattern */
    uint8_t mute;                     /* bit p = part p muted */
} song_bar_t;
typedef struct {
    uint16_t len;                     /* bars; 0 = empty */
    uint8_t rsv[2];
    song_bar_t bar[NSONG];
} song_t;

typedef struct {
    int (*drum)(void *ctx, int kit, int voice, float vel);      /* 0: the hit did not play (its chance) */
    void (*bass_on)(void *ctx, int part, int note, int accent, int slide);   /* accent: STEP_ON (1: accented) */
    void (*bass_off)(void *ctx, int part);
    void (*midi)(void *ctx, uint8_t status, uint8_t d1, uint8_t d2);   /* clock / transport / notes out */
    void (*step)(void *ctx, int part, int step);                        /* UI playhead (optional) */
    void *ctx;
    /* ReBorn-1, all optional: a step's timing (micro-timing, ratchets), hits that play early, ratchet hits */
    int (*steptime)(void *ctx, int part, int v, int step);   /* STEPTIME_* of track v's step: 0 = on time, one hit */
    void (*early)(void *ctx, int part, int v, int step);     /* track v's hit of `step` plays before its step: its
                                                              * condition and locks now */
    int (*drum_x)(void *ctx, int kit, int v, float vel, int pitch);   /* a ratchet's hit, its pitch moved */
    /* the beat repeat's: whether the hit just sent played (its condition), and the replay, which plays what did */
    int (*cond_ok)(void *ctx, int part, int v);
    void (*hit)(void *ctx, int kit, int v, float vel, int pitch);     /* a drum hit, no condition asked */
    void (*bass_raw)(void *ctx, int part, int note, int accent, int slide);
    void (*bar)(void *ctx);                                   /* the bar starts (the 909's step 1), before its hits */
    int (*arped)(void *ctx, int b);                           /* 1: 303 b's notes go to its arpeggiator, which sends its own MIDI */
    const uint8_t *(*dlens)(void *ctx, int kit);              /* the kit's drums' own lengths in the pattern it plays
                                                               * (NDRUM bytes, seq_dlen), 0 = none has one */
    int (*key)(void *ctx, int kit, float vel, int again);     /* a kick nobody hears, muted or soloed away: PUMP still ducks to
                                                               * it. 0: its condition said no (again: the beat repeat's, not asked) */
} seq_sink_t;

/* Beat repeat (ReBorn-1). While on, the parts in its mask stop being heard live and play again what they played
 * in a window of the recent past, a bar long at most, over and over; underneath, the sequencer runs on unheard
 * (the "ghost playhead"), so on release every part is where it would have been. The window starts where the
 * beat playing at the press began (longer windows: on their own grid from the bar's start); until the window
 * is complete it is heard live. A log of what was heard (seq_advance's) is the material. */
enum { REP_BAR, REP_HALF, REP_BEAT, REP_8, REP_8T, REP_16, REP_16T, REP_32, NREP };
/* steptime: bits 0-7 the micro-timing, int8 in 48ths of a step (-24..24); bits 8-15 the ratchet (RT_*); bits
 * 16-22 the step's velocity (1-127, the T_VEL lane's; 0 = it has none); bit 23 this drum's own accent (T_DACC's) */
#define STEPTIME_MICRO(x) ((int)(int8_t)((x) & 0xFF))
#define STEPTIME_RT(x) (((x) >> 8) & 0xFF)
#define STEPTIME_VEL(x) (((x) >> 16) & 0x7F)
#define STEPTIME_ACC(x) (((x) >> 23) & 1)
/* A step's velocity. A drum: its hit's, and an accent adds what it adds to a plain hit. A 303 has no
 * velocity of its own, so it is the step's level: VEL_PLAIN is a step without one. bass_on's accent
 * carries it above its flag: 0 / 1 alone is a step without one */
#define VEL_PLAIN 88
#define STEP_ON(flag, vel) (((flag) ? 1 : 0) | (vel) << 1)
#define STEP_FLAG(a) ((a) & 1)
#define STEP_VEL(a) (((a) >> 1) & 127)
/* a ratchet byte (the T_RTRG lane's; 255 is never one): the count, then the ramps */
#define RT_COUNT(r) ((r) & 7)                  /* 0 none, 1-5: 2, 3, 4, 6, 8 hits in the step; RT_FLAM */
#define RT_FLAM 6                              /* a grace hit just before the step's */
#define RT_VEL(r) (((r) >> 3) & 3)             /* 0 flat, 1 rising, 2 falling */
#define RT_PITCH(r) (((r) >> 5) & 3)           /* 0 none, 1 up, 2 down */
#define RT_LONG 0x80u                          /* the hits spread over two steps */
static inline int rt_hits(int r)
{
    static const uint8_t N[8] = {1, 2, 3, 4, 6, 8, 2, 1};
    return N[RT_COUNT(r)];
}

typedef struct {                      /* one part's runtime */
    uint8_t pos;                      /* current step */
    int8_t pp_dir;                    /* ping-pong direction */
    uint8_t started;                  /* the first step has fired since start */
    uint8_t sounding;                 /* 303: a note is held */
    uint8_t held_note;
    uint8_t odd;                      /* the last step fired was odd, counted from the start (kept for
                                       * every part; only a random 303 reads it, as its positions don't
                                       * tell its order) */
    uint32_t to_next;                 /* samples to the next step (Q8 fraction) */
    uint32_t swing_delay;             /* how long after its grid slot the next step plays, Q8 (see Swing) */
    uint32_t step_len;                /* the step playing: its length, Q8 (to_next when it fired) */
    uint32_t to_off;                  /* 303: samples to the gate falling, Q8; 0 = none */
    uint32_t rng;                     /* DIR_RANDOM and auto-mutate */
    uint16_t bars;                    /* wraps since the pattern started (auto-mutate) */
    int16_t ext_ticks;                /* external clock: ticks into this step (below 0: steps ahead of the clock) */
    uint8_t nstep;                    /* steps played since Start, while `fresh` */
    int32_t n;                        /* steps since the pattern started (0 = its first): where a drum with a length
                                       * of its own is (seq_dstep); below 0 played backwards past the start */
} seq_track_t;

typedef struct {
    pattern_t *pat;                   /* NPAT patterns (the project's) */
    song_t *song;                     /* the project's song (may be 0) */
    volatile uint8_t playing;         /* 1 = running */
    volatile uint8_t ppat[NTRACKS];   /* the pattern each part plays */
    volatile uint8_t pcue[NTRACKS];   /* each part's cued pattern (0xFF = none) */
    volatile uint8_t chain_a, chain_b;/* chain range (whole patterns); a == b = no chain */
    volatile uint8_t song_on;         /* 1 = the song decides the patterns, bar by bar */
    volatile uint8_t song_rec;        /* with song_on: write the live state into the song */
    volatile uint16_t song_pos;       /* bar playing */
    volatile uint16_t song_start;     /* bar PLAY starts at */
    volatile uint8_t ext;             /* 1 = following an external clock */
    uint8_t fresh;                    /* started on the internal clock, and no clock has come since */
    uint32_t since_start;             /* samples since then (fresh) */
    volatile uint8_t send_clock;      /* 1 = emit MIDI clock + transport when internal */
    volatile uint8_t send_notes;      /* 1 = echo the sequence on MIDI, on each part's channel */
    volatile uint8_t ch[NTRACKS];     /* each part's MIDI channel, 0-15 (in and out); SEQ_CH_OFF = none */
    uint8_t song_rep;                 /* the song bar playing: its passes still to play (SONG_REP) */
    volatile uint32_t mute;           /* MUTE_* bits */
    volatile uint32_t mute_hand;      /* the part mutes made by hand (mute's layout): the song's bars leave them on */
    volatile uint32_t vmute;          /* drum tracks muted on their own (bit k * NDRUM + v): kept apart from
                                       * the part mutes, which the song and HOME set as a whole */
    volatile uint32_t solo;           /* SOLO: the mute bits' layout (a drum, a 303), and SOLO_KIT(k) for a
                                       * whole drum machine. Any bit set: the rest is not heard (seq_silent) */
    volatile uint32_t drop;           /* DROP held: silent whatever is soloed (the mute bits' layout) */
    volatile uint8_t accent_q7;       /* drum velocity of a non-accented hit, of 127 */
    float bpm;                        /* internal tempo (UI writes; read per step) */
    float ext_bpm;                    /* tempo measured from the external clock */
    float ext_bpm_steady;             /* the same over whole beats, moved only past 0.4 % twice: the effects' (0 = none yet) */
    uint32_t ext_beat;                /* samples in the beat being measured, and its clocks so far */
    uint8_t ext_nbeat;
    int8_t ext_side;                  /* the last beat measured: its tempo over (1) or under (-1) the steady one */
    seq_track_t t[NTRACKS];           /* TRK_DRUM, TRK_BASS0.. */
    uint32_t clk_to_next;             /* internal: samples to the next MIDI clock, Q8 */
    uint32_t ext_since;               /* samples since the last external clock (tempo estimate) */
    uint32_t ext_period;              /* smoothed samples per external clock, Q8 */
    volatile uint32_t ext_pending;    /* external clocks received, not yet consumed */
    uint32_t clk_since;               /* samples since the last one came in (the steady tempo's measure) */
    int32_t clk_next;                 /* external: samples until the next clock should come in, Q8 (below 0: late) */
    int32_t clk_per;                  /* its clocks' spacing, Q8 (clk_in) */
    float clk_avg;                    /* how late the last clocks came, on average, Q8: far off = a new tempo */
    float clk_lag;                    /* how far behind the line the ticks play, Q8: past the clocks' own jitter */
    uint8_t clk_wait;                 /* clocks received whose ticks are still to play */
    uint8_t clk_n;                    /* clocks in the estimate, up to CLK_MEM (0 = none yet) */
    volatile uint8_t req_start, req_stop, req_cont; /* transport requests from the UI / MIDI */
    volatile uint8_t stops;           /* how many stops were asked for: one that comes while nothing plays ends a count-in (rec.c) */
    volatile uint8_t req_sync;        /* a tap: back to the quarter's start (seq_sync) */
    uint32_t mut_rng[NBASS];          /* auto-mutate random streams */
    uint8_t bass_notes_out[NBASS];    /* note echoed on MIDI, for the note off */
} seq_t;

void seq_init(seq_t *s, pattern_t *patterns);
uint32_t seq_until_event(seq_t *s, uint32_t n);
void seq_advance(seq_t *s, uint32_t k, const seq_sink_t *o);

/* main loop / MIDI side (all are flag writes picked up at the next block) */
/* it plays, or is about to start or stop: no time to stop the sound for the flash */
static inline int seq_busy(const seq_t *s) { return s->playing || s->req_start || s->req_cont || s->req_stop; }
void seq_start(seq_t *s);             /* from step 1 of the current (or cued) pattern */
void seq_stop(seq_t *s);
void seq_continue(seq_t *s);
void seq_sync(seq_t *s);              /* a tap: every part to the 909's nearest quarter, now */
void seq_ext_clock(seq_t *s);         /* one 24-ppqn tick (USB MIDI 0xF8) */
void seq_cue(seq_t *s, int pattern);  /* every part, at the end of the bar (now, if stopped) */
void seq_cue_part(seq_t *s, int part, int pattern);
void seq_chain(seq_t *s, int a, int b);
int seq_cue_of(const seq_t *s, int part);   /* the part's cued pattern, or -1 */
int seq_part_muted(const seq_t *s, int part);
uint32_t seq_silent(const seq_t *s);        /* what is not heard, mutes and solos together (the mute bits' layout) */
int seq_part_silent(const seq_t *s, int part);   /* 1: nothing of the part is */

/* steps of one part's rate, in samples Q8 (no swing) at the current tempo */
uint32_t seq_step_q8(const seq_t *s, int rate);
/* where the 909's grid is, unswung: ticks (24 to the quarter) since its pattern started, x 256, and a tick's length in
 * samples, x 256. Stopped: 0, and the tick's length (the arpeggiator's clock, arp.c) */
uint32_t seq_ticks(const seq_t *s, uint32_t *tick_q8);
int seq_bar_ticks(const seq_t *s);
uint8_t seq_bass_midi_vel(int on);    /* a 303 note's velocity on MIDI (STEP_ON) */
int seq_swing(const seq_t *s);        /* 0..100, as it is heard */
float seq_tempo(const seq_t *s);      /* the tempo in effect (internal or measured) */
float seq_tempo_steady(const seq_t *s);   /* the same, held steady on an external clock: for the delay's time */
int seq_part_len(const seq_t *s, int t);         /* steps in part t's pattern */
static inline int seq_dlen(const uint8_t *lens, int v)     /* drum v's own length, 0 = its part's */
{
    int n = lens ? lens[v] : 0;
    return n >= 1 && n <= NSTEPS ? n : 0;
}
static inline int seq_dstep(int32_t n, int len)            /* the step of a pattern of len steps that count n is on */
{
    int p = (int)(n % len);
    return p < 0 ? p + len : p;
}
extern volatile int32_t seq_count[NKIT];         /* the steps since the pattern started, as last heard (a replay's own) */
int seq_drum_last(seq_t *s, int k, int len, int32_t n);   /* seq_part_last for a drum of its own length, at count n */
int seq_phase(const seq_t *s, int t);            /* how far part t is into its step, 0-47 (48ths) */
int seq_next_step(seq_t *s, int t, int p);       /* the step after p (direction; no commit) */
int seq_wraps(const seq_t *s, int t, int p);     /* 1: part t moving on to step p starts a new pass */
int seq_part_last(seq_t *s, int t);              /* 1: part t's pattern changes when this pass ends (LST) */
void seq_repeat(seq_t *s, int on, uint32_t mask, int len);   /* main loop: on / off, the parts (bit t), REP_* */
void seq_repeat_len(seq_t *s, int len);                     /* the length while held */
void seq_repeat_fall(seq_t *s, int semis);                  /* each pass lower by this much (0 = off) */
int seq_repeat_state(const seq_t *s);                       /* 0 off, 1 live (the window filling), 2 looping */
void seq_jump_back(seq_t *s, int on, uint32_t mask);        /* the last two beats again while held */
void seq_swing_override(seq_t *s, int swing);               /* every part's swing (0-100) while held; -1 = the pattern's */
enum { SHADOW_OFF, SHADOW_HALF, SHADOW_DOUBLE, SHADOW_REV };
void seq_shadow(seq_t *s, int mode, uint32_t mask);         /* the parts in mask played by a second sequencer, from
                                                             * where they are: at half or double speed, or backwards */
