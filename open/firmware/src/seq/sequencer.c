/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X sequencer; see sequencer.h for the model. */
#include "sequencer.h"
#include "tb3po.h"

#define NEVER 0xFFFFFFFFu

/* ReBorn-1: hits and 303 steps due later than their step (micro-timing, ratchets, flams) or earlier (a hit pushed
 * before its step is queued by the step before). In .noinit (RAM is full): seq_init clears it. */
enum { EV_DRUM, EV_DRUM_EARLY, EV_BASS_STEP, EV_BASS_RE };
typedef struct {
    uint32_t due;                     /* samples from now, Q8 */
    uint8_t kind, t, v, vel;          /* part (kit / 303), track or step, velocity 0-255 */
    int8_t pitch;                     /* a ratchet hit: its pitch move */
    uint8_t step, live, rsv;
} seq_ev_t;
#define SEQ_NEV 96
#ifdef X0X_HOST
#if defined(__linux__) && !defined(__EMSCRIPTEN__)
#define SEQ_NOINIT __attribute__((section("x0x_noinit")))
#else
#define SEQ_NOINIT
#endif
#else
#define SEQ_NOINIT __attribute__((section(".noinit")))
#endif
static seq_ev_t evq[SEQ_NEV] SEQ_NOINIT;
static uint32_t ev_top;                          /* no live one from here on: most of the time there is none at all */
static uint32_t early_pend[NTRACKS] SEQ_NOINIT;  /* tracks (bit v; a 303: bit 0) whose next step already went early */
static void ev_clear(void)
{
    int i;
    for (i = 0; i < SEQ_NEV; i++)
        evq[i].live = 0;
    ev_top = 0;
    for (i = 0; i < NTRACKS; i++)
        early_pend[i] = 0;
}
static seq_ev_t *ev_new(uint32_t due)
{
    int i;
    for (i = 0; i < SEQ_NEV; i++)
        if (!evq[i].live) {
            evq[i].live = 1;
            if (ev_top <= (uint32_t)i)
                ev_top = (uint32_t)i + 1u;
            evq[i].due = due;
            evq[i].pitch = 0;
            evq[i].rsv = 0;
            evq[i].step = 0;
            return &evq[i];
        }
    return 0;                                    /* full: that hit is lost */
}

volatile int32_t seq_count[NKIT];
static int32_t step_n;                           /* the count of the step now going to the sink's step() */

static void rep_bar_start(void);
static volatile int16_t swing_ovr = -1;          /* SHUFFLE / SWING KILL: the swing while held */
static uint8_t in_shadow;                       /* the shadow sequencer is advancing: no song, no mutate */
static uint8_t shadow_rev;                      /* and it plays backwards */
static void rep_reset(void);
static uint32_t rep_until(void);

static const uint8_t TICKS_PER_STEP[NRATES] = {6, 4, 3, 8};     /* 24 ppqn: 1/16, 1/16T, 1/32, 1/8T */
static const uint8_t GM_DRUM[NKIT][NDRUM] = {
    {36, 38, 41, 45, 50, 37, 39, 42, 46, 49, 51},   /* 909: BD SD LT MT HT RS CP CH OH CR RD */
    {36, 38, 41, 45, 50, 37, 39, 56, 49, 46, 42},   /* 808: BD SD LT MT HT RS CP CB CY OH CH */
};

void seq_init(seq_t *s, pattern_t *patterns)
{
    uint32_t i;
    uint8_t *p = (uint8_t *)s;
    for (i = 0; i < sizeof *s; i++)
        p[i] = 0;
    s->pat = patterns;
    for (i = 0; i < NTRACKS; i++)
        s->pcue[i] = 0xFF;
    s->bpm = 125.0f;
    s->ext_bpm = 125.0f;
    s->accent_q7 = 88;                /* a 909 non-accented hit sits ~3 dB under an accent */
    s->send_clock = 1;
    {
        static const uint8_t CH[NTRACKS] = {9, 10, 1, 2};   /* 909 10, 808 11, 303s 2 / 3 */
        for (i = 0; i < NTRACKS; i++)
            s->ch[i] = CH[i];
    }
    for (i = 0; i < NTRACKS; i++) {
        s->t[i].to_next = NEVER;
        s->t[i].pp_dir = 1;
        s->t[i].rng = 0x1234567u * (i + 1);
    }
    s->clk_to_next = NEVER;
    ev_clear();
    rep_reset();
}

float seq_tempo(const seq_t *s) { return s->ext ? s->ext_bpm : s->bpm; }
/* An external clock's tempo, tick by tick, wanders with the clock's jitter (USB MIDI's especially), and a delay whose
 * time followed it bent its echoes' pitch (fm1-x0x#51). The effects take it measured over whole beats (24 clocks: the
 * jitter of the two ends only), moved only when a beat is more than 0.4 % off: a steady clock leaves it alone, a
 * tempo change reaches it within a beat */
float seq_tempo_steady(const seq_t *s) { return s->ext && s->ext_bpm_steady > 0.0f ? s->ext_bpm_steady : seq_tempo(s); }

uint32_t seq_step_q8(const seq_t *s, int rate)
{
    float bpm = seq_tempo(s), q;
    if (bpm < 20.0f)
        bpm = 20.0f;
    if (bpm > 300.0f)
        bpm = 300.0f;
    q = (float)FS * 60.0f / bpm;                    /* samples per quarter */
    return (uint32_t)(q * 256.0f * (float)TICKS_PER_STEP[rate & 3] / 24.0f);
}

static const dpart_t *dpart(const seq_t *s, int k) { return &s->pat[s->ppat[k]].drum[k]; }
static int is_drum(int t) { return t < NKIT; }
static int is_bass(int t) { return t >= TRK_BASS0 && t < TRK_BASS0 + NBASS; }
static bpart_t *bpart(const seq_t *s, int b) { return &s->pat[s->ppat[TRK_BASS0 + b]].bass[b]; }

int seq_part_len(const seq_t *s, int t)
{
    int n = is_drum(t) ? dpart(s, t)->len : bpart(s, t - TRK_BASS0)->len;
    return n < 1 ? 1 : n > NSTEPS ? NSTEPS : n;
}

static int part_rate(const seq_t *s, int t)
{
    return (is_drum(t) ? dpart(s, t)->rate : bpart(s, t - TRK_BASS0)->rate) & 3;
}

int seq_swing(const seq_t *s)
{
    int sw = swing_ovr >= 0 ? swing_ovr : s->pat[s->ppat[TRK_DRUM]].swing;   /* the 909 is the bar */
    return sw > 100 ? 100 : sw;
}
int seq_bar_ticks(const seq_t *s) { return seq_part_len(s, TRK_DRUM) * TICKS_PER_STEP[part_rate(s, TRK_DRUM)]; }
uint32_t seq_ticks(const seq_t *s, uint32_t *tick_q8)
{
    const seq_track_t *tr = &s->t[TRK_DRUM];
    const uint32_t tps = TICKS_PER_STEP[part_rate(s, TRK_DRUM)];
    uint32_t L = s->ext && s->ext_period ? s->ext_period * tps : seq_step_q8(s, part_rate(s, TRK_DRUM)), q;
    int32_t into;                                     /* Q8 samples from the last step's slot */
    *tick_q8 = L / tps;
    if (!s->playing || !tr->started)
        return 0;
    if (tr->to_next != NEVER)
        into = (int32_t)(L + tr->swing_delay - tr->to_next);
    else {                                            /* the clock arms the step: so many of its ticks, and since the last */
        q = s->ext_since << 8;
        q = q < *tick_q8 ? q : *tick_q8 - 1u;
        into = tr->ext_ticks < 0 ? 0 : (int32_t)((uint32_t)tr->ext_ticks * *tick_q8 + q);
    }
    into = into < 0 ? 0 : into;
    q = (uint32_t)into / *tick_q8;                    /* whole ticks, then the rest of one */
    return (((uint32_t)(tr->n < 0 ? 0 : tr->n) * tps + q) << 8) + (((uint32_t)into - q * *tick_q8) << 7) / (*tick_q8 >> 1);
}

/* swing offset of a step, Q8: odd 16ths / 32nds come late; triplets are never swung */
static uint32_t swing_q8(const seq_t *s, int rate, uint32_t step_q8)
{
    uint32_t sw = (uint32_t)seq_swing(s);
    if (rate == RATE_16T || rate == RATE_8T || !sw)
        return 0;
    return step_q8 / 200u * sw;                     /* 100 -> half a step late = 75 % (32-bit: no __udivdi3) */
}

static uint32_t rng_next(uint32_t *r)
{
    uint32_t x = *r ? *r : 1;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *r = x;
}

/* the step after p in this part's direction (also used to look ahead for TIEs) */
static int next_pos(seq_t *s, int t, int p, int commit)
{
    seq_track_t *tr = &s->t[t];
    int len = seq_part_len(s, t), dir = is_bass(t) ? bpart(s, t - TRK_BASS0)->dir : DIR_FWD, n;
    if (p >= len)                                    /* the part was made shorter: on from its end */
        p = len - 1;
    if (in_shadow && shadow_rev)
        dir = DIR_REV;                               /* SEQ REVERSE: every part backwards */
    switch (dir & 3) {
    case DIR_REV:
        return (p - 1 + len) % len;
    case DIR_PINGPONG:
        if (len == 1)
            return 0;
        n = p + tr->pp_dir;
        if (n >= len || n < 0) {
            n = p - tr->pp_dir;
            if (commit)
                tr->pp_dir = (int8_t)-tr->pp_dir;
        }
        return n;
    case DIR_RANDOM:
        if (!commit)
            return (p + 1) % len;                    /* a TIE look-ahead cannot know: assume forward */
        return (int)(rng_next(&tr->rng) % (uint32_t)len);
    default:
        return (p + 1) % len;
    }
}

