/* SPDX-License-Identifier: GPL-3.0-only */
/* ReBorn-1's rack protocol (web/rack/PROTOCOL.md): what the external display asks and what the
 * device tells it, over the editor protocol's framing F0 7D 46 4C cmd args.. F7, commands 40..75.
 * Included after ui.c (it sets parameters as a knob does: pref_set). The build defines
 *   rk_wire_reply(p, n)  a reply: sent whole (the device: ota_wire_send)
 *   rk_wire_push(p, n)   a push: < 0 when there is no room or nobody reads (kept for later) */
enum { RK_HELLO = 40, RK_PARAM_DESC, RK_PARAM_GET, RK_PARAM_SET, RK_PATTERN_GET = 47, RK_STEP_SET, RK_TRANSPORT = 49, RK_SUBSCRIBE = 51, RK_PATTERN_SEL,
       RK_MUTE, RK_SOLO = 55, RK_CHANGE = 56, RK_STATE, RK_METERS, RK_PLAYHEAD, RK_PATTERN_CHANGED, RK_STATS,
       RK_PANEL, RK_CRASH, RK_LEN_SET, RK_VEL_GET, RK_VEL_SET, RK_PERFORM = 54, RK_PERF = 67, RK_SONG_GET, RK_SONG_SET, RK_SONG_CHANGED, RK_ACC_GET,
       RK_ARP_GET, RK_ARP_SET, RK_ARP_DESC, RK_SCALE_SET };
#ifdef RKQ_LAST
_Static_assert(RK_SCALE_SET == RKQ_LAST, "usb.c and ble_fm1.c let through what there is");
#endif
#define RK_PROTO 1
#define RK_PARTS SONG_PARTS                        /* the parts' places in STATE, METERS, PLAYHEAD and the song's bars, as protocol 1
                                                    * has them: five, the last one free (HELLO says how many parts there are) */
#define RK_SUB_CHANGES 1u
#define RK_SUB_METERS 2u
#define RK_SUB_PLAYHEAD 4u
#define RK_METER_MS 50u
#define RK_HOLD_MS 3000u                           /* an effect the app holds ends when nothing came from it for so long */
#define RK_PUSH_FRAMES 4                           /* CHANGE frames a turn, a turn every RK_PUSH_MS */
#define RK_PUSH_MS 20u

static uint8_t rk_out[160] X0X_POOL;               /* (a 303's 64 steps, 140 bytes, are the longest reply) */
static uint32_t rk_n;
static uint8_t rk_sub;                             /* what any link subscribed to */
static uint32_t rk_held, rk_held_t;                /* the effects the app's pads hold (bit PF_*); its last word on them */
static uint8_t rk_song;                            /* stopped: PLAY from the app plays the song */
static uint8_t rk_from, rk_subs[2];                /* the link a request came by: 0 USB, 1 Bluetooth; each one's mask */
static void rk_drop(uint32_t link)                 /* a link gone */
{
    live_stop(rk_held);                            /* (its fingers are gone too) */
    rk_held = 0;
    rk_subs[link] = 0;
    rk_sub = rk_subs[0] | rk_subs[1];
}
static uint8_t rk_dirty[(NTARGETS * NVOICES_MAX * NPARAMS_MAX + 7) / 8] X0X_POOL;
static uint32_t rk_scan, rk_next_ms;
static uint32_t rk_phash[NPARTS] X0X_NOINIT;                  /* (read only once rk_phash_ok) */
static uint8_t rk_phash_ok;
static uint32_t rk_song_h X0X_POOL, rk_perf_h X0X_POOL, rk_meter_ms;
static uint16_t rk_main;                           /* the main output's peak since the last METERS */
static uint8_t rk_state[28] X0X_POOL, rk_state_n, rk_ph[NPARTS] X0X_POOL, rk_ph_ok;

__attribute__((noinline)) static uint8_t *rk_sevens(uint8_t *o, uint32_t v, uint32_t n)   /* v as n x 7 bits, lowest first */
{
    for (; n; n--, v >>= 7)
        *o++ = (uint8_t)(v & 127u);
    return o;
}
/* the transport and pattern state, as STATE's arguments: playing, rec, BPM x 10 (2), each part's pattern (5: the last
 * free, 0), the cue (127 none), song on, the part mutes (5 x 7 bits), the drum tracks' own mutes (4 x 7 bits), the solos (4 x 7
 * bits: drums, 303 A, 303 B, a free one, the whole 909, the whole 808), the song's bar playing (2) and its bars (2) */
