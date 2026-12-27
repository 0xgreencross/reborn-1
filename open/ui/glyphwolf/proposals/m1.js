// m1: BOOT & BEAK. Ink on paper, strictly 1 bit. Four performers; ink = amount; every headline is set to the full measure, like wood type.
import { Px, W, H, hex, ease, clamp } from '../core/px.js';
import { PARTS, DRUMS, DNAME as DN0, NOTES, CONDS, RATCH, INSERTS, REPLEN, SETTINGS, RATES, BUTTONS, BLACK_X, noteName } from '../core/model.js';

// ------------------------------------------------------------------ ink and paper
const THEMES = [['BONE', '#f3e6c8', '#17120e'], ['BRICK', '#e2583a', '#160b08'], ['SKY', '#a9c6c9', '#10161c'], ['DUSK', '#8f6f42', '#0c0805'], ['NIGHT', '#0c0a08', '#e9d9b6']].map(([n, p, i]) => [n, hex(p), hex(i)]);
const DNAME = { ...DN0, CH: 'HAT', OH: 'OPEN HAT' };
let PAPER = THEMES[0][1], INK = THEMES[0][2];
const stripes = (x, y) => ((x + y) % 6 < 3 ? INK : PAPER);            // means ONE thing: silent
const clr = (g, x, y, w, h) => g.rect(x, y, w, h, PAPER);
const xor = (g, x, y, w, h) => g.invert(Math.round(x), Math.round(y), Math.round(w), Math.round(h), PAPER, INK);   // the ink sheet: an amount
// everything inked in the box goes striped but keeps a 2 px edge: a silent performer
function silence(g, x, y, w, h, edge = 2) {
  const at = (i, j) => i < 0 || j < 0 || i >= W || j >= H || g.b[j * W + i] === INK, o = []; x = Math.max(0, Math.round(x)); y = Math.max(0, Math.round(y));
  for (let j = y; j < Math.min(H, y + h); j++) for (let i = x; i < Math.min(W, x + w); i++) if (at(i, j) && (i + j) % 6 >= 3 && at(i - edge, j) && at(i + edge, j) && at(i, j - edge) && at(i, j + edge)) o.push(j * W + i);
  for (const k of o) g.b[k] = PAPER;
}

// ------------------------------------------------------------------ the letters: drawn from shapes at any size. Round outside, cut straight inside.
const cache = new Map(), WIDE = { M: 1.3, W: 1.4, I: 0.62, '.': 0.36, ':': 0.36, '!': 0.4, '-': 0.66, ' ': 0.4, '/': 0.75, '+': 0.9, '%': 1.2, '#': 1.05, 1: 0.72, '>': 0.7 };
function glyph(ch, cw, h, t) {
  const w = Math.max(t, Math.round(cw * (WIDE[ch] || 1))), key = ch + '|' + w + '|' + h + '|' + t; let q = cache.get(key); if (q) return q;
  const b = Array.from({ length: h }, () => new Uint8Array(w)), u = Math.max(2, Math.round(t * 0.84)), R = Math.round;
  // rounded box; r = [top-left, top-right, bottom-right, bottom-left] switches; v 1 inks, 0 cuts
  const box = (x, y, bw, bh, v = 1, r = [0, 0, 0, 0], rx = bw / 2, ry = Math.min(bh / 2, rx * 1.1)) => {
    x = R(x); y = R(y); bw = R(bw); bh = R(bh);
    for (let j = Math.max(0, y); j < Math.min(h, y + bh); j++) for (let i = Math.max(0, x); i < Math.min(w, x + bw); i++) {
      const X = i - x + 0.5, Y = j - y + 0.5, L = X < rx, T = Y < ry, RR = X > bw - rx, B = Y > bh - ry; let dx = 0, dy = 0;
      if (L && T && r[0]) { dx = rx - X; dy = ry - Y; } else if (RR && T && r[1]) { dx = X - bw + rx; dy = ry - Y; } else if (RR && B && r[2]) { dx = X - bw + rx; dy = Y - bh + ry; } else if (L && B && r[3]) { dx = rx - X; dy = Y - bh + ry; }
      if ((dx / rx) ** 2 + (dy / ry) ** 2 <= 1.02) b[j][i] = v;
    }
  };
  const al = [1, 1, 1, 1], O = (x, y, bw, bh) => { box(x, y, bw, bh, 1, al); hole(x + t, y + u, bw - 2 * t, bh - 2 * u); }, hole = (x, y, bw, bh, r = al) => box(x, y, bw, bh, 0, r, Math.max(1, bw * 0.34), Math.max(1, bw * 0.4));
  const pol = (p, v = 1) => { for (let j = 0; j < h; j++) { const s = j + 0.5, xs = []; p.forEach((a, i) => { const c = p[(i + 1) % p.length]; if ((a[1] <= s) !== (c[1] <= s)) xs.push(a[0] + (s - a[1]) * (c[0] - a[0]) / (c[1] - a[1])); }); xs.sort((m, n) => m - n); for (let k = 0; k + 1 < xs.length; k += 2) for (let i = Math.max(0, Math.ceil(xs[k] - 0.5)); i < Math.min(w, Math.ceil(xs[k + 1] - 0.5)); i++) b[j][i] = v; } };
  const m = R(h * 0.5), d = t * 1.12, mid = m - (u >> 1);
  const G = {
    0: () => O(0, 0, w, h), O: () => O(0, 0, w, h),
    1: () => { const x = R((w - t) * 0.62); box(x, 0, t, h); pol([[x + 1, 0], [x + 1, h * 0.3], [x - t * 0.95, h * 0.36], [x - t * 0.95, h * 0.2]]); },
    2: () => { O(0, 0, w, h * 0.62); box(0, h * 0.31, w - t, h, 0); pol([[w - t, h * 0.3], [w, h * 0.3], [w, h * 0.42], [d * 1.05, h - u], [0, h - u], [0, h - u * 1.5]]); box(0, h - u, w, u); },
    3: () => { O(0, h * 0.37, w, h - R(h * 0.37)); box(0, h * 0.3, w * 0.5, h * 0.4 - 0, 0); box(0, 0, w, u); pol([[w - d * 1.1, u - 1], [w, u - 1], [w, u + 1], [w * 0.62, h * 0.45], [w * 0.3, h * 0.45], [w * 0.3, h * 0.38]]); box(w * 0.3, h * 0.37, w * 0.3, u); },
    4: () => { const y = R(h * 0.62); box(w - t - R(w * 0.14), 0, t, h); box(0, y, w, u); pol([[w - t - w * 0.14 - d * 0.15, 0], [w - w * 0.14, 0], [d, y + 1], [0, y + 1], [0, y - 1]]); hole(d * 1.1, y - 0, 0, 0); },
    5: () => { O(0, h * 0.35, w, h - R(h * 0.35)); box(0, h * 0.3, t, h * 0.44, 0); box(0, h * 0.55, w * 0.4, h * 0.18, 0); box(0, 0, w * 0.96, u); box(0, 0, t, h * 0.54); box(t - 1, h * 0.35, w * 0.4, u); },
    6: () => { O(0, h * 0.37, w, h - R(h * 0.37)); pol([[w * 0.46, 0], [w * 0.46 + d * 1.15, 0], [d * 1.02, h * 0.56], [0, h * 0.7], [0, h * 0.6]]); },
    7: () => { box(0, 0, w, u); pol([[w - d, u - 1], [w, u - 1], [w, u + 1], [w * 0.2 + d, h], [w * 0.2, h]]); },
    8: () => { const x = Math.max(1, R(w * 0.09)), a = R(h * 0.48); box(x, 0, w - 2 * x, a + 1, 1, al); box(0, a - (u >> 1), w, h - a + (u >> 1), 1, al); hole(x + t, u, w - 2 * x - 2 * t, a - u - (u >> 1)); hole(t, a + u - (u >> 1), w - 2 * t, h - a - 2 * u + (u >> 1)); },
    A: () => { pol([[w / 2 - d * 0.62, 0], [w / 2 + d * 0.62, 0], [w, h], [w - d, h], [w / 2, h * 0.2], [d, h], [0, h]]); box(w * 0.22, h * 0.64, w * 0.56, u); },
    B: () => { box(0, 0, w * 0.95, m + 1, 1, [0, 1, 1, 0]); box(0, m - (u >> 1), w, h - m + (u >> 1), 1, [0, 1, 1, 0]); hole(t, u, w * 0.95 - 2 * t, m - u - (u >> 1), [0, 1, 1, 0]); hole(t, m + u - (u >> 1), w - 2 * t, h - m - 2 * u + (u >> 1), [0, 1, 1, 0]); },
    C: () => { O(0, 0, w, h); box(w * 0.55, h * 0.34, w, h * 0.32, 0); }, D: () => { box(0, 0, w, h, 1, [0, 1, 1, 0]); hole(t, u, w - 2 * t, h - 2 * u, [0, 1, 1, 0]); },
    E: () => { box(0, 0, t, h); box(0, 0, w * 0.92, u); box(0, mid, w * 0.8, u); box(0, h - u, w * 0.92, u); }, F: () => { box(0, 0, t, h); box(0, 0, w * 0.92, u); box(0, mid, w * 0.8, u); },
    G: () => { O(0, 0, w, h); box(w * 0.55, h * 0.32, w, h * 0.18, 0); box(w * 0.52, h * 0.5, w * 0.5, u); }, H: () => { box(0, 0, t, h); box(w - t, 0, t, h); box(0, mid, w, u); },
    I: () => { box((w - t) / 2, 0, t, h); box(0, 0, w, u); box(0, h - u, w, u); }, J: () => { O(0, h * 0.3, w, h * 0.7); box(0, 0, w - t, h * 0.66, 0); box(w - t, 0, t, h * 0.7); },
    K: () => { box(0, 0, t, h); pol([[w - d * 1.1, 0], [w, 0], [t + d * 0.7, h * 0.6], [t - 1, h * 0.68], [t - 1, h * 0.46]]); pol([[w * 0.42, h * 0.44], [w * 0.42 + d, h * 0.3], [w, h], [w - d * 1.15, h]]); }, L: () => { box(0, 0, t, h); box(0, h - u, w * 0.9, u); },
    M: () => { box(0, 0, t, h); box(w - t, 0, t, h); pol([[0, 0], [d, 0], [w / 2, h * 0.45], [w - d, 0], [w, 0], [w, 1], [w / 2 + d * 0.3, h * 0.78], [w / 2 - d * 0.3, h * 0.78], [0, 1]]); }, N: () => { box(0, 0, t, h); box(w - t, 0, t, h); pol([[0, 0], [d, 0], [w, h], [w - d, h]]); },
    P: () => { box(0, 0, w, h * 0.6, 1, [0, 1, 1, 0]); hole(t, u, w - 2 * t, h * 0.6 - 2 * u, [0, 1, 1, 0]); box(0, 0, t, h); }, Q: () => { O(0, 0, w, h); pol([[w * 0.5, h * 0.66], [w * 0.5 + d * 0.8, h * 0.6], [w, h], [w - d, h]]); },
    R: () => { box(0, 0, w * 0.97, h * 0.57, 1, [0, 1, 1, 0]); hole(t, u, w * 0.97 - 2 * t, h * 0.57 - 2 * u, [0, 1, 1, 0]); box(0, 0, t, h); pol([[w * 0.36, h * 0.52], [w * 0.36 + d * 1.1, h * 0.5], [w, h], [w - d * 1.12, h]]); },
    S: () => { const y = R((h - u) / 2), e = h - y - u; O(0, y, w, h - y); box(0, y + u, w * 0.5, R(e * 0.34), 0); const k = b.map((r) => r.slice()); b.forEach((r) => r.fill(0)); O(0, 0, w, y + u); box(w * 0.5, y - R(e * 0.34), w, R(e * 0.34), 0); for (let j = y; j < h; j++) for (let i = 0; i < w; i++) b[j][i] |= k[j][i] && !(j < y + u && i < w * 0.4 && !b[j][i]) ? 1 : 0; for (let j = y; j < y + u; j++) for (let i = R(w * 0.6); i < w; i++) b[j][i] = k[j][i]; },
    T: () => { box((w - t) / 2, 0, t, h); box(0, 0, w, u); }, U: () => { box(0, -h, w, 2 * h, 1, al); box(t, -h, w - 2 * t, 2 * h - u, 0, al, (w - 2 * t) * 0.34, (w - 2 * t) * 0.4); }, V: () => pol([[0, 0], [d, 0], [w / 2, h * 0.76], [w - d, 0], [w, 0], [w / 2 + d * 0.6, h], [w / 2 - d * 0.6, h]]),
    W: () => pol([[0, 0], [d, 0], [w * 0.29, h * 0.7], [w / 2 - d * 0.5, h * 0.12], [w / 2 + d * 0.5, h * 0.12], [w * 0.71, h * 0.7], [w - d, 0], [w, 0], [w * 0.74 + d * 0.3, h], [w * 0.74 - d * 0.55, h], [w / 2, h * 0.45], [w * 0.26 + d * 0.55, h], [w * 0.26 - d * 0.3, h]]),
    X: () => { pol([[0, 0], [d * 1.1, 0], [w, h], [w - d * 1.1, h]]); pol([[w - d * 1.1, 0], [w, 0], [d * 1.1, h], [0, h]]); }, Y: () => { pol([[0, 0], [d, 0], [w / 2, h * 0.42], [w - d, 0], [w, 0], [w / 2 + t / 2, h * 0.62], [w / 2 - t / 2, h * 0.62]]); box((w - t) / 2, h * 0.5, t, h); },
    Z: () => { box(0, 0, w, u); box(0, h - u, w, u); pol([[w - d * 1.2, u - 1], [w, u - 1], [w, u + 1], [d * 1.2, h - u + 1], [0, h - u + 1], [0, h - u - 1]]); },
    '-': () => box(0, m - (u >> 1), w, u), '+': () => { const a = Math.min(w, h); box(0, m - (u >> 1), a, u); box((a - t) / 2, m - a / 2, t, a); }, '.': () => box(0, h - t, t, t), ':': () => { box(0, h * 0.22, t, t); box(0, h - t - h * 0.12, t, t); }, '!': () => { box(0, 0, t, h * 0.66); box(0, h - t, t, t); },
    '/': () => pol([[w - d, 0], [w, 0], [d, h], [0, h]]), '?': () => { O(0, 0, w, h * 0.6); box(0, h * 0.3, w * 0.5, h, 0); box((w - t) / 2, h * 0.5, t, h * 0.22); box((w - t) / 2, h - t, t, t); }, '>': () => pol([[0, h * 0.14], [w, m], [0, h * 0.86]]),
    '%': () => { pol([[w * 0.76, 0], [w * 0.92, 0], [w * 0.24, h], [w * 0.08, h]]); const a = w * 0.4; box(0, 0, a, h * 0.42, 1, al); box(a * 0.36, h * 0.12, a * 0.3, h * 0.18, 0); box(w - a, h * 0.58, a, h * 0.42, 1, al); box(w - a * 0.66, h * 0.7, a * 0.3, h * 0.18, 0); },
    '#': () => { const a = Math.max(2, R(t * 0.7)); box(w * 0.2, 0, a, h); box(w * 0.8 - a, 0, a, h); box(0, h * 0.26, w, a); box(0, h * 0.74 - a, w, a); }, ' ': () => {},
  };
  if (ch === '9') { q = glyph('6', cw, h, t).map((r) => [...r].reverse()).reverse(); } else { (G[ch] || G['?'])(); q = b; } cache.set(key, q); return q;
}
const up = (s) => String(s).toUpperCase();
const units = (s) => [...s].reduce((a, c) => a + (WIDE[c] || 1), 0);
const styleFor = (cw, h) => { const t = h >= 12 && cw < 11 && cw > 7 ? 3 : Math.max(2, Math.round(Math.min(cw * 0.33, h * 0.24))); return [t, Math.max(2, Math.round(cw * 0.15))]; };
// text at cap height h; cw = width of a normal letter. Returns its width; c null only measures.
function text(g, x, y, s, h, c = INK, { cw = Math.round(h * 0.72), al = 0 } = {}) {
  s = up(s); const [t, gap] = styleFor(cw, h), gs = [...s].map((k) => glyph(k, cw, h, t)), w = gs.reduce((a, q) => a + q[0].length + gap, -gap); if (c === null) return w;
  x = Math.round(x - w * al); y = Math.round(y); for (const q of gs) { for (let j = 0; j < h; j++) for (let i = 0; i < q[j].length; i++) if (q[j][i]) g.px(x + i, y + j, c); x += q[0].length + gap; } return w;
}
// wood type: the line is set to fill width w, at height up to h (never squeezed below half as wide as tall)
function fit(g, x, y, w, h, s, c = INK, { al = 0, max = 0.92, min = 0.5, va = 0.5 } = {}) {
  s = up(s); let cw = Math.floor(h * max), hh = h; while (cw > 5 && text(g, 0, 0, s, hh, null, { cw }) > w) { cw--; if (cw < hh * min) hh = Math.max(12, Math.min(hh, Math.floor(cw / min))); if (hh === 12 && cw < 6) break; }
  text(g, x + w * al, y + Math.round((h - hh) * va), s, hh, c, { cw, al }); return hh;
}

