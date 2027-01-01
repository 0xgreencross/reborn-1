/* SPDX-License-Identifier: GPL-3.0-only */
/* The 909 drum part (drum909.h): ReBirth's TR-909, after OpenRB-338's tr909.rs (GPL-3.0). */
#define X0X_DRUM_TABLES_DEFINE 1               /* the shared tables' one definition (x0x_drum_tables.h) */
#include "drum909.h"
#include "x0x_rb_steps.h"
X0X_RAM_CALL(rbd_render);
X0X_RAM_CALL(rbd_fire);

static const char *const DIST[7] = {"Diode", "Clip", "SAT", "BFZ", "PDIST", "Fold", "Crush"};
#define P(name, def) {name, 127, def, 0}
#define P_FX P("Drive", 0), {"Dist", 6, 0, DIST}, P("Rev", 0), P("Dly", 0)
#define P_PAN P("Pan", 64)

/* ReBirth's defaults; what is ours at its neutral place */
static const x0x_param_t P_BD[] = {P("Tune", 64), P("Attack", 64), P("Decay", 127), P("Level", 100),
                                   P("P.Dpth", 0), P("Pitch", 64), P_FX};
static const x0x_param_t P_SD[] = {P("Tune", 64), P("Tone", 64), P("Snappy", 64), P("Decay", 127), P("Level", 100),
                                   P_FX, P_PAN};
static const x0x_param_t P_TOM[] = {P("Tune", 64), P("Decay", 127), P("Level", 100), P("Attack", 64), P_FX};
static const x0x_param_t P_RS[] = {P("Level", 100), P("Tune", 64), P_FX, P_PAN};
static const x0x_param_t P_CP[] = {P("Level", 100), P("Tune", 64), P("Tail", 127), P_FX, P_PAN};
static const x0x_param_t P_CH[] = {P("Decay", 32), P("Level", 100), P("Tune", 64), P_FX, P_PAN};
static const x0x_param_t P_OH[] = {P("Decay", 127), P("Level", 100), P("Tune", 64), P_FX, P_PAN};
static const x0x_param_t P_CY[] = {P("Tune", 64), P("Level", 100), P("Decay", 127), P_FX, P_PAN};
static const x0x_param_t P_KIT[] = {P("Accent", 32), P("Veloc", 127)};

/* fx: where Drive, Dist, Rev and Dly start; pan: the PAN's place (0: mono) */
#define N(a) (uint8_t)(sizeof(a) / sizeof(a[0]))
static const struct { const x0x_param_t *p; uint8_t n, fx, pan; } SPEC[DR_NUM + 1] = {
    {P_BD, N(P_BD), 6, 0},     {P_SD, N(P_SD), 5, 9},     {P_TOM, N(P_TOM), 4, 0}, {P_TOM, N(P_TOM), 4, 0},
    {P_TOM, N(P_TOM), 4, 0},   {P_RS, N(P_RS), 2, 6},     {P_CP, N(P_CP), 3, 7},   {P_CH, N(P_CH), 3, 7},
    {P_OH, N(P_OH), 3, 7},     {P_CY, N(P_CY), 3, 7},     {P_CY, N(P_CY), 3, 7},   {P_KIT, N(P_KIT), 0, 0}};
_Static_assert(sizeof P_BD / sizeof P_BD[0] <= DR_MAX_PARAMS && sizeof P_SD / sizeof P_SD[0] <= DR_MAX_PARAMS,
               "a longer list writes into the next voice's pots");

int drum909_nparams(int voice) { return voice >= 0 && voice <= DR_KIT ? SPEC[voice].n : 0; }

const x0x_param_t *drum909_param(int voice, int i)
{
    return i >= 0 && i < drum909_nparams(voice) ? &SPEC[voice].p[i] : 0;
}

int drum909_get(const drum909_t *d, int voice, int i) { return drum909_param(voice, i) ? d->pots[voice][i] : 0; }