/* Return how long after its grid slot the step after p plays, Q8: the swing's delay (swing_q8) if it
 * is an odd step, else 0.
 *
 * Odd counts in the order track t plays its steps (sequencer.h's Swing paragraph explains why). */
static uint32_t next_swing_delay(seq_t *s, int t, int p, int rate, uint32_t L)
{
    int odd;
    switch (is_bass(t) ? bpart(s, t - TRK_BASS0)->dir & 3 : DIR_FWD) {
    case DIR_REV:                                    /* by position, from where it starts: its last step */
        odd = (seq_part_len(s, t) - 1 - next_pos(s, t, p, 0)) & 1;
        break;
    case DIR_RANDOM:                                 /* by the steps played since the start */
        odd = !s->t[t].odd;
        break;
    default:                                         /* forward and ping-pong: by position */
        odd = next_pos(s, t, p, 0) & 1;
        break;
    }
    return odd ? swing_q8(s, rate, L) : 0;
}

static void midi(const seq_sink_t *o, uint8_t st, uint8_t d1, uint8_t d2)
{
    if (o->midi)
        o->midi(o->ctx, st, d1, d2);
}

static void bass_release(seq_t *s, int b, const seq_sink_t *o)
{
    seq_track_t *tr = &s->t[TRK_BASS0 + b];
    if (tr->sounding) {
        o->bass_off(o->ctx, b);
        tr->sounding = 0;
        if (s->send_notes && s->bass_notes_out[b]) {
            if (s->ch[TRK_BASS0 + b] != SEQ_CH_OFF)    /* (switched OFF while it sounded: 0x80 | 0xFF is a reset) */
                midi(o, (uint8_t)(0x80 | s->ch[TRK_BASS0 + b]), s->bass_notes_out[b], 0);
            s->bass_notes_out[b] = 0;
        }
    }
    tr->to_off = 0;
}

/* a track that plays nothing now: silent, but for the kick's, which PUMP follows all the same (drum_out) */
static int hit_off(uint32_t silent, int k, int v) { return v && (silent >> (k * NDRUM + v) & 1u); }

static void drum_out(seq_t *s, int k, int v, float vel, int pitch, const seq_sink_t *o)
{
    int ok;
    if (seq_silent(s) >> (k * NDRUM + v) & 1u) {
        if (!v && o->key)
            o->key(o->ctx, k, vel, 0);
        return;
    }
    ok = pitch && o->drum_x ? o->drum_x(o->ctx, k, v, vel, pitch) : o->drum(o->ctx, k, v, vel);
    if (ok && s->send_notes && s->ch[k] != SEQ_CH_OFF) {   /* its chance said no: no MIDI either */
        uint8_t mv = (uint8_t)(vel * 127.0f + 0.5f);
        midi(o, (uint8_t)(0x90 | s->ch[k]), GM_DRUM[k][v], mv);
        midi(o, (uint8_t)(0x80 | s->ch[k]), GM_DRUM[k][v], 0);
    }
}

/* a hit's ratchet: the hits after the first (hit 0 is the step's own), velocity and pitch ramps */
static void ratchet(int k, int v, float vel, int r, uint32_t at, uint32_t L)
{
    int n = rt_hits(r), j;
    uint32_t span = (r & RT_LONG) ? L * 2u : L, gap = span / (uint32_t)n;
    if (RT_COUNT(r) == RT_FLAM)
        return;                                   /* (the flam's grace hit is queued before the step's) */
    for (j = 1; j < n; j++) {
        seq_ev_t *e = ev_new(at + gap * (uint32_t)j);
        float f = RT_VEL(r) == 1 ? 0.35f + 0.65f * (float)j / (float)(n - 1)
                : RT_VEL(r) == 2 ? 1.0f - 0.65f * (float)j / (float)(n - 1) : 1.0f;
        if (!e)
            return;
        e->kind = EV_DRUM;
        e->t = (uint8_t)k;
        e->v = (uint8_t)v;
        e->vel = (uint8_t)(vel * f * 255.0f);
        e->pitch = (int8_t)(RT_PITCH(r) == 1 ? 3 * j : RT_PITCH(r) == 2 ? -3 * j : 0);
    }
}

/* a hit's velocity: the step's own (v, 0 = none), an accent (acc) adding as much as it does to a plain hit */
static float hit_vel(const seq_t *s, int v, int acc)
{
    float q = (float)s->accent_q7 / 127.0f, f = v ? (float)v / 127.0f : q;
    if (!acc)
        return f;
    f += 1.0f - q;
    return !v || f > 1.0f ? 1.0f : f;
}

/* a drum track's hit on step p: on time, late (micro-timing), its ratchet's hits after it */
static void drum_hit(seq_t *s, int k, int v, int p, int acc, uint32_t L, const seq_sink_t *o)
{
    int tm = o->steptime ? o->steptime(o->ctx, k, v, p) : 0, mic = STEPTIME_MICRO(tm), r = STEPTIME_RT(tm);
    float vel = hit_vel(s, STEPTIME_VEL(tm), acc | STEPTIME_ACC(tm));
    uint32_t at = 0;
    if (mic < 0 && (early_pend[k] >> v & 1u)) {   /* it played early, from the step before */
        early_pend[k] &= ~(1u << v);
        if (r)
            ratchet(k, v, vel, r, 0, L);
        return;
    }
    if (mic > 0)
        at = L / 48u * (uint32_t)mic;
    if (r && RT_COUNT(r) == RT_FLAM) {            /* the grace hit now, the hit a flam later (~15 ms) */
        seq_ev_t *e;
        drum_out(s, k, v, vel * 0.55f, 0, o);
        at += (uint32_t)(FS * 15u / 1000u) << 8;
        if ((e = ev_new(at)) != 0) {
            e->kind = EV_DRUM;
            e->t = (uint8_t)k;
            e->v = (uint8_t)v;
            e->vel = (uint8_t)(vel * 255.0f);
        }
        return;
    }
    if (at) {
        seq_ev_t *e = ev_new(at);
        if (e) {
            e->kind = EV_DRUM;
            e->t = (uint8_t)k;
            e->v = (uint8_t)v;
            e->vel = (uint8_t)(vel * 255.0f);
        }
    } else
        drum_out(s, k, v, vel, 0, o);
    if (r)
        ratchet(k, v, vel, r, at, L);
}

static void fire_drum(seq_t *s, int k, int p, const uint8_t *lens, uint32_t L, const seq_sink_t *o)
{
    const dpart_t *d = dpart(s, k);
    uint32_t bit = 1u << (p & 31);
    int w = p >> 5;
    int acc = (d->accent[w] & bit) != 0;
    uint32_t quiet = seq_silent(s);
    int v;
    for (v = 0; v < NDRUM; v++) {
        int len = seq_dlen(lens, v), q = len ? seq_dstep(s->t[k].n, len) : p;
        if (!sm_get(d->hit[v], q) || hit_off(quiet, k, v))
            continue;
        drum_hit(s, k, v, q, acc, L, o);
    }
}

/* a 303 note's velocity on MIDI: a plain one 90, an accented one 127; its own moves with it */
uint8_t seq_bass_midi_vel(int on)
{
    int v = STEP_VEL(on);
    v = !v ? 90 : v + 90 - VEL_PLAIN;
    v += STEP_FLAG(on) ? 37 : 0;
    return (uint8_t)(v > 127 ? 127 : v);
}

static void fire_bass(seq_t *s, int b, int p, uint32_t step_q8, uint32_t carry, int tm, const seq_sink_t *o)
{
    seq_track_t *tr = &s->t[TRK_BASS0 + b];
    bpart_t *bp = bpart(s, b);
    const bstep_t *st = &bp->step[p];
    int gate = bstep_gate(st), note, hold, nx, rt = STEPTIME_RT(tm);
    int on = STEP_ON(st->flags & BS_ACCENT, STEPTIME_VEL(tm));
    uint8_t prev_slide = tr->held_note & 0x80u;     /* bit 7: the step that sounded slides on */
    if (seq_silent(s) & (1u << (MUTE_BASS0 + b)))
        gate = G_REST;
    if (gate == G_REST) {
        bass_release(s, b, o);
        tr->held_note = 0;
        return;
    }
    note = st->note + (int)bp->transpose - 24;
    note = note < 0 ? 0 : note > 127 ? 127 : note;
    if (gate == G_NOTE || !tr->sounding) {
        int slide = tr->sounding && prev_slide;
        o->bass_on(o->ctx, b, note, on, slide);
        if (s->send_notes && s->ch[TRK_BASS0 + b] != SEQ_CH_OFF && !(o->arped && o->arped(o->ctx, b))) {
            uint8_t old = s->bass_notes_out[b];
            midi(o, (uint8_t)(0x90 | s->ch[TRK_BASS0 + b]), (uint8_t)note, seq_bass_midi_vel(on));
            if (old && old != note)
                midi(o, (uint8_t)(0x80 | s->ch[TRK_BASS0 + b]), old, 0);   /* legato: the new note first */
            s->bass_notes_out[b] = (uint8_t)note;
        }
        tr->sounding = 1;
    }
    nx = next_pos(s, TRK_BASS0 + b, p, 0);
    hold = (st->flags & BS_SLIDE) || bstep_gate(&bp->step[nx]) == G_TIE;
    tr->held_note = (uint8_t)((note & 0x7F) | ((st->flags & BS_SLIDE) ? 0x80 : 0));
    tr->to_off = hold ? 0 : carry + step_q8 / 2u;
    if (rt && gate == G_NOTE && RT_COUNT(rt) && RT_COUNT(rt) != RT_FLAM) {   /* a ratchet: the note again */
        int n = rt_hits(rt), j;
        uint32_t span = (rt & RT_LONG) ? step_q8 * 2u : step_q8, gap = span / (uint32_t)n;
        for (j = 1; j < n; j++) {
            seq_ev_t *e = ev_new(carry + gap * (uint32_t)j);
            if (!e)
                break;
            e->kind = EV_BASS_RE;
            e->t = (uint8_t)b;
            e->v = (uint8_t)note;
            e->vel = (uint8_t)on;
        }
        if (!hold)
            tr->to_off = carry + span - gap / 2u;   /* the gate falls half way through the last hit */
    }
}