// ------------------------------------------------------------------ drawing with a knife: closed curves through points; a third value 1 makes a corner
function cut(pts, n = 7) {
  const o = [], N = pts.length, T = (i) => { const p = pts[(i + N) % N]; if (p[2]) return [0, 0]; const a = pts[(i - 1 + N) % N], b = pts[(i + 1) % N]; return [(b[0] - a[0]) / 2, (b[1] - a[1]) / 2]; };
  for (let i = 0; i < N; i++) { const a = pts[i], b = pts[(i + 1) % N], ta = T(i), tb = T(i + 1); if (a[2] && b[2]) { o.push([a[0], a[1]]); continue; } for (let k = 0; k < n; k++) { const t = k / n, t2 = t * t, t3 = t2 * t, h0 = 2 * t3 - 3 * t2 + 1, h1 = t3 - 2 * t2 + t, h2 = 3 * t2 - 2 * t3, h3 = t3 - t2; o.push([a[0] * h0 + ta[0] * h1 + b[0] * h2 + tb[0] * h3, a[1] * h0 + ta[1] * h1 + b[1] * h2 + tb[1] * h3]); } }
  return o;
}
// a pen with its own place, size, turn and mirror; ink() and cutout() take the same shapes
class Pen {
  constructor(g, x, y, s = 1, { rot = 0, flip = 1, sy = 1, ink = INK, paper = PAPER } = {}) { Object.assign(this, { g, x, y, s, flip, sy, ink, paper, c: Math.cos(rot), n: Math.sin(rot) }); }
  at([x, y]) { x *= this.flip; y *= this.sy; return [this.x + (x * this.c - y * this.n) * this.s, this.y + (x * this.n + y * this.c) * this.s]; }
  sub(x, y, rot = 0, s = 1) { const p = new Pen(this.g, 0, 0); Object.assign(p, this); [p.x, p.y] = this.at([x, y]); const a = Math.atan2(this.n, this.c) + rot * this.flip; p.c = Math.cos(a); p.n = Math.sin(a); p.s = this.s * s; return p; }
  poly(pts, v = 1) { this.g.poly(pts.map((p) => this.at(p)), v ? this.ink : this.paper); }
  cut(pts, v = 1) { this.poly(cut(pts), v); }
  disc(x, y, r, v = 1) { const p = this.at([x, y]); this.g.disc(p[0], p[1], r * this.s, v ? this.ink : this.paper); }
  oval(x, y, rx, ry, v = 1, n = 28) { this.poly(Array.from({ length: n }, (_, i) => [x + rx * Math.cos(i / n * 6.2832), y + ry * Math.sin(i / n * 6.2832)]), v); }
  limb(pts, w, v = 1) { const q = pts.map((p) => this.at(p)), z = Math.max(1.6, w * this.s); for (let i = 1; i < q.length; i++) this.g.line(...q[i - 1], ...q[i], v ? this.ink : this.paper, z); if (z > 3) for (const p of q) this.g.disc(p[0], p[1], z / 2, v ? this.ink : this.paper); }
  rect(x, y, w, h, v = 1) { this.poly([[x, y], [x + w, y], [x + w, y + h], [x, y + h]], v); }
}
const bez = (a, b, c, d, n = 12) => Array.from({ length: n + 1 }, (_, i) => { const t = i / n, u = 1 - t; return [0, 1].map((k) => u * u * u * a[k] + 3 * u * u * t * b[k] + 3 * u * t * t * c[k] + t * t * t * d[k]); });

// ------------------------------------------------------------------ the props: thirteen drums in a 100 x 100 box, origin at the middle of the floor (y up is negative). a: 1 at the hit, eases to 0
const bowler = (p) => { p.cut([[-20, -4, 1], [-21, -19], [-14, -32], [0, -36], [14, -32], [21, -19], [20, -4, 1]]); p.cut([[-29, -9], [-20, -4], [0, -2], [20, -4], [29, -9], [28, -2], [16, 3], [0, 4], [-16, 3], [-28, -2]]); p.rect(-21, -10.5, 42, 3.2, 0); };
const stick = (p, x, y, x2, y2, w = 6) => { p.limb([[x, y], [x2, y2]], w); p.disc(x, y, w * 0.8); };
const mallet = (p, x, y, x2, y2) => { p.limb([[x, y], [x2, y2]], 5); p.disc(x, y, 9); };
const rays = (p, x, y, r0, r1, a0, a1, n) => { for (let i = 0; i < n; i++) { const a = (a0 + (a1 - a0) * i / (n - 1)) * 6.2832, c = Math.sin(a), s = -Math.cos(a), w = 0.085; p.poly([[x + c * r0, y + s * r0], [x + Math.sin(a + w) * r1, y - Math.cos(a + w) * r1], [x + Math.sin(a - w) * r1, y - Math.cos(a - w) * r1]]); } };
const tom = (p, w, h, a) => { const y = -14 - h; for (const s of [-1, 1]) p.limb([[s * w * 0.62, -20], [s * w * 0.95, -2]], 6); p.cut([[-w, y, 1], [w, y, 1], [w * 0.93, y + h * 0.6], [w * 0.62, y + h], [-w * 0.62, y + h], [-w * 0.93, y + h * 0.6]]); p.oval(0, y, w, w * 0.24); p.oval(0, y, w - 5, w * 0.24 - 4, 0); p.rect(-w - 1, y + h * 0.3, 2 * w + 2, 4, 0); mallet(p, w * 0.1, y - 9 - (1 - a) * 18, w * 0.95 + 8, y - 34 - (1 - a) * 14); if (a > 0.5) rays(p, w * 0.1 - 3, y - 4, 20, 34, -0.2, 0.02, 3); };
const hand = (p) => { p.cut([[-13, 0, 1], [-17, -22], [-19, -40], [-17, -58], [-13, -59], [-10, -44, 1], [-9, -66], [-5, -72], [-1, -66], [-1, -45, 1], [2, -68], [6, -72], [9, -66], [8, -44, 1], [12, -60], [16, -62], [18, -56], [16, -34], [24, -44], [31, -45], [31, -38], [20, -20], [13, 0, 1]]); p.rect(-14, 4, 28, 10); };
const PROP = {
  BD: (p, a) => { const q = p.sub(-2, -14 * (1 - a), -0.2 * (1 - a)); q.cut([[-30, -92, 1], [6, -92, 1], [8, -58], [18, -44], [38, -34], [48, -22], [48, -13, 1], [-34, -13, 1], [-32, -40], [-28, -62]]); q.cut([[-36, -10, 1], [49, -10, 1], [48, 0, 1], [6, 0, 1], [0, -4, 1], [-10, -4, 1], [-12, 0, 1], [-36, 0, 1]]); q.rect(-30, -84, 37, 4, 0); for (let i = 0; i < 4; i++) q.limb([[-4 + i * 5, -66 + i * 9], [12 + i * 7, -70 + i * 9]], 3.6, 0); if (a > 0.45) { p.poly([[52, 0], [66, -16], [62, 0]]); p.poly([[-40, 0], [-54, -16], [-50, 0]]); p.poly([[56, -20], [68, -36], [60, -20]]); p.poly([[-44, -20], [-56, -36], [-48, -20]]); } },
  SD: (p, a) => { p.rect(-44, -44, 88, 44); p.oval(0, 0, 44, 9); p.oval(0, -44, 44, 11); p.oval(0, -44, 38, 7, 0); p.rect(-45, -30, 90, 4, 0); p.rect(-45, -4, 90, 4, 0); for (let i = -4; i < 4; i++) { p.limb([[i * 11, -25], [i * 11 + 5.5, -5]], 2.6, 0); p.limb([[i * 11 + 5.5, -5], [i * 11 + 11, -25]], 2.6, 0); } const u = (1 - a) * 22; stick(p, -8, -47 - u, -46, -82 - u * 0.5, 6.5); stick(p, 8, -47 - u, 46, -82 - u * 0.5, 6.5); },
  LT: (p, a) => tom(p, 42, 46, a), MT: (p, a) => tom(p, 32, 40, a), HT: (p, a) => tom(p, 22, 34, a),
  RS: (p, a) => { p.rect(-50, -34, 66, 34); p.oval(-17, -34, 33, 8); p.oval(-17, -34, 27, 4.5, 0); p.rect(-51, -24, 68, 4, 0); const q = p.sub(14, -37, (1 - a) * -0.42); q.poly([[-48, -4], [38, -7], [40, 0], [38, 7], [-48, 4]]); if (a > 0.45) rays(p, 18, -40, 16, 36, -0.12, 0.2, 5); },
  CP: (p, a) => { const d = 27 - 13 * a; const l = p.sub(-d, -14, 0.16 + 0.12 * a), r = p.sub(d, -14, -0.16 - 0.12 * a); hand(l); r.flip = -1; if (a > 0.3) { const o = p.sub(d, -14, -0.16 - 0.12 * a, 1.09); o.flip = -1; const k = o.ink; o.ink = o.paper; hand(o); o.ink = k; } hand(r); if (a > 0.45) rays(p, 0, -62, 26, 40, -0.11, 0.11, 5); },
  CH: (p, a) => bust(p, 3 * a, 0), OH: (p, a) => bust(p, 13 + 14 * a, 0.16),
  CR: (p, a) => { cymbal(p, -0.34 + a * 0.3, 46); if (a > 0.3) { rays(p, 0, -60, 36, 54, -0.13, 0.16, 7); } }, CY: (p, a) => { cymbal(p, 0.26 - a * 0.36, 48); },
  RD: (p, a) => { cymbal(p, a * 0.1, 48); stick(p, 14, -66 - (1 - a) * 12, 52, -92 - (1 - a) * 4, 6); },
  CB: (p, a) => { const q = p.sub(-12, -44, -0.1 - a * 0.24); q.cut([[-16, -34, 1], [16, -34, 1], [30, 34, 1], [-30, 34, 1]]); q.oval(0, 34, 30, 8); q.oval(0, 34, 23, 4, 0); q.limb([[-9, -34], [-9, -44], [9, -44], [9, -34]], 6); stick(p, 18 + (1 - a) * 9, -40, 50, -74, 6.5); if (a > 0.5) rays(p, 18, -40, 14, 30, 0.2, 0.42, 3); },
};
const bust = (p, lift, tilt) => { p.cut([[-44, 0, 1], [-42, -14], [-30, -22], [-12, -27, 1], [-10, -36, 1], [10, -36, 1], [12, -27, 1], [30, -22], [42, -14], [44, 0, 1]]); p.cut([[-17, -58, 1], [17, -58, 1], [17, -44], [10, -33], [0, -30], [-10, -33], [-17, -44]]); p.disc(-18, -48, 4.4); p.disc(18, -48, 4.4); p.poly([[-9, -27], [0, -21], [9, -27], [5, -4], [0, 0], [-5, -4]], 0); p.poly([[-7, -25], [0, -20], [-7, -15]]); p.poly([[7, -25], [0, -20], [7, -15]]); bowler(p.sub(lift * 0.3, -60 - lift, tilt)); };
const cymbal = (p, r, w) => { p.limb([[0, -54], [0, -8]], 6); p.poly([[-4, -14], [4, -14], [24, 0], [16, 0], [0, -9], [-16, 0], [-24, 0]]); const q = p.sub(0, -58, r); q.cut([[-w, 3, 1], [-w * 0.4, -5], [-12, -8], [-9, -16], [0, -19], [9, -16], [12, -8], [w * 0.4, -5], [w, 3, 1], [w * 0.4, 6], [-w * 0.4, 6]]); q.rect(-18, -5.4, 36, 2.6, 0); };

// ------------------------------------------------------------------ the performers, 130 tall, 60 wide, origin on the floor. e: what each drum is doing now, 0..1
const arm = (p, s, el, ha, w = 8) => { p.limb([[s * 15, -91], el, ha], w + 4.5, 0); p.limb([[s * 9, -92], [s * 15, -91]], w); p.limb([[s * 15, -91], el, ha], w); p.disc(ha[0], ha[1], 5.4); };
const PERF = [
  (p, e, up) => {                                                    // 909: a city gent in bowler, bow tie and waistcoat, with a cane. Kick kicks, hats tip the hat, claps clap overhead, the snare and rim swing the cane
    const k = e[0], drop = k * 3; if (!up) { p.cut([[-20, 0, 1], [-19, -30], [-15, -46], [0, -51], [13, -46], [16, -28], [15, 0, 1]]); p.limb([[4, -7], [22, -7]], 12); p.cut([[16, 0, 1], [17, -20], [26, -21], [28, 0, 1]]); p.disc(-3, -52, 9.5); p.limb([[-15, -38], [-24, -20], [-22, -5]], 8); const h = p.sub(-3, -52, 0.3, 0.52); bowler(h); return; }
    p.cut([[-12, -56, 1], [0, -56, 1], [-3, -8, 1], [-13, -8, 1]]); p.cut([[-3, -11, 1], [-3, 0, 1], [-21, 0, 1], [-20, -5], [-13, -11, 1]]);
    const l = p.sub(6, -55, -k * 0.74); l.cut([[-6, -2, 1], [7, -2, 1], [8, 47, 1], [-2, 47, 1]]); l.cut([[-2, 44, 1], [8, 44, 1], [16, 49], [17, 55, 1], [-2, 55, 1]]);
    p.cut([[-18, -94], [-9, -101], [9, -101], [18, -94], [16, -78], [15, -52, 1], [4, -52, 1], [0, -57, 1], [-4, -52, 1], [-15, -52, 1], [-16, -78]]);
    p.poly([[-7.5, -101], [7.5, -101], [0, -79]], 0); p.poly([[-7, -100], [0, -96.5], [-7, -93]]); p.poly([[7, -100], [0, -96.5], [7, -93]]); p.disc(0, -72, 1.7, 0); p.disc(0, -64, 1.7, 0);
    p.rect(-3.5, -106, 7, 5); p.disc(0, -112, 9.5); const o = Math.max(e[8] * 12, e[7] * 4); bowler(p.sub(e[8] * 2, -117 - o, e[8] * 0.2, 0.56));
    if (e[6] > 0.25) { arm(p, -1, [-25, -112], [-4, -142 + (1 - e[6]) * 12], 7); arm(p, 1, [25, -112], [4, -142 + (1 - e[6]) * 12], 7); return; }
    const t = Math.max(e[2], e[3], e[4]), c = Math.max(e[9], e[10]), n = Math.max(e[1], e[5] * 0.5), h = [-22 - n * 2, -57 - n * 22], q = p.sub(h[0], h[1], n * 1.0);
    q.limb([[0, -6], [0, 54]], 3.6); arm(p, -1, [-23, -76], h, 7);
    if (c > 0.2) { arm(p, 1, [25, -98], [23, -122], 7); p.oval(21, -131, 10, 3); } else arm(p, 1, [23 + t * 5, -76 - t * 6], [22 + t * 4, -57 - t * 36], 7);
  },
  (p, e, up) => {                                                    // 808: the big skirt is the boom. Cowbell in one hand, maraca in the other
    const k = e[0], hat = (q) => { q.cut([[-23, 2], [-12, -3], [0, -4], [12, -3], [23, 2], [12, 5], [0, 5], [-12, 5]]); q.cut([[-10, -2, 1], [-9, -11], [0, -14], [9, -11], [10, -2, 1]]); };
    if (!up) { p.cut([[-29, 0, 1], [-27, -13], [-15, -24], [0, -26], [15, -24], [27, -13], [29, 0, 1]]); p.cut([[-9, -22, 1], [-12, -40], [0, -45], [12, -40], [9, -22, 1]]); p.limb([[-10, -38], [-19, -24], [-21, -6]], 6); p.limb([[10, -38], [19, -24], [21, -6]], 6); p.disc(0, -47, 9); hat(p.sub(0, -48)); return; }
    p.limb([[-7, -30], [-7, -3]], 6); p.limb([[7, -30], [7, -3]], 6); p.cut([[-4, -6, 1], [-4, 0, 1], [-17, 0, 1], [-10, -6, 1]]); p.cut([[4, -6, 1], [4, 0, 1], [17, 0, 1], [10, -6, 1]]);
    const w = 21 + k * 8, y = -22 - k * 5; p.cut([[-7, -76, 1], [7, -76, 1], [w * 0.72, -52], [w, y, 1], [w * 0.5, y + 5], [0, y + 2], [-w * 0.5, y + 5], [-w, y, 1], [-w * 0.72, -52]]);
    for (const [x, q] of [[0, -62], [-0.42, -47], [0.42, -47], [0, -37], [-0.66, -31], [0.66, -31]]) p.disc(x * w, q, 3.4, 0);
    p.cut([[-13, -97], [0, -100], [13, -97], [8, -74, 1], [-8, -74, 1]]); p.rect(-3.5, -106, 7, 9); p.disc(0, -109, 9); p.disc(-9, -104, 4.5); hat(p.sub(0, -115 - Math.max(e[9] * 12, e[10] * 4), e[9] * 0.2));
    if (e[6] > 0.25) { arm(p, -1, [-24, -108], [-4, -136 + (1 - e[6]) * 12], 6.5); arm(p, 1, [24, -108], [4, -136 + (1 - e[6]) * 12], 6.5); return; }
    const l = Math.max(e[1], e[2], e[3], e[4], e[5]), b = e[7]; arm(p, -1, [-24, -80], [-24, -96 - l * 18], 6.5); p.oval(-24, -103 - l * 20, 5.5, 7.5);
    arm(p, 1, [24, -84], [22, -94 - b * 16], 6.5); const q = p.sub(23, -96 - b * 18, b * 0.4); q.poly([[-5, -14], [5, -14], [8, 2], [-8, 2]]);
  },
  (p, e, up) => bird(p, e, up, 0), (p, e, up) => bird(p, e, up, 1),
];
// e: { n: neck 0..1 (pitch), open: beak 0..1 (level x cutoff), acc }
function beakHead(p, x, y, open, hook, s = 1, rot = 0) {
  const h = p.sub(x, y, rot, s); h.cut([[-10, 2], [-8, -8], [1, -11], [9, -7], [11, 0], [6, 8], [-4, 9]]); const o = open * 0.5;
  if (!hook) { h.sub(8, -2, -o).poly([[-2, -4], [20, 1], [-2, 3]]); h.sub(7, 1, o * 0.9).poly([[-2, -1], [17, 1], [-2, 5]]); } else { h.sub(8, -2, -o).cut([[-2, -5, 1], [10, -3], [17, 5], [15, 14, 1], [9, 6], [-2, 3, 1]]); h.sub(6, 3, o).cut([[-2, -1, 1], [8, 3], [10, 9, 1], [2, 8], [-3, 5, 1]]); }
  h.disc(2, -3, 2.6, 0); return h;
}
function bird(p, e, up, two) {
  const q = p.sub(0, 0, 0, up ? 1.12 : 1.1); if (two) q.flip = -p.flip;
  if (!up) { q.cut([[-28, -22, 1], [-14, -25], [4, -28], [20, -20], [24, -9], [16, 0], [-12, 0], [-20, -8]]); q.limb(bez([16, -14], [30, -34], [14, -50], [2, -36]), 9); beakHead(q, -1, -33, 0, two, 0.8, 2.5); return; }
  const hy = -88 - e.n * 32, w = e.acc ? 1 : 0, by = two ? -52 : -46;
  if (two) { q.limb([[-3, by + 8], [-3, 0]], 5.5); q.poly([[-6, 0], [10, 0], [-3, -6]]); q.limb([[4, by + 8], [15, by + 26], [-3, by + 27]], 4); } else { q.limb([[-9, by + 8], [-9, 0]], 6); q.limb([[4, by + 8], [4, 0]], 6); q.poly([[-13, 0], [2, 0], [-9, -7]]); q.poly([[0, 0], [16, 0], [4, -7]]); }
  q.limb(bez([10, by - 6], [26, by - 22], [two ? -16 : -10, hy + 28], [4, hy + 2], 14), two ? 11 : 13);
  if (two) q.cut([[-26, by + 4, 1], [-20, by - 10], [-4, by - 17], [12, by - 12], [18, by], [8, by + 12], [-10, by + 11]]); else q.cut([[-29, by - 16, 1], [-16, by - 13], [0, by - 17], [14, by - 13], [19, by - 1], [10, by + 12], [-8, by + 12], [-20, by + 1]]);
  if (w) q.cut([[-4, by - 6, 1], [-26, by - 40, 1], [-12, by - 34, 1], [-8, by - 44, 1], [2, by - 32, 1], [10, by - 36, 1], [10, by - 4, 1]]); else q.cut([[-15, by - 5], [-2, by - 7], [8, by - 1], [-2, by + 4], [-10, by + 2]], 0); if (!w) q.cut([[-12, by - 4], [-2, by - 5], [5, by - 1], [-2, by + 1.5], [-8, by + 1]]);
  beakHead(q, 6, hy, e.open, two, 0.97, 0);
}

