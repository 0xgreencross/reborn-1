/* SPDX-License-Identifier: GPL-3.0-only */
/* A monkey on the whole app: random buttons, keys, knobs, MIDI, rack messages, saves and reboots
 * against the simulated FM-1 (host/x0x_host.c, included whole), built with the address and undefined
 * behaviour sanitizers, and what must always hold checked as it goes:
 *   - the output is finite and under its limit, and falls silent once stopped;
 *   - every value of the project is in its range;
 *   - stopped, with every performance effect let go, the engine plays the project's own sound;
 *   - the sound never has to start anew for an invalid number (engine.c, sound_guard);
 *   - a save and a reboot bring the same project back.
 * A seed plays other actions when built with gcc than with clang: they work out a call's arguments in another order.
 *   stress SEED ACTIONS [LOG [QUIET]]     LOG: every action as an x0x_host script, to replay by hand */
#define main x0x_host_main
#include "../host/x0x_host.c"
#undef main
#include <stdarg.h>

static uint8_t sh[NTARGETS][NVOICES_MAX][NPARAMS_MAX], sh_ok[NTARGETS][NVOICES_MAX][NPARAMS_MAX];
static int8_t shf[NTARGETS][NVOICES_MAX][NPARAMS_MAX];         /* and the tenths of a dB beside it */
static uint32_t drops, fails, nact;
static FILE *lg;
void stress_param(int t, int v, int i, int val);
void stress_drop(void);
void stress_param(int t, int v, int i, int val)
{
    if (t < 0 || t >= NTARGETS || v < 0 || v >= NVOICES_MAX || i < 0 || i >= NPARAMS_MAX) {
        fprintf(stderr, "FAIL: engine set out of range %d %d %d = %d\n", t, v, i, val);
        fails++;
        return;
    }
    {
        int d;
        const int db = engine_db10(t, v, i, 64, &d);
        sh[t][v][i] = (uint8_t)(db ? val & 127 : val);
        shf[t][v][i] = (int8_t)(db ? ((val >> 7 & 31) ^ 16) - 16 : 0);
    }
    sh_ok[t][v][i] = 1;
    if (t == T_MST && v == 0 && i == MST_COMP1)
        shf[t][0][MST_THRESH] = shf[t][0][MST_MAKEUP] = 0;
    if (t == T_MST && v == 0 && i == MST_COMP1)          /* the macros set these in the engine */
        master_comp1_pots(val, &sh[t][0][MST_THRESH], &sh[t][0][MST_RATIO], &sh[t][0][MST_MAKEUP]);
    if (t == T_MST && v == 0 && i == MST_DJF)
        master_djf_pots(val, &sh[t][0][MST_MODE], &sh[t][0][MST_CUTOFF]);
}
void stress_drop(void) { drops++; }

static uint32_t rs;
static uint32_t rnd(uint32_t n)
{
    rs ^= rs << 13;
    rs ^= rs >> 17;
    rs ^= rs << 5;
    return (rs >> 3) % n;
}
static void lgf(const char *f, ...)
{
    va_list a;
    if (!lg)
        return;
    va_start(a, f);
    vfprintf(lg, f, a);
    va_end(a);
}
static void bad(const char *f, ...)
{
    va_list a;
    fails++;
    if (fails > 60)
        return;
    fprintf(stderr, "FAIL @%u act %u view %s part %d ovl %d: ", now_ms, nact, VIEW_N[ui.view], ui.part, ui.overlay);
    va_start(a, f);
    vfprintf(stderr, f, a);
    va_end(a);
    fprintf(stderr, "\n");
    lgf("# FAIL here (action %u)\n", nact);
}