int seq_part_muted(const seq_t *s, int p)
{
    uint32_t m = seq_part_mask(p);
    return (s->mute & m) == m;
}

/* Solo, as on a console: with any on, only what is soloed is heard, muted or not. Inside a drum machine its own
 * soloed drums come first; soloed as a whole, it plays the drums that aren't muted on their own. The mutes
 * themselves stay as they are, for when the solos go. */
uint32_t seq_silent(const seq_t *s)
{
    uint32_t so = s->solo, r = 0;
    int p;
    if (so)
        for (p = 0; p < NTRACKS; p++) {
            uint32_t m = seq_part_mask(p);
            if (so & m)                                 /* these alone (a 303: its one bit) */
                r |= m & ~so;
            else if (p < NKIT && (so & SOLO_KIT(p)))
                r |= m & s->vmute;
            else
                r |= m;
        }
    else
        r = s->mute | s->vmute;
    return r | s->drop;
}
int seq_part_silent(const seq_t *s, int p)
{
    uint32_t m = seq_part_mask(p);
    return (seq_silent(s) & m) == m;
}

/* the song's bar k into the parts and their mutes (into next[]: the caller switches) */
static void song_read(seq_t *s, int k, uint8_t *next)
{
    const song_bar_t *b = &s->song->bar[k];
    uint32_t mute = 0;                                  /* the bar decides every part's mute (built up, */
    int p;                                              /* not masked: ~mask reads as a ROM address) */
    for (p = 0; p < NTRACKS; p++) {
        next[p] = b->pat[p] < NPAT ? b->pat[p] : 0;
        if (b->mute >> p & 1u)
            mute |= seq_part_mask(p);
    }
    s->mute = mute | s->mute_hand;                      /* (those made by hand stay until taken off) */
}

/* the live state (next[], the mutes) into the song's bar k, growing it */
static void song_write(seq_t *s, int k, const uint8_t *next)
{
    song_bar_t *b = &s->song->bar[k];
    int p;
    b->mute = 0;
    for (p = 0; p < NTRACKS; p++) {
        b->pat[p] = next[p];
        if (s->solo ? seq_part_silent(s, p) : seq_part_muted(s, p))   /* (soloed away: as heard) */
            b->mute |= (uint8_t)(1u << p);
    }
    s->mute_hand = 0;                                   /* written: the song's own from now on */
    if (s->song->len < k + 1)
        s->song->len = (uint16_t)(k + 1);
}

static int song_plays(const seq_t *s) { return s->song_on && s->song && (s->song_rec || s->song->len); }

/* the bar's end (the 909 wrapping), or the start: cues, the chain or the song decide each
 * part's next pattern. Returns the parts whose pattern changed (bit t). */
static uint32_t bar_end(seq_t *s, int start)
{
    uint8_t next[NTRACKS];
    uint32_t changed = 0;
    int t, cued = 0;
    for (t = 0; t < NTRACKS; t++)
        next[t] = s->ppat[t];
    if (song_plays(s) && !s->song_rec) {               /* the song: its next bar (looping), or this one again */
        int k = start ? s->song_start : s->song_pos + 1;
        if (!start && s->song_rep > 1 && s->song_pos < s->song->len) {
            k = s->song_pos;
            s->song_rep--;
        } else {
            if (k >= s->song->len)
                k = 0;
            s->song_rep = (uint8_t)SONG_REP(&s->song->bar[k]);
        }
        s->song_pos = (uint16_t)k;
        song_read(s, k, next);
        for (t = 0; t < NTRACKS; t++)
            s->pcue[t] = 0xFF;
    } else {
        for (t = 0; t < NTRACKS; t++)
            if (s->pcue[t] < NPAT) {
                next[t] = s->pcue[t];
                s->pcue[t] = 0xFF;
                cued = 1;
            }
        if (!cued && !start && s->chain_a != s->chain_b) {
            int a = s->chain_a < s->chain_b ? s->chain_a : s->chain_b;
            int b = s->chain_a < s->chain_b ? s->chain_b : s->chain_a, c = s->ppat[TRK_DRUM];
            c = (c < a || c >= b) ? a : c + 1;
            for (t = 0; t < NTRACKS; t++)
                next[t] = (uint8_t)c;
        }
        if (song_plays(s)) {                           /* recording: what plays is the song */
            int k = start ? s->song_start : s->song_pos + 1;
            if (k >= NSONG) {
                s->song_rec = 0;                       /* full */
            } else {
                if (start && k < s->song->len)         /* overdub from where the song is */
                    song_read(s, k, next);
                s->song_pos = (uint16_t)k;
                song_write(s, k, next);
            }
        }
    }
    for (t = 0; t < NTRACKS; t++)
        if (next[t] != s->ppat[t]) {
            s->ppat[t] = next[t];
            changed |= 1u << t;
        }
    return changed;
}

static void auto_mutate(seq_t *s, int b)
{
    bpart_t *bp = bpart(s, b);
    seq_track_t *tr = &s->t[TRK_BASS0 + b];
    tr->bars++;
    if (!in_shadow && bp->gen.mutate_bars && tr->bars % bp->gen.mutate_bars == 0)
        tb3po_mutate(bp, &s->mut_rng[b]);
}

static int next_pat(const seq_t *s, int t);
/* the hits of track t's next step that play before it (negative micro-timing): queued now, from this step */
static void look_early(seq_t *s, int t, int p, const uint8_t *lens, uint32_t L, const seq_sink_t *o)
{
    int np = next_pos(s, t, p, 0), v, nv = is_drum(t) ? NDRUM : 1;
    uint32_t bit = 1u << (np & 31);
    if (np == 0 && next_pat(s, t) != s->ppat[t])
        return;                                      /* a new pattern comes: its step 1 plays on time */
    for (v = 0; v < nv; v++) {
        int tm, mic, len = seq_dlen(lens, v), q = len ? seq_dstep(s->t[t].n + 1, len) : np;
        uint32_t early;
        seq_ev_t *e;
        if (is_drum(t)) {
            const dpart_t *d = dpart(s, t);
            if (!sm_get(d->hit[v], q) || hit_off(seq_silent(s), t, v))
                continue;
        } else if (bstep_gate(&bpart(s, t - TRK_BASS0)->step[np]) == G_REST)
            continue;
        tm = o->steptime(o->ctx, t, v, q);
        if ((mic = STEPTIME_MICRO(tm)) >= 0)
            continue;
        early = L / 48u * (uint32_t)-mic;
        e = ev_new(s->t[t].to_next > early ? s->t[t].to_next - early : 0);
        if (!e)
            continue;
        if (is_drum(t)) {
            const dpart_t *d = dpart(s, t);
            e->kind = EV_DRUM_EARLY;
            {
                int acc = (d->accent[np >> 5] & bit) != 0 || STEPTIME_ACC(tm), vel = STEPTIME_VEL(tm);
                e->vel = (uint8_t)(vel ? (int)(hit_vel(s, vel, acc) * 255.0f + 0.5f) : acc ? 255 : s->accent_q7 * 2);
            }
        } else
            e->kind = EV_BASS_STEP;
        e->t = (uint8_t)(is_drum(t) ? t : t - TRK_BASS0);
        e->v = (uint8_t)v;
        e->step = (uint8_t)q;
        e->rsv = 1;                                  /* early: its condition and locks first */
        early_pend[t] |= 1u << v;
    }
}

int seq_wraps(const seq_t *s, int t, int p)
{
    return p == 0 || (is_bass(t) && s->pat[s->ppat[t]].bass[t - TRK_BASS0].dir == DIR_REV && p == seq_part_len(s, t) - 1);
}

