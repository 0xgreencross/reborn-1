// SPDX-License-Identifier: GPL-3.0-only
// The pattern editor for fingers: one screen at a time in place of the long page. The patterns, the sounds and the undo are
// editor.js's (ed); this lays them out, and adds the big step keys, the 303s' keyboard, the mixer and the performance pads.
import { PADS } from "../pads.js";

const $ = (id) => document.getElementById(id);
const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text !== undefined) e.textContent = text; return e; };
const button = (cls, text, click) => { const b = el("button", cls, text); b.type = "button"; if (click) b.addEventListener("click", click); return b; };
const press = (b, on) => b.setAttribute("aria-pressed", String(!!on));

// A knob as a bar to drag anywhere on: it moves by as much as the finger does, so touching it changes nothing, and further
// from the bar it moves less, for a fine setting. The page still scrolls under an upward drag. l: the label round c, a range.
const START = 6, FINE = 70;
export function fader(l, c, up) {
  if (c.type !== "range") { l.classList.add("pickone"); return; }
  l.classList.add("fader");
  if (up) l.classList.add("up");
  const own = Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, "value");
  const fill = () => l.style.setProperty("--v", (own.get.call(c) - c.min) / (c.max - c.min || 1));
  Object.defineProperty(c, "value", { configurable: true, get() { return own.get.call(c); }, set(v) { own.set.call(c, v); fill(); } });
  c.addEventListener("input", fill);
  fill();
  let id = null, x, y, x0, y0, at;
  l.addEventListener("click", (e) => { if (e.target.closest("button") === null) e.preventDefault(); });
  l.addEventListener("pointerdown", (e) => {
    if (id !== null || e.button || e.target.closest("button")) return;
    id = e.pointerId; x = x0 = e.clientX; y = y0 = e.clientY; at = +c.value;
  });
  l.addEventListener("pointermove", (e) => {
    if (e.pointerId !== id) return;
    const along = up ? y0 - e.clientY : e.clientX - x0, off = Math.abs(up ? e.clientX - x0 : e.clientY - y0);
    if (!c.held) {
      if (Math.abs(along) < START) return;
      c.held = true;
      l.setPointerCapture(id);
      l.classList.add("dn");
      x = e.clientX; y = e.clientY;
    }
    const d = up ? y - e.clientY : e.clientX - x, room = (up ? l.clientHeight : l.clientWidth) - 4;
    x = e.clientX; y = e.clientY;
    at = Math.min(+c.max, Math.max(+c.min, at + d / room * (c.max - c.min) * (off > FINE ? .2 : 1)));
    if (Math.round(at) === +c.value) return;
    c.value = Math.round(at);
    c.dispatchEvent(new Event("input", { bubbles: true }));
  });
  const end = (e) => {
    if (e.pointerId !== id) return;
    id = null;
    l.classList.remove("dn");
    if (c.held) { c.held = false; c.dispatchEvent(new Event("change", { bubbles: true })); }
  };
  l.addEventListener("pointerup", end);
  l.addEventListener("pointercancel", end);
}

const VIEWS = [["steps", "Steps"], ["sound", "Sound"], ["mix", "Mix"], ["perform", "Perform"], ["fm1", "FM-1"]];
const WHITES = [0, 2, 4, 5, 7, 9, 11], BLACKS = [[1, 0], [3, 1], [6, 3], [8, 4], [10, 5]];   // semitone, the white key on its left
const LONG = 450;