// ------------------------------------------------------------------ small pictograms: drawing programs on a 24 x 24 sheet, any size.
// r x y w h | d x y r | p x y x y.. | l x y x y w | a x y r ri from to | t letter; capitals cut paper
const GLY = {
  fill: 'r1 16 4 7 r7 11 4 12 r13 6 4 17 r19 1 4 22', A: 'tA', B: 'tB', reload: 'a12 13 10 6 .1 .88 p11 -1 11 9 2 5', tap: 'r9 1 6 14 p4 12 20 12 19 23 7 23 R14 9 1 6', quant: 'a12 12 11 5 .75 1.25 r1 12 6 10 r17 12 6 10 R1 17 6 2 R17 17 6 2', perf: 'd12 12 11 D12 12 7 d12 12 4',
  undo: 'a13 14 9 5 .8 1.45 p1 9 11 1 11 15', redo: 'a11 14 9 5 .55 1.2 p23 9 13 1 13 15', clear: 'l3 3 21 21 6 l21 3 3 21 6',
  slide: 'p0 22 0 17 9 17 17 3 24 3 24 22', accent: 'p12 1 24 23 0 23', tie: 'r0 7 9 11 r15 7 9 11 r8 10 8 5', octdn: 'p2 2 22 2 12 12 p2 12 22 12 12 22', octup: 'p2 12 22 12 12 2 p2 22 22 22 12 12', dn: 'p2 6 22 6 12 20', up: 'p2 19 22 19 12 5', rest: 'r2 4 20 16 R6 8 12 8',
  fx: 'a12 22 12 9 .75 1.25 a12 22 7 4 .75 1.25 r0 21 24 3', mute: 'p0 8 5 8 12 1 12 23 5 16 0 16 l15 8 23 16 3.4 l23 8 15 16 3.4', hills: 'p0 23 0 14 4 6 8 12 12 3 16 13 20 9 24 17 24 23', mix: 'r0 10 5 14 r6 3 5 21 r13 13 5 11 r19 6 5 18', what: 't?', save: 'r9 0 6 10 p3 9 21 9 12 18 r0 20 24 4 r0 15 3 6 r21 15 3 6', egg: 'd12 14 9 p4 12 7 4 12 1 17 4 20 12', steps: 'r0 4 5 20 r6 16 5 8 r13 4 5 20 r19 11 5 13', play: 'p4 1 23 12 4 23', rec: 'd12 12 11', back: 'p0 12 11 2 11 22 p11 12 22 2 22 22', fwd: 'p2 2 13 12 2 22 p13 2 24 12 13 22', song: 'r0 2 14 6 r16 2 8 6 r0 9 8 6 r10 9 14 6 r0 16 18 6 r20 16 4 6',
  REPEAT: 'r0 3 4 18 r7 3 4 18 r14 3 4 18 r21 3 4 18', 'TAPE STOP': 'r0 2 5 21 r7 9 5 14 r14 15 5 8 r20 20 4 3', REVERSE: 'p0 12 11 2 11 22 p11 12 22 2 22 22', FREEZE: 'l12 0 12 24 4 l2 6 22 18 4 l22 6 2 18 4', HALF: 't1/2', DOUBLE: 'tX2', 'SEQ REV': 'r18 2 5 21 r12 8 5 15 r6 13 5 10 r0 18 5 5 p0 6 8 0 8 12', SHUFFLE: 'l1 5 19 19 4 l1 19 19 5 4 p24 1 24 10 15 3 p24 23 24 14 15 21', SCRATCH: 'd12 12 11 D12 12 3 L12 12 22 4 2.4 L12 12 2 20 2.4', GATE: 'r0 1 4 22 r7 1 2 22 r12 1 4 22 r19 1 2 22', 'SWING KILL': 'r1 0 22 4 r10 3 4 12 d12 17 6', 'JUMP BACK': 'a14 14 9 5 .8 1.3 p0 12 11 5 11 19', 'PAGE LOOP': 'r1 4 22 17 R5 8 14 9 P9 0 17 0 17 10 p17 6 9 0 9 12',
  'LOW PASS': 'tLP', 'HIGH PASS': 'tHP', BAND: 'tBP', 'KILL LOW': 'tLO', 'KILL MID': 'tMID', 'KILL HIGH': 'tHI', 'DLY THROW': 'd6 12 6 d16 12 4 d22 12 2', 'ECHO FRZ': 'd4 12 4 d13 12 4 d21 12 3 r0 20 24 3 r0 1 24 3', 'REV WASH': 'a7 12 12 9 0 .5 a7 12 6.5 3.5 0 .5 r0 1 4 22', CRUSH: 'r0 18 24 5 r6 12 18 6 r12 6 12 6 r18 0 6 6', DRIVE: 'p0 23 3 4 7 14 11 0 14 12 18 2 24 23', PUMP: 'r9 0 6 8 p2 7 22 7 12 17 r0 19 24 5', ACID: 'd12 12 12 R7 6 3 5 R14 6 3 5 A12 12 9 6 .28 .72', 'OCT UP': 'p2 12 22 12 12 2 p2 22 22 22 12 12', BUILD: 'p0 23 24 1 24 23', DROP: 'r8 0 8 11 p0 10 24 10 12 23',
};
function icon(g, k, x, y, s = 24, ink = INK, paper = PAPER) {              // x, y: its middle
  const z = s / 24, X = (v) => x + (v - 12) * z, Y = (v) => y + (v - 12) * z;
  if (GLY[k][0] === 't') { const w = GLY[k].slice(1), h = Math.round(s * (w.length > 1 ? 0.8 : 0.92)); if (w.length < 2) text(g, x, y - (h >> 1), w, h, ink, { al: 0.5 }); else fit(g, x - 11, y - (h >> 1), 23, h, w, ink, { al: 0.5, max: 0.62, min: 0.36 }); return; }
  for (const m of GLY[k].match(/[a-zA-Z][^a-zA-Z]*/g)) {
    const o = m[0].toLowerCase(), c = o === m[0] ? ink : paper, a = m.slice(1).trim().split(/\s+/).map(Number);
    if (o === 'r') { const x0 = Math.round(X(a[0])), y0 = Math.round(Y(a[1])); g.rect(x0, y0, Math.max(1, Math.round(X(a[0] + a[2])) - x0), Math.max(1, Math.round(Y(a[1] + a[3])) - y0), c); } else if (o === 'd') g.disc(X(a[0]), Y(a[1]), a[2] * z, c);
    else if (o === 'p') g.poly(Array.from({ length: a.length / 2 }, (_, i) => [X(a[2 * i]), Y(a[2 * i + 1])]), c); else if (o === 'l') g.line(X(a[0]), Y(a[1]), X(a[2]), Y(a[3]), c, a[4] * z); else if (o === 'a') g.ring(X(a[0]), Y(a[1]), a[2] * z, a[3] * z, c, false, a[4], a[5]);
  }
}
function partIcon(g, i, x, y, s = 26, ink = INK, paper = PAPER) {          // the four heads
  const o = { ink, paper };
  if (i === 0) bust(new Pen(g, x, y + s * 0.5, s / 96, o), 2, 0);
  else if (i === 1) { const p = new Pen(g, x, y + s * 0.5, s / 96, o); p.cut([[-40, 0, 1], [-36, -14], [-14, -22, 1], [14, -22, 1], [36, -14], [40, 0, 1]]); p.cut([[-17, -62, 1], [17, -62, 1], [21, -44], [30, -24, 1], [10, -22, 1], [0, -27], [-10, -22, 1], [-30, -24, 1], [-21, -44]]); for (const k of [-2, -1, 0, 1, 2]) p.disc(k * 8, -9 - Math.abs(k) * 3.6, 3.6, 0); p.oval(0, -62, 46, 8); p.cut([[-20, -64, 1], [-19, -84], [0, -92], [19, -84], [20, -64, 1]]); p.rect(-20, -74, 40, 4, 0); }
  else { const p = new Pen(g, x + (i === 2 ? -s * 0.2 : s * 0.2), y - s * 0.14, s / 38, { ...o, flip: i === 2 ? 1 : -1 }); p.limb([[-3, 4], [-5, 20]], 9); beakHead(p, 0, 0, 0.45, i === 3, 1.1); }
}
// the punch-in keys, sorted into families; each entry is [name, first key, keys, left, width]
const FXB = ['REPEAT', 'PAGE LOOP', 'JUMP BACK', 'TAPE STOP', 'FREEZE', 'REVERSE', 'SEQ REV', 'SCRATCH', 'HALF', 'DOUBLE', 'GATE'], FXW = ['LOW PASS', 'HIGH PASS', 'ACID', 'BAND', 'KILL LOW', 'KILL MID', 'KILL HIGH', 'DLY THROW', 'ECHO FRZ', 'REV WASH', 'CRUSH', 'DRIVE', 'PUMP', 'OCT UP', 'BUILD', 'DROP'], FXO = ['SWING KILL', 'SHUFFLE'];
const FAMB = [['REPEAT', 0, 58], ['STOP', 60, 44], ['BACK', 106, 57], ['SPEED', 165, 43], ['CUT', 210, 30]], FAMW = [['FILTER', 0, 58], ['KILL', 60, 43], ['ECHO', 105, 43], ['DIRT', 150, 43], ['RISE', 195, 45]];
const tabs = (g, y, f) => f.forEach(([n, x, w]) => { g.rect(x, y, w, 20, INK); fit(g, x + 2, y + 3, w - 4, 14, n, PAPER, { al: 0.5, max: 0.72, min: 0.36 }); });
const wx = (i) => i * 15 + 7, bx = (i) => BLACK_X[i] * 15 - 1;                // where a white and a black key stand on the screen
// key pictures in two tiers, each straight above its key: fn(i) gives { k, on, off, part, prop } or null
function keyRow(g, kind, y, fn, z = 26) {
  for (let i = 0; i < (kind === 'w' ? 16 : 11); i++) {
    const c = fn(i); if (!c) continue; const x = clamp(kind === 'w' ? wx(i) : bx(i), z < 24 ? 12 : 14, W - (z < 24 ? 12 : 14)), cy = y + z / 2 + (i & 1) * z, q = c.on ? [PAPER, INK] : [INK, PAPER], s = z < 24 ? 21 : Math.min(z - 5, 28);
    if (c.on) g.disc(x, cy, Math.min(z / 2, 16), INK); if (c.prop) PROP[c.prop](new Pen(g, x, cy + s * 0.52, s / 100, { ink: q[0], paper: q[1] }), 0); else if (c.part !== undefined) partIcon(g, c.part, x, cy, s, ...q); else icon(g, c.k, x, cy, c.on ? s * 0.8 : s, ...q); if (c.off) silence(g, x - 15, cy - z / 2, 30, z, 0);
  }
}
function stack(g, x, y, s, c) { s = up(s); [...s].forEach((q, i) => text(g, x, y + i * 15, q, 13, c, { cw: 10, al: 0.5 })); return s.length * 15; }   // letters piled up inside a key

