/* SPDX-License-Identifier: GPL-3.0-only */
/* TB-3PO generator; see tb3po.h. Integer and float maths only, no libm. */
#include "tb3po.h"

static const uint16_t SCALES[NSCALES_MADE] = {
    0x5AD, 0x5AB, 0x9AD, 0x4A9, 0x6AD, 0xAB5, 0xFFF, 0xAD5, 0x6B5, 0x56B, 0xAAD, 0x9B5,
    0x295, 0x4E9, 0x29D, 0x555, 0xB6D, 0x6DB, 0x999, 0x55B, 0x6D5, 0xB55, 0x5B3, 0x57B,
    0x9B3, 0x9CD, 0x6D9, 0x6CD, 0x973, 0x575, 0x673, 0x9AB, 0xAAB, 0xD53, 0xEB5, 0xBB5,
    0x18D, 0x28D, 0x4A3, 0x463, 0x8B1, 0x8D1, 0x4A5, 0x18B, 0x655, 0x4D3, 0x9CB,
};
const char *const SCALE_NAMES[NSCALES] = {
    "MINOR", "PHRYGIAN", "HARM MINOR", "MINOR PENTA", "DORIAN", "MAJOR", "CHROMATIC", "LYDIAN", "MIXOLYDIAN",
    "LOCRIAN", "MELOD MINOR", "HARM MAJOR", "MAJOR PENTA", "BLUES", "MAJOR BLUES", "WHOLE TONE", "DIM WHOLE",
    "DIM HALF", "AUGMENTED", "ALTERED", "LYDIAN DOM", "LYDIAN AUG", "SPANISH", "SPANISH 8", "BYZANTINE",
    "HUNG MINOR", "HUNG MAJOR", "UKRAINIAN", "PERSIAN", "ARABIAN", "ORIENTAL", "NEAPOL MIN", "NEAPOL MAJ",
    "ENIGMATIC", "BEBOP DOM", "BEBOP MAJOR", "HIRAJOSHI", "KUMOI", "IN SEN", "IWATO", "RYUKYU", "CHINESE",
    "EGYPTIAN", "PELOG", "PROMETHEUS", "TRITONE", "TODI", "USER 1", "USER 2", "USER 3", "USER 4", "USER 5",
    "USER 6", "USER 7", "USER 8",
};
static pattern_t *user_in;
void scale_bind(pattern_t *patterns) { user_in = patterns; }
int scale_user(int k)
{
    return user_in && (unsigned)k < NUSER ? (user_in[k].rsv[0] | user_in[k].rsv[1] << 8) & 0xFFF : 0;
}
void scale_user_set(int k, int mask)
{
    if (user_in && (unsigned)k < NUSER) {
        user_in[k].rsv[0] = (uint8_t)mask;
        user_in[k].rsv[1] = (uint8_t)(mask >> 8 & 15);
    }
}
int scale_mask(int id)
{
    int m = (unsigned)id < NSCALES_MADE ? SCALES[id] : scale_user(id - NSCALES_MADE);
    return m ? m | 1 : SCALES[0];
}
int scale_len(int m)
{
    int n = 0;
    for (; m; m &= m - 1)
        n++;
    return n;
}
int scale_deg(int m, int d)
{
    const int n = scale_len(m);
    int oct = n ? d / n * 12 : 0, i = 0;
    for (d -= oct / 12 * n; i < 12; i++)
        if ((m >> i & 1) && !d--)
            break;
    return oct + i;
}

static uint32_t rng_u32(uint32_t *r)                 /* xorshift32, as schwung-tb3po */
{
    uint32_t x = *r;
    if (x == 0)
        x = 1;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *r = x;
    return x;
}

static float rng_f(uint32_t *r)                      /* [0, 1) */
{
    return (float)(rng_u32(r) & 0xFFFFFFu) / (float)0x1000000;
}

