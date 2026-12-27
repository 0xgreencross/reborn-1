// SPDX-License-Identifier: GPL-3.0-only
// SIXTEEN TEETH on the page: the page is somebody. It has eyes, and they follow you; the name is its teeth; every section begins with a bite.
import { clamp, hash, lerp, made, mod, out3, ramp, soft, wordmark } from "./art.js";

const DARK = "#0D0610", BONE = "#F4EFD0", BONE2 = "#C2B78A", ROT = "#5E5138", ROT2 = "#352C1E", GOLD = "#FFB81F", GOLD2 = "#A8650A", ACID = "#C9F73A", ACID2 = "#6E9A10", RED = "#E0213F", STEEL = "#A9C3D6", WHT = "#FFFFFF";
export const FALSE = ["#0D0610", "#2A0F4A", "#5B1480", "#A01C7E", "#E0344A", "#FF7A1F", "#FFC93A", "#FFFBE0"];   // a spectrogram's colours
// five complexions: skin, its shadow, its light, gums, their shadow
const SKIN = [["Pallid", "#8E93A8", "#565B78", "#B9BED0", "#D2486A", "#7A1838"], ["Bruise", "#7A5C9E", "#42296B", "#A98BD0", "#D63C7C", "#6E1244"], ["Mould", "#7F9A62", "#465C38", "#B0C98E", "#C24A5A", "#66182C"],
  ["Clay", "#C08A62", "#7C4C36", "#E3B78E", "#C23A44", "#6A1420"], ["Chalk", "#D8D4C8", "#8E8A80", "#F6F3EA", "#D8607A", "#8A2440"]];
