/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#include "groove.h"
#include "dsp.h"

void groove_init(struct groove *g, float rate)
{
    g_zero(g, sizeof *g);
    g->rate = rate;
    g->bpm = 125.0f;
    g->master = 0.8f;
    bass_init(&g->bass[0], rate);
    bass_init(&g->bass[1], rate);
    drum_kit_init(&g->kit[0], DRUM_KIT_808, rate);
    drum_kit_init(&g->kit[1], DRUM_KIT_909, rate);
    for (unsigned m = 0; m < GROOVE_MACHINES; ++m) {
        g->seq[m].length = 16;
        g->mix[m][MIX_LEVEL] = 0.8f;
        g->mix[m][MIX_PAN] = 0.5f;
        g->current_step[m] = -1;
    }
    g->mix[M_BASS1][MIX_PAN] = 0.4f;
    g->mix[M_BASS2][MIX_PAN] = 0.6f;
    g->delay_param[DELAY_TIME] = 3.0f / 16.0f;   /* dotted eighth by default */
    g->delay_param[DELAY_FEEDBACK] = 0.4f;
    g->delay_param[DELAY_TONE] = 0.6f;
}

void groove_play(struct groove *g, int on)
{
    if (on && !g->playing) {
        for (unsigned m = 0; m < GROOVE_MACHINES; ++m) {
            g->seq[m].step = 0;
            g->seq[m].clock = -1.0f;     /* fire step 0 on the next sample */
            g->seq[m].gate_left = 0.0f;
        }
    }
    if (!on) {
        bass_note_off(&g->bass[0]);
        bass_note_off(&g->bass[1]);
        for (unsigned m = 0; m < GROOVE_MACHINES; ++m) g->current_step[m] = -1;
    }
    g->playing = (uint8_t)(on != 0);
}

void groove_set_bpm(struct groove *g, float bpm) { g->bpm = g_clamp(bpm, 30.0f, 300.0f); }
void groove_set_swing(struct groove *g, unsigned m, float s) { if (m < GROOVE_MACHINES) g->seq[m].swing = g_clamp(s, 0.0f, 1.0f); }
void groove_set_length(struct groove *g, unsigned m, unsigned steps)
{
    if (m < GROOVE_MACHINES && steps >= 1 && steps <= GROOVE_MAX_STEPS) g->seq[m].length = (uint8_t)steps;
}
void groove_set_mix(struct groove *g, unsigned m, unsigned p, float v)
{
    if (m < GROOVE_MACHINES && p < MIX_PARAMS) g->mix[m][p] = g_clamp(v, 0.0f, 1.0f);
}
void groove_set_delay(struct groove *g, unsigned p, float v) { if (p < DELAY_PARAMS) g->delay_param[p] = g_clamp(v, 0.0f, 1.0f); }
void groove_set_bass_step(struct groove *g, unsigned w, unsigned s, unsigned note, unsigned oct, unsigned flags)
{
    if (w < 2 && s < GROOVE_MAX_STEPS)
        g->bass_pat[w][s] = (struct bass_step){ (uint8_t)(note % 13), (uint8_t)(oct > 2 ? 2 : oct), (uint8_t)flags };
}
void groove_set_drum_step(struct groove *g, unsigned k, unsigned v, unsigned s, unsigned value)
{
    if (k < 2 && v < DRUM_VOICES && s < GROOVE_MAX_STEPS) g->drum_pat[k][v][s] = (uint8_t)(value > 2 ? 2 : value);
}

G_AUDIO static float step_samples(const struct groove *g, const struct machine_seq *q, unsigned step)
{
    float base = g->rate * 15.0f * g_rcp(g->bpm);       /* one 16th note */
    float shift = q->swing * 0.5f;                      /* up to 75/25 swing */
    return (step & 1u) ? base * (1.0f - shift) : base * (1.0f + shift);
}

G_AUDIO static void fire_step(struct groove *g, unsigned m)
{
    struct machine_seq *q = &g->seq[m];
    unsigned s = q->step;
    g->current_step[m] = (int8_t)s;
    if (m <= M_BASS2) {
        const struct bass_step *st = &g->bass_pat[m][s];
        const struct bass_step *prev = &g->bass_pat[m][s ? s - 1 : q->length - 1u];
        const struct bass_step *next = &g->bass_pat[m][s + 1u < q->length ? s + 1u : 0u];
        if (st->flags & STEP_GATE) {
            int slide = (prev->flags & STEP_GATE) && (prev->flags & STEP_SLIDE);
            bass_note_on(&g->bass[m], 36 + st->note + 12 * ((int)st->octave - 1),
                         (st->flags & STEP_ACCENT) != 0, slide);
            /* Slide holds the gate into the next step. */
            int hold = (st->flags & STEP_SLIDE) && (next->flags & STEP_GATE);
            q->gate_left = hold ? 1e9f : step_samples(g, q, s) * 0.55f;
        }
    } else {
        struct drum_kit *k = &g->kit[m - M_DRUM808];
        for (unsigned v = 0; v < DRUM_VOICES; ++v) {
            uint8_t hit = g->drum_pat[m - M_DRUM808][v][s];
            if (hit) drum_trigger(k, v, hit == 2 ? 1.0f : 0.6f);
        }
    }
}

