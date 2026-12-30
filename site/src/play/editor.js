// SPDX-License-Identifier: GPL-3.0-only
// The pattern editor. One firmware runs on the page (the audio callback drives it while there is sound, the screen's
// refresh before that); the grid reads and writes its patterns over the rack protocol, as the external display does.
import { FM1 } from "../fm1.js";
import { openAudio } from "../audio.js";
import { drawDevice } from "../device.js";
import { drawDeck, fingers } from "../deck.js";
import { groove as built } from "../demo-data.js";
import { KINDS, kindOf } from "./conditions.js";
import { fader, studio } from "./touch.js";
import { frames, ownLengths, pack, rack, save, unpack } from "./groove.js";
import { reserve } from "./reserve.js";
import { soundCheck, way } from "./check.js";
import { installer } from "./install.js";
import { live, put, skinChooser, startSkins, worn } from "../skins/skins.js";

const $ = (id) => document.getElementById(id);
const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text !== undefined) e.textContent = text; return e; };
const told = (t) => { $("told").textContent = t; };
const NAMES = ["909", "808", "303A", "303B"], ACC = 11, REST = 0, NOTE = 1, TIE = 2, ACCENT = 4, SLIDE = 8;
const DRUMS = [["Kick", "Snare", "Low tom", "Mid tom", "Hi tom", "Rim", "Clap", "Closed hat", "Open hat", "Crash", "Ride", "Accent"],
  ["Kick", "Snare", "Low tom", "Mid tom", "Hi tom", "Rim", "Clap", "Cowbell", "Cymbal", "Open hat", "Closed hat", "Accent"]];
const PITCH = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];

const FULL = "There's no room for more: the firmware keeps 160 rows of conditions, locks, recorded knobs and drum lengths.";
const WORDS = { Reso: "Resonance", EnvMod: "Envelope", DrvTyp: "Drive type", AccDec: "Accent decay", "P.Dpth": "Pitch depth", Dist: "Drive type", DIST: "Drive type", Rev: "Reverb amount", Dly: "Delay amount" };

let fm, wasm, ac = null, gain = null, volume = .82, state = null, bar = 0, pats = [], cells = [], heads = [127, 127, 127, 127, 127];  // heads: each part's step (five places, the last one empty), then the drum machines' counts
let conds = -1, picked = null;                           // the part whose clicks choose steps for a condition; { p, key, steps }
let view = null;                                         // the layout for fingers (touch.js), where there is one
let undo = [], redo = [], track = [0, 0], low = [24, 36], dirty = 0, screenAt = -1;
const drum = (p) => p < 2, bass = (p) => p > 1;
const ask = (...a) => { const out = rack(fm, ...a), mine = out.find((f) => f[0] === a[0]); take(out.filter((f) => f !== mine)); return mine; };

// ------------------------------------------------------------ the patterns
function readConds(p) {                                  // a row of 64 for each track that can have its own
  const b = new Uint8Array(fm.x.memory.buffer, fm.x.web_conds(p), 11 * 64);
  return Array.from({ length: drum(p) ? 11 : 1 }, (_, v) => [...b.subarray(v * 64, v * 64 + 64)]);
}
function setCond(p, v, k, c) {
  if (pats[p].cond[v][k] === c) return true;
  if (fm.x.web_set_cond(p, v, k, c)) { told(FULL); return false; }
  pats[p].cond[v][k] = c;
  return true;
}
const NONE = 255, SOUND = [0, 1, 2, 2], MIX = 5;      // a step without a lock; engine.h's targets, by part
const mine = (p, t, v) => (t === SOUND[p] ? !bass(p) || v === p - 2 : !drum(p) && t === MIX && v === p);
function readLocks(p) {                                  // { "target.voice.knob": a value for each of the 64 steps }
  const n = fm.x.web_locks(p), b = new Uint8Array(fm.x.memory.buffer, fm.x.web_locks_buf(), n * 67), o = {};
  for (let k = 0; k < n; k++) { const [t, v, i, ...val] = b.subarray(k * 67, k * 67 + 67); if (mine(p, t, v)) o[`${t}.${v}.${i}`] = val; }
  return sorted(o);
}
const sorted = (o) => Object.fromEntries(Object.keys(o).sort().map((k) => [k, o[k]]));   // so that two can be compared as text
function setLock(p, id, k, to) {
  if ((pats[p].locks[id]?.[k] ?? NONE) === to) return true;
  if (fm.x.web_set_lock(p, ...id.split("."), k, to)) { told(FULL); return false; }
  if (!pats[p].locks[id]) pats[p].locks = sorted({ ...pats[p].locks, [id]: Array(64).fill(NONE) });
  pats[p].locks[id][k] = to;
  if (pats[p].locks[id].every((x) => x === NONE)) delete pats[p].locks[id];
  return true;
}
const ofRow = (p, key) => Object.keys(pats[p].locks).filter((id) => !drum(p) || id.startsWith(`${p}.${key}.`));   // the locks a grid row shows
const locked = (p, key, k) => ofRow(p, key).some((id) => pats[p].locks[id][k] !== NONE);
function unlock(p, key, k) { for (const id of ofRow(p, key)) setLock(p, id, k, NONE); }
const PLAIN = 88;                                        // sequencer.h VEL_PLAIN: how hard a step plays that has no velocity of its own
function readVel(p) {                                    // a row of 64 for each track, 0 = plain; none from a firmware without them
  const first = ask(65, p, state.pat[p], 0);
  if (!first) return [];
  return Array.from({ length: drum(p) ? 11 : 1 }, (_, v) => (v && !((first[4] | first[5] << 7) >> v & 1) ? Array(64).fill(0) : (v ? ask(65, p, state.pat[p], v) : first).slice(6, 70)));
}
function setVel(p, v, k, to) {
  const row = pats[p].vel[v];
  if (!row || row[k] === (to = to === PLAIN ? 0 : to)) return true;
  rack(fm, 66, p, v, k, to);
  if (to && !row.some(Boolean) && ask(65, p, state.pat[p], v)[6 + k] !== to) { told(FULL); return false; }
  row[k] = to;
  return true;
}
const bits = (b, at) => { const r = []; for (let i = 0; i < 64; i++) r.push(b[at + Math.floor(i / 7)] >> i % 7 & 1); return r; };
function read(p) {
  const r = ask(47, p, state.pat[p]).slice(3), o = { len: r[0], steps: null, cond: readConds(p), locks: readLocks(p), vel: readVel(p), own: drum(p) ? ownLengths(r) : [] };
  if (drum(p)) {                                         // a drum's step: 0 off, 1 on, 2 with an accent of its own (none from a firmware without them)
    const a = ask(71, p, state.pat[p])?.slice(3);
    o.steps = Array.from({ length: 12 }, (_, t) => { const own = a && t < ACC ? bits(a, 10 * t) : []; return bits(r, 4 + 10 * t).map((v, k) => v && own[k] ? 2 : v); });
  }
  else o.steps = Array.from({ length: 64 }, (_, i) => [r[4 + 2 * i], r[5 + 2 * i]]);
  return o;
}
const copy = () => pats.map((p) => ({ len: p.len, steps: structuredClone(p.steps), cond: structuredClone(p.cond), own: [...p.own], locks: structuredClone(p.locks), vel: structuredClone(p.vel) }));
function write(p, want) {                                // only what differs goes to the firmware
  const now = pats[p];
  if (want.len !== now.len) fm.x.web_set_len(p, want.len);
  want.own.forEach((n, v) => { if (n !== now.own[v]) rack(fm, 64, p, v, n); });
  if (drum(p)) want.steps.forEach((r, t) => r.forEach((v, i) => { if (v !== now.steps[t][i]) rack(fm, 48, p, i, t, v); }));
  else want.steps.forEach(([n, f], i) => { if (n !== now.steps[i][0] || f !== now.steps[i][1]) rack(fm, 48, p, i, n, f); });
  want.cond.forEach((r, v) => r.forEach((c, i) => setCond(p, v, i, c)));
  for (const gone of [true, false]) want.vel.forEach((r, v) => r.forEach((n, i) => { if (!n === gone) setVel(p, v, i, n); }));
  for (const gone of [true, false]) for (const id of new Set([...Object.keys(now.locks), ...Object.keys(want.locks)]))   // room first
    for (let k = 0; k < 64; k++) { const to = want.locks[id]?.[k] ?? NONE; if ((to === NONE) === gone) setLock(p, id, k, to); }
  pats[p] = read(p);
  if (want.own.some((n, v) => n !== pats[p].own[v] && n !== want.len)) told(FULL);
}
let before = null;
function begin() { before = copy(); }
function end() {
  if (before && JSON.stringify(before) !== JSON.stringify(copy())) { undo.push(before); if (undo.length > 200) undo.shift(); redo = []; changed(); }
  before = null;
  buttons();
}
function edit(f) { begin(); f(); end(); paint(); }
function step(from, to) {
  if (!from.length) return;
  to.push(copy());
  const want = from.pop();
  want.forEach((w, p) => write(p, w));
  picked = null; if (conds >= 0) chooser(conds);
  whichBar(); changed(); buttons(); paint();
}
const lenOf = (p, key) => (typeof key === "number" && pats[p].own[key]) || pats[p].len;   // a drum's own length, or its part's
const bars = () => Math.max(...pats.map((p) => Math.ceil(Math.max(p.len, ...p.own) / 16)));
const allBars = () => { const n = pats[0].len; return [16, 32, 64].includes(n) && pats.every((p) => p.len === n && !p.own.some(Boolean)) ? n / 16 : 0; };
const past = (p, key, i) => at(p, i) >= lenOf(p, key);   // a step after the last
const head = (p, key) => (typeof key === "number" && pats[p].own[key] && heads[p] < 127 ? (heads[5 + 3 * p] | heads[6 + 3 * p] << 7 | heads[7 + 3 * p] << 14) % pats[p].own[key] : heads[p]);
function buttons() { $("undo").disabled = !undo.length; $("redo").disabled = !redo.length; }

