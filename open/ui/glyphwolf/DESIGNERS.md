# To the four designers

Read BRIEF.md, core/API.md, core/model.js, core/px.js, then research/synths.md, research/graphics.md (rb: research/rebirth.md and its images). You own proposals/<id>.js and .md
and out/<id>/. Work alone; the other three are being designed at the same time. Aim: the owner opens the page, plays the drawn FM-1, and says "nobody has this".

How to work
1. Decide ONE strong idea that carries every screen: the same picture language for beat, bass line, mixer, effects, song, settings. Write it in 3 sentences at the top of your notes.
2. Decide the control map: HOME-level = play live. Prefer "held button = temporary layer drawn on the screen, let go = back". The layer picture must follow the FM-1's
   own geometry (16 white keys in a row, 11 black ones above their gaps, 12 buttons 2 x 6, four knobs in a row, left to right), so the eye maps it to the hand.
   KNOB 1-4 always read left to right. Turning a knob never changes the screen, but its value shows HUGE for about a second.
3. Draw the numerals and letters first (your own design; the zero solved as in research/graphics.md section 3).
4. Build, render with shot.js, LOOK (3x and the true-size 1x), fix. Do at least four rounds. Judge as a hostile art director: is it big? is it calm? would a stranger know what a key does?
   is any text cut, touching or overlapping? are margins equal? do figures stay on grid? does anything look like a default?
5. Everything must be live: knobs move the picture they belong to, steps toggle, the beat animates it, mutes and filters visibly change the picture.

Screens you must have (names are yours): LIVE home (all four parts, playing) | a drum machine's beat with a chosen drum, 11 drums reachable | a 303 line with pitch, slide, accent, length |
sound of a drum | sound of a 303 | a held step (velocity, note or length, condition, ratchet, micro-timing) | patterns (32, chain, copy) | mixer (4 channels, meters; channel strip with EQ, comp, inserts) |
effects (reverb, delay, slots C and D) | master + bus compressor | punch-ins (both banks) + scenes + crossfader | big spectrum with the live controls still at hand | song | TB-3PO line writer |
settings list | yes/no question | the "what is this button" help while a button is held | the big value readout.
Less-used parameters may live in one generic, beautiful "all the rest" list screen, as long as they are reachable.

Tour: 7-9 stops, among them these six so the owner can compare: mute the 303A; write a clap on a step; sweep the master filter; put delay on the 303A; hold a beat repeat; change a 303 note's pitch
and slide. The tour starts from power-on state. Write it also as a shot.js script out/<id>/tour.txt with shots, plus out/<id>/all.txt that shows EVERY screen.
Name your proposal with one evocative word or two (not a synth cliche).

Code is judged by results, but keep it tidy and under ~900 lines. No external files. Notes (.md, under 500 words): the idea; control map table; what it costs on the FM-1 (estimate KB: code, glyphs, sprites; measured
changed pixels per frame while playing, LIVE and the beat screens); weak spots, honestly; anything you could not fit, as a question for the owner. Never silently drop a feature.
Final message to the lead: 12 lines at most: name, idea, the best three screens, measured numbers, weak spots, open questions.

# Round 2 (all four)
- Punch-ins: 29 is right (13 + 16; the "32" counts three empty keys). Drop that question from your notes.
- Core: `S.gr` now moves on each 909 kick (it was broken at 50 ms frames). Use it if you worked round it.
- The held FX layer fails principle 2 (nothing to memorise): small or cryptic signs whose name comes only after pressing. Sort the keys into families that sit together
  (time: repeat, stop, reverse, freeze ...; filter; kill; echo/reverb; dirt; build/drop) and NAME THE FAMILIES in 14 px or larger over their keys, with signs of 20 px or more (stagger them in two tiers if the
  key pitch is too narrow). A stranger must find "beat repeat" and "low pass" without pressing.
- Add `specimen(g, S)` to your module: paints one 240 x 240 type specimen of your own numerals: a huge 0 beside a huge 8, and a line "0 8 6 3 B 5 S 1 I". Render and look: 0 and 8 must differ in outline.
- Add `best: ['key', ...]` no longer needed; instead `stills`: 4 entries [caption, shot.js script from power-on] for your four finest screens besides LIVE.
- Use your own temp dir (/tmp/<id>/), not shared names.
- Re-run all.txt, tour, fuzz (your own), and update notes. Final message: 6 lines.