// ------------------------------------------------------------------ values: what a knob holds
const K = (S, id, n) => { const p = S.P[id]; return { id, n: n || NM[p.n] || p.n, f: () => S.fmt(id), v: () => S.norm(id), opt: !!p.opts, mid: ['pan', 'eq', 'semi', 'dj'].includes(p.k), t: (d, fast) => S.turn(id, p.opts || p.k === 'raw' ? d : p.k === 'db' || p.k === 'eq' ? (fast ? 2 * d : d / 3) : fast ? 2 * d : d), reset: () => S.reset(id) }; };
const NM = { VELOCITY: 'HIT', RATCHET: 'ROLL', FEEDBACK: 'REPEAT', THRESHOLD: 'THRESH', MAKEUP: 'GAIN', 'ACC DECAY': 'ACC DEC', 'DRIVE TYPE': 'TYPE', 'INSERT 1': 'UNIT', 'INSERT 2': 'UNIT', 'LOW BELL': 'LOW IS', 'HIGH BELL': 'HIGH IS', 'ENV MOD': 'ENV', ACCENTS: 'ACCENT', SLIDES: 'SLIDE', DENSITY: 'NOTES', OCTAVES: 'RANGE' };
const own = (n, f, v, t, o = {}) => ({ n, f, v, t, ...o });
const isD = (S) => S.part < 2, drum = (S) => S.drum[S.part], dname = (S) => DRUMS[S.part][drum(S)], DIRS = ['FWD', 'BACK', 'BOTH', 'DICE'];
const chunk = (a, n = 4) => Array.from({ length: Math.ceil(a.length / n) }, (_, i) => a.slice(i * n, i * n + n));
const drumIds = (S) => { const p = `d${S.part}.${drum(S)}.`; return Object.keys(S.P).filter((k) => k.startsWith(p)); };
const bIds = (S) => ['cutoff', 'reso', 'env', 'decay', 'accent', 'wave', 'drive', 'dtype', 'slide', 'tune', 'vol', 'adec', 'model'].map((k) => `b${S.part}.${k}`);
const soundIds = (S) => (isD(S) ? drumIds(S).filter((k) => !/level|pan|rev|dly/.test(k)) : bIds(S));
const FXN = ['REVERB', 'DELAY', 'SLOT C', 'SLOT D'], ROWS = ['level', 'pan', 'rev', 'dly', 'c', 'd', 'busb'];
const pick = (e, k, lo, hi, d) => { e[k] = clamp(e[k] + d, lo, hi); };
function stepKnobs(S, s) {
  const b = !isD(S), d = b ? 0 : drum(S), e = S.stepAt(S.part, d, s), o = (n, k, lo, hi, f, x) => own(n, () => f(e[k]), () => (e[k] - lo) / (hi - lo), (q) => { pick(e, k, lo, hi, q); if (!e.on) e.on = 1; S.touch(); }, x);
  const A = [o('HIT', 'vel', 1, 127, String), o('CHANCE', 'cond', 0, CONDS.length - 1, (v) => CONDS[v], { opt: 1 }), o('ROLL', 'rat', 0, RATCH.length - 1, (v) => RATCH[v], { opt: 1 }), o('NUDGE', 'micro', -24, 24, (v) => (v > 0 ? '+' : '') + v, { mid: 1 })];
  const B = [o('RAMP', 'ramp', -8, 8, (v) => (v > 0 ? '+' : '') + v, { mid: 1 }), o('R PITCH', 'rpitch', -12, 12, (v) => (v > 0 ? '+' : '') + v, { mid: 1 }), o('SILENT', 'trigless', 0, 1, (v) => (v ? 'YES' : 'NO'), { opt: 1 })];
  const N = [o('NOTE', 'note', 12, 60, noteName, { opt: 1 }), o('LENGTH', 'len', 1, 16, String, { opt: 1 }), o('SLIDE', 'sld', 0, 1, (v) => (v ? 'ON' : 'OFF'), { opt: 1 }), o('ACCENT', 'acc', 0, 1, (v) => (v ? 'ON' : 'OFF'), { opt: 1 })];
  const L = chunk((b ? bIds(S) : drumIds(S)).map((id) => { const k = id.split('.').pop(), p = S.P[id], v = () => e.lock?.[k] ?? p.v; return own(NM[p.n] || p.n, () => { const was = p.v; p.v = v(); const r = S.fmt(id); p.v = was; return r; }, () => v() / p.max, (q, fast) => S.lock(S.part, d, s, id, p.opts ? q : fast ? 2 * q : q), { opt: !!p.opts, lock: () => e.lock?.[k] !== undefined }); }));
  return [...(b ? [N] : []), A, B, ...L];
}
function shapeKnobs(S) {
  const m = S.cur(S.part).m[S.part], o = (n, k, lo, hi, f, x) => own(n, () => f(m[k]), () => (m[k] - lo) / (hi - lo), (d) => { pick(m, k, lo, hi, d); S.touch(); }, x), r = [o('LENGTH', 'len', 1, 64, String, { opt: 1 }), o('RATE', 'rate', 0, RATES.length - 1, (v) => RATES[v], { opt: 1 }), o('WAY', 'dir', 0, 3, (v) => DIRS[v], { opt: 1 }), o('MOVE', 'trans', -24, 24, (v) => (v > 0 ? '+' : '') + v, { mid: 1, opt: 1 })];
  if (!isD(S)) return [r]; const l = S.cur(S.part).dl[S.part], d = drum(S); return [r, [own(DNAME[dname(S)], () => (l[d] ? String(l[d]) : 'SAME'), () => l[d] / 64, (q) => { l[d] = clamp(l[d] + q, 0, 64); S.touch(); }, { opt: 1 })]];
}
const open = (S, ui) => (ui.hb && (ui.used || S.t - ui.hbT > 140) ? ui.hb : null);     // the layer on show (a quick tap never flashes it)
// every knob page of where we are; ALGORITHM walks through them
function pages(S, ui) {
  const k = (...a) => a.map((q) => (Array.isArray(q) ? K(S, ...q) : K(S, q))), L = open(S, ui), m = S.part;
  if (ui.step >= 0) return stepKnobs(S, ui.step);
  if (L === 'FX') return [[...k('fx.rep', 'fx.amt', 'fx.amt2'), own('AIM', () => (S.fx.target < 0 ? 'ALL' : PARTS[S.fx.target]), () => (S.fx.target + 1) / 4, (d) => { S.fx.target = clamp(S.fx.target + d, -1, 3); }, { opt: 1 })]];
  if (L === 'SEQ') return shapeKnobs(S);
  if (L === 'LFO') { const p = isD(S) ? `d${m}.${drum(S)}.` : `m${m}.`; return [k(p + 'level', p + 'pan', p + 'rev', p + 'dly')]; }
  const four = (r) => PARTS.map((n, i) => K(S, `m${i}.${r}`, n)), p = `m${m}.`;
  switch (ui.scr) {
    case 'sound': return chunk(soundIds(S).map((id) => K(S, id)));
    case 'write': case 'keys': if (ui.scr === 'keys' && !isD(S)) return chunk(['dens', 'gacc', 'gsld', 'octs', 'root', 'scale', 'oct', 'mut'].map((q) => K(S, `b${m}.${q}`))); return chunk(soundIds(S).map((id) => K(S, id)));
    case 'mix': return ROWS.map(four);
    case 'strip': return [k(p + 'lf', p + 'mf', p + 'hf', p + 'hpf'), k(p + 'comp', p + 'drive', p + 'lfb', p + 'hfb'), ...[1, 2].flatMap((s) => [k(p + `i${s}`, p + `i${s}mix`), ['A', 'B', 'C', 'D'].map((_, j) => K(S, p + `i${s}p${j}`))])];
    case 'fx': if (ui.fx === 0) return [four('rev'), k('fx.rdec', 'fx.rtone', 'fx.rcut', 'fx.rlev')]; if (ui.fx === 1) return [four('dly'), k('fx.dtime', 'fx.dfb', 'fx.dtone', 'fx.dtape'), k('fx.dlo', 'fx.dmid', 'fx.dhi', 'fx.dcut'), k('fx.dwid', 'fx.dlev')]; { const c = 'cd'[ui.fx - 2]; return [four(c), k([`fx.${c}`, 'KIND']), k(`fx.${c}0`, `fx.${c}1`, `fx.${c}2`, `fx.${c}3`)]; }
    case 'master': return [k('bc.thr', 'bc.gain', 'bc.ratio', 'bc.mix'), k('bc.att', 'bc.rel', ['bc.hpf', 'LOW CUT'], ['bc.in', 'COMP']), k('ms.drive', 'ms.comp', 'ms.pump', 'ms.filter')];
    case 'song': { const b = S.song[ui.bar]; return [[own('BAR', () => String(ui.bar + 1), () => ui.bar / 191, (d) => { ui.bar = clamp(ui.bar + d, 0, S.song.length - 1); }, { opt: 1 }), own('PATTERN', () => String(b.p[m] + 1), () => b.p[m] / 31, (d) => { b.p[m] = clamp(b.p[m] + d, 0, 31); S.touch(); }, { opt: 1 }), own('TIMES', () => 'x' + b.rep, () => b.rep / 16, (d) => { b.rep = clamp(b.rep + d, 1, 16); S.touch(); }, { opt: 1 }), own('LENGTH', () => String(S.song.length), () => S.song.length / 192, (d) => { if (d > 0 && S.song.length < 192) S.song.push(structuredClone(S.song[S.song.length - 1])); else if (d < 0 && S.song.length > 1) S.song.pop(); ui.bar = Math.min(ui.bar, S.song.length - 1); S.touch(); }, { opt: 1 })]]; }
    case 'set': { const o = SETTINGS[ui.set][1], f = own(SETTINGS[ui.set][0], () => setVal(S, ui.set), () => 0, (d) => { if (Array.isArray(o)) S.set[ui.set] = clamp(S.set[ui.set] + d, 0, o.length - 1); else if (o !== '!') S.set[ui.set] = clamp(S.set[ui.set] + d, 1, 16); }), mv = own('LIST', () => '', () => 0, (d) => { ui.set = clamp(ui.set + d, 0, SETTINGS.length - 1); }); mv.quiet = f.quiet = 1; return [[mv, mv, f, f]]; }
  }
  return [k('ms.filter', 'ms.pump', 'bpm', 'xf'), k('swing', ['ms.reso', 'EDGE'], 'ms.drive', 'ms.comp')];
}
const setVal = (S, i) => { const o = SETTINGS[i][1]; if (SETTINGS[i][0] === 'THEME') return THEMES[S.set[i]][0]; return o === '!' ? 'DO IT' : Array.isArray(o) ? o[S.set[i]] : String(S.set[i]); };
const pg = (S, ui) => { const a = pages(S, ui), key = where(S, ui); return [a, clamp(ui.pg[key] || 0, 0, a.length - 1), key]; };
const where = (S, ui) => (ui.step >= 0 ? 'step' + isD(S) : ['FX', 'SEQ', 'LFO'].includes(open(S, ui)) ? ui.hb : ui.scr + (ui.scr === 'fx' ? ui.fx : '') + (['sound', 'write', 'keys'].includes(ui.scr) ? isD(S) : ''));
const say = (S, ui, s, ms = 900) => { ui.say = { s, t: S.t + ms }; ui.read = null; };