static void W(uint32_t ms) { lgf("wait %u\n", ms); run_ms(ms); }
static void btn(int b, int down)
{
    lgf("%s %s\n", down ? "press" : "release", BTN_N[b]);
    if (down) held_btn |= 1u << b; else held_btn &= ~(1u << b);
    run_ms(2);
}
static void key(int k, int down)
{
    lgf("key %d %s\n", k, down ? "down" : "up");
    set_keys(down ? held_keys | 1u << k : held_keys & ~(1u << k));
    run_ms(2);
}
static void turn(int e, int n)
{
    int s = n > 0 ? 1 : -1, g = (int)rnd(3) ? 20 : 80;
    lgf("turn %s %d %d\n", ENC_N[e], n, g);
    for (; n; n -= s) {
        enc_acc[e] += s;
        run_ms((uint32_t)g);
    }
}
static void midi(uint32_t a, uint32_t b, uint32_t c)
{
    lgf("midi %02X %02X %02X\n", a, b, c);
    min_q[mi_w++ % MQ] = (a >= 0xF0 ? 0x0Fu : a >> 4) | a << 8 | b << 16 | c << 24;
}
static void let_go(void)
{
    int i;
    for (i = 0; i < NKEYS; i++) if (held_keys >> i & 1u) key(i, 0);
    for (i = 0; i < NB; i++) if (held_btn >> i & 1u) btn(i, 0);
}

static void check_ranges(void)
{
    int t, v, i, p;
    for (t = 0; t < NTARGETS; t++)
        for (v = 0; v < engine_nvoices(t); v++)
            for (i = 0; i < engine_nparams(t, v) && i < NPARAMS_MAX; i++) {
                const x0x_param_t *d = engine_param(t, v, i);
                if (d && proj.sound.v[t][v][i] > d->max)
                    bad("sound %d %d %d (%s) = %d over %d", t, v, i, d->name, proj.sound.v[t][v][i], d->max);
            }
    for (p = 0; p < NPARTS; p++)
        if (seq.ppat[p] >= NPAT) bad("part %d plays pattern %d", p, seq.ppat[p]);
    if (!(seq.bpm >= 20.0f && seq.bpm <= 300.0f)) bad("tempo %f", (double)seq.bpm);
    if (proj.arr.song.len > NSONG) bad("song length %d", proj.arr.song.len);
    for (i = 0; i < proj.arr.song.len; i++)
        for (p = 0; p < NPARTS; p++)
            if (proj.arr.song.bar[i].pat[p] >= NPAT) bad("song bar %d part %d pattern %d", i, p, proj.arr.song.bar[i].pat[p]);
    for (i = 0; i < NPAT; i++) {
        for (p = 0; p < NKIT; p++)
            if (proj.pat[i].drum[p].len > NSTEPS || proj.pat[i].drum[p].rate > 3) bad("pat %d kit %d len %d rate %d", i, p, proj.pat[i].drum[p].len, proj.pat[i].drum[p].rate);
        for (p = 0; p < NBASS; p++) {
            const bpart_t *b = &proj.pat[i].bass[p];
            if (b->len > NSTEPS || b->rate > 3 || b->dir > 3 || b->transpose > 48) bad("pat %d bass %d len %d rate %d dir %d tr %d", i, p, b->len, b->rate, b->dir, b->transpose);
        }
    }
    for (i = 0; i < NLANE; i++) {                         /* the drums' own lengths: 1-64 or none, on the two kits only */
        const lane_t *l = &proj.arr.lane[i];
        if (!l->used || l->t != T_DLEN) continue;
        if (l->part >= NKIT || l->v != l->part << 4 || l->i) bad("drum lengths' lane part %d v %d", l->part, l->v);
        for (v = 0; v < NSTEPS; v++)
            if (l->val[v] != MOT_NONE && (v >= NDRUM || l->val[v] < 1 || l->val[v] > NSTEPS)) bad("drum %d length %d", v, l->val[v]);
    }
    for (i = 0; i < NLANE; i++) {                         /* a 303's arpeggio: 16 values it knows, at least one of them set */
        const lane_t *l = &proj.arr.lane[i];
        int set = 0;
        if (!l->used || l->t != T_ARP) continue;
        if (l->part < NKIT || l->part >= NPARTS || l->v != l->part << 4 || l->i) bad("arpeggio's lane part %d v %d", l->part, l->v);
        for (v = 0; v < NSTEPS; v++)
            if (l->val[v] != MOT_NONE) {
                set = 1;
                if (v >= NARP || l->val[v] > ARP_P[v].max || l->val[v] == ARP_P[v].def) bad("arpeggio value %d: %d", v, l->val[v]);
            }
        if (!set) bad("an empty arpeggio lane");
    }
    for (p = 0; p < NBASS; p++)
        if (arp[p].nk > ARP_NKEYS || arp[p].n > ARP_NCHORD || arp[p].sounding > 128) bad("arpeggio %d: %d keys, chord of %d, sounds %d", p, arp[p].nk, arp[p].n, arp[p].sounding);
    if (ui.part >= NPARTS) bad("ui.part %d", ui.part);
}

