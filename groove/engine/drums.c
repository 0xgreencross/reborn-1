/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Drum voices written from scratch for the FM-1 groovebox. Each voice is a
 * small analogue model: sine/pitch-envelope bodies for kicks and toms,
 * tone + filtered noise for snares, six detuned squares for metal. */
#include "drums.h"
#include "dsp.h"

static const uint8_t kit808[DRUM_VOICES] = {
    KIND_KICK, KIND_SNARE, KIND_TOM, KIND_TOM, KIND_TOM, KIND_RIM, KIND_CLAP,
    KIND_COWBELL, KIND_HAT_CLOSED, KIND_HAT_OPEN, KIND_CYMBAL };
static const uint8_t kit909[DRUM_VOICES] = {
    KIND_KICK, KIND_SNARE, KIND_TOM, KIND_TOM, KIND_TOM, KIND_RIM, KIND_CLAP,
    KIND_HAT_CLOSED, KIND_HAT_OPEN, KIND_CYMBAL, KIND_RIDE };
static const char *const names808[DRUM_VOICES] = {
    "BD", "SD", "LT", "MT", "HT", "RS", "CP", "CB", "CH", "OH", "CY" };
static const char *const names909[DRUM_VOICES] = {
    "BD", "SD", "LT", "MT", "HT", "RS", "CP", "CH", "OH", "CR", "RD" };
/* Metallic oscillator ratios (relative to ~205 Hz), classic six-square cluster. */
static const float metal_hz[6] G_AUDIO_DATA = { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };

/* Stereo spread like a desk setup: kick/snare centre, toms across, metal right of centre. */
static const float default_pan[DRUM_VOICES] = {0.5f,0.5f,0.3f,0.5f,0.7f,0.45f,0.55f,0.4f,0.62f,0.65f,0.35f};

void drum_kit_init(struct drum_kit *k, unsigned model, float rate)
{
    g_zero(k, sizeof *k);
    k->rate = rate;
    k->model = (uint8_t)model;
    for (unsigned i = 0; i < DRUM_VOICES; ++i) {
        struct drum_voice *v = &k->v[i];
        v->kind = model == DRUM_KIT_909 ? kit909[i] : kit808[i];
        v->param[DRUM_LEVEL] = 0.8f;
        v->param[DRUM_TUNE] = 0.5f;
        v->param[DRUM_DECAY] = 0.5f;
        v->param[DRUM_TONE] = 0.5f;
        v->param[DRUM_PAN] = default_pan[i];
        v->seed = 0x9e3779b9u * (i + 1) + model;
    }
}

const char *drum_voice_name(const struct drum_kit *k, unsigned voice)
{
    if (voice >= DRUM_VOICES) return "";
    return k->model == DRUM_KIT_909 ? names909[voice] : names808[voice];
}

void drum_set(struct drum_kit *k, unsigned voice, unsigned param, float value)
{
    if (voice < DRUM_VOICES && param < DRUM_PARAMS)
        k->v[voice].param[param] = g_clamp(value, 0.0f, 1.0f);
}