/* fire track t's next step now; returns the parts whose pattern changed (the 909 wrapping) */
static uint32_t fire_step(seq_t *s, int t, const seq_sink_t *o)
{
    seq_track_t *tr = &s->t[t];
    int rate = part_rate(s, t), p, wrapped;
    uint32_t changed = 0;
    uint32_t L = seq_step_q8(s, rate);
    if (tr->nstep < 255u)
        tr->nstep++;
    uint32_t carry = tr->to_next < 256u ? tr->to_next : 0;   /* the step was due this far into the sample: keep it */
    int bass = is_bass(t);
    const uint8_t *lens;
    if (!tr->started) {
        p = (bass && bpart(s, t - TRK_BASS0)->dir == DIR_REV) ? seq_part_len(s, t) - 1 : 0;
        tr->started = 1;
        tr->odd = 0;
        wrapped = 0;
    } else {
        tr->odd ^= 1u;
        tr->n += in_shadow && shadow_rev ? -1 : 1;
        p = next_pos(s, t, tr->pos, 1);
        wrapped = seq_wraps(s, t, p);
    }
    if (wrapped && t == TRK_DRUM && (changed = bar_end(s, 0)) != 0) {
        rate = part_rate(s, t);                       /* the 909's new pattern */
        L = seq_step_q8(s, rate);
        p = 0;
    }
    if (wrapped && bass)
        auto_mutate(s, t - TRK_BASS0);
    if (wrapped && is_drum(t))                       /* (the 303s count theirs in auto_mutate) */
        tr->bars++;
    if (changed & 1u) {                              /* the 909's new pattern: its passes from 1 again, as */
        tr->bars = 0;                                /* restart() does for the others (probability cycles) */
        tr->n = 0;
    }
    tr->pos = (uint8_t)p;
    if (t == TRK_DRUM && p == 0 && !in_shadow)
        rep_bar_start();                             /* (the beat repeat's grid) */
    lens = is_drum(t) && o->dlens ? o->dlens(o->ctx, t) : 0;
    step_n = tr->n;
    if (o->step)                                     /* first: the step's motion and p-locks, which the hit */
        o->step(o->ctx, t, p);                       /* below must hear (a drum takes its tune as it fires) */
    if (is_drum(t))
        fire_drum(s, t, p, lens, L, o);
    else {
        int tm = o->steptime ? o->steptime(o->ctx, t, 0, p) : 0, mic = STEPTIME_MICRO(tm);
        if (mic < 0 && (early_pend[t] & 1u)) {
            early_pend[t] = 0;                       /* it played early, from the step before */
        } else if (mic > 0) {                        /* late: the whole step */
            seq_ev_t *e = ev_new(carry + L / 48u * (uint32_t)mic);
            if (e) {
                e->kind = EV_BASS_STEP;
                e->t = (uint8_t)(t - TRK_BASS0);
                e->step = (uint8_t)p;
            }
        } else
            fire_bass(s, t - TRK_BASS0, p, L, carry, tm, o);
    }
    if (s->ext) {
        tr->to_next = NEVER;                         /* the clock arms the next one */
    } else {
        /* Schedule the next step from this step's grid slot, not from when this step played, so that
         * this step's lateness can't carry over (sequencer.h's Swing paragraph explains why). This step
         * played swing_delay after its slot, so the next slot is L - swing_delay from now, and the next
         * step plays its own swing_delay after that slot. If the tempo more than doubled within the
         * step, that slot is already past: play now, and the grid shifts once by the shortfall. */
        uint32_t slot = L > tr->swing_delay ? L - tr->swing_delay : 0;
        tr->swing_delay = next_swing_delay(s, t, p, rate, L);
        tr->to_next = carry + slot + tr->swing_delay;
        tr->step_len = tr->to_next;                  /* (tap tempo's sync: how far into the step it is) */
        if (o->steptime)
            look_early(s, t, p, lens, L, o);
    }
    return changed;
}

/* parts whose pattern switched: from step 1 (not the 909's), as far into the sample as the 909's own (carry): a sample apart from it, every step
 * after cut the sound twice */
static void restart(seq_t *s, uint32_t parts, uint32_t carry)
{
    int t;
    for (t = 1; t < NTRACKS; t++) {
        if (!(parts >> t & 1u))
            continue;
        s->t[t].started = 0;
        s->t[t].to_next = carry;                     /* at once, on the clock too: this tick is their step 1 (a */
        s->t[t].swing_delay = 0;                     /* NEVER here cancelled the step the tick had armed, and they */
        s->t[t].ext_ticks = 0;                       /* played a tick after the 909 from then on: fm1-x0x#26) */
        s->t[t].bars = 0;
        s->t[t].n = 0;
        s->t[t].pp_dir = 1;
    }
}

static void do_start(seq_t *s, int from_top, const seq_sink_t *o)
{
    int t;
    ev_clear();
    s->clk_wait = 0;                                  /* the first clock from here is the downbeat */
    if (s->clk_n > 8)                                 /* (a sender may start its clock afresh: follow it quickly) */
        s->clk_n = 8;
    if (from_top)
        bar_end(s, 1);                                /* cues, or the song's start bar */
    for (t = 0; t < NTRACKS; t++) {
        seq_track_t *tr = &s->t[t];
        int rate = part_rate(s, t);
        if (from_top) {
            tr->started = 0;
            tr->bars = 0;
            tr->n = 0;
            tr->pp_dir = 1;
        }
        tr->to_off = 0;
        /* Continue on the internal clock as an external clock's first tick would (ext_ticks): treat now
         * as the coming step's grid slot, so that an odd step still plays late by the swing. */
        tr->swing_delay = !s->ext && tr->started ? next_swing_delay(s, t, tr->pos, rate, seq_step_q8(s, rate)) : 0;
        tr->to_next = s->ext ? NEVER : tr->swing_delay;
        tr->ext_ticks = (int16_t)(TICKS_PER_STEP[rate] - 1);   /* the first clock is the downbeat */
        tr->nstep = 0;
    }
    s->clk_to_next = 0;
    s->playing = 1;
    s->fresh = !s->ext;
    s->since_start = 0;
    if (!s->ext && s->send_clock)
        midi(o, from_top ? 0xFA : 0xFB, 0, 0);
}

/* the step before p in this part's direction (a ping-pong turns back at the ends; random stays) */
static int prev_pos(seq_t *s, int t, int p)
{
    seq_track_t *tr = &s->t[t];
    int len = seq_part_len(s, t), dir = is_bass(t) ? bpart(s, t - TRK_BASS0)->dir : DIR_FWD, n;
    if (p >= len)
        p = len - 1;
    switch (dir & 3) {
    case DIR_REV:
        return (p + 1) % len;
    case DIR_PINGPONG:
        if (len == 1)
            return 0;
        n = p - tr->pp_dir;
        if (n >= len || n < 0) {
            tr->pp_dir = (int8_t)-tr->pp_dir;
            n = p - tr->pp_dir;
        }
        return n;
    case DIR_RANDOM:
        return p;
    default:
        return (p - 1 + len) % len;
    }
}

/* a tap: the nearest quarter of the 909's, now. Tapped in a quarter's first half (late), every part
 * goes back as much time as the 909 is into it (in its own steps); in its second half (early), on
 * to the next one, the steps between left out. The step there fires at once. Back at its first step
 * a part starts again (not a wrap: no bar end, no cue, no pass counted twice); on, the 909 wraps
 * as it would have, cues and the song with it. The 303s let go first: the quarter's note plays fresh.
 * The tap is the step's grid slot (swing_delay 0, see Swing), so the parts keep their grid from it. */
static void do_sync(seq_t *s, const seq_sink_t *o)
{
    seq_track_t *d = &s->t[TRK_DRUM];
    int t, q = 24 / TICKS_PER_STEP[part_rate(s, TRK_DRUM)], ql, on, dp;
    float in, e;
    if (!d->started || !d->step_len)
        return;
    ev_clear();
    dp = d->pos < seq_part_len(s, TRK_DRUM) ? d->pos : seq_part_len(s, TRK_DRUM) - 1;
    ql = seq_part_len(s, TRK_DRUM) - (dp - dp % q);   /* the quarter's steps: fewer in a short bar's last */
    ql = ql < q ? ql : q;
    in = (float)(d->step_len - (d->to_next < d->step_len ? d->to_next : d->step_len)) / (float)d->step_len;
    e = (float)(dp % q) + (in < 0.999f ? in : 0.999f);   /* 909 steps into the quarter */
    on = e * 2.0f >= (float)ql;
    for (t = 0; t < NTRACKS; t++) {
        seq_track_t *tr = &s->t[t];
        int len = seq_part_len(s, t), p = tr->pos < len ? tr->pos : len - 1;
        int qt = 24 / TICKS_PER_STEP[part_rate(s, t)], j = (int)(e * (float)qt / (float)q);
        int first = is_bass(t) && (bpart(s, t - TRK_BASS0)->dir & 3) == DIR_REV ? len - 1 : 0;
        if (!tr->started)                            /* (it starts by itself) */
            continue;
        if (is_bass(t))
            bass_release(s, t - TRK_BASS0, o);
        if (on) {                                    /* on to the next quarter: the steps before it unplayed */
            for (j = (int)((float)(ql * qt) / (float)q + 0.5f) - j; --j > 0;) {
                if (t == TRK_DRUM && next_pos(s, t, p, 0) == 0)
                    break;                           /* a 909 shorter than its last quarter: its bar ends now */
                p = next_pos(s, t, p, 1);
                tr->n++;
            }
            tr->pos = (uint8_t)p;
            tr->to_next = 0;
            tr->swing_delay = 0;
            continue;
        }
        tr->n -= j;
        while (j-- > 0)
            p = prev_pos(s, t, p);
        if (p == first) {
            tr->started = 0;
            tr->pp_dir = 1;
        } else {
            tr->pos = (uint8_t)prev_pos(s, t, p);
            tr->n--;
        }
        tr->to_next = 0;
        tr->swing_delay = 0;
    }
}

static void do_stop(seq_t *s, const seq_sink_t *o)
{
    int b, t;
    s->playing = 0;
    ev_clear();
    for (b = 0; b < NBASS; b++)
        bass_release(s, b, o);
    for (t = 0; t < NTRACKS; t++)
        s->t[t].to_next = NEVER;
    if (!s->ext && s->send_clock)
        midi(o, 0xFC, 0, 0);
}

/* The first clock after a Start (or Continue) that came alone. Start played step 1 at once, on the internal clock, as no
 * one could know that a clock would follow; this clock is that step's grid slot, not the next one's. (It armed step 2:
 * everything played a step ahead of the sender from then on.) A part that got further meanwhile waits for the clock. */
static void ext_join(seq_t *s)
{
    int t;
    for (t = 0; t < NTRACKS; t++) {
        seq_track_t *tr = &s->t[t];
        int tps = TICKS_PER_STEP[part_rate(s, t)];
        tr->ext_ticks = -1;                          /* (this clock counts it up to 0) */
        if (tr->nstep) {
            tr->ext_ticks = (int16_t)(-1 - (tr->nstep - 1) * tps);
            tr->to_next = NEVER;
        }                                            /* (none yet: Continue, its step late by the swing, still to come) */
    }
}