// ------------------------------------------------------------ the draft, kept in this browser
const DRAFT = "reborn-1-groove-draft";
function changed() { dirty = performance.now(); }
function keepDraft(now) {
  if (!dirty || now !== true && performance.now() - dirty < 700) return;
  dirty = 0;
  try { localStorage.setItem(DRAFT, JSON.stringify(pack(save(fm)))); } catch { /* no storage here: nothing is kept between visits */ }
}
addEventListener("pagehide", () => keepDraft(true));      // a change made just before leaving is kept too
document.addEventListener("visibilitychange", () => document.hidden && keepDraft(true));

// ------------------------------------------------------------ the grid
function build() {
  NAMES.forEach((name, p) => {
    const part = el("section", `part p${p}`), side = el("div", "side"), h = el("h2", "", name);
    part.setAttribute("aria-label", name);
    side.append(h);
    const mute = el("button", "key", "Mute");
    mute.setAttribute("aria-pressed", "false");
    mute.addEventListener("click", () => rack(fm, 53, p, 127, mutedPart(p) ? 0 : 1));
    const solo = el("button", "key", "Solo");
    solo.setAttribute("aria-pressed", "false");
    solo.addEventListener("click", () => rack(fm, 55, p, 127, soloedPart(p) ? 0 : 1));
    const clear = el("button", "key", "Clear");
    clear.addEventListener("click", () => edit(() => write(p, {
      len: pats[p].len, steps: drum(p) ? pats[p].steps.map((r) => r.map(() => 0)) : pats[p].steps.map(([n]) => [n, REST]),
      cond: pats[p].cond.map((r) => r.map(() => 0)), own: pats[p].own, locks: {}, vel: pats[p].vel.map((r) => r.map(() => 0)) })));
    const cond = el("button", "key", fingers ? "Edit steps" : "Velocity, locks and conditions");
    cond.setAttribute("aria-pressed", "false");
    cond.addEventListener("click", () => conditions(conds === p ? -1 : p));
    if (fingers) { mute.textContent += " " + name; solo.textContent += " " + name; }
    side.append(mute, solo, clear, cond);
    // this part's own length
    const steps = el("input"); steps.type = "number"; steps.min = 1; steps.max = 64; steps.step = 1; steps.inputMode = "numeric";
    const l = el("label", "steps", "Steps"), less = el("button", "key", "\u2212"), more = el("button", "key", "+");
    const to = (n) => { n = Math.min(64, Math.max(1, Math.round(n))); if (n !== pats[p].len) edit(() => write(p, { ...pats[p], len: n })); steps.value = n; };
    steps.setAttribute("aria-label", `${name}, how many steps`);
    less.setAttribute("aria-label", `${name}, one step less`); more.setAttribute("aria-label", `${name}, one step more`);
    steps.addEventListener("change", () => to(+steps.value || pats[p].len));
    less.addEventListener("click", () => to(pats[p].len - 1)); more.addEventListener("click", () => to(pats[p].len + 1));
    const box = el("div", "count");
    l.append(steps); box.append(l, less, more); side.append(box);
    if (bass(p)) {
      const gen = el("button", "key", "New line");
      gen.addEventListener("click", () => edit(() => { fm.x.web_new_line(p - 2, 1 + Math.floor(Math.random() * 2 ** 31)); pats[p] = read(p); fit(p); }));
      const up = el("button", "key", "Up an octave"), down = el("button", "key", "Down an octave");
      const move = (d) => edit(() => { const s = pats[p].steps; if (s.every(([n, f]) => !(f & 3) || (n + d >= 12 && n + d <= 96))) write(p, { ...pats[p], steps: s.map(([n, f]) => [Math.min(96, Math.max(12, n + d)), f]) }); fit(p); });
      up.addEventListener("click", () => move(12)); down.addEventListener("click", () => move(-12));
      const line = el("div", "line");
      line.append(gen, up, down);
      side.append(...(fingers ? [line] : [gen, up, down, el("p", "", "Click for a note, and drag right to hold it. Slide glides into the next step.")]));
    } else if (!fingers) side.append(el("p", "", "Click or drag across the steps. Click a drum's name for its sound."));
    const grid = el("div", "grid" + (bass(p) ? " roll" : ""));
    const knobs = el("div", "knobs");
    part.append(side, grid, knobs);
    $("parts").append(part);
    cells[p] = { part, side, grid, knobs, mute, solo, cond, steps, rows: [] };
    rows(p);
    grid.addEventListener("pointerdown", (e) => press(p, e));
    grid.addEventListener("click", (e) => { const r = e.target.closest(".row"); if (r && view?.pads()) view.choose(p, cells[p].rows.find((q) => q.row === r).key); });
    grid.addEventListener("pointermove", (e) => drag(p, e));
    for (const t of ["pointerup", "pointercancel"]) grid.addEventListener(t, () => { if (hand) { const drew = !hand.picks; hand = null; if (drew) { end(); paint(); } } });
    grid.addEventListener("keydown", (e) => arrows(p, e));
  });
}
function ownSteps(p, v) {                                 // a drum's own length; empty, or the part's: it follows the part
  const n = el("input", "own"), name = DRUMS[p][v].toLowerCase();
  n.type = "number"; n.min = 1; n.max = 64; n.step = 1; n.inputMode = "numeric";
  n.setAttribute("aria-label", `${NAMES[p]} ${name}, how many steps`);
  n.title = `Steps the ${name} plays before it goes round`;
  n.dataset.p = p; n.dataset.v = v;
  n.addEventListener("change", () => setOwn(p, v, +n.value));
  return n;
}
function setOwn(p, v, n) {
  n = n ? Math.min(64, Math.max(1, Math.round(n))) : 0;
  if (n === pats[p].len) n = 0;
  if (n !== pats[p].own[v]) edit(() => write(p, { ...pats[p], own: pats[p].own.map((o, i) => (i === v ? n : o)) }));
  lengths(true);
}
function lengths(all) {
  document.querySelectorAll("input.own").forEach((n) => {
    const { p, v } = n.dataset, own = pats[p]?.own[v];
    if (all || n !== document.activeElement) n.value = own || pats[p].len;
    n.classList.toggle("set", !!own);
  });
  document.querySelectorAll(".follow").forEach((b) => { b.disabled = !pats[b.dataset.p].own[b.dataset.v]; });
}
function muteSolo(p, v, m, s) {                           // a drum's own two buttons
  const bit = p * 11 + v, name = DRUMS[p][v].toLowerCase();
  return [["mute", 53, m], ["solo", 55, s]].map(([what, cmd, text]) => {
    const b = el("button", "ms " + what, text);
    b.setAttribute("aria-label", `${what} the ${NAMES[p]} ${name}`);
    b.addEventListener("click", () => rack(fm, cmd, p, v, (what === "mute" ? state.voices : state.solos) >> bit & 1 ? 0 : 1));
    b.dataset.bit = bit;
    return b;
  });
}
function rows(p) {
  const c = cells[p];
  c.grid.textContent = "";
  c.grid.classList.toggle("lens", !!pats[p]?.own.length);
  c.rows = [];
  const row = (label, cls, key, asButton) => {
    const r = el("div", "row " + cls), n = el(asButton ? "button" : "div", "name", label);
    r.append(n);
    const ms = drum(p) && key < ACC ? muteSolo(p, key, "M", "S") : [];
    if (ms.length) r.append(...ms); else n.classList.add("wide");
    const s = [];
    for (let i = 0; i < 16; i++) {
      const k = el("div", "s");
      k.dataset.q = i % 8 < 4 ? 1 : 0;
      k.dataset.r = key; k.dataset.i = i;
      k.setAttribute("role", "button");
      k.tabIndex = i || c.rows.length ? -1 : 0;
      k.setAttribute("aria-label", `${label}, step ${i + 1}`);
      s.push(k); r.append(k);
    }
    if (drum(p) && pats[p]?.own.length) r.append(key < ACC ? ownSteps(p, key) : el("span"));
    c.grid.append(r);
    c.rows.push({ key, s, name: n, row: r, ms });
    return n;
  };
  if (drum(p)) DRUMS[p].forEach((d, t) => {
    const n = row(d, "", t, t < ACC);
    if (t < ACC) n.addEventListener("click", () => { if (view) { if (!view.pads()) view.choose(p, t); return; } track[p] = t; sound(p); });
  });
  else {
    if (view) return;                                    // it has a keyboard in place of the roll
    for (let n = low[p - 2] + 24; n >= low[p - 2]; n--) row(PITCH[n % 12] + (Math.floor(n / 12) - 1), PITCH[n % 12].length > 1 ? "sharp" : n % 12 ? "" : "c", n);
    row("Accent", "flag", "accent"); row("Slide", "flag", "slide"); if (pats[p]?.vel.length) row("Velocity", "flag vel", "vel"); row("Condition", "flag cond", "cond"); row("Locks", "flag", "lock");
  }
}
function fit(p) {                                        // the two octaves that hold the line's notes
  const n = pats[p].steps.slice(0, pats[p].len).filter(([, f]) => f & 3).map(([v]) => v);
  if (view || !n.length) return;
  const lo = Math.max(0, Math.min(Math.floor(Math.min(...n) / 12) * 12, 96));
  const want = Math.max(...n) > lo + 24 ? Math.max(...n) - 24 : lo;
  if (want !== low[p - 2]) { low[p - 2] = want; rows(p); quiet(); }
}
const at = (p, i) => bar * 16 + i;
function lit(p, key, i) {
  const s = pats[p].steps, k = at(p, i);
  if (drum(p)) return s[key][k];
  const [n, f] = s[k];
  if (key === "vel") return (f & 3) === NOTE ? 1 : 0;
  if (key === "lock") return locked(p, key, k) ? 1 : 0;
  if (key === "cond") return f & 3 && pats[p].cond[0][k] ? 1 : 0;
  return key === "accent" ? f & ACCENT && 1 : key === "slide" ? f & SLIDE && 1 : f & 3 && n === key ? 1 : 0;
}
let barsShown = 0;
function paint() {
  if (bars() !== barsShown) whichBar();
  $("bars").value = String(allBars());
  cells.forEach((c, p) => { if (c.steps !== document.activeElement) c.steps.value = pats[p].len; });
  lengths();
  pats.forEach((pt, p) => {
    if (view && !view.shows(p)) return;
    for (const r of cells[p].rows) { const now = head(p, r.key); r.s.forEach((k, i) => {
      const { cls, on, t, v } = cell(p, r.key, i, now);
      if (k.textContent !== t) { k.textContent = t; k.setAttribute("aria-label", `${r.name.textContent}, step ${i + 1}${t ? ", " + t : ""}`); }
      k.style.setProperty("--v", v);
      if (k.className !== cls) { k.className = cls; k.setAttribute("aria-pressed", on); }
    }); }
  });
  view?.paint();
}
function cell(p, key, i, now = head(p, key)) {           // how a step looks: its classes, and its condition's short name
  const pt = pats[p], k = at(p, i), on = !!lit(p, key, i), f = bass(p) ? pt.steps[k][1] : 0;
  const cls = "s" + (past(p, key, i) ? " past" : "") + (on ? " on" : "") + (!bass(p) && key !== ACC && locked(p, key, k) ? " lock" : "") + (on && typeof key === "number" && (f & 3) === TIE ? " tie" : "")
    + (on && (bass(p) ? typeof key === "number" && f & ACCENT : drum(p) && key < ACC && (pt.steps[key][k] === 2 || !pt.own[key] && pt.steps[ACC][k])) ? " acc" : "")
    + (now === k ? " now" : "") + (picked?.p === p && picked.key === key && picked.steps.includes(k) ? " pick" : "");
  const c = on && (key === "cond" || !bass(p) && key !== ACC) ? pt.cond[drum(p) ? key : 0][k] : 0;
  // how hard it plays: a softer step is filled part of the way up, and a louder one has a white top, as on the FM-1
  const hit = on && key !== ACC && (key === "vel" || typeof key === "number" && (f & 3) !== TIE), n = hit && pt.vel[drum(p) ? key : 0]?.[k] || PLAIN;
  const level = key === "vel" ? "" : n < PLAIN ? " soft" : n > PLAIN ? " hard" : "";
  return { cls: cls + level, on, t: c ? kindOf(c).short(c) : key === "vel" && on ? String(n) : "", v: `${Math.round(100 * Math.min(1, n / (key === "vel" ? 127 : PLAIN)))}%` };
}