let SK, SD, SL, GUM, GD;
const pores = (a, x, y, w, h) => { a.rect(x, y, w, h, SK); for (let i = 0; i < w * h * .028; i++) a.rect(x + hash(i, 1) * w, y + hash(i, 2) * h, 1, 1, i & 1 ? SD : SL); };
let tex = null;
const skin = (a, x, y, w, h) => { tex ??= made(128, 128, (b) => pores(b, 0, 0, 128, 128)); a.clip(x, y, w, h, () => { for (let j = Math.floor(y / 128) * 128; j < y + h; j += 128) for (let i = Math.floor(x / 128) * 128; i < x + w; i += 128) a.c.drawImage(tex, i, j); }); };
// a tooth. up: it hangs from the upper gum. k: 1 gold, 2 acid, 3 rotten
const tooth = (a, x, y, w, h, up, k = 0) => {
  if (h < 1) return;
  x = Math.round(x); y = Math.round(y); w = Math.round(w); h = Math.round(h);
  const [c, d] = [[BONE, BONE2], [GOLD, GOLD2], [ACID, ACID2], [ROT, ROT2]][k], y0 = up ? y : y - h, e = up ? y0 + h - 1 : y0;
  a.rect(x, y0, w, h, c); a.rect(x + w - 1, y0, 1, h, d); if (w > 8) a.rect(x + w - 2, y0, 1, h, d);
  if (h > 4 && k !== 3) a.rect(x + 1, up ? y0 + 1 : y0 + 3, w > 8 ? 2 : 1, h - 6, WHT);
  if (h > 2) for (const X of [x, x + w - 1]) a.rect(X, e, 1, w > 8 ? 1 : 1, DARK);
  if (h > 6 && w > 8) for (const X of [x, x + w - 1]) a.rect(X, e + (up ? -1 : 1), 1, 1, DARK), a.rect(X === x ? x + 1 : X - 1, e, 1, 1, DARK);
};
const eye = (a, x, y, r, gx, gy, o = {}) => {
  a.disc(x, y, r + 1, DARK); a.disc(x, y, r, WHT);
  if (r > 7) for (let k = 0; k < 9; k++) { let q = k * .7 + .3, d = r - 1; const n = r * (.2 + hash(k, 3) * .25); for (let i = 0; i < n; i++) { a.rect(x + Math.cos(q) * (d - i), y + Math.sin(q) * (d - i), 1, 1, RED); q += (hash(k, i) - .5) * .12; } }
  const ir = r * .5, d = r - ir - .5, X = x + gx * d, Y = y + gy * d;
  a.disc(X, Y, ir, o.c ?? ACID); if (r > 12) for (let k = 0; k < 16; k++) a.rect(X + Math.cos(k * .393) * ir * .8, Y + Math.sin(k * .393) * ir * .8, 1, 1, ACID2);
  a.disc(X, Y, ir * (o.wide ?? .55), DARK); a.rect(X - ir * .6, Y - ir * .7, Math.max(1, r >> 3), Math.max(1, r >> 3), WHT);
  const lid = clamp(o.lid ?? .12); if (lid > 0) { const h = lid * 2 * r; a.c.fillStyle = SK; a.rows(x, y, r, r, (j, p, q) => { if (j < y - r + h) a.c.fillRect(p, j, q - p, 1); }); a.rows(x, y, r, r, (j, p, q) => { if (j >= y - r + h - 1 && j < y - r + h + (r > 12 ? 1 : 0)) a.rect(p, j, q - p, 1, SD); }); }
};
const head = (a, x, y, w, open = 0, o = {}) => {                           // any size: always the same grin
  const h = Math.round(w * 1.15), x0 = Math.round(x - w / 2), y0 = Math.round(y - h / 2), r = Math.round(w * .36), s = o.off ? SD : SK;
  const rr = (X, Y, W, H, R, c) => { a.c.fillStyle = c; for (let j = 0; j < H; j++) { const d = j < R ? R - j - .5 : j >= H - R ? j - H + R + .5 : 0, q = Math.round(R - Math.sqrt(Math.max(0, R * R - d * d))); a.c.fillRect(X + q, Y + j, W - 2 * q, 1); } };
  rr(x0 - 1, y0 - 1, w + 2, h + 2, r + 1, DARK); rr(x0, y0, w, h, r, s); a.rect(x0 + r, y0, w - 2 * r, 1, SL); a.rect(x0 + w - 1, y0 + r, 1, h - 2 * r, SD);
  const e = Math.max(1, Math.round(w * .11)), ey = y0 + Math.round(h * .33);
  for (const q of [-1, 1]) { const X = Math.round(x + q * w * .24); if (o.off) { a.rect(X - e, ey, 2 * e, 1, DARK); continue; } a.rect(X - e - 1, ey - e, 2 * e + 2, 2 * e, DARK); a.rect(X - e, ey - e, 2 * e, 2 * e, WHT); a.rect(X - (e >> 1) + clamp(Math.round(o.look || 0), -e + 1, e - 1), ey - (e >> 1), e, e, DARK); }
  const mw = Math.round(w * .84), mx = Math.round(x - mw / 2), my = y0 + Math.round(h * .56), th = Math.max(2, Math.round(h * .11)), gp = Math.round(open * h * .13);
  if (o.off) { a.rect(mx, my + 2, mw, 1, DARK); for (let i = 1; i < mw - 1; i += 3) a.rect(mx + i, my, 1, 5, DARK); return; }
  a.rect(mx - 1, my - 1, mw + 2, 2 * th + gp + 3, GUM); a.rect(mx, my, mw, 2 * th + gp + 1, DARK);
  const n = Math.max(4, Math.round(mw / (w > 16 ? 4 : 3))); for (let i = 0; i < n; i++) { const p = mx + Math.round(i * mw / n), q = mx + Math.round((i + 1) * mw / n); a.rect(p, my, q - p - 1, th, i === 1 && w > 16 ? GOLD : BONE); a.rect(p, my + th + gp + 1, q - p - 1, th, BONE2); }
};
const neck = (a, x, y0, y1, w) => { a.rect(x - w / 2 - 1, y0, w + 2, y1 - y0, DARK); a.rect(x - w / 2, y0, w, y1 - y0, SK); a.rect(x + w / 2 - 2, y0, 2, y1 - y0, SD); for (let y = y0 + 3; y < y1; y += 5) a.rect(x - w / 2 + 1, y, w - 3, 1, SD); };
const plasma = (a, x0, y0, w, h, t, s = 2) => { for (let j = 0; j < h; j += s) for (let i = 0; i < w; i += s) { const y = j / h * 34, x = i, v = Math.exp(-((y - 17 - Math.sin(x * .05 + t * 2) * 9) ** 2) / 22) + .7 * Math.exp(-((y - 26 + Math.sin(x * .1 - t * 3) * 5) ** 2) / 30) + hash(i >> 1, (j >> 1) + Math.floor(t * 9)) * .16; a.rect(x0 + i, y0 + j, s, s, FALSE[clamp(Math.floor(v * 6.4), 0, 6)]); } };
const gums = (a, y0, y1) => { a.rect(0, y0, a.w, y1 - y0, DARK); for (const [y, s] of [[y0, 1], [y1, -1]]) { a.rect(0, s > 0 ? y : y - 7, a.w, 7, GUM); a.rect(0, s > 0 ? y : y - 1, a.w, 1, GD); a.rect(0, s > 0 ? y + 6 : y - 7, a.w, 1, GD); for (let i = 0; i < a.w / 11; i++) a.rect(i * 11 + 4, s > 0 ? y + 2 : y - 4, 4, 1, "#F07C96"); } };
const lane = (a, L, p, y0, H) => {                                         // sixteen teeth for sixteen steps; the jaw bites where it plays
  const sw = a.w / 16, row = L.rows[p], off = L.off(p), at = L.pos(p), now = Math.floor(at), y1 = y0 + H;
  if (off) { skin(a, 0, y0, a.w, H); const m = y0 + H / 2; a.rect(0, m, a.w, 2, DARK); a.rect(0, m + 3, a.w, 1, SD); for (let i = 0; i < 32; i++) { a.rect((i + .5) * sw / 2, m - 6, 1, 14, DARK); a.rect((i + .5) * sw / 2 - 1, m - 7, 3, 1, SD); } return; }
  gums(a, y0, y1);
  for (let i = 0; i < 16; i++) {
    const [k, h, len, fl] = row.slice(i * 4, i * 4 + 4), x = i * sw + 1, w = sw - 2, hot = L.playing && i === now, bite = hot ? Math.round((1 - at % 1) * (H - 30)) : 0;
    if (p < 2) {
      const t = k & 1 ? H - 21 : k & 6 ? H * .42 : k & 8 ? H * .22 : 0;
      if (t) for (let q = 0, n = k & 1 ? 1 : 2; q < n; q++) tooth(a, x + q * w / n, y0 + 6, w / n - (n > 1 ? 1 : 0), t * (hash(i, 7) * .1 + .95), 1, hot ? 2 : fl ? 1 : 0);
      tooth(a, x, y1 - 6, w / 2 - 1, 5 + hash(i, 1) * 3 + bite * .4, 0, hash(i, 9) > .82 ? 3 : 0); tooth(a, x + w / 2, y1 - 6, w / 2, 5 + hash(i, 2) * 3 + bite * .4, 0, hash(i, 10) > .82 ? 3 : 0);
    } else {
      tooth(a, x, y0 + 6, w / 2 - 1, 4 + hash(i, 3) * 3 + bite * .3, 1, hash(i, 8) > .85 ? 3 : 0); tooth(a, x + w / 2, y0 + 6, w / 2, 4 + hash(i, 4) * 3 + bite * .3, 1);
      if (k) tooth(a, x, y1 - 6, Math.min(16 - i, len) * sw - 2, 9 + h / 255 * (H - 32), 0, L.playing && now >= i && now < i + len ? 2 : fl & 1 ? 1 : 0);
    }
  }
  if (p > 1) for (let i = 0; i < 15; i++) if (row[i * 4 + 3] & 2 && row[i * 4 + 4]) { const Y = (q) => y1 - 9 - row[q * 4 + 1] / 255 * (H - 32) - 3, P = [[(i + .5) * sw, Y(i)], [(i + 1.5) * sw, Y(i + 1)]]; a.thick(P, STEEL, 2); for (const [X, y] of P) { a.rect(X - 3, y - 3, 7, 7, DARK); a.rect(X - 2, y - 2, 5, 5, STEEL); a.rect(X - 1, y - 1, 3, 1, WHT); } }
};
// the grin that hides in the spectrogram, 0..1 at x, y in -1..1
const ghost = (x, y) => { const d = Math.hypot(x, y); if (d > 1) return 0; if (d > .92) return .8; for (const s of [-1, 1]) { const e = Math.hypot((x - s * .36) * 1.3, (y + .32) * 1.7); if (e < .13) return 0; if (e < .3) return 1; } const m = .28 + .22 * (1 - (x / .72) ** 2); return Math.abs(x) < .72 && Math.abs(y - m + .02) < .17 ? (Math.abs(mod(x * 7, 1) - .5) > .4 || Math.abs(y - m + .02) < .025 ? .1 : 1) : .12; };

