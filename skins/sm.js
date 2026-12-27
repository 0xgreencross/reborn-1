// SPDX-License-Identifier: GPL-3.0-only
// SECOND SUMMER on the page: an acid house flyer. One huge smiley holds the FM-1 in its mouth, and every section is another flyer.
import { clamp, hash, lerp, made, mod, wordmark } from "./art.js";

const INK = "#120A18", YEL = "#FFE500", SHD = "#FFA300", WHT = "#FFFFFF", HEAT = "#FF3B1F";
// five flyer papers: ground, second ink, third ink
export const PAPER = [["Pink", "#FF2E93", "#7A1FD1", "#19E3E3"], ["Blue", "#1E50FF", "#0B1A8C", "#FF5AC8"], ["Green", "#00C46A", "#00594A", "#FF4FA0"], ["Orange", "#FF6A1A", "#B3123F", "#25D7FF"], ["Ultra", "#5B16C9", "#24075E", "#3CFF8A"]];
let hue = 0, A, B, D;
const paper = (n) => PAPER[(hue + n) % 5];

// a smiley of any size. q 0..1 how happy, look: where the eyes go, o.x: crossed out
export function face(a, x, y, r, q = .7, o = {}) {
  const c = o.c ?? YEL;
  a.disc(x, y, r + (r > 20 ? 2 : 1), INK); a.disc(x, y, r, o.sh ?? SHD);
  a.c.fillStyle = c;
  a.rows(x, y, r, r, (j, x0, x1) => { const w = Math.sqrt(Math.max(0, (r * 1.02) ** 2 - (j + .5 - y + r * .1) ** 2)), e = Math.min(x1, Math.round(x - r * .1 + w)); if (e > x0) a.c.fillRect(x0, j, e - x0, 1); });
  if (r > 14) { a.rect(x - r * .68, y - r * .5, Math.max(2, r * .08), r * .15, WHT); a.rect(x - r * .62, y - r * .63, Math.max(2, r * .08), r * .11, WHT); }
  const ex = r * .34, ey = y - r * .28;
  for (const s of [-1, 1]) {
    const X = x + s * ex + (o.look || 0);
    if (o.x) { const n = Math.max(2, Math.round(r * .16)); for (let i = -n; i <= n; i++) { a.rect(X + i, ey + i, Math.max(1, r * .07), Math.max(1, r * .06), INK); a.rect(X + i, ey - i, Math.max(1, r * .07), Math.max(1, r * .06), INK); } }
    else { a.oval(X, ey, Math.max(.8, r * .12), Math.max(1, r * .25 * (o.shut ? .15 : 1)), INK); if (r > 14 && !o.shut) a.rect(X + r * .02, ey - r * .16, r * .06, r * .08, WHT); }
  }
  const w = Math.round(r * .6), d = r * .5 * q, t = Math.max(1, Math.round(r * .12));
  for (let i = -w; i < w; i++) { const u = 1 - ((i + .5) / w) ** 2, y0 = y + r * .2, b = Math.round(y0 + d * u), up = q > .75 ? Math.round(y0 + d * u * .3) : b; a.rect(x + i, up, 1, b - up + t, INK); }
}
const angles = new Map();
function rays(a, x0, y0, w, h, c1, c2, n, cx, cy, tw) {                    // the sunburst, turned by tw
  const k = [w, h, Math.round(cx), Math.round(cy)].join();
  let m = angles.get(k);
  if (!m) { m = { a: new Float32Array(w * h), i: new ImageData(w, h) }; for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) m.a[j * w + i] = Math.atan2(j + .5 - cy, i + .5 - cx) / 6.28318 + 2; if (angles.size > 12) angles.clear(); angles.set(k, m); m.b = new Uint32Array(m.i.data.buffer); }
  const v = (c) => { const q = parseInt(c.slice(1), 16); return 0xFF000000 | (q & 255) << 16 | (q >> 8 & 255) << 8 | q >> 16; }, p = v(c1), q = v(c2);
  for (let i = 0; i < m.b.length; i++) m.b[i] = Math.floor((m.a[i] + tw) * n * 2) & 1 ? p : q;
  a.c.putImageData(m.i, x0, y0);
}
const balloon = (a, x, y0, y1, c, r, happy, wob) => { for (let y = y0 + r; y < y1; y++) a.rect(x + Math.sin(y / 4 + wob) * 1.2, y, 1, 1, INK); face(a, x, y0, r, happy, { c, sh: c === YEL ? SHD : c }); };
const lane = (a, L, p, H) => {                                             // a drum machine: a balloon for every hit
  const sw = a.w / 16, row = L.rows[p], off = L.off(p), now = Math.floor(L.pos(p)), at = L.pos(p) % 1;
  for (let i = 0; i < 16; i++) {
    const k = row[i * 4], x = Math.round((i + .5) * sw), hot = L.playing && i === now && !off;
    a.rect(i * sw + 2, H - 6, sw - 4, 4, hot ? WHT : i & 3 ? INK : YEL);
    if (!k) continue;
    const bob = Math.sin(L.t * 2 + i) * 1.5 - (hot ? (1 - at) * 7 : 0);
    if (k & 8 && k & 7) { const X = x + 8; a.disc(X, H - 12 + bob, 3, INK); a.disc(X, H - 12 + bob, 2, off ? B : D); }
    if (k & 1) balloon(a, x, H - 34 + bob, H - 6, off ? A : row[i * 4 + 3] || hot ? HEAT : YEL, 9, hot ? 1 : .6, i + L.t);
    else if (k & 6) balloon(a, x, H - 24 + bob, H - 6, off ? A : hot ? WHT : YEL, 6, hot ? 1 : .5, i + L.t);
    else balloon(a, x, H - 15 + bob, H - 6, off ? A : hot ? WHT : D, 4, .5, i);
  }
};
const worm = (a, L, p, y0, h) => {                                         // a 303: its line is an acid worm
  const sw = a.w / 16, row = L.rows[p], pts = [], off = L.off(p);
  for (let i = 0; i < 16; i++) if (row[i * 4]) pts.push([i, (i + .5) * sw, y0 + h - 8 - row[i * 4 + 1] / 255 * (h - 16)]);
  if (!pts.length) return;
  const at = (x) => { let k = pts.findIndex((q) => q[1] > x); if (k < 0) return pts.at(-1)[2]; if (!k) return pts[0][2]; const [, x0, y] = pts[k - 1], [, x1, y1] = pts[k], t = (x - x0) / (x1 - x0), u = t * t * (3 - 2 * t); return y + (y1 - y) * u; };
  const P = [], wob = off ? 0 : L.playing ? 3.5 : 2; for (let x = -10; x <= a.w + 10; x += 2) P.push([x, at(x) + Math.sin(x / 13 - L.t * (L.playing ? 7 : 2.4)) * wob]);
  a.thick(P, INK, 11); a.thick(P, off ? B : p & 1 ? D : SHD, 9); a.thick(P.map(([x, y]) => [x, y - 1]), off ? A : p & 1 ? D : YEL, 6);
  const now = L.playing ? L.pos(p) : mod(L.t * .9, 17), X = now * sw, Y = at(X) + Math.sin(X / 13 - L.t * (L.playing ? 7 : 2.4)) * wob;
  for (const [i, x, y] of pts) if (row[i * 4 + 3] & 1) { a.disc(x, y - 9, 4, INK); a.disc(x, y - 9, 3, HEAT); }
  face(a, X, Y, 9, L.playing ? .5 + L.lev[p] * .5 : .6, { x: off });
};
const crowd = (a, L, H) => {                                               // everybody at once
  for (let row = 0; row < 3; row++) for (let i = -1; i < a.w / 19 + 1; i++) {
    const x = i * 19 + (row & 1) * 9, b = Math.abs(Math.sin(L.t * (L.playing ? 6.2 : 2) + hash(i, row) * 2)) * (L.playing ? 8 : 3), y = 20 + row * 11 - b, c = [YEL, WHT, YEL, D, YEL][(hash(i, row + 7) * 5) | 0];
    if (hash(i, row + 3) > .6) for (const s of [-1, 1]) { a.rect(x + s * 8 - 1, y - 10, 3, 14, INK); a.rect(x + s * 8, y - 9, 1, 13, c); }
    face(a, x, y, 7, .5 + hash(i, row) * .5, { c, sh: c === YEL ? SHD : c });
  }
};
const checks = (a, H, off) => { const s = 5; for (let j = 0; j * s < H; j++) for (let i = -1; i * s < a.w; i++) a.rect(i * s + off, j * s, s, s, (i + j) & 1 ? INK : YEL); };