static uint32_t rk_state_now(uint8_t *o)
{
    uint8_t *q = o;
    uint32_t i;
    int cue = seq_cue_of(&seq, PART_909);
    *q++ = (uint8_t)(seq.playing ? 1 : 0);
    *q++ = (uint8_t)(ui.rec ? 1 : 0);
    q = rk_sevens(q, (uint32_t)(seq.bpm * 10.0f + 0.5f), 2);
    for (i = 0; i < RK_PARTS; i++)
        *q++ = (uint8_t)(i < NPARTS ? seq.ppat[i] & 127u : 0u);
    *q++ = (uint8_t)(cue >= 0 ? cue & 127 : 127);
    *q++ = (uint8_t)(seq.song_on || (rk_song && !seq.playing) ? 1 : 0);
    q = rk_sevens(q, seq.mute, 5);
    q = rk_sevens(q, seq.vmute, 4);
    q = rk_sevens(q, seq.solo, 4);
    q = rk_sevens(q, seq.playing && seq.song_on ? seq.song_pos : ui.song_sel, 2);
    q = rk_sevens(q, song()->len, 2);
    return (uint32_t)(q - o);
}
static uint32_t rk_hash(const uint8_t *b, uint32_t n)
{
    uint32_t h = 2166136261u;
    while (n--)
        h = (h ^ *b++) * 16777619u;
    return h;
}
/* PERFORM as it stands: the effects on, the latched ones (5 x 7 bits each), target, REPEAT's length and fall, the two
 * amounts, the crossfader, the effect they set, then SCENE A stored, B stored, FILL, QUANTISE, REC writes the song */
static uint8_t *const RK_LIVE[7] = {&live.target, &live.rep_len, &live.rep_fall, &live.amt[0], &live.amt[1], &live.scene_x, &live.last_fx};
static uint32_t rk_perf_now(uint8_t *o)
{
    uint8_t *q = rk_sevens(rk_sevens(o, live.on, 5), live.latched, 5);
    uint32_t i;
    for (i = 0; i < 7u; i++)
        *q++ = *RK_LIVE[i];
    *q++ = (uint8_t)(live.scene_ok[0] | live.scene_ok[1] << 1 | (eng_fill != 0) << 2 | live.quantise << 3 |
                     (seq.song_on && ui.rec) << 4);
    return (uint32_t)(q - o);
}
static uint32_t rk_log(uint32_t x)                 /* a 15-bit peak as 0..119: 8 steps an octave */
{
    uint32_t e = 0;
    x <<= 3;                                       /* (1 is the lowest octave's start, 32767 is 119) */
    while (x >> e > 15u)
        e++;
    return x ? e * 8u + (x >> e) - 8u : 0u;
}
/* the levels: the main output, the parts (five places), the bus compressor's reduction (dB x 4), then the USB channels
 * while a computer records them. All of it is there already: nothing is measured in the audio */
static void rk_main_peak(void)                     /* eng_scope: the last 11.6 ms, looked at every 20 */
{
    int32_t m = rk_main;
    uint32_t i;
    for (i = 0; i < SCOPE_N; i++) {
        int32_t x = eng_scope[i];
        x = x < 0 ? -x : x;
        m = x > m ? x : m;
    }
    rk_main = (uint16_t)(m > 32767 ? 32767 : m);
}
static uint32_t rk_meters_now(uint8_t *o)
{
    uint16_t pk[10];
    uint32_t n = 0, i, k = plat_usb_peaks(pk);
    o[n++] = (uint8_t)rk_log(rk_main);
    rk_main = 0;
    for (i = 0; i < RK_PARTS; i++)
        o[n++] = (uint8_t)(i < NPARTS ? rk_log(eng_peak[i]) : 0u);
    i = (uint32_t)(engine_bus_gr_db() * 4.0f);
    o[n++] = (uint8_t)(i > 127u ? 127u : i);
    for (i = 0; i < k; i++)
        o[n++] = (uint8_t)rk_log(pk[i]);
    return n;
}
/* a part's steps in the pattern it plays, as one number: a change on the panel shows as a new hash */
static uint32_t rk_part_hash(int p)
{
    const pattern_t *pt = pat_of(p);
    const uint8_t *b;
    uint32_t h = 2166136261u ^ seq.ppat[p], n, i;
    if (p < NKIT) {
        b = (const uint8_t *)&pt->drum[p];
        n = sizeof pt->drum[p];
    } else {
        b = (const uint8_t *)&pt->bass[p - NKIT];
        n = (uint32_t)((const uint8_t *)&pt->bass[p - NKIT].gen - b);
    }
    for (i = 0; i < n; i++)
        h = (h ^ b[i]) * 16777619u;
    for (i = 0; p < NKIT && i < NDRUM; i++)        /* the drums' own lengths */
        h = (h ^ (uint32_t)engine_drum_len(p, (int)i)) * 16777619u;
    for (i = 0; i < NLANE; i++) {                  /* the steps' velocities, the drums' own accents, the arpeggio */
        const lane_t *l = &proj.arr.lane[i];
        uint32_t s;
        if (l->used && (l->t == T_VEL || l->t == T_DACC || l->t == T_ARP) && l->part == p && l->pat == seq.ppat[p])
            for (h = (h ^ l->t ^ l->v) * 16777619u, s = 0; s < NSTEPS; s++)
                h = (h ^ l->val[s]) * 16777619u;
    }
    for (i = 0; p >= NKIT && i < NUSER; i++)       /* the scales the user made: any 303 may play one */
        h = (h ^ (uint32_t)scale_user((int)i)) * 16777619u;
    return h;
}
static int rk_step_of(int p)                       /* a part's step now, 127 when stopped */
{
    if (!seq.playing)
        return 127;
    return (p < NKIT ? eng_step[TRK_DRUM + p] : eng_step[TRK_BASS0 + p - NKIT]) & 63;
}
static int rk_send_frame(uint32_t cmd, const uint8_t *a, uint32_t n)   /* a push: < 0 when it did not go */
{
    uint8_t f[40];
    uint32_t i;
    if (n + 6u > sizeof f)
        return -1;
    f[0] = 0xF0; f[1] = 0x7D; f[2] = 0x46; f[3] = 0x4C; f[4] = (uint8_t)cmd;
    for (i = 0; i < n; i++)
        f[5 + i] = (uint8_t)(a[i] & 0x7Fu);
    f[5 + n] = 0xF7;
    return rk_wire_push(f, n + 6u);
}

