/* SPDX-License-Identifier: GPL-3.0-only */
/* The 808 drum part (drum808.h): ReBirth's TR-808, after OpenRB-338's tr808.rs (GPL-3.0). */
#include "drum808.h"
#include "x0x_rb_steps.h"
X0X_RAM_CALL(rbd_render);
X0X_RAM_CALL(rbd_fire);

static const char *const DIST[7] = {"DIODE", "CLIP", "SAT", "BFZ", "PDIST", "FOLD", "CRUSH"};
static const char *const TOM_N[2] = {"TOM", "CONGA"};
static const char *const RIM_N[2] = {"RIM", "CLAVE"};
static const char *const CLAP_N[2] = {"CLAP", "MARAC"};
#define P(name, def) {name, 127, def, 0}
#define P_FX P("Drive", 0), {"Dist", 6, 0, DIST}, P("Rev", 0), P("Dly", 0)
#define P_PAN P("Pan", 64)

/* ReBirth's defaults; what is ours at its neutral place */
static const x0x_param_t P_BD[] = {P("Level", 100), P("Tone", 64), P("Decay", 64), P("Tune", 64), P("Attack", 64),
                                   P_FX};
static const x0x_param_t P_SD[] = {P("Level", 100), P("Tone", 64), P("Snappy", 64), P("Tune", 64), P("Decay", 127),
                                   P_FX, P_PAN};
static const x0x_param_t P_TOM[] = {P("Level", 100), P("Tune", 64), P("Decay", 127), {"Sound", 1, 0, TOM_N}, P_FX};
static const x0x_param_t P_RS[] = {P("Level", 100), P("Tune", 64), P("Decay", 127), {"Sound", 1, 0, RIM_N}, P_FX,
                                   P_PAN};
static const x0x_param_t P_CP[] = {P("Level", 100), P("Tune", 64), P("Decay", 127), P("Attack", 64),
                                   {"Sound", 1, 0, CLAP_N}, P_FX, P_PAN};
static const x0x_param_t P_CB[] = {P("Level", 100), P("Tune", 64), P("Decay", 127), P_FX, P_PAN};
static const x0x_param_t P_CY[] = {P("Level", 100), P("Decay", 100), P("Tune", 64), P_FX, P_PAN, P("Tone", 0)};
static const x0x_param_t P_OH[] = {P("Level", 100), P("Decay", 100), P("Tune", 64), P_FX, P_PAN};
static const x0x_param_t P_KIT[] = {P("Level", 100), P("Accent", 40)};

/* fx: where Drive, Dist, Rev and Dly start; pan: the PAN's place, sw: the switch's (0: none) */
#define N(a) (uint8_t)(sizeof(a) / sizeof(a[0]))
static const struct { const x0x_param_t *p; uint8_t n, fx, pan, sw; } SPEC[D8_NUM + 1] = {
    {P_BD, N(P_BD), 5, 0, 0},   {P_SD, N(P_SD), 5, 9, 0},   {P_TOM, N(P_TOM), 4, 0, 3}, {P_TOM, N(P_TOM), 4, 0, 3},
    {P_TOM, N(P_TOM), 4, 0, 3}, {P_RS, N(P_RS), 4, 8, 3},   {P_CP, N(P_CP), 5, 9, 4},   {P_CB, N(P_CB), 3, 7, 0},
    {P_CY, N(P_CY), 3, 7, 0},   {P_OH, N(P_OH), 3, 7, 0},   {P_CB, N(P_CB), 3, 7, 0},   {P_KIT, N(P_KIT), 0, 0, 0}};
_Static_assert(sizeof P_SD / sizeof P_SD[0] <= D8_MAX_PARAMS && sizeof P_CP / sizeof P_CP[0] <= D8_MAX_PARAMS,
               "a longer list writes into the next track's pots");

int drum808_nparams(int track) { return track >= 0 && track <= D8_KIT ? SPEC[track].n : 0; }

const x0x_param_t *drum808_param(int track, int i)
{
    return i >= 0 && i < drum808_nparams(track) ? &SPEC[track].p[i] : 0;
}

