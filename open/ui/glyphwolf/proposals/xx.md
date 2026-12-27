# SLEEVE NOTES (`xx`)

**Idea.** One bar is one flat-colour poster made by the pattern itself: kicks are half-discs on the floor, hats are teeth at the top, the 303s are ribbons that bend on slides. Solid sounds, hollow is silent: mutes, the filter's curtain and a step's chance all use that one rule. Every pattern is its own record sleeve (eight paper colours), and an effect does to the picture what it does to the sound.

**Control map**

| Hand | On LIVE | Notes |
|---|---|---|
| White keys | choose a pattern (OCT+: 17-32); first + last = chain | they write steps on STEPS and SOUND, and on LIVE while REC is on; hold = that step fills the screen |
| Black keys | five groups 3-2-3-2-1 = 909, 808, 303A, 303B, FILL | left mutes, right solos; inside a drum machine: 11 drums |
| KNOB 1-4 | filter, PUMP, 303 cutoff, 303 reso | value on a big "sticker" for 1.1 s |
| SELECT / PRESETS / ALGORITHM | crossfade or page / pattern / part | |
| hold HOME | crate of 16 spines; tempo, swing, tap | a black group first = that part only |
| hold FX | punch-ins in named families over their keys; OCT = other bank | black group aims, last black key latches |
| hold SEL | drum mutes/solos, or a piano for a 303 | tap: spectrum |
| hold ENV / SEQ / ARP / SAVE | accents / length / scenes / copy, undo | taps: hint / steps, song / writer / save |
| LFO, EDIT, GLO | mixer, channel, master / sound / settings | hold GLO + any button = help |

**Cost on the FM-1 (estimates, not compiled).** About 40 KB: screens 23, input 5, type 7-9 as 2-bit glyphs, shapes and signs 3. No bitmaps. Hollow and freeze read pixels back here; the firmware would redraw the ground per strip.
Changed pixels per frame while playing, 20 fps (mean / peak): LIVE 5.2 / 14.9 %, drum steps 3.3 / 7.9 %, 303 line 3.8 / 10.2 %, spectrum 6.9 / 21.9 %, mixer 1.2 / 4.3 %. A pattern change repaints everything once (a chain: every bar). Tape stop, scratch, pump and crush repaint most of the poster while held.

**Weak spots**
- A busy pattern is still a busy poster; exact editing belongs on STEPS.
- Low pass and beat repeat are on the first effect bank, but 14 effects need OCT+. Single signs still need one try; only families are named.
- Patterns 1 and 9 share a paper colour; the number separates them.
- The two 303s share a shape; colour and pitch separate them.
- 14 px names under knobs, some shortened (FORCE = velocity, ROLL = ratchet, NUDGE = micro-timing); RELOAD is 12 px.

**Not real in this mock-up:** undo/redo only count (yet the sticker says UNDO); knob-motion, TAKE, scenes, auto-mutate and direction are stored, not played.

**Questions for the owner**
1. Eight paper colours, or your own per pattern?
2. SELECT on LIVE: crossfader (now) or tempo?

No third-party assets.