void tb3po_defaults(tb3po_cfg_t *g, uint32_t seed)
{
    g->density = 70;                                 /* schwung-tb3po: 0.7 / 0.4 / 0.25, 2 octaves, A minor */
    g->accent = 40;
    g->slide = 25;
    g->oct_range = 2;
    g->root = 9;
    g->scale = 0;
    g->base_oct = 1;                                 /* note 24 + root: schwung-tb3po's base */
    g->mutate_bars = 0;
    g->seed = seed ? seed : 0xBEEF;
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static uint8_t note_of(const tb3po_cfg_t *g, int degree, int oct)
{
    return (uint8_t)clampi(12 * (g->base_oct + 1) + g->root + scale_deg(scale_mask(g->scale), degree) + 12 * oct, 0, 127);
}

static int roll_degree(uint32_t *r, int n)          /* one of the scale's n notes */
{
    int d = (int)(rng_f(r) * (float)n);
    return d >= n ? n - 1 : d;
}

static int roll_oct(uint32_t *r, int range)
{
    int o = (int)(rng_f(r) * (float)range);
    return o >= range ? range - 1 : o;
}

/* step kind -> flags, schwung-tb3po's STEP_NOTE / ACCENT / SLIDE */
static uint8_t roll_kind(uint32_t *r, const tb3po_cfg_t *g)
{
    uint8_t f = G_NOTE;
    if (rng_f(r) < (float)g->accent / 100.0f)
        f = G_NOTE | BS_ACCENT;
    if (rng_f(r) < (float)g->slide / 100.0f)
        f = G_NOTE | BS_SLIDE;                       /* in schwung-tb3po a SLIDE step is not also an ACCENT */
    return f;
}

void tb3po_generate(bpart_t *b)
{
    tb3po_cfg_t *g = &b->gen;
    const int sc = scale_len(scale_mask(g->scale));
    int range = clampi(g->oct_range, 1, 3), len = clampi(b->len, 1, NSTEPS), i, any = 0;
    uint32_t r = g->seed ? g->seed : 1;
    for (i = 0; i < NSTEPS; i++) {
        b->step[i].flags = G_REST;
        b->step[i].note = note_of(g, 0, 0);
    }
    for (i = 0; i < len; i++) {
        int deg, oct;
        if (rng_f(&r) > (float)g->density / 100.0f)
            continue;                                /* rest */
        if (i % 4 == 0 && rng_f(&r) < 0.35f)
            deg = 0;                                 /* on the beat: the root, often */
        else
            deg = roll_degree(&r, sc);
        oct = roll_oct(&r, range);
        b->step[i].note = note_of(g, deg, oct);
        b->step[i].flags = roll_kind(&r, g);
    }
    for (i = 0; i < len; i++) {                      /* a slide into a rest does nothing */
        int nx = (i + 1) % len;
        if ((b->step[i].flags & BS_SLIDE) && bstep_gate(&b->step[nx]) == G_REST)
            b->step[i].flags = G_NOTE;
        if (bstep_gate(&b->step[i]) != G_REST)
            any = 1;
    }
    if (!any) {
        b->step[0].note = note_of(g, 0, 0);
        b->step[0].flags = G_NOTE;
    }
}

void tb3po_mutate(bpart_t *b, uint32_t *rng)
{
    tb3po_cfg_t *g = &b->gen;
    const int sc = scale_len(scale_mask(g->scale));
    int range = clampi(g->oct_range, 1, 3), len = clampi(b->len, 1, NSTEPS), i;
    uint32_t r = *rng ? *rng : (g->seed ? g->seed : 1);
    for (i = 0; i < len; i++) {
        if (rng_f(&r) >= 0.25f)
            continue;
        if (rng_f(&r) < 0.5f) {                      /* re-roll the step */
            if (rng_f(&r) > (float)g->density / 100.0f)
                b->step[i].flags = G_REST;
            else
                b->step[i].flags = roll_kind(&r, g);
        } else {                                     /* re-roll the note */
            int deg = roll_degree(&r, sc), oct = roll_oct(&r, range);
            b->step[i].note = note_of(g, deg, oct);
        }
    }
    for (i = 0; i < len; i++) {
        int nx = (i + 1) % len;
        if ((b->step[i].flags & BS_SLIDE) && bstep_gate(&b->step[nx]) == G_REST)
            b->step[i].flags = G_NOTE;
    }
    *rng = r;
}

uint32_t tb3po_new_seed(uint32_t entropy)
{
    uint32_t r = entropy * 2654435761u + 0x9E3779B9u;
    rng_u32(&r);
    rng_u32(&r);
    return r ? r : 1;
}
