// SPDX-License-Identifier: GPL-3.0-only
// Drawing in whole pixels, for the three pixel skins: one art pixel is 3 to 5 pixels of the page, as it is 2 x 2 on the FM-1's screen.
export const clamp = (v, a = 0, b = 1) => Math.max(a, Math.min(b, v));
export const lerp = (a, b, t) => a + (b - a) * t;
export const ramp = (t, a, b) => clamp((t - a) / (b - a));
export const soft = (t) => t * t * (3 - 2 * t);
export const out3 = (t) => 1 - (1 - t) ** 3;
export const mod = (a, n) => ((a % n) + n) % n;
export const hash = (x, y = 0) => { let h = (x * 374761393 + y * 668265263) | 0; h = Math.imul(h ^ (h >>> 13), 1274126177); return ((h ^ (h >>> 16)) >>> 0) / 4294967296; };

export class Art {
  constructor(canvas, w, h) {
    this.canvas = canvas;
    if (w) this.size(w, h);
    this.c = canvas.getContext("2d");
  }
  size(w, h) { if (this.canvas.width !== w) this.canvas.width = w; if (this.canvas.height !== h) this.canvas.height = h; }
  get w() { return this.canvas.width; }
  get h() { return this.canvas.height; }
  clear() { this.c.clearRect(0, 0, this.w, this.h); }
  rect(x, y, w, h, c) { if (w <= 0 || h <= 0) return; this.c.fillStyle = c; this.c.fillRect(Math.round(x), Math.round(y), Math.round(w), Math.round(h)); }
  slab(x, y, w, h, c, r = 1) { this.rect(x + r, y, w - 2 * r, h, c); this.rect(x, y + r, w, h - 2 * r, c); }
  // the rows of an ellipse: f(y, x0, x1)
  rows(x, y, rx, ry, f) {
    for (let j = Math.floor(y - ry); j <= y + ry; j++) {
      const w = rx * Math.sqrt(Math.max(0, 1 - ((j + .5 - y) / ry) ** 2)), a = Math.round(x - w), b = Math.round(x + w);
      if (b > a) f(j, a, b);
    }
  }
  oval(x, y, rx, ry, c) { this.c.fillStyle = c; this.rows(x, y, rx, ry, (j, a, b) => this.c.fillRect(a, j, b - a, 1)); }
  disc(x, y, r, c) { this.oval(x, y, r, r, c); }
  mask(x, y, rows, c) {
    x = Math.round(x); y = Math.round(y);
    this.c.fillStyle = c;
    rows.forEach((l, j) => { for (let i = 0; i < l.length; i++) if (l[i] === "#") { let n = 1; while (l[i + n] === "#") n++; this.c.fillRect(x + i, y + j, n, 1); i += n; } });
  }
  sprite(x, y, rows, pal) { for (const k in pal) this.mask(x, y, rows.map((l) => l.replaceAll(k === "#" ? "" : "#", ".").replaceAll(k, "#").replace(/[^#]/g, ".")), pal[k]); }
  thick(P, c, w) { for (let i = 1; i < P.length; i++) { const [a, b] = P[i - 1], [d, e] = P[i], n = Math.max(1, Math.ceil(Math.max(Math.abs(d - a), Math.abs(e - b)))); for (let k = 0; k <= n; k++) this.rect(a + (d - a) * k / n - w / 2, b + (e - b) * k / n - w / 2, w, w, c); } }
  clip(x, y, w, h, f) { this.c.save(); this.c.beginPath(); this.c.rect(Math.round(x), Math.round(y), Math.round(w), Math.round(h)); this.c.clip(); f(); this.c.restore(); }
}
// a drawing that is made once: f(art) on w x h pixels
export function made(w, h, f) { const a = new Art(document.createElement("canvas"), Math.max(1, w), Math.max(1, h)); f(a); return a.canvas; }

// REBORN-1 in letters built from bars, h high and as wide as they fit: { g: masks, x: left edges, w: the whole width }
export function wordmark(width, h, gap = 3, cut = 2) {
  const w = Math.floor((width - 7 * gap) / 7.05), t = Math.max(3, Math.round(w * .31)), u = Math.max(3, Math.round(h * .19)), m = (h - u) >> 1;
  const g = [..."REBORN-1"].map((ch) => {
    const W = ch === "-" ? Math.round(w * .6) : ch === "1" ? t + Math.round(t * .45) : w, G = Array.from({ length: h }, () => Array(W).fill("."));
    const bar = (x, y, a, b, c = "#") => { for (let j = y; j < y + b; j++) for (let i = x; i < x + a; i++) if (G[j]?.[i]) G[j][i] = c; };
    const corner = (right, low) => { for (let j = 0; j < cut; j++) for (let i = 0; i < cut - j; i++) G[low ? h - 1 - j : j][right ? W - 1 - i : i] = "."; };
    if (ch === "-") bar(0, m, W, u);
    else if (ch === "1") { bar(W - t, 0, t, h); bar(0, 2, W - t, u); }
    else {
      bar(0, 0, t, h);
      if (ch !== "E") bar(w - t, 0, t, h);
      if (ch !== "N") bar(0, 0, w, u);
      if ("EB".includes(ch)) bar(0, m, w - (ch === "E" ? Math.round(w * .14) : 0), u);
      if ("EBO".includes(ch)) bar(0, h - u, w, u);
      if (ch === "R") {
        bar(t, m + u, w - t, h, ".");
        bar(0, m, w, u);
        for (let j = m + u - 1; j < h; j++) bar(Math.round(lerp(w - t - cut * 2, w - t, clamp((j - m - u) / (h * .2)))), j, t, 1);
      }
      if (ch === "B") bar(w - Math.max(1, cut - 1), m + Math.round(u * .2), cut, Math.round(u * .6), ".");
      if (ch === "N") for (let j = 0; j < h; j++) { const q = (j - h * .12) / (h * .76); if (q > 0 && q < 1) bar(Math.round(t - 1 + (w - 2 * t - 1) * q), j, Math.max(3, Math.round(t * .8)), 1); }
      if ("RBO".includes(ch)) corner(1, 0);
      if (ch === "O") { corner(0, 0); corner(0, 1); }
      if ("BO".includes(ch)) corner(1, 1);
    }
    return G.map((r) => r.join(""));
  });
  const x = []; let X = 0;
  for (const q of g) { x.push(X); X += q[0].length + gap; }
  return { g, x, w: X - gap, h, gap };
}
