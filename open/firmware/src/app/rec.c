/* SPDX-License-Identifier: GPL-3.0-only */
/* Recording, after Elektron's Digitakt (included by ui.c).
 *
 * REC while stopped, on STEPS or SOUND, is STEP RECORDING: a cursor (ui.wpos) stands on a step, what the keys play is
 * written there, and it moves on. REC while playing is LIVE RECORDING: what is played goes to the nearest step.
 *
 * Live, a hit or a note in the second half of a step belongs to the next one. It is written only once the playhead is
 * there (late), so the sequencer never plays it a second time just after the finger. What the step had goes at once.
 *
 * Modes: OVERDUB (the Digitakt's own way): the rest stays, a step played on takes the new note. ADD: a step that has
 * something keeps it. NORMAL: a new take. From the first hit of a drum (the first note of a 303) on, the playhead clears
 * that drum's old hits, once round (wipe). Erasing (REC + a drum's key, REC + SEL) is the same, for as long as it is held. */

#define RK_N (NKIT * NDRUM + NBASS)                    /* what records on its own: every drum, each 303 */
#define WIPE_HELD 255
static struct {
    uint8_t on, step, pat, vel, rt, acc, legato, midi, note;
    int8_t mic;
} late[RK_N] X0X_POOL;
static struct { uint8_t left, last; } wipe[RK_N] X0X_POOL;   /* steps still to clear (WIPE_HELD: until let go); the last cleared */
static uint32_t take_new X0X_POOL;                     /* NORMAL: bit k: the next note of k starts its take */
static struct { uint8_t on, part, v, rt, last; } roll X0X_POOL;   /* a roll's key held: the last step written */
static struct { uint32_t t0; uint8_t on, beat, stops; } count_in X0X_POOL;
static uint8_t rec_was X0X_POOL, rec_held X0X_POOL;    /* REC as it was before the press; 1: its hold was used */

static int trk_of(int part, int v) { return part < NKIT ? part * NDRUM + v : NKIT * NDRUM + part - PART_303A; }
static int trk_part(int k) { return k < NKIT * NDRUM ? k / NDRUM : PART_303A + k - NKIT * NDRUM; }
static int trk_voice(int k) { return k < NKIT * NDRUM ? k % NDRUM : 0; }
static int trk_len(int k)
{
    const int p = trk_part(k), n = p < NKIT ? drum_len(p, trk_voice(k)) : pat_of(p)->bass[p - PART_303A].len;
    return n ? n : 16;
}
static int trk_step(int k) { return k < NKIT * NDRUM ? engine_drum_step(k / NDRUM, k % NDRUM) : eng_step[trk_part(k)] % trk_len(k); }
/* the step track k is on, and how far into it (the audio interrupt may move on between the two) */
static int trk_at(int k, int *ph)
{
    int s, n = 4;
    do {
        s = trk_step(k);
        *ph = seq_phase(&seq, trk_part(k));
    } while (s != trk_step(k) && --n);
    return s;
}
/* a count-in's last moment: what is played now is the first step's */
static int count_late(void)
{
    const float beat = 60000.0f / seq.bpm;
    return count_in.on && (float)(plat_ms() - count_in.t0) > beat * 3.875f;
}
static int live_rec(void) { return ui.rec && (seq.playing || count_late()); }
static int bass_own(int b, int s);
/* STEPS or SOUND, REC on, stopped: step recording */
static int step_rec(void) { return ui.rec && !seq_busy(&seq) && !count_in.on && steps_view() && ui.overlay == O_NONE; }

/* the step a hit in `step`, ph 48ths into it, belongs to; *mic: how far off it, *ahead: it is still to come */
static int rec_near(int k, int step, int ph, int *mic, int *ahead)
{
    const int p = trk_part(k), len = trk_len(k), own = p < NKIT && engine_drum_len(p, trk_voice(k));
    int n;
    if (count_in.on) {
        *mic = 0;
        *ahead = 1;
        return 0;
    }
    n = own || p < NKIT ? (step + 1) % len : seq_next_step(&seq, p, step);
    *ahead = 0;
    *mic = ph > 24 ? 24 : ph;
    if (ph < 24 || (p >= NKIT && pat_of(p)->bass[p - PART_303A].dir == DIR_RANDOM) || (!n && seq_part_last(&seq, p)))
        return step;                                  /* (at random, or into another pattern: nobody knows the next) */
    *ahead = 1;
    *mic = ph - 48;
    return n;
}

