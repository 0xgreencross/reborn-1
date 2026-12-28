/* SPDX-License-Identifier: GPL-3.0-only */
/* The arpeggiator; see arp.h. Integers only. */
#include "arp.h"
#include "tb3po.h"

/* A style: an order of the chord's notes, and which way it is gone through */
enum { O_UP, O_IN, O_THUMB, O_PINKY, O_THREES, O_SKIPS, O_TWICE, O_THRICE, O_PLAYED, O_RANDOM, O_SHUFFLE, O_WALK, O_ACID };
enum { D_FWD, D_BACK, D_TURN, D_TURN2, D_RTURN, D_RTURN2 };   /* TURN: there and back; 2: the ends twice; R: back first */
#define ST(o, d) ((o) | (d) << 4)
static const uint8_t STYLE[] = {
    ST(O_UP, D_FWD), ST(O_UP, D_BACK), ST(O_UP, D_TURN), ST(O_UP, D_TURN2), ST(O_UP, D_RTURN), ST(O_UP, D_RTURN2),
    ST(O_IN, D_FWD), ST(O_IN, D_BACK), ST(O_IN, D_TURN), ST(O_THUMB, D_FWD), ST(O_THUMB, D_TURN), ST(O_PINKY, D_FWD), ST(O_PINKY, D_TURN),
    ST(O_THREES, D_FWD), ST(O_SKIPS, D_FWD), ST(O_TWICE, D_FWD), ST(O_THRICE, D_FWD), ST(O_PLAYED, D_FWD),
    ST(O_RANDOM, D_FWD), ST(O_SHUFFLE, D_FWD), ST(O_WALK, D_FWD), ST(O_ACID, D_FWD)};
static const char *const STYLE_N[] = {
    "UP", "DOWN", "UP DOWN", "UP DOWN 2", "DOWN UP", "DOWN UP 2", "INWARD", "OUTWARD", "IN OUT", "THUMB", "THUMB 2", "PINKY", "PINKY 2",
    "THREES", "SKIPS", "TWICE", "THRICE", "AS PLAYED", "RANDOM", "SHUFFLE", "WALK", "ACID"};
static const uint8_t RATE[] = {96, 48, 24, 16, 18, 12, 8, 9, 6, 4, 3, 2};   /* ticks, 24 to the quarter */
static const char *const RATE_N[] = {"1/1", "1/2", "1/4", "1/4T", "1/8.", "1/8", "1/8T", "1/16.", "1/16", "1/16T", "1/32", "1/32T"};
static const char *const ON_N[] = {"OFF", "KEYS", "STEPS"};
static const char *const EVERY_N[] = {"OFF", "FIRST", "EVERY 2", "EVERY 3", "EVERY 4", "EVERY 5", "EVERY 6", "EVERY 8", "25 %", "50 %", "75 %", "ALL"};
static const uint8_t EVERY[] = {0, 1, 2, 3, 4, 5, 6, 8, 64, 128, 192, 255};   /* over 8: a chance, of 256 */
static const char *const START_N[] = {"CHORD", "BAR", "NEVER"};
static const char *const ROOT_N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const CHORD_N[] = {"ONE NOTE", "FIFTH", "TRIAD", "SUS 2", "SUS 4", "SIXTH", "SEVENTH", "ADD 9", "NINTH", "ELEVENTH",
                                      "FOURTHS", "CLUSTER", "SCALE"};
static const uint16_t CHORD[] = {1, 0x11, 0x15, 0x13, 0x19, 0x35, 0x55, 0x115, 0x155, 0x555, 0x49, 7, 0};   /* bit d: the scale's note d */
#define LAST(a) (sizeof a / sizeof a[0] - 1)
const x0x_param_t ARP_P[NARP] = {
    {"ARP", LAST(ON_N), 0, ON_N}, {"STYLE", LAST(STYLE_N), 0, STYLE_N}, {"RATE", LAST(RATE_N), 8, RATE_N}, {"OCTS", 3, 1, 0},
    {"GATE", 19, 9, 0}, {"ACCENT", LAST(EVERY_N), 0, EVERY_N}, {"SLIDE", LAST(EVERY_N), 0, EVERY_N}, {"CHANCE", 19, 19, 0},
    {"HITS", 16, 0, 0}, {"OF", 15, 15, 0}, {"SHIFT", 15, 0, 0}, {"RESTART", LAST(START_N), 0, START_N},
    {"SCALE", NSCALES - 1, 0, SCALE_NAMES}, {"ROOT", 11, 9, ROOT_N}, {"CHORD", LAST(CHORD_N), 2, CHORD_N}, {"TURN", 6, 0, 0}};