static float peak_w, dc_w;
static void check_out(void)
{
    if (!(peak_out <= 1.0f)) bad("output peak %f", (double)peak_out);
    if (peak_out > peak_w) peak_w = peak_out;
    peak_out = 0.0f;
    if (fit_over) {                                       /* a text wider than its place, whatever its size */
        bad("does not fit: %s", fit_over);
        fit_over = 0;
    }
    if (ui.msg_until && strlen(ui.msg) >= sizeof ui.msg - 1u) bad("message cut: %s", ui.msg);
    if (!rnd(40)) {
        lgf("whole\n");
        if (screen_whole(0)) bad("the screen is not as it would be drawn anew");
    }
}

/* everything let go and stopped: silence, and the engine at the project's own values */
static void settle(void)
{
    int t, v, i, n = 0, tries;
    let_go();
    W(700);
    if (rk_held) W(RK_HOLD_MS);                           /* the app's fingers: gone when it stays silent */
    for (tries = 0; tries < 6 && (rp_hold[0].on || rp_hold[1].on); tries++) W(500);   /* a button the PANEL request holds, up to 2.5 s (seed 25621:
                                                           * ENV, so that SEL was not PUNCH's) */
    for (tries = 0; tries < 6 && ui.overlay; tries++) { btn(B_HOME, 1); btn(B_HOME, 0); W(60); }
    for (i = 0; i < NPARTS; i++)                          /* each part's channel as GLO has it now (seed 10785) */
        if (seq.ch[i] != SEQ_CH_OFF) midi(0xB0u | seq.ch[i], 123, 0);
    for (i = 0; i < NBASS; i++)                           /* a held arpeggio plays on by design, and one whose channel is OFF hears no
                                                           * all-notes-off (seed 201 built with clang): its HOLD let go, as SEL on ARP does */
        if (seq.ch[PART_303A + i] == SEQ_CH_OFF && arp[i].hold) { engine_arp(i, EA_HOLD, 0, 0); lgf("# arpeggio %d let go\n", i); }
    midi(0xFC, 0, 0);
    W(60);
    if (perf_testing()) W(20000);
    if (seq.playing) { bad("still playing after a MIDI stop"); return; }
    /* effects latched: PERFORM's RELOAD lets them go. It also brings the saved sound back: save first */
    lgf("# settle\n");
    ui_flush();
    if (live.on || live.scene_x || live.fill_mode || live.scene_on) {
        if (live.latched) { live_reload(); lgf("# reload\n"); }
        else if (live.scene_x || live.scene_on) live_reload();   /* (the crossfader moved: scene A plays, not the project) */
        else if (live.on) bad("effects still on with every key up: %08X", live.on);
    }
    if (live.echo_on) {                                   /* PUNCH's ECHO, turned with nothing held: SEL (or leaving PUNCH) brings it back */
        btn(B_SEL, 1); W(20); btn(B_SEL, 0);
        if (live.echo_on) bad("SEL left PUNCH's ECHO on");
    }
    W(300);
    for (t = 0; t < NTARGETS; t++)
        for (v = 0; v < engine_nvoices(t); v++)
            for (i = 0; i < engine_nparams(t, v) && i < NPARAMS_MAX; i++)
                if (sh_ok[t][v][i] && !(t == T_FX && v == 1 && i == 0) && (sh[t][v][i] != proj.sound.v[t][v][i] || shf[t][v][i] != engine_fine(&proj.sound, t, v, i)) && n++ < 12)
                    bad("engine %d %d %d (%s %s) plays %d, the project says %d", t, v, i, engine_voice_name(t, v),
                        engine_param(t, v, i)->name, sh[t][v][i], proj.sound.v[t][v][i]);
    if (n) engine_apply_sound(&proj.sound);              /* (each fault told once) */
}
static void silence(void)
{
    uint32_t i;
    for (i = 0; i < 24; i++) {                            /* echoes and long reverbs may take a while, longer under a
                                                           * compressor with all its makeup (seed 10202: 21 s, then gone) */
        W(1500);
        peak_out = 0.0f;
        run_ms(100);
        if (peak_out < 0.001f) return;
    }
    for (i = 0; i < 2 * NINS; i++) {                      /* (a CHORUS with HISS up on the mix or on Bus B hisses on: its own sound) */
        const uint8_t *q = &proj.sound.v[T_MIX][i < NINS ? MIX_BUSINS_V : MIX_BUSB_INS_V][i % NINS * FXI_NPOTS];
        if (q[FXI_MODEL] == FXI_CHORUS && q[FXI_P1 + 2]) { lgf("# a bus's chorus hisses\n"); return; }
    }
    bad("not silent 38 s after the stop: %.1f dBFS", 20.0 * log10((double)peak_out + 1e-9));
    for (i = 0; i < NPARTS; i++)
        fprintf(stderr, "   %s: peak %d, muted %d, inserts %d %d\n", PART_N[i], eng_peak[i], part_muted((int)i),
                proj.sound.v[T_MIX][MIX_INS_V + i][FXI_MODEL], proj.sound.v[T_MIX][MIX_INS_V + i][FXI_NPOTS + FXI_MODEL]);
    fprintf(stderr, "   delay fdbk %d, slots %d %d\n", proj.sound.v[T_FX][0][FX_DL_FDBK], proj.sound.v[T_FX][2][0], proj.sound.v[T_FX][3][0]);
}