static int rec_now(int k, int *mic, int *ahead)       /* where a hit of track k would go now */
{
    int ph, s = trk_at(k, &ph);
    return rec_near(k, s, ph, mic, ahead);
}

static void step_wipe(int k, int pat, int s)           /* the step's note, and all that was its own (its locks stay) */
{
    static const uint8_t L[4] = {T_PROB, T_MICRO, T_RTRG, T_VEL};
    const int p = trk_part(k), v = trk_voice(k);
    int i;
    if (p < NKIT)
        proj.pat[pat].drum[p].hit[v][s >> 5] &= ~(1u << (s & 31));
    else {
        bpart_t *bp = &proj.pat[pat].bass[p - PART_303A];
        const int len = bp->len ? bp->len : 16;
        bp->step[s].flags = G_REST;
        for (i = (s + 1) % len; i != s && bstep_gate(&bp->step[i]) == G_TIE; i = (i + 1) % len)
            bp->step[i].flags = G_REST;                /* (what is left of it) */
    }
    if (pat == seq.ppat[p]) {
        for (i = 0; i < 4; i++)
            lane_put(p, v, L[i], s, MOT_NONE);
        if (p < NKIT)
            drum_acc_set(p, v, s, 0);
    }
    mark_dirty();
}
static int step_full(int k, int pat, int s)
{
    const int p = trk_part(k);
    return p < NKIT ? sm_get(proj.pat[pat].drum[p].hit[trk_voice(k)], s) != 0
                    : bstep_gate(&proj.pat[pat].bass[p - PART_303A].step[s]) != G_REST;
}
/* a note comes to step s: what the mode does with the one there; 0: it stays, the new one is only heard */
static int rec_room(int k, int pat, int s)
{
    const int m = rs_get(RC_MODE);
    if (m == RM_ADD && step_full(k, pat, s) && !(k >= NKIT * NDRUM && bass_own(k - NKIT * NDRUM, s)))
        return 0;
    if (m == RM_NORMAL && (take_new >> k & 1u)) {
        take_new &= ~(1u << k);
        wipe[k].left = (uint8_t)(trk_len(k) - 1);
        wipe[k].last = (uint8_t)s;
    }
    if (trk_part(k) < NKIT)                            /* (a 303's: bass_rec, which knows the note still held) */
        step_wipe(k, pat, s);
    return 1;
}
static void rec_own(int k, int s, int mic)             /* off the step, when it is not QUANTIZEd */
{
    if (mic && !rs_get(RC_QUANT))
        lane_put(trk_part(k), trk_voice(k), T_MICRO, s, MICRO_ZERO + mic);
}