// ------------------------------------------------------------ drawing on it
let hand = null;
function set(p, key, i, on) {
  const k = at(p, i), s = pats[p].steps;
  if (!on && !(bass(p) && typeof key !== "number") && key !== ACC) { setCond(p, drum(p) ? key : 0, k, 0); setVel(p, drum(p) ? key : 0, k, 0); unlock(p, key, k); }   // a step's condition, velocity and locks go with it
  if (drum(p)) { if (s[key][k] !== on) { s[key][k] = on; rack(fm, 48, p, k, key, on); } return; }
  let [n, f] = s[k];
  if (key === "accent" || key === "slide") { const b = key === "accent" ? ACCENT : SLIDE; f = on ? f | b : f & ~b; }
  else if (on) { n = key; f = f & ~3 | on; }
  else {                                                 // a note goes with the ties that hold it
    for (let j = k + 1; j < 64 && (s[j][1] & 3) === TIE; j++) { s[j] = [s[j][0], REST]; setCond(p, 0, j, 0); setVel(p, 0, j, 0); unlock(p, key, j); rack(fm, 48, p, j, ...s[j]); }
    f = REST;
  }
  s[k] = [n, f];
  rack(fm, 48, p, k, n, f);
}
const cellOf = (e) => { const c = document.elementFromPoint(e.clientX, e.clientY)?.closest?.(".s"); return c && { key: isNaN(c.dataset.r) ? c.dataset.r : +c.dataset.r, i: +c.dataset.i, box: c.closest(".grid") }; };
function press(p, e) {
  const c = cellOf(e);
  if (!c || e.button || past(p, c.key, c.i) || view?.pads()) return;
  cells[p].grid.setPointerCapture(e.pointerId);
  if (e.altKey && typeof c.key === "number" && c.key !== ACC && lit(p, c.key, c.i) && (!bass(p) || (pats[p].steps[at(p, c.i)][1] & 3) === NOTE) && pats[p].vel.length) {   // straight on the grid: up is louder
    const v = drum(p) ? c.key : 0, k = at(p, c.i);
    begin();
    hand = { vel: true, v, k, y: e.clientY, from: pats[p].vel[v][k] || PLAIN };
    told(`Velocity ${hand.from}`);
    return;
  }
  if (conds === p || c.key === "cond" || c.key === "lock" || c.key === "vel") { pick(p, c.key, c.i, c.i); return; }
  begin();
  const on = lit(p, c.key, c.i) ? 0 : 1, note = bass(p) && typeof c.key === "number";
  set(p, c.key, c.i, on);
  hand = { key: c.key, on, note, from: c.i, last: c.i };
  paint();
}
function drag(p, e) {
  if (!hand) return;
  if (hand.vel) { const n = Math.min(127, Math.max(1, Math.round(hand.from + hand.y - e.clientY))); if (setVel(p, hand.v, hand.k, n)) told(`Velocity ${n}`); paint(); return; }
  const c = cellOf(e);
  if (hand.picks) { if (c && c.box === cells[p].grid && c.i !== hand.last) pick(p, hand.key, hand.from, c.i); return; }
  if (!c || c.box !== cells[p].grid || c.i === hand.last || past(p, hand.key, c.i)) return;
  if (hand.note) {
    if (!hand.on) return;
    for (let i = hand.from + 1; i <= c.i; i++) set(p, hand.key, i, TIE);
    for (let i = Math.max(c.i, hand.from) + 1; i <= hand.last; i++) set(p, hand.key, i, 0);
  } else for (let i = Math.min(c.i, hand.last), z = Math.max(c.i, hand.last); i <= z; i++) set(p, hand.key, i, hand.on);
  hand.last = c.i;
  paint();
}
function arrows(p, e) {
  const k = e.target.closest(".s");
  if (!k) return;
  const r = cells[p].rows.findIndex((v) => v.s.includes(k)), i = +k.dataset.i, d = { ArrowRight: [0, 1], ArrowLeft: [0, -1], ArrowUp: [-1, 0], ArrowDown: [1, 0] }[e.key];
  if (d) { e.preventDefault(); cells[p].rows[r + d[0]]?.s[i + d[1]]?.focus(); }
  else if (e.key === "Enter") { e.preventDefault(); const key = cells[p].rows[r].key; if (past(p, key, i)) return; if (conds === p || key === "cond" || key === "lock" || key === "vel") { pick(p, key, i, i); hand = null; } else edit(() => set(p, key, i, lit(p, key, i) ? 0 : 1)); }
}