typedef char arp_tables[LAST(STYLE) == LAST(STYLE_N) && LAST(RATE) == LAST(RATE_N) && LAST(EVERY) == LAST(EVERY_N) &&
                        LAST(CHORD) == LAST(CHORD_N) ? 1 : -1];

arp_t arp[NBASS];
static uint32_t free_pos, free_frac;                 /* stopped: its own clock (1/256 ticks), and what is left over */
static uint8_t was_playing;

int arp_get(const uint8_t *set, int i)
{
    return set && set[i] <= ARP_P[i].max ? set[i] : ARP_P[i].def;
}

/* ------------------------------------------------------------ the notes --- */
int arp_chord(const uint8_t *set, const uint8_t *key, int n, uint8_t *out)
{
    const int mask = scale_mask(arp_get(set, A_SCALE)), root = arp_get(set, A_ROOT);
    int i, j, m = 0, notes[ARP_NCHORD];
    for (i = 0; i < n && i < ARP_NKEYS; i++) {       /* onto the scale: the note there, or the next one down */
        int k = key[i], pc = (k + 12 - root) % 12;
        while (!(mask >> pc & 1)) {
            pc--;
            k--;
        }
        for (j = 0; j < m && notes[j] != k; j++)
            ;
        if (j == m)
            notes[m++] = k;
    }
    if (n == 1) {                                    /* one key: the chord on it */
        const int c = arp_get(set, A_CHORD), k = notes[0], pc = (k + 12 - root) % 12;
        int sc = mask, d = 0, all = CHORD[c];
        if (mask == 0xFFF && all) {                  /* (every note is in the scale: a chord of semitones is none, so minor) */
            sc = scale_mask(0);
            j = 0;
        } else
            for (i = 0; i < pc; i++)
                d += mask >> i & 1;
        if (!all)
            all = (1 << scale_len(mask)) - 1;
        for (m = i = 0; i < 12; i++)
            if (all >> i & 1)
                notes[m++] = sc == mask ? k - pc + scale_deg(mask, d + i) : k + scale_deg(sc, i);
    }
    if (STYLE[arp_get(set, A_STYLE)] != ST(O_PLAYED, D_FWD) || n == 1)
        for (i = 1; i < m; i++) {                    /* low to high */
            const int k = notes[i];
            for (j = i; j && notes[j - 1] > k; j--)
                notes[j] = notes[j - 1];
            notes[j] = k;
        }
    for (i = arp_get(set, A_TURN); i && m > 1; i--) { /* turned over: its lowest note an octave up */
        const int k = notes[0] + 12;
        for (j = 1; j < m; j++)
            notes[j - 1] = notes[j];
        for (j = m - 1; j && notes[j - 1] > k; j--)
            notes[j] = notes[j - 1];
        notes[j] = k;
    }
    for (i = 0; i < m; i++) {                        /* (past MIDI's last note: octaves back, still in the scale) */
        while (notes[i] > 127)
            notes[i] -= 12;
        out[i] = (uint8_t)(notes[i] < 0 ? notes[i] + 12 : notes[i]);
    }
    return m;
}

static uint32_t rnd(arp_walk_t *w, uint32_t n)       /* 0..n-1 */
{
    uint32_t x = w->rng ? w->rng : 0x2545F491u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    w->rng = x;
    return (x >> 8) % n;
}

static int every(arp_walk_t *w, int v, int first, int last)   /* ACCENT, SLIDE: this note? last: the group's last, not its first */
{
    const int n = EVERY[v];
    if (n <= 1)
        return n && first;
    return n > 8 ? n == 255 || (int)rnd(w, 256) < n : (int)(w->i % (uint32_t)n) == (last ? n - 1 : 0);
}