static void drum_put(int k, int pat, int s, int vel, int rt, int mic)
{
    const int p = trk_part(k), v = trk_voice(k);
    sm_set(proj.pat[pat].drum[p].hit[v], s);
    if (pat == seq.ppat[p]) {
        if (vel)
            lane_put(p, v, T_VEL, s, vel);
        if (rt)
            lane_put(p, v, T_RTRG, s, rt);
        rec_own(k, s, mic);
    }
    mark_dirty();
}
/* a drum played live, ph 48ths into its step s. vel, rt: its own (0: none) */
static void drum_live(int p, int v, int pat, int s, int ph, int vel, int rt)
{
    const int k = trk_of(p, v);
    int mic, ahead;
    s = rec_near(k, s, ph, &mic, &ahead);
    if (!rec_room(k, pat, s))
        return;
    if (ahead) {
        late[k].on = 1;
        late[k].step = (uint8_t)s;
        late[k].pat = (uint8_t)pat;
        late[k].vel = (uint8_t)vel;
        late[k].rt = (uint8_t)rt;
        late[k].mic = (int8_t)mic;
    } else
        drum_put(k, pat, s, vel, rt, mic);
}
static void drum_now(int p, int v, int vel)            /* the same, played by a key now */
{
    int ph, s = trk_at(trk_of(p, v), &ph);
    drum_live(p, v, seq.ppat[p], s, ph, vel, 0);
}
static void bass_rec(int b, bpart_t *bp, int s, int n, int acc, int legato, int midi);
/* a 303's note, the same way */
static void bass_live(int b, int pat, int s, int ph, int n, int acc, int legato, int midi)
{
    const int k = NKIT * NDRUM + b;
    bpart_t *bp = &proj.pat[pat].bass[b];
    int mic, ahead, len = bp->len ? bp->len : 16;
    s = rec_near(k, s % len, ph, &mic, &ahead);
    if (!ahead) {
        late[k].on = 0;
        if (rec_room(k, pat, s)) {
            bass_rec(b, bp, s, n, acc, legato, midi);
            if (pat == seq.ppat[PART_303A + b])
                rec_own(k, s, mic);
        }
        return;
    }
    if (!rec_room(k, pat, s))
        return;
    step_wipe(k, pat, s);
    late[k].on = 1;
    late[k].step = (uint8_t)s;
    late[k].pat = (uint8_t)pat;
    late[k].note = (uint8_t)n;
    late[k].acc = (uint8_t)acc;
    late[k].legato = (uint8_t)legato;
    late[k].midi = (uint8_t)midi;
    late[k].mic = (int8_t)mic;
}
static void bass_now(int b, int n, int acc, int legato)
{
    int ph, s = trk_at(NKIT * NDRUM + b, &ph);
    bass_live(b, seq.ppat[PART_303A + b], s, ph, n, acc, legato, 0);
}
static void pend_put(int k)
{
    const int s = late[k].step, pat = late[k].pat, b = k - NKIT * NDRUM;
    late[k].on = 0;
    if (b < 0) {
        drum_put(k, pat, s, late[k].vel, late[k].rt, late[k].mic);
        return;
    }
    {
        bpart_t *bp = &proj.pat[pat].bass[b];
        const int p = (s + (bp->len ? bp->len : 16) - 1) % (bp->len ? bp->len : 16);
        if (late[k].legato && bstep_gate(&bp->step[p]) != G_REST)
            bp->step[p].flags |= BS_SLIDE;            /* (the note it slid from may be let go by now) */
        bass_rec(b, bp, s, late[k].note, late[k].acc, 0, late[k].midi);
        if (pat == seq.ppat[PART_303A + b])
            rec_own(k, s, late[k].mic);
    }
}

static void wipe_on(int k)                             /* erase from here on, while it is held */
{
    int mic, ahead, s = rec_now(k, &mic, &ahead);
    late[k].on = 0;
    wipe[k].left = WIPE_HELD;
    wipe[k].last = (uint8_t)s;
    step_wipe(k, seq.ppat[trk_part(k)], s);
}
static void wipe_off(int k)                            /* k: one, or -1 all that are held */
{
    int i;
    for (i = 0; i < RK_N; i++)
        if ((k < 0 || i == k) && wipe[i].left == WIPE_HELD)
            wipe[i].left = 0;
}
static void rec_fresh(void) { take_new = (1u << RK_N) - 1u; }   /* NORMAL: every part's next note starts a take */
static void rec_drop(void)                             /* nothing on its way any more */
{
    int k;
    for (k = 0; k < RK_N; k++)
        late[k].on = wipe[k].left = 0;
    roll.on = 0;
}

