/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X audio engine: the four parts, the mixer, the send FX and the master, driven by
 * the sequencer. engine_render() runs in the audio ISR; everything else is called
 * from the main loop and reaches the ISR only through the command queue, so the
 * engines' state is only ever touched by one context.
 *
 * Parameters are addressed as (target, voice, index) -> pot value, the same triple
 * the UI pages, the project file and the command queue use:
 *   T_909 / T_808   voice = track 0..10, or DR_KIT / D8_KIT (= 11) for the kit
 *   T_303           voice = 0 / 1 (303 A / B)
 *   T_FINE          no pots: the tenths beside the dB values (engine_fine), in voices 5..11 the knobs of effects that
 *                   are switched off (ui.c model_knobs), and cells left free (the break player's,
 *                   until BETA 6; the target stays so that every other one keeps its number in a saved project)
 *   T_FX            fxbus.h params (reverb, delay, master drive / comp), 16 a voice: param k is voice
 *                   k / 16, index k % 16 (voice 0: the first 16; voice 1: TAPE, and those added since);
 *                   voices 2, 3: send slots C, D; 4..7: the return strips A..D; 8: Bus B
 *   T_MIX           voice = part 0..3: Level, Rev send, Dly send (drums: on top of the per-voice sends);
 *                   voices 5..8: each part's insert slots, voice 10: the mix bus's, 11: Bus B's (MIX_INS_V);
 *                   4 and 9 are free, as T_FINE
 *   T_MST           voice 0: master filter + limiter
 */
#pragma once
#include <stdint.h>
#include "../dsp/x0x_param.h"
#include "../seq/sequencer.h"
#include "../seq/motion.h"

enum { T_909, T_808, T_303, T_FINE, T_FX, T_MIX, T_MST, NTARGETS };
/* T_303's parameters: bass303.h's, then the model (engine.c): RB-1 (ReBirth's 303) or X0X */
#define BASS_MODEL 12
enum { BASS_RB, BASS_X0X };
#define T_PROB NTARGETS                /* a lane's pseudo-target: a step's chance, 5..100 % (not in sound_t);
                                        * voice = part << 4 | drum track (0 on the 303s) */
#define T_MICRO (NTARGETS + 1)         /* a lane's pseudo-target: a step's micro-timing, 128 + 48ths of a step
                                        * (104..152), same voice as T_PROB */
#define T_RTRG (NTARGETS + 2)          /* a step's ratchet (sequencer.h RT_*), same voice as T_PROB */
#define MICRO_ZERO 128
enum { PART_909, PART_808, PART_303A, PART_303B, NPARTS };
/* T_MIX, per part: level, reverb send, delay send, pan (64 = centre) */
enum { MX_LEVEL, MX_REV, MX_DLY, MX_PAN,       /* X0X's four */
       MX_DRIVE, MX_HPF, MX_LF, MX_LF_BELL, MX_MF, MX_HF, MX_HF_BELL, MX_COMP,   /* the channel strip (mixer.h) */
       MX_MUTE, MX_SND_C, MX_SND_D,   /* sends C and D (A, B: X0X's REV and DLY) */
       MX_BUSB,                       /* the send to Bus B, post-fader */
       MX_NPARAMS };
#define FX_SLOT_V 2                    /* T_FX's voices 2 and 3: send slots C and D (fxslot.h FXS_*) */
#define NSLOTS 2
#define MIX_SLOTS 5                    /* the parts T_MIX has room for, as saved: one more than there are */
#define MIX_INS_V MIX_SLOTS            /* T_MIX's voices 5..8: each part's two insert slots (fxins.h FXI_*): */
#define MIX_BUSINS_V (2 * MIX_SLOTS)   /* insert 1 at params 0..5, insert 2 at 6..11; voice 10: the mix bus's */
#define MIX_BUSB_INS_V (2 * MIX_SLOTS + 1) /* T_MIX's voice 11: Bus B's two insert slots (as the mix bus's) */
#define NINS 2                         /* insert slots per strip */
/* T_FX's voices 4..7: the return strips of FX A (reverb), B (delay), C, D: mixer.h's strip pots
 * (MXS_*), then the sends to the other effects and Bus B. Voice 8: Bus B's strip (MXS_*). The returns
 * run C, D, B, A, and one sends only to those after it (delay into reverb; never a loop). */