int arp_walk(arp_walk_t *w, const uint8_t *set, const uint8_t *chord, int n, int *note, int *flags)
{
    const int N = n * (arp_get(set, A_OCTS) + 1), st = STYLE[arp_get(set, A_STYLE)], d = st >> 4, hits = arp_get(set, A_HITS);
    const uint32_t of = (uint32_t)arp_get(set, A_STEPS) + 1u, slot = w->slot++;
    int o = st & 15, P = N, Q, k, first;
    if (n < 1 || (hits && (uint32_t)hits < of && (slot + (uint32_t)arp_get(set, A_SHIFT)) % of * (uint32_t)hits % of >= (uint32_t)hits))
        return 0;                                    /* HITS notes, spread as evenly as they go over OF slots */
    if (arp_get(set, A_CHANCE) < 19 && (int)rnd(w, 20) > arp_get(set, A_CHANCE))
        return 0;
    if (N < 3 && o <= O_SKIPS)
        o = O_UP;
    if (N == 3 && o == O_SKIPS)                      /* (two skips would leave the middle one out) */
        o = O_IN;
    switch (o) {
    case O_THUMB:
    case O_PINKY: P = 2 * (N - 1); break;
    case O_THREES: P = 3 * (N - 2); break;
    case O_SKIPS: P = 2 * (N - 2); break;
    case O_TWICE: P = 2 * N; break;
    case O_THRICE: P = 3 * N; break;
    default: break;
    }
    Q = d == D_TURN || d == D_RTURN ? (P > 1 ? 2 * P - 2 : 1) : d == D_TURN2 || d == D_RTURN2 ? 2 * P : P;
    k = (int)(w->i % (uint32_t)Q);
    first = !k;
    if (k >= P)
        k = (d == D_TURN2 || d == D_RTURN2 ? Q - 1 : Q) - k;
    if (d == D_BACK || d >= D_RTURN)
        k = P - 1 - k;
    switch (o) {
    case O_IN: k = k & 1 ? N - 1 - (k >> 1) : k >> 1; break;
    case O_THUMB: k = k & 1 ? 1 + (k >> 1) : 0; break;
    case O_PINKY: k = k & 1 ? N - 1 : k >> 1; break;
    case O_THREES: k = k / 3 + k % 3; break;
    case O_SKIPS: k = (k >> 1) + 2 * (k & 1); break;
    case O_TWICE: k >>= 1; break;
    case O_THRICE: k /= 3; break;
    case O_RANDOM: k = (int)rnd(w, (uint32_t)N); break;
    case O_SHUFFLE: {                                /* each note once a round */
        int left;
        if (first)
            w->used[0] = w->used[1] = 0;
        for (left = 0, k = 0; k < N; k++)
            left += !(w->used[k >> 5] >> (k & 31) & 1u);
        left = left ? (int)rnd(w, (uint32_t)left) : 0;
        for (k = 0; k < N - 1; k++)
            if (!(w->used[k >> 5] >> (k & 31) & 1u) && !left--)
                break;
        w->used[k >> 5] |= 1u << (k & 31);
        break;
    }
    case O_WALK:                                     /* a note up or down, turning at the ends */
        k = first && !w->i ? 0 : w->at + (rnd(w, 2) ? 1 : -1);
        k = k < 0 ? (N > 1) : k >= N ? (N > 1 ? N - 2 : 0) : k;
        w->at = (uint8_t)k;
        break;
    case O_ACID:                                     /* the lowest note in any octave, as often as all the others */
        k = first || rnd(w, 2) ? n * (int)rnd(w, (uint32_t)(N / n)) : (int)rnd(w, (uint32_t)N);
        break;
    default: break;
    }
    k = chord[k % n] + 12 * (k / n);
    while (k > 108)                                  /* (the notes a step can have) */
        k -= 12;
    while (k < 12)
        k += 12;
    *note = k;
    *flags = (every(w, arp_get(set, A_ACC), first, 0) ? ARP_ACC : 0) | (every(w, arp_get(set, A_SLIDE), first, 1) ? ARP_SLIDE : 0);
    w->i++;
    return 1;
}

