/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* WebAssembly entry points for the browser simulator. Freestanding: the
 * engine needs no libc, only these two helpers the compiler may call. */
#include "groove.h"

void *memset(void *d, int c, unsigned long n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, unsigned long n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }

#define EXPORT(name) __attribute__((export_name(#name)))
static struct groove g;
static float out[2 * 128];
static int16_t usb[GROOVE_USB_CHANNELS * 128];   /* what the FM-1 sends to the DAW */
EXPORT(sim_usb) int16_t *sim_usb(void) { return usb; }

EXPORT(sim_init) float *sim_init(float rate) { groove_init(&g, rate); groove_demo(&g); return out; }
EXPORT(sim_render) void sim_render(unsigned frames) { groove_render(&g, out, usb, frames > 128 ? 128 : frames); }
EXPORT(sim_play) void sim_play(int on) { groove_play(&g, on); }
EXPORT(sim_bpm) void sim_bpm(float bpm) { groove_set_bpm(&g, bpm); }
EXPORT(sim_swing) void sim_swing(unsigned m, float s) { groove_set_swing(&g, m, s); }
EXPORT(sim_length) void sim_length(unsigned m, unsigned n) { groove_set_length(&g, m, n); }
EXPORT(sim_mix) void sim_mix(unsigned m, unsigned p, float v) { groove_set_mix(&g, m, p, v); }
EXPORT(sim_delay) void sim_delay(unsigned p, float v) { groove_set_delay(&g, p, v); }
EXPORT(sim_master) void sim_master(float v) { g.master = v; }
EXPORT(sim_output) void sim_output(unsigned o) { g.output_select = (uint8_t)o; }
EXPORT(sim_bass_param) void sim_bass_param(unsigned w, unsigned p, float v) { if (w < 2) bass_set(&g.bass[w], p, v); }
EXPORT(sim_drum_param) void sim_drum_param(unsigned k, unsigned v, unsigned p, float x) { if (k < 2) drum_set(&g.kit[k], v, p, x); }
EXPORT(sim_bass_step) void sim_bass_step(unsigned w, unsigned s, unsigned note, unsigned oct, unsigned flags) { groove_set_bass_step(&g, w, s, note, oct, flags); }
EXPORT(sim_drum_step) void sim_drum_step(unsigned k, unsigned v, unsigned s, unsigned x) { groove_set_drum_step(&g, k, v, s, x); }
EXPORT(sim_drum_hit) void sim_drum_hit(unsigned k, unsigned v) { if (k < 2) drum_trigger(&g.kit[k], v, 1.0f); }
EXPORT(sim_step) int sim_step(unsigned m) { return m < GROOVE_MACHINES ? g.current_step[m] : -1; }
/* Pattern and parameter readback so the page can show the demo state. */
EXPORT(sim_get_bass_step) unsigned sim_get_bass_step(unsigned w, unsigned s)
{ const struct bass_step *b = &g.bass_pat[w & 1][s % GROOVE_MAX_STEPS]; return b->note | b->octave << 8 | b->flags << 16; }
EXPORT(sim_get_drum_step) unsigned sim_get_drum_step(unsigned k, unsigned v, unsigned s) { return g.drum_pat[k & 1][v % DRUM_VOICES][s % GROOVE_MAX_STEPS]; }
EXPORT(sim_get_bass_param) float sim_get_bass_param(unsigned w, unsigned p) { return g.bass[w & 1].param[p % BASS_PARAMS]; }
EXPORT(sim_get_mix) float sim_get_mix(unsigned m, unsigned p) { return g.mix[m % GROOVE_MACHINES][p % MIX_PARAMS]; }
EXPORT(sim_get_swing) float sim_get_swing(unsigned m) { return g.seq[m % GROOVE_MACHINES].swing; }
EXPORT(sim_get_length) unsigned sim_get_length(unsigned m) { return g.seq[m % GROOVE_MACHINES].length; }
EXPORT(sim_get_delay) float sim_get_delay(unsigned p) { return g.delay_param[p % DELAY_PARAMS]; }