// ------------------------------------------------------------ a step, or a run of them: when it plays, and the knobs it has its own values for
const plays = (p, key, k) => (drum(p) ? key < ACC && pats[p].steps[key][k] : pats[p].steps[k][1] & 3);
function conditions(p) {
  const was = conds;
  conds = p; picked = null;
  cells.forEach((c, i) => { c.cond.setAttribute("aria-pressed", String(i === p)); c.grid.classList.toggle("picking", i === p); });
  for (const i of new Set([was, p])) if (i >= 0) sound(i);
  view?.mode();
  paint();
}
function pick(p, key, from, to) {
  if (conds !== p) conditions(p);
  const steps = [];
  for (let i = Math.min(from, to); i <= Math.max(from, to); i++) if (!past(p, key, i) && key !== ACC && (plays(p, key, at(p, i)) || from === to || key === "lock") && (bass(p) && typeof key === "number" ? lit(p, key, i) : 1)) steps.push(at(p, i));
  hand = { picks: true, key, from, last: to };
  picked = steps.length ? { p, key, steps } : null;
  sound(p);
  paint();
}
function chooser(p) {
  const box = cells[p].knobs, v = drum(p) && picked ? picked.key : 0;
  box.textContent = "";
  if (!picked) { box.append(el("b", "", view ? "Edit steps" : "Velocity, locks and conditions"), el("p", "", "Choose a step, or drag across a few. Then choose how hard and when they play, and turn any knob for those steps alone.")); return; }
  const n = picked.steps.map((k) => (lenOf(p, picked.key) <= 16 ? k + 1 : `${k % 16 + 1} of bar ${Math.floor(k / 16) + 1}`));
  const quiet = !picked.steps.some((k) => plays(p, drum(p) ? v : "lock", k)), c = pats[p].cond[v][picked.steps[0]], kind = kindOf(c);
  box.append(el("b", "", `${drum(p) ? DRUMS[p][v] : NAMES[p]}, step${n.length > 1 ? "s" : ""} ${n.join(", ")}`));
  const field = (label, options, now, use) => {
    const l = el("label", "", label), s = el("select");
    options.forEach(([val, t]) => s.append(new Option(t, val)));
    s.value = now;
    s.addEventListener("change", () => { const to = +s.value; edit(() => picked.steps.every((k) => setCond(p, v, k, use(to)))); chooser(p); cells[p].knobs.querySelector(`[data-f="${label}"]`)?.focus(); });
    s.dataset.f = label;
    l.append(s); box.append(l);
  };
  if (quiet) box.append(el("p", "", "Nothing starts on this step. A lock here changes what is still sounding."));
  else field("Plays", KINDS.map((k, i) => [i, k.name]), KINDS.indexOf(kind), (i) => KINDS[i].first);
  if (!quiet && kind.values.length > 1) field({ Chance: "How often", "A:B": "Pass", "Not A:B": "Pass" }[kind.name] ?? "Part", kind.values.some(([x]) => x === c) ? kind.values : [[c, kind.short(c)], ...kind.values], c, (x) => x);
  if (!quiet) box.append(el("p", "", kind.says));
  lockKnobs(p, v, box);
}
function velocity(p, v, wrap) {                           // how hard the chosen steps play
  const steps = picked.steps.filter((k) => plays(p, drum(p) ? v : "lock", k)), l = el("label", "hits"), top = el("span", "top"), name = el("span"), off = el("button", "off", "\u00d7"), c = el("input");
  const show = () => { const n = pats[p].vel[v][steps[0]]; c.value = n || PLAIN; name.textContent = `Velocity ${n || PLAIN}`; const own = steps.some((k) => pats[p].vel[v][k]); l.classList.toggle("locked", own); off.hidden = !own; };
  c.type = "range"; c.min = 1; c.max = 127; c.dataset.vel = "";
  c.setAttribute("aria-label", "Velocity of the chosen step");
  off.type = "button";
  off.setAttribute("aria-label", `Back to the usual velocity, ${PLAIN}`);
  off.addEventListener("click", () => { edit(() => steps.forEach((k) => setVel(p, v, k, 0))); show(); });
  c.addEventListener("input", () => { if (!before) begin(); const n = +c.value; steps.every((k) => setVel(p, v, k, n)); show(); paint(); });
  c.addEventListener("change", () => { end(); show(); });
  top.append(name, off); l.append(top, c); wrap.append(l);
  if (view) fader(l, c);
  show();
}
function lockKnobs(p, v, box) {                          // the sound's knobs, for the chosen steps alone
  const t = SOUND[p], w = bass(p) ? p - 2 : v, list = [...knobsOf(t, w).map((k) => [t, w, k, nameOf(k)]),
    ...(drum(p) ? [] : [["LEVEL", "Part level"], ["DLY", "Delay amount"], ["REV", "Reverb amount"], ["PAN", "Left or right"]].map(([n, label]) => [MIX, p, knobsOf(MIX, p).find((k) => k.name === n), label]))];     // (a drum has a level of its own)
  const steps = picked.steps, all = el("button", "key", "Clear locks");
  const wrap = el("div", "locks");
  if (pats[p].vel.length && steps.some((k) => plays(p, drum(p) ? v : "lock", k))) velocity(p, v, wrap);
  const refresh = [];
  for (const [t, v, k, label] of list) {
    const id = `${t}.${v}.${k.i}`, l = el("label"), name = el("span", "", label), off = el("button", "off", "\u00d7"), c = knob(k);
    const own = () => pats[p].locks[id]?.[steps[0]] ?? NONE;
    const base = ask(42, t, v)[6 + k.i];
    off.type = "button";
    off.setAttribute("aria-label", `Clear the ${label} lock`);
    off.addEventListener("click", () => { edit(() => steps.forEach((s) => setLock(p, id, s, NONE))); show(); });
    c.dataset.lock = id;
    c.setAttribute("aria-label", `${label} for the chosen step`);
    c.addEventListener("input", () => { if (!before) begin(); steps.every((s) => setLock(p, id, s, +c.value)); mark(); paint(); });
    c.addEventListener("change", () => { end(); show(); });
    const mark = () => { const on = steps.some((s) => (pats[p].locks[id]?.[s] ?? NONE) !== NONE); l.classList.toggle("locked", on); off.hidden = !on; name.textContent = on && !k.list ? `${label} ${own() === NONE ? base : own()}` : label; all.disabled = !steps.some((s) => list.some(([a, b, q]) => (pats[p].locks[`${a}.${b}.${q.i}`]?.[s] ?? NONE) !== NONE)); };
    refresh.push(() => { c.value = own() === NONE ? base : own(); mark(); });
    const top = el("span", "top");
    top.append(name, off); l.append(top, c); wrap.append(l);
    if (view) fader(l, c);
  }
  const show = () => refresh.forEach((f) => f());
  all.addEventListener("click", () => { edit(() => steps.forEach((s) => list.forEach(([a, b, q]) => setLock(p, `${a}.${b}.${q.i}`, s, NONE)))); show(); });
  wrap.append(all);
  box.append(wrap);
  show();
}
function knob(k) {
  let c;
  if (k.list) { c = el("select"); k.names.forEach((n, j) => c.append(new Option(n, j))); }
  else { c = el("input"); c.type = "range"; c.min = 0; c.max = k.max; }
  return c;
}
let seen = 0, turned = 0;
function watch() {                                       // the FM-1 below sets them too, and the firmware doesn't push those
  if (hand || before || !pats.length) return;
  NAMES.forEach((_, p) => {
    const cond = readConds(p), locks = readLocks(p);
    if (JSON.stringify([cond, locks]) === JSON.stringify([pats[p].cond, pats[p].locks])) return;
    if (performance.now() - seen > 1500) { undo.push(copy()); redo = []; }     // one turn of a knob is one undo
    seen = performance.now();
    pats[p].cond = cond; pats[p].locks = locks;
    changed(); buttons(); paint();
    if (conds === p) chooser(p);
  });
}