/* Advance one machine's clock by n samples, firing steps on boundaries. */
G_AUDIO static void advance(struct groove *g, unsigned m, float n)
{
    struct machine_seq *q = &g->seq[m];
    if (q->clock < 0.0f) { q->clock = 0.0f; fire_step(g, m); }
    q->clock += n;
    if (m <= M_BASS2 && q->gate_left > 0.0f) {
        q->gate_left -= n;
        if (q->gate_left <= 0.0f) bass_note_off(&g->bass[m]);
    }
    float len = step_samples(g, q, q->step);
    while (q->clock >= len) {
        q->clock -= len;
        q->step = (uint8_t)(q->step + 1u < q->length ? q->step + 1u : 0u);
        fire_step(g, m);
        len = step_samples(g, q, q->step);
    }
}

G_INLINE int16_t to16(float x)
{
    x = g_clamp(x, -1.0f, 1.0f) * 32767.0f;
    return (int16_t)(x < 0.0f ? x - 0.5f : x + 0.5f);
}

G_AUDIO void groove_render(struct groove *g, float *lr, int16_t *usb, unsigned frames)
{
    /* Delay time is set in 16ths (0..1 maps 1..16 sixteenths). */
    float sixteenth = g->rate * 15.0f * g_rcp(g->bpm);
    unsigned dsteps = 1u + (unsigned)(g->delay_param[DELAY_TIME] * 15.0f + 0.5f);
    uint32_t dlen = (uint32_t)(sixteenth * (float)dsteps);
    if (dlen >= GROOVE_DELAY_FRAMES) dlen = GROOVE_DELAY_FRAMES - 1;
    if (dlen < 1) dlen = 1;
    const float fb = g->delay_param[DELAY_FEEDBACK] * 0.9f;
    const float dtone = 0.05f + 0.9f * g->delay_param[DELAY_TONE];

    while (frames) {
        unsigned n = frames < GROOVE_SUBBLOCK ? frames : GROOVE_SUBBLOCK;
        if (g->playing)
            for (unsigned m = 0; m < GROOVE_MACHINES; ++m) advance(g, m, (float)n);
        for (unsigned m = 0; m < GROOVE_MACHINES; ++m)
            for (unsigned i = 0; i < n; ++i) g->bus[m][0][i] = g->bus[m][1][i] = 0.0f;
        bass_render(&g->bass[0], g->bus[M_BASS1][0], n);
        bass_render(&g->bass[1], g->bus[M_BASS2][0], n);
        drum_kit_render(&g->kit[0], g->bus[M_DRUM808][0], g->bus[M_DRUM808][1], n);
        drum_kit_render(&g->kit[1], g->bus[M_DRUM909][0], g->bus[M_DRUM909][1], n);

        for (unsigned i = 0; i < n; ++i) {
            float l = 0.0f, r = 0.0f, send = 0.0f, solo_l = 0.0f, solo_r = 0.0f;
            float stem[GROOVE_MACHINES][2];
            for (unsigned m = 0; m < GROOVE_MACHINES; ++m) {
                const float *p = g->mix[m];
                const int stereo = m >= M_DRUM808;
                float xl = g->bus[m][0][i], xr = stereo ? g->bus[m][1][i] : xl;
                if (p[MIX_DRIVE] > 0.0f) {
                    float d = 1.0f + 8.0f * p[MIX_DRIVE], comp = g_rcp(1.0f + 2.0f * p[MIX_DRIVE]);
                    xl = g_tanh(xl * d) * comp;
                    xr = stereo ? g_tanh(xr * d) * comp : xl;
                }
                float gain = p[MIX_LEVEL] * p[MIX_LEVEL] * (p[MIX_MUTE] >= 0.5f ? 0.0f : 1.0f);
                xl *= gain; xr *= gain;
                stem[m][0] = xl; stem[m][1] = xr;
                /* Pan for mono machines, balance for stereo ones. */
                float pl = 1.4f * (1.0f - p[MIX_PAN]), pr = 1.4f * p[MIX_PAN];
                float ml = xl * pl, mr = xr * pr;
                if (!stereo) { ml = xl * pl; mr = xl * pr; }
                l += ml; r += mr;
                send += 0.5f * (xl + xr) * p[MIX_DELAY];
                if (g->output_select == OUT_BASS1 + m) { solo_l = ml; solo_r = mr; }
            }
            /* Ping-pong delay, 16-bit storage. */
            uint32_t rd = g->delay_pos >= dlen ? g->delay_pos - dlen : g->delay_pos + GROOVE_DELAY_FRAMES - dlen;
            float dl = g->delay_buf[0][rd] * (1.0f / 32768.0f);
            float dr = g->delay_buf[1][rd] * (1.0f / 32768.0f);
            g->delay_lp[0] += (dl - g->delay_lp[0]) * dtone;
            g->delay_lp[1] += (dr - g->delay_lp[1]) * dtone;
            float wl = g_tanh(send + g->delay_lp[1] * fb);
            float wr = g_tanh(g->delay_lp[0] * fb);
            g->delay_buf[0][g->delay_pos] = (int16_t)(wl * 32767.0f);
            g->delay_buf[1][g->delay_pos] = (int16_t)(wr * 32767.0f);
            if (++g->delay_pos >= GROOVE_DELAY_FRAMES) g->delay_pos = 0;
            l += g->delay_lp[0]; r += g->delay_lp[1];

            float ol, or_;
            if (g->output_select == OUT_MAIN) { ol = l; or_ = r; }
            else if (g->output_select == OUT_DELAY) { ol = g->delay_lp[0]; or_ = g->delay_lp[1]; }
            else { ol = solo_l; or_ = solo_r; }
            lr[0] = g_tanh(ol * g->master);
            lr[1] = g_tanh(or_ * g->master);
            if (usb) {
                usb[USB_MAIN_L] = to16(g_tanh(l * g->master));
                usb[USB_MAIN_R] = to16(g_tanh(r * g->master));
                usb[USB_BASS1] = to16(stem[M_BASS1][0]);
                usb[USB_BASS2] = to16(stem[M_BASS2][0]);
                usb[USB_808_L] = to16(stem[M_DRUM808][0]);
                usb[USB_808_R] = to16(stem[M_DRUM808][1]);
                usb[USB_909_L] = to16(stem[M_DRUM909][0]);
                usb[USB_909_R] = to16(stem[M_DRUM909][1]);
                usb[USB_FX_L] = to16(g->delay_lp[0]);
                usb[USB_FX_R] = to16(g->delay_lp[1]);
                usb += GROOVE_USB_CHANNELS;
            }
            lr += 2;
        }
        frames -= n;
    }
}