G_AUDIO void drum_trigger(struct drum_kit *k, unsigned voice, float velocity)
{
    if (voice >= DRUM_VOICES) return;
    struct drum_voice *v = &k->v[voice];
    const float rate = k->rate;
    const int is909 = k->model == DRUM_KIT_909;
    const float tune = g_exp2((v->param[DRUM_TUNE] - 0.5f) * 2.0f);   /* +-1 octave */
    const float decay = v->param[DRUM_DECAY];
    v->vel = 0.4f + 0.6f * g_clamp(velocity, 0.0f, 1.0f);
    v->t = 0.0f;
    v->active = 1;
    v->amp = 1.0f;
    v->noise_amp = 0.0f;
    v->pitch_env = 0.0f;
    v->noise_coef = 0.0f;
    for (unsigned i = 0; i < 6; ++i) v->phase[i] = 0.0f;
    switch (v->kind) {
    case KIND_KICK:
        v->base_hz = (is909 ? 52.0f : 48.0f) * tune;
        v->pitch_env = is909 ? 4.0f : 1.6f;          /* octaves of sweep */
        v->pitch_coef = g_decay_coef(is909 ? 0.05f : 0.03f, rate);
        v->amp_coef = g_decay_coef(0.15f + (is909 ? 0.9f : 1.6f) * decay, rate);
        v->noise_amp = is909 ? 0.5f : 0.15f;          /* click */
        v->noise_coef = g_decay_coef(0.006f, rate);
        break;
    case KIND_SNARE:
        v->base_hz = (is909 ? 190.0f : 175.0f) * tune;
        v->pitch_env = is909 ? 0.6f : 0.2f;
        v->pitch_coef = g_decay_coef(0.02f, rate);
        v->amp_coef = g_decay_coef(0.08f + 0.2f * decay, rate);
        v->noise_amp = 0.4f + 0.6f * v->param[DRUM_TONE];   /* snappy */
        v->noise_coef = g_decay_coef(0.1f + 0.35f * decay, rate);
        break;
    case KIND_TOM:
        v->base_hz = (voice == 2 ? 90.0f : voice == 3 ? 130.0f : 185.0f) * tune;
        v->pitch_env = is909 ? 0.8f : 0.35f;
        v->pitch_coef = g_decay_coef(0.06f, rate);
        v->amp_coef = g_decay_coef(0.15f + 0.8f * decay, rate);
        v->noise_amp = is909 ? 0.12f : 0.0f;
        v->noise_coef = g_decay_coef(0.03f, rate);
        break;
    case KIND_RIM:
        v->base_hz = 480.0f * tune;
        v->amp_coef = g_decay_coef(0.025f + 0.04f * decay, rate);
        break;
    case KIND_CLAP:
        v->amp = 0.0f;
        v->noise_amp = 1.0f;
        v->amp_coef = g_decay_coef(0.15f + 0.5f * decay, rate);   /* tail */
        break;
    case KIND_COWBELL:
        v->base_hz = 540.0f * tune;
        v->amp_coef = g_decay_coef(0.12f + 0.5f * decay, rate);
        break;
    case KIND_HAT_CLOSED:
        v->amp_coef = g_decay_coef(0.03f + 0.12f * decay, rate);
        /* Closed hat chokes the open hat (next voice). */
        if (voice + 1 < DRUM_VOICES && k->v[voice + 1].kind == KIND_HAT_OPEN) k->v[voice + 1].active = 0;
        break;
    case KIND_HAT_OPEN:
        v->amp_coef = g_decay_coef(0.2f + 0.8f * decay, rate);
        break;
    case KIND_CYMBAL:
        v->amp_coef = g_decay_coef(0.6f + 2.4f * decay, rate);
        break;
    case KIND_RIDE:
        v->amp_coef = g_decay_coef(0.8f + 2.5f * decay, rate);
        break;
    }
}

/* Two-pole state-variable band pass; returns band, updates low. */
G_INLINE float svf_bp(float *low, float *band, float in, float f, float q)
{
    *low += f * *band;
    float high = in - *low - q * *band;
    *band += f * high;
    return *band;
}

G_AUDIO static float metal(struct drum_voice *v, float inv_rate, float tune)
{
    float s = 0.0f;
    for (unsigned i = 0; i < 6; ++i) {
        v->phase[i] += metal_hz[i] * tune * 1.7f * inv_rate;
        if (v->phase[i] >= 1.0f) v->phase[i] -= 1.0f;
        s += v->phase[i] < 0.5f ? 1.0f : -1.0f;
    }
    return s * (1.0f / 6.0f);
}