// ------------------------------------------------------------------ the page: a head of 62 px (name, or the knob that is turning) and the picture under it
function sheet(g, x, y, w, h, v, mid) { if (mid) { const c = x + w / 2, e = x + v * w; xor(g, Math.min(c, e), y, Math.abs(e - c), h); } else xor(g, x, y, v * w, h); }
function head(g, S, ui, title, { tile = null, pn = 0, pc = 0, right = null } = {}) {
  const r = ui.read;
  if (r && r.t > S.t) { fit(g, 8, 19, 96, 24, r.k.n, INK, { min: 0.42 }); fit(g, 112, 8, 120, 46, r.k.f(), INK, { al: 1, max: 0.8 }); g.rect(0, 58, W, 4, INK); sheet(g, 0, 0, W, 62, clamp(r.k.v(), 0, 1), r.k.mid); return; }
  if (ui.say && ui.say.t > S.t) { g.rect(0, 0, W, 62, INK); fit(g, 8, 11, 224, 40, ui.say.s, PAPER, { al: 0.5 }); return; }
  let x = 10; if (tile !== null) { g.rect(0, 0, 66, 62, INK); fit(g, 7, 9, 52, 44, String(tile), PAPER, { al: 0.5, max: 0.8, min: 0.4 }); x = 78; }
  if (right !== null) { right(); return; } fit(g, x, pn > 1 ? 8 : 10, 232 - x, 42, title, INK, { max: 0.86, min: 0.42 });
  if (pn > 1) { const w = (232 - x) / pn; for (let i = 0; i < pn; i++) g.rect(x + Math.round(i * w), i === pc ? 55 : 57, Math.round(w) - 3, i === pc ? 5 : 2, INK); }
}
// four columns of ink standing on the floor, under KNOB 1-4; a word where the value is a word
function tanks(g, S, ks, y0 = 162) {
  const f = H - 24, h = f - y0; g.rect(0, f, W, 24, INK);
  for (let i = 0; i < 4; i++) {
    const k = ks[i]; if (!k) continue; const x = i * 60 + 2, w = 56, v = clamp(k.v(), 0, 1); fit(g, x, H - 18, w, 14, k.n, PAPER, { al: 0.5, max: 0.72, min: 0.3 });
    if (k.opt) fit(g, x + 1, f - 40, w - 2, 28, k.f(), INK, { al: 0.5, min: 0.36 }); else if (k.mid) { const m = Math.round(y0 + h / 2), e = m - (v - 0.5) * h; g.rect(x, m - 1, w, 3, INK); g.rect(x, Math.min(m, e), w, Math.abs(e - m), INK); } else g.rect(x, f - v * h, w, v * h, INK);
    if (k.lock?.()) g.disc(x + 28, y0 + 2, 5, INK);
  }
}
const DE = (S, ui, m) => ui.e[m];
function performer(g, S, ui, i, x, y, s = 1) {
  const on = S.heard(i), halo = i === 1 && ui.e[0][0] > 0.12 && s > 0.5;
  if (halo) { const o = { ink: PAPER }; for (const [a, b] of [[-3, 0], [3, 0], [0, -2]]) PERF[1](new Pen(g, x + a, y + b, s, o), ui.e[1], on); }
  PERF[i](new Pen(g, x, y, s), i < 2 ? DE(S, ui, i) : { n: ui.n[i - 2], open: ui.o[i - 2], acc: ui.ac[i - 2] > 0.35 }, on); if (!on) silence(g, x - 32 * s, y - 72 * s, 64 * s, 72 * s);
}
function stage(g, S, ui, y, s = 1, x0 = 0, z = 1) { const d = 60 * s; for (const i of [0, 1, 2, 3]) performer(g, S, ui, i, x0 + d * (i + 0.5) + [-1, 0, -7, 4][i] * s, y, s * z); punch(g, S, ui, Math.round(x0), Math.round(y - 142 * s), Math.round(4 * d), Math.round(142 * s)); }
// a punch-in effect is done to the picture itself
function punch(g, S, ui, x, y, w, h) {
  const F = new Set([...S.fx.held, ...S.fx.latched]); if (!F.size) return; const age = (n) => clamp((S.t - (ui.ft[n] || 0)) / 700, 0, 1), r = Array.from({ length: h }, (_, j) => g.b.slice((y + j) * W + x, (y + j) * W + x + w)), amt = S.P['fx.amt'].v / 127;
  const map = (f) => { const q = r.map((a) => a.slice()); for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) { const [a, b] = f(i, j); r[j][i] = b >= 0 && b < h && a >= 0 && a < w ? q[Math.floor(b)][Math.floor(a)] : PAPER; } };
  const has = (...n) => n.find((k) => F.has(k)), c = Math.round(w / 4), st = S.step;
  if (has('REPEAT', 'PAGE LOOP')) { const n = F.has('REPEAT') ? [1, 2, 2, 4, 3, 4, 3, 4][S.P['fx.rep'].v] : 2, z = Math.round(w / (n === 3 ? 4 : n)), o = n > 1 ? Math.max(0, S.fx.target) * c : 0; map((i, j) => [Math.min(o, w - z) + i % z, j]); }
  if (has('REVERSE', 'SEQ REV')) map((i, j) => [w - 1 - i, j]); if (has('SHUFFLE')) map((i, j) => { const p = [[2, 0, 3, 1], [1, 3, 0, 2]][(st >> 1) & 1]; return [Math.min(w - 1, p[Math.min(3, Math.floor(i / c))] * c + i % c), j]; });
  if (has('TAPE STOP')) { const z = 1 - 0.62 * age('TAPE STOP'); map((i, j) => [i, h - (h - j) / z]); } if (has('PUMP')) { const z = 1 - 0.3 * ui.e[0][0]; map((i, j) => [i, h - (h - j) / z]); } if (has('OCT UP')) map((i, j) => [i, j + h * 0.18]); if (has('JUMP BACK')) map((i, j) => [(i + c) % w, j]);
  if (has('HALF')) map((i, j) => [Math.floor(i / c) & 1 ? -1 : i, j]); if (has('DOUBLE')) map((i, j) => [(i * 2) % w, h - (h - j) * 2]); if (has('SCRATCH')) { const a = Math.sin(S.t / 60) * c * 0.4; map((i, j) => [i + a * (((j / 12) | 0) & 1 ? 1 : -1), j]); } if (has('CRUSH')) { const z = 2 + Math.round(4 * amt); map((i, j) => [i - i % z + (z >> 1), j - j % z + (z >> 1)]); } if (has('GATE')) map((i, j) => [((i / 10) | 0) % 2 === (st & 1) ? i : -1, j]);
  if (has('DRIVE', 'ACID')) { const z = 1 + Math.round(3 * amt); map((i, j) => [i + (((j / 5) | 0) & 1 ? z : -z), j]); }
  const T = has('DLY THROW', 'ECHO FRZ', 'REV WASH'); if (T) { const q = r.map((a) => a.slice()); for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) if (q[j][i] !== INK) for (let k = 1; k < 4; k++) if (q[j][i - k * 9] === INK && (i + j) % (2 + 2 * k) < 2) r[j][i] = INK; }
  const band = (a, b) => { for (let j = Math.floor(a * h); j < b * h; j++) r[j].fill(PAPER); }; if (has('KILL HIGH')) band(0, 0.36); if (has('KILL MID')) band(0.36, 0.66); if (has('KILL LOW')) band(0.66, 1);
  r.forEach((a, j) => g.b.set(a, (y + j) * W + x)); if (has('LOW PASS')) xor(g, x + w * (1 - 0.6 * amt), y, w * 0.6 * amt, h); if (has('HIGH PASS')) xor(g, x, y, w * 0.6 * amt, h); if (has('BAND')) { xor(g, x, y, w * 0.3 * amt, h); xor(g, x + w - Math.round(w * 0.3 * amt), y, Math.round(w * 0.3 * amt), h); }
  if (has('BUILD')) { const z = age('BUILD') * h; xor(g, x, y + h - z, w, z); } if (has('DROP')) xor(g, x, y, w, h);
}
const curtain = (g, S, y0 = 0, y1 = H) => { const f = S.P['ms.filter'].v; if (f < 62.5) { const w = Math.round((64 - f) / 64 * 196); xor(g, W - w, y0, w, y1 - y0); } else if (f > 65.5) xor(g, 0, y0, Math.round((f - 64) / 63 * 196), y1 - y0); };
const patTile = (S) => S.pat[S.part] + 1, nextP = (S) => { const n = S.next.find((q) => q >= 0); return n === undefined ? -1 : n + 1; };
function bpmHead(g, S) {
  const n = nextP(S), fx = [...S.fx.held, ...S.fx.latched]; if (n > 0) { if (S.step % 4 < 3) { icon(g, 'play', 87, 31, 20); fit(g, 104, 9, 56, 44, String(n), INK, { max: 0.8 }); } if (S.rec) g.disc(214, 31, 14, INK); return; }
  if (fx.length) { fit(g, 78, 12, 154, 38, fx[fx.length - 1], INK); return; } if (S.rec) g.disc(90, 31, 12, INK); fit(g, S.rec ? 110 : 78, 9, S.rec ? 122 : 154, 44, String(Math.round(S.P.bpm.v)), INK, { al: 1, max: 0.8 });
}
// ------------------------------------------------------------------ the rooms
const flat = (S, b) => { const p = S.cur(b), L = p.m[b].len; return { a: p.b[b - 2], L }; };
// a 303 line as rooftops: height = pitch, a sloping roof = slide, a spire = accent, a gap = rest. Returns the roof height at a (fractional) step.
function roofs(g, S, y0, y1, from, n, cw, { hot = -1, bird = 0 } = {}) {
  const { a, L } = flat(S, S.part), on = a.slice(0, L).filter((s) => s.on).map((s) => s.note), lo = Math.min(...on, 60), hi = Math.max(...on, lo + 12), base = (y1 - y0) * 0.26, top = (y) => Math.round(y1 - base - (y - lo) / (hi - lo) * (y1 - y0 - base)), at = {};
  let hold = null; for (let i = Math.max(0, from - 16); i < Math.min(L, from + n); i++) {
    const s = a[i], nx = a[(i + 1) % L]; if (s.on) hold = { y: top(s.note), end: i + s.len, s }; const x = (i - from) * cw; if (!hold || i >= hold.end) { if (x >= 0) { g.rect(x, y1 - 5, cw - 2, 5, INK); at[i] = y1 - 5; } continue; }
    const last = i === hold.end - 1 || nx.on, tied = !last, y = hold.y, y2 = last && hold.s.sld && nx.on ? top(nx.note) : y, w = cw - (tied || y2 !== y || (hold.s.sld && last) ? 0 : 2); at[i] = [y, y2]; if (x + cw < 0) continue;
    const c = hot >= 0 && i !== hot && !(i > hot && hot >= 0 && a[hot].on && i < hot + a[hot].len) ? PAPER : INK; g.poly([[x, y], [x + w * 0.35, y], [x + w, y2], [x + w, y1], [x, y1]], c); if (c !== INK) { g.path([[x, y + 1], [x + w * 0.35, y + 1], [x + w, y2 + 1]], INK, 3); if (s.on) g.rect(x, y, 3, y1 - y, INK); if (last && !nx.on) g.rect(x + w - 3, y2, 3, y1 - y2, INK); }
    if (s.on && s.acc) g.poly([[x + cw * 0.1, y + 1], [x + cw * 0.42, y - Math.max(9, cw * 0.42)], [x + cw * 0.74, y + 1]], INK); if (s.on && s.rat) for (let k = 1; k < 4; k++) g.rect(x + 2, y + 4 + k * 7, cw - 6, 2, PAPER); if (s.on && s.cond) g.disc(x + cw / 2 - 1, y1 - base * 0.6, Math.max(2.4, cw * 0.09), PAPER);
  }
  if (bird) { const s = S.stepOf(S.part), t = S.count % 1; if (s < 0 || (s >= from && s < from + n)) { const i = Math.max(0, s), p = [at[i]].flat(), e = p[1] ?? p[0], sl = p.length > 1 && e !== p[0], x = (i - from) * cw + cw / 2 + (sl ? t * cw * 0.8 : 0), y = sl ? p[0] + (e - p[0]) * t : p[0] - (s < 0 ? 0 : Math.max(0, 1 - t * 2.4) * 7), k = S.part - 2; const Q = new Pen(g, clamp(x, 16, 224), y, 0.5); PERF[S.part](Q, { n: 0.35 + ui0.n[k] * 0.4, open: ui0.o[k], acc: ui0.ac[k] > 0.35 }, 1); } }
}
let ui0 = null; const here = (g, x, y) => g.poly([[x - 1, y], [x + 14, y], [x + 6.5, y + 9]], INK);        // the one sign for: here, now
function stepBars(g, S, y1, h, { vel = null } = {}) {                      // 16 hits, each over its key; height = velocity
  const p = S.cur(S.part), d = drum(S), L = p.dl[S.part][d] || p.m[S.part].len, now = S.drumStep(S.part, d);
  for (let i = 0; i < 16; i++) {
    const s = S.page * 16 + i, x = i * 15 + 1; if (s >= L) continue; const e = p.d[S.part][d][s];
    if (!e.on) g.rect(x + (i % 4 ? 4 : 0), y1 - (i % 4 ? 5 : 8), i % 4 ? 5 : 13, i % 4 ? 5 : 8, INK);
    else { const q = Math.round(10 + (e.vel / 127) * (h - 30)), ox = clamp(Math.round(e.micro / 4), -5, 5), y = y1 - q; g.rect(x + ox, y, 13, q, INK); if (p.acc[S.part][s]) g.poly([[x + ox, y - 1], [x + ox + 6.5, y - 11], [x + ox + 13, y - 1]], INK); const n = e.rat ? [0, 2, 3, 4, 6, 8, 2, 2, 3, 4, 6, 8][e.rat] : 1; for (let k = 1; k < n; k++) g.rect(x + ox, y + Math.round(k * q / n) - 1, 13, 2, PAPER); if (e.cond) g.disc(x + ox + 6.5, y + 8, 4, PAPER); if (e.lock) g.rect(x + ox + 4, y1 - 9, 5, 5, PAPER); }
    if (s === now) here(g, i * 15 + 1, y1 - h);
  }
}
function lozenges(g, S, y, m = S.part) { for (let i = 0; i < 11; i++) { const x = bx(i) - 5, on = i === S.drum[m], has = S.cur(m).d[m][i].some((s) => s.on), z = on ? 5 : 0; g.rrect(x, y - z, 11, 15 + z, 5, INK); if (!has && !on) g.rrect(x + 3, y + 3, 5, 9, 2, PAPER); if (S.dmute[m][i]) silence(g, x, y - z, 11, 15 + z); } }
const prop = (g, S, ui, x, y, s, d = drum(S), m = S.part) => PROP[DRUMS[m][d]](new Pen(g, x, y, s), ui.e[m][d]);
const ROOM = {
  live(g, S, ui) {
    head(g, S, ui, '', { tile: S.pat.every((p) => p === S.pat[0]) ? S.pat[0] + 1 : patTile(S), right: () => bpmHead(g, S) }); stage(g, S, ui, 206, 1, 0, 0.94);
    g.rect(0, 206, W, 34, INK); PARTS.forEach((n, i) => { if (i === S.part) { g.rect(i * 60 + 2, 216, 56, 24, PAPER); } text(g, i * 60 + 30, 221, n, 14, i === S.part ? INK : PAPER, { cw: 10, al: 0.5 }); }); if (S.playing) g.rect((S.step % 16) * 15, 206, 15, 6, PAPER); curtain(g, S, ui.read && ui.read.t > S.t ? 62 : 0);
  },
  write(g, S, ui) {
    if (!isD(S)) { const { L } = flat(S, S.part); head(g, S, ui, PARTS[S.part], { tile: patTile(S), pn: Math.ceil(L / 16), pc: S.page }); roofs(g, S, 122, H, S.page * 16, 16, 15, { bird: 1 }); return; }
    const L = S.cur(S.part).dl[S.part][drum(S)] || S.cur(S.part).m[S.part].len; head(g, S, ui, DNAME[dname(S)], { tile: patTile(S), pn: Math.ceil(L / 16), pc: S.page });
    prop(g, S, ui, 120, 155, 0.9); if (!S.heardD(S.part, drum(S))) silence(g, 60, 62, 120, 92); lozenges(g, S, 161); stepBars(g, S, H, 58);
  },
  keys(g, S, ui) {
    const [a, i] = pg(S, ui); if (!isD(S)) { head(g, S, ui, 'NEW LINE', { pn: a.length, pc: i }); roofs(g, S, 84, 152, 0, 16, 15); tanks(g, S, a[i]); return; }
    head(g, S, ui, DNAME[dname(S)], { tile: S.part ? '808' : '909' }); prop(g, S, ui, 120, 152, 0.84); lozenges(g, S, 161); for (let k = 0; k < 16; k++) { const h = 6 + k * 3.2; g.rect(k * 15 + 1, H - h, 13, h, INK); }
  },
  sound(g, S, ui) {
    const [a, i] = pg(S, ui); head(g, S, ui, isD(S) ? DNAME[dname(S)] : PARTS[S.part], { pn: a.length, pc: i }); if (isD(S)) drumShape(g, S, ui, 152); else portrait(g, S, ui); tanks(g, S, a[i]);
  },
  mix(g, S, ui) {
    const [a, i] = pg(S, ui); head(g, S, ui, a[i].map((k) => S.P[k.id].n)[0], { pn: a.length, pc: i }); for (let p = 0; p < 4; p++) performer(g, S, ui, p, p * 60 + 27 + (a[i][p].mid ? (a[i][p].v() - 0.5) * 34 : 0), 210, 0.98); g.rect(0, 210, W, 2, INK);
    a[i].forEach((k, p) => { const x = p * 60, h = Math.round(S.level[p] * 140); g.rect(x + 54, 210 - h, 5, h, INK); if (k.mid) { g.rect(x + 25, 62, 3, 14, INK); g.rect(Math.min(x + 26, x + 26 + (k.v() - 0.5) * 50), 65, Math.abs(k.v() - 0.5) * 50, 8, INK); } else { const z = Math.round(k.v() * 144); xor(g, x + 1, 210 - z, 51, z); } fit(g, x + 2, 218, 54, 16, k.f(), INK, { al: 0.5, max: 0.72, min: 0.4 }); });
  },
  strip(g, S, ui) {
    const [a, i] = pg(S, ui), p = `m${S.part}.`; head(g, S, ui, PARTS[S.part], { pn: a.length, pc: i });
    if (i === 0) { const b = (q, c, w, k) => (S.P[p + q].v - 64) * Math.exp(-((k - c) ** 2) / (2 * w * w)), cut = S.P[p + 'hpf'].v / 127 * 110, P = [[0, 156]]; for (let x = 0; x <= W; x += 3) { const s = x < 40 ? 1 : 0, l = s ? (S.P[p + 'lf'].v - 64) : b('lf', 40, 34, x), h = x > 200 ? S.P[p + 'hf'].v - 64 : b('hf', 200, 34, x), c = x < cut ? (cut - x) * 1.2 : 0; P.push([x, clamp(112 - (l + h + b('mf', 120, 30, x)) * 0.72 + c, 66, 154)]); } P.push([W, 156]); g.poly(P, INK); xor(g, 0, 111, W, 2); } else if (i === 1) { const c = S.P[p + 'comp'].v / 127, h = 92 - 42 * c; g.rect(0, 62, W, 92 - h, INK); const q = new Pen(g, 120, 154, 0.68, { sy: h / 98 }); PERF[S.part](q, S.part < 2 ? ui.e[S.part] : { n: 0.8, open: ui.o[S.part - 2] }, 1); } else { const s = i < 4 ? 1 : 2; g.rect(0, 70, W, 78, INK); fit(g, 10, 84, 220, 50, S.fmt(p + `i${s}`), PAPER, { al: 0.5 }); }
    tanks(g, S, a[i]);
  },
  fx(g, S, ui) {
    const [a, i] = pg(S, ui), f = ui.fx; head(g, S, ui, f > 1 && S.P['fx.' + 'cd'[f - 2]].v ? S.fmt('fx.' + 'cd'[f - 2]) : FXN[f], { pn: a.length, pc: i }); fxPicture(g, S, ui, f); tanks(g, S, a[i]);
  },
  master(g, S, ui) {
    const [a, i] = pg(S, ui); head(g, S, ui, i < 2 ? 'BUS COMP' : 'MASTER', { pn: a.length, pc: i }); const cx = 120, cy = 172, gr = ui.gr; g.clip(0, 62, W, 94); g.disc(cx, cy, 108, INK); g.disc(cx, cy, 100, PAPER);
    for (let k = 0; k <= 10; k++) { const t = (-0.17 + k * 0.034) * 6.2832, r = k % 5 ? 84 : 74; g.line(cx + Math.sin(t) * 98, cy - Math.cos(t) * 98, cx + Math.sin(t) * r, cy - Math.cos(t) * r, INK, k % 5 ? 4 : 8); } const t = (0.17 - gr * 0.34) * 6.2832, n = [Math.cos(t), Math.sin(t)]; g.poly([[cx + Math.sin(t) * 96, cy - Math.cos(t) * 96], [cx + n[0] * 9, cy + n[1] * 9], [cx - n[0] * 9, cy - n[1] * 9]], INK); g.disc(cx, cy, 30, INK); g.noclip(); tanks(g, S, a[i]);
  },
  spec(g, S, ui) {
    head(g, S, ui, '', { tile: patTile(S), right: () => { for (let i = 0; i < 4; i++) { partIcon(g, i, 92 + i * 42 + (i === 3 ? 4 : 0), 32, 36); if (!S.heard(i)) silence(g, 73 + i * 42, 10, 42, 44); } } });
    const y = (v) => Math.round(H - v * 172), P = [[0, H]]; for (let i = 0; i < 120; i++) P.push([i * 2 + 1, y(S.spec[i])]); P.push([W, H]); g.poly(P, INK); if (S.playing) { const q = []; for (let i = 0; i < 120; i += 2) q.push([i * 2 + 1, y(S.specMax[i]) - 5]); g.path(q, INK, 2); }
    for (const [f, n] of [[100, '100'], [1000, '1K'], [10000, '10K']]) { const x = Math.log10(f / 20) / 3 * W; g.rect(x, H - 6, 3, 6, PAPER); const w = text(g, 0, 0, n, 14, null, { cw: 10 }); g.rect(x - w / 2 - 4, H - 28, w + 8, 20, INK); text(g, x + 1, H - 25, n, 14, PAPER, { cw: 10, al: 0.5 }); } curtain(g, S, 62);
  },
  song(g, S, ui) {
    const pc = Math.floor(ui.bar / 16) * 16, b = S.song[ui.bar]; head(g, S, ui, '', { right: () => { fit(g, 10, 10, 170, 42, 'BAR ' + (ui.bar + 1) + (b.rep > 1 ? ' x' + b.rep : '')); partIcon(g, S.part, 212, 31, 42); } });
    for (let r = 0; r < 4; r++) { const y = 76 + r * 41; for (let k = 0; k < 16; k++) { const n = pc + k, q = S.song[n], x = k * 15; if (!q) { g.rect(x + 5, y + 17, 4, 4, INK); continue; } const same = (m) => S.song[m] && m < pc + 16 && m >= pc && S.song[m].p[r] === q.p[r] && S.song[m].mute[r] === q.mute[r]; if (!same(n - 1)) { let e = n; while (same(e + 1)) e++; const w = (e - n + 1) * 15 - 2; g.rect(x, y, w, 38, INK); if (q.mute[r]) silence(g, x, y, w, 38); else { const t = String(q.p[r] + 1); if (w > 24) text(g, x + w / 2, y + 7, t, 24, PAPER, { al: 0.5, cw: 16 }); else if (t.length < 2) text(g, x + w / 2 + 0.5, y + 10, t, 18, PAPER, { cw: 9, al: 0.5 }); else stack(g, x + 7, y + 5, t, PAPER); } } } }
    const x = (ui.bar - pc) * 15; g.poly([[x, 63], [x + 13, 63], [x + 6.5, 73]], INK); xor(g, x, 76 + S.part * 41, 13, 38); if (S.songMode && S.songPos >= pc) { g.rect((S.songPos - pc) * 15, 73, 13, 3, INK); }
  },
  set(g, S, ui) {
    const i = ui.set, n = SETTINGS.length; g.rect(0, 62, W, 116, INK); fit(g, 10, 74, 220, 26, SETTINGS[i][0], PAPER); fit(g, 10, 112, 220, 54, setVal(S, i), PAPER, {}); if (i) fit(g, 10, 36, 210, 16, SETTINGS[i - 1][0]); if (i > 1) fit(g, 10, 10, 210, 16, SETTINGS[i - 2][0]); if (i < n - 1) fit(g, 10, 190, 210, 16, SETTINGS[i + 1][0]); if (i < n - 2) fit(g, 10, 216, 210, 16, SETTINGS[i + 2][0]);
    const h = 232 / n; for (let k = 0; k < n; k++) g.rect(232, 4 + k * h, k === i ? 8 : 4, h - 2, k * h + 4 > 58 && k * h < 172 ? PAPER : INK);
  },
};
function drumShape(g, S, ui, y) {                                          // the prop grows as it is tuned down; behind it the shape of the sound: attack, decay, dirt
  const p = `d${S.part}.${drum(S)}.`, q = (k, d = 0) => (S.P[p + k] ? S.P[p + k].v / 127 : d), big = 0.92 - 0.34 * q('tune'); prop(g, S, ui, 58, y, big);
  const L = 24 + 106 * q('decay'), at = 14 * (1 - q('attack')), dirt = Math.max(q('drive'), q('snappy') * 0.5), P = [[108, y]]; for (let i = 0; i <= 32; i++) { const t = i / 32, x = 108 + at + t * L, e = 82 * Math.exp(-t * 2.6) * (1 - t * 0.35); P.push([x, y - Math.max(3, e - (i & 1 ? dirt * e * 0.7 : 0))]); } P.push([108 + at + L, y]); g.poly(P, INK); g.rect(108, y - 3, 126, 3, INK);
}
function portrait(g, S, ui) {                                              // the bird calls: beak = cutoff, its call = waveform, resonance (height), decay (length), drive (thickness); crest = accent
  const q = (k) => S.norm(`b${S.part}.${k}`), two = S.part === 3, z = S.part - 2, open = clamp(0.08 + q('cutoff') * 0.8 + ui.o[z] * 0.12, 0, 1); g.clip(0, 62, W, 94); const p = new Pen(g, 56, 114, 3.5);
  p.limb([[-5, 4], [-8, 14], [-7, 26]], 13); const c = 3 + q('accent') * 8; for (const r of [-0.95, -0.55, -0.15]) p.sub(-2, -5, r).poly([[-4, 0], [4, 0], [0, -4 - c]]); beakHead(p, 0, 0, open, two, 1);
  const x0 = 160, n = 1 + Math.round(q('decay') * 4), A = 8 + q('reso') * 30, sq = q('wave') > 0.5, w = 4 + Math.round(q('drive') * 5), P = [[x0, 112]]; for (let i = 0; i < n; i++) { const a = A * (1 - i / n * (0.3 + 0.6 * q('env'))), x = x0 + 2 + i * 14; if (sq) P.push([x, 112 - a], [x + 7, 112 - a], [x + 7, 112 + a], [x + 14, 112 + a]); else P.push([x, 112 + a], [x + 13, 112 - a], [x + 14, 112 + a]); } if (sq) for (let i = 1; i < P.length; i++) g.rect(Math.min(P[i - 1][0], P[i][0]) - w / 2, Math.min(P[i - 1][1], P[i][1]) - w / 2, Math.abs(P[i][0] - P[i - 1][0]) + w, Math.abs(P[i][1] - P[i - 1][1]) + w, INK); else g.path(P, INK, w); g.noclip();
}
function fxPicture(g, S, ui, f) {
  g.clip(0, 62, W, 94); const q = (k) => S.norm(k);
  const row = ['rev', 'dly'][f], who = row ? [0, 1, 2, 3].reduce((a, b) => (S.P[`m${b}.${row}`].v > S.P[`m${a}.${row}`].v ? b : a), 0) : 0, e = who < 2 ? ui.e[who] : { n: ui.n[who - 2], open: ui.o[who - 2], acc: 0 }, on = S.heard(who);
  if (f === 0) { const n = 2 + Math.round(q('fx.rdec') * 5), R = 92 + ui.hot * 2, d = (R - 42) / (n * 2 - 1); for (let i = 0; i < n; i++) { g.disc(120, 156, R - 2 * i * d, INK); g.disc(120, 156, R - (2 * i + 1) * d, PAPER); } PERF[who](new Pen(g, 120, 156, 0.33), e, on); }     // more arches: a longer hall
  else if (f === 1) { const fb = q('fx.dfb'), gap = 26 + q('fx.dtime') * 60; let x = 36, s = 0.68; for (let i = 0; i < 9 && s > 0.12 && x < 250; i++) { PERF[who](new Pen(g, x, 154, s), e, on); x += gap * (0.45 + s * 0.8); s *= 0.42 + fb * 0.52; } g.rect(0, 154, W, 2, INK); }
  else { const v = S.P['fx.' + 'cd'[f - 2]].v, n = SLOT[v]; if (!v) { g.rect(20, 74, 200, 70, INK); g.rect(26, 80, 188, 58, PAPER); } else n(g, 1 + ui.hot * 0.12); } g.noclip();
}
const SLOT = [null, (g, a) => { g.rect(28, 76, 184, 66, INK); for (const x of [40, 192]) { g.rect(x, 62, 6, 18, INK); } for (let i = 4; i; i--) g.disc(120, 109, i * 7 * a, i & 1 ? INK : PAPER); }, (g) => { for (let i = 0; i < 8; i++) { const s = 1 - i * 0.09; g.disc(24 + i * 27, 124 - i * 0, 13 * s, INK); g.rect(18 + i * 27, 84 + i * 3, 11, 30, INK); } }, (g) => { for (let i = 0; i < 5; i++) { const r = 36 - i * 7; g.disc(44 + i * 42, 112, r, INK); } }, (g) => { for (const x of [70, 170]) { g.disc(x, 104, 38, INK); g.disc(x, 104, 10, PAPER); for (let k = 0; k < 3; k++) g.disc(x + 22 * Math.cos(k * 2.1), 104 + 22 * Math.sin(k * 2.1), 7, PAPER); } g.rect(32, 146, 176, 6, INK); }, (g, a) => { const p = []; for (let i = 0; i <= 18; i++) p.push([18 + i * 11.4, 108 + (i & 1 ? 1 : -1) * 30 * a]); g.path(p, INK, 7); }, (g) => { for (let i = 0; i < 6; i++) { g.rect(14 + i * 38, 92, 20, 64, INK); g.poly([[10 + i * 38, 92], [24 + i * 38, 70], [38 + i * 38, 92]], INK); } }, (g) => { g.poly([[20, 154], [20, 70], [140, 92], [140, 154]], INK); g.rect(152, 70, 10, 84, INK); }, (g) => { g.rrect(24, 80, 192, 66, 10, INK); g.rect(40, 94, 160, 12, PAPER); g.disc(66, 124, 10, PAPER); g.disc(174, 124, 10, PAPER); }];