/* the pots are read at each hit, as ReBirth reads its own; the pan and the sends work on what sounds */
void drum909_set(drum909_t *d, int voice, int i, int value)
{
    const x0x_param_t *p = drum909_param(voice, i);
    if (!p)
        return;
    if (value < 0) value = 0;
    if (value > p->max) value = p->max;
    d->pots[voice][i] = (uint8_t)value;
    if (voice < DR_NUM)
        rbd_cock_ok[RBD_HEADS / 2 + voice] = 0;
    if (SPEC[voice].pan && i == SPEC[voice].pan)
        x0x_pan_gains(value, &d->pan_l[voice], &d->pan_r[voice]);
}

void drum909_init(drum909_t *d)
{
    uint8_t *z = (uint8_t *)d;
    unsigned k;
    int v, i;
    for (k = 0; k < sizeof *d; k++)
        z[k] = 0;
    for (v = 0; v <= DR_KIT; v++)
        for (i = 0; i < SPEC[v].n; i++)
            d->pots[v][i] = SPEC[v].p[i].def;
    d->kit_l = d->kit_r = 1.0f;
    for (v = 0; v < DR_NUM; v++)
        d->pan_l[v] = d->pan_r[v] = d->pan_lc[v] = d->pan_rc[v] = 1.0f;
}

void drum909_pitch(drum909_t *d, float semis) { d->semis = semis; }

/* ReBirth's tables (OpenRB-338's tables/data.rs) */
static const float BD_ATTACK[8] = {0.92f, 0.87f, 0.8f, 0.72f, 0.62f, 0.5f, 0.3f, 0.001f};
static const uint8_t SD_NOISE_SEQ[32] = {0, 1, 2, 0, 1, 0, 2, 1, 0, 1, 2, 1, 0, 2, 0, 1,
                                         0, 2, 0, 2, 0, 1, 2, 0, 2, 1, 2, 0, 2, 1, 2, 1};
#define KK (1.0f / 127.0f)
#define LEVEL_SCALE 6.2e-5f
#define GAIN_ON 0.8f
/* the machine's level into our mixer: 2.5 puts its kick where the kit before it had it */
#define OUT9 2.5f

/* DT: the gain's step by a Decay, 1 at the top */
static float dt(int pot) { return 1.0f - 2.5e-5f * (float)(15 - ((pot << 4) >> 7)); }

static const uint8_t SMP[DR_NUM] = {RB9_BD1, RB9_SD1, RB9_LT, RB9_MT, RB9_HT, RB9_RS, RB9_CP, RB9_CH, RB9_OH,
                                    RB9_CR, RB9_RD};

/* the sample the next hit of voice k plays (DR_NUM: the snare's noise), as drum909_trigger picks it */
int drum909_next(const drum909_t *d, int k)
{
    return k == DR_NUM ? RB9_N1 + SD_NOISE_SEQ[(d->noise + 1u) & 31u]
                       : SMP[k] + (k == DR_BD ? d->pots[DR_BD][0] >> 5 : k == DR_SD ? (d->pots[DR_SD][0] * 5) >> 7 : 0);
}