/* ------------------------------------------------------------ the keys --- */
void arp_init(void)
{
    int b;
    uint32_t i;
    for (b = 0; b < NBASS; b++) {
        for (i = 0; i < sizeof arp[b]; i++)
            ((uint8_t *)&arp[b])[i] = 0;
        arp[b].w.rng = 0x9E3779B9u + (uint32_t)b;
    }
    free_pos = free_frac = 0;
}

static void restart(arp_t *a)
{
    a->w.i = a->w.slot = 0;
}
static void off(int b)
{
    if (arp[b].sounding)
        arp_note_off(b);
    arp[b].sounding = arp[b].slid = arp[b].off_on = 0;
}
static void rechord(int b)                           /* what it plays from now on; nothing: silent */
{
    arp_t *a = &arp[b];
    const uint8_t *set = arp_set_of(b);
    uint8_t one = (uint8_t)(a->src - 1u);
    a->n = (uint8_t)(a->nk ? arp_chord(set, a->key, a->nk, a->chord) : a->src ? arp_chord(set, &one, 1, a->chord) : 0);
    if (!a->n)
        off(b);
}

void arp_key(int b, int note, int down, int acc)
{
    arp_t *a = &arp[b];
    int i, held = 0;
    for (i = 0; i < a->nk; i++)
        held += a->down[i];
    for (i = 0; i < a->nk && a->key[i] != note; i++)
        ;
    if (!down) {
        if (i == a->nk)                              /* (moved by octaves meanwhile) */
            for (i = 0; i < a->nk && !(a->down[i] && (a->key[i] + 132 - note) % 12 == 0); i++)
                ;
        if (i == a->nk)
            return;
        a->down[i] = 0;
        arp_hold(b, a->hold);
        return;
    }
    if (!held) {                                     /* a new chord, in place of the one HOLD kept */
        if (!a->nk && !a->src)
            a->kick = 1;
        a->nk = 0;
        i = 0;
        a->acc = (uint8_t)acc;
        if (arp_get(arp_set_of(b), A_START) == 0)
            restart(a);
    }
    if (i == a->nk) {
        if (i == ARP_NKEYS)
            return;
        a->key[i] = (uint8_t)note;
        a->nk++;
    }
    a->down[i] = 1;
    rechord(b);
}
void arp_hold(int b, int on)
{
    arp_t *a = &arp[b];
    int i, n = 0;
    a->hold = (uint8_t)on;
    if (on)
        return;
    for (i = 0; i < a->nk; i++)
        if (a->down[i]) {
            a->key[n] = a->key[i];
            a->down[n++] = 1;
        }
    if (n != a->nk) {
        a->nk = (uint8_t)n;
        rechord(b);
    }
}
void arp_let_go(int b)
{
    arp[b].nk = 0;
    rechord(b);
}
void arp_move(int b, int semis)
{
    arp_t *a = &arp[b];
    int i;
    for (i = 0; i < a->nk; i++) {
        const int k = a->key[i] + semis;
        a->key[i] = (uint8_t)(k < 0 ? 0 : k > 127 ? 127 : k);
    }
    if (i)
        rechord(b);
}
void arp_step(int b, int note, int acc)
{
    arp_t *a = &arp[b];
    const int idle = !a->nk && !a->src, again = arp_get(arp_set_of(b), A_START) == 0;
    if (note < 0 ? !a->src : 0)
        return;
    a->src = (uint8_t)(note + 1);
    a->src_acc = (uint8_t)acc;
    if (a->nk)
        return;                                      /* (the keys go first) */
    if (note >= 0 && again)
        restart(a);
    if (note >= 0 && (again || idle))
        a->kick = 2;
    rechord(b);
}

/* ------------------------------------------------------------ the clock --- */
/* when slot j plays, in 1/256 ticks. A swung one, and a touch after the step it lies on: the line's note is known */
static uint32_t slot_at(const seq_t *s, int rate, uint32_t j)
{
    const uint32_t t = j * (uint32_t)rate;
    const int unit = rate == 3 ? 3 : 6;
    if (rate == 16 || rate == 8 || rate == 4 || rate == 2 || t % (uint32_t)(2 * unit) != (uint32_t)unit)
        return (t << 8) + 1u;
    return (t << 8) + (uint32_t)(seq_swing(s) * unit * 128 / 100) + 4u;
}

