# ReBorn-1 rack protocol (draft 1)

How the external display (`open/web/rack/`) talks to the FM-1 over MIDI SysEx. This extends the
Felucca editor framing that `firmware/src/app/editor.c` already answers:

    F0 7D 46 4C cmd args.. F7

Every byte after F0 is 7-bit. The firmware keeps INFO (1) and PING (25). The new commands take the numbers 40-75, which Felucca does not use, so its tools keep
working. One request gets one reply with the same `cmd`, unless the request says otherwise.

## Addressing

A sound parameter is `(target, voice, index)`, the same triple as `proj.sound.v[t][v][i]` and the
UI's `PR(R_ENG, t, v, i)`:

| target | t | voice | index |
|---|---|---|---|
| 909 | 0 | track 0-10, 11 = kit | engine.h's 909 table |
| 808 | 1 | track 0-10, 11 = kit | 808 table |
| 303 | 2 | 0 = A, 1 = B | 303 table (12 = model) |
| FX | 4 | FX_VOICE(k) | FX_INDEX(k) |
| MIX | 5 | part 0-3 | MX_* (level, rev, dly, pan, then the channel strip) |
| MASTER | 6 | 0 = master, 1 = MST_BUS | MST_* / MXB_* |

Values are 0-127, one byte, as stored. Names, ranges and units come from the device (PARAM_DESC)
so the web app never hard-codes a table that can drift from the firmware.

Steps are `(part, step)`: part 0-3 (909, 808, 303A, 303B), step 0-63.

Until BETA 6 there was a fifth part, a loop player (target 3, part 4). It is gone, but its place in the
messages stays, so that a page made for either works with both: where a message has five parts, the fifth
is 0 (its mute bit in a bar and its pattern are sent as they were saved). HELLO says how many there are.

## Commands