static project_t snap;
static void reboot_check(void)
{
    uint32_t i, n = 0;
    const uint8_t *a = (const uint8_t *)&snap, *b = (const uint8_t *)&proj;
    settle();
    ui_flush();
    if (ui_dirty()) { lgf("# unsaved (memory full?)\n"); return; }
    snap = proj;
    lgf("reboot\n");
    memset(&proj, 0, sizeof proj);
    boot();
    W(50);
    for (i = 0; i < sizeof proj; i++)
        if (a[i] != b[i] && n++ < 6)
            bad("reboot changed project byte %u: %d -> %d", i, a[i], b[i]);
}

/* what each seed leans on (seed % 6): 0 everything alike, 1 the punch-ins, 2 the sound's pots over their whole
 * range, 3 held steps and the pages that edit them, 4 solo and mute on every page while it plays, 5 the arpeggiators */
static int mode;
static void lean(void)
{
    int k = (int)rnd(NKEYS);
    if (mode == 1) {
        if (ui.view != V_PUNCH && rnd(3)) { btn(B_FX, 1); W(20); btn(B_FX, 0); W(20); }
        if (!seq.playing && rnd(3)) { btn(B_PLAY, 1); W(20); btn(B_PLAY, 0); }
        if (!rnd(6)) { int b = rnd(2) ? B_OCTUP : B_OCTDN; btn(b, 1); W(20); btn(b, 0); }
        if (!rnd(9)) { btn(rnd(2) ? B_SAVE : B_HOME, 1); }
        key(k, !(held_keys >> k & 1u));
        W(rnd(4) ? rnd(150) : rnd(1500));
        if (!rnd(3)) { key(k, !(held_keys >> k & 1u)); W(rnd(200)); }
        if (!rnd(3)) turn(EN_K1 + (int)rnd(4), rnd(2) ? 3 : -3);
        if (!rnd(8)) turn(EN_ALGO, rnd(2) ? 1 : -1);
        if (!rnd(5)) let_go();
    } else if (mode == 2) {                               /* any pot, any value (the rack's PARAM_SET, 4 at a time) */
        int j;
        for (j = 0; j < 4; j++) {
            int t = (int)rnd(NTARGETS), v = (int)rnd((uint32_t)engine_nvoices(t)), np = engine_nparams(t, v);
            int i = np > 0 ? (int)rnd((uint32_t)np) : 0;
            const x0x_param_t *d = engine_param(t, v, i);
            uint8_t f[5];
            if (!d) continue;
            f[0] = 43; f[1] = (uint8_t)t; f[2] = (uint8_t)v; f[3] = (uint8_t)i;
            f[4] = (uint8_t)(rnd(3) == 0 ? 0 : rnd(2) ? d->max : rnd(d->max + 1u));
            lgf("rack 43 %d %d %d %d\n", t, v, i, f[4]);
            rk_handle(f, 5);
            run_ms(1);
        }
        if (!seq.playing && rnd(2)) { btn(B_PLAY, 1); W(20); btn(B_PLAY, 0); }
        W(rnd(400));
    } else if (mode == 4) {
        static const uint8_t PGS[8] = {B_EDIT, B_LFO, B_HOME, B_ARP, B_SEQ, B_FX, B_SEL, B_SEL};
        int m = rnd(2) ? B_SEL : B_HOME, i;
        if (!seq.playing) { btn(B_PLAY, 1); W(20); btn(B_PLAY, 0); }
        if (!rnd(5)) { int b = PGS[rnd(8)]; btn(b, 1); W(20); btn(b, 0); W(20); }
        btn(m, 1);
        W(rnd(40));
        for (i = (int)rnd(4); i >= 0; i--) { k = (int)rnd(NKEYS); key(k, 1); W(rnd(60)); key(k, 0); }
        if (!rnd(6)) { btn(m == B_SEL ? B_HOME : B_SEL, 1); W(10); btn(m == B_SEL ? B_HOME : B_SEL, 0); }
        btn(m, 0);
        W(rnd(500));
        if (!rnd(10)) {                                   /* SAVE + SEL: whatever was soloed, none is now. HOME + SEL, twice: at once, nothing is muted or left on either */
            const int all = (int)rnd(2);
            let_go();
            if (rk_held) W(RK_HOLD_MS);                       /* (nor a finger on the web page: what it holds goes on, by design; seed 18286) */
            for (i = 0; i < 6 && ui.overlay; i++) { btn(B_HOME, 1); btn(B_HOME, 0); W(60); }
            if (perf_testing() || rp_hold[0].on || rp_hold[1].on) return;   /* (PANEL still holds a button: GLO + HOME is a card) */
            btn(all ? B_HOME : B_SAVE, 1); W(20); btn(B_SEL, 1); W(20); btn(B_SEL, 0); W(20);
            if (all) { btn(B_SEL, 1); W(20); btn(B_SEL, 0); W(20); }
            btn(all ? B_HOME : B_SAVE, 0); W(40);
            if (seq.solo) bad("%s + SEL left a solo on: %08X", all ? "HOME" : "SAVE", seq.solo);
            if (all && !seq.song_on && ((seq.mute | seq.vmute) || engine_unmuting())) bad("HOME + SEL left a mute on: %08X %08X, drop %08X", seq.mute, seq.vmute, seq.drop);
            if (all && (live.latched || live.fill_mode || live.all_pend)) bad("HOME + SEL left on: %08X, FILL %d, waiting %d", live.latched, live.fill_mode, live.all_pend);
            if (seq_silent(&seq) != (seq.mute | seq.vmute | seq.drop)) bad("no solo, yet other than the mutes is silent: %08X, drop %08X, on %08X", seq_silent(&seq), seq.drop, live.on);   /* (DROP, held or latched, silences by design) */
        }
    } else if (mode == 5) {                               /* the arpeggiators: every setting, keys on every screen, HOLD, notes over MIDI */
        int b = (int)rnd(NBASS), i, n = 0;
        uint8_t f[4];
        if (is_drum()) turn(EN_ALGO, -3);
        if (rnd(3)) {
            f[0] = 73; f[1] = (uint8_t)(PART_303A + b); f[2] = (uint8_t)(rnd(3) ? rnd(NARP) : A_ON); f[3] = (uint8_t)rnd(ARP_P[f[2]].max + 1u);
            lgf("rack 73 %d %d %d\n", f[1], f[2], f[3]);
            rk_handle(f, 4);
            run_ms(1);
        }
        if (!rnd(4)) { const int o = (int[]){B_ARP, B_ARP, B_ARP, B_SEQ, B_ENV, B_REC, B_PLAY}[rnd(7)]; btn(o, 1); W(20); btn(o, 0); }
        if (arp_view() && !rnd(5)) { btn(B_SEL, 1); W(20); btn(B_SEL, 0); }
        if (!rnd(6)) { const int o = rnd(2) ? B_OCTUP : B_OCTDN; btn(o, 1); W(20); btn(o, 0); }
        key(k, !(held_keys >> k & 1u));
        W(rnd(4) ? rnd(200) : rnd(1500));
        if (!rnd(3)) { midi((rnd(2) ? 0x90u : 0x80u) | seq.ch[PART_303A + b], 30 + rnd(40), 100); W(rnd(100)); }
        if (!rnd(8)) {                                    /* every key up and no HOLD: nothing plays on */
            let_go();
            for (i = 0; i < NBASS; i++)
                if (seq.ch[PART_303A + i] != SEQ_CH_OFF) midi(0xB0u | seq.ch[PART_303A + i], 123, 0);
            W(200);
            for (i = 0; i < NBASS; i++)
                if (arp[i].hold) n++;
            if (!n && !seq.playing)
                for (i = 0; i < NBASS; i++)
                    if (arp[i].nk || arp[i].sounding) bad("arpeggio %d plays on: %d keys, note %d", i, arp[i].nk, arp[i].sounding - 1);
        }
    } else {
        static const uint8_t PGS[3] = {B_ENV, B_SEQ, B_ENV};
        int b = PGS[rnd(3)];
        if (!rnd(3)) { btn(b, 1); W(20); btn(b, 0); }
        if (!rnd(6)) { turn(EN_ALGO, rnd(2) ? 1 : -1); }
        key(k, 1);
        W(10 + rnd(60));
        if (rnd(2)) turn((int)rnd(NE), rnd(2) ? 2 : -2);
        if (!rnd(4)) { btn(B_SEL, 1); W(20); btn(B_SEL, 0); turn(EN_K1 + (int)rnd(4), rnd(2) ? 2 : -2); }
        if (!rnd(6)) { int o = (int)rnd(NB); btn(o, 1); W(20); btn(o, 0); }
        if (rnd(4)) key(k, 0);
    }
}