/* The external clock, smoothed. Clocks are read once per audio block (512 frames, 11.6 ms) and USB and the sender add
 * their own jitter, so a step played when its clock is read lands up to a block early or late. Instead, fit a straight
 * line through the last clocks (least squares over the first CLK_MEM, then the same gains kept: about two beats) and
 * play each tick when the line says it is due, clk_lag later: as much as the clocks come late, so that a tick has its
 * clock by then. No tick ever plays before its clock has come (a sender that stops on the bar would leave a step too
 * many), none is dropped, and a late one plays at once. The first CLK_LOCK clocks play as they come. */
#define CLK_LOCK 8
#define CLK_MEM 48
#define CLK_OFF (0.006f * FS * 256.0f)                 /* 6 ms: more than a jittery sender's average strays */
static void clk_in(seq_t *s)
{
    uint32_t n = s->ext_pending;
    s->ext_pending -= n;
    for (; n; n--) {
        const float far = 0.025f * FS * 256.0f + 0.25f * (float)s->clk_per;
        float e = -(float)s->clk_next, k, x = 0.0f;       /* e: how late this clock is; x: the line here, from now */
        if (s->clk_n >= CLK_LOCK && (e > far || -e > far)) {
            s->clk_n = CLK_LOCK;                          /* a jump: the grid starts again here, the tempo relearnt */
            s->clk_avg = 0.0f;
        } else if (s->clk_n) {
            s->clk_avg += (e - s->clk_avg) * 0.125f;
            k = 2.0f * (e < 0.0f ? -e : e);               /* (clocks spread evenly over a block: their latest) */
            if (s->clk_n > 1)                             /* (the first spacing is a guess) */
                s->clk_lag += (k - s->clk_lag) * (s->clk_n < CLK_LOCK ? 1.0f / (float)s->clk_n : 1.0f / 64.0f);
            if (s->clk_n > CLK_LOCK && (s->clk_avg > CLK_OFF || -s->clk_avg > CLK_OFF)) {
                s->clk_n = CLK_LOCK;                      /* a new tempo: the old clocks no longer count */
                s->clk_avg = 0.0f;
            }
            if (s->clk_n < CLK_MEM)
                s->clk_n++;
            k = (float)s->clk_n;
            x = -e + e * 2.0f * (2.0f * k - 1.0f) / (k * (k + 1.0f));
            s->clk_per += (int32_t)(e * 6.0f / (k * (k + 1.0f)));
            if (s->clk_per < 200 * 256)                   /* (550 BPM; two clocks in the first block read as 0) */
                s->clk_per = 200 * 256;
        } else {
            s->clk_n = 1;
            s->clk_avg = s->clk_lag = 0.0f;
            s->clk_per = (int32_t)(seq_step_q8(s, RATE_16) / 6u);
        }
        s->clk_next = (int32_t)x + s->clk_per;
        if (s->clk_since < FS) {                      /* the beat's tempo (seq_tempo_steady; two clocks in one block:
                                                       * the second's 0 samples still count as a clock) */
            s->ext_beat += s->clk_since;
            if (++s->ext_nbeat >= 24) {
                float b = s->ext_beat ? (float)FS * 60.0f / (float)s->ext_beat : 0.0f, d = b - s->ext_bpm_steady;
                float lim = s->ext_bpm_steady * 0.004f;
                int side = d > lim ? 1 : -d > lim ? -1 : 0;
                /* past 1.5 % at once; less only when the beat before was off the same way (a clock 1 ms early or late
                 * at a beat's ends reads as 0.4 % and more, but not twice on one side) */
                if (b > 20.0f && (s->ext_bpm_steady <= 0.0f || (side && side == s->ext_side) || d > lim * 3.75f ||
                                  -d > lim * 3.75f)) {
                    s->ext_bpm_steady = b;
                    side = 0;
                }
                s->ext_side = (int8_t)side;
                s->ext_beat = 0;
                s->ext_nbeat = 0;
            }
        } else {                                      /* (a gap: the beat measured again from here) */
            s->ext_beat = 0;
            s->ext_nbeat = 0;
        }
        s->clk_since = 0;
        if (s->clk_wait < 100)
            s->clk_wait++;
    }
}

/* samples (Q8) until the next tick plays; NEVER while it has to wait for a clock */
static uint32_t clk_due(const seq_t *s)
{
    int32_t d;
    if (!s->clk_wait)
        return NEVER;
    if (s->clk_n < CLK_LOCK)
        return 0;
    d = s->clk_next - s->clk_wait * s->clk_per + (int32_t)s->clk_lag;
    return d > 0 ? (uint32_t)d : 0;
}

/* external clock ticks: arm the steps they complete */
static void ext_ticks(seq_t *s, uint32_t n)
{
    int t;
    if (s->fresh && s->playing)
        ext_join(s);
    s->fresh = 0;
    for (; n; n--) {
        if (s->ext_since > 0 && s->ext_since < FS) {  /* tempo: smoothed tick period */
            uint32_t q = s->ext_since << 8;
            s->ext_period = s->clk_n >= CLK_LOCK ? (uint32_t)s->clk_per : s->ext_period ? s->ext_period - (s->ext_period >> 3) + (q >> 3) : q;
            s->ext_bpm = (float)FS * 60.0f * 256.0f / (24.0f * (float)s->ext_period);
        }
        s->ext_since = 0;
        if (!s->playing)
            continue;
        for (t = 0; t < NTRACKS; t++) {
            seq_track_t *tr = &s->t[t];
            int rate = part_rate(s, t), tps = TICKS_PER_STEP[rate];
            if (++tr->ext_ticks < tps)
                continue;
            tr->ext_ticks = 0;
            {
                /* Arm the coming step. This tick marks the step's grid slot, so the step plays
                 * swing_delay after the tick. Set swing_delay as the internal clock does, so that a step
                 * still pending when the clock is lost is undone correctly. */
                uint32_t L = s->ext_period ? s->ext_period * (uint32_t)tps : seq_step_q8(s, rate);
                tr->swing_delay = tr->started ? next_swing_delay(s, t, tr->pos, rate, L) : 0;
                tr->to_next = tr->swing_delay;
            }
        }
    }
}

/* the queued hits now due (ev_new's: late, early and ratchet hits) */
static int fire_events(seq_t *s, const seq_sink_t *o)
{
    int i, fired = 0;
    for (i = 0; i < (int)ev_top; i++) {               /* (ev_top grows if one of them queues another) */
        seq_ev_t *e = &evq[i];
        if (!e->live || e->due >= 256u)
            continue;
        e->live = 0;
        fired = 1;
        switch (e->kind) {
        case EV_DRUM_EARLY:
            if (o->early)
                o->early(o->ctx, e->t, e->v, e->step);
            /* fall through */
        case EV_DRUM:
            drum_out(s, e->t, e->v, (float)e->vel / 255.0f, e->pitch, o);
            break;
        case EV_BASS_STEP: {
            int t = TRK_BASS0 + e->t, tm;
            if (e->rsv && o->early)
                o->early(o->ctx, t, 0, e->step);
            tm = o->steptime ? o->steptime(o->ctx, t, 0, e->step) : 0;
            fire_bass(s, e->t, e->step, seq_step_q8(s, part_rate(s, t)), 0, tm, o);
            break;
        }
        default:                                     /* EV_BASS_RE: a ratchet's note again */
            if (s->t[TRK_BASS0 + e->t].sounding && !(seq_silent(s) & (1u << (MUTE_BASS0 + e->t)))) {
                uint8_t ch = s->ch[TRK_BASS0 + e->t];
                o->bass_on(o->ctx, e->t, e->v, e->vel, 0);
                if (s->send_notes && ch != SEQ_CH_OFF && !(o->arped && o->arped(o->ctx, e->t))) {
                    midi(o, (uint8_t)(0x80 | ch), e->v, 0);
                    midi(o, (uint8_t)(0x90 | ch), e->v, seq_bass_midi_vel(e->vel));
                    s->bass_notes_out[e->t] = e->v;
                }
            }
            break;
        }
    }
    while (ev_top && !evq[ev_top - 1u].live)
        ev_top--;
    return fired;
}

uint32_t seq_until_event(seq_t *s, uint32_t n)
{
    uint32_t m = n, e;
    int t;
    if (s->ext && (e = clk_due(s)) != NEVER && (e >>= 8) < m)
        m = e;
    if (!s->playing)
        return m ? m : 1;
    for (t = 0; t < (int)ev_top; t++)
        if (evq[t].live && (e = evq[t].due >> 8) < m)
            m = e;
    if ((e = rep_until()) < m)
        m = e;

    for (t = 0; t < NTRACKS; t++) {
        if (s->t[t].to_next != NEVER && (e = s->t[t].to_next >> 8) < m)
            m = e;
        if (s->t[t].to_off && (e = s->t[t].to_off >> 8) < m)
            m = e;
    }
    return m ? m : 1;                               /* (MIDI clocks out don't cut the sound: clocks_out) */
}

/* MIDI clock out, 24 a quarter: k samples pass, and the clocks due before their end go out. The sound is not cut at them (a
 * block in two pieces is up to 15 points dearer): what is sent leaves after the audio interrupt either way. */