/* A starter pattern so the first play makes music. */
void groove_demo(struct groove *g)
{
    static const char bass1[16][3] = {   /* note, octave, flags */
        {0,1,1},{0,0,1},{12,1,3},{0,1,1}, {3,1,5},{5,1,1},{0,1,0},{7,1,3},
        {0,1,1},{10,0,1},{0,1,5},{12,1,3}, {0,1,1},{3,1,1},{0,1,0},{5,1,7} };
    for (unsigned s = 0; s < 16; ++s) groove_set_bass_step(g, 0, s, bass1[s][0], bass1[s][1], bass1[s][2]);
    static const char bass2[16][3] = {
        {7,1,0},{0,0,0},{7,2,3},{0,0,0}, {0,0,0},{10,1,1},{0,0,0},{12,1,5},
        {7,1,1},{0,0,0},{0,0,0},{3,2,3}, {0,0,0},{5,1,1},{7,1,1},{0,0,0} };
    for (unsigned s = 0; s < 16; ++s) groove_set_bass_step(g, 1, s, bass2[s][0], bass2[s][1], bass2[s][2]);
    for (unsigned s = 0; s < 16; s += 4) groove_set_drum_step(g, 1, 0, s, s == 0 ? 2 : 1);  /* 909 kick */
    for (unsigned s = 4; s < 16; s += 8) groove_set_drum_step(g, 1, 6, s, 1);             /* 909 clap */
    for (unsigned s = 2; s < 16; s += 4) groove_set_drum_step(g, 1, 8, s, 1);             /* 909 open hat */
    for (unsigned s = 0; s < 16; ++s) if (s % 4 != 2) groove_set_drum_step(g, 0, 8, s, s & 1 ? 1 : 2); /* 808 closed hat */
    groove_set_drum_step(g, 0, 7, 3, 1); groove_set_drum_step(g, 0, 7, 11, 1);           /* 808 cowbell */
    groove_set_drum_step(g, 0, 1, 12, 1); groove_set_drum_step(g, 0, 5, 14, 2);          /* 808 snare, rim */
    g->bass[1].param[BASS_WAVE] = 1.0f;
    g->bass[1].param[BASS_CUTOFF] = 0.25f;
    g->mix[M_BASS2][MIX_DELAY] = 0.35f;
    g->mix[M_DRUM808][MIX_DELAY] = 0.15f;
    g->mix[M_BASS2][MIX_LEVEL] = 0.6f;
    g->seq[M_DRUM808].swing = 0.3f;
    g->seq[M_BASS2].swing = 0.3f;
}