static void act(void)
{
    uint32_t r = rnd(1000), i, n;
    nact++;
    if (mode && rnd(3)) {
        lean();
        return;
    }
    if (r < 330) {                                        /* a key tap, perhaps with a button held already */
        int k = (int)rnd(NKEYS);
        key(k, 1);
        W(5 + rnd(120));
        if (rnd(12)) key(k, 0);
    } else if (r < 380) {                                 /* a key goes down or up and stays so */
        int k = (int)rnd(NKEYS);
        key(k, !(held_keys >> k & 1u));
    } else if (r < 560) {
        int b = (int)rnd(NB);
        btn(b, 1);
        W(rnd(6) ? 10 + rnd(80) : 200 + rnd(900));
        btn(b, 0);
    } else if (r < 620) {
        int b = (int)rnd(NB);
        btn(b, !(held_btn >> b & 1u));
    } else if (r < 790) {
        int e = (int)rnd(NE);
        turn(e, (int)rnd(2) ? 1 + (int)rnd(6) : -1 - (int)rnd(6));
    } else if (r < 830) {
        W(rnd(2500));
    } else if (r < 860) {
        if (!seq.playing) { btn(B_PLAY, 1); W(30); btn(B_PLAY, 0); }
    } else if (r < 890) {                                 /* MIDI notes and CCs, any channel */
        for (n = 1 + rnd(12), i = 0; i < n; i++) {
            uint32_t ch = rnd(3) ? (uint32_t[]){0, 1, 2, 3, 9, 10}[rnd(6)] : rnd(16), ty = rnd(4);
            midi((ty == 0 ? 0x80u : ty == 1 ? 0xB0u : ty == 2 ? 0x90u : (uint32_t)(0x80u + 16u * rnd(7))) | ch, rnd(128), rnd(128));
        }
        W(10);
    } else if (r < 897) {                                 /* transport from outside, a burst of clock */
        midi((uint32_t[]){0xFA, 0xFB, 0xFC}[rnd(3)], 0, 0);
        for (n = rnd(60), i = 0; i < n; i++) { midi(0xF8, 0, 0); W(10 + rnd(20)); }
    } else if (r < 960) {                                 /* the rack protocol: valid and broken requests */
        uint8_t f[16];
        n = 1 + rnd(8);
        f[0] = (uint8_t)(40 + rnd(36));
        for (i = 1; i < n; i++) f[i] = (uint8_t)(rnd(3) ? rnd(16) : rnd(128));
        if (rnd(3) == 0) {                                /* (often enough: PERFORM and the song, whole) */
            f[0] = rnd(2) ? RK_PERFORM : RK_SONG_SET;
            f[1] = (uint8_t)rnd(f[0] == RK_PERFORM ? 44 : 12);
            f[2] = (uint8_t)(f[0] == RK_PERFORM ? rnd(3) : rnd(128));
            f[3] = (uint8_t)rnd(2);
            f[4] = (uint8_t)rnd(32);
            n = 5;
        }
        lgf("rack");
        for (i = 0; i < n; i++) lgf(" %d", f[i]);
        lgf("\n");
        rk_handle(f, n);
        run_ms(1);
    } else if (r < 966) {
        master = rnd(4097);
        lgf("master %u\n", master);
    } else if (r < 970) {
        load_force = rnd(2) ? 95 : 20;
        lgf("load %d\n", load_force);
    } else if (r < 985) {
        let_go();
    } else if (r < 990) {
        settle();
    } else if (r < 995) {
        settle();
        silence();
    } else
        reboot_check();
}