static void clocks_out(seq_t *s, uint32_t k, const seq_sink_t *o)
{
    uint32_t e, guard = 64u;
    while ((e = s->clk_to_next >> 8) < k && --guard) {
        k -= e;
        midi(o, 0xF8, 0, 0);
        s->clk_to_next = (s->clk_to_next & 255u) + seq_step_q8(s, RATE_16) / 6u;
    }
    s->clk_to_next -= k << 8;
}
static void advance(seq_t *s, uint32_t k, const seq_sink_t *o)
{
    int t, guard;
    uint32_t dq = k << 8;
    s->ext_since += k;
    s->clk_since += k;
    if (s->ext)
        s->clk_next -= (int32_t)dq;
    if (s->fresh && (s->since_start += k) > FS / 2u)
        s->fresh = 0;                               /* on its own by now: a clock joins it where it is */
    if (s->ext_pending) {
        if (!s->ext) {                              /* the first clock: the time before it is no clock's length (it */
            s->ext_since = FS;                      /* made the swing of the first bars several steps long) */
            s->ext_period = 0;
            s->clk_since = FS;
        }
        s->ext = 1;
    } else if (s->ext && s->ext_since > FS / 2u) {    /* clock gone for 0.5 s: back to internal */
        s->ext = 0;
        s->clk_n = 0;
        s->clk_wait = 0;
        s->ext_bpm_steady = 0.0f;                   /* (the next clock is measured afresh) */
        s->ext_beat = 0;
        s->ext_nbeat = 0;
        for (t = 0; t < NTRACKS; t++)
            if (s->playing && s->t[t].to_next == NEVER) {
                s->t[t].to_next = 0;
                s->t[t].swing_delay = 0;
            }
    }
    if (s->req_stop && (!s->ext || !s->clk_wait || s->req_start || s->req_cont)) {   /* (a tick that has come plays first) */
        s->req_stop = 0;
        if (s->playing)
            do_stop(s, o);
    }
    if (s->req_start) {
        s->req_start = 0;
        do_start(s, 1, o);
    }
    if (s->req_cont) {
        s->req_cont = 0;
        do_start(s, 0, o);
    }
    if (s->req_sync) {
        s->req_sync = 0;
        if (s->playing && !s->ext)
            do_sync(s, o);
    }
    if (s->ext) {
        uint32_t n = 0;
        clk_in(s);
        for (; clk_due(s) < 256u; n++)
            s->clk_wait--;
        if (n)
            ext_ticks(s, n);
    }
    if (!s->playing) {
        if (!s->ext)
            s->clk_to_next = 0;
        for (t = 0; t < NTRACKS; t++)                /* stopped: a cue takes effect at once */
            if (s->pcue[t] < NPAT) {
                s->ppat[t] = s->pcue[t];
                s->pcue[t] = 0xFF;
            }
        return;
    }
    for (t = 0; t < NTRACKS; t++) {                 /* move time */
        seq_track_t *tr = &s->t[t];
        if (tr->to_next != NEVER)
            tr->to_next = tr->to_next > dq ? tr->to_next - dq : 0;
        if (tr->to_off)
            tr->to_off = tr->to_off > dq ? tr->to_off - dq : 1;   /* 1: due, still "set" */
    }
    if (!s->ext && s->send_clock)
        clocks_out(s, k, o);                        /* those before the end of this stretch, in their order with its notes */
    for (t = 0; t < (int)ev_top; t++)
        if (evq[t].live)
            evq[t].due = evq[t].due > dq ? evq[t].due - dq : 0;
    /* fire what is due; the drum part first, since its wrap may switch the pattern */
    for (guard = 0; guard < 8; guard++) {
        int fired = 0;
        for (t = 0; t < NTRACKS; t++) {
            seq_track_t *tr = &s->t[t];
            if (tr->to_off && tr->to_off < 256u) {    /* gate falls (before a new step at the same time) */
                bass_release(s, t - TRK_BASS0, o);
                fired = 1;
            }
            if (tr->to_next < 256u) {
                const uint32_t at = tr->to_next, ch = fire_step(s, t, o);
                if (ch)
                    restart(s, ch, at);                   /* a part's new pattern starts on step 1 */
                fired = 1;
            }
        }
        fired |= fire_events(s, o);
        if (!fired)
            break;
    }
    if (!s->ext && s->send_clock && s->clk_to_next < 256u) {     /* (one at the very end: after the notes there) */
        midi(o, 0xF8, 0, 0);
        s->clk_to_next += seq_step_q8(s, RATE_16) / 6u;
    }
}

void seq_start(seq_t *s) { s->req_start = 1; }
void seq_stop(seq_t *s)
{
    /* Cancel older requests when Stop arrives, not newer Start/Continue
     * requests when this Stop is processed at the next audio update. */
    s->req_start = s->req_cont = 0;
    s->req_stop = 1;
    s->stops++;
}
void seq_continue(seq_t *s) { s->req_cont = 1; }
void seq_sync(seq_t *s) { s->req_sync = 1; }
void seq_ext_clock(seq_t *s) { s->ext_pending++; }
void seq_cue(seq_t *s, int p)
{
    int t;
    if (p >= 0 && p < NPAT)
        for (t = 0; t < NTRACKS; t++)
            s->pcue[t] = (uint8_t)p;
}
void seq_cue_part(seq_t *s, int t, int p)
{
    if (t >= 0 && t < NTRACKS && p >= 0 && p < NPAT)
        s->pcue[t] = (uint8_t)p;
}
int seq_cue_of(const seq_t *s, int t) { return s->pcue[t] < NPAT ? s->pcue[t] : -1; }
int seq_next_step(seq_t *s, int t, int p) { return next_pos(s, t, p, 0); }
int seq_phase(const seq_t *s, int t)
{
    const seq_track_t *tr = &s->t[t];
    const uint32_t L = tr->step_len, to = tr->to_next;
    float q;
    if (to != NEVER) {
        q = L ? 1.0f - (float)to / (float)L : 0.0f;
    } else {                                         /* on a clock: its ticks into the step, and the time since the last */
        const int tk = TICKS_PER_STEP[part_rate(s, t)];
        const float in = s->ext_period ? (float)s->ext_since * 256.0f / (float)s->ext_period : 0.0f;
        q = ((float)(tr->ext_ticks > 0 ? tr->ext_ticks : 0) + (in < 1.0f ? in : 1.0f)) / (float)tk;
    }
    return q <= 0.0f ? 0 : q >= 0.99f ? 47 : (int)(q * 48.0f);
}
void seq_chain(seq_t *s, int a, int b)
{
    s->chain_a = (uint8_t)a;
    s->chain_b = (uint8_t)b;
}

/* LST: part t's pattern changes at the next bar end (a cue, the chain, the song's next bar) and the pass
 * playing now is its last before it. The 909's pass is the bar; another part's pass is its last when
 * what is left of it reaches the bar's end (a part shorter than the bar plays several passes in it). */
static int next_pat(const seq_t *s, int t)       /* the pattern part t plays after this bar */
{
    int next = s->ppat[t];
    if (song_plays(s) && !s->song_rec) {
        int k = s->song_rep > 1 ? s->song_pos : s->song_pos + 1;
        if (k >= s->song->len)
            k = 0;
        next = s->song->bar[k].pat[t] < NPAT ? s->song->bar[k].pat[t] : 0;
    } else if (s->pcue[t] < NPAT) {
        next = s->pcue[t];
    } else if (s->chain_a != s->chain_b) {
        int a = s->chain_a < s->chain_b ? s->chain_a : s->chain_b;
        int b = s->chain_a < s->chain_b ? s->chain_b : s->chain_a, c = s->ppat[TRK_DRUM];
        next = (c < a || c >= b) ? a : c + 1;
    }
    return next;
}

static int reaches_end(seq_t *s, int t, int left)   /* left more steps of part t's, after this one, reach the bar's end */
{
    int len9, left9;
    uint32_t q, q9;
    len9 = seq_part_len(s, TRK_DRUM);
    left9 = len9 - 1 - (s->t[TRK_DRUM].pos < len9 ? s->t[TRK_DRUM].pos : len9 - 1);
    q = seq_step_q8(s, part_rate(s, t)) >> 8;
    q9 = seq_step_q8(s, part_rate(s, TRK_DRUM)) >> 8;
    return (uint32_t)(left + 1) * q >= (uint32_t)left9 * q9 + q9 / 2u;
}
int seq_part_last(seq_t *s, int t)
{
    int len;
    if (t < 0 || t >= NTRACKS || next_pat(s, t) == s->ppat[t])
        return 0;
    if (t == TRK_DRUM)
        return 1;
    len = seq_part_len(s, t);
    return reaches_end(s, t, len - 1 - (s->t[t].pos < len ? s->t[t].pos : len - 1));
}
int seq_drum_last(seq_t *s, int k, int len, int32_t n)
{
    /* (n is the part's step now, or the one after it when its hit plays early: that much is left as well) */
    return next_pat(s, k) != s->ppat[k] && reaches_end(s, k, len - 1 - seq_dstep(n, len) + (int)(n - s->t[k].n));
}

/* ------------------------------------------------------------ beat repeat --- */
enum { RL_DRUM, RL_BON, RL_BOFF, RL_STEP, RL_KEY };
typedef struct {
    uint32_t at;                      /* rep.clock when it was heard */
    uint8_t kind, a, b, c;            /* RL_BON: a = the 303 | its velocity << 1 */
} rlog_t;
#define RLOG_N 640                    /* about two busy bars */
typedef struct {
    rlog_t log[RLOG_N];
    uint32_t clock;                   /* samples since PLAY */
    uint32_t bar_t;                   /* clock at the 909's step 1 */
    uint16_t w, n;                    /* the log's next slot, and how many it holds */
    uint8_t phase;                    /* 0 off, 1 live (filling), 2 looping */
    uint8_t len, fall;
    uint32_t mask;                    /* the parts it repeats (bit t) */
    uint32_t anchor;                  /* the beat's start at the press */
    uint32_t start, L;                /* the window: clock, samples */
    uint32_t pos;                     /* samples into the window */
    uint16_t idx;                     /* the next log entry to replay (in log order: 0 = oldest) */
    uint16_t wraps;
    uint8_t bass_on[NBASS];           /* the replay holds a 303 note */
    volatile uint8_t req, req_on, req_len, req_fall, req_back, req_new;   /* from the main loop */
    volatile uint32_t req_mask;
    uint8_t back;                     /* JUMP BACK: the window is the two beats before the press */
    /* the shadow sequencer (HALF-TIME, DOUBLE-TIME, SEQ REVERSE) */
    seq_t shd;
    uint8_t shd_mode, shd_req, shd_req_mode, wrap_shadow;
    uint32_t shd_mask, shd_req_mask;
} rep_t;
static rep_t rep SEQ_NOINIT;
static const seq_sink_t *rep_real;
static seq_t *rep_seq;