// ------------------------------------------------------------ the sounds: whatever knobs the firmware says a voice has
const desc = new Map();
function knobsOf(t, v) {
  if (!desc.has(`${t}.${v}`)) {
    const list = [];
    for (let i = 0; i < 16; i++) {
      const r = ask(41, t, v, i);
      if (!r) continue;
      const words = String.fromCharCode(...r.slice(8)).split("\0");
      list.push({ i, list: r[4], max: r[5], name: words[0], names: words.slice(2, 3 + r[5]) });
    }
    desc.set(`${t}.${v}`, list);
  }
  return desc.get(`${t}.${v}`);
}
const nameOf = (k) => WORDS[k.name] ?? k.name[0] + k.name.slice(1).toLowerCase();
let dist = 0;                                            // the master DRIVE's kind of distortion, 0 none
const say = (what, v) => (what === "drive" ? (dist && v ? String(v) : "off") : what === "amount" ? (v ? String(v) : "none") : what === "sides" ? (v === 64 ? "middle" : v < 64 ? `left ${64 - v}` : `right ${v - 64}`) : what === "swing" ? (v === 64 ? "flat" : (v > 64 ? "+" : "") + (v - 64)) : what === "filter" ? (v === 64 ? "off" : v < 64 ? "less high" : "less low") : String(v));
function slider(box, t, v, i, label, what, set) {        // a knob of the firmware's, by target, voice and index; set: in place of PARAM_SET
  const k = knobsOf(t, v).find((d) => d.i === i);
  if (!k) return;
  const l = el("label"), top = el("span", "top"), n = el("output"), c = knob(k);
  c.value = ask(42, t, v)[6 + i];
  c.dataset.k = `${t}.${v}.${i}`;
  c.setAttribute("aria-label", label);
  top.append(el("span", "", label));
  if (!k.list) top.append(n);
  c.show = () => { if (k.list) return; n.textContent = say(what, +c.value); c.setAttribute("aria-valuetext", n.textContent); };
  c.addEventListener("input", () => { (set ?? ((to) => rack(fm, 43, t, v, i, to)))(+c.value); c.show(); changed(); });
  c.show();
  l.append(top, c); box.append(l);
  if (view) fader(l, c);
  return l;
}
const opened = new Set();
function mixer(p, box) {                                 // the whole part: how loud, and how much of it goes to the effects
  box.append(el("b", "", drum(p) ? `The whole ${NAMES[p]}` : `${NAMES[p]} in the mix`));
  const by = (n) => knobsOf(MIX, p).find((k) => k.name === n)?.i;
  slider(box, MIX, p, by("LEVEL"), "Part level"); slider(box, MIX, p, by("DLY"), "Delay amount", "amount"); slider(box, MIX, p, by("REV"), "Reverb amount", "amount"); slider(box, MIX, p, by("PAN"), "Left or right", "sides");
  if (drum(p)) slider(box, p, 11, 1, "Accent strength");
  const more = el("details"), list = el("div", "more");
  more.open = opened.has(p);
  more.addEventListener("toggle", () => opened[more.open ? "add" : "delete"](p));
  more.append(el("summary", "", "EQ, drive and compressor"), list);
  for (const [n, label, what] of [["DRIVE", "Drive"], ["LF", "Bass", "swing"], ["MF", "Middle", "swing"], ["HF", "Treble", "swing"], ["HPF", "Low cut"], ["COMP", "Compressor", "amount"], ["SEND C", "To effect C", "amount"], ["SEND D", "To effect D", "amount"]]) slider(list, MIX, p, by(n), label, what);
  box.append(more);
}
function sound(p) {
  if (conds === p) { chooser(p); return; }
  const box = cells[p].knobs, v = drum(p) ? track[p] : p - 2, t = SOUND[p];
  box.textContent = "";
  box.append(el("b", "", drum(p) ? `${DRUMS[p][v]} sound` : `${NAMES[p]} sound`));
  for (const k of knobsOf(t, v)) slider(box, t, v, k.i, nameOf(k), /^(Rev|Dly)$/.test(k.name) ? "amount" : k.name === "Pan" ? "sides" : "");
  if (drum(p) && pats[p]?.own.length) {
    const l = el("div", "count"), n = ownSteps(p, v), less = el("button", "key", "\u2212"), more = el("button", "key", "+"), as = el("button", "key follow", `Same as the ${NAMES[p]}`), t = el("label", "", "Steps");
    const by = (d) => { const to = lenOf(p, v) + d; if (to >= 1 && to <= 64) setOwn(p, v, to); };
    less.setAttribute("aria-label", "One step less"); more.setAttribute("aria-label", "One step more");
    less.addEventListener("click", () => by(-1)); more.addEventListener("click", () => by(1));
    as.dataset.p = p; as.dataset.v = v;
    as.addEventListener("click", () => setOwn(p, v, 0));
    t.append(n); l.append(t, less, more, as); box.append(l); lengths();
  }
  if (drum(p)) { const both = el("div", "both"); both.append(...muteSolo(p, v, "Mute", "Solo")); box.append(both); quiet(); }
  mixer(p, box);
  if (drum(p)) cells[p].rows.forEach((r, i) => { if (i < ACC) r.name.setAttribute("aria-pressed", i === v); });
}
function effects() {                                     // what all the parts share: fxbus.h's and mixer.h's numbers
  const box = $("fx"), set = (...a) => rack(fm, 43, ...a);
  box.textContent = "";
  const group = (name) => { const g = el("div", "knobs"); g.append(el("b", "", name)); box.append(g); return g; };
  const d = group("Delay");
  slider(d, 4, 0, 8, "Time"); slider(d, 4, 0, 9, "Repeats"); slider(d, 4, 0, 10, "Tone");
  // the FM-1's TAPE knob is three: itself, tape or digital, and how worn (ui.c, R_TAPE)
  slider(d, 4, 1, 0, "Tape", "amount", (v) => { set(4, 1, 0, v); set(4, 0, 13, v >= 16 ? 1 : 0); if (v >= 16) set(4, 0, 14, Math.floor((v - 16) * 127 / 111)); });
  slider(d, 4, 0, 12, "Low cut"); slider(d, 4, 1, 1, "Side to side", "amount"); slider(d, 4, 0, 11, "Delay volume", "amount");
  slider(d, 4, 5, 2, "Bass", "swing"); slider(d, 4, 5, 4, "Middle", "swing"); slider(d, 4, 5, 5, "Treble", "swing");   // DELAY EQ: its return's strip (engine.h, FX_RET_V + RET_B)
  const r = group("Reverb");
  slider(r, 4, 0, 4, "Length"); slider(r, 4, 0, 5, "Tone"); slider(r, 4, 0, 6, "Low cut"); slider(r, 4, 0, 7, "Reverb volume", "amount");
  const m = group("The whole mix");
  // the FM-1's own DRIVE (ui.c): at 0 there is no distortion, and the first turn up chooses SAT
  dist = ask(42, 4, 0)[6 + 1];
  slider(m, 4, 0, 2, "Drive", "drive", (v) => { const to = v ? dist || 3 : 0; if (to !== dist) set(4, 0, 1, dist = to); set(4, 0, 2, v); }); slider(m, 6, 0, 12, "Compressor", "amount"); slider(m, 6, 0, 6, "Pump", "amount"); slider(m, 6, 0, 7, "Pump follows"); slider(m, 6, 0, 13, "Filter", "filter");
}

