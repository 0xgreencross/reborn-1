/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Acid bass line voice: one oscillator, resonant 4-pole filter, accent, slide. */
#ifndef GROOVE_BASS_H
#define GROOVE_BASS_H
#include <stdint.h>

enum bass_param {
    BASS_TUNE, BASS_CUTOFF, BASS_RESO, BASS_ENVMOD, BASS_DECAY, BASS_ACCENT,
    BASS_WAVE, BASS_DRIVE, BASS_PARAMS
};

struct bass_voice {
    float rate, param[BASS_PARAMS];      /* params are 0..1 */
    float phase, pitch, target_pitch, glide;
    float env, env_coef, accent_env, amp, amp_target;
    float acc_level;                     /* accent of the current note */
    float s1, s2, s3, s4, in1, in2, in3, in4;
    float hp;                            /* DC blocker state */
    uint8_t gate;
};

void bass_init(struct bass_voice *v, float rate);
void bass_set(struct bass_voice *v, unsigned param, float value);
/* Start a note. slide: glide from the current pitch without retriggering. */
void bass_note_on(struct bass_voice *v, int note, int accent, int slide);
void bass_note_off(struct bass_voice *v);
/* Adds mono output into out[0..frames). */
void bass_render(struct bass_voice *v, float *out, unsigned frames);
#endif
