/* SPDX-License-Identifier: GPL-3.0-only */
/* ReBorn-1's live layer (docs/PERFORMANCE_PROPOSAL.md), included by ui.c. Its screens: PUNCH (FX held, or tapped to stay),
 * SCENES (SEL twice), LIVE's black keys.
 *
 *   PUNCH        every black and white key and OCT- / OCT+ is a punch-in effect (keys.c's PUNCH_B, PUNCH_W): held = on, a
 *                double tap or LATCH (SEL) keeps it on. SEL lets go of all of it at once, the filter too (live_let_go);
 *                with nothing on it is LATCH. FX held + SELECT: the filter springs back to OFF as FX comes up. KNOB 1 REPEAT's length, KNOB 2 and 3 the last effect's two values,
 *                KNOB 4 the delay's feedback, which goes back as the last finger comes off; ALGORITHM which parts they hit: ALL, DRUMS, BASSES, or one
 *   LIVE         black 1-4 mute (a tap toggles, a hold is momentary), 5 FILL (held while held, a tap for the next bar, a
 *                double tap latches), 6-9 solo (as the mutes), 10 tap tempo, 11 QUANTISE: mutes wait for the bar's end
 *   HOME + SEL   everything back, from any screen (live_all_back): effects, filter, mutes, solos, FILL, held arpeggios;
 *                with QUANTISE as the bar starts
 *   SCENES       KEEP A, KEEP B: the sound as it is (over one that is kept: held for half a second); KNOB 1 crossfades; RELOAD: every effect off, mutes and solos off, the
 *                sound as last saved, one-shots armed again; REC MOVES: the song records what you mute and cue */

enum { PF_REPEAT, PF_TAPESTOP, PF_REVERSE, PF_FREEZE, PF_HALF, PF_DOUBLE, PF_SEQREV, PF_SHUFFLE,
       PF_SCRATCH, PF_GATE, PF_SWINGKILL, PF_JUMPBACK, PF_PAGELOOP, PF_A14, PF_A15, PF_A16,
       PF_LPF, PF_HPF, PF_BAND, PF_KILLLO, PF_KILLMID, PF_KILLHI, PF_THROW, PF_ECHOFRZ,
       PF_WASH, PF_CRUSH, PF_DRIVE, PF_PUMP, PF_ACID, PF_OCTUP, PF_BUILD, PF_DROP, NPF };
static const char *const PF_N[NPF] = {
    "REPEAT", "TAPE STOP", "REVERSE", "FREEZE", "HALF-TIME", "DOUBLE-TIME", "SEQ REVERSE", "SHUFFLE",
    "SCRATCH", "GATE", "SWING KILL", "JUMP BACK", "PAGE LOOP", "", "", "",
    "LOW-PASS", "HIGH-PASS", "BAND", "KILL LOW", "KILL MID", "KILL HIGH", "DELAY THROW", "ECHO FREEZE",
    "REVERB WASH", "CRUSH", "DRIVE", "PUMP", "303 ACID", "OCTAVE UP", "BUILD", "DROP"};