let word, look = [0, 0], sung = Array(8).fill(-9), blink = 0;
export const sm = {
  id: "sm", colours: PAPER.map((p) => p[0]), swatch: (i) => PAPER[i][1],
  palette(h) { return PAPER[h].slice(1); },
  use(h) {
    hue = h; [, A, B, D] = PAPER[h]; word = null;
    const v = { a: A, b: B, d: D };
    for (let i = 0; i < 5; i++) { const [, x, y, z] = paper(i); v["g" + i] = x; v["h" + i] = y; v["i" + i] = z; }
    return v;
  },
  lane: (i) => [WHT, YEL, SHD, HEAT, D, "#FF5AC8"][i],
  markHeight: (w) => Math.round(w * (w < 200 ? .3 : .17)) + 12,
  hero(a, L, r) {
    const f = r.fm1, cx = f.x + f.w / 2, R = f.w * .57, cy = f.y + f.h * .42, pump = L.lev[0] * 3, h = r.mark.h - 10;
    rays(a, 0, 0, a.w, a.h, A, B, 11, cx, cy, L.t * (L.playing ? .012 : .004) + (L.playing ? (Math.floor(L.pos(0) / 4) & 1) / 44 : 0));
    // the face behind the FM-1
    const rr = R + pump;
    a.disc(cx, cy, rr + 3, INK); a.disc(cx, cy, rr, SHD);
    a.c.fillStyle = YEL;
    a.rows(cx, cy, rr, rr, (j, x0, x1) => { const w = Math.sqrt(Math.max(0, (rr * 1.01) ** 2 - (j + .5 - cy + rr * .07) ** 2)), e = Math.min(x1, Math.round(cx - rr * .07 + w)); if (e > x0) a.c.fillRect(x0, j, e - x0, 1); });
    const ew = R * .13, ey = f.y - R * .235, near = clamp((L.my - ey) / 60, -1, 1), side = clamp((L.mx - cx) / 90, -1, 1);
    look[0] += (side - look[0]) * .15; look[1] += (near - look[1]) * .15;
    if (hash(Math.floor(L.t * 8), 5) > .985) blink = L.t;
    for (const s of [0, 1]) {                                              // the eyes are the two 303s: a high note opens them wide
      const p = 2 + s, X = cx + (s ? 1 : -1) * R * .3 + look[0] * 4, Y = ey + look[1] * 3, note = L.playing ? .72 + L.lev[p] * .45 : 1;
      if (L.off(p)) { const n = Math.round(ew); for (let i = -n; i <= n; i++) { a.rect(X + i - 2, Y + i, 5, 3, INK); a.rect(X + i - 2, Y - i, 5, 3, INK); } continue; }
      a.oval(X, Y, ew, L.t - blink < .12 ? 2 : R * .2 * note, INK);
      if (L.t - blink >= .12) a.rect(X + look[0] * 3 + 1, Y - R * .12 * note + look[1] * 3, ew * .45, R * .07, WHT);
      for (let i = -14; i <= 14; i++) a.rect(X + i, Y - R * .235 - 2 + i * i / 34 - (L.playing ? L.lev[p] * 4 : 0), 1, 3, INK);
    }
    // the mouth: from ear to ear, with the FM-1 between its lips
    const mw = f.w * .53, my = f.y + f.h * .3, mh = f.h * .95 + pump * 2;
    a.rows(cx, my, mw, mh, (j, x0, x1) => { if (j >= my) a.rect(x0, j, x1 - x0, 1, INK); });
    for (const s of [-1, 1]) a.disc(cx + s * (mw - 2), my, 7, INK);
    a.clip(cx - mw, f.y + f.h, 2 * mw, my + mh - f.y - f.h - 2, () => { a.oval(cx, my + mh * 1.12, mw * .45, mh * .33, HEAT); });
    // the name: white, yellow and orange, sung a letter at a time
    if (!word || word.for !== r.mark.w + "/" + h) {
      word = wordmark(r.mark.w - 6, h, 4, 2); word.for = r.mark.w + "/" + h;
      word.img = word.g.map((g) => made(g[0].length + 8, h + 9, (b) => {
        for (const [x, y] of [[1, 1], [3, 1], [2, 0], [2, 2], [3, 3], [4, 5], [5, 7], [4, 4], [5, 6]]) b.mask(1 + x, 1 + y, g, INK);
        b.mask(3, 2, g.map((l, j) => (j < h * .45 ? l : l.replaceAll("#", "."))), WHT);
        b.mask(3, 2, g.map((l, j) => (j >= h * .45 && j < h * .74 ? l : l.replaceAll("#", "."))), YEL);
        b.mask(3, 2, g.map((l, j) => (j >= h * .74 ? l : l.replaceAll("#", "."))), SHD);
      }));
    }
    word.img.forEach((im, i) => { const d = L.t - sung[i], w = Math.sin(L.t * (L.playing ? 7.5 : 2) - i * .75) * (L.playing ? 3 : 1.6) - (d < .4 ? Math.sin(d / .4 * 3.14) * 10 : 0); a.c.drawImage(im, Math.round(r.mark.x + word.x[i]), Math.round(r.mark.y + 4 + w)); });
  },
  touch(a, L, x) { if (word) { const i = word.x.findIndex((q, k) => x < q + word.g[k][0].length + 4); if (i >= 0) sung[i] = L.t; } },
  edge: {
    u909: [50, (a, L) => { rays(a, 0, 0, a.w, 50, ...paper(1).slice(1, 3), 16, a.w / 2, 80, 0); lane(a, L, 0, 50); }],
    u808: [50, (a, L) => { rays(a, 0, 0, a.w, 50, ...paper(3).slice(1, 3), 16, a.w / 2, 80, 0); lane(a, L, 1, 50); }],
    u303: [84, (a, L) => { a.rect(0, 0, a.w, 84, paper(4)[1]); for (let i = 0; i < 16; i += 4) a.rect(i * a.w / 16, 0, 2, 84, paper(4)[2]); worm(a, L, 2, 2, 42); worm(a, L, 3, 40, 42); }],
    recording: [56, (a, L) => {                                            // lasers over the crowd
      a.rect(0, 0, a.w, 56, INK);
      const n = 26; for (let i = 0; i < n; i++) { const e = L.playing ? L.lev[i & 3] : .35, x0 = a.w * (i < n / 2 ? .22 : .78), q = (i % (n / 2)) / (n / 2) - .5 + Math.sin(L.t * .8) * .08, c = [D, A, YEL, HEAT][i & 3]; if (hash(i, Math.floor(L.t * 6)) > .25 + e * .7) continue; a.c.fillStyle = c; for (let y = 0; y < 56; y++) a.c.fillRect(Math.round(x0 + q * y * 7), y, i & 1 ? 1 : 2, 1); }
      crowd(a, { ...L, playing: L.playing }, 56);
    }],
    punch: [15, (a, L) => checks(a, 15, Math.floor(L.t * 12) % 10)],
    effects: [40, (a, L) => { a.rect(0, 0, a.w, 40, paper(2)[1]); const P = (k) => { const p = []; for (let x = -6; x <= a.w + 6; x += 3) p.push([x, 20 + Math.sin(x / 34 + k * 2.1 + L.t * (.6 + k * .2)) * 13]); return p; }; [HEAT, D, YEL].forEach((c, k) => { const p = P(k); a.thick(p, INK, 8); a.thick(p, c, 5); }); }],
    manual: [15, (a, L) => checks(a, 15, -Math.floor(L.t * 12) % 10)],
    beta: [44, (a, L) => { rays(a, 0, 0, a.w, 44, ...paper(0).slice(1, 3), 16, a.w / 2, 70, L.t * .004); const n = Math.round(a.w / 44); for (let i = 0; i < n; i++) { const x = (i + .5) * a.w / n; face(a, x, 24 - Math.abs(Math.sin(L.t * 3 + i * .8)) * 5, 14, i / (n - 1), { c: i / (n - 1) < .2 ? WHT : YEL, sh: i / (n - 1) < .2 ? D : SHD }); } }],
    footer: [44, (a, L) => { a.rect(0, 0, a.w, 44, YEL); crowd(a, L, 44); }],
  },
  wipe(a, q, L) {                                                          // it swells until it is everything, and swallows the page
    const R = Math.hypot(a.w, a.h) / 2 * 1.9 * q * q; if (R < 2) return;
    face(a, a.w / 2, a.h / 2, R, clamp(q * 1.2), {});
  },
  over(a, L) {                                                             // it rains smileys, one for every kick
    const now = L.pos(0) | 0, kick = L.rows[0][now * 4] & 1 && !L.off(0);
    if (now !== was && kick) drops.push({ x: hash(L.t * 97 | 0, 1), r: 6 + hash(L.t * 89 | 0, 2) * 9, c: [YEL, YEL, WHT, D, HEAT][hash(L.t * 83 | 0, 4) * 5 | 0], t: L.t });
    was = now; drops = drops.filter((d) => (d.y = -20 + (L.t - d.t) * 46 + (L.t - d.t) ** 2 * 12) < a.h + 20).slice(-14);
    for (const d of drops) face(a, d.x * a.w + Math.sin(d.y / 16 + d.x * 9) * 5, d.y, d.r, .9, { c: d.c, sh: d.c === YEL ? SHD : d.c });
  },
};
let drops = [], was = -1;