// ------------------------------------------------------------ what the firmware says by itself
function take(list) {
  for (const f of list) {
    if (f[0] === 59) { if (f.slice(1).some((v, p) => v !== heads[p])) { heads = f.slice(1); if (pats.length) paint(); } }
    else if (f[0] === 57) {
      const pat = f.slice(5, 10), moved = state && pat.some((v, p) => v !== state.pat[p]);
      const m = f.slice(12, 17).reduce((a, v, i) => a + v * 2 ** (7 * i), 0);
      const num = (from, n) => f.slice(from, from + n).reduce((a, v, i) => a + v * 2 ** (7 * i), 0);
      state = { playing: !!f[1], bpm: (f[3] | f[4] << 7) / 10, pat, muted: m, voices: num(17, 4), solos: num(21, 4) };
      if (document.activeElement !== $("bpm")) $("bpm").value = Math.round(state.bpm);
      $("play").classList.toggle("on", state.playing);
      $("play").firstElementChild.textContent = state.playing ? "Stop" : "Play";
      quiet();
      view?.state();
      if (moved) all();
    } else if (f[0] === 60 && !hand && pats.length) {
      const p = f[1], now = read(p);
      if (JSON.stringify(now) !== JSON.stringify(pats[p])) { 
        if (JSON.stringify({ ...now, vel: 0 }) !== JSON.stringify({ ...pats[p], vel: 0 }) || performance.now() - turned > 1500) { undo.push(copy()); redo = []; }     // one turn of the velocity knob is one undo
        turned = performance.now();
        pats[p] = now; if (bass(p)) fit(p); changed(); buttons(); paint();
        if (conds === p && !before) chooser(p);
      }
    } else if (f[0] === 56) {
      if (f[1] === 4 && f[2] === 0 && f[3] === 1) { dist = f[4]; document.querySelector('[data-k="4.0.2"]')?.show?.(); }
      document.querySelectorAll(`[data-k="${f[1]}.${f[2]}.${f[3]}"]`).forEach((c) => { if (c !== document.activeElement && !c.held) { c.value = f[4]; c.show?.(); } });
      changed();
    }
  }
}
const BIT = [0, 11, 22, 23], KIT = [25, 26];         // sequencer.h MUTE_*, SOLO_KIT
const mutedPart = (p) => state.muted >> BIT[p] & 1;
const soloedPart = (p) => state.solos >> (KIT[p] ?? BIT[p]) & 1;
function silent(p, v) {                                  // as seq_silent: with a solo on, only what is soloed plays
  const b = BIT[p] + v;
  if (!state.solos) return (state.muted | state.voices) >> b & 1;
  if (!drum(p)) return !(state.solos >> b & 1);
  if (state.solos >> BIT[p] & 2047) return !(state.solos >> b & 1);
  return soloedPart(p) ? state.voices >> b & 1 : 1;
}
function quiet() {
  cells.forEach((c, p) => {
    c.mute.setAttribute("aria-pressed", String(!!mutedPart(p)));
    c.solo.setAttribute("aria-pressed", String(!!soloedPart(p)));
    c.part.classList.toggle("off", !!(drum(p) ? DRUMS[p].every((_, v) => v === ACC || silent(p, v)) : silent(p, 0)));
    for (const r of c.rows) r.row.classList.toggle("quiet", drum(p) && r.key !== ACC ? !!silent(p, r.key) : c.part.classList.contains("off"));
  });
  document.querySelectorAll(".ms").forEach((b) => b.setAttribute("aria-pressed", String(!!((b.classList.contains("mute") ? state.voices : state.solos) >> b.dataset.bit & 1))));
}
function all() { pats = NAMES.map((_, p) => read(p)); if (pats[0].own.length && !cells[0].grid.classList.contains("lens")) { rows(0); rows(1); if (!view) document.querySelectorAll(".p0 .side p, .p1 .side p").forEach((t) => t.append(" Each drum can have its own number of steps, at the end of its row.")); } if (pats[2].vel.length && !view && !cells[2].rows.some((r) => r.key === "vel")) {
    rows(2); rows(3);
    document.querySelectorAll(".part:not(.fx) .side").forEach((s, p) => { const t = s.querySelector("p") ?? s.appendChild(el("p")); t.append(" Hold Alt (Option on a Mac) and drag up or down on a step for its velocity."); });
  }
  fit(2); fit(3); whichBar(); if (conds >= 0) conditions(-1); paint(); }