#define FX_RET_V 4
#define NRET 4
enum { RET_A, RET_B, RET_C, RET_D };
enum { RT_SND_A = 11, RT_SND_B, RT_SND_C, RT_SND_D, RT_BUSB, RT_NPARAMS };   /* (0..10: MXS_*) */
#define FX_BUSB_V 8
int engine_ret_sends_to(int from, int to);      /* 1: return `from` may send to FX `to` (RET_*) */
int engine_ins_has_mem(int strip, int k);   /* 1: that insert has its effects memory (CHORUS, FLANGE) */
#define MST_BUS 1                      /* T_MST's voice 1: the mix-bus compressor (mixer.h MXB_*) */
#define NVOICES_MAX 12                 /* a drum machine: 11 tracks + the kit */
#define NPARAMS_MAX 16                 /* params per (target, voice) */
#define FX_VOICE(k) ((k) / NPARAMS_MAX)   /* T_FX's voice and index of fxbus.h's parameter k */
#define FX_INDEX(k) ((k) % NPARAMS_MAX)

/* the sound of a project: every pot of every engine, mirrored here by the main loop */
typedef struct {
    uint8_t v[NTARGETS][NVOICES_MAX][NPARAMS_MAX];
} sound_t;

extern seq_t seq;                      /* the sequencer (its pattern pointer is the project's) */
/* render stages (the PERF screen): 909, 808, 303 A, 303 B, FX, MASTER, SEQ */
enum { PR_909, PR_808, PR_303A, PR_303B, PR_FX, PR_MST, PR_SEQ, ENG_PROF_N };
extern volatile uint32_t eng_prof[ENG_PROF_N], eng_prof_frames;
void engine_motion_enable(int on);                          /* off: lanes do not play (the PERF test) */
void engine_motion_reset(void);                             /* lanes replaced (undo): knobs to their own values */
/* overload guard (engine.c): the platform reports each block's load after rendering it */
void engine_load(uint32_t pct, uint32_t frames);           /* ISR, after engine_render */
uint32_t engine_load_pct(void);
void engine_guard_enable(int on);                           /* off: full quality always (the PERF test) */
int engine_guard_active(void);
int engine_guard_thin(void);           /* 0..7: how far the drums' tails give way to it */
float engine_fx_dl_wb(void);                                /* ping-pong: an echo's share on the other side */
int engine_fx_dl_ping(void);                                /* ping-pong on (PING WIDTH above 0) */
extern volatile uint32_t eng_guard_count;                   /* times it engaged (PERF screen) */
#define T_DLEN (NTARGETS + 3)          /* a drum machine's pattern: voice = kit << 4; val[drum] = its own length (1-64),
                                        * MOT_NONE = its part's. One lane holds them, so they are saved, copied,
                                        * undone and cleared with the pattern's locks */
#define T_VEL (NTARGETS + 4)           /* a step's velocity (1-127; none: the plain one), same voice as T_PROB */
#define T_DACC (NTARGETS + 5)          /* a drum machine's steps: which drums are accented on their own (the pattern's
                                        * accent row is every drum's). Voice = kit << 4 | d / DACC_N; bit d % DACC_N of a
                                        * step's value is drum d (7 to a lane: a value is never MOT_NONE) */
#define DACC_N 7
#define T_ARP (NTARGETS + 6)           /* a 303's arpeggiator: voice = part << 4; val[0..15] = its settings (seq/arp.h A_*),
                                        * MOT_NONE = the default */
extern volatile uint8_t eng_step[NTRACKS];   /* playheads for the UI */
int engine_master_pot(int i);                /* a pot of the master as it plays now: the knob's, a scene's, an effect's */
int engine_drum_len(int kit, int v);         /* the drum's own length in the pattern its machine plays, 0 = the part's */
int engine_drum_step(int kit, int v);        /* the step it is on */
extern volatile uint16_t eng_peak[NPARTS];   /* part meters, Q15, decaying (UI) */
extern volatile uint8_t eng_hit[NKIT][NDRUM]; /* each drum track's last hit, 255 = full velocity (the UI lets it fall) */
#define SCOPE_N 256u
extern int16_t eng_scope[SCOPE_N];     /* the last output samples, for the screen */
extern volatile uint32_t eng_scope_w;
#define EH_N 8192u
extern int16_t *volatile eng_hist;     /* the main output's last EH_N samples, (L + R) / 2, kept while this is set */
extern volatile uint32_t eng_hist_w;   /* (the spectrum screen's: app/spectrum.c) */

void engine_init(pattern_t *patterns, song_t *song, lane_t *lanes, const sound_t *base);
void engine_render(int32_t *out_lr, uint32_t n);   /* ISR: n stereo frames, 24-bit in int32 */

/* parameter descriptors (UI) */
int engine_nvoices(int target);
int engine_nparams(int target, int voice);
const x0x_param_t *engine_param(int target, int voice, int i);
const char *engine_voice_name(int target, int voice);