/* the pots of the sound the track's switch selects; the pan and the switch are the track's */
static int bank(const drum808_t *d, int t, int i)
{
    return t < D8_NUM && SPEC[t].sw && i != SPEC[t].sw && !(SPEC[t].pan && i == SPEC[t].pan) ? d->sw[t] : 0;
}

int drum808_get(const drum808_t *d, int track, int i)
{
    return drum808_param(track, i) ? d->pots[bank(d, track, i)][track][i] : 0;
}

void drum808_set(drum808_t *d, int track, int i, int value)
{
    const x0x_param_t *p = drum808_param(track, i);
    if (!p)
        return;
    if (value < 0) value = 0;
    if (value > p->max) value = p->max;
    d->pots[bank(d, track, i)][track][i] = (uint8_t)value;
    if (track < D8_NUM)
        rbd_cock_ok[track] = 0;
    if (SPEC[track].sw && i == SPEC[track].sw)
        d->sw[track] = (uint8_t)value;
    if (SPEC[track].pan && i == SPEC[track].pan)
        x0x_pan_gains(value, &d->pan_l[track], &d->pan_r[track]);
}

void drum808_init(drum808_t *d)
{
    uint8_t *z = (uint8_t *)d;
    unsigned k;
    int v, i;
    for (k = 0; k < sizeof *d; k++)
        z[k] = 0;
    for (v = 0; v <= D8_KIT; v++)
        for (i = 0; i < SPEC[v].n; i++)
            d->pots[0][v][i] = d->pots[1][v][i] = SPEC[v].p[i].def;
    d->kit_l = d->kit_r = 1.0f;
    for (v = 0; v < D8_NUM; v++)
        d->pan_l[v] = d->pan_r[v] = d->pan_lc[v] = d->pan_rc[v] = 1.0f;
}

void drum808_pitch(drum808_t *d, float semis) { d->semis = semis; }

/* ReBirth's tables (OpenRB-338's tables/data.rs) */
static const uint8_t SD_NOISE_SEQ[32] = {0, 1, 2, 3, 1, 0, 3, 1, 0, 3, 2, 1, 0, 2, 3, 1,
                                         0, 2, 3, 2, 0, 1, 2, 0, 3, 1, 2, 0, 1, 3, 2, 1};
static const float TONE[8] = {0.9939f, 0.9757f, 0.906f, 0.822f, 0.675f, 0.456f, 0.208f, 0.001f};
static const float DECAY[16] = {0.999f, 0.9993f, 0.9995f, 0.99955f, 0.9996089f, 0.9996524f, 0.9996958f, 0.9997393f,
                                0.9997828f, 0.99982f, 0.99986f, 0.999913f, 0.99993f, 0.999956f, 0.99997f, 1.0f};
#define KK (1.0f / 127.0f)
#define LEVEL_SCALE 0.005f
/* the machine's level into our mixer at the kit's Level 100 */
#define OUT8 (1.4f / 100.0f)

static const uint8_t SMP[D8_NUM][2] = {
    {RB8_BD, RB8_BD}, {RB8_SD1, RB8_SD1}, {RB8_LT, RB8_LC}, {RB8_MT, RB8_MC}, {RB8_HT, RB8_HC}, {RB8_RS, RB8_CL},
    {RB8_CP, RB8_MA}, {RB8_CB, RB8_CB},   {RB8_CY, RB8_CY}, {RB8_OH, RB8_OH}, {RB8_CH, RB8_CH}};

/* the sample the next hit of track k plays (D8_NUM: the snare's noise), as drum808_trigger picks it */
int drum808_next(const drum808_t *d, int k)
{
    return k == D8_NUM ? RB8_N1 + SD_NOISE_SEQ[(d->noise + 1u) & 31u] : SMP[k][d->sw[k]] + (k == D8_SD ? (d->pots[0][D8_SD][1] * 5) >> 7 : 0);
}