static void fire(int b, uint32_t pos, int rate)
{
    arp_t *a = &arp[b];
    const uint8_t *set = arp_set_of(b);
    const int gate = arp_get(set, A_GATE), acc = a->nk ? a->acc : a->src_acc;
    int note, fl;
    rechord(b);                                      /* (a scale, a chord turned since) */
    if (!arp_walk(&a->w, set, a->chord, a->n, &note, &fl)) {
        off(b);
        return;
    }
    arp_note_on(b, note, acc | (fl & ARP_ACC ? 1 : 0), a->sounding && a->slid, a->nk != 0);
    a->sounding = (uint8_t)(note + 1);
    a->slid = (fl & ARP_SLIDE) != 0;
    a->off_on = (uint8_t)(!a->slid && gate < 19);
    a->off = pos + (uint32_t)(rate * 256 * (gate + 1) / 20);
}

void arp_run(const seq_t *s, uint32_t k)
{
    uint32_t pos, tick;
    int b;
    if (was_playing && !s->playing)                  /* STOP: what HOLD keeps ends as well */
        for (b = 0; b < NBASS; b++) {
            const int h = arp[b].hold;
            arp_hold(b, 0);
            arp[b].hold = (uint8_t)h;
            arp_step(b, -1, 0);
        }
    was_playing = s->playing;
    pos = seq_ticks(s, &tick);
    if (!s->playing) {
        const uint32_t u = tick >> 8 ? tick >> 8 : 1;   /* 1/256 tick, in 1/256 samples */
        free_frac += k << 8;
        free_pos += free_frac / u;
        free_frac %= u;
        pos = free_pos;
    }
    for (b = 0; b < NBASS; b++) {
        arp_t *a = &arp[b];
        const uint8_t *set = arp_set_of(b);
        const int rate = RATE[arp_get(set, A_RATE)];
        const uint32_t len = (uint32_t)rate << 8;
        uint32_t j;
        if (!a->n)
            continue;
        if (a->kick == 1 && !s->playing && !arp[!b].n)
            pos = free_pos = free_frac = 0;          /* stopped, nothing else plays: the first key is the beat */
        j = pos / len;
        if (a->off_on && ((int32_t)(pos - a->off) >= 0 || a->off - pos > len))
            off(b);
        if (a->kick) {                               /* begin: at once, but for a key played late in a slot (the next one) */
            const int now = a->kick == 2 || pos - j * len < len * 2u / 5u;
            a->kick = 0;
            a->next = j + 1u;
            if (now) {
                fire(b, pos, rate);
                while (slot_at(s, rate, a->next) < pos + len / 3u)
                    a->next++;
            }
        } else if (a->next > j + 2u || a->next < j)  /* the grid moved (PLAY, a new pattern, RATE) */
            a->next = j + (pos - j * len > len / 8u ? 1u : 0u);
        if (pos < slot_at(s, rate, a->next))
            continue;
        if (arp_get(set, A_START) == 1) {            /* RESTART at the bar: its first slot */
            const uint32_t bar = (uint32_t)seq_bar_ticks(s);
            if (a->next * (uint32_t)rate % bar < (uint32_t)rate)
                restart(a);
        }
        a->next++;
        fire(b, pos, rate);
    }
}

uint32_t arp_until(const seq_t *s, uint32_t n)
{
    uint32_t pos = 0, tick = 0;
    int b;
    for (b = 0; b < NBASS; b++) {
        const arp_t *a = &arp[b];
        uint32_t d, e;
        if (!a->n)
            continue;
        if (!tick) {
            pos = seq_ticks(s, &tick);
            pos = s->playing ? pos : free_pos;
        }
        d = slot_at(s, RATE[arp_get(arp_set_of(b), A_RATE)], a->next);
        d = d > pos ? d - pos : 0;
        e = a->off_on ? (a->off > pos ? a->off - pos : 0) : d;
        d = e < d ? e : d;
        if (d > 0x8000u)
            continue;                                /* (far off: more than a block) */
        d = (d * (tick >> 4)) >> 12;                 /* 1/256 ticks x samples x 256: samples */
        if (d + 1u < n)
            n = d + 1u;
    }
    return n;
}
