# Writing a proposal

`proposals/<id>.js`, one ES module, importing only `../core/px.js` and `../core/model.js`:

    export default {
      id: 'm1', name: 'ITS NAME', line: 'one plain sentence that says what it is',
      init(S) { return { /* your own state: which screen, easing values */ }; },
      frame(g, S, ui, dt) { /* paint the 240 x 240 screen g; dt = ms since the last frame. Repaint all of it: shot.js counts what really changed */ },
      key(kind, i, down, S, ui) { /* kind 'w' or 'b', i from 0 */ },
      btn(name, down, S, ui) { /* a name from BUTTONS in model.js; S.held.btn / .w / .b are Sets of what is down now */ },
      turn(enc, d, S, ui) { /* enc from ENCS, d = +1 / -1 a click */ },
      lights(S, ui) { return { w: [16 values], b: [11 values], btn: { PLAY: 1, ... } }; },   // 0 off, 0.4 dim, 1 on, 2 blinking
      relabel: { FX: 'EFFECTS', LFO: 'MIX', ... },       // what each button and encoder means in this proposal (all 14 + SELECT PRESETS ALGO K1-K4), 1-2 words
      coverage: [ ['switch pattern', 'hold HOME + white key'], ... ],     // EVERY feature in the brief, with its gesture
      tour: [ { title: 'Mute the 303', say: 'one or two plain sentences', do: 'play\nwait 800\nkey b2\nwait 600' }, ... ],  // 6-9 stops, in shot.js's script language; each continues from the one before
    };

- `S` (model.js) is the groovebox: `S.P[id]` parameters, `S.turn(id, d)`, `S.fmt(id)` text, `S.norm(id)` 0..1; `S.toggleStep`, `S.queue`, `S.mute`, `S.solo`, `S.dmute`,
  `S.heard(part)`, `S.cur(part)`, `S.hit` (what sounded this frame), `S.level`, `S.dlev`, `S.spec`, `S.count` (float steps since PLAY). `S.play()` on PLAY and `S.rec` on REC are yours to call.
  Punch-ins: put names in `S.fx.held` / `S.fx.latched`; draw what they do (sound isn't there).
  You change the model only through its fields and methods. Every knob and key you name must work: no painted-on screens.
- 0-based inside, 1-based on screen (pattern 1, step 1).
- `node shot.js m1 out/m1/tour.txt out/m1` renders 3x PNGs, true-size `.1x.png`s and a contact sheet, and prints the share of pixels changed per frame (put `reset` and `stat NAME` around a playing stretch). LOOK at the PNGs with the Read tool, again and again: also the 1x one, which is what the eye gets.
- Fonts: draw your own with `font()` (rows of # and .), or build large numerals from shapes with `fontFrom()`. Text is 1 bit. `poly/disc/line` can be anti-aliased (not in m1).