static void rk_begin(uint32_t cmd)
{
    rk_out[0] = 0xF0;
    rk_out[1] = 0x7D;
    rk_out[2] = 0x46;
    rk_out[3] = 0x4C;
    rk_out[4] = (uint8_t)cmd;
    rk_n = 5;
}
__attribute__((noinline)) static void rk_b(uint32_t v)   /* (inlined, its 60 calls took over 1 KB) */
{
    if (rk_n < sizeof rk_out - 1u)
        rk_out[rk_n++] = (uint8_t)(v & 0x7Fu);
}
static void rk_str(const char *s, uint32_t max)
{
    uint32_t i;
    for (i = 0; s && s[i] && i < max; i++)
        rk_b((uint8_t)s[i]);
    rk_b(0);
}
static void rk_bits7(const uint32_t *m)          /* 64 steps as 10 bytes of 7 bits */
{
    uint32_t i;
    for (i = 0; i < 10u; i++) {
        uint32_t v = 0, j;
        for (j = 0; j < 7u && i * 7u + j < NSTEPS; j++)
            v |= (uint32_t)sm_get(m, (int)(i * 7u + j)) << j;
        rk_b(v);
    }
}
static int rk_param_ok(uint32_t t, uint32_t v, uint32_t i)
{
    const x0x_param_t *d;
    return t < NTARGETS && v < NVOICES_MAX && (int)v < engine_nvoices((int)t) && i < NPARAMS_MAX &&
           (d = engine_param((int)t, (int)v, (int)i)) != 0 && d->name;
}

/* pref_set: a stored value changed (a knob, MIDI CC in, the app itself): push it while subscribed */
static void ed_mark(pref_t r)
{
    uint32_t k;
    if (!(rk_sub & RK_SUB_CHANGES))
        return;
    if (r.kind == R_TAPE)
        r = PR(R_ENG, T_FX, 1, 0);
    if (r.kind != R_ENG || r.a >= NTARGETS || r.b >= NVOICES_MAX || r.c >= NPARAMS_MAX)
        return;
    k = ((uint32_t)r.a * NVOICES_MAX + r.b) * NPARAMS_MAX + r.c;
    rk_dirty[k >> 3] = (uint8_t)(rk_dirty[k >> 3] | 1u << (k & 7u));
}