// ------------------------------------------------------------------ what a held button shows: let go and it is gone
const LIVEN = ['', '', '', '', 'FILL', 'SCENE A', 'RELOAD', 'SCENE B', 'TAP', 'ON THE BAR', 'RECORD MOVES'];
const LIVEW = ['', '', '', '', 'FILL', 'A', 'LOAD', 'B', 'TAP', 'BAR', 'REC'];
// black keys 5-11 on the stage, as words straight above their keys, in two tiers; on = lit
function liveWords(g, S, y, z) { const on = [0, 0, 0, 0, S.fill, S.P.xf.v < 20, 0, S.P.xf.v > 107, 0, S.quant, S.perfRec]; for (let i = 4; i < 11; i++) { const w = LIVEW[i], x = Math.min(bx(i), 223), h = 14, q = text(g, 0, 0, w, h, null, { cw: 8 }), Y = y + (i & 1) * z + (z - h >> 1); if (on[i]) g.rect(x - q / 2 - 3, Y - 3, q + 6, h + 6, INK); text(g, x, Y, w, h, on[i] ? PAPER : INK, { cw: 8, al: 0.5 }); } }
const TOOL = ['slide', 'accent', 'tie', 'octdn', 'octup', 'dn', 'up', 'rest'], TOOLN = ['SLIDE', 'ACCENT', 'TIE', 'OCTAVE -', 'OCTAVE +', 'NOTE -', 'NOTE +', 'REST'], KEEP = ['undo', 'redo', 'clear', '', '', 'A', '', 'B'], MAP = ['fx', 'mute', 'hills', 'mix', 'beak', 'what', 'man', 'save', 'egg', 'boot', 'play', 'rec'];
const NAMES = { FX: 'EFFECTS', SEL: 'NEXT PART', ENV: 'SPECTRUM', LFO: 'MIXER', EDIT: 'SOUND', GLO: 'SETTINGS', HOME: 'STAGE', SAVE: 'SAVE', ARP: 'NEW LINE', SEQ: 'STEPS', 'OCT-': 'PAGE BACK', 'OCT+': 'PAGE ON' };
const lights16 = (n) => Array(n).fill(0);
function pills(g, y, h, fn) { for (let i = 0; i < 16; i++) { const c = fn(i); if (!c) continue; const x = i * 15 + 1; if (c.ring) { g.rrect(x, y, 13, h, 6, INK); g.rrect(x + 3, y + 3, 7, h - 6, 3, PAPER); } if (c.ink) g.rrect(x, y - (c.up ? 8 : 0), 13, h + (c.up ? 8 : 0), 6, INK); if (c.s) stack(g, x + 6.5, y + Math.round((h - 15 * c.s.length) / 2) + 1, c.s, c.ink ? PAPER : INK); if (c.off) silence(g, x, y, 13, h); if (c.up && !c.no) g.poly([[x, y - 22], [x + 13, y - 22], [x + 6.5, y - 11]], INK); } }
const LAYER = {
  HOME(g, S, ui) {
    head(g, S, ui, S.chain ? `${S.chain[0] + 1} > ${S.chain[1] + 1}` : 'PATTERN'); for (let i = 0; i < 4; i++) { const x = i * 60; partIcon(g, i, x + 17, 85, 28); fit(g, x + 34, 71, 21, 28, String((S.next[i] >= 0 ? S.next[i] : S.pat[i]) + 1), INK, { al: 0.5, max: 0.8, min: 0.4 }); if (i === S.part) xor(g, x + 1, 64, 58, 42); }
    g.rect(0, 109, W, 3, INK); text(g, 40, 118, 'PART', 14, INK, { cw: 8, al: 0.5 }); liveWords(g, S, 114, 22);
    pills(g, 184, 54, (i) => { const n = ui.bank * 16 + i, cur = S.pat[S.part] === n; return { s: String(n + 1), ink: cur || !S.empty(n), up: cur || (S.next[S.part] === n && S.step % 2) }; });
  },
  FX(g, S, ui) {
    const f = [...S.fx.held, ...S.fx.latched], on = (n) => S.fx.held.has(n) || S.fx.latched.has(n), r = ui.read, t = ui.say && ui.say.t > S.t ? ui.say.s : f[f.length - 1] || 'HOLD A KEY';
    if (r && r.t > S.t) { fit(g, 8, 11, 96, 18, r.k.n, INK, { min: 0.42 }); fit(g, 112, 5, 120, 30, r.k.f(), INK, { al: 1, max: 0.8 }); g.rect(0, 37, W, 3, INK); sheet(g, 0, 0, W, 40, clamp(r.k.v(), 0, 1)); } else fit(g, 8, 5, 224, 32, t, INK, { max: 0.8 });
    g.clip(0, 42, W, 198); stage(g, S, ui, 103, 0.4, 100); g.rect(98, 103, 100, 3, INK); g.noclip(); tabs(g, 46, [['SWING', 0, 58]]);
    FXO.forEach((n, i) => { const x = 15 + i * 29; if (on(n)) g.disc(x, 83, 13, INK); icon(g, n, x, 83, on(n) ? 17 : 22, on(n) ? PAPER : INK, on(n) ? INK : PAPER); });
    tabs(g, 109, FAMB); keyRow(g, 'b', 130, (i) => ({ k: FXB[i], on: on(FXB[i]) }), 22); tabs(g, 175, FAMW); keyRow(g, 'w', 196, (i) => ({ k: FXW[i], on: on(FXW[i]) }), 22);
  },
  SEL(g, S, ui) {
    const m = ui.dm; head(g, S, ui, 'MUTE', { tile: PARTS[m] }); keyRow(g, 'b', 66, (i) => ({ prop: DRUMS[m][i], off: S.dmute[m][i] }), 38); g.rect(0, 146, W, 4, INK); text(g, 120, 156, 'SOLO', 16, INK, { al: 0.5 });
    pills(g, 184, 54, (i) => { const p = [0, 4, 7, 11].indexOf(i), d = BLACK_X.indexOf(i); return p >= 0 ? { s: ['909', '808', '3A', '3B'][p], ink: 1, up: S.solo[p], no: 1 } : i === 14 ? { s: 'X' } : { ink: S.dsolo[m][d], ring: !S.dsolo[m][d], up: S.dsolo[m][d], no: 1 }; });
  },
  ENV(g, S, ui) { head(g, S, ui, 'ACCENT', { tile: patTile(S) }); for (let i = 0; i < 16; i++) { const s = S.page * 16 + i, p = S.cur(S.part), a = isD(S) ? p.acc[S.part][s] : p.b[S.part - 2][s].acc, x = i * 15 + 7.5, now = S.stepOf(S.part) === s; if (a) g.poly([[x - 7, H], [x, 84], [x + 7, H]], INK); else g.poly([[x - 6, H], [x, H - 16], [x + 6, H]], INK); if (now) here(g, i * 15 + 1, 68); } },
  SEQ(g, S, ui) { const [a, i] = pg(S, ui), L = S.cur(S.part).m[S.part].len; head(g, S, ui, 'LENGTH ' + L, { pn: a.length, pc: i }); for (let r = 0; r < 4; r++) for (let k = 0; k < 16; k++) { const s = r * 16 + k, x = k * 15 + 1; if (s < L) g.rect(x, 68 + r * 21, 13, 17, INK); else g.rect(x + 5, 75 + r * 21, 3, 3, INK); } tanks(g, S, a[i]); },
  LFO(g, S, ui) { const [a, i] = pg(S, ui); head(g, S, ui, isD(S) ? DNAME[dname(S)] : PARTS[S.part]); if (isD(S)) { prop(g, S, ui, 120, 130, 0.66); lozenges(g, S, 139); } else performer(g, S, ui, S.part, 120, 152, 0.66); tanks(g, S, a[i], 166); },
  SAVE(g, S, ui) { head(g, S, ui, 'COPY TO', { tile: patTile(S) }); keyRow(g, 'b', 68, (i) => (KEEP[i] ? { k: KEEP[i] } : null), 42); pills(g, 184, 54, (i) => { const n = ui.bank * 16 + i; return { s: String(n + 1), ink: !S.empty(n), up: n === S.pat[S.part] }; }); },
  ARP(g, S, ui) { head(g, S, ui, isD(S) ? 'PLAY KEYS' : PARTS[S.part]); if (isD(S)) { stage(g, S, ui, 230, 1); return; } keyRow(g, 'b', 66, (i) => (i < 2 ? { k: ['egg', 'SHUFFLE'][i], on: S.held.b.has(i) } : null), 38); text(g, 88, 76, 'NEW', 20); text(g, 88, 114, 'CHANGE', 20); roofs(g, S, 164, H, 0, 16, 15); },
  EDIT(g, S, ui) { head(g, S, ui, 'START VALUE'); const [a, i] = pg(S, ui); icon(g, 'undo', 120, 108, 76); tanks(g, S, a[i]); },
  GLO(g, S, ui) {
    head(g, S, ui, 'PRESS ONE'); MAP.forEach((k, i) => { const x = (i % 6) * 40 + 20, y = 84 + ((i / 6) | 0) * 40, here = HERE[ui.scr] === BUTTONS[i + 2], q = here ? [PAPER, INK] : [INK, PAPER]; if (here) g.rrect(x - 19, y - 18, 38, 36, 9, INK); if (k === 'man') partIcon(g, 0, x, y, 30, ...q); else if (k === 'boot') PROP.BD(new Pen(g, x - 2, y + 14, 0.3, { ink: q[0], paper: q[1] }), 1); else if (k === 'beak') partIcon(g, 2, x, y, 28, ...q); else icon(g, k, x, y, 27, ...q); }); g.rect(0, 144, W, 3, INK);
    const w = ui.scr === 'write' || ui.scr === 'sound' || ui.scr === 'keys', dr = w && isD(S); keyRow(g, 'b', 149, (i) => (dr ? { prop: DRUMS[S.part][i], on: i === drum(S) } : ui.scr === 'write' ? (TOOL[i] ? { k: TOOL[i] } : null) : i < 4 ? { part: i } : null), 31); if (!w && ui.scr !== 'song' && ui.scr !== 'set') liveWords(g, S, 149, 31); g.rect(0, 213, W, 27, INK); fit(g, 8, 218, 224, 17, ui.scr === 'keys' ? 'NOTES' : w ? 'STEPS' : ui.scr === 'song' ? 'BARS' : 'PATTERNS', PAPER, { al: 0.5 });
  },
};
const HERE = { live: 'HOME', song: 'HOME', write: 'SEQ', sound: 'EDIT', mix: 'LFO', strip: 'LFO', fx: 'FX', master: 'ENV', spec: 'ENV', set: 'GLO', keys: 'ARP' };
function stepRoom(g, S, ui) {                                              // one step under a magnifying glass
  const s = ui.step, [a, i] = pg(S, ui); if (!isD(S)) { const e = S.stepAt(S.part, 0, s); head(g, S, ui, e.on ? noteName(e.note) : 'REST', { tile: s + 1, pn: a.length, pc: i }); g.clip(0, 62, W, 94); roofs(g, S, 92, 156, clamp(s - 1, 0, 60), 4, 60, { hot: s }); g.noclip(); tanks(g, S, a[i]); return; }
  const e = S.stepAt(S.part, drum(S), s), n = e.rat ? [0, 2, 3, 4, 6, 8, 2, 2, 3, 4, 6, 8][e.rat] : 1; head(g, S, ui, DNAME[dname(S)], { tile: s + 1, pn: a.length, pc: i }); const z = (0.35 + 0.53 * e.vel / 127) * (n > 1 ? Math.min(1, 3 / n) : 1), cx = 120 + e.micro * 2.4; g.rect(118, 64, 4, 90, INK); g.rect(0, 152, W, 4, INK);
  for (let k = 0; k < n; k++) { const x = cx + (n > 1 ? (k - (n - 1) / 2) * Math.min(100, 230 / n) : 0); if (!e.micro && k === (n - 1) / 2) clr(g, x - 52 * z, 62, 104 * z, 90); PROP[dname(S)](new Pen(g, x, 152, z), n > 1 ? 0 : ui.e[S.part][drum(S)]); } if (!e.on) silence(g, 0, 62, W, 90); tanks(g, S, a[i]);
}
function question(g, ui) { fit(g, 10, 12, 220, 40, ui.ask.q, INK, { al: 0.5 }); g.rect(0, 62, 120, 178, INK); fit(g, 14, 122, 92, 60, 'NO', PAPER, { al: 0.5, max: 0.56, min: 0.4 }); fit(g, 128, 122, 102, 60, 'YES', INK, { al: 0.5, min: 0.4 }); g.rect(120, 62, 120, 4, INK); g.rect(236, 62, 4, 178, INK); g.rect(120, 236, 120, 4, INK); }