static void rep_reset(void)
{
    uint8_t *z = (uint8_t *)&rep;
    uint32_t i;
    for (i = 0; i < sizeof rep; i++)
        z[i] = 0;
}
static void rep_bar_start(void)
{
    rep.bar_t = rep.clock;
    if (rep_real && rep_real->bar)
        rep_real->bar(rep_real->ctx);
}

/* the log, oldest first: entry j */
static rlog_t *rlog_at(int j) { return &rep.log[(rep.w + RLOG_N - rep.n + j) % RLOG_N]; }
static void rlog_put(int kind, int a, int b, int c)
{
    rlog_t *e;
    if (rep.phase == 2 || rep.wrap_shadow)
        return;                       /* looping: the window is kept as it is (and the shadow's is not logged) */
    e = &rep.log[rep.w];
    e->at = rep.clock;
    e->kind = (uint8_t)kind;
    e->a = (uint8_t)a;
    e->b = (uint8_t)b;
    e->c = (uint8_t)c;
    rep.w = (uint16_t)((rep.w + 1) % RLOG_N);
    if (rep.n < RLOG_N)
        rep.n++;
}
static int rep_muted(int t)            /* part t's output, from the sequencer advancing now, unheard */
{
    if (rep.wrap_shadow)
        return !(rep.shd_mask >> t & 1u);              /* the shadow: only its own parts */
    return (rep.phase == 2 && (rep.mask >> t & 1u)) || (rep.shd_mode && (rep.shd_mask >> t & 1u));
}
static int bass_part(int b) { return TRK_BASS0 + b; }

/* the sink seq_advance gives the parts: what they send is logged, and while looping, the repeated parts' is not
 * heard (the ghost playhead) */
static int w_drum(void *x, int k, int v, float vel)
{
    int ok;
    (void)x;
    if (rep_muted(k))
        return 0;
    ok = rep_real->drum(rep_real->ctx, k, v, vel);
    if (ok)
        rlog_put(RL_DRUM, k, v, (int)(vel * 255.0f));
    return ok;
}
static int w_drum_x(void *x, int k, int v, float vel, int pitch)
{
    int ok;
    (void)x;
    if (rep_muted(k))
        return 0;
    ok = rep_real->drum_x ? rep_real->drum_x(rep_real->ctx, k, v, vel, pitch) : rep_real->drum(rep_real->ctx, k, v, vel);
    if (ok)
        rlog_put(RL_DRUM, k, v, (int)(vel * 255.0f));
    return ok;
}
static int w_key(void *x, int k, float vel, int again)
{
    int ok;
    (void)x;
    if (rep_muted(k) || !rep_real->key)
        return 0;
    ok = rep_real->key(rep_real->ctx, k, vel, again);
    if (ok)
        rlog_put(RL_KEY, k, 0, (int)(vel * 255.0f));
    return ok;
}
static void w_bon(void *x, int b, int note, int acc, int sl)
{
    (void)x;
    if (rep_muted(bass_part(b)))
        return;
    rep_real->bass_on(rep_real->ctx, b, note, acc, sl);
    if (!rep_real->cond_ok || rep_real->cond_ok(rep_real->ctx, bass_part(b), 0))
        rlog_put(RL_BON, b | STEP_VEL(acc) << 1, note, STEP_FLAG(acc) | (sl ? 2 : 0));
    else
        rlog_put(RL_BOFF, b, 0, 0);   /* (its condition said no: a rest) */
}
static void w_boff(void *x, int b)
{
    (void)x;
    if (rep_muted(bass_part(b)))
        return;
    rep_real->bass_off(rep_real->ctx, b);
    rlog_put(RL_BOFF, b, 0, 0);
}
static void w_midi(void *x, uint8_t st, uint8_t d1, uint8_t d2)
{
    (void)x;
    if ((st & 0xE0) == 0x80) {        /* a note of a part not heard: not sent either */
        int t;
        for (t = 0; t < NTRACKS; t++)
            if (rep_muted(t) && rep_seq->ch[t] == (st & 15))
                return;
    } else if (rep.wrap_shadow)
        return;                       /* (the clock and transport are the sequencer's own) */
    if (rep_real->midi)
        rep_real->midi(rep_real->ctx, st, d1, d2);
}
static void w_step(void *x, int t, int p)
{
    (void)x;
    if (rep_muted(t))
        return;
    if (t < NKIT)
        seq_count[t] = step_n;
    if (rep_real->step)
        rep_real->step(rep_real->ctx, t, p);
    rlog_put(RL_STEP, t | ((int)(step_n >> 8 & 31) << 3), p, (int)(step_n & 255));   /* (13 bits of its count) */
}
static int w_steptime(void *x, int t, int v, int p)
{
    (void)x;
    if (!rep_real->steptime)
        return 0;
    p = rep_real->steptime(rep_real->ctx, t, v, p);
    return rep.wrap_shadow ? p & ~0xFFFF : p;      /* (the shadow keeps the velocities only) */
}
static void w_early(void *x, int t, int v, int p)
{
    (void)x;
    if (!rep_muted(t) && rep_real->early)
        rep_real->early(rep_real->ctx, t, v, p);
}
static int w_arped(void *x, int b)
{
    (void)x;
    return rep_real->arped && rep_real->arped(rep_real->ctx, b);
}
static const uint8_t *w_dlens(void *x, int k)
{
    (void)x;
    return rep_real->dlens ? rep_real->dlens(rep_real->ctx, k) : 0;
}
static const seq_sink_t WRAP = {w_drum, w_bon, w_boff, w_midi, w_step, 0, w_steptime, w_early, w_drum_x,
                                0, 0, 0, 0, w_arped, w_dlens, w_key};

/* the window's length in samples */
static uint32_t rep_len_of(seq_t *s, int len)
{
    static const uint8_t NUM[NREP] = {0, 8, 4, 2, 4, 1, 2, 1}, DEN[NREP] = {1, 1, 1, 1, 3, 1, 3, 2};
    uint32_t q16 = seq_step_q8(s, RATE_16);
    if (len <= REP_BAR)
        return (seq_step_q8(s, part_rate(s, TRK_DRUM)) >> 8) * (uint32_t)seq_part_len(s, TRK_DRUM);
    return q16 / 256u * NUM[len] / DEN[len];
}
/* the window for length len: as long as a beat or shorter, from the press's beat; longer, on its own grid */
static void rep_window(seq_t *s, int len)
{
    uint32_t L = rep_len_of(s, len), beat = seq_step_q8(s, RATE_16) / 256u * 4u, abs_play;
    uint32_t start = rep.anchor;
    if (L < 1)
        L = 1;
    if (L > beat)
        start = rep.bar_t + (rep.anchor - rep.bar_t) / L * L;
    abs_play = rep.phase == 2 ? rep.start + rep.pos : rep.clock;   /* what is heard now */
    rep.len = (uint8_t)len;
    rep.L = L;
    rep.start = start;
    if (start + L > rep.clock) {      /* not all heard yet: live until it is */
        rep.phase = 1;
        rep.pos = rep.clock - start;
    } else {
        rep.phase = 2;
        rep.pos = abs_play >= start ? (abs_play - start) % L : 0;
        rep.idx = 0;
        while (rep.idx < rep.n && rlog_at(rep.idx)->at < start + rep.pos)
            rep.idx++;
    }
}
static void rep_bass_off(int b)
{
    if (rep.bass_on[b]) {
        rep_real->bass_off(rep_real->ctx, b);
        rep.bass_on[b] = 0;
    }
}
static void rep_stop(seq_t *s)
{
    int b;
    for (b = 0; b < NBASS; b++)
        if (rep.mask >> bass_part(b) & 1u) {
            rep_bass_off(b);
            s->t[bass_part(b)].sounding = 0;   /* the ghost's next note sounds fresh (a TIE too) */
            s->t[bass_part(b)].held_note = 0;
            rep_real->bass_off(rep_real->ctx, b);
        }
    rep.phase = 0;
}
/* the main loop's requests, at a block's start */
static void rep_requests(seq_t *s)
{
    if (!rep.req)
        return;
    rep.req = 0;
    rep.fall = rep.req_fall;
    if (!rep.req_on || !s->playing) {
        if (rep.phase)
            rep_stop(s);
        return;
    }
    if (rep.phase && rep.req_new)     /* another effect of the repeat's: from the live playhead */
        rep_stop(s);
    rep.req_new = 0;
    if (!rep.phase) {                 /* a press: the beat playing now */
        uint32_t beat = seq_step_q8(s, RATE_16) / 256u * 4u;
        rep.mask = rep.req_mask;
        rep.anchor = rep.bar_t + (beat ? (rep.clock - rep.bar_t) / beat * beat : 0);
        rep.wraps = 0;
        rep.back = rep.req_back;
    }
    if (rep.back) {                   /* JUMP BACK: the two beats before this one, at once */
        uint32_t beat = seq_step_q8(s, RATE_16) / 256u * 4u;
        rep.L = 2u * beat;
        rep.start = rep.anchor > rep.L ? rep.anchor - rep.L : 0;
        rep.phase = 2;
        rep.pos = 0;
        rep.idx = 0;
        while (rep.idx < rep.n && rlog_at(rep.idx)->at < rep.start)
            rep.idx++;
        return;
    }
    rep_window(s, rep.req_len);
}

