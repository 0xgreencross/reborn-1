# WALNUT & WIRE (`rb`)

**Idea.** The camera stands close to a 1990s studio rack, so every screen is one real faceplate at 1.5-3 times life size between wooden cheeks. The front is for playing, in the original's materials. The rear is for routing: each send is a cable as thick as its amount.

**One geometry.** The screen's 224 px between the cheeks are 16 columns of 14 px, one per white key. Black keys sit above their true gaps. A wide button on screen covers four white keys, and any of the four presses it.

**One rule.** Tap a button = go there. Hold it = look, let go = back. Tap it again = its next screen. Keep it down without playing = help.

| Control | Meaning |
|---|---|
| HOME | LIVE, spectrum, song. Held: patterns |
| FX | punch-ins, then WIRES, reverb, delay, slots C and D |
| SEL / ENV / LFO | mutes, scenes / sound / mixer, channel, master |
| EDIT / GLO / SAVE | edit pattern / setup / save (held: copy pattern) |
| ARP / SEQ | 303 line writer / steps |
| OCT- OCT+ | page: next 16 steps, next four knobs, patterns 17-32 |
| SELECT / PRESETS / ALGORITHM | swing / pattern / part, on every screen |
| LIVE white | patterns |
| LIVE black | 1-4 mute, 5 fill, 6-9 solo, 10 tap, 11 quantise |
| LIVE knobs | filter, pump, scene A-B, tempo |

**Cost.** Changed pixels per frame while playing: LIVE 1.3 % (peak 3.6), 808 1.5, 909 1.2, 303 line 1.8, spectrum 4.3 (peak 13.7), mixer 0.7, wires 1.5. A knob readout repaints the 40 px header on LIVE, half the screen elsewhere. Pressing a punch-in opens its picture over the other row of keys. Glyphs measured 11 KB at 2 bits a pixel (all sizes). Code is an estimate: 28-34 KB compiled. Total about 36-45 KB. No bitmaps, no third-party assets; the reference captures were only measured.

**Weak spots**
- Punch-ins: families are named (FILTER, KILL, ECHO ...) with 22 px signs, but which sign is which inside a family still takes a try. Shuffle and swing kill sit on OCT- / OCT+ with a sign only.
- MUTES, SONG, PATTERNS: over seven texts.
- Long knob names are squeezed to 12 px.
- On a drum's step screen the black keys pick drums, so part mutes need SEL.
- Drawing time is not measured on the FM-1.

**Not fully working:** undo in EDIT only counts (the model has no history); auto-mutate is a value only; knob motion loops over 16 steps. RELOAD goes back to the last SAVE; REC MOVES keeps patterns and mutes per bar, not knob moves.

**Question for the owner**
1. Rack order is 303A, 303B, 808, 909, top to bottom and left to right on the keys. Keep it, or 909 first?