function whichBar() {
  const n = barsShown = bars();
  bar = Math.min(bar, n - 1);
  $("which").replaceChildren(...(n < 2 ? [] : Array.from({ length: n }, (_, i) => {
    const b = el("button", "key", view ? String(i + 1) : `Bar ${i + 1}`);
    b.setAttribute("aria-label", `Bar ${i + 1}`);
    b.setAttribute("aria-pressed", String(i === bar));
    b.addEventListener("click", () => { bar = i; picked = null; whichBar(); if (conds >= 0) chooser(conds); paint(); });
    return b;
  })));
}
$("bars").addEventListener("change", (e) => edit(() => {
  const n = +e.target.value * 16;
  pats.forEach((pt, p) => {                  // longer: the bars there are play again, to be changed from there
    const w = { len: n, steps: structuredClone(pt.steps), cond: structuredClone(pt.cond), own: pt.own.map(() => 0), locks: structuredClone(pt.locks), vel: structuredClone(pt.vel) }, from = Math.ceil(pt.len / 16) * 16;
    for (let i = from; i < n; i++) if (drum(p)) w.steps.forEach((r) => { r[i] = r[i % from]; }); else w.steps[i] = [...w.steps[i % from]];
    for (let i = from; i < n; i++) [...w.cond, ...w.vel, ...Object.values(w.locks)].forEach((r) => { r[i] = r[i % from]; });
    write(p, w);
  });
  whichBar();
}));
$("bpm").addEventListener("change", (e) => { const v = Math.round(Math.min(240, Math.max(40, +e.target.value || 125)) * 10); e.target.value = v / 10; rack(fm, 49, 3, v & 127, v >> 7); changed(); });
$("swing").addEventListener("input", (e) => { fm.x.web_set_swing(+e.target.value); changed(); });
$("undo").addEventListener("click", () => step(undo, redo));
$("redo").addEventListener("click", () => step(redo, undo));