/* main loop -> ISR */
void engine_set(int target, int voice, int i, int value);   /* queued; the sound_t mirror is the caller's */
/* What is shown in dB moves by 0.1: tenths beside its pot (dsp/db10.h), kept in T_FINE's cells, so
 * a project's size and older projects (0 there) stay as they were. */
int engine_db10(int t, int v, int i, int pot, int *db10);   /* 1: a dB value; its tenths at that pot (DB10_OFF: off) */
int engine_fine(const sound_t *s, int t, int v, int i);     /* the tenths beside it, 0 if none */
void engine_fine_put(sound_t *s, int t, int v, int i, int fine);
#define FINE_MAX 15                                         /* (the engine's command has 5 bits for them) */
int engine_fine_of(int v, int i, int *t, int *fv, int *fi);  /* the value whose tenths T_FINE's cell v, i holds; 0: none */
int engine_snd(const sound_t *s, int t, int v, int i);      /* pot and tenths, as engine_set takes them */
void engine_put(const sound_t *s, int t, int v, int i);     /* that pot at s's value, and what a master macro sets */
void engine_out_loud(int on);          /* 1: the output at the codec's full scale (6 dB hotter than Felucca's) */
void engine_out_flip(int on);          /* 1: the right side upside down, after the USB tap (OUT PHASE) */
void engine_usb_full(int on);          /* 1: engine_render at full level, engine_volume the MASTER knob after */
void engine_volume(int32_t *out_lr, uint32_t n);   /* ISR, after engine_render (and the USB tap) */
/* saving without a gap in the sound (ui.c save_clear) */
#define HUSH_FRAMES 2048u                                   /* faded out and played out: both DMA halves silent, twice */
uint32_t engine_quiet_ms(void);                             /* how long nothing has been heard */
void engine_hush(int on);                                   /* 1: fade out and stay silent, 0: fade back in */
int engine_hushed(void);                                    /* faded out, and the output buffer has played out */
void engine_stop_ring(int on);                              /* STOP ECHOES: 1 they ring on after a stop, 0 fade out */
extern volatile uint32_t eng_notes_in;                      /* MIDI notes that came in, counted */
void engine_apply_sound(const sound_t *s);                  /* queue every value (load, init) */
void engine_sound_defaults(sound_t *s);                     /* each engine's power-on values */
void engine_sound_driven(sound_t *s);                      /* the same with its effects on (PERFORMANCE) */
void engine_sound_centre_drum_pans(sound_t *s);             /* every drum voice's PAN to centre */
void engine_sound_rebirth_drums(sound_t *s);                /* a sound from before snd_rev 12 */
void engine_sound_reverb_cut(sound_t *s);                   /* and before 13 */
int engine_is_attack(int t, int v, int i);                  /* a drum's ATTACK (turned round at snd_rev 14) */
void engine_sound_attack(sound_t *s);                       /* and before 14 */
/* where a 303's filter stands now, and where its envelope takes it on a plain note: 0 .. 1023 for 80 Hz .. 18 kHz, an
 * octave always as wide (the screen). env: the envelope now, 0 .. 1 */
void engine_303_filter(int b, float *env, int *now, int *peak);
void engine_drum(int kit, int voice, float vel);            /* play now (keys) */
void engine_bass_on(int part, int note, int accent, int slide);   /* accent: STEP_ON (sequencer.h) */
void engine_bass_off(int part);
/* keys played on a 303: its arpeggiator's when ARP is KEYS or STEPS (engine_arp_keys), else the voice's */
void engine_key_on(int b, int note, int acc, int legato);
void engine_key_off(int b, int note);
int engine_arp_keys(int b);
enum { EA_UP, EA_DOWN, EA_HOLD, EA_OCT, EA_CLEAR };         /* to the arpeggiator itself, whatever ARP says: a key; HOLD (note: */
void engine_arp(int b, int op, int note, int acc);          /* on); the notes held moved by note - 64; all let go */
void engine_arp_bypass(int on);                             /* 1: MIDI's notes and engine_key_on's go past it (step recording) */
void engine_midi_let_go(int part);                          /* the notes MIDI holds on it end */
/* motion (seq/motion.h): lanes play into the engine, never into the sound_t mirror */
int engine_motion_part(int target, int voice);              /* the part a parameter's lane follows */
int engine_motion_value(int lane);                          /* what the lane plays now, -1 none */
void engine_motion_notes(int on);                          /* only the steps asked for, no line between them */
void engine_click(int hi);                                 /* a count-in's click, on the main output */
int engine_note_phase(void);                               /* how far into its step (0-47) the note taken last came */
void engine_motion_rec(int lane);                           /* record a pass from the next step */
int engine_motion_wrote(void);                              /* 1: steps were recorded since the last call (main loop) */
void engine_motion_hold(int lane);                          /* the knob wins for a pass */
float engine_bus_gr_db(void);                               /* bus compressor's */
uint32_t engine_sound_restarts(void);                       /* times the sound had to start anew (engine.c, the guard) */
float engine_gr_db(void);                                   /* master compressor gain reduction (UI meter) */
void engine_master_format(int i, char *buf);                /* a master pot in its unit */
/* MIDI CC (the fixed map: docs/MANUAL.md section 16). A role is a part (PART_*), its CCs on its own channel,
 * or CC_ROLE_MIX: the mixer, the FX and the master, on MIX MIDI CH */