// ------------------------------------------------------------------ hands
const go = (ui, s) => { ui.scr = s; ui.read = null; ui.say = null; };
const hitNow = (S, ui, m, d, v = 1) => { ui.e[m][d] = v; };
const pressed = (S, ui, n, down) => { if (down) { if (S.fx.latched.has(n)) S.fx.latched.delete(n); else { S.fx.held.add(n); ui.ft[n] = S.t; } } else S.fx.held.delete(n); };
function mutePart(S, ui, i) { if (S.quant && S.playing) { ui.qm[i] ^= 1; say(S, ui, 'ON THE BAR'); } else S.mute[i] ^= 1; }
function liveKey(S, ui, i, down) {
  if (i < 4) { if (down) mutePart(S, ui, i); return; } if (i === 4) { S.fill = down ? 1 : 0; if (down) say(S, ui, 'FILL', 1e9); else ui.say = null; return; } if (!down) return;
  if (i === 5 || i === 7) { ui.xf = i === 5 ? 0 : 127; } else if (i === 6) { S.pats[S.pat[S.part]] = structuredClone(ui.saved[S.pat[S.part]]); } else if (i === 8) { S.tap(); say(S, ui, String(Math.round(S.P.bpm.v))); return; } else if (i === 9) { S.quant ^= 1; say(S, ui, S.quant ? 'ON THE BAR' : 'AT ONCE'); return; } else { S.perfRec ^= 1; say(S, ui, S.perfRec ? 'RECORDING' : 'MOVES KEPT'); return; } say(S, ui, LIVEN[i]);
}
function tool(S, ui, t, s) {
  const e = S.stepAt(S.part, 0, s), n = (d) => { e.note = clamp(e.note + d, 12, 60); e.on = 1; }; if (t === 0) S.slide(S.part, s); else if (t === 1) S.accent(S.part, s); else if (t === 2) e.len = e.len > 7 ? 1 : e.len + 1; else if (t === 3) n(-12); else if (t === 4) n(12); else if (t === 5) n(-1); else if (t === 6) n(1); else if (t === 7) e.on ^= 1; S.touch(); say(S, ui, t > 2 && t < 7 ? noteName(e.note) : TOOLN[t] + (t === 0 ? (e.sld ? '' : ' OFF') : t === 1 ? (e.acc ? '' : ' OFF') : t === 2 ? ' ' + e.len : ''));
}
const WN = [5, 7, 9, 11, 12, 14, 16, 17, 19, 21, 23, 24, 26, 28, 29, 31], BN = [6, 8, 10, 13, 15, 18, 20, 22, 25, 27, 30];     // the keys as a piano: the first white is F
function pianoKey(S, ui, kind, i) {
  if (isD(S)) { const m = S.part, d = kind === 'b' ? i : S.drum[m], v = kind === 'b' ? 100 : 7 + i * 8; S.drum[m] = d; hitNow(S, ui, m, d, 0.4 + v / 210); if (S.rec && S.playing) Object.assign(S.cur(m).d[m][d][S.drumStep(m, d)], { on: 1, vel: v }); return; }
  const n = clamp((kind === 'w' ? WN : BN)[i] + 12 * (1 + ui.oct), 12, 60), b = S.part - 2; ui.nt[b] = clamp((n - 22) / 28, 0, 1); ui.o[b] = 1; if (S.rec && S.playing) Object.assign(S.cur(S.part).b[b][S.stepOf(S.part)], { on: 1, note: n }); say(S, ui, noteName(n));
}
const ACT = { 'SAVE PROJECT': (S, ui) => { S.save(); ui.saved = structuredClone(S.pats); say(S, ui, 'SAVED'); }, 'CLEAR PATTERN': (S, ui) => { ui.ask = { q: 'CLEAR IT?', yes: () => { S.clearPart(S.part); say(S, ui, 'CLEARED'); } }; }, 'FACTORY RESET': (S, ui) => { ui.ask = { q: 'RESET ALL?', yes: () => { Object.keys(S.P).forEach((k) => S.reset(k)); say(S, ui, 'RESET'); } }; }, PERFORMANCE: (S, ui) => say(S, ui, 'ALL WELL'), ABOUT: (S, ui) => say(S, ui, 'REBORN-1') };
const TAP = {
  HOME: (S, ui) => go(ui, ui.scr === 'live' ? 'song' : 'live'), SEQ: (S, ui) => go(ui, 'write'), EDIT: (S, ui) => go(ui, 'sound'), LFO: (S, ui) => go(ui, ui.scr === 'mix' ? 'strip' : 'mix'), FX: (S, ui) => go(ui, 'fx'), ENV: (S, ui) => go(ui, ui.scr === 'spec' ? 'master' : 'spec'), GLO: (S, ui) => go(ui, 'set'),
  ARP: (S, ui) => { if (ui.scr === 'keys' && !isD(S)) { S.generate(S.part); say(S, ui, 'NEW LINE'); } else go(ui, 'keys'); }, SEL: (S, ui) => { S.part = (S.part + 1) % 4; S.page = 0; say(S, ui, PARTS[S.part], 600); }, SAVE: (S, ui) => ACT['SAVE PROJECT'](S, ui),
};
const steps = (ui) => ui.scr === 'write' || ui.scr === 'sound';
function key(kind, i, down, S, ui) {
  if (ui.ask) { if (down) { const y = kind === 'w' ? i > 7 : i > 4, a = ui.ask; ui.ask = null; if (y) a.yes(); } return; }
  const L = ui.hb; if (L && down) ui.used = 1;
  if (L === 'FX') { pressed(S, ui, (kind === 'w' ? FXW : FXB)[i], down); return; } if (!down) for (const n of [(kind === 'w' ? FXW : FXB)[i]]) S.fx.held.delete(n);
  if (L && down) {
    if (L === 'HOME') { if (kind === 'b') { if (i < 4) S.part = i; else liveKey(S, ui, i, true); } else { const n = ui.bank * 16 + i, o = [...S.held.w].filter((k) => k !== i); if (o.length) { const m = ui.bank * 16 + o[0]; S.queue(Math.min(m, n)); S.chain = [Math.min(m, n), Math.max(m, n)]; } else S.queue(n, S.part); } }
    if (L === 'SEL') { const m = ui.dm; if (kind === 'b') S.dmute[m][i] ^= 1; else { const p = [0, 4, 7, 11].indexOf(i), d = BLACK_X.indexOf(i); if (p >= 0) S.solo[p] ^= 1; else if (i === 14) { S.solo.fill(0); S.mute.fill(0); S.dmute.forEach((r) => r.fill(0)); S.dsolo.forEach((r) => r.fill(0)); } else S.dsolo[m][d] ^= 1; } }
    if (L === 'ENV' && kind === 'w') S.accent(S.part, S.page * 16 + i); if (L === 'SEQ') { if (kind === 'w') { S.cur(S.part).m[S.part].len = S.page * 16 + i + 1; S.touch(); } else if (isD(S)) { S.drum[S.part] = i; ui.pg.SEQ = 1; } } if (['LFO', 'EDIT'].includes(L) && kind === 'b') { if (isD(S)) S.drum[S.part] = i; else if (i < 4) S.part = i; }
    if (L === 'SAVE') { if (kind === 'w') { S.copyPat(S.pat[S.part], ui.bank * 16 + i); say(S, ui, 'COPIED'); } else if (i === 0) { S.undo(); say(S, ui, 'UNDO'); } else if (i === 1) { S.redo(); say(S, ui, 'REDO'); } else if (i === 2) { S.clearPart(S.part); say(S, ui, 'CLEARED'); } else if (i === 5 || i === 7) { ui.sc[(i - 5) / 2] = Object.fromEntries(Object.entries(S.P).map(([k, p]) => [k, p.v])); say(S, ui, 'KEPT ' + 'AB'[(i - 5) / 2]); } }
    if (L === 'ARP' && !isD(S) && kind === 'b' && i < 2) { i ? S.mutate(S.part) : S.generate(S.part); say(S, ui, i ? 'CHANGED' : 'NEW LINE'); } if (L === 'GLO') say(S, ui, kind === 'w' ? (steps(ui) ? 'STEP ' : 'PATTERN ') + (i + 1) : steps(ui) && isD(S) ? DNAME[DRUMS[S.part][i]] : ui.scr === 'write' ? TOOLN[i] || 'FREE' : i < 4 ? 'MUTE ' + PARTS[i] : LIVEN[i], 1500); return;
  }
  if (kind === 'b' && i === 4 && !down && S.fill) { liveKey(S, ui, 4, false); return; }
  if (L) return;
  if (ui.scr === 'keys') { if (down) pianoKey(S, ui, kind, i); return; }
  if (steps(ui)) {
    if (kind === 'b') { if (isD(S)) { if (down) { S.drum[S.part] = i; if (!S.playing) hitNow(S, ui, S.part, i); } } else if (ui.scr === 'sound') { if (down && i < 4) S.part = i; } else if (down && ui.hs >= 0) { ui.hu = 1; tool(S, ui, i, ui.hs); } return; }
    const s = S.page * 16 + i, t = !isD(S) && ui.scr === 'write' ? [...S.held.b][0] : undefined; if (down) { if (t !== undefined) { tool(S, ui, t, s); return; } const e = S.stepAt(S.part, isD(S) ? drum(S) : 0, s); ui.hs = s; ui.ht = S.t; ui.hu = !e.on; if (!e.on) { S.toggleStep(S.part, isD(S) ? drum(S) : 0, s); if (!S.playing && isD(S)) hitNow(S, ui, S.part, drum(S)); } }
    else if (ui.hs === s) { if (!ui.hu && S.t - ui.ht < 400) S.toggleStep(S.part, isD(S) ? drum(S) : 0, s); ui.hs = ui.step = -1; ui.read = null; } return;
  }
  if (ui.scr === 'song') { if (!down) return; const b = S.song[ui.bar]; if (kind === 'w') { ui.bar = Math.min(S.song.length - 1, Math.floor(ui.bar / 16) * 16 + i); S.songPos = ui.bar; } else if (i < 4) { S.part = i; b.mute[i] ^= 1; S.touch(); } else if (i === 5) S.song.splice(ui.bar, 0, structuredClone(b)); else if (i === 6 && S.song.length > 1) { S.song.splice(ui.bar, 1); ui.bar = Math.min(ui.bar, S.song.length - 1); } else if (i === 10) { S.songMode ^= 1; if (S.songMode) { S.songPos = ui.bar; S.pat = [...b.p]; } say(S, ui, S.songMode ? 'SONG PLAYS' : 'LOOP PLAYS'); } return; }
  if (ui.scr === 'set') { if (down) { const f = ACT[SETTINGS[ui.set][0]]; if (f) f(S, ui); } return; }
  if (kind === 'b') { if (ui.scr === 'fx' && i < 4) { if (down) ui.fx = i; } else if (ui.scr === 'strip' && i < 4) { if (down) S.part = i; } else liveKey(S, ui, i, down); return; }
  if (!down) return; if (ui.scr === 'fx' && ui.fx === 1 && i < RATES.length) { S.P['fx.dtime'].v = i; ui.read = { k: K(S, 'fx.dtime'), t: S.t + 1100 }; return; } S.queue(ui.bank * 16 + i);
}
function btn(n, down, S, ui) {
  if (ui.ask) { return; } if (ui.hb === 'GLO' && n !== 'GLO') { if (down) { ui.used = 1; say(S, ui, n === 'PLAY' ? 'PLAY STOP' : n === 'REC' ? 'RECORD' : NAMES[n], 1500); } return; }
  if (n === 'PLAY') { if (down) S.play(); return; } if (n === 'REC') { if (down) { if (ui.hb === 'FX') { S.fx.latched.clear(); S.fx.held.clear(); ui.used = 1; } else { S.rec = !S.rec; say(S, ui, S.rec ? 'RECORDING' : 'REC OFF'); } } return; }
  if (n === 'OCT-' || n === 'OCT+') { const d = n === 'OCT+' ? 1 : -1; if (ui.hb === 'FX') { ui.used = 1; pressed(S, ui, FXO[d > 0 ? 1 : 0], down); return; } S.fx.held.delete(FXO[d > 0 ? 1 : 0]); if (!down) return; if (ui.scr === 'song') { ui.bar = clamp(ui.bar + 16 * d, 0, S.song.length - 1); return; } if (ui.hb) ui.used = 1; if (steps(ui) && !['HOME', 'SAVE'].includes(ui.hb)) { S.page = clamp(S.page + d, 0, 3); say(S, ui, `${S.page * 16 + 1}-${S.page * 16 + 16}`); } else if (ui.scr === 'keys') { ui.oct = clamp(ui.oct + d, -1, 2); say(S, ui, 'OCTAVE ' + (ui.oct + 2)); } else { ui.bank = d > 0 ? 1 : 0; if (!ui.hb) say(S, ui, ui.bank ? '17-32' : '1-16'); } return; }
  if (down) { ui.hb = n; ui.hbT = S.t; ui.used = 0; ui.read = ui.say = null; if (n === 'SEL') ui.dm = isD(S) ? S.part : ui.dm; return; }
  if (ui.hb !== n) return; if (n === 'FX') { for (const k of S.fx.held) S.fx.latched.add(k); S.fx.held.clear(); } ui.hb = null; ui.read = null; if (!ui.used && S.t - ui.hbT < 450) TAP[n](S, ui); else ui.say = null;
}
function turn(enc, d, S, ui) {
  if (ui.ask) return; if (ui.hb) ui.used = 1; const fast = ui.lk === enc && S.t - ui.lt < 60; ui.lk = enc; ui.lt = S.t; if (ui.hs >= 0) { ui.hu = 1; ui.step = ui.hs; }
  if (enc === 'SELECT') { if (ui.scr === 'set') { ui.set = clamp(ui.set + d, 0, SETTINGS.length - 1); return; } if (ui.hb === 'FX') { S.fx.target = clamp(S.fx.target + d, -1, 3); say(S, ui, S.fx.target < 0 ? 'ALL' : PARTS[S.fx.target]); return; } if (ui.hb === 'SEL') { ui.dm = d > 0 ? 1 : 0; return; } if (ui.step >= 0) return; S.part = clamp(S.part + d, 0, 3); S.page = 0; if (ui.scr !== 'live') say(S, ui, PARTS[S.part], 600); return; }
  if (enc === 'PRESETS') { const n = clamp((S.next[S.part] >= 0 ? S.next[S.part] : S.pat[S.part]) + d, 0, 31); S.queue(n); ui.bank = n >> 4; return; } const [a, i, w] = pg(S, ui); if (enc === 'ALGO') { ui.pg[w] = clamp(i + d, 0, a.length - 1); ui.read = null; return; }
  const k = a[i][+enc[1] - 1]; if (!k) return; if (ui.hb === 'EDIT') { k.reset?.(); } else k.t(d, fast); if (S.rec && k.id) S.motion[k.id] = 1; if (k.id === 'xf') { ui.xf = null; blend(S, ui); } if (!k.quiet) { ui.read = { k, t: S.t + 1100 }; ui.say = null; }
}
const blend = (S, ui) => { const [a, b] = ui.sc, t = S.P.xf.v / 127; if (a && b) for (const k in a) if (k !== 'xf' && a[k] !== b[k]) S.P[k].v = S.P[k].opts ? (t < 0.5 ? a : b)[k] : a[k] + (b[k] - a[k]) * t; };
function lights(S, ui) {
  const w = lights16(16), b = lights16(11), t = { PLAY: S.playing ? 1 : 0.4, REC: S.rec ? 2 : 0.4 }; for (const n of ['FX', 'SEL', 'ENV', 'LFO', 'EDIT', 'GLO', 'HOME', 'SAVE', 'ARP', 'SEQ', 'OCT-', 'OCT+']) t[n] = 0.4; t[HERE[ui.scr]] = 1; if (ui.hb) t[ui.hb] = 1; if (S.fx.latched.size) t.FX = 2; const L = ui.hb, on = (n) => (S.fx.latched.has(n) ? 2 : S.fx.held.has(n) ? 1 : 0.4), pat = () => { for (let i = 0; i < 16; i++) { const n = ui.bank * 16 + i; w[i] = S.next.includes(n) ? 2 : S.pat[S.part] === n ? 1 : S.empty(n) ? 0 : 0.4; } };
  if (ui.ask) return { w: w.map((_, i) => (i > 7 ? 1 : 0.4)), b, btn: t }; if (L === 'FX') return { w: FXW.map(on), b: b.map((_, i) => on(FXB[i])), btn: t }; if (L === 'HOME' || L === 'SAVE') { pat(); if (L === 'HOME') for (let i = 0; i < 11; i++) b[i] = i === S.part || (i === 4 && S.fill) || (i === 9 && S.quant) || (i === 10 && S.perfRec) ? 1 : 0.4; else for (const i of [0, 1, 2, 5, 7]) b[i] = 0.4; return { w, b, btn: t }; }
  if (L === 'SEL') { const m = ui.dm; [0, 4, 7, 11].forEach((k, i) => { w[k] = S.solo[i] ? 1 : 0.4; }); w[14] = 0.4; BLACK_X.forEach((k, i) => { w[k] = S.dsolo[m][i] ? 1 : 0; b[i] = S.dmute[m][i] ? 0 : 1; }); return { w, b, btn: t }; }
  if (L === 'ENV') { for (let i = 0; i < 16; i++) { const s = S.page * 16 + i, p = S.cur(S.part); w[i] = (isD(S) ? p.acc[S.part][s] : p.b[S.part - 2][s].acc) ? 1 : 0; } return { w, b, btn: t }; } if (L === 'ARP') { if (!isD(S)) b[0] = b[1] = 1; return { w, b, btn: t }; } if (L === 'SEQ') { const n = S.cur(S.part).m[S.part].len; return { w: w.map((_, i) => (S.page * 16 + i < n ? 1 : 0)), b: isD(S) ? b.map((_, i) => (i === drum(S) ? 1 : 0.4)) : b, btn: t }; }
  const D = isD(S); if (steps(ui) || (L === 'LFO' && D)) { const now = D ? S.drumStep(S.part, drum(S)) : S.stepOf(S.part); for (let i = 0; i < 16; i++) { const s = S.page * 16 + i, e = S.stepAt(S.part, D ? drum(S) : 0, s); w[i] = s === now ? (e.on ? 0.4 : 1) : e.on ? 1 : 0; } for (let i = 0; i < 11; i++) b[i] = D ? (i === drum(S) ? 1 : ui.e[S.part][i] > 0.5 ? 1 : 0.4) : ui.scr === 'write' ? (i < 8 ? 0.4 : 0) : i < 4 ? (i === S.part ? 1 : 0.4) : 0; return { w, b, btn: t }; }
  if (ui.scr === 'keys') return { w: w.map((_, i) => (S.held.w.has(i) ? 1 : 0.4)), b: b.map((_, i) => (S.held.b.has(i) ? 1 : 0.4)), btn: t }; if (ui.scr === 'song') { const o = Math.floor(ui.bar / 16) * 16, q = S.song[ui.bar]; for (let i = 0; i < 16; i++) w[i] = o + i === ui.bar ? 1 : S.songMode && o + i === S.songPos ? 2 : S.song[o + i] ? 0.4 : 0; for (let i = 0; i < 4; i++) b[i] = q.mute[i] ? 0 : 1; b[5] = b[6] = 0.4; b[10] = S.songMode ? 1 : 0.4; return { w, b, btn: t }; } if (ui.scr === 'set') { const f = ACT[SETTINGS[ui.set][0]] ? 0.4 : 0; return { w: w.map(() => f), b, btn: t }; }
  pat(); for (let i = 0; i < 11; i++) b[i] = i < 4 ? (ui.scr === 'fx' ? (ui.fx === i ? 1 : 0.4) : ui.scr === 'strip' ? (S.part === i ? 1 : 0.4) : ui.qm[i] ? 2 : S.heard(i) ? 1 : 0) : i === 4 ? (S.fill ? 1 : 0.4) : i === 9 ? (S.quant ? 1 : 0.4) : i === 10 ? (S.perfRec ? 2 : 0.4) : i === 5 ? (S.P.xf.v < 20 ? 1 : 0.4) : i === 7 ? (S.P.xf.v > 107 ? 1 : 0.4) : 0.4; return { w, b, btn: t };
}
export default {
  id: 'm1', name: 'BOOT & BEAK', line: 'A black-ink troupe plays your pattern: two one-person bands and two birds, printed like a poster, with nothing on stage that is not sound.',
  init(S) { return { scr: 'live', hb: null, hbT: 0, used: 0, pg: {}, e: [lights16(11), lights16(11)], n: [0.3, 0.6], nt: [0.3, 0.6], ns: [0, 0], o: [0, 0], ac: [0, 0], hot: 0, gr: 0, read: null, say: null, step: -1, hs: -1, ht: 0, hu: 0, bank: 0, oct: 0, dm: 0, fx: 0, bar: 0, set: 0, ask: null, qm: [0, 0, 0, 0], ft: {}, xf: null, sc: [null, null], saved: structuredClone(S.pats), lk: '', lt: -1e9 }; },
  frame(g, S, ui, dt) {
    ui0 = ui; const th = THEMES[S.set[SETTINGS.findIndex((s) => s[0] === 'THEME')] || 0]; PAPER = th[1]; INK = th[2]; const frozen = S.fx.held.has('FREEZE') || S.fx.latched.has('FREEZE');
    if (!frozen) { const f = Math.exp(-dt / 95), z = S.playing && S.fx.latched.size + S.fx.held.size ? f : f; for (const r of ui.e) for (let i = 0; i < 11; i++) r[i] = r[i] * z < 0.03 ? 0 : r[i] * z; for (const h of S.hit) if (h.part < 2) ui.e[h.part][h.drum] = Math.max(0.75, Math.min(1, 0.55 + h.vel * 0.5)); else { const b = h.part - 2; ui.nt[b] = clamp((h.note - 22) / 28, 0, 1); ui.ns[b] = S.last[h.part]?.wasSlide || 0; ui.ac[b] = h.acc ? 1 : 0; ui.o[b] = 0.4 + 0.6 * S.norm(`b${h.part}.cutoff`); S.last[h.part].wasSlide = h.sld; } for (const b of [0, 1]) { ui.n[b] = ease(ui.n[b], ui.nt[b], dt, 45); ui.o[b] = ui.o[b] < 0.03 ? 0 : ui.o[b] * Math.exp(-dt / (60 + S.P[`b${b + 2}.decay`].v * 1.6)); ui.ac[b] = ui.ac[b] < 0.05 ? 0 : ui.ac[b] * Math.exp(-dt / 170); } }
    ui.gr = ease(ui.gr, S.gr, dt, S.gr > ui.gr ? 30 : 140); ui.hot = Math.max(...S.level); if (S.playing && S.step % 16 === 0 && ui.qs !== S.step) { ui.qm.forEach((q, i) => { if (q) S.mute[i] ^= 1; }); ui.qm = [0, 0, 0, 0]; } ui.qs = S.step; if (ui.xf !== null) { S.P.xf.v = ease(S.P.xf.v, ui.xf, dt, 60); blend(S, ui); if (Math.abs(S.P.xf.v - ui.xf) < 1) { S.P.xf.v = ui.xf; ui.xf = null; } }
    if (S.songMode && S.playing && ui.scr === 'song') ui.bar = S.songPos; if (ui.hs >= 0 && ui.step < 0 && S.t - ui.ht > 260) { ui.step = ui.hs; } if (S.rec && S.playing && ui.scr === 'song' && S.step % 16 === 0 && ui.rs !== S.step) { ui.rs = S.step; S.song[ui.bar] = { p: [...S.pat], mute: [...S.mute], rep: 1 }; if (ui.bar < 191) { ui.bar++; if (!S.song[ui.bar]) S.song.push({ p: [...S.pat], mute: [...S.mute], rep: 1 }); } }
    g.noclip(); g.cls(PAPER); if (ui.ask) question(g, ui); else if (open(S, ui)) LAYER[ui.hb](g, S, ui); else if (ui.step >= 0) stepRoom(g, S, ui); else ROOM[ui.scr](g, S, ui); if (ui.scr === 'set' && !ui.hb && !ui.ask && ui.say && ui.say.t > S.t) head(g, S, ui, '');
  },
  key, btn, turn, lights,
  specimen(g) { PAPER = THEMES[0][1]; INK = THEMES[0][2]; g.noclip(); g.cls(PAPER); g.rect(0, 0, 120, 168, INK); text(g, 60, 16, '0', 136, PAPER, { cw: 92, al: 0.5 }); text(g, 180, 16, '8', 136, INK, { cw: 92, al: 0.5 }); fit(g, 8, 188, 224, 36, '0 8 6 3 B 5 S 1 I', INK, { al: 0.5, min: 0.3 }); },
  relabel: { FX: 'EFFECTS', SEL: 'NEXT PART', ENV: 'SPECTRUM', LFO: 'MIXER', EDIT: 'SOUND', GLO: 'SETTINGS', HOME: 'STAGE', SAVE: 'SAVE', ARP: 'NEW LINE', SEQ: 'STEPS', PLAY: 'PLAY STOP', REC: 'RECORD', 'OCT-': 'PAGE BACK', 'OCT+': 'PAGE ON', SELECT: 'PART', PRESETS: 'PATTERN', ALGO: 'MORE KNOBS', K1: 'COLUMN 1', K2: 'COLUMN 2', K3: 'COLUMN 3', K4: 'COLUMN 4' },
  coverage: [
    ['every hold and key, explained', 'hold GLO: a map of the 12 buttons and the black keys; press any key to read its name'], ['play / stop, record', 'PLAY, REC'],
    ['switch pattern, all parts', 'STAGE: white key (OCT+ : 17-32), or turn PRESETS'], ['switch pattern, one part', 'hold HOME + white key; black 1-4 pick the part'], ['chain patterns', 'hold HOME + two white keys together'],
    ['mute a part', 'STAGE, SPECTRUM, MIXER: black 1-4; the performer sits down'], ['solo a part, mute / solo a drum', 'hold SEL: black = mute that drum; the white key right of it = solo; whites 1 5 8 12 = solo a part; white 15 = all clear; SELECT = other machine'], ['choose part', 'SEL, or turn SELECT'],
    ['tempo, tap tempo, swing', 'STAGE: KNOB 3; black 9 tap; ALGORITHM then KNOB 1 swing'], ['master filter LP / HP', 'STAGE: KNOB 1'], ['PUMP', 'STAGE: KNOB 2'], ['FILL', 'STAGE: hold black 5'],
    ['29 punch-ins, all at once, in named families', 'hold FX: black REPEAT STOP BACK SPEED CUT, white FILTER KILL ECHO DIRT RISE, OCT- / OCT+ SWING'], ['punch-in length, amount, fall', 'hold FX: KNOB 1 2 3'], ['latch / let go', 'let go of FX before the key; press the key again, or FX + REC lets all go'], ['aim at one part', 'hold FX: KNOB 4 or SELECT'],
    ['quantised mutes', 'STAGE: black 10'], ['scenes A / B, crossfader', 'STAGE: black 6 / 8, KNOB 4; store: hold SAVE + black 6 / 8'], ['reload', 'STAGE: black 7'], ['what black keys 5-11 do', 'hold HOME: a word above each; they also work while it is held'], ['perform-record', 'STAGE: black 11'], ['big live spectrum, controls at hand', 'ENV (same keys and knobs as STAGE)'],
    ['drum steps, 11 drums, 64 steps', 'SEQ: black = drum, white = step, OCT = page'], ['accent', 'hold ENV + white'], ['303 pitch, octave, tie, slide, accent, rest', 'hold white + KNOB 1-4, or white + black 1-8 in either order'], ['play and record from the keys', 'ARP, with REC on; on a drum part the whites play 16 strengths'],
    ['velocity, chance (31 conditions), ratchet + flam, nudge', 'hold a step: KNOB 1-4 (303: ALGORITHM first)'], ['ratchet ramp and pitch, lock-only step', 'hold a step, ALGORITHM'], ['parameter locks', 'hold a step, ALGORITHM to the sound pages, turn'],
    ['length, rate, direction, transpose', 'hold SEQ: KNOB 1-4, white = length'], ['own length per drum', 'hold SEQ + black, KNOB 1'], ['copy, clear, undo, redo', 'hold SAVE: white = copy to; black 1 undo, 2 redo, 3 clear'],
    ['TB-3PO: new line, mutate', 'ARP again = new line; hold ARP + black 1 new, 2 change'], ['TB-3PO: density, accent, slide, octaves, root, scale, auto-mutate', 'ARP: KNOB 1-4, ALGORITHM'],
    ['drum sound, drive, distortion', 'EDIT: KNOB 1-4, ALGORITHM'], ['303 sound, 13 values', 'EDIT: KNOB 1-4, ALGORITHM'], ['knob-motion recording', 'REC on, turn any knob'], ['back to the start value', 'hold EDIT + turn a knob'],
    ['part level, pan, reverb, delay, C, D, bus B, meters', 'LFO: a row at a time (ALGORITHM), KNOB 1-4 = the four parts'], ['EQ, bells, low cut, comp, drive, 2 inserts of 33', 'LFO again (strip): ALGORITHM; black 1-4 = part'], ['every drum: level, pan, reverb, delay', 'hold LFO: black = drum, KNOB 1-4'],
    ['reverb', 'FX, black 1: who gets it, then ALGORITHM'], ['delay, 3-band EQ, ping-pong', 'FX, black 2; whites 1-13 = time'], ['slots C and D, return strips', 'FX, black 3 / 4'], ['bus compressor + needle; master drive, comp, pump, filter', 'ENV again: ALGORITHM'], ['dB in 0.1 steps', 'turn slowly; quick turns go faster'],
    ['song: 192 bars, pattern per part, mutes, repeat', 'HOME again: white = bar, black 1-4 = mute, KNOB 1-4 bar, pattern, times, length; black 6 insert, 7 delete, 11 song on/off'], ['record a song by playing', 'SONG screen + REC + PLAY, then play patterns and mutes'],
    ['settings (24), theme', 'GLO: SELECT or KNOB 1 moves, KNOB 4 changes; a key does the DO IT lines'], ['save, autosave', 'SAVE; autosave in settings'], ['yes / no', 'left half of the keys = NO, right half = YES'], ['big readout', 'any knob: the head of the page becomes the value'],
  ],
  tour: [
    { title: 'The troupe', say: 'Four performers are the four parts. The man kicks on the kick, his hat jumps on the hat, he claps on the clap; the birds stretch their necks to the note.', do: 'play\nwait 2600' },
    { title: 'Mute the 303A', say: 'Black key 3, the third performer. The bird sits down and goes striped: silent. Press again and it stands.', do: 'key b2\nwait 1800\nkey b2\nwait 900' },
    { title: 'Write a clap', say: 'SEQ opens the steps. Black key 7 is the clap: two hands. A white key puts one on that step.', do: 'press SEQ\nwait 700\nkey b6\nwait 900\nkey w7\nwait 500\nkey w15\nwait 1800' },
    { title: 'Sweep the filter', say: 'HOME goes back to the stage. KNOB 1 draws a sheet of ink over it: what it covers is what the filter takes.', do: 'press HOME\nwait 500\nturn K1 -8\nwait 150\nturn K1 -8\nwait 150\nturn K1 -8\nwait 900\nturn K1 8\nwait 150\nturn K1 8\nwait 150\nturn K1 8\nwait 1200' },
    { title: 'Delay on the 303A', say: 'FX, then black key 2: the delay. The four knobs are the four parts, so KNOB 3 is the 303A.', do: 'press FX\nwait 500\nkey b1\nwait 700\nturn K3 6\nwait 150\nturn K3 6\nwait 1800' },
    { title: 'Hold a beat repeat', say: 'Hold FX: the keys stand in named families. The first black key, under REPEAT, repeats, and the stage repeats with it. KNOB 1 is the length.', do: 'press HOME\nwait 300\nhold FX\nwait 900\nhold b0\nwait 900\nturn K1 2\nwait 1200\nlet b0\nwait 500\nlet FX\nwait 700' },
    { title: 'Bend a 303 note', say: 'The line is a row of rooftops. Hold a step: KNOB 1 lifts it to another note, KNOB 3 makes it slide into the next.', do: 'press SEL\nwait 300\npress SEL\nwait 500\npress SEQ\nwait 1200\nhold w2\nwait 600\nturn K1 5\nwait 900\nturn K3 1\nwait 1300\nlet w2\nwait 1800' },
    { title: 'Change its voice', say: 'EDIT shows the bird close up. Its beak is the cutoff, its cry is the wave, the resonance and the decay.', do: 'press EDIT\nwait 700\nturn K1 12\nwait 200\nturn K1 12\nwait 900\nturn K4 -14\nwait 1500' },
    { title: 'See the whole sound', say: 'ENV is the spectrum, one mass of ink. The mutes, the patterns and KNOB 1 work here as on the stage.', do: 'press ENV\nwait 1600\nturn K1 20\nwait 1500\nturn K1 -20\nwait 1200' },
  ],
  stills: [
    ['The bird close up: its beak is the cutoff, its cry the resonance', 'play\npress SEL\npress SEL\npress EDIT\nwait 1500'],
    ['The 303 line as rooftops, with the bird walking them', 'play\npress SEL\npress SEL\npress SEQ\nwait 1650'],
    ['The clap: two hands over its steps', 'play\npress SEQ\nkey b6\nwait 1200'],
    ['Low-pass: ink drawn over the stage', 'play\nwait 500\nturn K1 -16\nwait 1850'],
  ],
};