| cmd | name | request args | reply args |
|---|---|---|---|
| 40 | HELLO | proto version | proto version, firmware name (str), NTARGETS, NVOICES_MAX, NPARAMS_MAX, NSTEPS, NPARTS |
| 41 | PARAM_DESC | t, v, i | t, v, i, kind (1 = list), max, default, value, name (str), unit (str), then value names (str each) if it is a list; no reply if there is no such parameter |
| 42 | PARAM_GET | t, v | t, v, which of the 16 exist (3 bytes, 7 bits each), then 16 values (0 where none) |
| 43 | PARAM_SET | t, v, i, value | (no reply; the change push below confirms it) |
| 44 | DUMP | (none) | a stream of PARAM_ROW (45) replies, every non-empty row, then DUMP_END (46) |
| 47 | PATTERN_GET | part, pattern (0-31) | part, pattern, len, rate, dir, transpose, then: 303 = note, flags for each of 64 steps; drums = 11 tracks + accent, 64 steps each as 10 bytes of 7 bits, then each track's own length (11 bytes, 0 = as the part) |
| 48 | STEP_SET | part, step, then drum: track (11 = accent, every drum's), on (2 = on with an accent of its own, since BETA 14); 303: note, flags. Written to the pattern the part plays | (none; PATTERN_CHANGED follows) |
| 64 | LEN_SET | part 0-3, voice (127 = the part's own length), steps 1-64 (a drum: 0 = as the part; its part's length is the same). In the pattern the part plays | (none; PATTERN_CHANGED follows) |
| 71 | ACC_GET | part 0-1, pattern (0-31) | part, pattern, then the 11 drums' own accents, 64 steps each as 10 bytes of 7 bits. No answer from a build before BETA 14 |
| 72 | ARP_GET | part 2-3, pattern (0-31) | part, pattern, the 303's arpeggiator: 16 values (ARP_DESC says what they are), then the notes of its scale from the root up (2 x 7 bits). No answer from a build before BETA 14 |
| 73 | ARP_SET | part 2-3, which value (0-15), value. In the pattern the part plays; nothing happens when there is no lane left (MOTION FULL) | (none; PATTERN_CHANGED follows) |
| 74 | ARP_DESC | which value, from | which value, from, max, default, name (str), then the names of its values from `from` on, as many as fit: ask again from there. No names: it is a number |
| 75 | SCALE_SET | part 2-3, note (0-11, C-B) | in or out of the part's scale, as a key on the SCALE screen: a made scale is copied to the first free one of the user's 8 (none; PATTERN_CHANGED follows) |
| 65 | VEL_GET | part, pattern (0-31), voice (a drum's track; 0 for the rest) | part, pattern, voice, pattern mask (2 x 7 bits), then a velocity for each of 64 steps: 1-127, 0 = the step has none of its own (it plays at 88) |
| 66 | VEL_SET | part, voice, step, velocity (1-127, 0 = none of its own). In the pattern the part plays; nothing happens when there is no lane left (MOTION FULL) | (none; PATTERN_CHANGED follows) |
| 49 | TRANSPORT | 0 stop, 1 play, 2 rec toggle, 3 tempo (2 bytes, BPM x10) | (none; state push) |
| 50 | SELECT | view, part, page | (none) mirrors the panel's screen on the device when the user taps a unit |
| 51 | SUBSCRIBE | mask: 1 changes, 2 meters, 4 playhead, 8 screen | current state once |
| 52 | PATTERN_SEL | part (127 = all), pattern | (none; state push) |
| 53 | MUTE | part, voice (127 = whole part), on | (none; state push) |
| 55 | SOLO | part (127 = every solo off), voice (127 = whole part), on | (none; state push) |
| 54 | PERFORM | what, value. 0-31 an effect (perform.c's PF_*): 0 let go, 1 held, 2 latched; 32 which parts they hit; 33 REPEAT's length; 34 its fall; 35, 36 the two amounts; 37 the crossfader; 38 store scene 0 / 1; 39 FILL on / off; 40 QUANTISE; 41 RELOAD; 42 REC to the song on / off (playing only); 43 FILL the next bar; 127 nothing, only a sign of life. A held effect ends by itself 3 s after the last PERFORM command, when its link goes, and at the next SUBSCRIBE | (none; PERF follows) |
| 68 | SONG_GET | first bar (2 x 7 bits) | first bar (2), the song's bars (2), then up to 16 bars of 7: each part's pattern (5), mutes (bit = part), repeats - 1 |
| 69 | SONG_SET | what, bar (2 x 7 bits), value. 0-4 a part's pattern; 5 mutes; 6 repeats - 1 (a bar that doesn't exist yet is made); 7 the song is `bar` bars long; 8 a bar in before this one (its copy); 9 this bar out; 10 the song (1) or the patterns (0) play; 11 only picks the bar, where PLAY starts. Each picks its bar. A burst of them is one UNDO | (none; SONG_CHANGED follows) |

## Pushes (device to app, after SUBSCRIBE)

| cmd | name | args | when |
|---|---|---|---|
| 56 | CHANGE | t, v, i, value | a knob, p-lock edit or MIDI CC changed a stored value (at most 50 a second, newest wins) |
| 57 | STATE | playing, rec, BPM x10 (2 bytes), ppat[5], cue (127 none), song on, part mutes (5 bytes x 7 bits), drum track mutes (4 bytes x 7 bits), solos (4 bytes x 7 bits, lowest first: 0-10 the 909's tracks, 11-21 the 808's, 22, 23 the 303s, 24 unused, 25 the whole 909, 26 the whole 808), the song's bar (2 x 7 bits: the one playing; stopped, the one picked), its bars (2) | on any change |
| 58 | METERS | the main output, the five parts' places, the bus compressor's reduction (dB x 4), then, only while a computer records, the 10 USB channels. Levels are 0-119, 0.75 dB a step, 119 full scale | 20 a second |
| 67 | PERF | effects on (5 x 7 bits), latched (5 x 7), target, REPEAT length, fall, the two amounts, the crossfader, the last effect, then bits: scene A stored, B stored, FILL, QUANTISE, REC to the song | on any change (mask bit 1) |
| 70 | SONG_CHANGED | (none) | the song changed: read it again (mask bit 1) |
| 59 | PLAYHEAD | step per part (5 bytes), then for the 909 and the 808 the steps since the pattern started (3 x 7 bits each, lowest first): a drum with its own length L is on step count mod L | each step |
| 60 | PATTERN_CHANGED | part, pattern | a part's steps changed (panel, recording, the app): the app re-reads it (checked every 20 ms) |
| 61 | STATS (a request, no args; its reply:) | load %, peak % since the last ask, dropouts (2 bytes), overload guard on, its count (2 bytes), cores, Bluetooth (0 off, 1 starts when silent, 2 failed, 3 on, 4 connected), its Bluetooth name | asked |
| 62 | PANEL (a request) | what, n: a button (0 FX, 1 SEL, 2 ENV, 3 LFO, 4 EDIT, 5 GLO, 6 HOME, 7 SAVE, 8 ARP, 9 SEQ, 10 PLAY, 11 REC, 12 OCT-, 13 OCT+) or a key (32 + 0-26) held for n x 20 ms and let go by itself, two at a time at most; a knob (64 SELECT, 65 ALGO, 66 PRESETS, 67-70 the four) turned n - 64; 127 with 82: a clean restart, only while stopped, nothing saved; a second core given up may start again; 126 with 0: Bluetooth with long packets (data length extension) till the restart, 1 without them, as it starts | (no reply): as the panel itself, for tests |
| 63 | CRASH (a request) | first word (0 without); the reply: how many words there are, then up to 16 from there, each as 5 x 7 bits, lowest first: the reset's cause, sectors erased, the longest timer and audio interrupts since the last ask (24 MHz ticks), then `bbox_t` as the last hang left it (firmware/src/x0x.c; its first word 0: none), then 10 words on the radio, the two stacks' deepest (interrupts low, main loop high half) and power, 2 on the USB recording (packets short of frames | frames dropped << 16, frames without a packet | host gone quiet << 16) (`plat_bbox`, firmware/src/app/plat_fm1.c), then the last crash's record (`fm1_crash_t`, only after one), and always last 5 on the Bluetooth link (connection events, packets received, damaged ones \| repeated ones << 16, clock, Start and Stop messages, the interval in 1.25 ms \| how far the request for a quicker one got << 16: 1 asked, 2 refused and asked again, 3 answered) | asked |

Requests of up to 11 bytes (cmd and args) are queued on the device, 16 deep: they may be sent back to back.

## Budget

The handler reuses `ed_out[288]` and the existing parser: no new RAM buffers. Pushes are rate-limited in
the UI task, never sent from the audio interrupt. METERS reads what is there already: `eng_scope`, `eng_peak`, the bus
compressor's own meter and the USB stream's ring.

## Status

Built, but for SELECT: `firmware/src/app/rackproto.c` (shared by the firmware and the simulator), tested by
`tests/scenarios/rackproto.x0x` and, with random requests, `tests/run_stress.sh`; the web app binds every control by name.
A page asks SONG_GET when it connects: no answer means an older build, without PERFORM, the song or the levels. The
page's cables need no command: each stands for a send (`ROUTES` in rack.js).

Tests: `web/rack/test_link.cjs` (USB) and `test_bt.cjs` (Bluetooth) against recorded replies; over Bluetooth against the
firmware itself in the simulator, `test_sim.cjs` (every control) and `test_random.cjs SEED ROUNDS` (a restless hand on the page
and one on the FM-1, then both must agree on everything). The page is online at https://reborn.greencross.art/control/, put there by `site/build.sh`.

## Over Bluetooth

Bluetooth MIDI (service `03b80e5a-ede8-4b33-a751-6ce34ec4c700`) carries the same frames. A request goes in one
packet: header, timestamp, F0 .. , timestamp, F7. A long reply spans several, each with its own header. A reply
goes to the link that asked; pushes go to every link that sent SUBSCRIBE, and a lost link drops its own. The FM-1
queues 16 requests, so the web app keeps at most 6 on their way (`web/rack/test_bt.cjs`).

The page connects in one of two ways: Web Bluetooth (its Bluetooth button; Chrome and Edge, and iOS browser apps
that add it), or Web MIDI, where the computer already has the FM-1 as a Bluetooth MIDI port. Both need the page
to come from https or localhost.