enum { CC_OUT_OFF, CC_OUT_KNOBS, CC_OUT_ALL };
#define CC_ROLE_MIX NPARTS
void engine_cc_config(int mode, int mix_ch);               /* CC OUT; MIX MIDI CH 0-15, SEQ_CH_OFF = none */
int engine_cc_chan(int role);                               /* the role's channel 0-15, SEQ_CH_OFF = none */
int engine_cc_param(int role, int cc, int *t, int *v, int *i);   /* what the CC sets: 1, its pot; 0 nothing */
int engine_cc_of(int t, int v, int i, int *role);           /* the CC a pot sends (never an alias), -1 none */
int engine_cc_send(int t, int v, int i, int val);           /* main loop: the pot's CC out (CC OUT on, room
                                                             * left for the notes): packets sent */
int engine_cc_take(uint32_t *pkt);                          /* main loop: a CC that came in (USB-MIDI), 0 none */
int engine_note_take(uint32_t *n);                          /* main loop: a note that came in for a drum machine or a
                                                             * 303 (NI_*), 0 none */
#define NI_PART(n) ((int)((n) & 7u))                        /* PART_909 .. PART_303B */
#define NI_NOTE(n) ((int)((n) >> 3 & 127u))                 /* a 303: the note; a drum machine: its track */
#define NI_VEL(n) ((int)((n) >> 10 & 127u))
#define NI_STEP(n) ((int)((n) >> 17 & 63u))                 /* when it came in: the part's step and its pattern */
#define NI_PAT(n) ((int)((n) >> 23 & 31u))
#define NI_PLAYING(n) ((int)((n) >> 28 & 1u))
#define NI_LEGATO(n) ((int)((n) >> 29 & 1u))                /* a 303: played over a note MIDI still held */
#define NI_ARP (1u << 30)                                   /* a 303: a note its arpeggiator made of the keys held */
#define MIDI_ACCENT 100                                     /* a note in this hard or harder: an accent */
int engine_midi_held(int b);                                /* the note MIDI (or the arpeggio) holds on 303 b, + 1; 0 none */
int engine_cc_echo(uint32_t pkt);                           /* 1: a CC the lanes just sent (ALL), come back */
/* trig conditions and performance (ReBorn-1) */
extern volatile uint8_t eng_fill;                           /* FILL on: the FILL / NOT FILL conditions */
extern volatile uint8_t eng_scene_x;                        /* the scene crossfader 0 (A) .. 127 (B) */
void engine_trig_rearm(void);                               /* every ONE-SHOT step armed again */
void engine_dice(int part, int hold);                       /* DICE HOLD: chances keep one roll (a new one) */
int engine_dice_held(int part);
void engine_fill_next_bar(void);                            /* FILL for the next whole bar */
int engine_fill_bar(void);                                  /* 1: that bar is playing */
int engine_bar_wrapped(void);                               /* main loop: 1 once after each bar start */
void engine_perf_drop(int on);                              /* DROP: all but the kick out; back at a bar */
void engine_perf_gate(uint32_t parts, int amt);             /* GATE: 16th chop on these parts (0: off) */
void engine_perf_crush(uint32_t parts, int amt);            /* CRUSH: bits and rate down on these parts */
void engine_perf_octave(uint32_t parts);                    /* OCTAVE UP on these parts */
void engine_perf_build(int on);                             /* BUILD: snare roll and rising filter */
void engine_perf_now(void);                                 /* DROP and BUILD, let go: not at the bar, now */
void engine_perf_unmute(int now);                           /* every mute and solo off: now, or as the next bar starts */
int engine_unmuting(void);                                  /* 1: it is still to come */
void engine_perf_clear(void);                               /* DROP and BUILD over at once (RELOAD) */
enum { PA_OFF, PA_TAPESTOP, PA_REVERSE, PA_FREEZE, PA_SCRATCH };
void engine_perf_audio(int mode, int amt);                  /* main mix audio FX (borrows the delay line) */