// ------------------------------------------------------------ running it
const pixels = new ImageData(240, 240), px = new Uint32Array(pixels.data.buffer), small = document.createElement("canvas");
small.width = small.height = 240;
let blits = -1, btn = 0, keys = 0;
const input = {
  touch: sounds,
  button(b, down) { sounds(); btn = down ? btn | 1 << b : btn & ~(1 << b); fm?.buttons(btn); },
  key(i, down) { sounds(); keys = down ? keys | 1 << i : keys & ~(1 << i); fm?.keybed(keys); },
  turn(r, n) { fm?.turn(r, n); },
  volume(v) { volume = v; if (gain) gain.gain.value = v * v * 2; },
};
const device = (fingers ? drawDeck : drawDevice)($("fm1"), input);
let asking = -1;                                         // a skin chosen on the page, until the FM-1 wears it
function follow() {                                      // one chosen on the FM-1, with GLO: the page wears it too
  const on = fm.skin;
  if (on === asking) asking = -1;
  else if (on !== worn() && asking < 0) put(on, { said: false });
  if (worn() & 3) live({ around: fm.around() }, state.playing && ac?.state === "running");
}
function look() {
  const l = fm.lights();
  device.lights(l.b, l.k, l.d);
  if (fm.blits === blits) return;
  blits = fm.blits;
  const fb = fm.frame();
  for (let i = 0; i < fb.length; i++) {
    const v = (fb[i] >> 8 | fb[i] << 8) & 0xFFFF, r = v >> 11, g = v >> 5 & 63, b = v & 31;
    px[i] = 0xFF000000 | (b << 3 | b >> 2) << 16 | (g << 2 | g >> 4) << 8 | (r << 3 | r >> 2);
  }
  small.getContext("2d").putImageData(pixels, 0, 0);
  device.show(small);
}
let busy = 0;                                            // ms spent on making sound
function sounds() {                                      // from the first press on, the sound drives the firmware
  if (ac) { ac.resume(); return; }
  const steady = way() === "steady", mine = ac = openAudio(() => ac === mine, steady ? "playback" : "interactive");      // Android's quick output crackles on some phones
  gain = ac.createGain();
  gain.gain.value = volume * volume * 2;
  gain.connect(new DynamicsCompressorNode(ac, { threshold: -3, ratio: 20, attack: .002, release: .1, knee: 0 })).connect(ac.destination);
  const make = (n) => { const t = performance.now(); fm.render(n); busy += performance.now() - t; return fm.sound(n); };                            // on the page's thread, where the grid can reach the firmware
  // the steady output takes the sound in larger pieces: the reserve holds two of them
  reserve(ac, make, Math.max(view ? 3072 : 2048, steady ? 4096 : 0, Math.ceil(ac.baseLatency * 44100) * 2 || 0)).catch(() => {                                    // no audio thread here: straight from the page, in large pieces
    const n = mine.createScriptProcessor(4096, 0, 2);
    n.onaudioprocess = ({ outputBuffer: o }) => { for (let at = 0; at < o.length; at += 1024) { const [l, r] = make(1024); o.getChannelData(0).set(l, at); o.getChannelData(1).set(r, at); } };
    return n;
  }).then((n) => { if (ac !== mine) return; sounds.node = n; n.connect(gain); });
}
installer($("app"), (text, b) => { told(text); $("told").append(b); });
soundCheck($("hear"), {
  playing: () => state.playing, play: (on) => { sounds(); rack(fm, 49, on ? 1 : 0); },
  restart() { if (!ac) return; const old = ac; sounds.node?.stop?.(); sounds.node = ac = null; old.close(); sounds(); },
  get sound() { return { ac, node: sounds.node, busy }; },
});
let last = performance.now(), watched = 0, drawn = 0;
function tick(now) {
  if (!sounds.node || ac.state !== "running") fm.run(Math.min(60, now - last));
  last = now;
  take(frames(fm));
  if (now - watched > 200) { watched = now; watch(); }
  if (now - drawn > 32) { drawn = now; follow(); }
  if (!view || view.panel()) look();
  keepDraft();
  requestAnimationFrame(tick);
}
$("play").addEventListener("click", () => { sounds(); rack(fm, 49, state.playing ? 0 : 1); });
addEventListener("keydown", (e) => {
  if (e.key === " " && !e.target.closest("input,select,button,.hit")) { e.preventDefault(); $("play").click(); }
  if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "z") { e.preventDefault(); step(...(e.shiftKey ? [redo, undo] : [undo, redo])); }
});

async function load(saved) {
  const next = await FM1.load(wasm.slice(0));
  next.boot(unpack(saved));
  next.wear(worn());
  next.script(["tap SEQ"]);                            // on STEPS, so that the FM-1's keys write into the grid
  next.run(300);
  fm = next;
  state = null; hand = null; undo = []; redo = []; bar = 0; pats = []; blits = -1;
  take(rack(fm, 51, 5));
  while (!state) { fm.run(20); take(frames(fm)); }
  all(); buttons();
  $("swing").value = fm.x.web_swing();
  NAMES.forEach((_, p) => sound(p));
  effects();
  view?.fresh();
}
$("reset").addEventListener("click", async () => { const g = pack(save(fm)); await load(built.saved); changed(); told("This is the site's groove again."); const b = el("button", "key", "Bring mine back"); b.addEventListener("click", async () => { await load(g); changed(); told("Your pattern is back."); }); $("told").append(" ", b); });

if (fingers) view = studio({
  NAMES, DRUMS, PITCH, ACC, NOTE, TIE, ACCENT, SLIDE, MIX, drum, bass, cells, cell, lit, at, past, set, begin, end, edit, paint, sound, sounds, slider, knobsOf, pick, conditions, input, told,
  mute: (p, on) => rack(fm, 53, p, 127, on), solo: (p, on) => rack(fm, 55, p, 127, on), mutedPart, soloedPart,
  hit: (kit, v) => { if (!state.playing) fm.x.web_hit(kit, v); }, note: (b, n) => { if (!n || !state.playing) fm.x.web_note(b, n); },
  back: (p) => { write(p, before[p]); before = null; },
  tempo: (v) => { rack(fm, 49, 3, v * 10 & 127, v * 10 >> 7); changed(); },
  get state() { return state; }, get pats() { return pats; }, get conds() { return conds; }, get picked() { return picked; }, get heads() { return heads; }, get bar() { return bar; },
  get track() { return track; }, set hand(h) { hand = h; }, get hand() { return hand; },
});
build();
view?.build();
if (!view) for (const [name, q] of [["u909", ".p0"], ["u808", ".p1"], ["u303", ".p2"], ["punch", ".p3"], ["effects", ".fx"], ["manual", ".panel"]]) { const d = el("div"); d.dataset.edge = name; document.querySelector(q).before(d); }
startSkins({ told(iface) { if (fm) { asking = iface; fm.wear(iface); } } });
skinChooser($("pick"), { small: true, root: "../" });
try {
  wasm = await fetch("../reborn-1.wasm").then((r) => { if (!r.ok) throw new Error("reborn-1.wasm " + r.status); return r.arrayBuffer(); });
  let draft = null;
  try { draft = JSON.parse(localStorage.getItem(DRAFT)); } catch { /* none */ }
  await load(draft ?? built.saved);
  if (!view) told(draft ? "This is your pattern from last time." : "This is the groove on the site. Change anything, and it plays as you go.");
  requestAnimationFrame(tick);
} catch (e) { told(`The firmware didn't load (${e.message}). Reload the page.`); }