/* what a hit of `voice` is, but for its level (rbd_cock_t) */
static __attribute__((noinline)) void cock(const drum909_t *d, int voice, rbd_cock_t *c, float semis)
{
    static const uint8_t LEVEL_AT[DR_NUM] = {3, 4, 2, 2, 2, 0, 0, 1, 1, 1, 1};
    static const float SCALE[DR_NUM] = {0.0f, 0.0f, 1.2f, 1.1f, 1.4f, 1.1f, 2.3f, 0.8f, 1.1f, 0.6f, 0.6f};
    const uint8_t *const p = d->pots[voice], *const fx = p + SPEC[voice].fx;
    rbd_voice_t *const v = &c->v;
    const float l = (float)p[LEVEL_AT[voice]];
    c->f[0] = voice <= DR_SD ? l * (l * KK) * KK : l * l * LEVEL_SCALE * SCALE[voice];
    c->f[1] = c->f[2] = 1.0f;
    switch (voice) {
    case DR_BD: {
        const float a = BD_ATTACK[(rbd_attack_turn(p[1]) << 3) >> 7];
        c->f[1] = 1.0f - a;
        rbd_start(v, RB9_BD1 + (p[0] >> 5), 1.0f, dt(p[2]), 0);
        v->inv *= 1.0f - a;                               /* (the filter's gain at DC is 1 / (1 - c)) */
        v->filter = 1;
        v->c = a;
        rbd_attack(v, p[1]);                              /* (ReBirth's Attack is only the filter: hardly heard) */
        rbd_sweep(v, p[4]);
        rbd_pitch(v, 256, p[5], semis);
        rbd_short(v, p[2], 64, 400.0f, 25.0f);
        break;
    }
    case DR_SD:
        rbd_start(v, RB9_SD1 + ((p[0] * 5) >> 7), 1.0f, 0.998f, p[1] + 30);
        rbd_noise(v, drum909_next(d, DR_NUM), (float)p[2] * 0.01f);
        rbd_pitch(v, 256, 64, semis);
        rbd_decay(v, p[3], 8.0f);                               /* the drum and its noise together */
        break;
    case DR_LT: case DR_MT: case DR_HT:
        rbd_start(v, SMP[voice], 1.0f, dt(p[1]), 0);
        v->ends = 1;
        rbd_pitch(v, x0x_rb_tom9[p[0]], 64, semis);
        rbd_attack(v, p[3]);
        rbd_short(v, p[1], 64, 400.0f, 25.0f);
        break;
    case DR_CR: case DR_RD:
        rbd_start(v, SMP[voice], 1.0f, 1.0f, 0);
        v->ends = 1;
        rbd_pitch(v, x0x_rb_tom9[p[0]], 64, semis);
        rbd_decay(v, p[2], 10.0f);
        break;
    case DR_RS:
        rbd_start(v, SMP[voice], 1.0f, 1.0f, 0);
        rbd_pitch(v, 256, p[1], semis);
        break;
    case DR_CP:
        rbd_start(v, SMP[voice], 1.0f, 1.0f, 0);
        rbd_pitch(v, 256, p[1], semis);
        rbd_decay(v, p[2], 8.0f);
        break;
    default: {                                            /* the hats */
        float m = dt(p[0]);
        if (voice == DR_CH) {
            m *= m;
            m *= m;
            m *= m;
        }
        rbd_start(v, SMP[voice], 1.0f, m, 0);
        rbd_pitch(v, 256, p[2], semis);
        if (voice == DR_CH)                               /* (its default, 32: as ReBirth has it) */
            rbd_short(v, p[0], 32, 100.0f, 1.0f);
        else
            rbd_short(v, p[0], 64, 450.0f, 3.0f);
        break;
    }
    }
    v->out = OUT9;
    rbd_drive(v, fx[0], fx[1]);
}
#define NOISE_AT (RBD_HEADS / 2 + DR_NUM)
void drum909_cock(const drum909_t *d, int k)
{
    rbd_cock_t t;
    if (k < DR_NUM && rbd_cock_go(RBD_HEADS / 2 + k, k == DR_SD ? NOISE_AT : -1)) {
        cock(d, k, &t, 0.0f);
        rbd_cock_put(RBD_HEADS / 2 + k, NOISE_AT, &t);
    }
}

void drum909_trigger(drum909_t *d, int voice, float vel)
{
    rbd_cock_t t;
    const rbd_cock_t *c = 0;
    rbd_voice_t *v;
    float g;
    if ((unsigned)voice >= DR_NUM || !(vel > 0.0f))
        return;
    /* the accent is ReBirth's (its row stores 2, its knob adds 1/32 of that); softer hits than a plain one are
     * ours */
    vel = vel > 1.0f ? 1.0f : vel;
    if (vel > D9_VEL_NORMAL)
        g = 1.0f + (float)d->pots[DR_KIT][0] * 0.0625f * ((vel - D9_VEL_NORMAL) * (1.0f / (1.0f - D9_VEL_NORMAL)));
    else
        g = 1.0f - (float)d->pots[DR_KIT][1] * KK * (1.0f - vel * (1.0f / D9_VEL_NORMAL));
    if (!rbd_cock_ok[RBD_HEADS / 2 + voice] || d->semis != 0.0f) {
        cock(d, voice, &t, d->semis);
        c = &t;
    }
    v = &d->v[voice];
    if (voice == DR_BD) {
        rbd_voice_t *o = &d->v[DR_NUM];
        if (d->bd_b) {                                    /* the two voices take turns, the other fades out */
            v = o;
            o = &d->v[DR_BD];
        }
        d->bd_b ^= 1u;
        o->m = 0.99f;
    }
    if (voice == DR_SD) {
        d->noise = (uint8_t)((d->noise + 1u) & 31u);
        rbd_cock_ok[RBD_HEADS / 2 + DR_SD] = 0;
    }
    if (voice == DR_CH)                                   /* a closed hat chokes the open one */
        d->v[DR_OH].m = 0.996f;
    rbd_fire_ram(v, c, RBD_HEADS / 2 + voice, NOISE_AT, g * GAIN_ON);
}

