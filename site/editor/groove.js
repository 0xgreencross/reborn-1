// SPDX-License-Identifier: GPL-3.0-only
// The site's groove: a saved ReBorn-1 project, and the shape of some bars of each USB channel, which the firmware plays
// into it. Used by the editor in the browser and by tools/groove.mjs.
import { FM1 } from "../src/fm1.js";

const CHANNELS = { "303A": 2, "303B": 3, 808: 4, 909: 6, FX: 8 }, BINS = 720;

// a rack protocol request (open/web/rack/PROTOCOL.md): every frame that came back, [cmd, args..]
export function rack(fm, ...a) {
  const x = fm.x;
  new Uint8Array(x.memory.buffer, x.web_sysex_in(), 64).set(a);
  x.web_rack(a.length);
  return frames(fm);
}
export function frames(fm) {
  const x = fm.x, out = [];
  let f = null;
  for (const v of new Uint8Array(x.memory.buffer, x.web_rack_buf(), x.web_rack_len())) {
    if (v === 0xF0) f = []; else if (v === 0xF7) { out.push(f.slice(3)); f = null; } else if (f) f.push(v);
  }
  x.web_rack_clear();
  return out;
}

// the project as it is now, saved by the firmware: { object: bytes }
export function save(fm) {
  const x = fm.x, rc = x.web_save(), store = {};
  if (rc) throw new Error("the project didn't save (" + rc + ")");
  for (let i = 0; i < x.web_nobj(); i++) {
    const n = x.web_store_len(i);
    if (n >= 0) store[i] = new Uint8Array(x.memory.buffer, x.web_store(i), n).slice();
  }
  return store;
}

const toText = (b) => btoa(String.fromCharCode(...b)), toBytes = (s) => Uint8Array.from(atob(s), (c) => c.charCodeAt(0));
export const pack = (store) => Object.fromEntries(Object.entries(store).map(([k, b]) => [k, toText(b)]));
export const unpack = (saved) => Object.fromEntries(Object.entries(saved).map(([k, s]) => [k, toBytes(s)]));

// the drums' own lengths, after the steps in a PATTERN_GET's answer from its length on; none from a firmware without them
export const ownLengths = (r) => r.slice(124, 135);
// how many bars the parts take to come round together: four, or more if their lengths differ, and 16 at most
const TICKS = [6, 4, 3, 8], BAR = 96, PINGPONG = 2;       // sequencer.c TICKS_PER_STEP, by rate; pattern.h DIR_*
const gcd = (a, b) => (b ? gcd(b, a % b) : a);
export function cycle(parts) {                           // [len, rate, dir] of the 909, 808, 303s and drums with a length of their own
  const all = parts.reduce((n, [len, rate, dir]) => { const t = (dir === PINGPONG && len > 1 ? 2 * len - 2 : len) * TICKS[rate & 3]; return n / gcd(n, t) * t; }, BAR) / BAR;
  return Math.min(16, all * Math.ceil(4 / all));
}
// plays it once, in a firmware of its own: { saved, bpm, bars, loop (seconds), peaks }
export async function capture(wasm, store) {
  const fm = await FM1.load(wasm), x = fm.x;
  fm.boot(store);
  fm.run(200);
  rack(fm, 51, 1);
  fm.run(60);
  const st = frames(fm).find((f) => f[0] === 57), bpm = (st[3] | st[4] << 7) / 10;
  const bars = cycle([0, 1, 2, 3].flatMap((p) => {
    const r = rack(fm, 47, p, st[5 + p]).find((f) => f[0] === 47).slice(3), part = r.slice(0, 3);
    const own = p < 2 ? ownLengths(r).filter((n, v) => n && r.slice(4 + 10 * v, 14 + 10 * v).some(Boolean)) : [];
    return [part, ...own.map((n) => [n, part[1], 0])];
  })), loop = bars * 240 / bpm;
  const got = Object.fromEntries([...Object.keys(CHANNELS), "MAIN"].map((k) => [k, []]));
  fm.script(["tap PLAY"]);
  x.web_peaks_clear();
  let at = 0, total = 0;
  for (let i = 0; i < BINS; i++) {
    let lo = 0, hi = 0;
    for (const end = (i + 1) * loop * 44100 / BINS; at < end;) {
      const n = Math.min(1024, Math.ceil(end - at));
      fm.render(n);
      const [l, r] = fm.sound(n);
      for (let k = 0; k < n; k++) { const v = (l[k] + r[k]) / 2; if (v < lo) lo = v; if (v > hi) hi = v; }
      at += n;
    }
    got.MAIN.push(lo, hi);
    total = Math.max(total, hi, -lo);
    const p = new Float32Array(x.memory.buffer, x.web_peaks(), 20);
    for (const [k, c] of Object.entries(CHANNELS)) got[k].push(p[c * 2], p[c * 2 + 1]);
    x.web_peaks_clear();
  }
  const peaks = {};
  for (const [k, v] of Object.entries(got)) {
    const m = v.reduce((a, b) => Math.max(a, Math.abs(b)), 0);
    peaks[k] = v.map((s) => (m ? Math.round(s / m * 100) : 0));
  }
  return { saved: pack(store), bpm, bars, loop, peaks, silent: total < .001 };
}