export function studio(ed) {
  const body = document.body, which = $("which"), big = [], parts = [], sel = [0, 0, 0, 0, 0], cur = [0, 0, 0, 0, 0], octave = [2, 3];
  let part = 0, view = "steps", size = "", every = null, auto = false, told0 = false, tabs = [], navs = [], strips = [], faders = null, showMix = null, bpmFader = null, bus = "LEVEL", timer = 0;

  // ---------------------------------------------------------- which screen
  function go(v) {
    if (ed.conds >= 0) ed.conditions(-1);                 // the Steps tab also leads back from a step's own settings
    view = v;
    body.dataset.view = v;
    navs.forEach((b, i) => { if (VIEWS[i][0] === v) b.setAttribute("aria-current", "page"); else b.removeAttribute("aria-current"); });
    document.querySelector(".stage").scrollTop = 0;
    holdKey();
    if (ed.state) ed.paint();
  }
  // Below the FM-1 on a tablet; a phone has no room there, so it takes undo's place in the bar.
  function holdKey() {
    const hold = document.querySelector(".dk-hold"), up = view === "fm1" && size !== "wide";
    if (!hold) return;
    if (up) document.querySelector(".bar").insertBefore(hold, $("undo")); else $("fm1").append(hold);
    $("undo").hidden = $("redo").hidden = up;
  }
  function open(p) {
    if (ed.conds >= 0 && p !== part) ed.conditions(-1);
    part = p;
    body.dataset.part = p;
    tabs.forEach((b, i) => press(b, i === p));
    ed.cells.forEach((c, i) => { c.part.hidden = i !== p; });
    parts[p].bars.append(which);
    if (ed.state) ed.paint();
  }
  function fitTo() {
    const w = innerWidth, h = innerHeight;
    size = h < 500 && w > h ? "low" : w >= 700 ? "wide" : "phone";
    body.dataset.size = size;
    body.dataset.side = size === "wide" && w >= 1000 ? "1" : "";
    const all = size === "wide" && (every ?? w >= 780);
    body.dataset.all = all ? "1" : "";
    parts.forEach((q) => { if (q.every) q.every.textContent = all ? "One drum" : "All drums"; });
    if (size === "wide" && view === "sound") go("steps"); else holdKey();
  }
  const pads = () => !body.dataset.all;

  // ---------------------------------------------------------- the sixteen steps, each as large as a finger
  const keyOf = (p) => (ed.drum(p) ? sel[p] : ed.bass(p) ? "note" : 0);
  function steps(p) {
    const box = el("div", "big"), keys = [];
    for (let i = 0; i < 16; i++) {
      const b = button("step"), lamp = el("i"), text = el("b"), flags = el("em"), n = el("span", "", String(i + 1));
      b.dataset.i = i; b.dataset.beat = i >> 2;
      b.append(lamp, n, text, flags);
      box.append(b);
      keys.push({ b, text, flags });
    }
    let last = null, wait = 0;
    const from = (e) => { const b = document.elementFromPoint(e.clientX, e.clientY)?.closest?.(".step"); return b && b.parentElement === box ? +b.dataset.i : null; };
    const choose = (i) => { if (ed.conds !== p) ed.conditions(p); ed.pick(p, ed.bass(p) ? "lock" : keyOf(p), i, i); };
    box.addEventListener("pointerdown", (e) => {
      const i = from(e), key = keyOf(p);
      if (last && e.isPrimary) done({ pointerId: last.id });   // the browser never said that the last finger left
      if (i === null || e.button || last || ed.past(p, key, i)) return;
      box.setPointerCapture(e.pointerId);
      cur[p] = i;
      if (ed.conds === p) { ed.pick(p, ed.bass(p) ? "lock" : key, i, i); last = { id: e.pointerId, i, from: i, picks: true }; return; }
      last = { id: e.pointerId, i, from: i };
      if (ed.bass(p)) { follow(p); ed.paint(); }
      else {
        ed.begin();
        last.on = ed.lit(p, key, i) ? 0 : 1;
        ed.set(p, key, i, last.on);
        ed.hand = {};                                     // the firmware's own word on this pattern can wait
        ed.paint();
      }
      wait = setTimeout(() => {                           // held still: this step's own settings, and the press changes nothing
        if (!ed.bass(p)) ed.back(p);
        choose(i);
        last = { id: e.pointerId, i, from: i, picks: true };
      }, LONG);
    });
    box.addEventListener("pointermove", (e) => {
      if (!last || e.pointerId !== last.id) return;
      const i = from(e);
      if (i === null || i === last.i) return;
      clearTimeout(wait);
      if (last.picks) ed.pick(p, ed.bass(p) ? "lock" : keyOf(p), last.from, i);
      else if (!ed.bass(p)) for (let k = Math.min(i, last.i); k <= Math.max(i, last.i); k++) { if (!ed.past(p, keyOf(p), k)) ed.set(p, keyOf(p), k, last.on); }
      else if (!ed.past(p, "note", i)) { cur[p] = i; follow(p); }
      last.i = i;
      ed.paint();
    });
    const done = (e) => {
      if (!last || e.pointerId !== last.id) return;
      clearTimeout(wait);
      const drew = !last.picks && !ed.bass(p);
      last = null;
      ed.hand = null;
      if (drew) { ed.end(); ed.paint(); }
    };
    box.addEventListener("pointerup", done);
    box.addEventListener("pointercancel", done);
    box.addEventListener("lostpointercapture", done);
    box.addEventListener("click", (e) => {                // from a keyboard or a screen reader: no pointer came before it
      const b = e.target.closest(".step");
      if (!b || e.detail) return;
      const i = +b.dataset.i, key = keyOf(p);
      if (ed.past(p, key, i)) return;
      cur[p] = i;
      if (ed.conds === p) { choose(i); ed.hand = null; ed.paint(); } else if (ed.bass(p)) { follow(p); ed.paint(); } else ed.edit(() => ed.set(p, key, i, ed.lit(p, key, i) ? 0 : 1));
    });
    big[p] = { box, keys };
    return box;
  }
  const NAME = (n) => ed.PITCH[n % 12] + (Math.floor(n / 12) - 1);
  function paint() {
    if (!ed.pats.length) return;
    const p = part, key = keyOf(p);
    if (view === "steps" || size === "wide") big[p].keys.forEach(({ b, text, flags }, i) => {
      const past = ed.past(p, key, i);
      let cls, on, t, more = "", say, v = "100%";
      if (ed.bass(p)) {
        const [n, f] = ed.pats[p].steps[ed.at(p, i)], own = ed.cell(p, "lock", i), when = ed.cell(p, "cond", i);
        on = !!(f & 3);
        cls = own.cls.replace(/ on\b/, on ? " on" : " ").replace("s", "step") + (own.on ? " lock" : "") + (!on && own.on ? "" : "") + ((f & 3) === ed.TIE ? " tie" : "") + (on && f & ed.ACCENT ? " acc" : "") + (cur[p] === i && ed.conds !== p ? " cur" : "");
        if (on && !/ on\b/.test(cls)) cls += " on";
        if (on) { const hit = ed.cell(p, n, i); v = hit.v; cls += hit.cls.match(/ (soft|hard)\b/)?.[0] ?? ""; }
        t = on ? NAME(n) : "";
        more = [on && f & ed.SLIDE ? "slide" : "", when.t].filter(Boolean).join(" ");
        say = on ? `${NAME(n)}${(f & 3) === ed.TIE ? ", held on" : ""}${f & ed.ACCENT ? ", accent" : ""}${more ? ", " + more : ""}` : "silent";
      } else {
        const c = ed.cell(p, key, i);
        cls = "step" + c.cls.slice(1); on = c.on; t = c.t; v = c.v; say = (on ? "on" : "off") + (t ? ", " + t : "");
      }
      b.style.setProperty("--v", v);
      if (b.className !== cls) b.className = cls;
      if (text.textContent !== t) text.textContent = t;
      if (flags.textContent !== more) flags.textContent = more;
      b.disabled = past;
      b.setAttribute("aria-label", `Step ${i + 1}, ${say}`);
      if (!ed.bass(p)) press(b, on);
    });
    const now = ed.heads[p] === 127 ? -1 : Math.floor(ed.heads[p] / 16);
    [...which.children].forEach((b, i) => b.classList.toggle("playing", i === now));
    if (ed.drum(p)) {
      parts[p].name.textContent = ed.DRUMS[p][sel[p]];
      ed.cells[p].rows.forEach((r) => r.row.classList.toggle("sel", r.key === sel[p]));
    } else if (ed.bass(p)) {
      const q = parts[p], [n, f] = ed.pats[p].steps[ed.at(p, cur[p])], on = f & 3;
      parts[p].name.textContent = `Step ${cur[p] + 1}`;
      q.keys.forEach(([b, k]) => b.classList.toggle("on", !!on && 12 * (octave[p - 2] + 1) + k === n));
      q.oct.textContent = `C${octave[p - 2]}`;
      press(q.accent, on && f & ed.ACCENT); press(q.slide, on && f & ed.SLIDE); press(q.tie, (f & 3) === ed.TIE); press(q.rest, !on);
      q.accent.disabled = q.slide.disabled = !on;
      press(q.auto, auto);
    }
  }

  // ---------------------------------------------------------- the 303s: choose a step, then its note on the keyboard
  function follow(p) {                                     // the keyboard goes to the octave of the step's note
    const [n, f] = ed.pats[p].steps[ed.at(p, cur[p])], o = Math.floor(n / 12) - 1, two = size === "wide" ? 1 : 0;
    if (f & 3 && (o < octave[p - 2] || o > octave[p - 2] + two)) octave[p - 2] = o;
  }
  function next(p) {
    if (!auto) return;
    const n = Math.min(16, ed.pats[p].len - ed.bar * 16);
    cur[p] = (cur[p] + 1) % Math.max(1, n);
  }
  const NOTES = [12, 96];
  function keyboard(p) {
    const box = el("div", "bass"), row = el("div", "flags"), oct = el("div", "oct"), kb = el("div", "kb"), q = parts[p], b = p - 2;
    const now = () => ed.pats[p].steps[ed.at(p, cur[p])];
    const flag = (name, key) => button("key", name, () => { ed.edit(() => ed.set(p, key, cur[p], ed.lit(p, key, cur[p]) ? 0 : 1)); });
    q.accent = flag("Accent", "accent"); q.slide = flag("Slide", "slide");
    q.tie = button("key", "Hold", () => {                  // the note before goes on through this step
      const k = ed.at(p, cur[p]), [n, f] = now();
      ed.edit(() => { if ((f & 3) === ed.TIE) ed.set(p, n, cur[p], ed.NOTE); else ed.set(p, k && ed.pats[p].steps[k - 1][1] & 3 ? ed.pats[p].steps[k - 1][0] : n, cur[p], ed.TIE); });
      next(p); ed.paint();
    });
    q.rest = button("key", "Silent", () => { const [n, f] = now(); ed.edit(() => ed.set(p, n, cur[p], f & 3 ? 0 : ed.NOTE)); next(p); ed.paint(); });
    row.append(q.accent, q.slide, q.tie, q.rest);
    const move = (d) => { octave[b] = Math.min(6, Math.max(0, octave[b] + d)); paint(); };
    q.oct = el("b");
    const lower = button("key", "\u2212", () => move(-1)), higher = button("key", "+", () => move(1));
    lower.setAttribute("aria-label", "Lower keys"); higher.setAttribute("aria-label", "Higher keys");
    q.auto = button("key", "Go to next step", () => { auto = !auto; paint(); });
    oct.append(lower, q.oct, higher, q.auto);
    q.keys = [];
    for (const o of [0, 1]) {
      const half = el("div", "kb1");
      const key = (k, cls, at) => {
        const e = button(cls), semi = 12 * o + k;
        e.style.setProperty("--at", at);
        e.setAttribute("aria-label", ed.PITCH[k]);
        if (!ed.PITCH[k].includes("#")) e.append(el("span", "", ed.PITCH[k]));
        let sounding = false;
        const play = () => {
          const n = 12 * (octave[b] + 1) + semi, f = now()[1];
          if (n < NOTES[0] || n > NOTES[1]) return;
          ed.sounds();
          ed.note(b, n); sounding = true;
          ed.edit(() => ed.set(p, n, cur[p], (f & 3) === ed.TIE ? ed.TIE : ed.NOTE));
          next(p);
          paint();
        };
        const stop = () => { if (sounding) { sounding = false; ed.note(b, 0); } };
        e.addEventListener("pointerdown", (ev) => { if (ev.button) return; e.setPointerCapture(ev.pointerId); play(); });
        for (const t of ["pointerup", "pointercancel", "lostpointercapture"]) e.addEventListener(t, stop);
        e.addEventListener("click", (ev) => { ed.sounds(); if (!ev.detail) { play(); setTimeout(stop, 200); } });
        half.append(e);
        q.keys.push([e, semi]);
      };
      WHITES.forEach((k, i) => key(k, "w", i));
      BLACKS.forEach(([k, i]) => key(k, "k", i));
      kb.append(half);
    }
    box.append(row, oct, kb);
    return box;
  }

  // ---------------------------------------------------------- the mixer: four faders, for one amount at a time
  const BUSES = [["LEVEL", "Level", ""], ["DLY", "Delay", "amount"], ["REV", "Reverb", "amount"], ["PAN", "Pan", "sides"]];
  function mix() {
    const box = el("section", "mixer"), seg = el("div", "seg"), row = el("div", "strips");
    box.setAttribute("aria-label", "Mixer");
    const which = BUSES.map(([id, name]) => button("key", name, () => { bus = id; levels(); }));
    seg.append(...which);
    faders = row;
    strips = ed.NAMES.map((name, p) => {
      const s = el("div", `strip p${p}`), slot = el("div", "slot"), to = button("key to", name, () => { open(p); go(size === "wide" ? "steps" : "sound"); });
      to.setAttribute("aria-label", `${name}: its sound`);
      const mute = button("key mute", "M", () => ed.mute(p, ed.mutedPart(p) ? 0 : 1)), solo = button("key solo", "S", () => ed.solo(p, ed.soloedPart(p) ? 0 : 1));
      mute.setAttribute("aria-label", `Mute ${name}`); solo.setAttribute("aria-label", `Solo ${name}`);
      s.append(to, slot, mute, solo);
      row.append(s);
      return { slot, mute, solo, s };
    });
    showMix = which;
    box.append(seg, row);
    return box;
  }
  function levels() {
    const [, name, what] = BUSES.find(([id]) => id === bus);
    showMix.forEach((b, i) => press(b, BUSES[i][0] === bus));
    strips.forEach(({ slot }, p) => {
      slot.textContent = "";
      const l = ed.slider(slot, ed.MIX, p, ed.knobsOf(ed.MIX, p).find((k) => k.name === bus).i, `${ed.NAMES[p]} ${name.toLowerCase()}`, what);
      if (what === "sides") l.classList.add("mid");
      const c = l.querySelector("input"), plain = el("label");       // the same knob, upright
      plain.append(...l.childNodes);
      plain.className = what === "sides" ? "mid" : "";
      l.replaceWith(plain);
      fader(plain, c, true);
    });
  }

  // ---------------------------------------------------------- the performance pads: FX held with a key, as on the FM-1
  let held = 0, latch = false;
  const lit = new Map();
  function perform() {
    const box = el("section", "live"), grid = el("div", "pads"), row = el("div", "cuts");
    box.setAttribute("aria-label", "Perform");
    const keep = button("key", "Keep pads on", () => { latch = !latch; press(keep, latch); if (!latch) for (const off of [...lit.values()]) off(); });
    press(keep, false);
    const head = el("div", "lead2");
    head.append(el("p", "", "Hold a pad while it plays. Let go, and the song carries on where it would have been."), keep);
    for (const [name, key, color] of PADS) {
      const b = button("pad", name);
      b.style.setProperty("--c", color);
      const set = (on) => {
        if (on === lit.has(key)) return;
        if (on) lit.set(key, () => set(false)); else lit.delete(key);
        b.classList.toggle("on", on);
        if (on && !held++) ed.input.button(0, true);       // BTN.FX
        ed.input.key(key, on);
        if (!on && !--held) ed.input.button(0, false);
        press(b, on);
      };
      let kept = false;
      b.addEventListener("pointerdown", (e) => { if (e.button) return; b.setPointerCapture(e.pointerId); kept = latch && lit.has(key); if (!ed.state.playing) $("play").click(); set(!kept); });
      const up = () => { if (!latch) set(false); };
      for (const t of ["pointerup", "pointercancel", "lostpointercapture", "blur"]) b.addEventListener(t, up);
      b.addEventListener("keydown", (e) => { if ((e.key === " " || e.key === "Enter") && !e.repeat) { e.preventDefault(); set(latch ? !lit.has(key) : true); } });
      b.addEventListener("keyup", up);
      b.addEventListener("contextmenu", (e) => e.preventDefault());
      grid.append(b);
    }
    row.append(...ed.NAMES.map((name, p) => { const b = button("key", name, () => ed.mute(p, ed.mutedPart(p) ? 0 : 1)); b.dataset.cut = p; b.setAttribute("aria-label", `${name} plays`); return b; }));
    box.append(head, grid, el("h3", "", "Parts playing"), row);
    return box;
  }
  function state() {
    strips.forEach(({ mute, solo, s }, p) => { press(mute, ed.mutedPart(p)); press(solo, ed.soloedPart(p)); s.classList.toggle("off", ed.cells[p].part.classList.contains("off")); });
    tabs.forEach((b, p) => b.classList.toggle("off", ed.cells[p].part.classList.contains("off")));
    document.querySelectorAll("[data-cut]").forEach((b) => press(b, !ed.mutedPart(+b.dataset.cut)));
    const bpm = Math.round(ed.state.bpm);
    $("bpmnow").textContent = `${bpm} BPM`;
    if (bpmFader && !bpmFader.held) { bpmFader.value = bpm; }
  }

  // ---------------------------------------------------------- the frame round it all
  function sheet(name, ...inside) {
    const d = el("dialog", "sheet"), head = el("div", "lead2");
    head.append(el("h3", "", name), button("key", "Done", () => d.close()));
    d.append(head, ...inside);
    d.setAttribute("aria-label", name);
    d.addEventListener("click", (e) => { if (e.target === d) d.close(); });
    body.append(d);
    return d;
  }
  function build() {
    const bar = document.querySelector(".bar"), main = $("parts"), told = $("told"), fx = document.querySelector(".part.fx"), panel = document.querySelector(".panel"), foot = document.querySelector(".bar2");
    body.classList.add("touch");
    document.querySelector('meta[name="viewport"]').content = "width=device-width, initial-scale=1, viewport-fit=cover";
    // tempo, swing and length; and the rest, in two sheets
    const wrap = (id) => $(id).closest("label"), field = el("div", "tempo"), by = (d) => () => { const c = $("bpm"); c.value = +c.value + d; c.dispatchEvent(new Event("change")); };
    const slow = button("key", "\u2212", by(-1)), fast = button("key", "+", by(1)), range = el("input"), rl = el("label");
    slow.setAttribute("aria-label", "Slower"); fast.setAttribute("aria-label", "Faster");
    range.type = "range"; range.min = 40; range.max = 240; range.setAttribute("aria-label", "Tempo");
    range.addEventListener("input", () => { $("bpm").value = range.value; ed.tempo(+range.value); });
    const top = el("span", "top"); top.append(el("span", "", "Drag for the tempo")); rl.append(top, range);
    bpmFader = range;
    fader(rl, range);
    field.append(slow, wrap("bpm"), fast);
    const swing = wrap("swing"), st = el("span", "top"); st.append(el("span", "", "Swing")); swing.replaceChildren(st, $("swing")); fader(swing, $("swing"));
    const knobs = el("div", "knobs"); knobs.append(rl, swing);
    const song = sheet("Tempo and length", field, knobs, wrap("bars"));
    const rest = el("div", "rest"), top0 = document.querySelector(".top");
    rest.append($("pick"), ...["app", "reset", "hear"].map($).filter(Boolean), ...foot.querySelectorAll("p"), ...top0.querySelectorAll("a:not(.mark)"), ...top0.querySelectorAll("a"));
    const home = rest.querySelector(".mark");
    home.replaceChildren("Back to the website");
    home.removeAttribute("aria-label");
    home.className = "";
    top0.remove();
    const more = sheet("Skin and pattern", rest);
    for (const b of ["reset", "hear", "app"]) $(b)?.addEventListener("click", () => more.close());
    const open1 = button("key", "", () => song.showModal()), open2 = button("key", "More", () => more.showModal());
    open1.id = "bpmnow"; open1.setAttribute("aria-haspopup", "dialog"); open2.setAttribute("aria-haspopup", "dialog"); open2.id = "more";
    bar.replaceChildren($("play"), open1, $("undo"), $("redo"), open2);

    const nav = el("nav", "views"), pick = el("div", "picks"), stage = el("div", "stage");
    nav.setAttribute("aria-label", "Screens"); pick.setAttribute("role", "group"); pick.setAttribute("aria-label", "Instrument");
    navs = VIEWS.map(([id, name]) => { const b = button("v-" + id, name, () => go(id)); nav.append(b); return b; });
    tabs = ed.NAMES.map((name, p) => { const b = button(`p${p}`, name, () => open(p)); pick.append(b); return b; });
    ed.cells.forEach((c, p) => {
      const q = parts[p] = { bars: el("div", "bars"), name: el("b", "which2") }, tools = el("div", "tools");
      if (ed.drum(p)) q.every = button("key every", "", () => { every = !body.dataset.all; fitTo(); ed.paint(); });
      tools.append(q.name, q.bars, ...(q.every ? [q.every] : []), c.cond);
      c.grid.after(tools, steps(p), ...(ed.bass(p) ? [keyboard(p)] : []), c.side);
    });
    foot.remove();
    stage.append(main, mix(), fx, perform(), panel);
    bar.after(pick, stage);
    body.append(nav, told);
    new MutationObserver(() => {                          // a word from the editor stays a few seconds
      told.classList.add("up");
      clearTimeout(timer);
      timer = setTimeout(() => told.classList.remove("up"), told.querySelector("button") ? 12000 : 4500);
    }).observe(told, { childList: true, characterData: true, subtree: true });
    addEventListener("resize", () => { fitTo(); if (ed.state) ed.paint(); });
    told.classList.add("up");
    fitTo();
    open(0);
    go("steps");
  }
  return {
    build, paint, pads, state,
    shows: (p) => p === part,
    panel: () => view === "fm1",
    fresh() { if (!told0) { told0 = true; $("told").classList.remove("up"); } levels(); state(); follow(2); follow(3); paint(); },
    mode() { body.dataset.edit = ed.conds >= 0 ? "1" : ""; ed.cells.forEach((c, p) => { c.cond.textContent = ed.conds === p ? "Done" : "Edit steps"; }); },
    choose(p, key) {                                       // a drum: its steps, its sound, and how it sounds
      if (body.dataset.edit) ed.conditions(-1);
      sel[p] = key;
      if (key !== ed.ACC) { ed.track[p] = key; ed.sound(p); ed.sounds(); ed.hit(p, key); }
      paint();
    },
  };
}
