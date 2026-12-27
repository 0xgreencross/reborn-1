/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Acid bass voice, written from scratch for the FM-1 groovebox.
 * Signal: polyBLEP saw/square -> 4-pole ladder-style low pass with
 * saturated feedback -> drive -> amp. Filter envelope decays exponentially;
 * accent adds level and a smoothed boost to the envelope ("wow"). */
#include "bass.h"
#include "dsp.h"

void bass_init(struct bass_voice *v, float rate)
{
    g_zero(v, sizeof *v);
    v->rate = rate;
    static const float defaults[BASS_PARAMS] = {0.5f, 0.35f, 0.6f, 0.5f, 0.4f, 0.6f, 0.0f, 0.2f};
    for (unsigned i = 0; i < BASS_PARAMS; ++i) v->param[i] = defaults[i];
    v->pitch = v->target_pitch = 36.0f;
}

void bass_set(struct bass_voice *v, unsigned param, float value)
{
    if (param < BASS_PARAMS) v->param[param] = g_clamp(value, 0.0f, 1.0f);
}

G_AUDIO void bass_note_on(struct bass_voice *v, int note, int accent, int slide)
{
    v->target_pitch = (float)note;
    if (!slide || !v->gate) {
        v->pitch = (float)note;
        v->env = 1.0f;                                 /* retrigger filter env */
        v->acc_level = accent ? 1.0f : 0.0f;
        if (accent) v->accent_env += 0.6f * v->param[BASS_ACCENT];
    }
    /* Glide time ~60 ms when sliding (time constant per sample). */
    v->glide = slide ? g_smooth_coef(0.06f, v->rate) : 1.0f;
    float decay = 0.2f + 2.3f * v->param[BASS_DECAY] * v->param[BASS_DECAY];
    if (accent) decay = 0.2f;                          /* accented notes decay fast */
    v->env_coef = g_decay_coef(decay, v->rate);
    v->amp_target = 1.0f + (accent ? v->param[BASS_ACCENT] : 0.0f);
    v->gate = 1;
}

G_AUDIO void bass_note_off(struct bass_voice *v)
{
    v->gate = 0;
    v->amp_target = 0.0f;
}

G_AUDIO void bass_render(struct bass_voice *v, float *out, unsigned frames)
{
    const float rate = v->rate, inv_rate = g_rcp(v->rate);
    const float tune = (v->param[BASS_TUNE] - 0.5f) * 24.0f;
    const float reso = v->param[BASS_RESO];
    const float envmod = v->param[BASS_ENVMOD];
    const float drive = 1.0f + 6.0f * v->param[BASS_DRIVE];
    const int square = v->param[BASS_WAVE] >= 0.5f;
    const float acc_coef = g_decay_coef(0.25f, rate);
    const float amp_up = g_smooth_coef(0.003f, rate);
    const float amp_down = g_smooth_coef(0.008f, rate);
    const float nyquist_guard = 0.45f * rate;
    /* Cutoff knob covers ~60 Hz..5 kHz on a log scale; env adds up to 5 octaves. */
    const float base_oct = 5.9f + 6.4f * v->param[BASS_CUTOFF];      /* log2(Hz) */

    for (unsigned n = 0; n < frames; ++n) {
        v->pitch += (v->target_pitch - v->pitch) * v->glide;
        float hz = g_note_hz(v->pitch + tune);
        float dt = hz * inv_rate, inv_dt = rate * g_rcp(hz);
        v->phase += dt; if (v->phase >= 1.0f) v->phase -= 1.0f;
        float osc;
        if (square) {
            osc = v->phase < 0.5f ? 1.0f : -1.0f;
            osc += g_blep(v->phase, dt, inv_dt);
            float p2 = v->phase + 0.5f; if (p2 >= 1.0f) p2 -= 1.0f;
            osc -= g_blep(p2, dt, inv_dt);
        } else {
            osc = 2.0f * v->phase - 1.0f;
            osc -= g_blep(v->phase, dt, inv_dt);
        }

        v->env *= v->env_coef;
        v->accent_env *= acc_coef;
        float mod = envmod * (v->env + v->acc_level * v->accent_env) * 5.0f;
        float fc = g_min(g_exp2(base_oct + mod), nyquist_guard);

        /* Ladder: improved Moog form (one-pole stages with a zero). */
        float f = fc * 2.32f * inv_rate;
        if (f > 1.0f) f = 1.0f;
        float fb = reso * 4.0f * (1.0f - 0.15f * f * f);
        float in = osc - g_tanh(v->s4) * fb;
        in *= 0.35013f * (f * f) * (f * f);
        v->s1 = in + 0.3f * v->in1 + (1.0f - f) * v->s1; v->in1 = in;
        v->s2 = v->s1 + 0.3f * v->in2 + (1.0f - f) * v->s2; v->in2 = v->s1;
        v->s3 = v->s2 + 0.3f * v->in3 + (1.0f - f) * v->s3; v->in3 = v->s2;
        v->s4 = v->s3 + 0.3f * v->in4 + (1.0f - f) * v->s4; v->in4 = v->s3;
        float y = v->s4 * (1.0f + reso * 1.5f);          /* make up resonance loss */

        y = g_tanh(y * drive) * 0.7f;
        float a = v->amp_target > v->amp ? amp_up : amp_down;
        v->amp += (v->amp_target - v->amp) * a;
        y *= v->amp;
        /* DC blocker. */
        v->hp += (y - v->hp) * 0.0015f;
        out[n] += (y - v->hp) * 0.4f;
    }
}