/* the main loop, never the audio interrupt: a few changed values a turn, the newest value of each */
static void rk_push(void)
{
    uint32_t n = 0, tries;
    if (rk_held && plat_ms() - rk_held_t > RK_HOLD_MS) {
        live_stop(rk_held);
        rk_held = 0;
    }
    if (!rk_sub)
        return;
    if (rk_sub & RK_SUB_PLAYHEAD) {                /* the step lights: as soon as a part moves */
        uint8_t ph[RK_PARTS + 3 * NKIT];           /* the parts' steps; then the drum machines' counts since their
                                                    * patterns started, 3 x 7 bits: a drum with a length of its own */
        int p, moved = !rk_ph_ok;
        ph[RK_PARTS - 1] = 127u;
        for (p = 0; p < NPARTS; p++) {
            ph[p] = (uint8_t)rk_step_of(p);
            moved |= ph[p] != rk_ph[p];
        }
        for (p = 0; p < NKIT; p++) {
            uint32_t c = seq.playing && seq_count[p] > 0 ? (uint32_t)seq_count[p] : 0;
            ph[RK_PARTS + 3 * p] = (uint8_t)(c & 127u);
            ph[RK_PARTS + 3 * p + 1] = (uint8_t)(c >> 7 & 127u);
            ph[RK_PARTS + 3 * p + 2] = (uint8_t)(c >> 14 & 127u);
        }
        if (moved && rk_send_frame(RK_PLAYHEAD, ph, sizeof ph) >= 0) {
            for (p = 0; p < NPARTS; p++)
                rk_ph[p] = ph[p];
            rk_ph_ok = 1;
        }
    }
    if ((int32_t)(plat_ms() - rk_next_ms) < 0)
        return;
    rk_next_ms = plat_ms() + RK_PUSH_MS;
    if (rk_sub & RK_SUB_METERS)
        rk_main_peak();
    if ((rk_sub & RK_SUB_METERS) && plat_ms() - rk_meter_ms >= RK_METER_MS) {
        uint8_t mt[20];
        rk_meter_ms = plat_ms() - rk_meter_ms < 2u * RK_METER_MS ? rk_meter_ms + RK_METER_MS : plat_ms();   /* 20 a second */
        (void)rk_send_frame(RK_METERS, mt, rk_meters_now(mt));       /* (no room: the next one) */
    }
    if (rk_sub & RK_SUB_CHANGES) {                 /* a part's steps changed (the panel, recording): re-read it */
        int p;
        for (p = 0; p < NPARTS; p++) {
            uint32_t hh = rk_part_hash(p);
            uint8_t a2[2];
            if (rk_phash_ok && hh == rk_phash[p])
                continue;
            a2[0] = (uint8_t)p;
            a2[1] = seq.ppat[p];
            if (rk_phash_ok && rk_send_frame(RK_PATTERN_CHANGED, a2, 2) < 0)
                break;
            rk_phash[p] = hh;
        }
        rk_phash_ok = 1;
    }
    if (rk_sub & RK_SUB_CHANGES) {                 /* the song and PERFORM, as they change */
        uint8_t a[20];
        uint32_t k = rk_perf_now(a), h = rk_hash(a, k);
        if (h != rk_perf_h && rk_send_frame(RK_PERF, a, k) >= 0)
            rk_perf_h = h;
        h = rk_hash((const uint8_t *)song()->bar, song()->len * sizeof(song_bar_t)) + song()->len;
        if (h != rk_song_h && rk_send_frame(RK_SONG_CHANGED, 0, 0) >= 0)
            rk_song_h = h;
    }
    {                                              /* the transport: whenever it differs from what was sent */
        uint8_t st[28];
        uint32_t k = rk_state_now(st), j, same = k == rk_state_n;
        for (j = 0; same && j < k; j++)
            same = st[j] == rk_state[j];
        if (!same && rk_send_frame(RK_STATE, st, k) >= 0) {
            for (j = 0; j < k; j++)
                rk_state[j] = st[j];
            rk_state_n = (uint8_t)k;
        }
    }
    for (tries = 0; tries < sizeof rk_dirty && n < RK_PUSH_FRAMES; tries++) {
        while (rk_dirty[rk_scan] && n < RK_PUSH_FRAMES) {
            uint32_t b = 0, k, t, v, i;
            uint8_t f[10];
            while (!(rk_dirty[rk_scan] >> b & 1u))
                b++;
            k = rk_scan * 8u + b;
            t = k / (NVOICES_MAX * NPARAMS_MAX);
            v = k / NPARAMS_MAX % NVOICES_MAX;
            i = k % NPARAMS_MAX;
            f[0] = 0xF0;
            f[1] = 0x7D;
            f[2] = 0x46;
            f[3] = 0x4C;
            f[4] = RK_CHANGE;
            f[5] = (uint8_t)t;
            f[6] = (uint8_t)v;
            f[7] = (uint8_t)i;
            f[8] = (uint8_t)(proj.sound.v[t][v][i] & 0x7Fu);
            f[9] = 0xF7;
            if (rk_wire_push(f, sizeof f) < 0)
                return;                            /* no room or nobody reading: the bit stays, sent later */
            rk_dirty[rk_scan] = (uint8_t)(rk_dirty[rk_scan] & ~(1u << b));
            n++;
        }
        if (n < RK_PUSH_FRAMES)
            rk_scan = (rk_scan + 1u) % sizeof rk_dirty;
    }
}