let word, gz = [0, 0], blinkAt = 0, opened = 0, shown = 0;
const heads = (a, L, H, n) => { const w = clamp(Math.round(a.w / n * .42), 18, 40); for (let i = 0; i < n; i++) { const p = [2, 3, 1, 0][i & 3], x = (i + .5) * a.w / n, lv = L.playing ? L.lev[p] : .2 + Math.sin(L.t * .9 + i * 1.7) * .12, y = H - w * .75 - (H - w * 1.45) * clamp(lv); neck(a, x, y + w * .4, H, w * .5); head(a, x, y, w, clamp(lv * 1.4), { off: L.off(p), look: clamp((L.mx - x) / 40, -2, 2) }); } };
export const gr = {
  id: "gr", colours: SKIN.map((p) => p[0]), swatch: (i) => SKIN[i][1],
  palette(h) { return SKIN[h].slice(1); },
  use(h) { [, SK, SD, SL, GUM, GD] = SKIN[h]; tex = null; word = null; return { sk: SK, sd: SD, sl: SL, gum: GUM, gd: GD, tex: `url(${made(128, 128, (b) => pores(b, 0, 0, 128, 128)).toDataURL()})` }; },
  lane: (i, x, h) => { const g = x.createLinearGradient(0, 0, 0, h); [0, .14, .3, .42, .5, .58, .7, .86, 1].forEach((q, k) => g.addColorStop(q, FALSE[[2, 3, 4, 5, 7, 5, 4, 3, 2][k]])); return g; },
  markHeight: (w) => Math.round(w * (w < 200 ? .27 : .185)) + 34,
  hero(a, L, r) {
    skin(a, 0, 0, a.w, a.h);
    // two eyes over the page's top edge; the filter's lids are the page's scroll
    const R = r.eye, ey = r.eyeY, lids = L.t - blinkAt < .13 ? 1 : .1 + (L.playing ? 0 : .06) + clamp(-(L.my - 200) / 900, 0, .1);
    if (hash(Math.floor(L.t * 6), 5) > .982) blinkAt = L.t;
    for (const s of [0, 1]) { const x = r.mark.x + r.mark.w * (s ? .915 : .085), d = Math.hypot(L.mx - x, L.my - ey) || 1, q = Math.min(1, d / 60), tx = (L.mx - x) / d * q, ty = (L.my - ey) / d * q; if (!s) { gz[0] += (tx - gz[0]) * .3; gz[1] += (ty - gz[1]) * .3; } a.disc(x + 1, ey + 3, R + 4, SD); eye(a, x, ey, R, s ? tx : gz[0], s ? ty : gz[1], { lid: lids, wide: .42 + L.lev[0] * .4 }); for (let i = -R; i <= R; i++) a.rect(x + i, ey - R - 6 + i * i / R / 3.4 - (L.playing ? L.lev[2 + s] * 4 : 0), 1, 2, SD); }
    // the mouth
    const m = r.mark, open = L.playing ? .55 + L.lev[0] * .45 : .82 + Math.sin(L.t * .8) * .1;
    opened += (open - opened) * .4;
    const x0 = m.x - 6, w = m.w + 12, y0 = m.y, H = m.h, h = H - 34, low = Math.round((1 - opened) * 14);
    a.slab(x0 - 2, y0 - 2, w + 4, H + 4, SD, 5); a.slab(x0, y0, w, H - 1, GD, 4); a.slab(x0 + 1, y0 + 1, w - 2, H - 3, GUM, 4); a.slab(x0 + 5, y0 + 6, w - 10, H - 13, DARK, 3);
    a.clip(x0 + 5, y0 + 6, w - 10, H - 13, () => plasma(a, x0 + 5, y0 + 14, w - 10, H - 24, L.t, 3));
    for (let i = 0; i < (w - 14) / 12; i++) a.rect(x0 + 6 + i * 12, y0 + 3, 5, 1, "#F07C96"), a.rect(x0 + 10 + i * 12, y0 + H - 5, 4, 1, "#F07C96");
    if (!word || word.for !== m.w + "/" + h) {
      word = wordmark(m.w - 8, h, 3, 1); word.for = m.w + "/" + h;
      const one = (g, c, d, e) => made(g[0].length + 3, h + 3, (b) => { b.mask(2, 2, g, DARK); b.mask(1, 1, g, DARK); b.mask(0, 0, g, c); g.forEach((l, j) => { for (let i = 0; i < l.length; i++) if (l[i] === "#") { if (l[i + 1] !== "#") b.rect(i - 1, j, 2, 1, d); else if (l[i - 1] !== "#") b.rect(i + 1, j, 1, 1, e); } }); });
      word.img = word.g.map((g, i) => [i === 5 ? one(g, GOLD, GOLD2, "#FFE08A") : one(g, BONE, BONE2, WHT), one(g, ACID, ACID2, WHT)]);
    }
    const top = y0 + 5;
    word.img.forEach((im, i) => { const hot = L.t - (word.hit?.[i] ?? -9) < .4, dx = hot ? Math.round(Math.sin(L.t * 90) * 1.5) : 0, y = top + (L.playing ? Math.round(L.lev[0] * 2) : 0); a.rect(m.x + 4 + word.x[i] - 1, y - 1, word.g[i][0].length + 2, 4, GUM); a.c.drawImage(im[hot ? 1 : 0], Math.round(m.x + 4 + word.x[i] + dx), y); });
    const n = Math.round(w / 21); for (let i = 0; i < n; i++) tooth(a, x0 + 7 + i * (w - 14) / n, y0 + H - 7 + 0, (w - 14) / n - 1, 15 + (i * 5) % 5 + low, 0, i % 9 === 6 ? 1 : i % 9 === 2 ? 3 : 0);
    a.rect(x0 + 5, y0 + H - 8, w - 10, 2, GUM);
  },
  touch(a, L, x) { if (word) { const i = word.x.findIndex((q, k) => x < q + word.g[k][0].length + 3); if (i >= 0) (word.hit ??= [])[i] = L.t; } },
  edge: {
    u909: [54, (a, L) => lane(a, L, 0, 0, 54)],
    u808: [54, (a, L) => lane(a, L, 1, 0, 54)],
    u303: [92, (a, L) => { lane(a, L, 2, 0, 46); lane(a, L, 3, 46, 46); }],
    recording: [60, (a, L, S) => {                                         // painted as it plays. Leave it running and somebody looks back
      const s = 3, n = Math.floor(a.w / s), H = 20;
      if (!S.g || S.g.length !== n * H) { S.g = new Float32Array(n * H).map((_, i) => hash(i, 1) * .18); S.at = 0; S.seen = 0; }
      S.seen = clamp(S.seen + (L.playing ? .0016 : -.003));
      const to = Math.floor(L.t * 26);
      for (; S.at < to; S.at++) { const i = S.at % n, all = L.playing ? 1 : .25; for (let j = 0; j < H; j++) { const f = 1 - j / H, b = f < .25 ? L.lev[0] : f < .5 ? L.lev[2] : f < .7 ? L.lev[1] : L.lev[3]; const u = (i / n * a.w - a.w / 2) / (a.h * .62), g = ghost(u, j / H * 2.1 - 1.05); S.g[j * n + i] = clamp((b * all * (.35 + hash(S.at, j) * .8) * (1.1 - f * .6)) * (1 - S.seen * .6) + hash(S.at, j + 40) * .16 + g * S.seen * .85); } if (to - S.at > n) S.at = to - n; }
      for (let j = 0; j < H; j++) for (let i = 0; i < n + 1; i++) a.rect(i * s, j * s, s, s, FALSE[Math.min(7, Math.floor(S.g[j * n + Math.min(i, n - 1)] * 8))]);
      a.rect((S.at % n) * s, 0, 1, a.h, ACID);
    }],
    punch: [56, (a, L) => { skin(a, 0, 0, a.w, 56); heads(a, L, 56, clamp(Math.floor(a.w / 80), 4, 8)); }],
    effects: [30, (a, L) => { gums(a, 0, 30); const n = Math.round(a.w / 14); for (let i = 0; i < n; i++) { const b = L.playing ? L.lev[1] * 5 : 0; tooth(a, i * a.w / n, 6, a.w / n - 1, 8 + hash(i, 2) * 3 + b / 2, 1, hash(i, 12) > .9 ? 1 : hash(i, 12) < .07 ? 3 : 0); tooth(a, i * a.w / n + 4, 24, a.w / n - 1, 7 + b / 2, 0, hash(i, 13) > .92 ? 3 : 0); } }],
    manual: [30, (a, L) => { skin(a, 0, 0, a.w, 30); const n = Math.floor(a.w / 34); for (let i = 0; i < n; i++) { const x = (i + .5) * a.w / n, d = Math.hypot(L.mx - x, L.edgeY - 15) || 1; eye(a, x, 15, 9 + (i * 7) % 4, (L.mx - x) / d, clamp((L.my2 ?? 0), -1, 1) * .5, { lid: hash(i, Math.floor(L.t * 1.6 + i * .37)) > .9 ? 1 : .12, c: i % 5 === 3 ? RED : ACID }); } }],
    beta: [40, (a, L) => { gums(a, 0, 40); const n = Math.round(a.w / 22); for (let i = 0; i < n; i++) { tooth(a, i * a.w / n, 6, a.w / n - 1, 15 + hash(i, 2) * 5, 1, i === (n * .62 | 0) ? 1 : 0); tooth(a, i * a.w / n, 34, a.w / n - 1, 8 + hash(i, 5) * 4, 0, i % 7 === 3 ? 3 : 0); } }],
    footer: [70, (a, L) => { skin(a, 0, 0, a.w, 70); heads(a, { ...L, playing: L.playing }, 70, 4); }],
  },
  over(a, L) {                                                             // every now and then somebody comes to look what you are doing
    const n = Math.floor(L.t / 13), t = mod(L.t, 13) - 3; if (t < 0 || t > 5) return;
    const up = soft(ramp(t, 0, 1.1)) * (1 - soft(ramp(t, 4.2, 5))), x = a.w * (.12 + hash(n, 3) * .76), y = a.h + 34 - up * (62 + hash(n, 4) * 50);
    neck(a, x, y + 20, a.h, 26); head(a, x, y, 50, t > 1.6 && t < 4 ? Math.max(.1, L.lev[0]) * 1.5 : 0, { look: clamp((L.mx - x) / 30, -4, 4) });
  },
  wipe(a, q) {                                                             // the page is eaten
    const h = a.h / 2 * out3(clamp(q * 1.05)), n = Math.max(6, Math.round(a.w / 26)), w = a.w / n; if (h < 1) return;
    skin(a, 0, -8, a.w, h - 14); skin(a, 0, a.h - h + 22, a.w, h + 8);
    for (const s of [0, 1]) { const y = s ? a.h - h : h; a.rect(0, s ? y + 14 : y - 26, a.w, 14, GUM); a.rect(0, s ? y + 27 : y - 27, a.w, 2, GD); for (let i = 0; i < n; i++) tooth(a, i * w, s ? y + 16 : y - 15, w - 1, 17 + (s ? 0 : 0), !s, hash(i, 5 + s) > .88 ? 1 : hash(i, 5 + s) < .1 ? 3 : 0); }
  },
};
