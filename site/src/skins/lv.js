// SPDX-License-Identifier: GPL-3.0-only
// LEVEL ONE on the page: one colour in four shades, and the whole page is a level that the four machines run through.
import { clamp, hash, lerp, made, mod, out3, ramp, wordmark } from "./art.js";

const hsl = (h, s, l) => { const f = (n) => { const k = (n + h / 30) % 12, a = s * Math.min(l, 1 - l); return Math.round(255 * (l - a * Math.max(-1, Math.min(k - 3, 9 - k, 1)))); }; return "#" + [f(0), f(8), f(4)].map((v) => v.toString(16).padStart(2, "0")).join(""); };
const INKS = [["Mint", 150, .6], ["Green", 118, .7], ["Lime", 80, .8], ["Yellow", 54, .9], ["Amber", 38, 1], ["Orange", 22, 1], ["Red", 2, .9], ["Rose", 340, .8], ["Pink", 318, .75], ["Violet", 278, .7],
  ["Indigo", 248, .75], ["Blue", 218, .85], ["Sky", 198, .8], ["Teal", 176, .7], ["Sand", 40, .35], ["White", 0, 0]];
const shades = (i) => { const [, h, s] = INKS[i]; return [hsl(h, s * .9, .055), hsl(h, s * .85, .2), hsl(h, s, .47), hsl(h, Math.min(1, s * 1.1), .84)]; };
let P = shades(0);

// the four runners, 9 x 10: a robot (909), a bear (808), a cat (303A), a bird (303B). # body, o hole, two pairs of legs
const RUN = [
  [["..#####..", "..#o#o#..", "..#####..", "...###...", ".#######.", "#.#####.#", "#.#o#o#.#", "..#####.."], ["..#...#..", ".##...##."], ["...#.#...", "..##.##.."]],
  [[".##...##.", ".#######.", "##o###o##", "#########", "###ooo###", "####o####", "#########", ".#######."], ["..#...#..", ".##...##."], ["...#.#...", "..##.##.."]],
  [[".#.....#.", ".##...##.", ".#######.", ".#o###o#.", ".#######.", "..##o##.#", "..#####.#", "..######."], ["..#...#..", ".##...##."], ["...#.#...", "..##.##.."]],
  [["..####...", ".######..", ".##o##o#.", ".#####ooo", ".######..", "#######..", "########.", ".######.."], ["..#..#...", "..##.##.."], ["...##....", "...####.."]],
];
const ZZ = ["###", "..#", ".#.", "#..", "###"];
export function runner(a, p, x, y, leg, k = 1, off) {
  const [b, l0, l1] = RUN[p], r = [...b, ...(leg & 1 ? l1 : l0)], c = off ? P[1] : P[3], grow = (l) => (k === 1 ? l : l.flatMap((q) => Array(k).fill([...q].map((s) => s.repeat(k)).join(""))));
  const full = grow(r.map((q) => q.replaceAll("o", "#"))), body = grow(r.map((q) => q.replaceAll("o", ".")));
  for (const [i, j] of [[-1, 0], [1, 0], [0, -1], [0, 1]]) a.mask(x + i * k, y + j * k, full, P[0]);
  a.mask(x, y, full, P[0]);
  a.mask(x, y, body, c);
}
function bricks(a, x, y, w, h, f = P[2], m = P[1], bw = 7, bh = 6) {        // a wall
  a.rect(x, y, w, h, f);
  for (let j = bh - 1; j < h; j += bh) a.rect(x, y + j, w, 1, m);
  for (let j = 0; j < h; j += bh) for (let i = bw - 1 + (j / bh & 1) * 3 - bw; i < w; i += bw) if (i >= 0) a.rect(x + i, y + j, 1, Math.min(bh, h - j), m);
}
const ground = (a, y, h) => { bricks(a, 0, y, a.w, h, P[1], P[0]); a.rect(0, y, a.w, 1, P[3]); a.rect(0, y + 1, a.w, 1, P[2]); };
const stars = (a, h, t, n = a.w / 4) => { for (let i = 0; i < n; i++) { const k = hash(i, 3), tw = hash(i, Math.floor(t * 1.5 + k * 9)); a.rect(hash(i, 5) * a.w, hash(i, 8) * h, 1, 1, k > .7 && tw > .3 ? P[2] : P[1]); } };
const coin = (a, x, y, t) => { const w = [5, 3, 1, 3][Math.floor(t * 8) & 3]; a.slab(x - (w >> 1), y, w, 6, P[3], w > 2 ? 1 : 0); if (w > 3) a.rect(x, y + 2, 1, 2, P[2]); };
const crate = (a, x, y, s, now) => { a.rect(x, y - s, s, s, now ? P[3] : P[2]); a.rect(x + 1, y - s + 1, s - 2, s - 2, P[0]); for (let i = 2; i < s - 2; i++) { a.rect(x + i, y - s + i, 1, 1, P[2]); a.rect(x + s - 1 - i, y - s + i, 1, 1, P[2]); } };