/* what a hit of `track` is, but for its level (rbd_cock_t) */
static __attribute__((noinline)) void cock(const drum808_t *d, int track, rbd_cock_t *c, float semis)
{
    const uint8_t *const p = d->pots[SPEC[track].sw ? d->sw[track] : 0][track], *const fx = p + SPEC[track].fx;
    const int s = SMP[track][d->sw[track]];
    rbd_voice_t *const v = &c->v;
    float l = (float)p[0];
    if (track == D8_OH)                           /* ReBirth's own trims, in its integers */
        l = (float)(p[0] >> 1);
    if (track == D8_CH)
        l = (float)(2 * p[0] / 3);
    c->f[0] = KK * l * l;
    c->f[1] = LEVEL_SCALE;
    c->f[2] = 1.0f;
    switch (track) {
    case D8_BD: case D8_CY: {
        const int tone = track == D8_BD ? p[1] : p[8], dec = track == D8_BD ? p[2] : p[1];
        const float a = TONE[tone >> 4];
        if (track == D8_BD)
            c->f[2] = 1.0f - a;
        rbd_start(v, s, 1.0f, DECAY[dec >> 3], 0);
        v->inv *= 1.0f - a;                       /* (the filter's gain at DC is 1 / (1 - c)) */
        v->filter = 1;
        v->c = a;
        if (track == D8_BD) {
            rbd_pitch(v, 256, p[3], semis);
            rbd_attack(v, p[4]);
        } else
            rbd_pitch(v, 256, p[2], semis);
        rbd_short(v, dec, 64, track == D8_BD ? 700.0f : 750.0f, track == D8_BD ? 25.0f : 10.0f);
        break;
    }
    case D8_SD:
        c->f[1] = 0.025f;
        rbd_start(v, s + ((p[1] * 5) >> 7), 1.0f, 1.0f, 0);
        rbd_noise(v, drum808_next(d, D8_NUM), (float)p[2] * KK * ((float)p[2] * KK));
        rbd_pitch(v, 256, p[3], semis);
        rbd_decay(v, p[4], 8.0f);                       /* the drum and its noise together */
        break;
    case D8_LT: case D8_MT: case D8_HT:
        c->f[1] = KK;
        rbd_start(v, s, 1.0f, 1.0f, 0);
        v->ends = 1;
        rbd_pitch(v, x0x_rb_tom8[p[1]], 64, semis);
        rbd_decay(v, p[2], 15.0f);
        break;
    case D8_OH:
        rbd_start(v, s, 1.0f, 0.998f, 4 * p[1]);
        rbd_pitch(v, 256, p[2], semis);
        rbd_short(v, p[1], 32, 250.0f, 3.0f);
        break;
    default:                                      /* RS CP CB CH: the sample alone */
        rbd_start(v, s, 1.0f, 1.0f, 0);
        rbd_pitch(v, 256, p[1], semis);
        rbd_decay(v, p[2], track == D8_CH || track == D8_RS ? 1.0f : 8.0f);
        if (track == D8_CP)
            rbd_attack(v, p[3]);
        break;
    }
    rbd_drive(v, fx[0], fx[1]);
}
#define NOISE_AT (D8_NUM)
void drum808_cock(const drum808_t *d, int k)
{
    rbd_cock_t t;
    if (k < D8_NUM && rbd_cock_go(k, k == D8_SD ? NOISE_AT : -1)) {
        cock(d, k, &t, 0.0f);
        rbd_cock_put(k, NOISE_AT, &t);
    }
}