int main(int argc, char **argv)
{
    uint32_t n = argc > 2 ? (uint32_t)atoi(argv[2]) : 1000, i;
    rs = argc > 1 ? (uint32_t)atoi(argv[1]) * 2654435761u + 7u : 7u;
    mode = argc > 1 ? atoi(argv[1]) % 6 : 0;
    if (argc > 3) { lg = fopen(argv[3], "w"); setvbuf(lg, 0, _IOLBF, 0); }
    freopen("/dev/null", "w", stdout);
    midi_log = 0;
    cc_last_clear();
    load_force = rs % 7u == 3u ? 100 : 20;                /* some with the overload guard at its fullest */
    lgf("load %d\n", load_force);
    plat_cpu2_set(rs % 3u != 0);                          /* as the FM-1 runs: mostly on both cores */
    lgf("cpu2 %d\n", rs % 3u != 0);
    boot();
    run_ms(100);
    if (rs % 5u < 3u) {                                   /* mostly with the effects on: they start off */
        engine_sound_driven(&proj.sound);
        ui_host_changed();
        engine_apply_sound(&proj.sound);
        run_ms(1);
        lgf("driven\n");
    }
    if (argc > 1) {                                       /* each skin, and its colours, in turn */
        const int h = atoi(argv[1]) / 4;
        skin_set(atoi(argv[1]) % NSKIN);
        skin_hue(h % (HUE_P[skin_now()].max + 1));
        mark_dirty();
        lgf("skin %d %d\n", skin_now(), hue_now());
        run_ms(20);
    }
    for (i = 0; i < n; i++) {
        act();
        check_out();
        if (i % 8 == 0) check_ranges();
    }
    reboot_check();
    silence();
    if (engine_sound_restarts()) {                        /* no bad number ever came up: the sound never had to start anew */
        fprintf(stderr, "FAIL: the sound started anew %u times\n", engine_sound_restarts());
        fails++;
    }
    fprintf(stderr, "seed %s: %u actions, %.0f s played, %u faults, peak %.1f dBFS, queue drops %u, saves %u\n", argc > 1 ? argv[1] : "0", n,
            now_ms / 1000.0, fails, 20.0 * log10((double)peak_w + 1e-9), drops, store_writes);
    return fails != 0;
}