let word, bumps = Array(8).fill(-9), coins = [], sky;
const lane = (a, L, p, G, tall) => {                                        // one part's pattern as a stretch of the level
  const sw = a.w / 16, row = L.rows[p], off = L.off(p), at = L.pos(p), now = Math.floor(at);
  a.rect(0, G, a.w, 1, P[off ? 1 : 3]);
  for (let i = 0; i < 16; i++) a.rect(i * sw + 1, G + 1, sw - 2, 2, i & 3 ? P[1] : P[off ? 1 : 2]);
  const top = Array(17).fill(0);
  for (let i = 0; i < 16; i++) {
    const [k, h, len, fl] = row.slice(i * 4, i * 4 + 4), x = Math.round(i * sw), hot = L.playing && i === now;
    if (!k) continue;
    if (p > 1) {
      const y = G - 5 - Math.round(h / 255 * (tall - 12)), w = Math.min(16 - i, len) * sw - 3;
      if (fl & 2 && i < 15 && row[i * 4 + 4]) { const y1 = G - 5 - Math.round(row[i * 4 + 5] / 255 * (tall - 12)); a.thick([[x + w, y + 1], [x + sw + 2, y1 + 1]], P[off ? 1 : 2], 2); }
      a.slab(x + 1, y, w, 4, P[off ? 1 : hot ? 3 : 2]);
      a.rect(x + 2, y, w - 2, 1, P[off ? 1 : 3]);
      if (fl & 1) { a.rect(x + 3, y - 8, 1, 8, P[off ? 1 : 3]); a.rect(x + 4, y - 8, 4, 4, P[off ? 1 : 3]); }
      for (let q = i; q < Math.min(16, i + len); q++) top[q] = G - y;
    } else {
      const w = Math.min(14, Math.floor(sw) - 3), x1 = Math.round(x + (sw - w) / 2);
      if (k & 1) { bricks(a, x1, G - 17, w, 17, P[off ? 1 : hot ? 3 : 2], P[off ? 0 : hot ? 2 : 1], 7, 6); a.rect(x1, G - 17, w, 1, P[off ? 1 : 3]); top[i] = 17; }
      else if (k & 6) { crate(a, x1 + 1, G, Math.min(11, w), hot); top[i] = 11; }
      if (k & 8 && !off) { if (!(hot && at % 1 > .1)) coin(a, Math.round(x + sw / 2), G - tall + (hot ? -2 : 0), L.t + i / 5); }
    }
  }
  if (off) { const x = Math.round(a.w * .46); runner(a, p, x, G - 10, 0, 1, 1); const z = L.t * .6 % 1; a.mask(x + 11, G - 14 - z * 6, ZZ, P[2]); return; }
  const x = L.playing ? at * sw : (L.t * 26 + p * 90) % (a.w + 30) - 15, i = clamp(Math.floor(x / sw + .35), 0, 15), f = mod(x / sw + .35, 1), next = top[Math.min(15, i + 1)];
  const y = lerp(top[i], Math.max(next, top[i]), ramp(f, .55, .95)) + (next || top[i] ? Math.sin(ramp(f, .3, 1) * 3.14) * 4 : 0);
  runner(a, p, x, G - 10 - y, L.t * 10 | 0);
};
const roofs = (a, L, y0) => {                                              // the sound is a city at night
  const n = Math.floor(a.w / 9);
  for (let i = 0; i < n; i++) {
    const e = L.playing ? L.lev[[0, 1, 2, 3][Math.floor(i / n * 4)]] : .3, h = 6 + Math.round((hash(i, 2) * .55 + .45 * e * (.6 + hash(i, Math.floor(L.t * 8)) * .7)) * (y0 - 8)), x = i * 9;
    a.rect(x, y0 - h, 8, h, P[1]);
    a.rect(x, y0 - h, 8, 1, P[2]);
    for (let j = 3; j < h - 2; j += 4) for (let k = 0; k < 2; k++) if (hash(i * 9 + k, j + Math.floor(L.t / 3 + hash(i, j) * 9)) > .5) a.rect(x + 2 + k * 3, y0 - h + j, 2, 2, P[3]);
  }
};
const climber = (a, L, p, x, y0, y1) => {                                  // a ladder with somebody on it
  a.rect(x, y0, 2, y1 - y0, P[2]); a.rect(x + 12, y0, 2, y1 - y0, P[2]);
  for (let y = y0 + 3; y < y1; y += 5) a.rect(x + 2, y, 10, 1, P[1]);
  const q = Math.abs(mod(L.t / 9, 2) - 1), y = lerp(y0 - 9, y1 - 11, q);
  runner(a, p, x + 3 + (Math.floor(L.t * 6) & 1), y, L.t * 6 | 0);
};