/* one request: a[0] the command, then its arguments (7-bit), na bytes in all */
static void rk_handle(const uint8_t *a, uint32_t na)
{
    uint32_t cmd = a[0], i;
    a++;
    na = na ? na - 1u : 0u;
    if (na && a[na - 1u] == 0xF7)                  /* (whether or not the framing left the end byte on) */
        na--;
    if (cmd != RK_SUBSCRIBE && cmd != RK_PARAM_DESC && cmd != RK_PARAM_GET && cmd != RK_PATTERN_GET && cmd != RK_VEL_GET &&
        cmd != RK_SONG_GET && cmd != RK_STATS && cmd != RK_CRASH && cmd != RK_HELLO && cmd != RK_ACC_GET && cmd != RK_ARP_GET && cmd != RK_ARP_DESC)
        ui.act_t = plat_ms();                      /* being played: UNDO takes the whole gesture as one step */
    rk_begin(cmd);
    switch (cmd) {
    case RK_HELLO:
        rk_b(RK_PROTO);
        rk_str("ReBorn-1 " X0X_VERSION, 24);
        rk_b(NTARGETS);
        rk_b(NVOICES_MAX);
        rk_b(NPARAMS_MAX);
        rk_b(NSTEPS);
        rk_b(NPARTS);
        break;
    case RK_PARAM_DESC: {                          /* t v i: kind max def value name unit [names..] */
        const x0x_param_t *d;
        char num[16], unit[8];
        if (na < 3u || !rk_param_ok(a[0], a[1], a[2]))
            return;                                /* no such parameter: no reply */
        d = engine_param(a[0], a[1], a[2]);
        rk_b(a[0]);
        rk_b(a[1]);
        rk_b(a[2]);
        rk_b(d->names ? 1u : 0u);
        rk_b(d->max);
        rk_b(d->def);
        rk_b(proj.sound.v[a[0]][a[1]][a[2]]);
        rk_str(d->name, 12);
        unit[0] = 0;
        pref_value_of(PR(R_ENG, a[0], a[1], a[2]), proj.sound.v[a[0]][a[1]][a[2]], num, unit);
        rk_str(unit, 8);
        for (i = 0; d->names && i <= d->max; i++)
            rk_str(d->names[i], 8);
        break;
    }
    case RK_PARAM_GET: {                           /* t v: which of the row's 16 exist (3 x 7 bits), its 16 values */
        uint32_t m = 0;
        if (na < 2u || a[0] >= NTARGETS || a[1] >= NVOICES_MAX)
            return;
        for (i = 0; i < NPARAMS_MAX; i++)
            if (rk_param_ok(a[0], a[1], i))
                m |= 1u << i;
        rk_b(a[0]);
        rk_b(a[1]);
        rk_b(m);
        rk_b(m >> 7);
        rk_b(m >> 14);
        for (i = 0; i < NPARAMS_MAX; i++)
            rk_b(m >> i & 1u ? proj.sound.v[a[0]][a[1]][i] : 0u);
        break;
    }
    case RK_PARAM_SET:                             /* t v i value: as a knob (stored, sounded, CC out, pushed) */
        if (na >= 4u && rk_param_ok(a[0], a[1], a[2]))
            pref_set(PR(R_ENG, a[0], a[1], a[2]), a[3]);
        return;
    case RK_SUBSCRIBE:                             /* mask: the current state follows as pushes */
        rk_subs[rk_from] = na ? a[0] : 0u;
        rk_sub = rk_subs[0] | rk_subs[1];
        live_stop(rk_held);                        /* (a page started again: its fingers are gone) */
        rk_held = 0;
        rk_state_n = 0;
        rk_perf_h = rk_song_h = 0;
        rk_ph_ok = 0;
        rk_phash_ok = 0;
        rk_b(rk_subs[rk_from]);
        break;
    case RK_PATTERN_GET: {                         /* part, pattern: len rate dir transpose, then the steps */
        const pattern_t *pt;
        if (na < 2u || a[0] >= NPARTS || a[1] >= NPAT)
            return;
        pt = &proj.pat[a[1]];
        rk_b(a[0]);
        rk_b(a[1]);
        if (a[0] < NKIT) {                         /* drums: 11 tracks + accent, 64 steps each (10 bytes) */
            const dpart_t *d = &pt->drum[a[0]];
            rk_b(d->len);
            rk_b(d->rate);
            rk_b(0);
            rk_b(0);
            for (i = 0; i < NDRUM; i++)
                rk_bits7(d->hit[i]);
            rk_bits7(d->accent);
            {                                      /* the drums' own lengths, 0 = the part's */
                int k = motion_find(proj.arr.lane, a[1], a[0], T_DLEN, a[0] << 4, 0);
                for (i = 0; i < NDRUM; i++)
                    rk_b((uint32_t)seq_dlen(k < 0 ? 0 : proj.arr.lane[k].val, (int)i));
            }
        } else {                                   /* a 303: note, flags (gate | accent | slide) per step */
            const bpart_t *bp = &pt->bass[a[0] - NKIT];
            rk_b(bp->len);
            rk_b(bp->rate);
            rk_b(bp->dir);
            rk_b(bp->transpose);
            for (i = 0; i < NSTEPS; i++) {
                rk_b(bp->step[i].note);
                rk_b(bp->step[i].flags);
            }
        }
        break;
    }
    case RK_STEP_SET:                              /* part, step, then drum: track (11 = accent), on (2: accented, this
                                                    * drum alone); 303: note, flags.
                                                    * In the pattern the part plays */
        if (na < 3u || a[0] >= NPARTS || a[1] >= NSTEPS)
            return;
        if (a[0] < NKIT) {
            dpart_t *d = &pat_of(a[0])->drum[a[0]];
            uint32_t *m = a[2] < NDRUM ? d->hit[a[2]] : d->accent;
            if (na < 4u || a[2] > NDRUM)
                return;
            if (sm_get(m, a[1]) != (a[3] != 0))
                sm_flip(m, a[1]);
            if (a[2] < NDRUM)
                drum_acc_set(a[0], a[2], a[1], a[3] == 2u);
        } else {
            bstep_t *st = &pat_of(a[0])->bass[a[0] - NKIT].step[a[1]];
            if (na < 4u)
                return;
            st->note = a[2] & 127u;
            st->flags = a[3] & (BS_GATE_MASK | BS_ACCENT | BS_SLIDE);
        }
        mark_dirty();
        return;
    case RK_LEN_SET:                               /* part, voice (127: the part's own), steps 1-64 (a drum: 0 = the part's).
                                                    * In the pattern the part plays */
        if (na < 3u || a[0] >= NPARTS || a[2] > NSTEPS)
            return;
        if (a[1] == 127u) {
            if (a[2])
                pref_set(PR(a[0] < NKIT ? R_DLEN : R_BLEN, a[0] < NKIT ? a[0] : a[0] - NKIT, 0, 0), a[2] - 1);
        } else if (a[0] < NKIT && a[1] < NDRUM)
            pref_set(PR(R_VLEN, a[0], a[1], 0), (a[2] ? a[2] : pat_of(a[0])->drum[a[0]].len) - 1);
        return;
    case RK_VEL_GET: {                             /* part, pattern, voice (0 on a 303): the voices that have
                                                    * velocities (2 x 7 bits), then this one's 64 steps, 0 = none */
        uint32_t m = 0;
        int k = -1;
        if (na < 3u || a[0] >= NPARTS || a[1] >= NPAT || a[2] >= (a[0] < NKIT ? NDRUM : 1))
            return;
        for (i = 0; i < NLANE; i++) {
            const lane_t *l = &proj.arr.lane[i];
            if (l->used && l->t == T_VEL && l->part == a[0] && l->pat == a[1]) {
                m |= 1u << (l->v & 15);
                if ((l->v & 15) == a[2])
                    k = (int)i;
            }
        }
        for (i = 0; i < 3u; i++)
            rk_b(a[i]);
        rk_b(m);
        rk_b(m >> 7);
        for (i = 0; i < NSTEPS; i++)
            rk_b(k >= 0 && proj.arr.lane[k].val[i] != MOT_NONE ? proj.arr.lane[k].val[i] : 0u);
        break;
    }
    case RK_ACC_GET:                               /* drum machine, pattern: each drum's own accents, 64 steps each (10 bytes) */
        if (na < 2u || a[0] >= NKIT || a[1] >= NPAT)
            return;
        rk_b(a[0]);
        rk_b(a[1]);
        for (i = 0; i < NDRUM; i++) {
            const int k = motion_find(proj.arr.lane, a[1], a[0], T_DACC, a[0] << 4 | (int)i / DACC_N, 0);
            uint32_t m[NSW] = {0}, s;
            for (s = 0; k >= 0 && s < NSTEPS; s++)
                if (acc_of(proj.arr.lane[k].val, (int)i, (int)s))
                    sm_set(m, (int)s);
            rk_bits7(m);
        }
        break;
    case RK_ARP_GET: {                             /* 303 (part 2, 3), pattern: its arpeggiator's 16 values, its scale's notes
                                                    * from the root up (2 x 7 bits) */
        const uint8_t *set;
        int k;
        if (na < 2u || a[0] < NKIT || a[0] >= NPARTS || a[1] >= NPAT)
            return;
        k = motion_find(proj.arr.lane, a[1], a[0], T_ARP, a[0] << 4, 0);
        set = k < 0 ? 0 : proj.arr.lane[k].val;
        rk_b(a[0]);
        rk_b(a[1]);
        for (i = 0; i < NARP; i++)
            rk_b((uint32_t)arp_get(set, (int)i));
        k = scale_mask(arp_get(set, A_SCALE));
        rk_b((uint32_t)k);
        rk_b((uint32_t)k >> 7);
        break;
    }
    case RK_ARP_SET:                               /* 303, which value, value. In the pattern it plays */
        if (na >= 3u && a[0] >= NKIT && a[0] < NPARTS && a[1] < NARP && a[2] <= ARP_P[a[1]].max)
            pref_set(PR(R_ARP, a[0] - NKIT, 0, a[1]), a[2]);
        return;
    case RK_ARP_DESC:                              /* which value, from: max, default, name, then the names of its values from
                                                    * `from` on, as many as fit (none: numbers, or no more) */
        if (na < 2u || a[0] >= NARP)
            return;
        rk_b(a[0]);
        rk_b(a[1]);
        rk_b(ARP_P[a[0]].max);
        rk_b(ARP_P[a[0]].def);
        rk_str(ARP_P[a[0]].name, 12);
        for (i = a[1]; ARP_P[a[0]].names && i <= ARP_P[a[0]].max && rk_n + 14u < sizeof rk_out; i++)
            rk_str(ARP_P[a[0]].names[i], 12);
        break;
    case RK_SCALE_SET:                             /* 303, note 0-11 (C-B): in or out of its scale, as a key on SCALE */
        if (na >= 2u && a[0] >= NKIT && a[0] < NPARTS && a[1] < 12u)
            scale_key(a[0] - NKIT, a[1]);
        return;
    case RK_VEL_SET:                               /* part, voice, step, velocity 1-127 (0: the plain one). In the pattern
                                                    * the part plays */
        if (na < 4u || a[0] >= NPARTS || a[1] >= (a[0] < NKIT ? NDRUM : 1) || a[2] >= NSTEPS)
            return;
        lane_put(a[0], a[1], T_VEL, a[2], a[3] ? a[3] : MOT_NONE);
        return;
    case RK_TRANSPORT:                             /* 0 stop, 1 play, 2 rec on/off, 3 tempo (BPM x 10, 2 bytes) */
        if (na < 1u)
            return;
        if (perf_testing())                        /* (the PERF test owns the transport) */
            return;
        if (a[0] == 1 && !seq.playing && rk_song)
            seq.song_on = 1;
        if ((a[0] == 0 && seq.playing) || (a[0] == 1 && !seq.playing))
            transport_toggle();                    /* (never the panel's button: HOME + PLAY is a redo there) */
        else if (a[0] == 2)
            rec_toggle();
        else if (a[0] == 3 && na >= 3u) {
            float bpm = (float)((a[1] & 127) | (a[2] & 127) << 7) / 10.0f;
            seq.bpm = bpm < 20.0f ? 20.0f : bpm > 275.0f ? 275.0f : bpm;
            mark_dirty();
        }
        return;
    case RK_SONG_GET:                              /* from bar (2): that bar, the song's bars (2), then up to 16 bars, each
                                                    * its patterns (5), mutes, repeats - 1 */
        if (na < 2u)
            return;
        rk_b(a[0]);
        rk_b(a[1]);
        rk_b(song()->len);
        rk_b(song()->len >> 7);
        for (i = a[0] | (uint32_t)a[1] << 7, cmd = i + 16u; i < song()->len && i < cmd; i++) {
            const song_bar_t *b = &song()->bar[i];
            uint32_t k;
            for (k = 0; k < SONG_PARTS + 2u; k++)
                rk_b(k < SONG_PARTS ? b->pat[k] : k == SONG_PARTS ? b->mute & 31u : b->mute >> 5);
        }
        break;
    case RK_SONG_SET: {                            /* what, bar (2), value. What: 0-3 a part's pattern (4: the free place), 5 the mutes, 6 repeats - 1,
                                                    * 7 the song this many bars long, 8 a bar put in before, 9 the bar out,
                                                    * 10 the song on / off, 11 the bar PLAY starts at */
        uint32_t k;
        if (na < 4u || a[0] > 11u || perf_testing())
            return;
        k = a[1] | (uint32_t)a[2] << 7;
        if (a[0] == 10u) {
            rk_song = a[3] != 0;
            if (seq.playing)
                seq.song_on = rk_song;
            return;
        }
        if (a[0] == 7u)
            pref_set(PR(R_SLEN, 0, 0, 0), (int)(k > NSONG ? NSONG : k));
        else {
            song_bar_t *b = &song()->bar[k];
            if (k >= NSONG || k > song()->len)
                return;
            ui.song_sel = (uint8_t)k;              /* (the SONG screen shows it) */
            if (a[0] == 11u)
                return;
            if (a[0] < 7u)
                song_fill((int)k);
            if (a[0] < SONG_PARTS)
                b->pat[a[0]] = a[3] & (NPAT - 1u);
            else if (a[0] == 5u)
                b->mute = (uint8_t)((b->mute & 0xE0u) | (a[3] & 31u));
            else if (a[0] == 6u)
                b->mute = (uint8_t)((b->mute & 31u) | a[3] << 5);
            else
                run_action(a[0] == 8u ? ACT_SONG_INS : ACT_SONG_DEL, 0);
        }
        mark_dirty();
        return;
    }
    case RK_PERFORM: {                             /* what, value. 0-31 an effect (PF_*): 0 let go, 1 held, 2 latched; 32 target,
                                                    * 33 REPEAT's length, 34 its fall, 35, 36 the amounts, 37 the crossfader,
                                                    * 38 store SCENE A / B, 39 FILL, 40 QUANTISE, 41 RELOAD, 42 PERFORM REC,
                                                    * 43 FILL the next bar; 127: still holding (at least each second) */
        uint32_t w, v;
        if (na < 2u || perf_testing())
            return;
        w = a[0];
        v = a[1];
        rk_held_t = plat_ms();
        if (w < NPF && PF_N[w][0]) {
            rk_held &= ~(1u << w);
            live_stop(1u << w);
            if (v) {
                live.part_of[w] = 0;
                live_start((int)w);
                if (v == 2u)
                    live.latched |= 1u << w;
                else
                    rk_held |= 1u << w;
            }
        } else if (w - 32u < 6u) {
            static const uint8_t MAX[6] = {NTG - 1, NREP - 1, 12, 127, 127, 127};
            w -= 32u;
            *RK_LIVE[w] = (uint8_t)(v > MAX[w] ? MAX[w] : v);
            if (w == 1u)
                seq_repeat_len(&seq, live.rep_len);
            else if (w == 2u)
                seq_repeat_fall(&seq, live.rep_fall);
            else if (w - 3u < 2u && (live.on >> live.last_fx & 1u) && live_has_amount(live.last_fx))
                live_fx(live.last_fx, 1);
        }
        else if (w == 38u && v < 2u)
            live_scene_store((int)v);
        else if (w == 39u)
            live.fill_mode = v ? 2 : 0;
        else if (w == 40u)
            live.quantise = v != 0;
        else if (w == 41u)
            live_reload();
        else if (w == 42u) {
            if (v != (uint32_t)(seq.song_on && ui.rec))
                live_black(10, 1);
        } else if (w == 43u)
            engine_fill_next_bar();
        return;
    }
    case RK_PATTERN_SEL:                           /* part (127: all), pattern: cued as PRESETS does */
        if (na < 2u || a[1] >= NPAT || (a[0] >= NPARTS && a[0] != 127u))
            return;
        seq_chain(&seq, 0, 0);
        if (a[0] == 127u)
            seq_cue(&seq, a[1]);
        else
            seq_cue_part(&seq, a[0], a[1]);
        return;
    case RK_MUTE:                                  /* part, voice (127: the whole part), on */
        if (na < 3u || a[0] >= NPARTS)
            return;
        if (a[1] == 127u) {
            if (live.quantise && seq.playing)      /* QUANTISE: at the bar's end; again before it: not at all */
                live_mute(a[0]);
            else if (part_muted(a[0]) != (a[2] != 0))
                mute_part(a[0]);
        } else if (a[0] < NKIT && a[1] < NDRUM && track_muted(a[0], a[1]) != (a[2] != 0)) {
            mute_track(a[0], a[1]);
        }
        return;
    case RK_SOLO:                                  /* part (127: every solo off), voice (127: the whole part), on */
        if (na < 3u || (a[0] >= NPARTS && a[0] != 127u))
            return;
        if (a[0] == 127u)
            solo_clear();
        else if (a[1] == 127u) {
            if (part_soloed(a[0]) != (a[2] != 0))
                solo_part(a[0]);
        } else if (a[0] < NKIT && a[1] < NDRUM && track_soloed(a[0], a[1]) != (a[2] != 0)) {
            solo_track(a[0], a[1]);
        }
        return;
    case RK_STATS: {                               /* load %, peak % since the last ask, dropouts, guard on, its count, cores,
                                                    * Bluetooth (PLAT_BT_*) and its name */
        uint32_t pk = plat_cpu_peak_pct(), i;
        char nm[28];
        rk_b(plat_cpu_pct() > 127u ? 127u : plat_cpu_pct());
        rk_b(pk > 127u ? 127u : pk);
        rk_b(plat_xruns());
        rk_b(plat_xruns() >> 7);
        rk_b((uint32_t)engine_guard_active());
        rk_b(eng_guard_count);
        rk_b(eng_guard_count >> 7);
        rk_b(plat_cpu2_on() ? 2u : 1u);
        rk_b((uint32_t)plat_bt_state());
        plat_bt_name(nm, sizeof nm);
        for (i = 0; i < sizeof nm && nm[i]; i++)
            rk_b((uint8_t)nm[i]);
        break;
    }
    case RK_PANEL:                                 /* what (a button 0.., 32 + a key, 64 + a knob), then for how long
                                                    * (x 20 ms), or the knob's turns + 64 */
        if (na < 2u)
            return;
        if (a[0] == 127u && a[1] == 82u && !seq.playing)
            plat_restart("RESTARTING");            /* (127 'R': only when stopped) */
        else if (a[0] == 126u)
            plat_bt_short(a[1] != 0);               /* (126, 0: Bluetooth with long packets till the restart) */
        else if (a[0] < 64u)
            rp_press(a[0], 20u * (a[1] & 127u));
        else if (a[0] < 64u + NE)
            rp_enc[a[0] - 64u] = (int8_t)(rp_enc[a[0] - 64u] + (int)(a[1] & 127) - 64);
        return;
    case RK_CRASH: {                               /* from word a[0]: how many there are, then up to 16, 5 x 7 bits each */
        uint32_t w[56], n = plat_bbox(w, 56), i, k;
        rk_b(n);
        for (i = na ? a[0] & 127u : 0, k = 0; i < n && k < 16u; i++, k++) {
            rk_b(w[i]);
            rk_b(w[i] >> 7);
            rk_b(w[i] >> 14);
            rk_b(w[i] >> 21);
            rk_b(w[i] >> 28);
        }
        break;
    }
    default:
        return;                                    /* not yet: no reply */
    }
    rk_out[rk_n++] = 0xF7;
    rk_wire_reply(rk_out, rk_n);
}