G_AUDIO void drum_kit_render(struct drum_kit *k, float *left, float *right, unsigned frames)
{
    const float rate = k->rate, inv_rate = g_rcp(rate);
    const int is909 = k->model == DRUM_KIT_909;
    for (unsigned i = 0; i < DRUM_VOICES; ++i) {
        struct drum_voice *v = &k->v[i];
        if (!v->active) continue;
        const float level = v->param[DRUM_LEVEL] * v->param[DRUM_LEVEL] * v->vel;
        const float tune = g_exp2((v->param[DRUM_TUNE] - 0.5f) * 2.0f);
        const float tone = v->param[DRUM_TONE];
        const float gl = 1.4f * (1.0f - v->param[DRUM_PAN]), gr = 1.4f * v->param[DRUM_PAN];
        for (unsigned n = 0; n < frames; ++n) {
            float y = 0.0f, noise = g_noise(&v->seed);
            switch (v->kind) {
            case KIND_KICK: case KIND_TOM: {
                float hz = v->base_hz * g_exp2(v->pitch_env);
                v->pitch_env *= v->pitch_coef;
                v->phase[0] += hz * inv_rate; if (v->phase[0] >= 1.0f) v->phase[0] -= 1.0f;
                float body = g_sin_turn(v->phase[0]) * v->amp;
                if (is909 && v->kind == KIND_KICK) body = g_tanh(body * (1.5f + 2.0f * tone)) * 0.8f;
                y = body + noise * v->noise_amp;
                v->noise_amp *= v->noise_coef;
                v->amp *= v->amp_coef;
                break; }
            case KIND_SNARE: {
                float hz = v->base_hz * g_exp2(v->pitch_env);
                v->pitch_env *= v->pitch_coef;
                v->phase[0] += hz * inv_rate; if (v->phase[0] >= 1.0f) v->phase[0] -= 1.0f;
                v->phase[1] += hz * 1.62f * inv_rate; if (v->phase[1] >= 1.0f) v->phase[1] -= 1.0f;
                float body = (g_sin_turn(v->phase[0]) + 0.5f * g_sin_turn(v->phase[1])) * v->amp * 0.6f;
                /* High-passed noise for the snares. */
                v->hp1 += (noise - v->hp1) * 0.25f;
                float n = (noise - v->hp1) * v->noise_amp;
                y = body + n * (is909 ? 0.9f : 0.6f);
                v->amp *= v->amp_coef; v->noise_amp *= v->noise_coef;
                break; }
            case KIND_RIM: {
                v->phase[0] += v->base_hz * inv_rate; if (v->phase[0] >= 1.0f) v->phase[0] -= 1.0f;
                v->phase[1] += v->base_hz * 3.4f * inv_rate; if (v->phase[1] >= 1.0f) v->phase[1] -= 1.0f;
                y = (g_sin_turn(v->phase[0]) + g_sin_turn(v->phase[1])) * v->amp * 0.6f;
                v->amp *= v->amp_coef;
                break; }
            case KIND_CLAP: {
                /* Three 10 ms bursts, then a decaying tail. */
                float t = v->t, env;
                if (t < 0.03f) { float p = t * 100.0f; p -= (float)(int)p; env = 1.0f - p; }
                else { if (v->amp == 0.0f) v->amp = 1.0f; env = v->amp; v->amp *= v->amp_coef; }
                float bp = svf_bp(&v->lp1, &v->bp1, noise, 2.0f * G_PI * (900.0f + 900.0f * tone) * tune * inv_rate, 0.6f);
                y = bp * env * 1.6f;
                break; }
            case KIND_COWBELL: {
                v->phase[0] += v->base_hz * inv_rate; if (v->phase[0] >= 1.0f) v->phase[0] -= 1.0f;
                v->phase[1] += v->base_hz * 1.48f * inv_rate; if (v->phase[1] >= 1.0f) v->phase[1] -= 1.0f;
                float s = (v->phase[0] < 0.5f ? 0.5f : -0.5f) + (v->phase[1] < 0.5f ? 0.5f : -0.5f);
                y = svf_bp(&v->lp1, &v->bp1, s, 2.0f * G_PI * 800.0f * inv_rate, 0.5f) * v->amp;
                v->amp *= v->amp_coef;
                break; }
            default: {   /* hats, cymbals, ride */
                float m = metal(v, inv_rate, tune);
                if (is909) m = 0.6f * m + 0.4f * noise;       /* brighter, grainier metal */
                float centre = v->kind == KIND_RIDE ? 5000.0f : (v->kind == KIND_CYMBAL ? 6500.0f : 9000.0f);
                centre *= 0.7f + 0.6f * tone;
                float f = g_min(2.0f * G_PI * centre * inv_rate, 1.2f);
                float bp = svf_bp(&v->lp1, &v->bp1, m, f, 0.8f);
                v->hp1 += (bp - v->hp1) * 0.2f;
                y = (bp - v->hp1) * v->amp * 1.4f;
                v->amp *= v->amp_coef;
                break; }
            }
            y *= level * 0.9f;
            left[n] += y * gl;
            right[n] += y * gr;
            v->t += inv_rate;
        }
        if (v->amp < 0.0005f && v->noise_amp < 0.0005f && v->t > 0.05f) v->active = 0;
    }
}