static const char *const REP_N[NREP] = {"1 BAR", "1/2 BAR", "1 BEAT", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
enum { TG_ALL, TG_DRUMS, TG_BASSES, TG_909, TG_808, TG_303A, TG_303B, NTG };
static const char *const TG_N[NTG] = {"ALL", "DRUMS", "BASSES", "909", "808", "303A", "303B"};

typedef struct {
    uint32_t on;                       /* effects playing (bit PF_*) */
    uint32_t latched;                  /* of those, latched by a double tap */
    uint32_t pend_latch;               /* a double tap's second press: latched on its release */
    uint8_t part_of[NPF];              /* an effect the control page aims at one part: part + 1, 0 = the target */
    uint8_t mask[NPF];                 /* the parts it hits, as they were at its press (bit = part) */
    uint32_t tap_t[NPF];               /* its last press (double taps) */
    uint8_t target;                    /* TG_* */
    uint8_t rep_len, rep_fall;
    uint8_t quantise;
    uint32_t mute_pend;                /* QUANTISE: the mutes the bar's end brings */
    uint8_t mute_pending;
    uint8_t mute_parts;                /* and whose they are (bit p = part p) */
    uint32_t mute_t[NPARTS];           /* a mute key's press (a long hold is momentary) */
    uint8_t mute_flip[NPARTS];
    uint8_t fill_mode;                 /* 0 off, 1 held, 2 latched, 3 armed for the next bar */
    uint32_t fill_t;
    uint8_t scene_ok[2];
    uint8_t scene_x, scene_x_last;
    uint8_t scene_on;                  /* the crossfader has moved: the sound is the scenes' (until RELOAD) */
    uint8_t rec_song;                  /* PERFORM REC: whether the song was on before it */
    uint8_t amt[2];                    /* the held effect's two knob values, 0..127 */
    uint8_t last_fx;                   /* the effect the knobs set (the last pressed) */
    uint8_t echo, echo_on, echo_hold;  /* PUNCH's KNOB 4: the delay's feedback, over the sound's; a finger was on it */
    uint8_t all_pend, all_wait;        /* HOME + SEL: waits for the bar; the mutes are still to go */
    uint8_t scene_key;                 /* KEEP A, B held over one that is kept: 1, 2 */
    uint32_t scene_t;
    uint32_t all_t;                    /* when everything came back at once: a second press soon after does so too */
} live_t;
static live_t live X0X_NOINIT;
typedef struct {                       /* SCENE A / B: the whole sound; saved with the project (OBJ_SCENES) */
    uint8_t rev, ok[2], rsv;           /* rev: the sound layout (PROJ_SND_REV) they were stored in */
    sound_t s[2];
} live_scenes_t;
static live_scenes_t live_sc X0X_NOINIT;
#define live_scene live_sc.s

static void live_init(void)
{
    uint8_t *z = (uint8_t *)&live;
    uint32_t i;
    int n;
    for (i = 0; i < sizeof live; i++)
        z[i] = 0;
    live.rep_len = REP_BEAT;
    live.amt[0] = live.amt[1] = 64;
    project_scenes_bind(&live_sc, sizeof live_sc);
    n = project_scenes_load();
    if (n == 0 && live_sc.rev == 11) {             /* from before ReBirth's drums: as the project's sound */
        for (i = 0; i < 2; i++)
            if (live_sc.ok[i])
                engine_sound_rebirth_drums(&live_scene[i]);
        live_sc.rev = 12;
    }
    if (n == 0 && live_sc.rev == 12) {             /* from before the reverb's low cut at 120 Hz: the same */
        for (i = 0; i < 2; i++)
            if (live_sc.ok[i])
                engine_sound_reverb_cut(&live_scene[i]);
        live_sc.rev = 13;
    }
    if (n == 0 && live_sc.rev == 13) {             /* from before the drums' ATTACK was turned round: the same */
        for (i = 0; i < 2; i++)
            if (live_sc.ok[i])
                engine_sound_attack(&live_scene[i]);
        live_sc.rev = PROJ_SND_REV;
    }
    if (n != 0 || live_sc.rev != PROJ_SND_REV) {   /* none, or an older sound layout */
        z = (uint8_t *)&live_sc;
        for (i = 0; i < sizeof live_sc; i++)
            z[i] = 0;
    }
    live.scene_ok[0] = live_sc.ok[0];
    live.scene_ok[1] = live_sc.ok[1];
}

static void live_scenes_clear(void)               /* FACTORY RESET: no scenes (the save clears them too) */
{
    live_sc.ok[0] = live_sc.ok[1] = 0;
    live.scene_ok[0] = live.scene_ok[1] = 0;
}

/* the parts an effect hits (bit = part) */
static uint32_t live_parts(int fx)
{
    int t = live.part_of[fx] ? live.part_of[fx] - 1 + TG_909 : live.target;
    switch (t) {
    case TG_ALL: return 0x0Fu;
    case TG_DRUMS: return 0x03u;
    case TG_BASSES: return 0x0Cu;
    default: return 1u << (t - TG_909);
    }
}

/* The tone effects lay values over the sound while on: the engine's move, the project's stay. A pot's value is
 * the sound's own (or, once the crossfader has moved, what lies there between the scenes), under the last
 * pressed of the effects that are on and set it: letting one go leaves what the others still hold. */
static const struct { uint8_t fx, t, i; } LIVE_POT[] = {   /* T_MST: voice 0; T_MIX: the effect's parts */
    {PF_LPF, T_MST, MST_DJF},     {PF_LPF, T_MST, MST_RESO},   {PF_HPF, T_MST, MST_DJF},   {PF_HPF, T_MST, MST_RESO},
    {PF_BAND, T_MST, MST_DJF},    {PF_BAND, T_MST, MST_RESO},  {PF_PUMP, T_MST, MST_PUMP},
    {PF_ECHOFRZ, T_FX, FX_DL_FDBK}, {PF_ECHOFRZ, T_MIX, MX_DLY},
    {PF_KILLLO, T_MIX, MX_LF},    {PF_KILLMID, T_MIX, MX_MF},  {PF_KILLHI, T_MIX, MX_HF},  {PF_THROW, T_MIX, MX_DLY},
    {PF_WASH, T_MIX, MX_REV},     {PF_DRIVE, T_MIX, MX_DRIVE},
    {PF_ACID, T_303, BASS303_CUTOFF}, {PF_ACID, T_303, BASS303_RESO}, {PF_ACID, T_303, BASS303_ENVMOD}};
#define NLIVE_POT ((int)(sizeof LIVE_POT / sizeof LIVE_POT[0]))

static int live_base(int t, int v, int i)
{
    const x0x_param_t *d;
    int a, b, m = i, x = live.scene_x_last;
    if (!live.scene_on)
        return proj.sound.v[t][v][i];
    a = live_scene[0].v[t][v][i];
    b = live_scene[1].v[t][v][i];
    if (a == b)
        return proj.sound.v[t][v][i];
    if (t == T_MIX && v >= MIX_INS_V)                 /* an insert's, a slot's model: its knobs go with it */
        m = i / FXI_NPOTS * FXI_NPOTS + FXI_MODEL;
    else if (t == T_FX && v >= FX_SLOT_V && v < FX_SLOT_V + NSLOTS)
        m = FXS_MODEL;
    d = engine_param(t, v, i);
    if ((d && d->names) || live_scene[0].v[t][v][m] != live_scene[1].v[t][v][m])
        return x < 64 ? a : b;      /* a switch, another model: at the middle, not through */
    return a + (b - a) * x / 127;                     /* every position between */
}
static int live_over(int fx, int i, int base)     /* the value an effect gives the pot */
{
    int a = live.amt[0], q = live.amt[1];
    switch (fx) {
    case PF_LPF: return i == MST_DJF ? 63 - a / 2 : base + q - 64;   /* KNOB 2: the resonance, the middle the sound's */
    case PF_HPF: return i == MST_DJF ? 65 + a / 2 : base + q - 64;
    case PF_BAND: return i == MST_DJF ? 40 + a / 2 : 46 + q;
    case PF_PUMP: return 90 + a * 37 / 127;
    case PF_ECHOFRZ: return i == FX_DL_FDBK ? 127 : 0;
    case PF_THROW: return 110;
    case PF_WASH: return 127;
    case PF_DRIVE: return 100 + a * 27 / 127;
    case PF_ACID: return base + 30 + a / 4;
    default: return 0;                            /* the KILLs */
    }
}
static int live_hits(int fx, int t, int v)        /* 1: the effect sets that voice */
{
    if (t == T_MIX)
        return fx == PF_ECHOFRZ ? v < NPARTS : v < NPARTS && (live.mask[fx] >> v & 1u);
    if (t == T_303)
        return live.mask[fx] >> (PART_303A + v) & 1u;
    return v == 0;
}
static void live_pot(int t, int v, int i)         /* the engine's value of a pot, as things are now */
{
    int k, best = -1, base = live_base(t, v, i), val;
    if (live.on >> 16)
        for (k = 0; k < NLIVE_POT; k++) {
            int fx = LIVE_POT[k].fx;
            if (LIVE_POT[k].t == t && LIVE_POT[k].i == i && (live.on >> fx & 1u) && live_hits(fx, t, v) &&
                (best < 0 || (int32_t)(live.tap_t[fx] - live.tap_t[best]) >= 0))
                best = fx;
        }
    if (best < 0 && t == T_MST && v == 0 && (i == MST_DJF || i == MST_COMP1) &&
        (!live.scene_on || live.scene_x_last == 0 || live.scene_x_last == 127)) {   /* and the pots it sets, as kept */
        engine_put(!live.scene_on ? &proj.sound : &live_scene[live.scene_x_last == 127], t, v, i);
        return;
    }
    if (best < 0 && live.echo_on && t == T_FX && v == 0 && i == FX_DL_FDBK)
        base = live.echo;
    val = best < 0 ? base : live_over(best, i, base);
    val = val < 0 ? 0 : val > 127 ? 127 : val;
    engine_set(t, v, i, val == proj.sound.v[t][v][i] ? engine_snd(&proj.sound, t, v, i) : val);
}
static void live_tone(int fx)                     /* an effect came on, went, or its knobs moved */
{
    int k, v;
    for (k = 0; k < NLIVE_POT; k++)
        if (LIVE_POT[k].fx == fx)
            for (v = 0; v < NPARTS; v++)
                if ((LIVE_POT[k].t != T_303 || v < NBASS) && live_hits(fx, LIVE_POT[k].t, v))
                    live_pot(LIVE_POT[k].t, v, LIVE_POT[k].i);
}

/* effects that share one mechanism of the engine: only one of a group can play. Letting go of the one playing
 * gives it back to the last pressed of the others still on */
static int live_group(int fx)
{
    switch (fx) {
    case PF_REPEAT: case PF_PAGELOOP: case PF_JUMPBACK: return 1;
    case PF_HALF: case PF_DOUBLE: case PF_SEQREV: return 2;
    case PF_SWINGKILL: case PF_SHUFFLE: return 3;
    case PF_TAPESTOP: case PF_REVERSE: case PF_FREEZE: case PF_SCRATCH: return 4;
    default: return 0;
    }
}
static int live_top(int g)                        /* the last pressed of a group's that are on, -1 none */
{
    int fx, best = -1;
    for (fx = 0; fx < 16; fx++)
        if ((live.on >> fx & 1u) && live_group(fx) == g &&
            (best < 0 || (int32_t)(live.tap_t[fx] - live.tap_t[best]) >= 0))
            best = fx;
    return best;
}
static int live_has_amount(int fx)                /* KNOB 1 does something for it */
{
    static const uint32_t M = 1u << PF_TAPESTOP | 1u << PF_REVERSE | 1u << PF_FREEZE | 1u << PF_SCRATCH | 1u << PF_GATE |
                              1u << PF_LPF | 1u << PF_HPF | 1u << PF_BAND | 1u << PF_CRUSH | 1u << PF_DRIVE |
                              1u << PF_PUMP | 1u << PF_ACID;
    return (int)(M >> fx & 1u);
}

/* an effect starts or stops (live.on already says which) */
static void live_fx(int fx, int on)
{
    uint32_t m = live.mask[fx];                       /* (the sequencer's tracks are the parts) */
    int g = live_group(fx);
    if (g && !on) {
        int o = live_top(g);
        if (o >= 0) {                                 /* another of its group is on */
            if ((int32_t)(live.tap_t[o] - live.tap_t[fx]) > 0)
                return;                               /* (it already plays) */
            live_fx(o, 1);
            return;
        }
    }
    switch (fx) {
    case PF_REPEAT:
        seq_repeat_fall(&seq, live.rep_fall);
        seq_repeat(&seq, on, m, live.rep_len);
        break;
    case PF_PAGELOOP:                                 /* the 8 steps playing, looped (half a bar, on its grid) */
        seq_repeat_fall(&seq, 0);
        seq_repeat(&seq, on, m, REP_HALF);
        break;
    case PF_JUMPBACK:
        seq_jump_back(&seq, on, m);
        break;
    case PF_SWINGKILL:
        seq_swing_override(&seq, on ? 0 : -1);
        break;
    case PF_SHUFFLE:
        seq_swing_override(&seq, on ? 100 : -1);
        break;
    case PF_HALF:
    case PF_DOUBLE:
    case PF_SEQREV:
        seq_shadow(&seq, on ? (fx == PF_HALF ? SHADOW_HALF : fx == PF_DOUBLE ? SHADOW_DOUBLE : SHADOW_REV) : 0, m);
        break;
    case PF_DROP:
        engine_perf_drop(on);
        break;
    case PF_TAPESTOP:
    case PF_REVERSE:
    case PF_FREEZE:
    case PF_SCRATCH:
        engine_perf_audio(on ? (fx == PF_TAPESTOP ? PA_TAPESTOP : fx == PF_REVERSE ? PA_REVERSE
                                : fx == PF_FREEZE ? PA_FREEZE : PA_SCRATCH) : PA_OFF, live.amt[0]);
        break;
    case PF_GATE:
        engine_perf_gate(on ? m : 0, live.amt[0]);
        break;
    case PF_CRUSH:
        engine_perf_crush(on ? m : 0, live.amt[0]);
        break;
    case PF_OCTUP:
        engine_perf_octave(on ? m : 0);
        break;
    case PF_BUILD:
        engine_perf_build(on);
        break;
    default:
        live_tone(fx);
        break;
    }
}

static void live_say_fx(int fx)
{
    char t[40], *q = put_s(t, PF_N[fx]);
    if (fx == PF_REPEAT)
        q = put_s(put_s(q, " "), REP_N[live.rep_len]);
    put_s(put_s(q, ": "), live.part_of[fx] ? PART_N[live.part_of[fx] - 1] : TG_N[live.target]);
    say(t, 0);
}

static void live_mute(int p);
static void live_scene_apply(void);
static void live_scene_store(int s);
static void live_start(int fx)                     /* an effect on, on the parts it is aimed at */
{
    uint32_t now = plat_ms();
    if ((live.on >> fx & 1u) && live.mask[fx] != live_parts(fx)) {   /* on already, on other parts (the control page's): */
        live.on &= ~(1u << fx);                       /* those get theirs back first */
        live_fx(fx, 0);
    }
    live.mask[fx] = (uint8_t)live_parts(fx);
    live.tap_t[fx] = now ? now : 1u;
    live.last_fx = (uint8_t)fx;
    live.on |= 1u << fx;
    live_fx(fx, 1);
    live_say_fx(fx);
}
static void live_stop(uint32_t m)                  /* these effects off, latched or not */
{
    int fx;
    m &= live.on;
    live.on &= ~m;                                    /* (all first: none hands its turn to another that goes too) */
    live.latched &= ~m;
    live.pend_latch &= ~m;
    for (fx = 0; fx < NPF; fx++)
        if (m >> fx & 1u)
            live_fx(fx, 0);
}
/* the master filter as an instrument: SELECT turns it, and one move takes it back to OFF */
static int filter_on(void) { return pref_get(FILTER) != FILTER_OFF; }
static void filter_home(void)
{
    if (!filter_on())
        return;
    cc_hand = 1;
    pref_set(FILTER, FILTER_OFF);
    cc_hand = 0;
    motion_touch(FILTER);
    show(FILTER, 5);
}
/* PUNCH's KNOB 4: the echo's feedback, for as long as it is played */
static void echo_home(void)
{
    if (!live.echo_on)
        return;
    live.echo_on = 0;
    live_pot(T_FX, 0, FX_DL_FDBK);
}
/* what SEL would let go of on PUNCH: what is latched; the filter and the echo, unless a finger holds an effect (SEL
 * latches that) */
static int live_loose(void) { return live.latched || (!live.on && (filter_on() || live.echo_on)); }
static void live_let_go(void)
{
    live_stop(live.latched | live.pend_latch);
    engine_perf_now();                                /* (DROP and BUILD too: the hand says when) */
    filter_home();
    echo_home();
    say("ALL LET GO", 0);
}
/* HOME + SEL: all that makes the band less than whole. What a finger still holds goes on until it is lifted */
static void live_all_now(void)
{
    int b;
    live.all_pend = 0;
    live_let_go();
    if (live.fill_mode == 2)
        live.fill_mode = 0;
    for (b = 0; b < NBASS; b++)
        engine_arp(b, EA_HOLD, 0, 0);
    say("ALL BACK", 0);
}
static void live_all_back(void)
{
    /* QUANTISE: at the bar. Pressed again (also when the first press was at once), or a little after the bar began: at once */
    const int now = !live.quantise || !seq.playing || live.all_pend || seq.t[TRK_DRUM].pos < 2
        || (live.all_t && plat_ms() - live.all_t < 600u);
    int p;
    for (p = 0; p < NPARTS; p++) {                    /* (a mute or solo key still down: its release does nothing) */
        live.mute_flip[p] = 2;
        solo_t[p] = 0;
    }
    ui.dm_key = -1;
    ui.dm_solo = 0;
    ui.latch = 0;
    ui.go_t = plat_ms() | 1u;
    live.mute_pending = 0;
    live.all_wait = 1;
    engine_perf_unmute(now);
    if (now) {
        live.all_t = plat_ms() | 1u;
        live_all_now();
        return;
    }
    live.all_t = 0;
    live.all_pend = 1;
    live_stop((live.latched | live.pend_latch) & (1u << PF_DROP | 1u << PF_BUILD));   /* (these wait for the bar by themselves) */
    say("ALL BACK AT THE BAR", 0);
}
/* just before the bar, so that what bends the pattern (REPEAT..) is gone for its first hits; the mutes go as it starts */
static int bar_near(void)
{
    const seq_track_t *t = &seq.t[TRK_DRUM];
    return seq_next_step(&seq, TRK_DRUM, t->pos) == 0 && (1.0f - seq_phase01()) * (float)t->step_len < 0.025f * 44100.0f * 256.0f;
}
/* a key of the PUNCH screen. Held: on until let go; a double tap (the second press within 300 ms of the first), or any
 * press with LATCH on, keeps it on, and a press stops it. Returns the effect pressed, which its key's release lets go
 * (live_up), whatever screen shows by then; -1 none */
static int live_down(int fx)
{
    uint32_t m = 1u << fx, now = plat_ms();
    if (live.latched & m) {                           /* latched: a press stops it */
        live.on &= ~m;
        live.latched &= ~m;
        live_fx(fx, 0);
        live.tap_t[fx] = 0;
        return -1;
    }
    live.part_of[fx] = 0;
    if (ui.latch)
        live.latched |= m;
    else if (live.tap_t[fx] && now - live.tap_t[fx] < 300u)
        live.pend_latch |= m;                         /* a double tap's second press */
    live_start(fx);
    return fx;
}
static void live_up(int fx)
{
    uint32_t m = 1u << fx;
    if (!(live.on & m))
        return;
    if (live.pend_latch & m) {                        /* double tapped: it stays on */
        live.pend_latch &= ~m;
        live.latched |= m;
        say(PF_N[fx], ": LATCHED");
        return;
    }
    if (!(live.latched & m)) {
        live.on &= ~m;
        live_fx(fx, 0);
    }
}

static void live_tick(void)
{
    if (live.fill_mode == 1 && !(ui.keys >> BLACK_KEY[4] & 1u))
        live.fill_mode = 0;
    eng_fill = (uint8_t)(live.fill_mode == 1 || live.fill_mode == 2 || engine_fill_bar());
    if (live.all_pend && (!seq.playing || !engine_unmuting() || bar_near()))
        live_all_now();
    if (live.all_wait && !engine_unmuting()) {        /* (a song being recorded: this bar as it is heard now) */
        live.all_wait = 0;
        solo_changed();
    }
    if (live.scene_key && plat_ms() - live.scene_t >= 500u) {
        live_scene_store(live.scene_key - 1);
        live.scene_key = 0;
    }
    if (live.mute_pending && engine_bar_wrapped()) {  /* QUANTISE: the bar ended */
        int p;
        live.mute_pending = 0;
        for (p = 0; p < NPARTS; p++)                  /* the parts pressed, no others: the song's bar has set those */
            if ((live.mute_parts >> p & 1u) && (live.mute_pend & MUTE_MASK[p]) != (seq.mute & MUTE_MASK[p]))
                mute_part(p);
    }
    live_scene_apply();
}

static void live_mute(int p)
{
    uint32_t base = live.mute_pending ? live.mute_pend : seq.mute;
    uint32_t nm = (base & MUTE_MASK[p]) == MUTE_MASK[p] ? base & ~MUTE_MASK[p] : base | MUTE_MASK[p];
    if (live.quantise && seq.playing) {
        live.mute_parts = (uint8_t)((live.mute_pending ? live.mute_parts : 0u) ^ 1u << p);
        live.mute_pend = nm;
        live.mute_pending = 1;
        engine_bar_wrapped();                         /* (from now) */
        say((nm & MUTE_MASK[p]) == MUTE_MASK[p] ? "MUTE AT THE BAR: " : "UNMUTE AT THE BAR: ", PART_N[p]);
    } else
        mute_part(p);
}

/* every held or latched effect, FILL, mute and solo off, the crossfader home: RELOAD, and FACTORY RESET */
static void live_all_off(void)
{
    int fx, p;
    uint32_t on = live.on;
    live.on = live.latched = live.pend_latch = 0;
    live.scene_on = 0;
    for (fx = 0; fx < NPF; fx++)
        if (on >> fx & 1u)
            live_fx(fx, 0);
    live.all_pend = live.scene_key = 0;
    for (p = 0; p < NPARTS; p++) {                    /* (a mute key still down: its release does nothing) */
        live.mute_flip[p] = 2;
        solo_t[p] = 0;
    }
    echo_home();
    engine_perf_clear();
    live.fill_mode = 0;
    live.mute_pending = 0;
    seq.mute_hand = 0;
    seq.mute = 0;
    seq.vmute = 0;
    seq.solo = 0;
    seq_repeat(&seq, 0, 0, 0);
    engine_trig_rearm();
    live.scene_x = live.scene_x_last = 0;
    eng_scene_x = 0;
}

static void live_reload(void)
{
    live_all_off();
    say(project_reload_sound() == 0 ? "RELOADED: THE SAVED SOUND" : "RELOADED", 0);
    engine_apply_sound(&proj.sound);
}

static void live_scene_store(int s)                /* the sound as it is: SCENE A or B */
{
    live_scene[s] = proj.sound;
    live.scene_ok[s] = 1;
    live_sc.ok[s] = 1;
    live_sc.rev = PROJ_SND_REV;
    mark_dirty();                                     /* (saved with the project) */
    say(s ? "SCENE B" : "SCENE A", " STORED");
}
static void live_black(int b, int down)
{
    uint32_t now = plat_ms();
    if (b < NPARTS) {
        if (down) {
            live.mute_t[b] = now ? now : 1u;
            live.mute_flip[b] = 1;
            live_mute(b);                             /* at once, on the press */
        } else if (live.mute_t[b]) {
            if (live.mute_flip[b] == 1 && now - live.mute_t[b] >= 400u)
                live_mute(b);                         /* held: only for as long */
            live.mute_t[b] = 0;
        }
        return;
    }
    if (b == NPARTS)                                  /* (black 5: nothing) */
        return;
    if (!down) {
        if (b == 5 && live.fill_mode == 1 && now - live.fill_t < 250u) {   /* a tap: FILL for the next bar */
            live.fill_mode = 0;
            engine_fill_next_bar();
            say("FILL: THE NEXT BAR", 0);
        }
        return;
    }
    switch (b) {
    case 5:                                           /* FILL */
        if (live.fill_mode == 2) {
            live.fill_mode = 0;
            say("FILL OFF", 0);
        } else if (now - live.fill_t < 300u) {
            live.fill_mode = 2;
            say("FILL LATCHED", 0);
        } else {
            live.fill_mode = 1;
        }
        live.fill_t = now;
        break;
    case 6:
        live.quantise ^= 1;
        say(live.quantise ? "QUANTISE ON: MUTES AT BAR" : "QUANTISE OFF", 0);
        break;
    case 9:
        live_reload();
        break;
    default:                                          /* PERFORM REC */
        if (!seq.playing) {
            warn("PRESS PLAY FIRST", 0);
            break;
        }
        ui.rec ^= 1;
        if (ui.rec) {
            live.rec_song = seq.song_on;
            seq.song_on = 1;
        } else
            seq.song_on = live.rec_song;              /* (what played before goes on) */
        say(ui.rec ? "MOVES GO TO THE SONG" : "MOVES: REC OFF", 0);
        break;
    }
}

/* the crossfader: every pot the two scenes hold differently, between them */
static void live_scene_apply(void)
{
    int t, v, i, x = live.scene_x;
    eng_scene_x = (uint8_t)x;
    if (x == live.scene_x_last || !live.scene_ok[0] || !live.scene_ok[1])
        return;
    live.scene_x_last = (uint8_t)x;
    live.scene_on = 1;
    for (t = 0; t < NTARGETS; t++)
        for (v = 0; v < NVOICES_MAX; v++)
            for (i = 0; i < NPARAMS_MAX; i++) {
                if (t != T_FINE && live_scene[0].v[t][v][i] != live_scene[1].v[t][v][i])
                    live_pot(t, v, i);
            }
}

/* the knobs: the crossfader (R_XF) and the punch-ins' own (R_LIVE) */
static int live_fall(void) { return (live.on >> PF_REPEAT & 1u) || live.last_fx == PF_REPEAT; }   /* KNOB 3 is REPEAT's */
static const x0x_param_t *live_desc(pref_t r)
{
    static const x0x_param_t XF = {"A TO B", 127, 0, 0}, D[5] = {
        {"REPEAT", NREP - 1, REP_BEAT, REP_N}, {"AMOUNT", 127, 64, 0}, {"RESO", 127, 64, 0}, {"FALL", 12, 0, 0},
        {"ECHO", 127, 64, 0}};
    return r.kind == R_XF ? &XF : r.a == LV_ECHO ? &D[4] : r.a == LV_AMT2 && live_fall() ? &D[3] : &D[r.a];
}
static int live_get(pref_t r)
{
    if (r.kind == R_XF)
        return live.scene_x;
    if (r.a == LV_ECHO)
        return live.echo_on ? live.echo : live_base(T_FX, 0, FX_DL_FDBK);
    return r.a == LV_REPLEN ? live.rep_len : r.a == LV_AMT ? live.amt[0] : live_fall() ? live.rep_fall : live.amt[1];
}
static void live_put(pref_t r, int v)
{
    if (r.kind == R_XF) {
        live.scene_x = (uint8_t)v;                    /* (live_scene_apply does it) */
    } else if (r.a == LV_ECHO) {
        live.echo = (uint8_t)v;
        live.echo_on = 1;
        live.echo_hold = (uint8_t)fx_fingers();
        live_pot(T_FX, 0, FX_DL_FDBK);
    } else if (r.a == LV_REPLEN) {
        live.rep_len = (uint8_t)v;
        seq_repeat_len(&seq, live.rep_len);
    } else if (r.a == LV_AMT2 && live_fall()) {
        live.rep_fall = (uint8_t)v;
        seq_repeat_fall(&seq, live.rep_fall);
    } else {
        live.amt[r.a == LV_AMT2] = (uint8_t)v;
        if ((live.on >> live.last_fx & 1u) && live_has_amount(live.last_fx))
            live_fx(live.last_fx, 1);                 /* the effect playing follows */
    }
}

static void live_target(int e)
{
    int v = live.target + (e > 0 ? 1 : -1);
    live.target = (uint8_t)(v < 0 ? 0 : v >= NTG ? NTG - 1 : v);
    say("PUNCH: ", TG_N[live.target]);
}