export const lv = {
  id: "lv", colours: INKS.map((k) => k[0]), flip: true, swatch: (i) => shades(i)[2],
  palette(hue, flip) { const s = shades(hue); return flip ? s.reverse() : s; },
  use(hue, flip) { P = this.palette(hue, flip); sky = null; return { p0: P[0], p1: P[1], p2: P[2], p3: P[3] }; },
  lane: (i) => (i & 1 ? P[2] : P[3]),
  markHeight: (w) => Math.round(w * (w < 200 ? .3 : .165)) + 18,
  // the page's top: r = where the wordmark, the FM-1 and the words are, in art pixels
  hero(a, L, r) {
    const G = r.mark.y + r.mark.h, h = r.mark.h - 14;
    if (!word || word.for !== r.mark.w + "/" + h) { word = wordmark(r.mark.w, h, 3, 2); word.for = r.mark.w + "/" + h; }
    a.rect(0, 0, a.w, a.h, P[0]);
    stars(a, G, L.t, a.w / 3);
    const mr = Math.round(h * .62), mx = Math.round(r.mark.x + r.mark.w * .77), my = Math.round(G - h * .82), hit = L.lev[0];
    a.disc(mx, my, mr + 5 + hit * 5, P[1]); a.disc(mx, my, mr + 2 + hit * 2, P[0]); a.disc(mx, my, mr, P[2]); a.disc(mx - mr * .12, my - mr * .12, mr * .84, P[3]);
    for (const [x, y, q] of [[-.35, -.3, .2], [.25, -.45, .12], [.3, .1, .16], [-.1, .3, .1], [-.55, .2, .09]]) a.disc(mx + x * mr, my + y * mr, Math.max(1, q * mr), P[2]);
    const roll = L.t * 5 + (L.scroll || 0);
    for (const [n, hh, f, am, ph] of [[0, h * .5, .03, h * .24, .6], [1, h * .3, .061, h * .13, 2.1]]) for (let x = 0; x < a.w; x++) {
      const X = x + roll * (n ? 1 : .45), y = Math.round(G - (hh + am * Math.sin(X * f + ph) + am * .4 * Math.sin(X * f * 2.3 + ph * 3)));
      a.rect(x, y, 1, G - y, n ? P[0] : P[1]); a.rect(x, y, 1, 1, P[n ? 1 : 2]);
    }
    // the name, built of bricks; a letter hops when it is hit
    const ox = r.mark.x + ((r.mark.w - word.w) >> 1), top = [];
    word.g.forEach((g, i) => {
      const d = L.t - bumps[i], up = (d < .34 ? Math.sin(d / .34 * 3.14) * 7 : 0) + (L.playing ? Math.max(0, hit - .35) * 5 * Math.max(0, Math.sin(L.t * 9 - i * .7)) : 0), x = ox + word.x[i], y = Math.round(G - h - up), lit = d < .34;
      top.push(y);
      wall[i] = wall.for === word.for + P.join() ? wall[i] : letter(g);
      for (const [q, w] of [[2, 1], [-1, 0], [1, -1]]) a.c.drawImage(wall[i].dark, x + q, y + w);
      a.c.drawImage(lit ? wall[i].lit : wall[i].on, x, y);
    });
    wall.for = word.for + P.join();
    ground(a, G, 13);
    // the FM-1 stands on a ledge, and somebody comes and goes
    const f = r.fm1, y = Math.round(f.y + f.h + 5);
    bricks(a, f.x - 4, y, f.w + 8, 12, P[2], P[0]); a.rect(f.x - 4, y, f.w + 8, 1, P[3]);
    if (a.w - f.x - f.w > 14) climber(a, L, 1, Math.round(f.x + f.w + 1), G + 1, y + 12);
    coins = coins.filter((c) => L.t - c.t < .9);
    for (const c of coins) { const d = L.t - c.t; coin(a, c.x, c.y - Math.sin(Math.min(1, d / .6) * 2.2) * 26, L.t * 2); }
    // the four, in the order they run
    const span = r.mark.w + 90, v = L.playing ? 62 : 38;
    [2, 3, 1, 0].forEach((p, n) => {
      const x = mod(L.t * v - n * 26, span) - 35, X = r.mark.x + x, k = word.x.findIndex((q, i) => X + 5 < ox + q + word.g[i][0].length + word.gap);
      let y = G - 10;
      if (X + 5 > ox && k >= 0) {
        const q = ramp(X + 5, ox + word.x[k] - 2, ox + word.x[k] + 14), tk = top[k] + (k === 6 ? word.g[6].findIndex((l) => l.includes("#")) : 0), prev = k ? top[k - 1] + (k === 7 ? word.g[6].findIndex((l) => l.includes("#")) : 0) : G;
        y = lerp(prev, tk, out3(q)) - 10 - (q < 1 ? Math.sin(q * 3.14) * 7 : 0);
      }
      runner(a, p, X, y, L.t * 11 | 0, 1, L.off(p));
    });
  },
  touch(a, L, x) {                                                         // a letter was hit from below: a coin
    if (!word) return;
    const i = word.x.findIndex((q, k) => x < q + word.g[k][0].length + word.gap);
    if (i < 0) return;
    bumps[i] = L.t;
    coins.push({ t: L.t, x: L.markX + word.x[i] + (word.g[i][0].length >> 1), y: L.markY });
  },
  edge: {                                                                  // what lies between the sections: [height, draw]
    u909: [40, (a, L) => { a.rect(0, 0, a.w, 40, P[0]); stars(a, 24, L.t, a.w / 9); lane(a, L, 0, 30, 28); ground(a, 33, 7); }],
    u808: [40, (a, L) => { a.rect(0, 0, a.w, 40, P[0]); stars(a, 24, L.t, a.w / 9); lane(a, L, 1, 30, 28); ground(a, 33, 7); }],
    u303: [80, (a, L) => { a.rect(0, 0, a.w, 80, P[0]); stars(a, 60, L.t, a.w / 9); lane(a, L, 2, 34, 26); lane(a, L, 3, 70, 26); ground(a, 73, 7); }],
    recording: [46, (a, L) => { a.rect(0, 0, a.w, 46, P[0]); stars(a, 36, L.t, a.w / 9); roofs(a, L, 40); ground(a, 40, 6); }],
    punch: [28, (a, L) => { a.rect(0, 0, a.w, 28, P[0]); ground(a, 20, 8); for (let i = 0; i < a.w / 60; i++) { const x = 20 + i * 60, up = L.playing && (Math.floor(L.pos(0)) >> 2) % 2 === (i & 1) ? 6 : 0; crate(a, x, 20, 11); if (up) coin(a, x + 5, 2, L.t); } runner(a, 0, (L.t * 34) % (a.w + 20) - 10, 10 - (mod(L.t * 34 - 4, 60) > 6 && mod(L.t * 34 - 4, 60) < 34 ? 11 + Math.sin((mod(L.t * 34 - 4, 60) - 6) / 28 * 3.14) * 3 : 0), L.t * 10 | 0); }],
    effects: [34, (a, L) => { a.rect(0, 0, a.w, 34, P[0]); ground(a, 27, 7); for (let i = 0; i < a.w / 44; i++) { const x = 8 + i * 44, h = 8 + (hash(i, 4) * 9 | 0); a.rect(x, 27 - h, 14, h, P[2]); a.rect(x + 2, 27 - h, 2, h, P[3]); a.rect(x - 2, 27 - h - 4, 18, 5, P[2]); a.rect(x, 27 - h - 4, 2, 5, P[3]); const q = Math.sin(L.t * 1.3 + i * 2.2); if (q > .2 && i % 3 === 1) { a.clip(x, 0, 14, 27 - h - 4, () => runner(a, i & 3, x + 3, lerp(27 - h - 3, 27 - h - 14, clamp((q - .2) * 2)), 0)); } } }],
    manual: [34, (a, L) => { a.rect(0, 0, a.w, 34, P[0]); stars(a, 24, L.t, a.w / 9); ground(a, 27, 7); const n = 10, s = Math.min(16, a.w / 14), x0 = Math.round(a.w / 2 - n * s / 2); for (let i = 0; i < n; i++) bricks(a, x0 + i * s, 27 - i * 2, s, i * 2, P[2], P[1], 7, 6); const X = x0 + n * s + 4; a.rect(X, 2, 1, 25, P[3]); a.mask(X + 1, 3, Math.sin(L.t * 5) > 0 ? ["#######", "######.", "#####..", "######.", "#######"] : ["######.", "#######", "######.", "#######", "######."], P[3]); const q = mod(L.t / 5, 1), i = Math.min(n - 1, Math.floor(q * n)); runner(a, 2, x0 + q * n * s - 4, 17 - i * 2 - Math.abs(Math.sin(q * n * 3.14)) * 4, L.t * 9 | 0); }],
    beta: [40, (a, L) => { a.rect(0, 0, a.w, 40, P[0]); stars(a, 30, L.t, a.w / 9); const w = 9; for (let i = 0; i * w * 2 < a.w; i++) bricks(a, i * w * 2, 22, w, 12, P[3], P[2]); a.rect(0, 30, a.w, 10, P[3]); [0, 1, 2, 3].forEach((p) => runner(a, p, a.w * (.2 + p * .19), 20 - Math.abs(Math.sin(L.t * 5 + p)) * 8, 0)); }],
    footer: [30, (a, L) => { a.rect(0, 0, a.w, 30, P[0]); ground(a, 22, 8); [0, 1, 2, 3].forEach((p) => { runner(a, p, a.w * .5 - 34 + p * 18, 12, 0); a.mask(a.w * .5 - 26 + p * 18, 3 - (L.t * .7 + p / 3) % 1 * 3, ZZ, P[1]); }); }],
  },
  over(a, L) {                                                             // now and then all four cross the window
    const t = mod(L.t, 16) - 2, x = t * 70 - 10; if (t < 0 || x > a.w + 120) return;
    [2, 3, 1, 0].forEach((p, n) => { const X = x - n * 24, hop = Math.max(0, Math.sin(X / 34)) * 22; runner(a, p, X, a.h - 24 - hop, L.t * 11 | 0, 2, L.off(p)); coin(a, X + 9, a.h - 50 - hop * .6, hop > 14 ? L.t * 3 : 0); });
  },
  wipe(a, q) {                                                             // a wall goes up, brick by brick
    const bw = 14, bh = 8;
    for (let j = 0; j * bh < a.h; j++) for (let i = -1; i * bw < a.w; i++) {
      const d = (1 - j * bh / a.h) * .7 + hash(i, j) * .12; if (q < .02 || q < d) continue;
      const x = i * bw + (j & 1) * 7, y = j * bh - (1 - out3(ramp(q, d, d + .18))) * 30;
      a.rect(x, y, bw, bh, P[1]); a.rect(x, y, bw - 1, bh - 1, P[2]); a.rect(x, y, bw - 1, 1, P[3]);
    }
    if (q > .9) { const k = 3; [0, 1, 2, 3].forEach((p) => runner(a, p, a.w / 2 - 66 + p * 34, a.h / 2 - 15, 0, k)); }
  },
};
const wall = [];
const letter = (g) => {
  const w = g[0].length, h = g.length, one = (f, m, t) => made(w, h, (a) => {
    a.mask(0, 0, g, f);
    for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) if (g[j][i] === "#") { if (!j || g[j - 1][i] !== "#") a.rect(i, j, 1, 1, t); else if (j % 6 === 5 || (i + ((j / 6 | 0) & 1) * 4) % 8 === 7) a.rect(i, j, 1, 1, m); }
  });
  return { on: one(P[2], P[1], P[3]), lit: one(P[3], P[2], P[3]), dark: made(w, h, (a) => a.mask(0, 0, g, P[0])) };
};
