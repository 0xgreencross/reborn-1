/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Analogue-model drum machines: an 808-style kit and a 909-style kit. */
#ifndef GROOVE_DRUMS_H
#define GROOVE_DRUMS_H
#include <stdint.h>

enum drum_kind { KIND_KICK, KIND_SNARE, KIND_TOM, KIND_RIM, KIND_CLAP, KIND_COWBELL,
                 KIND_HAT_CLOSED, KIND_HAT_OPEN, KIND_CYMBAL, KIND_RIDE };
enum drum_param { DRUM_LEVEL, DRUM_TUNE, DRUM_DECAY, DRUM_TONE, DRUM_PAN, DRUM_PARAMS };
enum { DRUM_KIT_808, DRUM_KIT_909 };
#define DRUM_VOICES 11

struct drum_voice {
    uint8_t kind, active;
    float param[DRUM_PARAMS];
    float base_hz, phase[6], pitch_env, amp, amp_coef, noise_amp, noise_coef;
    float pitch_coef, vel, t;            /* t: seconds since trigger */
    float bp1, bp2, hp1, lp1;            /* filter states */
    uint32_t seed;
};

struct drum_kit {
    float rate;
    uint8_t model;                       /* DRUM_KIT_808 / DRUM_KIT_909 */
    struct drum_voice v[DRUM_VOICES];
};

void drum_kit_init(struct drum_kit *k, unsigned model, float rate);
const char *drum_voice_name(const struct drum_kit *k, unsigned voice);
void drum_set(struct drum_kit *k, unsigned voice, unsigned param, float value);
void drum_trigger(struct drum_kit *k, unsigned voice, float velocity);
/* Adds each voice, panned, into left/right[0..frames). */
void drum_kit_render(struct drum_kit *k, float *left, float *right, unsigned frames);
#endif