/* the shadow sequencer: a copy of the sequencer as it is, its times scaled, that plays the parts in its mask */
static void shadow_requests(seq_t *s)
{
    int t, b;
    if (!rep.shd_req)
        return;
    rep.shd_req = 0;
    if (rep.shd_mode) {               /* off: its 303s let go, the sequencer's next notes fresh */
        for (b = 0; b < NBASS; b++)
            if (rep.shd_mask >> bass_part(b) & 1u) {
                rep_real->bass_off(rep_real->ctx, b);
                s->t[bass_part(b)].sounding = 0;
                s->t[bass_part(b)].held_note = 0;
            }
        rep.shd_mode = 0;
    }
    if (!rep.shd_req_mode || !s->playing)
        return;
    rep.shd = *s;
    rep.shd.song_on = rep.shd.song_rec = 0;
    rep.shd.chain_a = rep.shd.chain_b = 0;
    rep.shd.send_clock = 0;
    rep.shd.ext = 0;
    rep.shd.ext_pending = 0;
    rep.shd.req_start = rep.shd.req_stop = rep.shd.req_cont = rep.shd.req_sync = 0;
    for (t = 0; t < NTRACKS; t++) {
        seq_track_t *tr = &rep.shd.t[t];
        rep.shd.pcue[t] = 0xFF;
        if (rep.shd_req_mode == SHADOW_HALF) {        /* what is left of each step: twice as long */
            tr->to_next = tr->to_next == NEVER ? NEVER : tr->to_next * 2u;
            tr->to_off *= 2u;
            tr->swing_delay *= 2u;
            tr->step_len *= 2u;
        } else if (rep.shd_req_mode == SHADOW_DOUBLE) {
            tr->to_next = tr->to_next == NEVER ? NEVER : tr->to_next / 2u;
            tr->to_off = tr->to_off ? tr->to_off / 2u + 1u : 0;
            tr->swing_delay /= 2u;
            tr->step_len /= 2u;
        }
    }
    rep.shd_mode = rep.shd_req_mode;
    rep.shd_mask = rep.shd_req_mask;
}
static void shadow_advance(seq_t *s, uint32_t k)
{
    float f = rep.shd_mode == SHADOW_HALF ? 0.5f : rep.shd_mode == SHADOW_DOUBLE ? 2.0f : 1.0f;
    if (!rep.shd_mode)
        return;
    rep.shd.bpm = seq_tempo(s) * f;
    rep.shd.send_notes = s->send_notes;
    rep.shd.mute = s->mute;
    rep.shd.vmute = s->vmute;
    rep.shd.solo = s->solo;
    rep.shd.drop = s->drop;
    rep.wrap_shadow = 1;
    in_shadow = 1;
    shadow_rev = rep.shd_mode == SHADOW_REV;
    advance(&rep.shd, k, &WRAP);
    rep.wrap_shadow = 0;
    in_shadow = 0;
}
/* replay what is due (the window's log entries up to pos) */
static void rep_play(seq_t *s)
{
    while (rep.idx < rep.n) {
        rlog_t *e = rlog_at(rep.idx);
        int dn = (int)rep.wraps * (int)rep.fall;
        if (e->at >= rep.start + rep.L)
            { rep.idx = rep.n; break; }   /* past the window */
        if (e->at > rep.start + rep.pos)
            break;
        rep.idx++;
        if (e->at < rep.start)
            continue;
        switch (e->kind) {
        case RL_DRUM:
            if (!(rep.mask >> e->a & 1u))
                break;
            if (seq_silent(s) >> (e->a * NDRUM + e->b) & 1u) {   /* muted since: as in drum_out */
                if (!e->b && rep_real->key)
                    rep_real->key(rep_real->ctx, e->a, (float)e->c / 255.0f, 1);
                break;
            }
            if (rep_real->hit)
                rep_real->hit(rep_real->ctx, e->a, e->b, (float)e->c / 255.0f, -dn);
            if (s->send_notes && s->ch[e->a] != SEQ_CH_OFF) {
                midi(rep_real, (uint8_t)(0x90 | s->ch[e->a]), GM_DRUM[e->a][e->b], (uint8_t)(e->c >> 1));
                midi(rep_real, (uint8_t)(0x80 | s->ch[e->a]), GM_DRUM[e->a][e->b], 0);
            }
            break;
        case RL_KEY:
            if ((rep.mask >> e->a & 1u) && rep_real->key)
                rep_real->key(rep_real->ctx, e->a, (float)e->c / 255.0f, 1);
            break;
        case RL_BON: {
            int note = (int)e->b - dn, b = e->a & 1;
            if (!(rep.mask >> bass_part(b) & 1u) || !rep_real->bass_raw)
                break;
            if (seq_silent(s) >> (MUTE_BASS0 + b) & 1u) {
                rep_bass_off(b);
                break;
            }
            note = note < 0 ? 0 : note;
            rep_real->bass_raw(rep_real->ctx, b, note, STEP_ON(e->c & 1, e->a >> 1), (e->c & 2) && rep.bass_on[b]);
            rep.bass_on[b] = 1;
            break;
        }
        case RL_BOFF:
            if (rep.mask >> bass_part(e->a) & 1u)
                rep_bass_off(e->a);
            break;
        default: {                    /* RL_STEP: its locks and motion, the screen's playhead */
            int t = e->a & 7;
            if (!(rep.mask >> t & 1u) || !rep_real->step)
                break;
            if (t < NKIT) {           /* its count: the last one before now with those 13 bits */
                int32_t now = s->t[t].n, n = (now & ~0x1FFF) | (e->a >> 3) << 8 | e->c;
                seq_count[t] = n > now && now >= 0x2000 ? n - 0x2000 : n;
            }
            rep_real->step(rep_real->ctx, t, e->b);
            break;
        }
        }
    }
}
static uint32_t rep_until(void)
{
    uint32_t m = rep.phase == 2 ? rep.L - rep.pos : 0xFFFFFFFFu, e;
    int t;
    if (rep.shd_mode)
        for (t = 0; t < NTRACKS; t++) {
            if (rep.shd.t[t].to_next != NEVER && (e = rep.shd.t[t].to_next >> 8) < m)
                m = e;
            if (rep.shd.t[t].to_off && (e = rep.shd.t[t].to_off >> 8) < m)
                m = e;
        }
    if (rep.phase == 2 && rep.idx < rep.n) {
        rlog_t *e = rlog_at(rep.idx);
        if (e->at < rep.start + rep.L && e->at > rep.start + rep.pos && e->at - rep.start - rep.pos < m)
            m = e->at - rep.start - rep.pos;
    }
    return m ? m : 1;
}

void seq_advance(seq_t *s, uint32_t k, const seq_sink_t *o)
{
    int was = s->playing;
    rep_real = o;
    rep_seq = s;
    rep_requests(s);
    shadow_requests(s);
    advance(s, k, &WRAP);
    if (!s->playing) {
        if (was || rep.phase || rep.shd_mode) {
            int b;
            if (rep.shd_mode || rep.phase == 2)   /* a 303 note the repeat or the shadow holds: let go */
                for (b = 0; b < NBASS; b++)
                    o->bass_off(o->ctx, b);
            rep_reset();              /* stopped: the log and the repeat start again with PLAY */
        }
        return;
    }
    shadow_advance(s, k);
    if (!was)
        rep.clock = 0;
    else
        rep.clock += k;
    if (rep.phase == 1 && rep.clock >= rep.start + rep.L) {   /* the window is complete: loop it */
        rep.phase = 2;
        rep.pos = 0;
        rep.idx = 0;
        while (rep.idx < rep.n && rlog_at(rep.idx)->at < rep.start)
            rep.idx++;
    } else if (rep.phase == 2) {
        rep.pos += k;
        if (rep.pos >= rep.L) {       /* again from the window's start */
            int b;
            rep.pos -= rep.L;
            rep.wraps++;
            for (b = 0; b < NBASS; b++)
                if (rep.mask >> bass_part(b) & 1u)
                    rep_bass_off(b);
            rep.idx = 0;
            while (rep.idx < rep.n && rlog_at(rep.idx)->at < rep.start)
                rep.idx++;
        }
    }
    if (rep.phase == 2)
        rep_play(s);
}

void seq_repeat(seq_t *s, int on, uint32_t mask, int len)
{
    (void)s;
    rep.req_back = 0;
    rep.req_new = (uint8_t)(on != 0);
    rep.req_on = (uint8_t)(on != 0);
    rep.req_mask = mask;
    rep.req_len = (uint8_t)(len < 0 ? 0 : len >= NREP ? NREP - 1 : len);
    rep.req = 1;
}
void seq_repeat_len(seq_t *s, int len)
{
    (void)s;
    rep.req_len = (uint8_t)(len < 0 ? 0 : len >= NREP ? NREP - 1 : len);
    if (rep.phase || rep.req_on)
        rep.req = 1;
}
void seq_repeat_fall(seq_t *s, int semis)
{
    (void)s;
    rep.req_fall = (uint8_t)(semis < 0 ? 0 : semis > 12 ? 12 : semis);
    rep.req = 1;
}
int seq_repeat_state(const seq_t *s) { (void)s; return rep.phase; }

void seq_jump_back(seq_t *s, int on, uint32_t mask)
{
    (void)s;
    rep.req_back = rep.req_new = (uint8_t)(on != 0);
    rep.req_on = (uint8_t)(on != 0);
    rep.req_mask = mask;
    rep.req = 1;
}
void seq_swing_override(seq_t *s, int swing)
{
    (void)s;
    swing_ovr = (int16_t)(swing < 0 ? -1 : swing > 100 ? 100 : swing);
}
void seq_shadow(seq_t *s, int mode, uint32_t mask)
{
    (void)s;
    rep.shd_req_mode = (uint8_t)mode;
    rep.shd_req_mask = mask;
    rep.shd_req = 1;
}