static void rec_tick(void)                             /* each pass of the main loop */
{
    int k, s, mic, ahead;
    if (count_in.on) {
        const uint32_t beat = (uint32_t)(60000.0f / seq.bpm), at = plat_ms() - count_in.t0;
        if (!ui.rec || seq_busy(&seq) || seq.stops != count_in.stops)   /* (or a stop from outside: MIDI) */
            count_in.on = 0;
        else if (at >= 4u * beat) {
            count_in.on = 0;
            seq_start(&seq);
        } else if (at >= count_in.beat * beat) {
            char t[4] = {(char)('4' - count_in.beat), 0};
            engine_click(!count_in.beat++);
            say(t, 0);
        }
        return;
    }
    if (!seq.playing) {
        if (!seq_busy(&seq)) {                         /* stopped: what was still to be written, now */
            for (k = 0; k < RK_N; k++)
                if (late[k].on)
                    pend_put(k);
            rec_drop();
        }
        return;
    }
    for (k = 0; k < RK_N; k++) {
        const int part = trk_part(k);
        if (wipe[k].left && (ui.rec || (ui.btn & (1u << B_REC)))) {
            const int len = trk_len(k);
            int fwd = part < NKIT || pat_of(part)->bass[part - PART_303A].dir == DIR_FWD;
            s = rec_now(k, &mic, &ahead);
            fwd &= (s - wipe[k].last + 2 * len) % len <= len / 2;   /* (a punch-in may play it backwards) */
            while (wipe[k].left && wipe[k].last != s) {   /* (more than one: the loop was late) */
                wipe[k].last = (uint8_t)(fwd && wipe[k].last < len ? (wipe[k].last + 1) % len : s);
                step_wipe(k, seq.ppat[part], wipe[k].last);
                if (wipe[k].left != WIPE_HELD)
                    wipe[k].left--;
            }
        } else
            wipe[k].left = 0;
        if (late[k].on && (trk_step(k) == late[k].step || seq.ppat[part] != late[k].pat))
            pend_put(k);
    }
    if (roll.on) {                                     /* the next step's hits, written before the sequencer plays them */
        k = trk_of(roll.part, roll.v);
        s = rec_now(k, &mic, &ahead);
        if (!ui.rec)
            roll.on = 0;
        else if (s != roll.last) {
            roll.last = (uint8_t)s;
            if (rec_room(k, seq.ppat[roll.part], s))
                drum_put(k, seq.ppat[roll.part], s, 0, roll.rt, 0);
        }
    }
}

/* the white keys of a drum machine while it records: how hard (1-16), or how many hits a step (1 2 3 4 6 8; from key 9
 * on getting louder) */
static int pads_on(void) { return ui.rec && seq.playing && is_drum() && steps_view() ? rs_get(RC_KEYS) : 0; }
static int pad_down(int w)                             /* 1: a roll, until its key is let go */
{
    const int p = ui.part, v = ui.sel[p], k = trk_of(p, v);
    int mic, ahead, s;
    if (pads_on() == 1) {
        const int vel = w > 14 ? 127 : 8 * (w + 1);
        engine_drum(p, v, (float)vel / 127.0f);
        drum_now(p, v, vel);
        return 0;
    }
    if ((w & 7) > 5)
        return 0;
    roll.on = 1;
    roll.part = (uint8_t)p;
    roll.v = (uint8_t)v;
    roll.rt = (uint8_t)((w & 7) | (w > 7 && (w & 7) ? 1 << 3 : 0));
    roll.last = 255;
    s = rec_now(k, &mic, &ahead);
    if (!ahead) {                                      /* its first hit now; the rest the sequencer plays */
        engine_drum(p, v, 0.75f);
        roll.last = (uint8_t)s;
        if (rec_room(k, seq.ppat[p], roll.last))
            drum_put(k, seq.ppat[p], roll.last, 0, roll.rt, 0);
    }
    return 1;
}

/* ---- step recording ---- */
static int rec_len(void) { return trk_len(trk_of(ui.part, is_drum() ? ui.sel[ui.part] : 0)); }
static int cursor(void) { return ui.wpos[ui.part] % rec_len(); }
static void cursor_to(int s)
{
    ui.wpos[ui.part] = (uint8_t)(s % rec_len());
    ui.spage = (uint8_t)(cursor() / 16);
}
/* SEL: a rest there (what the step had goes), and on */
static void step_rest(void)
{
    const int s = cursor();
    step_wipe(trk_of(ui.part, is_drum() ? ui.sel[ui.part] : 0), seq.ppat[ui.part], s);
    cursor_to(s + 1);
    say("REST", 0);
}

/* ---- REC held: the modes ---- */
static void rec_menu(void)                             /* held a moment: they open, and REC stays as it was */
{
    rec_held = 1;
    ui.rec = rec_was;
    ui.rpage = 0;
    ui.over = OV_REC;
    ui.msg_until = 0;                                 /* (RECORD ON or OFF: not so) */
    build_pages();
}
static void rec_quad(int i)                            /* the white keys, four at a time */
{
    if (i < 3)
        pref_set(PR(R_REC, RC_MODE, 0, 0), i);
    else
        pref_set(PR(R_REC, RC_QUANT, 0, 0), !rs_get(RC_QUANT));
    show(PR(R_REC, i < 3 ? RC_MODE : RC_QUANT, 0, 0), 4);
}
static int erase_ok(void)
{
    if (!seq.playing)
        warn("ERASE: PRESS PLAY FIRST", 0);
    return seq.playing;
}
