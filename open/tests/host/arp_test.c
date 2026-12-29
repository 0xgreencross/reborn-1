/* SPDX-License-Identifier: GPL-3.0-only */
/* The arpeggiator (seq/arp.c) on the host: the scales, the chords, every style over every chord and scale, and its
 * clock against the sequencer's to the sample. */
#include <stdio.h>
#include <string.h>
#include "../../firmware/src/seq/arp.h"
#include "../../firmware/src/seq/tb3po.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { if (++fails < 40) { printf("  FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)

static seq_t S;
static pattern_t P[NPAT];
static uint8_t set[NBASS][16];
static uint32_t now;
static struct { uint32_t t; int b, note, acc, slide, keys, off; } ev[20000];
static int nev;

const uint8_t *arp_set_of(int b) { return set[b]; }
void arp_note_on(int b, int note, int acc, int slide, int keys)
{
    if (nev < 20000) {
        ev[nev].t = now; ev[nev].b = b; ev[nev].note = note; ev[nev].acc = acc; ev[nev].slide = slide; ev[nev].keys = keys; ev[nev++].off = 0;
    }
}
void arp_note_off(int b)
{
    if (nev < 20000) {
        ev[nev].t = now; ev[nev].b = b; ev[nev++].off = 1;
    }
}
static uint32_t drum_t[5000];
static int ndrum;
static int s_drum(void *x, int k, int v, float vel) { (void)x; (void)k; (void)v; (void)vel; if (ndrum < 5000) drum_t[ndrum++] = now; return 1; }
static void s_on(void *x, int p, int n, int acc, int sl) { (void)x; (void)sl; if (set[p][A_ON] == ARP_STEPS) arp_step(p, n, acc); }
static void s_off(void *x, int p) { (void)x; (void)p; }
static void s_step(void *x, int t, int p)
{
    (void)x;
    if (t >= TRK_BASS0 && bstep_gate(&P[0].bass[t - TRK_BASS0].step[p]) == G_REST)
        arp_step(t - TRK_BASS0, -1, 0);
}
static const seq_sink_t SINK = {s_drum, s_on, s_off, 0, s_step, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

static void run(uint32_t samples)                    /* as engine_render: blocks of 256, cut at the events */
{
    while (samples) {
        uint32_t n = samples < 256 ? samples : 256;
        seq_advance(&S, 0, &SINK);
        arp_run(&S, 0);
        while (n) {
            uint32_t k = arp_until(&S, seq_until_event(&S, n));
            if (!k || k > n) { CHECK(0, "arp_until gave %u of %u", (unsigned)k, (unsigned)n); k = n; }
            now += k;
            seq_advance(&S, k, &SINK);
            arp_run(&S, k);
            n -= k;
            samples -= k;
        }
    }
}
static void reset(void)
{
    int i;
    for (i = 0; i < NPAT; i++)
        pattern_init(&P[i], 1, 2);
    for (i = 0; i < 16; i++)
        P[0].drum[0].hit[0][0] |= 1u << i;           /* a kick on every step: the grid to compare with */
    seq_init(&S, P);
    scale_bind(P);
    S.send_clock = 0;
    memset(set, 0xFF, sizeof set);
    arp_init();
    nev = ndrum = 0;
    now = 0;
}
static int ons(int b) { int i, n = 0; for (i = 0; i < nev; i++) n += !ev[i].off && ev[i].b == b; return n; }
static int on_at(int b, int k) { int i; for (i = 0; i < nev; i++) if (!ev[i].off && ev[i].b == b && !k--) return i; return -1; }

static uint8_t MAJOR;
static int in_scale(const uint8_t *s, int n) { return scale_mask(arp_get(s, A_SCALE)) >> ((n + 120 - arp_get(s, A_ROOT)) % 12) & 1; }

static void test_notes(void)
{
    int sc, st, ch, root, o, i, j;
    reset();
    scale_user_set(0, 0x111);
    scale_user_set(7, 1);
    for (sc = 0; sc < NSCALES; sc++)
        for (ch = 0; ch <= ARP_P[A_CHORD].max; ch++)
            for (root = 0; root < 12; root += 5)
                for (st = 0; st <= ARP_P[A_STYLE].max; st++)
                    for (o = 0; o < 4; o += 3) {
                        uint8_t s[16], c[ARP_NCHORD], key = (uint8_t)(40 + root + sc % 7);
                        arp_walk_t w = {0};
                        int n, note, fl, seen[128] = {0}, kinds = 0;
                        memset(s, 0xFF, sizeof s);
                        s[A_SCALE] = (uint8_t)sc; s[A_CHORD] = (uint8_t)ch; s[A_ROOT] = (uint8_t)root; s[A_STYLE] = (uint8_t)st; s[A_OCTS] = (uint8_t)o;
                        n = arp_chord(s, &key, 1, c);
                        CHECK(n >= 1 && n <= ARP_NCHORD, "chord %d of scale %d: %d notes", ch, sc, n);
                        for (i = 0; i < n; i++) {
                            CHECK(in_scale(s, c[i]) || scale_mask(sc) == 0xFFF, "scale %d root %d chord %d: %d is out of it", sc, root, ch, c[i]);
                            CHECK(!i || c[i] > c[i - 1] || c[i - 1] > 115, "scale %d chord %d: not low to high", sc, ch);
                        }
                        for (i = 0; i < 400; i++) {
                            const int hit = arp_walk(&w, s, c, n, &note, &fl);
                            CHECK(hit, "a rest without HITS or CHANCE");
                            CHECK(note >= 12 && note <= 108, "note %d", note);
                            for (j = 0; j < n && (note - c[j]) % 12; j++)
                                ;
                            CHECK(j < n, "style %d: %d is not of the chord", st, note);
                            kinds += !seen[note];
                            seen[note] = 1;
                        }
                        for (i = j = 0; i < n * (o + 1); i++) {      /* every style reaches every note (WALK in its own time) */
                            int k = c[i % n] + 12 * (i / n);
                            while (k > 108) k -= 12;
                            j += !seen[k];
                        }
                        CHECK(!j || (st == ARP_P[A_STYLE].max - 1 && o), "style %d, chord %d, scale %d, octaves %d: %d notes never played", st, ch, sc, o + 1, j);
                    }
}

static void order(int style, const char *want)       /* C E G over one octave (and C E G B): the order, as letters */
{
    uint8_t s[16], c[ARP_NCHORD], k[4] = {48, 52, 55, 59};
    char got[40];
    arp_walk_t w = {0};
    int i, note, fl, n;
    memset(s, 0xFF, sizeof s);
    s[A_SCALE] = MAJOR;                                  /* MAJOR */
    s[A_ROOT] = 0;
    s[A_OCTS] = 0;
    s[A_STYLE] = (uint8_t)style;
    n = arp_chord(s, k, 4, c);
    for (i = 0; want[i]; i++) {
        arp_walk(&w, s, c, n, &note, &fl);
        got[i] = note == 48 ? 'C' : note == 52 ? 'E' : note == 55 ? 'G' : note == 59 ? 'B' : '?';
    }
    got[i] = 0;
    CHECK(!strcmp(got, want), "%s: %s, not %s", ARP_P[A_STYLE].names[style], got, want);
}
static int style_of(const char *n) { int i; for (i = 0; i <= ARP_P[A_STYLE].max; i++) if (!strcmp(ARP_P[A_STYLE].names[i], n)) return i; CHECK(0, "no style %s", n); return 0; }

static void test_orders(void)
{
    order(style_of("UP"), "CEGBCEGB");
    order(style_of("DOWN"), "BGECBGEC");
    order(style_of("UP DOWN"), "CEGBGECEGBGE");
    order(style_of("UP DOWN 2"), "CEGBBGECCEGB");
    order(style_of("DOWN UP"), "BGECEGBGECEG");
    order(style_of("DOWN UP 2"), "BGECCEGBBGEC");
    order(style_of("INWARD"), "CBEGCBEG");
    order(style_of("OUTWARD"), "GEBCGEBC");
    order(style_of("IN OUT"), "CBEGEBCBEG");
    order(style_of("THUMB"), "CECGCBCECGCB");
    order(style_of("PINKY"), "CBEBGBCBEBGB");
    order(style_of("THREES"), "CEGEGBCEGEGB");
    order(style_of("SKIPS"), "CGEBCGEB");
    order(style_of("TWICE"), "CCEEGGBBCC");
    order(style_of("THRICE"), "CCCEEEGGGBBB");
    order(style_of("AS PLAYED"), "CEGBCEGB");
    {   /* AS PLAYED keeps the order of the keys; the others don't care for it */
        uint8_t s[16], c[ARP_NCHORD], k[3] = {55, 48, 52};
        int n;
        memset(s, 0xFF, sizeof s);
        s[A_SCALE] = MAJOR; s[A_ROOT] = 0; s[A_STYLE] = (uint8_t)style_of("AS PLAYED");
        n = arp_chord(s, k, 3, c);
        CHECK(n == 3 && c[0] == 55 && c[1] == 48 && c[2] == 52, "AS PLAYED: %d %d %d", c[0], c[1], c[2]);
        s[A_STYLE] = 0;
        arp_chord(s, k, 3, c);
        CHECK(c[0] == 48 && c[1] == 52 && c[2] == 55, "UP: %d %d %d", c[0], c[1], c[2]);
        s[A_TURN] = 1;
        arp_chord(s, k, 3, c);
        CHECK(c[0] == 52 && c[1] == 55 && c[2] == 60, "TURN 1: %d %d %d", c[0], c[1], c[2]);
        k[0] = 49;                                   /* C# is not in C major: C, the note under it */
        n = arp_chord(s, k, 1, c);
        s[A_TURN] = 0xFF;
        n = arp_chord(s, k, 1, c);
        CHECK(n == 3 && c[0] == 48 && c[1] == 52 && c[2] == 55, "C#: %d %d %d", c[0], c[1], c[2]);
    }
    {   /* SHUFFLE: each note once a round */
        uint8_t s[16], c[ARP_NCHORD], k = 48;
        arp_walk_t w = {0};
        int r, i, note, fl, n;
        memset(s, 0xFF, sizeof s);
        s[A_STYLE] = (uint8_t)style_of("SHUFFLE"); s[A_OCTS] = 3; s[A_CHORD] = ARP_P[A_CHORD].max;
        n = arp_chord(s, &k, 1, c);
        for (r = 0; r < 20; r++) {
            int seen[128] = {0};
            for (i = 0; i < 4 * n; i++) {
                arp_walk(&w, s, c, n, &note, &fl);
                CHECK(!seen[note], "SHUFFLE: %d twice in a round", note);
                seen[note] = 1;
            }
        }
    }
    {   /* HITS of OF: that many, and SHIFT turns them */
        uint8_t s[16], c[1] = {48};
        int h, of, sh, i, note, fl;
        for (of = 1; of <= 16; of++)
            for (h = 1; h <= 16; h++)
                for (sh = 0; sh < 16; sh += 5) {
                    arp_walk_t w = {0};
                    int n = 0;
                    memset(s, 0xFF, sizeof s);
                    s[A_HITS] = (uint8_t)h; s[A_STEPS] = (uint8_t)(of - 1); s[A_SHIFT] = (uint8_t)sh;
                    for (i = 0; i < of; i++)
                        n += arp_walk(&w, s, c, 1, &note, &fl);
                    CHECK(n == (h < of ? h : of), "HITS %d OF %d: %d", h, of, n);
                }
    }
}

static void test_scales(void)
{
    int i, j;
    reset();
    for (i = 0; i < NSCALES_MADE; i++) {
        CHECK(scale_mask(i) & 1, "scale %d without its root", i);
        CHECK(SCALE_NAMES[i] && strlen(SCALE_NAMES[i]) <= 15, "scale %d's name", i);
        for (j = 0; j < i; j++)
            CHECK(scale_mask(i) != scale_mask(j), "scales %s and %s are one", SCALE_NAMES[i], SCALE_NAMES[j]);
    }
    for (i = 0; i < NUSER; i++) {
        CHECK(scale_user(i) == 0 && scale_mask(NSCALES_MADE + i) == scale_mask(0), "an empty scale is MINOR");
        scale_user_set(i, 0x801 | i << 2);
        CHECK(scale_mask(NSCALES_MADE + i) == (0x801 | i << 2), "user scale %d", i);
    }
    CHECK(scale_deg(scale_mask(0), 7) == 12 && scale_deg(scale_mask(0), 9) == 15, "MINOR's eighth and tenth notes");
}

/* playing: every slot on its grid, with the kick of the same step */
static void test_clock(void)
{
    static const int BPM[] = {60, 97, 120, 174, 250}, SW[] = {0, 40, 100};
    int i, j, k;
    for (i = 0; i < 5; i++)
        for (j = 0; j < 3; j++) {
            reset();
            S.bpm = (float)BPM[i];
            P[0].swing = (uint8_t)SW[j];
            seq_start(&S);
            run(20000);
            arp_key(0, 45, 1, 0);
            run(200000);
            CHECK(ons(0) > 15, "%d notes", ons(0));
            for (k = 1; k < ons(0) && k < 60; k++) {
                const uint32_t t = ev[on_at(0, k)].t;
                int d, best = 1 << 30;
                for (d = 0; d < ndrum; d++) {
                    const int e = (int)(t - drum_t[d]);
                    if ((e < 0 ? -e : e) < (best < 0 ? -best : best))
                        best = e;
                }
                CHECK(best >= -2 && best <= 40, "%d bpm swing %d: note %d is %d samples off its step", BPM[i], SW[j], k, best);
            }
            arp_key(0, 45, 0, 0);
            run(256);
            CHECK(!arp[0].sounding && ev[nev - 1].off, "the key is up, and it sounds on");
        }
    {   /* every rate: that many notes in 8 bars, none lost where the pattern starts again */
        static const int T[] = {96, 48, 24, 16, 18, 12, 8, 9, 6, 4, 3, 2};
        for (i = 0; i <= ARP_P[A_RATE].max; i++) {
            const uint32_t bar = 88200;
            int n;
            reset();
            S.bpm = 120.0f;
            set[0][A_RATE] = (uint8_t)i;
            arp_key(0, 45, 1, 0);
            seq_start(&S);
            run(8 * bar - 200);
            n = ons(0);
            CHECK(n >= 8 * 96 / T[i] - 1 && n <= 8 * 96 / T[i] + 9, "%s: %d notes in 8 bars, not %d", ARP_P[A_RATE].names[i], n, 8 * 96 / T[i]);
        }
    }
}
/* stopped: by itself, at the tempo, from the key on; and GATE */
static void test_free(void)
{
    int g, k;
    for (g = 0; g < 20; g++) {
        reset();
        S.bpm = 120.0f;
        set[0][A_GATE] = (uint8_t)g;
        run(777);
        arp_key(0, 45, 1, 1);
        run(100000);
        CHECK(ons(0) >= 17 && ons(0) <= 20, "stopped: %d notes in 100000 samples", ons(0));
        CHECK(ev[0].t < 777 + 600, "stopped: the first note %d samples after the key", (int)ev[0].t - 777);
        CHECK(ev[0].acc & 1, "ENV held: accented");
        for (k = 1; k < 16; k++) {
            const int a = on_at(0, k), b = on_at(0, k + 1), len = (int)(ev[b].t - ev[a].t);
            CHECK(len > 5400 && len < 5620, "stopped: %d samples between two notes", len);
            if (g < 19 && a + 1 < nev) {
                CHECK(ev[a + 1].off, "no end between two notes at GATE %d", g);
                CHECK((int)(ev[a + 1].t - ev[a].t) > 5512 * (g + 1) / 20 - 60 && (int)(ev[a + 1].t - ev[a].t) < 5512 * (g + 1) / 20 + 60, "GATE %d: %d samples", g, (int)(ev[a + 1].t - ev[a].t));
            } else if (g == 19)
                CHECK(!ev[a + 1].off, "GATE 100 %%: an end between two notes");
        }
    }
}
static void test_hold(void)
{
    int i, n;
    reset();
    S.bpm = 120.0f;
    arp_hold(0, 1);
    arp_key(0, 45, 1, 0);
    arp_key(0, 48, 1, 0);
    run(1000);
    arp_key(0, 45, 0, 0);
    arp_key(0, 48, 0, 0);
    run(50000);
    CHECK(arp[0].nk == 2 && ons(0) > 8, "HOLD: it ended (%d)", ons(0));
    arp_key(0, 52, 1, 0);                            /* a new key: in place of those */
    CHECK(arp[0].nk == 1 && arp[0].key[0] == 52, "HOLD: a new chord");
    arp_key(0, 55, 1, 0);
    CHECK(arp[0].nk == 2, "and its second key");
    arp_key(0, 52, 0, 0);
    arp_hold(0, 0);                                  /* off: what is still down stays */
    CHECK(arp[0].nk == 1 && arp[0].key[0] == 55, "HOLD off");
    arp_move(0, 12);
    CHECK(arp[0].key[0] == 67, "an octave up");
    arp_key(0, 55, 0, 0);
    CHECK(!arp[0].nk && !arp[0].sounding, "let go, moved meanwhile");
    n = ons(0);
    run(50000);
    CHECK(ons(0) == n, "silent once let go");
    for (i = 0; i < 40; i++)                         /* more keys than it has room for */
        arp_key(0, 30 + i, 1, 0);
    CHECK(arp[0].nk == ARP_NKEYS, "%d keys", arp[0].nk);
    for (i = 0; i < 40; i++)
        arp_key(0, 30 + i, 0, 0);
    CHECK(!arp[0].nk, "all up");
    /* STOP ends what HOLD keeps, and HOLD stays on */
    arp_hold(0, 1);
    seq_start(&S);
    run(5000);
    arp_key(0, 45, 1, 0);
    arp_key(0, 45, 0, 0);
    run(50000);
    CHECK(arp[0].nk == 1, "held while it plays");
    seq_stop(&S);
    run(5000);
    CHECK(!arp[0].nk && !arp[0].sounding && arp[0].hold, "STOP");
}
static void test_steps(void)                          /* ARP at STEPS: the line's notes are roots */
{
    int i;
    reset();
    S.bpm = 120.0f;
    set[0][A_ON] = ARP_STEPS;
    P[0].bass[0].step[0].flags = G_NOTE; P[0].bass[0].step[0].note = 45;
    for (i = 1; i < 6; i++) P[0].bass[0].step[i].flags = G_TIE;
    P[0].bass[0].step[8].flags = G_NOTE; P[0].bass[0].step[8].note = 48;   /* one step, then a rest */
    seq_start(&S);
    run(88200 - 300);
    CHECK(ons(0) == 7, "STEPS: %d notes in the bar, not 6 and 1", ons(0));
    CHECK(ev[on_at(0, 0)].note == 45 && ev[on_at(0, 1)].note == 48 && ev[on_at(0, 2)].note == 52, "A minor's triad: %d %d %d", ev[on_at(0, 0)].note,
          ev[on_at(0, 1)].note, ev[on_at(0, 2)].note);
    CHECK(ev[on_at(0, 6)].note == 48, "C, its own chord's root: %d", ev[on_at(0, 6)].note);
    CHECK(!arp[0].sounding, "a rest is silent");
    CHECK(!ev[on_at(0, 0)].keys, "the line's, not a key's");
    arp_key(0, 57, 1, 0);                            /* a key goes first */
    run(88200);
    for (i = 0; i < 12; i++)
        CHECK(ev[on_at(0, 7 + i)].keys, "note %d is not the key's", i);
    arp_key(0, 57, 0, 0);
    run(88200);
    CHECK(!ev[on_at(0, ons(0) - 1)].keys, "the line again");
}
static void test_moving(void)                         /* everything turned while it plays: it never sticks or runs away */
{
    uint32_t r = 12345;
    int i, b;
    reset();
    seq_start(&S);
    for (i = 0; i < 6000; i++) {
        r = r * 1664525u + 1013904223u;
        b = (int)(r >> 30 & 1);
        switch (r >> 24 & 15) {
        case 0: case 1: arp_key(b, 36 + (int)(r >> 8 & 31), 1, (int)(r >> 14 & 1)); break;
        case 2: case 3: arp_key(b, 36 + (int)(r >> 8 & 31), 0, 0); break;
        case 4: arp_hold(b, (int)(r >> 8 & 1)); break;
        case 5: arp_let_go(b); break;
        case 6: arp_move(b, r >> 8 & 1 ? 12 : -12); break;
        case 7: S.bpm = 20.0f + (float)(r >> 8 & 255); break;
        case 8: if (r >> 8 & 1) seq_start(&S); else seq_stop(&S); break;
        case 9: P[0].drum[0].len = (uint8_t)(1 + (r >> 8 & 63)); P[0].drum[0].rate = (uint8_t)(r >> 16 & 3); break;
        case 10: P[0].swing = (uint8_t)((r >> 8 & 127) % 101); break;
        case 11: arp_step(b, (int)(r >> 8 & 63) - 1, 0); break;
        default: { const int k = (int)(r >> 8 & 15); set[b][k] = (uint8_t)((r >> 14 & 255) % (ARP_P[k].max + 2u)); break; }
        }
        now = 0;
        nev = 0;
        run(1 + (r >> 9 & 1023));
        CHECK(nev < 60, "%d events in a moment", nev);
        CHECK(arp[b].n || !arp[b].sounding, "a note without a key");
    }
    arp_hold(0, 0); arp_hold(1, 0);
    arp_let_go(0); arp_let_go(1);
    seq_stop(&S);
    run(4000);
    CHECK(!arp[0].sounding && !arp[1].sounding, "all let go");
}
int main(void)
{
    while (strcmp(SCALE_NAMES[MAJOR], "MAJOR"))
        MAJOR++;
    test_scales();
    test_notes();
    test_orders();
    test_clock();
    test_free();
    test_hold();
    test_steps();
    test_moving();
    printf(fails ? "arp: %d FAILED\n" : "arp: ok\n", fails);
    return fails != 0;
}