void drum808_trigger(drum808_t *d, int track, float vel)
{
    rbd_cock_t t;
    const rbd_cock_t *c = 0;
    rbd_voice_t *v;
    float g;
    if ((unsigned)track >= D8_NUM || !(vel > 0.0f))
        return;                                   /* drums are one-shots: no note-off */
    /* the accent is ReBirth's (its knob adds 1/32 a step); softer hits than a plain one are ours */
    vel = vel > 1.0f ? 1.0f : vel;
    if (vel > D8_VEL_NORMAL)
        g = 1.0f + (float)d->pots[0][D8_KIT][1] * 0.03125f * ((vel - D8_VEL_NORMAL) * (1.0f / (1.0f - D8_VEL_NORMAL)));
    else
        g = vel * (1.0f / D8_VEL_NORMAL);
    if (!rbd_cock_ok[track] || d->semis != 0.0f) {
        cock(d, track, &t, d->semis);
        c = &t;
    }
    v = &d->v[track];
    if (track == D8_BD) {                         /* two voices take turns, the other fades out */
        rbd_voice_t *o = &d->v[D8_NUM];
        if (d->bd_b) {
            v = o;
            o = &d->v[D8_BD];
        }
        d->bd_b ^= 1u;
        o->m = 0.99f;
    }
    if (track == D8_SD) {
        d->noise = (uint8_t)((d->noise + 1u) & 31u);
        rbd_cock_ok[D8_SD] = 0;
    }
    if (track == D8_CH)
        d->v[D8_OH].hold = 0;                     /* the closed hat lets the open one fall */
    rbd_fire_ram(v, c, track, NOISE_AT, g);
}

static void render(drum808_t *d, float *l, float *r, float *rev, float *dly, int n)
{
    static const uint8_t ORDER[D8_NUM + 1] = {D8_BD, D8_NUM, D8_SD, D8_LT, D8_MT, D8_HT, D8_RS, D8_CP, D8_CB, D8_OH,
                                              D8_CH, D8_CY};
    const float out = (float)d->pots[0][D8_KIT][0] * OUT8;
    int k;
    for (k = 0; k <= D8_NUM; k++) {
        const int i = ORDER[k], t = i == D8_NUM ? D8_BD : i;
        const uint8_t *fx = d->pots[SPEC[t].sw ? d->sw[t] : 0][t] + SPEC[t].fx;
        rbd_bus_t b = {l, r, rev, dly, (float)fx[2] * KK, (float)fx[3] * KK, 1.0f, 1.0f, 0.0f, 0.0f};
        if (r && SPEC[t].pan) {                   /* a pan glides, sounding or not */
            b.pl = d->pan_lc[t];
            b.pr = d->pan_rc[t];
            b.dpl = x0x_glide_block(&d->pan_lc[t], d->pan_l[t] * d->kit_l, n);
            b.dpr = x0x_glide_block(&d->pan_rc[t], d->pan_r[t] * d->kit_r, n);
        }
        if (d->v[i].active) {
            d->v[i].out = out;
            rbd_render_ram(&d->v[i], &b, n);
        }
    }
}

void drum808_render(drum808_t *d, float *dry, float *rev, float *dly, int n) { render(d, dry, 0, rev, dly, n); }

void drum808_render_st(drum808_t *d, float *dry_l, float *dry_r, float *rev, float *dly, int n)
{
    render(d, dry_l, dry_r, rev, dly, n);
}

void drum808_kit_pan(drum808_t *d, int pot) { x0x_pan_gains(pot, &d->kit_l, &d->kit_r); }

void drum808_pan_settle(drum808_t *d)
{
    int t;
    for (t = 0; t < D8_NUM; t++) {
        d->pan_lc[t] = d->pan_l[t] * (SPEC[t].pan ? d->kit_l : 1.0f);
        d->pan_rc[t] = d->pan_r[t] * (SPEC[t].pan ? d->kit_r : 1.0f);
    }
}

int drum808_active(const drum808_t *d)
{
    int i, n = 0;
    for (i = 0; i <= D8_NUM; i++)
        n += d->v[i].active != 0;
    return n;
}
int drum808_cost(const drum808_t *d)
{
    int i, n = 0;
    for (i = 0; i <= D8_NUM; i++)
        n += rbd_cost(&d->v[i]);
    return n;
}

/* the muted tracks (bit per voice): what sounds of them stops at once, and comes back if they do. A new hit plays */
void drum808_hush(drum808_t *d, uint32_t tracks)
{
    int i;
    for (i = 0; i <= D8_NUM; i++)
        d->v[i].hush = (uint8_t)(tracks >> (i == D8_NUM ? D8_BD : i) & 1u);
}