static const uint8_t ORDER[DR_NUM + 1] = {DR_BD, DR_NUM, DR_SD, DR_LT, DR_MT, DR_HT, DR_RS, DR_CP, DR_CH, DR_OH, DR_CR, DR_RD};
/* the voices of `which` (bit per place in v) */
static void render(drum909_t *d, uint32_t which, float *l, float *r, float *rev, float *dly, int n)
{
    int k;
    for (k = 0; k <= DR_NUM; k++) {
        const int i = ORDER[k], t = i == DR_NUM ? DR_BD : i;
        const uint8_t *fx = d->pots[t] + SPEC[t].fx;
        if (!(which >> i & 1u))
            continue;
        rbd_bus_t b = {l, r, rev, dly, (float)fx[2] * KK, (float)fx[3] * KK, 1.0f, 1.0f, 0.0f, 0.0f};
        if (r && SPEC[t].pan) {                           /* a pan glides, sounding or not */
            b.pl = d->pan_lc[t];
            b.pr = d->pan_rc[t];
            b.dpl = x0x_glide_block(&d->pan_lc[t], d->pan_l[t] * d->kit_l, n);
            b.dpr = x0x_glide_block(&d->pan_rc[t], d->pan_r[t] * d->kit_r, n);
        }
        if (d->v[i].active)
            rbd_render_ram(&d->v[i], &b, n);
    }
}

void drum909_render(drum909_t *d, float *dry, float *rev, float *dly, int n) { render(d, ~0u, dry, 0, rev, dly, n); }

void drum909_render_st(drum909_t *d, float *dry_l, float *dry_r, float *rev, float *dly, int n)
{
    render(d, ~0u, dry_l, dry_r, rev, dly, n);
}
void drum909_render_some(drum909_t *d, uint32_t which, float *dry_l, float *dry_r, float *rev, float *dly, int n)
{
    render(d, which, dry_l, dry_r, rev, dly, n);
}
int drum909_cost(const drum909_t *d)
{
    int i, w = 0;
    for (i = 0; i <= DR_NUM; i++)
        w += rbd_cost(&d->v[i]);
    return w;
}
uint32_t drum909_pick(const drum909_t *d, int most)
{
    uint32_t m = 0;
    int k;
    for (k = DR_NUM; k >= 0; k--) {
        const int w = rbd_cost(&d->v[ORDER[k]]);
        if (w && w <= most) {
            most -= w;
            m |= 1u << ORDER[k];
        }
    }
    return m;
}

void drum909_kit_pan(drum909_t *d, int pot) { x0x_pan_gains(pot, &d->kit_l, &d->kit_r); }

void drum909_pan_settle(drum909_t *d)
{
    int v;
    for (v = 0; v < DR_NUM; v++) {
        d->pan_lc[v] = d->pan_l[v] * (SPEC[v].pan ? d->kit_l : 1.0f);
        d->pan_rc[v] = d->pan_r[v] * (SPEC[v].pan ? d->kit_r : 1.0f);
    }
}

int drum909_active(const drum909_t *d)
{
    int i, n = 0;
    for (i = 0; i <= DR_NUM; i++)
        n += d->v[i].active != 0;
    return n;
}

/* the muted tracks (bit per voice): what sounds of them stops at once, and comes back if they do. A new hit plays */
void drum909_hush(drum909_t *d, uint32_t tracks)
{
    int i;
    for (i = 0; i <= DR_NUM; i++)
        d->v[i].hush = (uint8_t)(tracks >> (i == DR_NUM ? DR_BD : i) & 1u);
}
