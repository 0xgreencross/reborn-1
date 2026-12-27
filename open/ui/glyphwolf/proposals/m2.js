// m2: FILAMENT. One wire of light on black. What sounds bends it; what is silent is straight.
import { W, H, rgb, un, hex, mix, ease, clamp } from '../core/px.js';
import { PARTS, DRUMS, DNAME, CONDS, RATCH, RATES, INSERTS, SLOTS, REPLEN, SETTINGS, BUTTONS, NOTES, BLACK_X, noteName } from '../core/model.js';

// ---------------------------------------------------------------- ink: one hue, 16 heats (0 black .. 11 the ink .. 15 white hot)
const INKS = [['#ff8487', '#a01238'], ['#a9c6ff', '#22489c'], ['#ffa8e4', '#8c1c86'], ['#74e6dc', '#0c6474'], ['#f4e4d4', '#80604c']], BG = hex('#050104');
const ramps = INKS.map(([h, lo]) => { const k = hex(h), d = hex(lo), hot = mix(k, rgb(255, 250, 244), 0.78); return Array.from({ length: 16 }, (_, i) => (i <= 5 ? mix(BG, d, i / 5.5) : i <= 11 ? mix(d, k, (i - 4.5) / 6.5) : mix(k, hot, (i - 11) / 4))); });
let K = ramps[0];
const STRUCT = 3, DIM = 5, MID = 8, INK = 11, HOT = 15;
const bl = (g, x, y, c, a) => {                       // blend one pixel, 5 bits of coverage
  if (x < 0 || y < 0 || x >= W || y >= H || a <= 0.03) return; const i = y * W + x; if (a >= 0.97) { g.b[i] = c; return; }
  const p = g.b[i], r = p >> 11, q = (p >> 5) & 63, b = p & 31; g.b[i] = (Math.round(r + ((c >> 11) - r) * a) << 11) | (Math.round(q + (((c >> 5) & 63) - q) * a) << 5) | Math.round(b + ((c & 31) - b) * a);
};
const seg = (px, py, s) => { const dx = s[2] - s[0], dy = s[3] - s[1], l = dx * dx + dy * dy, t = l ? clamp(((px - s[0]) * dx + (py - s[1]) * dy) / l, 0, 1) : 0; return Math.hypot(px - s[0] - t * dx, py - s[1] - t * dy); };
// a smooth stroke through a few points
function curve(g, pts, w, c, gap = 0) {
  if (gap) curve(g, pts, w + gap * 2, K[0]);
  const s = []; let x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9; pts.forEach((p, i) => { if (i) s.push([...pts[i - 1], ...p]); x0 = Math.min(x0, p[0]); x1 = Math.max(x1, p[0]); y0 = Math.min(y0, p[1]); y1 = Math.max(y1, p[1]); });
  for (let y = Math.floor(y0 - w); y <= y1 + w; y++) for (let x = Math.floor(x0 - w); x <= x1 + w; x++) { let d = 99; for (const q of s) { if (Math.min(q[1], q[3]) - w > y + 1 || Math.max(q[1], q[3]) + w < y) continue; d = Math.min(d, seg(x + 0.5, y + 0.5, q)); } bl(g, x, y, c, clamp(w / 2 - d + 0.5, 0, 1)); }
}
const dot = (g, x, y, r, c) => g.disc(x, y, r, c, true);

// ---------------------------------------------------------------- letters: the same wire, bent. One stroke font for every size. x, y in tenths of the height; A = arc (cx cy rx ry from to)
const GL = {
  A: [7.4, 'M0 10L3.7 0L7.4 10M1.3 6.7L6.1 6.7'], B: [5.9, 'M0 4.7L0 0L2.9 0A2.9 2.35 2.4 2.35 -90 90L0 4.7L0 10L3.2 10A3.2 7.35 2.7 2.65 90 -90'], C: [7.6, 'A4.7 5 4.7 5 -48 -312'], D: [7, 'M0 0L0 10L2.4 10A2.4 5 4.6 5 90 -90L0 0'],
  E: [5, 'M5 0L0 0L0 10L5 10M0 4.8L4.3 4.8'], F: [4.8, 'M4.8 0L0 0L0 10M0 5L4.2 5'], G: [8.6, 'A4.7 5 4.7 5 -48 -350L5.4 5.6'], H: [6.8, 'M0 0L0 10M6.8 0L6.8 10M0 4.8L6.8 4.8'], I: [2.8, 'M0 0L2.8 0M1.4 0L1.4 10M0 10L2.8 10'],
  J: [4.8, 'M4.8 0L4.8 7A2.4 7 2.4 3 0 170'], K: [6.2, 'M0 0L0 10M5.9 0L0 5.9M2.1 3.9L6.2 10'], L: [4.7, 'M0 0L0 10L4.7 10'], M: [8.4, 'M0 10L0.5 0L4.2 6.8L7.9 0L8.4 10'], N: [6.8, 'M0 10L0 0L6.8 10L6.8 0'], O: [9.4, 'A4.7 5 4.7 5 0 360'],
  P: [5.7, 'M0 10L0 0L2.9 0A2.9 2.8 2.8 2.8 -90 90L0 5.6'], Q: [9.4, 'A4.7 5 4.7 5 0 360M5.8 7L9 10.4'], R: [6, 'M0 10L0 0L2.9 0A2.9 2.8 2.8 2.8 -90 90L0 5.6M2.9 5.6L6 10'], S: [5.8, 'A2.9 2.45 2.6 2.45 -28 -270A2.9 7.45 2.9 2.55 -90 155'],
  T: [6.6, 'M0 0L6.6 0M3.3 0L3.3 10'], U: [6.8, 'M0 0L0 6.6A3.4 6.6 3.4 3.4 180 0L6.8 0'], V: [7, 'M0 0L3.5 10L7 0'], W: [10.4, 'M0 0L2.6 10L5.2 1.5L7.8 10L10.4 0'], X: [6.4, 'M0 0L6.4 10M6.4 0L0 10'], Y: [6.8, 'M0 0L3.4 5.2L6.8 0M3.4 5.2L3.4 10'], Z: [6.2, 'M0 0L6.2 0L0 10L6.2 10'],
  0: [6.4, 'M0 3.2A3.2 3.2 3.2 3.2 180 360L6.4 6.8A3.2 6.8 3.2 3.2 0 180L0 3.2'], 1: [6.4, 'M1.4 2.4L4 0L4 10'], 2: [6.4, 'A3.1 3.1 3 3.1 -168 28L0.2 10L6.4 10'], 3: [6.4, 'M0.4 0L6 0L2.9 3.9A2.9 6.9 3.4 3.1 -90 148'], 4: [6.6, 'M5 10L5 0L0 7L6.6 7'],
  5: [6.4, 'M5.8 0L1 0L0.5 4.8A3 6.7 3.3 3.3 -140 146'], 6: [6.4, 'M4.9 0L0.6 5.2A3.2 6.8 3.2 3.2 -150 210'], 7: [6.2, 'M0 0L6.2 0L2.2 10'], 8: [6.6, 'A3.3 2.4 2.3 2.4 90 450A3.3 7.4 3.3 2.6 -90 270'], 9: [6.4, 'M1.5 10L5.8 4.8A3.2 3.2 3.2 3.2 30 390'],
  '.': [0.4, 'M.2 9.9L.2 10'], '-': [4.6, 'M0 5.2L4.6 5.2'], '+': [5.4, 'M0 5.2L5.4 5.2M2.7 2.5L2.7 7.9'], ':': [0.4, 'M.2 2.8L.2 2.9M.2 8L.2 8.1'], '/': [4.6, 'M0 10L4.6 0'], '%': [8.6, 'M1.4 10L7.2 0A1.8 2.2 1.8 2.2 0 360M8.6 7.8A6.8 7.8 1.8 2.2 0 360'.replace('A1.8', 'M3.6 2.2A1.8')], '#': [6.4, 'M2 0L1.4 10M5 0L4.4 10M0 3.2L6.4 3.2M0 6.8L6.4 6.8'], '?': [5.6, 'A2.8 2.9 2.8 2.9 -170 60L2.9 6.6M2.9 9.9L2.9 10'], '!': [0.4, 'M.2 0L.2 6.6M.2 9.9L.2 10'], '>': [4, 'M0 1.8L4 5.2L0 8.6'],
};
const segsOf = {};
for (const ch in GL) {
  const out = []; let p = null, d = Math.PI / 180;
  for (const m of GL[ch][1].match(/[MLA][^MLA]*/g)) {
    const n = m.slice(1).trim().split(/\s+/).map(Number), to = (x, y) => { if (p) out.push([...p, x, y]); p = [x, y]; };
    if (m[0] === 'M') p = n; else if (m[0] === 'L') to(...n); else for (let i = 0; i <= 20; i++) { const a = (n[4] + (n[5] - n[4]) * i / 20) * d; if (!i && ch !== '0' && !p) p = [n[0] + n[2] * Math.cos(a), n[1] + n[3] * Math.sin(a)]; else to(n[0] + n[2] * Math.cos(a), n[1] + n[3] * Math.sin(a)); }
  }
  segsOf[ch] = out;
}
const cache = new Map();
function glyph(ch, h, w, sx) {
  const key = ch + h + '|' + w + '|' + sx; let q = cache.get(key); if (q) return q;
  const k = (h - w) / 10, gw = Math.ceil(GL[ch][0] * k * sx + w), s = segsOf[ch].map((a) => [a[0] * k * sx + w / 2, a[1] * k + w / 2, a[2] * k * sx + w / 2, a[3] * k + w / 2]), a = new Float32Array(gw * h);
  for (let y = 0; y < h; y++) for (let x = 0; x < gw; x++) { let d = 99; for (const z of s) d = Math.min(d, seg(x + 0.5, y + 0.5, z)); a[y * gw + x] = clamp(w / 2 - d + 0.5, 0, 1); }
  q = { w: gw, a }; cache.set(key, q); return q;
}
const weight = (h) => (h < 18 ? 2 : h < 26 ? 2.5 : h < 36 ? 3.2 : h / 10);
function T(g, x, y, str, h, c, { a = 0, max = 0, sx = 1, w = weight(h) } = {}) {      // y: top of the capitals. c: a heat, or (x, y) => colour. Returns the width
  str = String(str).toUpperCase(); const gap = Math.max(2, Math.round(h * 0.15)), wd = (q) => { let n = 0; for (const ch of str) n += (GL[ch] ? glyph(ch, h, w, q).w : Math.round(h * 0.28)) + gap; return n - gap; };
  if (max) { while (wd(sx) > max && sx > (h < 16 ? 0.6 : 0.72)) sx -= 0.06; if (wd(sx) > max) return T(g, x, y + Math.round(h * 0.06), str, Math.max(14, Math.round(h * 0.88)), c, { a, max: h > 15 ? max : 0, sx: h > 15 ? 1 : sx }); }
  const n = wd(sx); x = Math.round(x - n * a); y = Math.round(y);
  for (const ch of str) { if (!GL[ch]) { x += Math.round(h * 0.28) + gap; continue; } const q = glyph(ch, h, w, sx); for (let j = 0; j < h; j++) for (let i = 0; i < q.w; i++) { const v = q.a[j * q.w + i]; if (v) bl(g, x + i, y + j, typeof c === 'function' ? c(x + i, y + j) : K[c], v); } x += q.w + gap; }
  return n;
}

// ---------------------------------------------------------------- the wire: Y[x] = height at each pixel column
let CW = 14, X0 = 8;                                             // a step's width, where step 1 starts (LIVE leaves room for the names)
const N = 241, zero = () => new Float32Array(N);
function wire(g, Y, w, col, x0 = 0, x1 = W, glow = 0) {      // col: a heat or x => heat
  const r = Math.ceil(w / 2) + 1, m = w / 2 + 1 + glow;
  for (let x = x0; x < x1; x++) {
    const a = Math.max(x0, x - r), b = Math.min(x1, x + r); let lo = 1e9, hi = -1e9; for (let k = a; k <= b; k++) { if (Y[k] < lo) lo = Y[k]; if (Y[k] > hi) hi = Y[k]; }
    const c = K[typeof col === 'function' ? col(x) : col];
    for (let y = Math.max(0, Math.floor(lo - m)); y <= Math.min(H - 1, hi + m); y++) {
      let d = 99; for (let k = a; k < b; k++) { const dx = x - k, y0 = Y[k], dy = Y[k + 1] - y0, t = clamp((dx + (y + 0.5 - y0) * dy) / (1 + dy * dy), 0, 1), q = Math.hypot(dx - t, y + 0.5 - y0 - t * dy); if (q < d) d = q; }
      bl(g, x, y, c, Math.max(clamp(w / 2 - d + 0.5, 0, 1), glow && d < w / 2 + glow ? 0.2 : 0));
    }
  }
}
const fill = (g, Y, base, col, x0 = 0, x1 = W) => { for (let x = x0; x < x1; x++) { const a = Math.round(Math.min(Y[x], base)), b = Math.round(Math.max(Y[x], base)); if (b > a) g.rect(x, a, 1, b - a, K[typeof col === 'function' ? col(x) : col]); } };
function blur(Y, r, base) { r = Math.round(r); if (r < 1) return Y; for (let p = 0; p < 2; p++) { const o = zero(); let s = 0; const q = (i) => (i < 0 || i >= N ? base ?? Y[clamp(i, 0, N - 1)] : Y[i]); for (let i = -r; i <= r; i++) s += q(i); for (let x = 0; x < N; x++) { o[x] = s / (2 * r + 1); s += q(x + r + 1) - q(x - r); } Y = o; } return Y; }
// what each drum does to the wire during its step: t 0..1, + is up, - is down. Low drums sink, bright ones rise
const tri = (t, a, p, b) => (t <= a || t >= b ? 0 : t < p ? (t - a) / (p - a) : (b - t) / (b - p)), box = (t, a, b, e = 0.08) => clamp(Math.min((t - a) / e, (b - t) / e), 0, 1), bowl = (t, a, b) => (t <= a || t >= b ? 0 : Math.pow(Math.sin((t - a) / (b - a) * Math.PI), 0.55));
const SHAPE = {
  BD: (t) => -bowl(t, 0, 0.92), LT: (t) => -0.74 * bowl(t, 0.05, 0.85), MT: (t) => -0.56 * bowl(t, 0.1, 0.8), HT: (t) => -0.4 * bowl(t, 0.1, 0.72), SD: (t) => tri(t, 0, 0.14, 0.45) + 0.5 * tri(t, 0.42, 0.6, 0.95), CP: (t) => 0.62 * tri(t, 0, 0.14, 0.32) + 0.95 * tri(t, 0.32, 0.5, 0.95),
  RS: (t) => 0.8 * tri(t, 0.25, 0.42, 0.6), CH: (t) => 0.42 * tri(t, 0.12, 0.35, 0.72), OH: (t) => 0.72 * tri(t, 0, 0.12, 1), CR: (t) => (t < 0.08 ? t / 0.08 : Math.pow(1 - t, 0.7)), RD: (t) => 0.55 * box(t, 0.12, 0.8, 0.14), CB: (t) => 0.66 * box(t, 0, 0.45) + 0.42 * box(t, 0.5, 1), CY: (t) => (t < 0.08 ? t / 0.08 : Math.exp(-3 * t)),
};
const LOWS = new Set(['BD', 'LT', 'MT', 'HT']);
const fxOn = (S, n, part = -1) => (S.fx.held.has(n) || S.fx.latched.has(n)) && (S.fx.target < 0 || part < 0 || S.fx.target === part);
const cellOf = (S, ui, part, i) => {                          // a punch-in effect re-reads the bar: which step stands in column i
  const f = (n) => fxOn(S, n, part), at = ui.fxAt;
  if (f('REPEAT')) { const L = Math.max(1, Math.round([16, 8, 4, 2, 1.33, 1, 1, 1][S.P['fx.rep'].v])); return Math.floor(at / L) * L % 16 + (i % L); }
  if (f('REVERSE') || f('SEQ REV')) return 15 - i; if (f('HALF')) return i % 2 ? -1 : i / 2; if (f('DOUBLE')) return (i * 2) % 16; if (f('JUMP BACK')) return (i + 12) % 16; if (f('PAGE LOOP')) return i % 8;
  if (f('SHUFFLE')) return [2, 0, 3, 1][i >> 2] * 4 + (i % 4); if (f('FREEZE')) return at; if (f('SCRATCH')) return (at + [0, 1, 2, 1][i % 4]) % 16; return i;
};
const ratch = (S, part, e) => { const m = /x(\d)/.exec(RATCH[e.rat]); return (e.rat === 6 ? 2 : m ? +m[1] : 1) * (fxOn(S, 'REPEAT', part) && S.P['fx.rep'].v > 5 ? 2 : 1); };
const drumAt = (d, e, t, n, vel) => { if (n < 2) return SHAPE[d](t) * vel; const j = Math.floor(t * n), u = t * n - j; return SHAPE[d](u) * vel * (e.rat === 6 ? (j ? 1 : 0.4) : e.ramp === 1 ? (j + 1) / n : e.ramp === 2 ? 1 - j / n : 1); };
// a drum machine as one wire. only: just this drum. Values are pixels up from the base line
function drumY(S, ui, m, page, up, down, only = -1) {
  const Y = zero(), p = S.cur(m), ds = DRUMS[m], len = p.m[m].len;
  for (let i = 0; i < 16; i++) {
    const c = cellOf(S, ui, m, i); if (c < 0) continue;
    for (let d = 0; d < 11; d++) {
      if (only >= 0 && d !== only) continue; const L = p.dl[m][d] || len, s = page * 16 + c, e = p.d[m][d][s % L]; if (only >= 0 && s >= L) continue;
      const fill = S.fill && i > 11 && only < 0 && d === 1; if (!(e.on || fill) || (only < 0 && !S.heardD(m, d))) continue;
      const v = clamp(0.35 + e.vel / 127 * 0.65 + (p.acc[m][s % 64] ? 0.12 : 0), 0, 1.05), n = ratch(S, m, e), sh = e.micro / 48 * CW;
      for (let x = 0; x < CW; x++) { const k = Math.round(X0 + i * CW + x + sh); if (k < 0 || k > 240) continue; const q = drumAt(ds[d], e, (x + 0.5) / CW, n, v); if (q < 0) Y[k] = Math.min(Y[k], q * down); else if (q * up > Math.abs(Y[k]) * 0.8) Y[k] = q * up; }
    }
  }
  return Y;
}
// a 303 line: plateaus at the pitch, S-curves for slides, the floor for rests
const range = (S, part) => { let a = 99, b = 0; S.cur(part).b[part - 2].forEach((e) => { if (e.on) { a = Math.min(a, e.note); b = Math.max(b, e.note); } }); return a > b ? [21, 45] : [a - 1, Math.max(b, a + 11)]; };
function lineY(S, ui, part, page, h, R = range(S, part)) {
  const Y = zero(), b = S.cur(part).b[part - 2], len = S.cur(part).m[part].len, lift = (n) => h * clamp(0.16 + 0.84 * (n - R[0]) / (R[1] - R[0]), 0.06, 1.05), oct = fxOn(S, 'OCT UP', part) ? 6 : 0;
  const at = (s) => { for (let k = 0; k < 4; k++) { const e = b[((s - k) % len + len) % len]; if (e.on) return e.len > k ? [e, k] : null; } return null; };
  for (let i = 0; i < 16; i++) {
    const c = cellOf(S, ui, part, i), s = c + page * 16; if (c < 0 || s >= len) continue; const q = at(s); if (!q) continue;
    const [e, k] = q, v = lift(e.note + oct), nx = at((s + 1) % len), nn = b[(s + 1) % len], last = k === e.len - 1 || nn.on, n = ratch(S, part, e);
    for (let x = 0; x < CW; x++) { let y = v; if (last && e.sld && nn.on) { const t = clamp((x - 5) / 9, 0, 1); y = v + (lift(nn.note + oct) - v) * t * t * (3 - 2 * t); } else if (last && x > CW - 3 && nx) y = nn.note === e.note ? v * 0.55 : v; else if (last && x > CW - 3) y = 0; if (n > 1 && (x * n / CW) % 1 > 0.72) y *= 0.4; Y[X0 + i * CW + x] = y; }
  }
  return Y;
}
function effects(S, ui, part, Y, h) {                          // the filters and punch-ins act on the wire as they do on the sound
  const f = (n) => fxOn(S, n, part), v = S.P['ms.filter'].v, amt = S.P['fx.amt'].v / 127; let lp = v < 62 ? 1 - v / 62 : 0, hp = v > 66 ? (v - 66) / 61 : 0;
  if (part > 1) lp = Math.max(lp, 0.2 * (1 - S.P[`b${part}.cutoff`].v / 127)); if (f('LOW PASS')) lp = Math.max(lp, amt); if (f('HIGH PASS')) hp = Math.max(hp, amt); if (f('BAND')) lp = hp = 0.5; const each = (q) => { for (let x = 0; x < N; x++) Y[x] = q(Y[x], x); };
  if (lp) Y = blur(Y, lp * 11, 0); if (hp) { const B = blur(Y, 26 - hp * 22, 0); each((y, x) => (y - B[x] * Math.min(1, hp * 1.6)) * (part < 2 && y > 0 ? 1 : Math.max(0.12, 1 - hp * 1.5))); }
  if (f('KILL LOW')) each((y) => (part < 2 ? Math.max(0, y) : y * 0.25)); if (f('KILL HIGH')) { each((y) => (part < 2 ? Math.min(0, y) : y)); Y = blur(Y, 3, 0); } if (f('KILL MID')) each((y) => (Math.abs(y) < h * 0.4 ? 0 : y));
  if (f('TAPE STOP')) { const q = clamp((S.t - ui.fxT) / 900, 0, 1); Y = blur(Y, q * 9, 0); each((y, x) => y * (1 - q) - q * h * 0.3 * (x / 240) ** 2); } if (f('GATE')) each((y, x) => ((x - X0 + 280) % CW > 6 ? 0 : y)); if (f('CRUSH')) { const s = h * (0.1 + amt * 0.25); each((y, x) => Math.round(Y[x - (x % 5)] / s) * s); } if (f('DRIVE')) each((y) => clamp(y * (1 + amt * 2), -h * 0.6, h * 0.8));
  if (f('PUMP')) each((y, x) => y * clamp(((x - X0 + 56) % 56) / 42, 0.05, 1)); if (f('BUILD')) each((y, x) => y * (0.15 + x / 240)); if (f('DROP')) each((y, x) => (x < X0 + CW ? y * 1.2 : 0)); if (f('ACID')) each((y, x) => (part > 1 && y ? y + Math.sin(x * 1.1) * h * 0.1 : y)); if (f('SWING KILL')) return Y;
  return Y;
}
const glide = (ui, key, Y, dt, ms = 55) => { const o = ui.Y[key]; if (!o) return (ui.Y[key] = Y); const k = 1 - Math.exp(-dt / ms); for (let x = 0; x < N; x++) { const d = Y[x] - o[x]; o[x] = Math.abs(d) < 0.3 ? Y[x] : o[x] + d * k; } return o; };
const pageOf = (S, part) => (S.playing ? Math.floor(S.stepOf(part) / 16) : S.page);
const headOf = (S, ui, part, only) => {                       // where the bead is, in pixels, or -1
  if (!S.playing) return -1; const L = (only >= 0 && S.cur(part).dl[part][only]) || S.cur(part).m[part].len, c = S.count % L; if (fxOn(S, 'TAPE STOP', part)) return -1; return X0 + (c % 16) * CW;
};
// one part drawn as a wire: fill, echo lines, the wire itself, and the bead that rides it with a cooling tail
function strand(g, S, ui, part, base, h, { on = 1, only = -1, page = pageOf(S, part), key = 's' + part, dt = 50, w = 3, R, hero = 0, floor = 1, bead = 1, echo = 1 } = {}) {
  const drum = part < 2, live = only >= 0 ? S.heardD(part, only) : S.heard(part), am = (ui.am[key] = ease(ui.am[key] ?? 0, live ? 1 : 0, dt, 70));
  let Y = drum ? drumY(S, ui, part, page, h * (hero ? 1 : 0.46), h * (hero ? 1 : 0.68), only) : lineY(S, ui, part, page, h * 0.94, R); Y = effects(S, ui, part, Y, h); 
  const lev = hero ? 1 : 0.3 + 0.7 * clamp(S.P[`m${part}.level`].v / 98, 0, 1.1), show = hero && !live ? 0.35 : am, P = glide(ui, key, Y.map((y) => y * lev * show), dt), len = (only >= 0 && S.cur(part).dl[part][only]) || S.cur(part).m[part].len;
  const hd = headOf(S, ui, part, only), end = hero ? (len - page * 16 >= 16 ? W : clamp(X0 + (len - page * 16) * CW, 0, W)) : W, D = zero(), cs = hd >= 0 ? X0 + Math.floor((hd - X0) / CW) * CW : -99;
  for (let x = 0; x < N; x++) { const k = x >= cs && x < cs + CW ? 1 + 0.22 * Math.max(0, 1 - (hd - cs) / 22) : 1; D[x] = base - P[x] * k; }
  const quiet = !live, body = quiet ? 2 : on ? 4 : 2;
  const dl = S.P[`m${part}.dly`].v / 127, hz = fxOn(S, 'DLY THROW', part) || fxOn(S, 'ECHO FRZ', part) || fxOn(S, 'REV WASH', part) ? 1 : dl;
  if (echo && !quiet && (on || hz === 1) && hz > 0.12) for (let k = 2; k > 0; k--) { const E = zero(), a = Math.pow(0.35 + hz * 0.6, k); for (let x = 0; x < N; x++) E[x] = base - (x >= k * 7 ? P[x - k * 7] : 0) * a - (P[x] >= 0 ? 0 : 0); wire(g, E, 2, 2 + Math.round(hz * (3 - k))); }
  fill(g, D, base, (x) => (hd >= 0 && x <= hd && x > cs - 1 && !quiet ? body + 2 : body), 0, end);
  const lvl = quiet ? STRUCT + 1 : on ? INK : MID, tail = (x) => { if (hd < 0 || !bead) return lvl; let d = hd - x; if (d < -2) d += 16 * CW; return d > 54 || d < -2 ? lvl : Math.max(lvl, Math.round((quiet ? DIM : HOT) - Math.max(0, d) / 54 * ((quiet ? DIM : HOT) - lvl))); };
  wire(g, D, w, tail, 0, end, on && !quiet ? 1.2 : 0);
  if (hd >= 0 && bead && hd < end) dot(g, clamp(hd, 4, 235), D[Math.floor(hd)], w + (quiet ? 0 : 1.6), K[quiet ? DIM : HOT]);
  return D;
}

// a wire with weight: solid ground under it, and moonlight on every slope that faces the moon. Nearer land hides farther land
const MX = 197;
function land(g, D, tone, rim, w = 3, floor = H, x0 = 0, x1 = W) {
  const f = zero(); for (let x = 0; x < N; x++) f[x] = clamp((D[Math.min(240, x + 5)] - D[Math.max(0, x - 5)]) * (x < MX ? 0.55 : -0.55), 0, 13); const q = blur(f, 2);
  for (let x = x0; x < x1; x++) { const y = Math.round(D[x]), e = Math.min(floor, y + 2 + Math.round(q[x])); if (e > y) g.rect(x, y, 1, e - y, K[tone + 2]); if (floor > e) g.rect(x, e, 1, floor - e, K[tone]); }
  wire(g, D, w, rim, x0, x1, 1);
}
function ridge(g, S, ui, p, base, up, down, tone, dt) {          // one part of LIVE
  const on = S.heard(p), sel = p === S.part, am = (ui.am['r' + p] = ease(ui.am['r' + p] ?? 0, on ? 1 : 0, dt, 70)), lev = 0.3 + 0.7 * clamp(S.P[`m${p}.level`].v / 92, 0, 1.12), page = pageOf(S, p), Y = effects(S, ui, p, p < 2 ? drumY(S, ui, p, page, up, down) : lineY(S, ui, p, page, up), up);
  const P = glide(ui, 'r' + p, Y.map((y) => y * lev * am), dt), hd = headOf(S, ui, p, -1), cs = hd >= 0 ? X0 + Math.floor((hd - X0) / CW) * CW : -99, D = P.map((y, x) => base - y * (x >= cs && x < cs + CW ? 1 + 0.2 * Math.max(0, 1 - (hd - cs) / 20) : 1));
  const dl = ['DLY THROW', 'ECHO FRZ', 'REV WASH'].some((n) => fxOn(S, n, p)) ? 1 : S.P[`m${p}.dly`].v / 127;   // echoes: the same hills again, fainter, in the mist behind
  if (on && p > 1 && dl > 0.12) for (let k = 2; k; k--) for (let x = X0; x < W; x++) { const y = Math.round(base - Math.max(0, P[Math.max(0, x - k * 6)]) * Math.pow(0.4 + dl * 0.5, k)); if (y < D[x]) g.rect(x, y, 1, D[x] - y, K[tone + (k > 1 ? 0 : 1)]); }
  const lvl = on ? (sel ? INK : 7) : DIM, moonlit = Array.from({ length: W }, (_, x) => Math.round(lvl + (on ? 2.4 * Math.exp(-(((x - MX) / 46) ** 2)) : 0))), top = on ? HOT : DIM;
  land(g, D, on ? tone : 1, (x) => { let d = hd - x; if (hd < 0) return moonlit[x]; if (d < -2) d += 16 * CW; return d > 46 || d < -2 ? moonlit[x] : Math.max(moonlit[x], Math.round(top - Math.max(0, d) / 46 * (top - lvl))); }, sel ? 3.6 : 2.8);
  if (hd >= 0) dot(g, clamp(hd, 4, 235), D[Math.floor(hd)], on ? 4.6 : 3, K[on ? HOT : DIM]);
  const n = T(g, 4, base - 19, PARTS[p], 14, sel ? (on ? HOT : MID) : on ? MID : 6, { max: 37, w: sel ? 2.4 : 2 }); if (!on) curve(g, [[2, base - 4], [n + 5, base - 20]], 2.4, K[sel ? HOT : INK], 1);
}

// ---------------------------------------------------------------- knobs: everything a knob can turn, as {n short, full, val, p 0..1, bi, turn}
const SHORT = { 'ENV MOD': 'ENV', 'DRIVE TYPE': 'TYPE', 'ACC DECAY': 'ACC.D', FEEDBACK: 'AGAIN', THRESHOLD: 'THR', 'SC LOW CUT': 'CUT', 'LOW CUT': 'CUT', 'INSERT 1': 'TYPE', 'INSERT 2': 'TYPE', 'SCENE A-B': 'A > B', 'TO BUS B': 'BUS B', VOLUME: 'VOL', 'LOW BELL': 'LO.SH', 'HIGH BELL': 'HI.SH', DENSITY: 'NOTES', ACCENTS: 'ACC', OCTAVES: 'OCT', RELEASE: 'REL', 'BUS COMP': 'IN', MAKEUP: 'GAIN', SNAPPY: 'SNAP', ATTACK: 'ATT', 'SLOT C': 'TYPE', 'SLOT D': 'TYPE', MUTATE: 'AUTO' };
const pk = (S, id, n) => { const p = S.P[id]; if (!p) return null; return { id, n: n || SHORT[p.n] || p.n, full: p.n, val: () => S.fmt(id), p: () => S.norm(id), bi: ['pan', 'eq', 'dj', 'semi'].includes(p.k), turn: (d, q) => { if (id === 'xf') { S.turn(id, d * 4); morph(S); } else S.turn(id, p.opts || p.k === 'raw' ? d : p.k === 'db' ? (q ? d * 2 : d / 3) : q ? d * 3 : d); } }; };
const SCN = ['b2.cutoff', 'b2.reso', 'b3.cutoff', 'b3.env', 'm2.dly', 'm3.rev', 'm0.level', 'm1.level'];
let scenes; const morph = (S) => { const t = S.norm('xf'); SCN.forEach((id, i) => { S.P[id].v = scenes[0][i] + (scenes[1][i] - scenes[0][i]) * t; }); };
const grab = (S, k) => { scenes[k] = SCN.map((id) => S.P[id].v); };
const dp = (S) => (S.part < 2 ? `d${S.part}.${S.drum[S.part]}.` : `b${S.part}.`);
const PAGES = {                                              // place: [title, picture, four ids]
  sound: (S) => { const p = dp(S); if (S.part > 1) return [['FILTER', 'filter', ['cutoff', 'reso', 'env', 'decay']], ['VOICE', 'filter', ['accent', 'wave', 'drive', 'dtype']], ['GLIDE', 'filter', ['slide', 'tune', 'vol', 'adec']], ['MODEL', 'filter', ['model', 'oct']]].map((a) => [a[0], a[1], a[2].map((k) => p + k)]);
    const k = ['tune', 'decay', 'attack', 'tone', 'snappy', 'pitch', 'pdepth', 'drive', 'dist'].filter((q) => S.P[p + q]), o = []; for (let i = 0; i < k.length; i += 4) o.push([i ? 'COLOUR' : 'BODY', 'water', k.slice(i, i + 4).map((q) => p + q)]); return [...o, ['PLACE', 'water', ['level', 'pan', 'rev', 'dly'].map((q) => p + q)]]; },
  mix: () => ['level', 'pan', 'rev', 'dly', 'c', 'd', 'busb'].map((k, i) => [['LEVEL', 'PAN', 'REVERB', 'DELAY', 'SEND C', 'SEND D', 'BUS B'][i], 'hills', [0, 1, 2, 3].map((m) => `m${m}.${k}`), PARTS]),
  strip: (S) => { const p = `m${S.part}.`; return [['EQ', 'eq', ['lf', 'mf', 'hf', 'hpf']], ['PRESS', 'press', ['comp', 'drive', 'lfb', 'hfb']], ['INSERT 1', 'insert', ['i1', 'i1p0', 'i1p1', 'i1p2']], ['INSERT 2', 'insert', ['i2', 'i2p0', 'i2p1', 'i2p2']], ['BLEND', 'insert', ['i1p3', 'i1mix', 'i2p3', 'i2mix']]].map((a) => [a[0], a[1], a[2].map((k) => p + k)]); },
  master: () => [['MASTER', 'spec', ['ms.filter', 'ms.reso', 'ms.drive', 'ms.pump']], ['SQUEEZE', 'needle', ['ms.comp', 'bpm', 'swing', 'xf']], ['BUS COMP', 'needle', ['bc.thr', 'bc.ratio', 'bc.gain', 'bc.rel']], ['BUS COMP', 'needle', ['bc.att', 'bc.hpf', 'bc.mix', 'bc.in']]],
  fx: () => [['REVERB', 'hall', ['fx.rdec', 'fx.rtone', 'fx.rcut', 'fx.rlev']], ['DELAY', 'delay', ['fx.dtime', 'fx.dfb', 'fx.dtone', 'fx.dwid']], ['ECHO EQ', 'delay', ['fx.dlo', 'fx.dmid', 'fx.dhi', 'fx.dcut']], ['ECHO OUT', 'delay', ['fx.dtape', 'fx.dlev']], ['SLOT C', 'slot', ['fx.c', 'fx.c0', 'fx.c1', 'fx.c2']], ['SLOT D', 'slot', ['fx.d', 'fx.d0', 'fx.d1', 'fx.d2']], ['C+D MORE', 'slot', ['fx.c3', 'fx.d3']]],
};
const SEND = [['m0.rev', 'm1.rev', 'm2.rev', 'm3.rev'], ['m0.dly', 'm1.dly', 'm2.dly', 'm3.dly']];
const pg = (S, ui, pl) => { const l = PAGES[pl](S); return l[(ui.pg[pl] || 0) % l.length]; };
const prop = (S, e, n, full, k, lo, hi, fmt, bi) => ({ n, full, val: () => fmt(e[k]), p: () => (e[k] - lo) / (hi - lo), bi, turn: (d, q) => { e[k] = clamp(e[k] + d * (q && hi > 40 ? 3 : 1), lo, hi); if (!e.on && k !== 'len') e.on = 1; S.touch(); } });
const lock = (S, s, id) => { const p = S.P[id]; if (!p) return null; const k = id.split('.').pop(), e = S.stepAt(S.part, S.drum[S.part], s), v = () => e.lock?.[k] ?? p.v; return { n: SHORT[p.n] || p.n, full: p.n + ' HERE', val: () => String(Math.round(v())), p: () => v() / 127, lock: e.lock?.[k] !== undefined, turn: (d, q) => S.lock(S.part, S.drum[S.part], s, id, q ? d * 3 : d) }; };
function stepKnobs(S, ui, s) {
  const e = S.stepAt(S.part, S.drum[S.part], s), P = (...a) => prop(S, e, ...a), oo = (v) => (v ? 'ON' : 'OFF');
  const hit = [P('HARD', 'VELOCITY', 'vel', 1, 127, String), P('WHEN', 'CHANCE', 'cond', 0, CONDS.length - 1, (v) => CONDS[v]), P('ROLL', 'RATCHET', 'rat', 0, RATCH.length - 1, (v) => RATCH[v]), P('TIME', 'EARLY LATE', 'micro', -23, 23, (v) => (v > 0 ? '+' : '') + v, 1)], more = [P('RAMP', 'ROLL RAMP', 'ramp', 0, 2, (v) => ['FLAT', 'UP', 'DOWN'][v]), P('CLIMB', 'ROLL PITCH', 'rpitch', -12, 12, (v) => (v > 0 ? '+' : '') + v, 1)];
  const L = (...k) => k.map((q) => lock(S, s, dp(S) + q));
  return S.part < 2 ? [['HIT', hit], ['THIS HIT', L('tune', 'decay', 'attack', 'drive')], ['ROLL', [...more, ...L('level', 'pan')]]] : [['NOTE', [P('PITCH', 'PITCH', 'note', 12, 60, noteName), P('LONG', 'LENGTH', 'len', 1, 4, String), P('SLIDE', 'SLIDE', 'sld', 0, 1, oo), P('ACC', 'ACCENT', 'acc', 0, 1, oo)]], ['HIT', hit], ['THIS NOTE', L('cutoff', 'reso', 'env', 'decay')], ['ROLL', more]];
}
const seqKnobs = (S) => { const m = S.cur(S.part).m[S.part], P = (...a) => { const k = prop(S, m, ...a), t = k.turn; k.turn = (d) => { t(d); delete m.on; }; return k; }, o = [P('LONG', 'LENGTH', 'len', 1, 64, String), P('RATE', 'RATE', 'rate', 0, 12, (v) => RATES[v]), P('WAY', 'DIRECTION', 'dir', 0, 3, (v) => ['FORWARD', 'BACK', 'BOUNCE', 'RANDOM'][v])];
  if (S.part > 1) o.push(P('SHIFT', 'TRANSPOSE', 'trans', -24, 24, (v) => (v > 0 ? '+' : '') + v, 1)); else { const a = S.cur(S.part).dl[S.part], d = S.drum[S.part]; o.push({ n: 'DRUM', full: DNAME[DRUMS[S.part][d]] + ' LENGTH', val: () => (a[d] ? String(a[d]) : 'SAME'), p: () => a[d] / 64, turn: (q) => { a[d] = clamp(a[d] + q, 0, 64); S.touch(); } }); } return o; };
const songKnobs = (S, ui) => { const b = S.song[ui.bar]; return PARTS.map((n, i) => ({ n, full: n + ' PLAYS', val: () => String(b.p[i] + 1), p: () => b.p[i] / 31, turn: (d) => { b.p[i] = clamp(b.p[i] + d, 0, 31); S.touch(); } })); };
const layerOf = (S, ui) => (ui.hold && (S.t - ui.holdT > 140 || ui.used) ? ui.hold : null);
const placeOf = (S, ui) => { const l = ui.hold; return l === 'EDIT' ? 'sound' : l === 'LFO' ? (ui.place === 'strip' || ui.place === 'master' ? ui.place : 'mix') : ui.place; };
function knobs(S, ui) {
  if (ui.st) return stepKnobs(S, ui, ui.st.s)[ui.stPg % (S.part < 2 ? 3 : 4)][1]; const l = ui.hold, pl = placeOf(S, ui);
  if (l === 'FX' || (pl === 'live' && S.fx.held.size)) return [pk(S, 'ms.filter'), pk(S, 'fx.amt'), pk(S, 'fx.rep'), { n: 'AIM', full: 'AIM AT', val: () => (S.fx.target < 0 ? 'ALL' : PARTS[S.fx.target]), p: () => (S.fx.target + 1) / 4, turn: (d) => { S.fx.target = clamp(S.fx.target + d, -1, 3); } }];
  if (l === 'SEQ') return seqKnobs(S); if (pl === 'song') return songKnobs(S, ui); if (pl === 'write') return ['dens', 'gacc', 'gsld', 'octs'].map((k) => pk(S, `b${S.part}.${k}`));
  if (pl === 'live') return [pk(S, 'ms.filter'), pk(S, 'ms.pump'), pk(S, 'swing'), pk(S, 'xf')];
  if (pl === 'steps') return S.part > 1 ? ['cutoff', 'reso', 'env', 'decay'].map((k) => pk(S, dp(S) + k)) : pg(S, ui, 'sound')[2].map((k) => pk(S, k)).slice(0, 4);
  if (pl === 'set') { const v = SETTINGS[ui.row]; return [{ n: 'CHANGE', full: v[0], val: () => setVal(S, ui.row), p: () => (Array.isArray(v[1]) ? S.set[ui.row] / Math.max(1, v[1].length - 1) : 0.5), turn: (d) => setTurn(S, ui, d) }]; }
  const q = pg(S, ui, pl); return q[2].map((id, i) => pk(S, id, q[3]?.[i]));
}
const setVal = (S, i) => { const o = SETTINGS[i][1]; return Array.isArray(o) ? (o[S.set[i]] === '2/3' ? '2 OF 3' : o[S.set[i]]) : o === '!' ? '' : String(S.set[i]); };
const setTurn = (S, ui, d) => { const o = SETTINGS[ui.row][1]; if (Array.isArray(o)) S.set[ui.row] = clamp(S.set[ui.row] + d, 0, o.length - 1); else if (o !== '!') S.set[ui.row] = clamp(S.set[ui.row] + d, 1, 16); else if (d > 0) ui.ask = ui.row; S.dirty = 1; };

// ---------------------------------------------------------------- pieces of a screen. Sky (0..78): words and numbers. Land (82..240): the picture
const M = 12;
function moon(g, S, ui, busy) {                                       // the pattern number; its phase is the bar: full when the next one comes in
  const x = 197, y = 39, r = 31, ph = S.playing ? (S.count % 16) / 16 : 1, n = S.pat[S.part], q = S.next.find((v) => v >= 0), cs = Math.cos(Math.PI * Math.min(1, (Math.floor(ph * 32) + 1) / 32));
  const lit = (px, py) => clamp(x - cs * Math.sqrt(Math.max(0, r * r - (py + 0.5 - y) ** 2)) - px, 0, 1);
  for (let j = y - r - 1; j <= y + r; j++) for (let i = x - r - 1; i <= x + r; i++) { const a = clamp(r + 0.5 - Math.hypot(i + 0.5 - x, j + 0.5 - y), 0, 1); if (a) bl(g, i, j, mix(K[STRUCT], K[INK], lit(i, j)), a); }
  T(g, x, y - 15, n + 1, 30, (px, py) => mix(K[HOT], K[0], lit(px, py)), { a: 0.5, w: 4 });
  const nx = q ?? (S.chain ? (n >= S.chain[1] ? S.chain[0] : n + 1) : S.songMode ? S.song[(S.songPos + 1) % S.song.length].p[S.part] : -1); if (nx >= 0 && !busy) { g.ring(141, 39, 19, 16.5, K[INK], true); T(g, 141, 30, nx + 1, 18, HOT, { a: 0.5 }); }
}
function sky(g, title, sub, n = 0, i = 0, right) {
  const tw = T(g, M, 14, title, 30, HOT, { max: right ? 128 : 216 }); if (sub) T(g, M, 56, sub, 16, MID, { max: 150 }); if (right) T(g, W - M, 14, right, 30, INK, { a: 1, max: 86 });
  for (let k = 0; k < n; k++) g.rrect(W - M - (n - k) * 13 + 3, 61, 10, k === i ? 6 : 6, 3, K[k === i ? HOT : STRUCT], true); return tw;
}
function readout(g, r) {                                        // the value being turned: huge, over a fixed scale with one moving bead
  T(g, M, 9, r.n, 15, MID); T(g, M, 29, r.v, 42, HOT, { max: 216, w: 4.4 }); if (r.p === undefined) return; const x = 10 + 220 * clamp(r.p, 0, 1), o = r.bi ? 120 : 10; g.rrect(10, 78, 220, 2, 1, K[DIM]); g.rect(Math.min(o, x), 77, Math.abs(x - o), 4, K[INK]); dot(g, x, 79, 5.5, K[HOT]);
}
const gauges = (g, ks) => ks.forEach((k, i) => { if (!k) return; const c = 33 + i * 58, p = clamp(k.p(), 0, 1), x = c - 21 + 42 * p, o = k.bi ? c : c - 21; g.rrect(c - 21, 207, 42, 2, 1, K[DIM]); g.rect(Math.min(o, x), 206, Math.abs(x - o), 4, K[MID]); dot(g, x, 208, 5, K[k.lock ? HOT : INK]); T(g, c, 219, k.n, 14, k.lock ? HOT : MID, { a: 0.5, max: 53 }); });
const kx = (k, i) => (k === 'w' ? 7.5 + 15 * i : 15 * BLACK_X[i]);
// the keyboard as a harp: 16 long strings, 11 short ones over their gaps. f(kind, i) gives {h heat, s shape(t) -1..1}
function harp(g, f, yb, hb, yw, hw) {
  for (const [k, n, y, h] of [['b', 11, yb, hb], ['w', 16, yw, hw]]) for (let i = 0; i < n; i++) { const o = f(k, i); if (!o) continue; const x = kx(k, i), a = o.a ?? 4.8, pts = o.s ? Array.from({ length: 25 }, (_, j) => [x + clamp(o.s(j / 24), -1, 1) * a, y + 2 + (h - 4) * j / 24]) : [[x, y + 2], [x, y + h - 2]]; curve(g, pts, o.w || 3, K[o.h]); }
}
// words tied to keys by thin leaders: l = [[kind, i, word], ...], left to right
function callouts(g, l, y0, step, yb, yw) {
  const L = l.filter((a) => kx(a[0], a[1]) < 119), R = l.filter((a) => kx(a[0], a[1]) >= 119).reverse(), put = [];
  L.forEach((a, r) => put.push([a, r, 0])); R.forEach((a, r) => put.push([a, r, 1]));
  for (const [a, r] of put) { const x = Math.round(kx(a[0], a[1])); g.rect(x - 1, y0 + r * step + 8, 2, (a[0] === 'b' ? yb : yw) - y0 - r * step - 10, K[STRUCT + 1]); }
  for (let [a, r, e] of put) { const x = Math.round(kx(a[0], a[1])), y = y0 + r * step, w = T(g, 0, -40, a[2], 14, 0); if (a[3]) e = a[3]; g.rect(x - w * e - 2, y - 2, w + 4, 18, K[0]); T(g, x + (e ? 1 : -1), y, a[2], 14, INK, { a: e }); }
}
// rings of light: water seen from above (a struck drum) or a hall of arches. ring(r) gives heat 0..15; d: spacing in px
function rings(g, cx, cy, ky, d, rmax, w, heat, y0, y1, half) {
  for (let y = y0; y < y1; y++) for (let x = 0; x < W; x++) { const dx = x + 0.5 - cx, dy = (y + 0.5 - cy) / ky; if (half && dy > 0) continue; const r = Math.sqrt(dx * dx + dy * dy); if (r > rmax + d / 2) continue; const n = Math.round(r / d - 0.35); if (n < 0) continue; const R = (n + 0.35) * d; if (R > rmax) continue; const sc = r ? Math.sqrt(dx * dx + dy * dy / (ky * ky)) / r : 1, e = Math.abs(r - R) / sc, q = w(n); bl(g, x, y, K[clamp(Math.round(heat(n, R)), 1, 15)], clamp(q / 2 - e + 0.5, 0, 1)); }
}

// ---------------------------------------------------------------- pictures (land). Each one IS its four knobs
const PIC = {
  water(g, S, ui, dt) {                                          // a stone in dark water: tune = ring spacing, decay = how far, attack = weight of the first rings, drive = squeezes
    const p = dp(S), v = (k, d = 0) => (S.P[p + k] ? S.norm(p + k) : d), d = 30 - v('tune') * 20, far = 60 + v('decay') * 70, lev = S.dlev[S.part][S.drum[S.part]], q = ui.hitR = lev > 0.95 * (ui.pl || 0) && lev > 0.3 && lev > (ui.pl || 0) ? 0 : ui.hitR + dt * 0.28; ui.pl = lev; const cx = 120 + (v('pan') - 0.5) * 90;
    rings(g, cx, 142, 0.45, d, far, (n) => Math.max(2, 2.4 + v('attack') * 5 * Math.exp(-n * 0.8) + v('drive') * 2 + (n % 2) * v('snappy') * 2), (n, R) => (Math.abs(R - q) < d * 0.6 && q < far ? HOT : 3 + 8 * Math.pow(1 - R / (far + 6), 0.7)), 84, 200);
    dot(g, cx, 142, 4 + v('level') * 6, K[lev > 0.2 ? HOT : INK]);
  },
  filter(g, S, ui) {                                             // the 303's filter; the faint lines are where the envelope will push it
    const p = `b${S.part}.`, c = S.norm(p + 'cutoff'), q = S.norm(p + 'reso'), e = S.norm(p + 'env'), dc = S.norm(p + 'decay'), lv = S.level[S.part], sq = S.P[p + 'wave'].v, dr = S.norm(p + 'drive');
    const mk = (xc, a = 1) => { const Y = zero(); for (let x = 0; x < N; x++) { const r = Math.pow(2, (x - xc) / 24), m = 1 / Math.sqrt((1 - r * r) ** 2 + (r * (1.1 - q)) ** 2 + 0.004); Y[x] = 194 - clamp((Math.log2(m) * 15 * (1 + dr * 0.2) + 44) * a, 0, 102 - dr * 20); } return Y; };
    const x0 = 34 + c * 130, n = 5, ex = (k) => x0 + e * 84 * Math.pow(k / n, 0.5 + dc * 1.6); for (let k = n; k > 0; k--) wire(g, mk(ex(k)), 2, 5 - (k >> 1));
    const Y = mk(x0 + e * 84 * clamp(lv * 1.1, 0, 1)); fill(g, Y, 195, 2); wire(g, Y, 4, lv > 0.25 ? HOT : INK, 0, W, 1.2);
    if (sq) for (let k = 0; k < 3; k++) { g.rect(24 + k * 20, 182, 10, 3, K[MID]); g.rect(34 + k * 20, 188, 10, 3, K[MID]); }
  },
  eq(g, S) { const p = `m${S.part}.`, b = (k) => (S.P[p + k].v - 64) * 0.76, Y = zero(), cut = S.P[p + 'hpf'].v, bell = (x, c, w) => Math.exp(-(((x - c) / w) ** 2)); for (let x = 0; x < N; x++) Y[x] = 138 - (b('lf') * (S.P[p + 'lfb'].v ? bell(x, 46, 26) : 1 / (1 + Math.exp((x - 62) / 12))) + b('mf') * bell(x, 122, 32) + b('hf') * (S.P[p + 'hfb'].v ? bell(x, 196, 26) : 1 / (1 + Math.exp((180 - x) / 12)))) + (cut > 1 ? Math.max(0, cut * 0.8 - x) ** 1.35 * 0.5 : 0);
    for (let x = 0; x < W; x += 4) { const h = S.spec[x >> 1] * 76 * (0.3 + S.level[S.part]); g.rect(x, 194 - h, 2, h, K[STRUCT]); } for (let x = 6; x < W; x += 12) g.rect(x, 137, 5, 2, K[DIM]); for (let x = 0; x < N; x++) Y[x] = Math.min(Y[x], 198); fill(g, Y, 138, 2); wire(g, Y, 4, INK, 0, W, 1.2); },
  press(g, S) { PIC.shape(g, S, S.norm(`m${S.part}.comp`), S.norm(`m${S.part}.drive`), 0); },
  insert(g, S, ui) { const p = `m${S.part}.`, k = (ui.pg.strip || 0) % 5 === 3 ? 2 : 1, n = INSERTS[S.P[p + 'i' + k].v], a = S.norm(p + `i${k}p0`), mod = ['CHORUS', 'FLANGE', 'PHASER', 'AUTOFILT', 'TREMOLO'].includes(n), cmp = ['CH COMP', 'FET', 'OPTO', 'VARI-MU', 'VCA', 'OTT', 'PUMP', 'PUNCH', 'LISTEN'].includes(n), bits = /CRUSH|BITS|SP12/.test(n), off = n === 'OFF'; PIC.shape(g, S, cmp ? 0.25 + a * 0.75 : 0, off || cmp || mod || bits ? 0 : 0.25 + a * 0.75, mod ? 0.3 + a : 0, bits ? 1 + a : 0); },
  shape(g, S, cmp, drv, mod, bits) {                               // the untouched hills stand dim behind; in front, what the box makes of them: a slab presses them flat, drive breaks them into crags, bits cut terraces, modulation doubles them
    const top = (x) => Math.max(0, ...[[52, 92, 44], [128, 52, 40], [192, 76, 42]].map(([c, h, w]) => { const t = Math.abs(x - c) / w; return t > 1 ? 0 : h * (0.5 + 0.5 * Math.cos(t * Math.PI)); })), lid = 100 - cmp * 62, I = zero(), O = zero();
    for (let x = 0; x < N; x++) { const y = top(x); let o = cmp ? Math.min(lid, y * (1 + cmp * 0.9)) : y; if (drv) { const c = 5 + Math.round(drv * 6), q = top(x - (x % c)); o = y > 4 ? clamp((q * (1 + drv * 1.4) + (Math.floor(x / c) % 2 ? 9 : -5) * drv), 0, 86) : y; } if (bits) { const q = 10 + bits * 9; o = Math.round(top(x - (x % 6)) / q) * q; } I[x] = 198 - y; O[x] = 198 - o; }
    fill(g, I, 198, 2); wire(g, I, 2, DIM); if (mod) for (let k = 3; k; k--) { const E = O.map((_, x) => O[clamp(x - k * Math.round(3 + mod * 5), 0, 240)] ); for (let x = 0; x < N; x++) E[x] = Math.min(198, E[x] + k * 5); fill(g, E, 198, 5 - k); wire(g, E, 2, 8 - k); }
    land(g, O, 4, INK, 4, 199); if (cmp > 0.01) { const y = 198 - lid - 13; g.rrect(20, y, 200, 9, 4, K[HOT], true); }
  },
  hall(g, S, ui, dt) {                                           // arches of a hall: decay = how many, tone = how bright the far ones, low cut = their feet
    const n = 2 + S.norm('fx.rdec') * 6.4, tone = S.norm('fx.rtone'), lv = S.norm('fx.rlev'), b = Math.max(...S.level); if (b > 0.6 && b > (ui.pb || 0)) ui.hallR = 0; ui.pb = b; ui.hallR = (ui.hallR ?? 0) + dt * 0.2; const d = 15.5, cut = 194 - S.norm('fx.rcut') * 34;
    rings(g, 120, 196, 0.86, d, n * d, (k) => 2 + (k < 2 ? 1.6 : 0.6), (k, R) => (Math.abs(R - ui.hallR) < d * 0.6 && S.playing ? HOT : 2 + lv * (3 + 8 * Math.pow(1 - k / (n + 1), 1.6 - tone))), 84, Math.round(cut), true); g.rect(0, 195, W, 3, K[INK]);
  },
  delay(g, S) {                                                  // one drop and its echoes: time = distance, feedback = how slowly they die, ping = they jump over the wire
    const st = [0.5, 0.667, 1, 1.33, 1.5, 2, 2.67, 3, 4, 5.33, 6, 8, 12][S.P['fx.dtime'].v] * 15, fb = S.norm('fx.dfb'), w = S.norm('fx.dwid'); let Y = zero(); for (let k = 0; k < 30; k++) { const a = Math.pow(fb, k), x0 = 8 + k * st, wd = Math.min(22, st * 0.9); if (x0 > 240 || a < 0.03) break; for (let x = 0; x < wd; x++) { const i = Math.round(x0 + x); if (i < N) Y[i] = bowl(x / wd, 0, 1) * a * (k % 2 ? 1 - 2 * w : 1) * 62; } }
    Y = blur(Y, (1 - S.norm('fx.dtone')) * 6, 0); const D = Y.map((y) => 134 + y); for (let i = 0; i < 16; i++) g.rect(i * 15 + 6, 196, i % 4 ? 3 : 8, 3, K[i % 4 ? STRUCT : MID]); fill(g, D, 134, 3); wire(g, D, 4, INK, 0, W, 1.2);
  },
  slot(g, S, ui, dt) { const s = (ui.pg.fx || 0) % 7 === 5 ? 'd' : 'c', n = SLOTS[S.P['fx.' + s].v], a = S.norm(`fx.${s}0`), b = S.norm(`fx.${s}1`); if (n === 'OFF') { g.rect(0, 139, W, 3, K[DIM]); return; }
    if (['BBD', 'ECHO', 'TAPE', 'EP3'].includes(n)) { let Y = zero(); for (let k = 0; k < 14; k++) { const st = 18 + a * 60; for (let x = 0; x < 16; x++) { const i = Math.round(8 + k * st + x); if (i < N) Y[i] = 62 * Math.pow(0.3 + b * 0.6, k) * bowl(x / 16, 0, 1); } } Y = blur(Y, n === 'BBD' ? 4 : n === 'TAPE' ? 2 : 0, 0).map((y) => 126 + y); fill(g, Y, 126, 3); wire(g, Y, 4, INK); return; }
    const m = 3 + a * 7, spring = n === 'SPRING'; if (spring) { const Y = zero(); for (let x = 0; x < N; x++) Y[x] = 140 + Math.sin(x * (0.25 + b * 0.5)) * 46 * Math.exp(-x / (30 + a * 160)); fill(g, Y, 140, 2); wire(g, Y, 3, INK); return; }
    const pl = n === 'PLATE'; rings(g, 120, pl ? 140 : 196, pl ? 0.5 : 0.95, 9 + b * 6, m * 13, () => 3, (k) => (n === 'GATED' ? INK : 3 + 8 * (1 - k / (m + 1))), 84, 196, !pl); if (!pl) g.rect(0, 195, W, 3, K[INK]); },
  hills(g, S, ui, dt) {                                          // four hills, one ridge: height = the value, light inside = the sound
    const pn = (ui.pg.mix || 0) % 7, id = ['level', 'pan', 'rev', 'dly', 'c', 'd', 'busb'][pn], Y = zero(), top = []; for (let m = 0; m < 4; m++) { const v = S.norm(`m${m}.${id}`), pan = pn === 1, h = 8 + (pan ? 0.62 : v) * 100, a = S.heard(m) ? 1 : 0.06, cx = 30 + m * 60 + (pan ? (v - 0.5) * 34 : 0); top[m] = h * a; for (let x = m * 60; x < m * 60 + 60; x++) { const t = x + 0.5 < cx ? (cx - x - 0.5) / (cx - m * 60 - 3) : (x + 0.5 - cx) / (m * 60 + 57 - cx); Y[x] = h * a * (t > 1 ? 0 : t < 0.42 ? 1 : 0.5 + 0.5 * Math.cos((t - 0.42) / 0.58 * Math.PI)); } }
    const P = glide(ui, 'hills', Y, dt, 45), D = P.map((y) => 204 - y); fill(g, D, 204, 2); for (let m = 0; m < 4; m++) { const q = Math.round(clamp(S.level[m], 0, 1) * 22) / 22 * top[m]; for (let x = m * 60; x < m * 60 + 60; x++) { const z = Math.min(P[x], q); if (z > 1) g.rect(x, 204 - z, 1, z, K[m === S.part ? 7 : 5]); } }
    wire(g, D, 4, (x) => (((x / 60) | 0) === S.part ? HOT : S.heard((x / 60) | 0) ? 9 : DIM), 0, W, 1.2); PARTS.forEach((n, m) => T(g, 30 + m * 60, 218, n, 14, m === S.part ? HOT : S.heard(m) ? MID : DIM, { a: 0.5, max: 52 }));
  },
  spec(g, S, ui, dt, y0 = 92, y1 = 196) { spectrum(g, S, y0, y1); },
  needle(g, S, ui, dt) {                                         // gain reduction in dB: a fixed scale, one long needle
    ui.gr = ease(ui.gr || 0, !(ui.pg.master > 1) ? S.gr : S.P['bc.in'].v ? clamp(Math.max(S.master, S.level[0]) - S.norm('bc.thr') * 0.7, 0, 1) * [0.9, 1.3, 1.7][S.P['bc.ratio'].v] : 0, dt, 60); const cx = 120, cy = 250, r = 146, an = (db) => (-46 + db / 20 * 92) * Math.PI / 180, at = (a, q) => [cx + Math.sin(a) * q, cy - Math.cos(a) * q];
    curve(g, Array.from({ length: 25 }, (_, i) => at(an(i / 24 * 20), r)), 3, K[MID]); [0, 5, 10, 15, 20].forEach((v) => { curve(g, [at(an(v), r - 1), at(an(v), r - 12)], 3, K[INK]); const p = at(an(v), r - 29); if (v) T(g, p[0], p[1] - 7, v, 14, MID, { a: 0.5 }); }); const a = an(clamp(ui.gr * 14, 0, 20)); curve(g, [at(a, 53 / Math.cos(a)), at(a, r + 9)], 4, K[HOT], 3);
  },
};
function spectrum(g, S, y0, y1) {                                 // 20 Hz to 20 kHz, log; bright line = now, thin line = the highest it has been
  const f = (a) => { const Y = zero(); for (let x = 0; x < N; x++) { const p = x / 240 * 119, i = Math.floor(p), t = p - i; Y[x] = y1 - (a[i] + ((a[i + 1] ?? a[i]) - a[i]) * t) * (y1 - y0); } return Y; }, Y = f(S.spec), X = f(S.specMax);
  [[100, 56], [1000, 136], [10000, 216]].forEach(([n, x]) => { g.rect(x, y0, 2, y1 - y0, K[2]); }); fill(g, Y, y1, 3); wire(g, X, 2, DIM); wire(g, Y, 3, INK, 0, W, 1);
}

// ---------------------------------------------------------------- screens
const drumName = (S) => DNAME[DRUMS[S.part][S.drum[S.part]]], partName = (S) => PARTS[S.part];
function live(g, S, ui, dt) {
  const say = [...S.fx.held, ...S.fx.latched][0], sub = say ? (say === 'REPEAT' ? S.fmt('fx.rep') + ' ' : '') + (S.fx.target < 0 ? 'ON ALL' : 'ON ' + PARTS[S.fx.target]) : S.rec ? 'REC' : S.fill ? 'FILL' : ui.spec ? PARTS[S.part] : '';
  if (say) T(g, M, 12, say, 30, HOT, { max: 138 }); else T(g, M, 12, S.P.bpm.v, 38, HOT, { w: 4 }); if (sub) T(g, M, say ? 50 : 57, sub, 16, S.rec || S.fill ? HOT : MID, { max: 138 }); if (S.rec && !say) dot(g, 66, 65, 6, K[HOT]); moon(g, S, ui, say);
  if (ui.spec) { spectrum(g, S, 88, 212); [['100', 56], ['1K', 136], ['10K', 216]].forEach(([n, x]) => T(g, x, 220, n, 14, MID, { a: 0.5 })); return; }
  CW = 12; X0 = 44; [[106, 26, 42, 4], [153, 26, 28, 3], [203, 44, 0, 2], [236, 34, 0, 1]].forEach((a, p) => ridge(g, S, ui, p, ...a, dt)); CW = 14; X0 = 8;
}
function steps(g, S, ui, dt, title) {
  const p = S.part, m = S.cur(p).m[p], len = p < 2 ? S.cur(p).dl[p][S.drum[p]] || m.len : m.len, pages = Math.ceil(m.len / 16), e = p > 1 && S.stepAt(p, 0, ui.cur);
  sky(g, title || (p < 2 ? drumName(S) : partName(S)), title ? (p < 2 ? drumName(S) : partName(S)) : S.rec ? 'REC' : p < 2 ? partName(S) : 'STEP ' + (ui.cur + 1), Math.max(1, pages) > 1 ? pages : 0, S.page, p > 1 && !title ? (e.on ? noteName(e.note) : '-') : null);
  if (p < 2) {
    const low = LOWS.has(DRUMS[p][S.drum[p]]), base = low ? 98 : 182, D = strand(g, S, ui, p, base, 82, { only: S.drum[p], page: S.page, key: 'h' + p + '.' + S.drum[p], dt, w: 4, hero: 1, echo: 0 });
    for (let i = 0; i < 16; i++) { const s = S.page * 16 + i; const cx = X0 + i * CW + 6; if (s >= len) { dot(g, cx, base, 1.5, K[STRUCT]); continue; } const st = S.stepAt(p, S.drum[p], s), y = low ? base - 11 : base + 9; g.rect(cx - (i % 4 ? 1 : 4), y, i % 4 ? 3 : 9, 3, K[i % 4 ? DIM : MID]); if (S.cur(p).acc[p][s] && st.on) { let k = cx; for (let x = cx - 6; x < cx + 8; x++) if (Math.abs(D[x] - base) > Math.abs(D[k] - base)) k = x; dot(g, k + 0.5, D[k] + (low ? 9 : -9), 3.6, K[HOT]); } if (st.cond && st.on) dot(g, cx, low ? base + 14 : base - 14, 3, K[INK]); }
    strand(g, S, ui, p, 213, 26, { on: 0, page: S.page, key: 'k' + p, dt, w: 2.4, echo: 0, bead: 0 }); return;
  }
  const R = range(S, p), h = 128, base = 220; for (let o = 12; o < 60; o += 12) { const y = base - h * 0.94 * (0.16 + 0.84 * (o - R[0]) / (R[1] - R[0])); if (y > 88 && y < base - 8) { g.rect(0, y, W, 2, K[2]); } }
  const D = strand(g, S, ui, p, base, h, { page: S.page, key: 'l' + p, dt, w: 4, hero: 1, R, echo: 0 }); marks(g, S, ui, p, D);
}
function marks(g, S, ui, p, D) {                                  // under the line: a tick per step, the cursor; on it: a spark on each accent
  for (let i = 0; i < 16; i++) { const s = S.page * 16 + i; if (s >= S.cur(p).m[p].len) break; const e = S.stepAt(p, 0, s), c = s === ui.cur; const cx = X0 + i * CW + 6; g.rect(cx - (c ? 6 : i % 4 ? 1 : 4), 229, c ? 13 : i % 4 ? 3 : 9, c ? 5 : 3, K[c ? HOT : i % 4 ? DIM : MID]); if (e.on && e.acc) dot(g, cx - 1, D[cx - 1] - 9, 3.6, K[HOT]); }
}
function held(g, S, ui, dt) {                                      // one step under the lens
  const s = ui.st.s, p = S.part, e = S.stepAt(p, S.drum[p], s), l = stepKnobs(S, ui, s), i = ui.stPg % l.length; sky(g, p > 1 && e.on ? noteName(e.note) : 'STEP ' + (s + 1), (p < 2 ? drumName(S) + ' ' : 'STEP ' + (s + 1) + ' ') + (e.cond ? CONDS[e.cond] : l[i][0]), l.length, i);
  const Y = zero(), at = (k) => { const n = p < 2 ? S.cur(p).m[p].len : S.cur(p).m[p].len; return S.stepAt(p, S.drum[p], ((s + k) % n + n) % n); }, cw = 100, x0 = 70;
  if (p < 2) { const d = DRUMS[p][S.drum[p]], low = LOWS.has(d), base = low ? 98 : 186; for (const k of [-1, 0, 1]) { const q = at(k); if (!q.on) continue; for (let x = 0; x < cw; x++) { const c = Math.round(x0 + k * cw + x + q.micro / 48 * cw); if (c >= 0 && c < N) { const z = drumAt(d, q, x / cw, ratch(S, p, q), 0.2 + q.vel / 127 * 0.8) * 88; if (z) Y[c] = z; } } }
    const D = glide(ui, 'held', Y, dt, 40).map((y) => base - y); g.rect(x0 - 1, 84, 2, 114, K[STRUCT]); g.rect(x0 + cw - 1, 84, 2, 114, K[STRUCT]); fill(g, D, base, (x) => (x >= x0 && x < x0 + cw ? 3 : 1)); wire(g, D, 5, (x) => (x >= x0 - 12 && x < x0 + cw + 12 ? (e.on ? HOT : MID) : DIM), 0, W, 1.2);
  } else { const R = range(S, p), up = (n) => 104 * clamp(0.14 + 0.86 * (n - R[0]) / (R[1] - R[0]), 0, 1); for (const k of [-1, 0, 1]) { const q = at(k), n = at(k + 1); if (!q.on) continue; for (let x = 0; x < cw; x++) { const c = x0 + k * cw + x; if (c < 0 || c >= N) continue; const t = clamp((x - 45) / 55, 0, 1); Y[c] = q.sld && n.on ? up(q.note) + (up(n.note) - up(q.note)) * t * t * (3 - 2 * t) : x > 86 && q.len < 2 ? 0 : up(q.note); } if (q.len > 1 && !n.on) for (let c = Math.max(0, x0 + (k + 1) * cw); c < Math.min(N, x0 + (k + q.len) * cw - 14); c++) Y[c] = up(q.note); }
    const D = glide(ui, 'held', Y, dt, 40).map((y) => 197 - y); for (let n = R[0]; n <= R[1]; n++) { const y = 197 - up(n); if (y > 84) g.rect(0, y, n % 12 ? 6 : 14, 2, K[n % 12 ? STRUCT : MID]); } fill(g, D, 197, (x) => (x >= x0 && x < x0 + cw ? 3 : 1)); wire(g, D, e.acc ? 7 : 5, (x) => (x >= x0 && x < x0 + cw ? HOT : DIM), 0, W, 1.2); if (e.on && e.acc) dot(g, x0 + 26, D[x0 + 26] - 13 < 88 ? D[x0 + 26] + 14 : D[x0 + 26] - 13, 5, K[HOT]); }
  gauges(g, l[i][1]);
}
function patterns(g, S, ui) {                                       // 32 patterns as a night sky: empty = faint, written = a star, a chain = a constellation
  const cp = ui.copy, aim = ui.aim; sky(g, cp ? 'COPY ' + (S.pat[0] + 1) : 'PATTERN', cp ? 'TO WHICH KEY?' : aim < 0 ? 'ALL PARTS' : PARTS[aim] + ' ONLY', 0, 0, cp ? null : S.pat[Math.max(0, aim)] + 1);
  const pos = (n) => [kx('w', n % 16), (n < 16 ? 106 : 158) + ((n * 37) % 23) - 6]; if (S.chain) { const a = []; for (let n = S.chain[0]; n <= S.chain[1]; n++) a.push(pos(n)); if (a.length > 1) curve(g, a, 2.4, K[MID]); }
  for (let n = 0; n < 32; n++) { const [x, y] = pos(n), on = (n >> 4) === ui.bank, cur = aim < 0 ? S.pat.includes(n) : S.pat[aim] === n, q = S.next.includes(n), e = S.empty(n); if (cur) { dot(g, x, y, 7, K[HOT]); dot(g, x, y, 3.6, K[0]); } else if (q) { dot(g, x, y, S.t % 400 < 200 ? 7 : 4, K[HOT]); } else dot(g, x, y, e ? 1.8 : 5, K[on ? (e ? DIM : INK) : e ? STRUCT : DIM]); }
  harp(g, (k, i) => (k === 'w' ? { h: S.held.w.has(i) ? HOT : S.empty(i + ui.bank * 16) ? DIM : INK, w: S.held.w.has(i) ? 6 : 3 } : [0, 1, 3, 4].includes(i) ? { h: aim === [0, 1, 0, 2, 3][i] ? HOT : DIM, w: 4 } : null), 188, 15, 208, 26);
}
// punch-ins sit on the keys by family. [word, kind, first key, how many, tier of the word]
const FXB = ['REPEAT', 'FREEZE', 'GATE', 'TAPE STOP', 'SCRATCH', 'REVERSE', 'SEQ REV', 'SHUFFLE', 'HALF', 'DOUBLE', 'SWING KILL'], FXW = ['LOW PASS', 'HIGH PASS', 'BAND', 'KILL LOW', 'KILL MID', 'KILL HIGH', 'DLY THROW', 'ECHO FRZ', 'REV WASH', 'CRUSH', 'DRIVE', 'ACID', 'PUMP', 'OCT UP', 'BUILD', 'DROP'];
const FAM = [['REPEAT', 'b', 0, 3, 0], ['TAPE', 'b', 3, 2, 1], ['REVERSE', 'b', 5, 3, 0], ['SPEED', 'b', 8, 2, 1], ['SWING', 'b', 10, 1, 0], ['FILTER', 'w', 0, 3, 0], ['KILL', 'w', 3, 3, 1], ['ECHO', 'w', 6, 3, 0], ['DIRT', 'w', 9, 3, 1], ['BUILD', 'w', 12, 4, 0]];
const saw = (t, n) => (t * n) % 1, hop = (t, n) => Math.abs(Math.sin(t * Math.PI * n));
const SIGN = {                                                      // left to right is time (filters: low to high). -1 floor .. 1 top, null = cut out
  REPEAT: (t) => 1 - 2 * saw(t, 3), FREEZE: (t) => (t < 0.45 ? 1 - 2 * saw(t, 2.3) : 0.1), GATE: (t) => (saw(t, 3) < 0.55 ? 0.8 : -0.9), 'TAPE STOP': (t) => (1 - t) * 1.9 * hop(1 - (1 - t) ** 2, 3) - 0.9, SCRATCH: (t) => Math.sin(t * 9 + Math.sin(t * 19) * 1.6), REVERSE: (t) => 2 * Math.pow(saw(t, 2), 2) - 1, 'SEQ REV': (t) => 0.9 - Math.floor(t * 4) * 0.6, SHUFFLE: (t) => [0.8, -0.8, 0.2, -0.3][Math.min(3, Math.floor(t * 4))],
  HALF: (t) => 1.8 * hop(t, 1) - 0.9, DOUBLE: (t) => 1.8 * hop(t, 4) - 0.9, 'SWING KILL': () => 0, 'LOW PASS': (t) => (t < 0.45 ? 0.6 : 0.6 - (t - 0.45) * 2.9), 'HIGH PASS': (t) => (t > 0.55 ? 0.6 : 0.6 - (0.55 - t) * 2.9), BAND: (t) => 1.7 * Math.exp(-(((t - 0.5) / 0.17) ** 2)) - 0.9,
  'KILL LOW': (t) => (t < 0.38 ? null : 0.5), 'KILL MID': (t) => (Math.abs(t - 0.5) < 0.22 ? null : 0.5), 'KILL HIGH': (t) => (t > 0.62 ? null : 0.5), 'DLY THROW': (t) => 1.8 * hop(t, 3) * Math.pow(0.45, Math.floor(t * 3)) - 0.9, 'ECHO FRZ': (t) => 1.5 * hop(t, 3) - 0.9, 'REV WASH': (t) => (t < 0.08 ? t * 22 - 0.9 : 1.8 * Math.exp(-(t - 0.08) * 2.6) - 0.9),
  CRUSH: (t) => Math.round(Math.sin(t * 6.3) * 2) / 2, DRIVE: (t) => clamp(Math.sin(t * 6.3) * 4, -0.8, 0.8), ACID: (t) => Math.sin(t * 6.3) * 0.5 + Math.sin(t * 25) * 0.42, PUMP: (t) => 1.8 * Math.sqrt(saw(t, 2)) - 0.9, 'OCT UP': (t) => (t < 0.5 ? -0.7 : 0.7), BUILD: (t) => t * 1.8 * hop(t, 4) - 0.9, DROP: (t) => (t < 0.4 ? 0.8 : -0.9),
};
const punchAt = (k, i) => (k === 'b' ? FXB : FXW)[i];
const sign = (g, n, x, y, w, h, lw, c) => { let a = []; const out = () => { if (a.length > 1) curve(g, a, lw, K[c]); a = []; }; for (let j = 0; j <= 40; j++) { const v = SIGN[n](Math.min(0.999, j / 40)); if (v === null) { out(); g.rect(Math.round(x + j / 40 * w), y + h - 3, 1, 2, K[DIM]); continue; } a.push([x + j / 40 * w, y + h / 2 - clamp(v, -1, 1) * h / 2]); } out(); };
function punch(g, S, ui, dt) {                                      // nothing held yet: the map. A key down: the whole landscape under that effect
  if (S.fx.held.size) { live(g, S, { ...ui, spec: 0 }, dt); return; }
  if (ui.see || S.fx.latched.size) T(g, M, 8, ui.see || [...S.fx.latched][0], 26, HOT, { max: 216 }); else { T(g, M, 8, 'FX', 26, HOT); T(g, 66, 5, 'OCT- JUMP BACK', 14, MID, { max: 162 }); T(g, 66, 23, 'OCT+ PAGE LOOP', 14, MID, { max: 162 }); }
  for (const [n, k, i, m, tier] of FAM) {
    const y = k === 'b' ? 45 : 143, a = kx(k, i) - 6, b = kx(k, i + m - 1) + 6, w = T(g, 0, -40, n, 14, 0, { max: 64 }), x = clamp((a + b) / 2 - w / 2, 3, 237 - w); T(g, x, y + tier * 17, n, 14, HOT, { max: 64 }); g.rect(a, y + 36, b - a, 2, K[DIM]); if (!tier) { const cx = Math.round((a + b) / 2) - 1; g.rect(cx, y + 17, 2, 19, K[STRUCT]); }
    for (let j = 0; j < m; j++) { const e = punchAt(k, i + j), q = fxOn(S, e) || e === ui.see, X = kx(k, i + j), low = (i + j) % 2, sy = y + 43 + low * 25, c = clamp(X, 13, 227); if (!low) g.rect(Math.round(X) - 1, sy + 23, 2, 27, K[STRUCT]); sign(g, e, c - 10, sy, 20, 20, q ? 3.4 : 2.2, q ? HOT : INK); }
  }
}
function mutes(g, S, ui) {                                          // a straight string is silent
  const so = ui.soloing, m = S.part < 2 ? S.part : 0; sky(g, so ? 'SOLO' : 'MUTE', ui.say || PARTS[m] + ' DRUMS');
  harp(g, (k, i) => { if (k === 'b') { const on = S.heardD(m, i); return { s: on ? (t) => SHAPE[DRUMS[m][i]]((t * 2) % 1) * (LOWS.has(DRUMS[m][i]) ? -1 : 1) : null, h: on ? INK : DIM, w: 3 }; } if (i < 4) { const on = S.heard(i); return { s: on ? (t) => Math.sin(t * (i < 2 ? 18 : 30)) * 0.9 : null, h: on ? HOT : DIM, w: 4 }; } if (i < 8) return { h: S.solo[i - 4] ? HOT : DIM, w: 4, s: S.solo[i - 4] ? (t) => Math.sin(t * 18) * 0.9 : null }; if (i === 8 || i === 12) return { h: i === 8 && S.quant ? HOT : MID, w: 4 }; return { h: 2, w: 3 }; }, 86, 52, 192, 44);
  [[0, 4, 'PARTS'], [4, 4, 'SOLO'], [8, 1, 'BAR'], [12, 1, 'ALL ON']].forEach(([a, n, t]) => { const x = a * 15, on = a === 8 && S.quant; T(g, n > 1 ? x + 30 : x + 3, 156, t, 14, on ? HOT : MID, { a: n > 1 ? 0.5 : 0, max: 54 }); g.rect(x + 3, 176, n > 1 ? 54 : 9, 3, K[on ? HOT : DIM]); });
}
const COPYK = [['w', 0, 'COPY'], ['w', 2, 'CLEAR'], ['w', 4, 'UNDO', 1], ['w', 6, 'REDO', 1], ['b', 8, 'KEEP A'], ['b', 9, 'KEEP B'], ['w', 15, 'RELOAD']];
const LIVEB = ['MUTE 909', 'MUTE 808', 'FILL', 'MUTE 303A', 'MUTE 303B', 'REPEAT', 'TAPE STOP', 'WASH', 'SCENE A', 'SCENE B', 'TAP'], LINEB = ['OCT DOWN', 'OCT UP', 'REST', 'SLIDE', 'ACCENT', 'SHORTER', 'LONGER', 'CLEAR', 'LOWER', 'HIGHER', 'NEW LINE'], MIXB = ['909', '808', '', '303A', '303B', 'REVERB', 'DELAY', 'SLOT C', 'SLOT D', 'MASTER', 'BUS COMP'], WRITEB = ['NEW LINE', 'MUTATE', 'AUTO', '303A', '303B', '', '', '', '', '', ''], SONGB = ['MUTE 909', 'MUTE 808', 'ADD BAR', 'MUTE 303A', 'MUTE 303B', 'CUT BAR', '', '', 'RECORD', 'ON OFF', 'TO START'];
function keyWord(S, ui, k, i) {
  const pl = ui.place; if (k === 'w') return pl === 'live' ? 'PATTERN ' + (i + 1 + ui.bank * 16) : pl === 'song' ? 'BAR ' + (i + 1) : pl === 'set' ? '' : 'STEP ' + (S.page * 16 + i + 1);
  return pl === 'live' ? LIVEB[i] : pl === 'mix' || pl === 'strip' || pl === 'master' || pl === 'fx' ? MIXB[i] : pl === 'write' ? WRITEB[i] : pl === 'song' ? SONGB[i] : S.part < 2 ? DNAME[DRUMS[S.part][i]] : LINEB[i];
}
function help(g, S, ui) {                                            // hold GLO: what the keys do here; touch anything and it says its name instead of doing it
  T(g, M, 12, ui.say || 'KEYS', 30, HOT, { max: 216 }); T(g, M, 54, ui.say ? ui.why || '' : 'TOUCH ONE TO ASK', 14, MID, { max: 216 }); const l = []; for (let i = 0; i < 11; i++) { const w = keyWord(S, ui, 'b', i); if (w) l.push(['b', i, w.replace('MUTE ', '').replace('TAPE ', ''), i === 3 || i === 4 ? 1 : i === 6 ? 0.8 : 0]); } callouts(g, l, 82, 18, 194, 212);
  harp(g, (k, i) => ({ h: S.held[k].has(i) ? HOT : k === 'b' ? (keyWord(S, ui, k, i) ? INK : STRUCT) : MID, w: S.held[k].has(i) ? 7 : 4 }), 192, 16, 214, 22);
}
function saver(g, S) { sky(g, 'SAVE', S.dirty ? 'LET GO TO SAVE' : 'ALL SAVED'); callouts(g, COPYK, 86, 22, 186, 208); harp(g, (k, i) => ({ h: S.held[k].has(i) ? HOT : COPYK.some((a) => a[0] === k && a[1] === i) ? INK : STRUCT, w: 4 }), 184, 18, 208, 28); }
function song(g, S, ui, dt) {                                        // the night's walk: a ridge per part, height = which pattern, straight = muted
  const o = ui.bar & ~15, b = S.song[ui.bar]; sky(g, 'BAR ' + (ui.bar + 1), (ui.srec ? 'REC ' : '') + 'OF ' + S.song.length + (S.songMode && S.playing ? ' PLAYING' : ''), 0, 0, b.rep > 1 ? 'x' + b.rep : null);
  for (let p = 0; p < 4; p++) { const base = 112 + p * 27, Y = zero(); for (let i = 0; i < 16; i++) { const q = S.song[o + i]; if (!q) { Y.fill(i ? Y[X0 + i * CW - 1] : 0, X0 + i * CW); break; } for (let x = 0; x < CW; x++) Y[X0 + i * CW + x] = q.mute[p] ? 0 : 6 + (q.p[p] % 8) * 2.1; } const D = blur(Y, 1).map((y) => base - y), end = (S.song.length - o >= 16 ? W : X0 + (S.song.length - o) * CW), at = S.songMode && S.playing ? S.songPos - o : -1, c = ui.bar - o; fill(g, D, base, (x) => (Math.floor((x - X0) / CW) === c ? 8 : Math.floor((x - X0) / CW) === at ? 6 : 2), 0, end); wire(g, D, 3, (x) => (Math.floor((x - X0) / CW) === c ? HOT : 9), 0, end); }
  const x = X0 + (ui.bar - o) * CW; g.rect(x, 198, 13, 4, K[HOT]); if (S.songMode && S.playing) dot(g, X0 + (S.songPos - o) * CW + (S.count % 16) / 16 * CW, 200, 4, K[HOT]);
  b.p.forEach((n, p) => T(g, 30 + p * 60, 211, n + 1, 22, b.mute[p] ? DIM : INK, { a: 0.5 }));
}
function settings(g, S, ui, dt) {
  ui.roll = ease(ui.roll, ui.row, dt, 60); for (let k = -3; k <= 3; k++) { const r = Math.round(ui.roll) + k; if (r < 0 || r >= SETTINGS.length || r === ui.row) continue; const y = 108 + (r - ui.roll) * 38 + Math.sign(r - ui.roll) * 24; if (y > 6 && y < 220) T(g, M, y, SETTINGS[r][0], 15, Math.abs(k) > 1 ? STRUCT + 1 : MID, { max: 200 }); }
  g.rect(0, 74, W, 3, K[INK]); g.rect(0, 157, W, 3, K[INK]); T(g, M, 86, SETTINGS[ui.row][0], 20, INK, { max: 212 }); const v = setVal(S, ui.row); T(g, M, 117, v || 'TURN KNOB 1', v ? 30 : 20, HOT, { max: 212 });
}
const QA = { 'SAVE PROJECT': 'SAVE IT ALL?', 'CLEAR PATTERN': 'CLEAR PATTERN?', 'FACTORY RESET': 'ERASE ALL?', PERFORMANCE: 'KEEP THE TAKE?', ABOUT: 'FILAMENT 1' };
function question(g, S, ui) { T(g, 120, 40, QA[SETTINGS[ui.ask][0]] || SETTINGS[ui.ask][0], 26, HOT, { a: 0.5, max: 220 }); T(g, 60, 116, 'YES', 34, INK, { a: 0.5 }); T(g, 180, 116, 'NO', 34, INK, { a: 0.5 }); harp(g, (k, i) => (k === 'w' ? { h: S.held.w.has(i) ? HOT : INK, w: 4, s: i < 8 ? (t) => Math.sin(t * 12 + i) * 0.8 : null } : null), 0, 0, 170, 60); }
function write(g, S, ui, dt) {
  sky(g, S.part > 1 ? partName(S) : '303A', NOTES[S.P[`b${S.part}.root`].v] + ' ' + S.fmt(`b${S.part}.scale`), 0, 0); [0, 1, 2].forEach((i) => g.rrect(191 + i * 14, 12, 7, 24, 3.5, K[i ? DIM : HOT], true)); T(g, W - M, 44, 'NEW', 18, INK, { a: 1 }); strand(g, S, ui, S.part, 196, 106, { page: S.page, key: 'l' + S.part, dt, w: 4, hero: 1, R: range(S, S.part), echo: 0 }); gauges(g, knobs(S, ui));
}
function page(g, S, ui, dt, pl) {
  const q = pg(S, ui, pl), n = PAGES[pl](S).length, i = (ui.pg[pl] || 0) % n; let t = q[0], sub = pl === 'sound' || pl === 'strip' ? (pl === 'sound' && S.part < 2 ? drumName(S) : partName(S)) : '';
  if (pl === 'sound') [t, sub] = [sub, S.part < 2 ? partName(S) + ' ' + t : t]; if (q[1] === 'slot' && i < 6) [t, sub] = [S.fmt(i === 5 ? 'fx.d' : 'fx.c'), t]; if (q[1] === 'insert' && i < 4) [t, sub] = [S.fmt(`m${S.part}.i${i - 1}`), partName(S) + ' ' + t.replace('INSERT', 'SLOT')]; if (pl === 'mix') sub = partName(S) + ' ' + S.fmt(q[2][S.part]); if (q[1] === 'needle') { const d = Math.round((ui.gr || 0) * 14); sub = (d ? '-' : '') + d + ' DB'; };
  PIC[q[1]](g, S, ui, dt); sky(g, t, sub, n, i); if (pl !== 'mix') gauges(g, knobs(S, ui));
}

// ---------------------------------------------------------------- hands
const show = (ui, n, v, p, bi, ms = 1100) => { ui.ro = { n, v, p, bi }; ui.roT = ms; };
const muteNow = (S, ui, f) => { if (S.quant && S.playing) ui.wait.push(f); else f(); };
function mutePart(S, ui, p) { muteNow(S, ui, () => { S.mute[p] ^= 1; }); if (S.quant && S.playing || ui.spec) show(ui, S.quant && S.playing ? 'ON THE NEXT BAR' : S.mute[p] ? 'MUTED' : 'PLAYING', PARTS[p]); }
const punchOn = (S, ui, n, down) => { if (down) { ui.roT = 0; if (!S.fx.held.size) { ui.fxAt = Math.max(0, S.step) % 16; ui.fxT = S.t; } S.fx.held.add(n); } else S.fx.held.delete(n); };
const PIANO = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26];     // the white keys from F; black ones sit exactly where a piano has them
function playNote(S, ui, k, i) { const p = S.part, n = clamp(17 + PIANO[k === 'w' ? i : BLACK_X[i] - 1] + (k === 'b' ? 1 : 0) + 12 * (S.P[`b${p}.oct`].v - 1), 12, 60), s = S.playing ? S.stepOf(p) : ui.cur, e = S.stepAt(p, 0, s); if (S.rec) { e.on = 1; e.note = n; e.len = 1; S.touch(); ui.cur = S.playing ? s : (s + 1) % S.cur(p).m[p].len; } S.level[p] = 0.8; show(ui, 'NOTE', noteName(n)); }
function lineKey(S, ui, i) { const p = S.part, e = S.stepAt(p, 0, ui.cur), f = [() => { e.note = clamp(e.note - 12, 12, 60); }, () => { e.note = clamp(e.note + 12, 12, 60); }, () => { e.on ^= 1; }, () => { e.sld ^= 1; }, () => { e.acc ^= 1; }, () => { e.len = Math.max(1, e.len - 1); }, () => { e.len = Math.min(4, e.len + 1); }, () => S.clearPart(p), () => { e.note = clamp(e.note - 1, 12, 60); }, () => { e.note = clamp(e.note + 1, 12, 60); }, () => S.generate(p)][i]; if (i !== 2 && i !== 7 && i !== 10 && !e.on) e.on = 1; f(); S.touch(); }
function mixKey(S, ui, i, from) { if (i < 5) { const p = [0, 1, -1, 2, 3][i]; if (p < 0) return; if (S.part === p && from === 'mix') ui.place = 'strip'; S.part = p; if (from === 'fx' || from === 'master') ui.place = 'strip'; } else if (i < 9) { ui.place = 'fx'; ui.pg.fx = [0, 1, 4, 5][i - 5]; } else { ui.place = 'master'; ui.pg.master = i === 9 ? 0 : 2; } }
const go = (ui, p) => { ui.place = p; ui.spec = p === 'live' ? ui.spec : 0; ui.copy = 0; };
function tap(n, S, ui) {
  const pl = ui.place, next = (k) => { ui.pg[k] = ((ui.pg[k] || 0) + 1) % PAGES[k](S).length; }; ui.ask = -1;
  if (n === 'HOME') { if (ui.copy) ui.copy = 0; else if (pl === 'live') ui.spec ^= 1; else go(ui, 'live'); } else if (n === 'SEQ') { go(ui, 'steps'); S.page = 0; } else if (n === 'EDIT') { if (pl === 'sound') next('sound'); go(ui, 'sound'); } else if (n === 'LFO') go(ui, pl === 'mix' ? 'strip' : pl === 'strip' ? 'master' : 'mix'); else if (n === 'FX') { if (pl === 'fx') next('fx'); go(ui, 'fx'); }
  else if (n === 'GLO') go(ui, pl === 'set' ? 'live' : 'set'); else if (n === 'ENV') go(ui, 'song'); else if (n === 'ARP') { if (S.part < 2) S.part = 2; go(ui, 'write'); } else if (n === 'SAVE') { S.save(); show(ui, 'PROJECT', 'SAVED'); } else if (n === 'SEL') { S.part = (S.part + 1) % 4; if (pl === 'write' && S.part < 2) S.part = 2; }
}
const BTNW = { FX: ['EFFECTS', 'HOLD: PLAY THEM'], SEL: ['NEXT PART', 'HOLD: MUTES'], ENV: ['SONG', 'HOLD: ACCENTS'], LFO: ['MIXER', 'HOLD: A QUICK LOOK'], EDIT: ['SOUND', 'HOLD: A QUICK LOOK'], GLO: ['SETTINGS', 'HOLD: THIS HELP'], HOME: ['LIVE', 'HOLD: PATTERNS'], SAVE: ['SAVE', 'HOLD: COPY, UNDO'.replace(',', '')], ARP: ['LINE MAKER', 'HOLD: NEW LINE KEYS'], SEQ: ['STEPS', 'HOLD: LENGTH'], PLAY: ['PLAY STOP', ''], REC: ['RECORD', 'KEYS BECOME A PIANO'], 'OCT-': ['16 BACK', ''], 'OCT+': ['16 ON', ''] };
const encWord = (S, ui, e) => ({ SELECT: { live: 'TEMPO', steps: S.part < 2 ? 'WHICH DRUM' : 'WHICH STEP', song: 'WHICH BAR', set: 'WHICH LINE', write: 'ROOT NOTE' }[ui.place] || 'NEXT PAGE', PRESETS: { song: 'BAR REPEATS', write: 'SCALE' }[ui.place] || 'PATTERN', ALGO: 'WHICH PART' })[e] || (() => { const h = ui.hold; ui.hold = null; const k = knobs(S, ui)[+e[1] - 1]; ui.hold = h; return k ? k.full : 'NOTHING HERE'; })();

const proposal = {
  id: 'm2', name: 'FILAMENT', stills: [
    ['A bass note under the lens: hold its key, the knobs bend it', 'play\nwait 900\npress SEL\npress SEL\npress SEQ\nhold w2\nturn K1 7\nturn K3 1\nwait 1400'],
    ['32 patterns as a night sky, a chain as a constellation', 'play\nwait 900\nhold HOME\nwait 200\nhold w1\nhold w6\nwait 300'],
    ['Effects by family: every sign is what it does to the wire', 'play\nwait 900\nhold FX\nwait 400'],
    ['The mixer: four hills, the light inside is the sound', 'play\nwait 900\npress LFO\nwait 1500'],
  ], line: 'One wire of light: what sounds bends it, what is silent lies straight.',
  init(S) { scenes = [SCN.map((id) => S.P[id].v), [104, 116, 100, 100, 100, 100, 104, 64]]; return { place: 'live', spec: 0, hold: null, holdT: 0, used: false, pg: {}, st: null, stPg: 0, cur: 0, bank: 0, aim: -1, copy: 0, first: -1, bar: 0, row: 0, roll: 0, ask: -1, ro: null, roT: 0, big: [1, 0, 0, 0], am: {}, Y: {}, fxAt: 0, fxT: 0, hitR: 999, see: '', soloing: 0, say: '', why: '', wait: [], lb: 0, srec: 0, et: {} }; },
  frame(g, S, ui, dt) {
    if (ui.place === 'write' && S.part < 2) S.part = 2; K = ramps[S.set[14] % ramps.length]; g.noclip(); g.cls(K[0]); const bar = Math.floor(S.count / 16);
    if (bar !== ui.lb) { ui.wait.splice(0).forEach((f) => f()); if (ui.srec && S.playing && bar > 0) { S.song[Math.min(191, ui.bar)] = { p: [...S.pat], mute: [...S.mute], rep: 1 }; ui.bar = Math.min(191, ui.bar + 1); S.song[ui.bar] ??= { p: [...S.pat], mute: [...S.mute], rep: 1 }; } if (S.songMode && S.playing) S.mute = [...S.song[S.songPos].mute]; ui.lb = bar; }
    const l = layerOf(S, ui), pl = placeOf(S, ui), key = l + pl + ui.spec + (ui.st ? 'h' : ''); if (key !== ui.key) { if (!ui.st) delete ui.Y.held; ui.key = key; }
    if (ui.ask >= 0) question(g, S, ui); else if (ui.st && (S.t - ui.st.t > 200 || ui.st.used)) held(g, S, ui, dt); else if (l === 'FX') punch(g, S, ui, dt); else if (l === 'HOME' || ui.copy) patterns(g, S, ui); else if (l === 'SEL') mutes(g, S, ui); else if (l === 'GLO') help(g, S, ui); else if (l === 'SAVE') saver(g, S); else if (l === 'ENV') steps(g, S, ui, dt, 'ACCENT'); else if (l === 'SEQ') { steps2(g, S, ui, dt); }
    else if (l === 'ARP') { sky(g, 'NEW LINE', S.part > 1 ? partName(S) : '303A'); callouts(g, [['b', 0, 'NEW LINE'], ['b', 1, 'MUTATE'], ['b', 2, 'AUTO']], 96, 26, 186, 208); harp(g, (k, i) => ({ h: k === 'b' && i < 3 ? HOT : STRUCT, w: 4 }), 184, 18, 208, 28); }
    else if (pl === 'live') live(g, S, ui, dt); else if (pl === 'steps') steps(g, S, ui, dt); else if (pl === 'song') song(g, S, ui, dt); else if (pl === 'set') settings(g, S, ui, dt); else if (pl === 'write') write(g, S, ui, dt); else page(g, S, ui, dt, pl);
    if (ui.roT > 0 && ui.ro) { ui.roT -= dt; if (l !== 'GLO' && pl !== 'set') { g.rect(0, 0, W, ui.ro.p === undefined ? 76 : 86, K[0]); readout(g, { ...ui.ro, v: typeof ui.ro.v === 'function' ? ui.ro.v() : ui.ro.v, p: typeof ui.ro.p === 'function' ? ui.ro.p() : ui.ro.p }); } }
  },
  btn(n, down, S, ui) {
    if (n === 'PLAY') { if (!down) return; if (ui.hold === 'GLO') { ui.say = 'PLAY STOP'; ui.why = ''; return; } if (ui.place === 'song' && !S.playing && !ui.srec) { S.songMode = 1; S.songPos = ui.bar; S.pat = [...S.song[ui.bar].p]; S.mute = [...S.song[ui.bar].mute]; } else if (S.playing) S.songMode = 0; S.play(); ui.lb = 0; return; }
    if (down && ui.hold && ui.hold !== n) {                          // a second button while one is held
      const h = ui.hold; ui.used = true; if (h === 'GLO') { [ui.say, ui.why] = BTNW[n]; return; } if (h === 'FX') { if (n === 'SAVE') { if (S.fx.held.size) S.fx.held.forEach((x) => S.fx.latched.add(x)); else S.fx.latched.clear(); } else if (n === 'REC') { S.perfRec ^= 1; show(ui, 'RECORD MOVES', S.perfRec ? 'ON' : 'OFF'); } else if (n === 'OCT-') punchOn(S, ui, 'JUMP BACK', true); else if (n === 'OCT+') punchOn(S, ui, 'PAGE LOOP', true); return; }
      if (h === 'HOME' && n === 'SAVE') { ui.copy = 1; return; } if (h === 'HOME' && n[0] === 'O') { ui.bank = n === 'OCT+' ? 1 : 0; return; } if (h === 'SEL' && n[0] === 'O') { ui.soloing = n === 'OCT+' ? 1 : 0; return; }
    }
    if (n === 'REC') { if (down && ui.place === 'song') { ui.srec ^= 1; S.songMode = 0; show(ui, 'RECORD SONG', ui.srec ? 'ON' : 'OFF'); } else if (down) S.rec = !S.rec; return; }
    if (n[0] === 'O') { if (!down) { S.fx.held.delete('JUMP BACK'); S.fx.held.delete('PAGE LOOP'); return; } const d = n === 'OCT+' ? 1 : -1; if (ui.place === 'live') { ui.bank = d > 0 ? 1 : 0; show(ui, 'WHITE KEYS', ui.bank ? '17-32' : '1-16'); } else if (ui.place === 'song') ui.bar = clamp(ui.bar + 16 * d, 0, S.song.length - 1); else if (S.rec && S.part > 1) { S.turn(`b${S.part}.oct`, d); show(ui, 'OCTAVE', S.fmt(`b${S.part}.oct`)); } else { const m = S.cur(S.part).m[S.part].len; S.page = clamp(S.page + d, 0, Math.ceil(m / 16) - 1); ui.cur = S.page * 16; show(ui, 'STEPS', `${S.page * 16 + 1}-${S.page * 16 + 16}`); } return; }
    if (down) { if (!ui.hold) { ui.hold = n; ui.roT = 0; ui.holdT = S.t; ui.used = false; ui.first = -1; ui.say = ui.why = ''; ui.soloing = 0; } return; }
    if (n === ui.hold) { ui.hold = null; if (!ui.used && S.t - ui.holdT < 400) tap(n, S, ui); if (n === 'FX') S.fx.held.clear(); ui.see = ''; ui.say = ''; }
  },
  key(k, i, down, S, ui) {
    const h = ui.hold, w = k === 'w', p = S.part, pl = placeOf(S, ui); if (down) ui.used = true;
    if (h === 'GLO') { if (down) { ui.say = keyWord(S, ui, k, i) || 'NOTHING HERE'; ui.why = ''; } return; }
    if (ui.ask >= 0) { if (down && w) { if (i < 8) { const a = SETTINGS[ui.ask][0]; if (a === 'SAVE PROJECT') S.save(); else if (a === 'CLEAR PATTERN') [0, 1, 2, 3].forEach((q) => S.clearPart(q)); else if (a === 'FACTORY RESET') for (const id in S.P) S.reset(id); show(ui, a, 'DONE'); } ui.ask = -1; } return; }
    if (h === 'FX') { const n = punchAt(k, i); if (n) { ui.see = ''; punchOn(S, ui, n, down); } return; }
    if (ui.copy && w) { if (down) { S.copyPat(S.pat[0], i + ui.bank * 16); show(ui, 'COPIED TO', i + 1 + ui.bank * 16); ui.copy = 0; } return; }
    if (h === 'HOME') { if (!down) { if (w && ui.first === i) ui.first = -1; return; } if (w) { const n = i + ui.bank * 16; if (ui.first >= 0 && S.held.w.has(ui.first)) { const a = ui.first + ui.bank * 16; S.queue(Math.min(a, n)); S.chain = [Math.min(a, n), Math.max(a, n)]; } else { ui.first = i; S.queue(n, ui.aim); } } else { const q = [0, 1, -1, 2, 3][i] ?? -1; ui.aim = ui.aim === q ? -1 : q; } return; }
    if (h === 'SEL') { if (!down) return; if (!w) { const m = p < 2 ? p : 0, a = ui.soloing ? S.dsolo : S.dmute; muteNow(S, ui, () => { a[m][i] ^= 1; }); ui.say = DNAME[DRUMS[m][i]]; } else if (i < 4) { muteNow(S, ui, () => { S.mute[i] ^= 1; }); ui.say = PARTS[i]; } else if (i < 8) { S.solo[i - 4] ^= 1; ui.say = PARTS[i - 4] + ' ALONE'; } else if (i === 8) { S.quant ^= 1; ui.say = S.quant ? 'WAITS FOR THE BAR' : 'AT ONCE'; } else if (i === 12) { S.mute.fill(0); S.solo.fill(0); S.dmute.forEach((r) => r.fill(0)); S.dsolo.forEach((r) => r.fill(0)); ui.say = 'EVERYTHING ON'; } return; }
    if (h === 'SAVE') { if (!down) return; const a = COPYK.find((q) => q[0] === k && q[1] === i)?.[2]; if (!a) return; if (a === 'COPY') { ui.copy = 1; return; } if (a === 'CLEAR') S.clearPart(p); else if (a === 'UNDO') S.undo(); else if (a === 'REDO') S.redo(); else if (a === 'RELOAD') for (const id in S.P) S.reset(id); else grab(S, a === 'KEEP A' ? 0 : 1); show(ui, 'DONE', a); return; }
    if (h === 'ARP') { if (!down) return; if (p < 2) S.part = 2; if (!w && i === 0) S.generate(S.part); else if (!w && i === 1) S.mutate(S.part); else if (!w && i === 2) { const m = S.P[`b${S.part}.mut`]; m.v = (m.v + 1) % 6; show(ui, 'AUTO MUTATE', S.fmt(m.id)); } return; }
    if (h === 'ENV') { if (down && w) S.accent(p, S.page * 16 + i); return; }
    if (h === 'SEQ') { if (down && w) { S.cur(p).m[p].len = S.page * 16 + i + 1; S.touch(); show(ui, 'LENGTH', S.cur(p).m[p].len); } return; }
    if (pl === 'live') {
      if (w) { if (down) S.queue(i + ui.bank * 16); return; } if (i === 2) { S.fill = down ? 1 : 0; return; } if (i > 4 && i < 8) { punchOn(S, ui, ['REPEAT', 'TAPE STOP', 'REV WASH'][i - 5], down); return; } if (!down) return;
      if (i < 5) mutePart(S, ui, [0, 1, 0, 2, 3][i]); else if (i < 10) { S.P.xf.v = i === 8 ? 0 : 127; morph(S); show(ui, 'SCENE', i === 8 ? 'A' : 'B', S.norm('xf')); } else { S.tap(); show(ui, 'TEMPO', S.P.bpm.v); } return;
    }
    if (pl === 'mix' || pl === 'strip' || pl === 'master' || pl === 'fx') { if (!w && down) { if (h) S.part = [0, 1, p, 2, 3][i] ?? p; else mixKey(S, ui, i, pl); return; } if (pl !== 'mix' || !w) { if (!w) return; } }
    if (pl === 'song') { if (!down) return; if (w) { ui.bar = clamp((ui.bar & ~15) + i, 0, S.song.length - 1); } else { const b = S.song[ui.bar]; if ([0, 1, 3, 4].includes(i)) b.mute[[0, 1, 0, 2, 3][i]] ^= 1; else if (i === 2 && S.song.length < 192) { S.song.splice(ui.bar + 1, 0, structuredClone(b)); ui.bar++; } else if (i === 5 && S.song.length > 1) { S.song.splice(ui.bar, 1); ui.bar = Math.min(ui.bar, S.song.length - 1); } else if (i === 8) { ui.srec ^= 1; } else if (i === 9) S.songMode ^= 1; else if (i === 10) ui.bar = 0; S.touch(); } return; }
    if (pl === 'set') return;
    if (pl === 'write' && !w) { if (down) { if (i === 0) S.generate(p); else if (i === 1) S.mutate(p); else if (i === 2) { const m = S.P[`b${p}.mut`]; m.v = (m.v + 1) % 6; show(ui, 'AUTO MUTATE', S.fmt(m.id)); } else if (i < 5) S.part = i - 1; } return; }
    if (S.rec && p > 1) { if (down) playNote(S, ui, k, i); return; }
    if (!w) { if (!down) return; if (p < 2) { S.drum[p] = i; S.dlev[p][i] = 1; if (S.rec && S.playing) { S.stepAt(p, i, S.drumStep(p, i)).on = 1; S.touch(); } } else lineKey(S, ui, i); return; }
    const s = S.page * 16 + i; if (s >= Math.max(16, S.cur(p).m[p].len)) return; const e = S.stepAt(p, S.drum[p], s);   // white key: a tap toggles the step, a hold opens it
    if (down) { ui.cur = s; ui.st = { s, t: S.t, was: e.on, used: 0 }; if (!e.on) S.toggleStep(p, S.drum[p], s); delete ui.Y.held; } else if (ui.st && ui.st.s === s) { if (ui.st.was && !ui.st.used && S.t - ui.st.t < 300) S.toggleStep(p, S.drum[p], s); ui.st = null; }
  },
  turn(e, d, S, ui) {
    const h = ui.hold, pl = placeOf(S, ui), fast = S.t - (ui.et[e] ?? -999) < 45; ui.et[e] = S.t; ui.used = true;
    if (h === 'GLO') { ui.say = encWord(S, ui, e); ui.why = e[0] === 'K' ? 'KNOB ' + e[1] : ''; return; }
    if (e[0] === 'K') { const k = knobs(S, ui)[+e[1] - 1]; if (!k) return; if (ui.st) ui.st.used = 1; k.turn(d, fast); if (S.rec && S.playing && k.id && !ui.st && /^[db]\d/.test(k.id)) { const s = S.part < 2 ? S.drumStep(S.part, S.drum[S.part]) : S.stepOf(S.part), e = S.stepAt(S.part, S.drum[S.part], s); if (e.lock) delete e.lock[k.id.split('.').pop()]; S.lock(S.part, S.drum[S.part], s, k.id, 0); } if (pl !== 'set') show(ui, k.full, k.val, k.p, k.bi); if (pl === 'mix') { S.part = +e[1] - 1; ui.ro.n = PARTS[S.part] + ' ' + k.full; } return; }
    if (e === 'ALGO') { S.part = pl === 'write' ? (S.part === 2 ? 3 : 2) : clamp(S.part + d, 0, 3); show(ui, 'PART', partName(S)); return; }
    if (e === 'PRESETS') { if (pl === 'write') { S.turn(`b${S.part}.scale`, d); show(ui, 'SCALE', S.fmt(`b${S.part}.scale`)); } else if (pl === 'song') { const b = S.song[ui.bar]; b.rep = clamp(b.rep + d, 1, 16); show(ui, 'PLAY THIS BAR', b.rep + ' x'); } else { const n = clamp((S.next[S.part] >= 0 ? S.next[S.part] : S.pat[S.part]) + d, 0, 31); S.queue(n); } return; }
    if (h === 'FX') { const l = [...FXB, ...FXW]; ui.see = l[(l.indexOf(ui.see) + d + l.length) % l.length]; return; }
    if (ui.st) { ui.st.used = 1; ui.stPg = (ui.stPg + d + 12) % 12; return; }
    if (pl === 'live') { S.turn('bpm', d); show(ui, 'TEMPO', () => S.fmt('bpm'), () => S.norm('bpm')); } else if (pl === 'steps') { if (S.part < 2) S.drum[S.part] = clamp(S.drum[S.part] + d, 0, 10); else ui.cur = clamp(ui.cur + d, 0, S.cur(S.part).m[S.part].len - 1); S.page = S.part < 2 ? S.page : ui.cur >> 4; } else if (pl === 'song') ui.bar = clamp(ui.bar + d, 0, S.song.length - 1); else if (pl === 'set') ui.row = clamp(ui.row + d, 0, SETTINGS.length - 1); else if (pl === 'write') { S.turn(`b${S.part}.root`, d); show(ui, 'ROOT', S.fmt(`b${S.part}.root`)); } else { const n = PAGES[pl](S).length; ui.pg[pl] = clamp((ui.pg[pl] || 0) % n + d, 0, n - 1); }
  },
  lights(S, ui) {
    const w = Array(16).fill(0), b = Array(11).fill(0), pl = placeOf(S, ui), h = ui.hold, p = S.part, btn = { PLAY: S.playing ? 1 : 0.4, REC: S.rec || ui.srec ? 1 : 0.4 }; for (const n of BUTTONS) btn[n] ??= 0.4; btn[{ live: 'HOME', steps: 'SEQ', sound: 'EDIT', mix: 'LFO', strip: 'LFO', master: 'LFO', fx: 'FX', song: 'ENV', set: 'GLO', write: 'ARP' }[ui.place]] = 1; if (h) btn[h] = 1; if (S.set[12] === 2) return { w, b, btn: {} };
    if (ui.ask >= 0) { w.fill(1, 0, 8); w.fill(0.4, 8); } else if (h === 'FX') { for (let i = 0; i < 16; i++) w[i] = fxOn(S, FXW[i]) ? 1 : 0.4; for (let i = 0; i < 11; i++) b[i] = fxOn(S, FXB[i]) ? 1 : 0.4; }
    else if (h === 'SEL') { for (let i = 0; i < 11; i++) b[i] = S.heardD(p < 2 ? p : 0, i) ? 1 : 0; for (let i = 0; i < 4; i++) { w[i] = S.heard(i) ? 1 : 0; w[i + 4] = S.solo[i] ? 1 : 0.4; } w[8] = S.quant ? 1 : 0.4; w[12] = 0.4; } else if (h === 'SAVE') COPYK.forEach(([k, i]) => { (k === 'w' ? w : b)[i] = 0.4; });
    else if (pl === 'live' || h === 'HOME' || ui.copy) { for (let i = 0; i < 16; i++) { const n = i + ui.bank * 16; w[i] = S.next.includes(n) ? 2 : S.pat.includes(n) ? 1 : S.empty(n) ? 0 : 0.4; } [0, 1, 3, 4].forEach((k, q) => { b[k] = h === 'HOME' ? (ui.aim === q ? 1 : 0.4) : S.heard(q) ? 1 : 0; }); if (h !== 'HOME') for (const k of [2, 5, 6, 7, 8, 9, 10]) b[k] = S.held.b.has(k) ? 1 : 0.4; }
    else if (pl === 'song') { for (let i = 0; i < 16; i++) { const n = (ui.bar & ~15) + i; w[i] = n === ui.bar ? 1 : n < S.song.length ? 0.4 : 0; } b.fill(0.4, 0, 6); b.fill(0.4, 8); } else if (pl === 'set') return { w, b, btn };
    else { const L = S.cur(p).m[p].len, at = S.playing ? S.stepOf(p) : -1; for (let i = 0; i < 16; i++) { const s = S.page * 16 + i; if (s < Math.max(L, 16)) { const e = S.stepAt(p, S.drum[p], s); w[i] = s === at ? (e.on ? 0.4 : 1) : e.on ? 1 : 0; if (h === 'ENV') w[i] = (p < 2 ? S.cur(p).acc[p][s] : e.acc) ? 1 : 0; } } for (let i = 0; i < 11; i++) b[i] = pl === 'steps' || pl === 'sound' ? (p < 2 ? (i === S.drum[p] ? 1 : S.dlev[p][i] > 0.5 ? 1 : 0.4) : 0.4) : pl === 'write' ? (i < 5 ? 0.4 : 0) : MIXB[i] ? 0.4 : 0; }
    return { w, b, btn };
  },
  relabel: { FX: 'EFFECTS', SEL: 'PART / MUTE', ENV: 'SONG / ACC', LFO: 'MIX', EDIT: 'SOUND', GLO: 'SETUP / ASK', HOME: 'LIVE', SAVE: 'SAVE / COPY', ARP: 'LINE MAKER', SEQ: 'STEPS', PLAY: 'PLAY STOP', REC: 'RECORD', 'OCT-': '16 BACK', 'OCT+': '16 ON', SELECT: 'TEMPO / PAGE', PRESETS: 'PATTERN', ALGO: 'PART', K1: 'FILTER', K2: 'PUMP', K3: 'SWING', K4: 'SCENE A > B' },
  coverage: [
    ['play / stop, record', 'PLAY, REC'], ['switch pattern (32)', 'LIVE: white key; OCT+ / OCT- for 17-32 / 1-16; or PRESETS'], ['pattern for one part', 'hold HOME, black key picks the part, white key the pattern'], ['chain patterns', 'hold HOME, hold the first white key, press the last'],
    ['mute a part', 'LIVE: black 1 2 = 909 808, black 4 5 = 303A 303B'], ['solo a part', 'hold SEL + white 5-8'], ['mute single drums', 'hold SEL + black key'], ['solo single drums', 'hold SEL, tap OCT+, black key'], ['choose part', 'SEL, or ALGORITHM'], ['tempo', 'LIVE: SELECT'], ['tap tempo', 'LIVE: black 11'], ['swing', 'LIVE: KNOB 3'], ['master filter', 'LIVE: KNOB 1'], ['PUMP', 'LIVE: KNOB 2'], ['FILL', 'LIVE: hold black 3'],
    ['punch-ins (all 29 the model names)', 'hold FX + any key; OCT- = JUMP BACK, OCT+ = PAGE LOOP. REPEAT, TAPE STOP and REVERB WASH also straight on LIVE: black 6 7 8'], ['REPEAT length, amount, aim at a part', 'while one is held: KNOB 3, KNOB 2, KNOB 4'], ['read their names without playing them', 'hold FX, turn SELECT'], ['latch', 'hold FX + key, press SAVE; again to let go'], ['QUANTISE mutes', 'hold SEL + white 9'], ['scenes A / B', 'LIVE: black 9, 10; keep one: hold SAVE + the same key'], ['crossfader', 'LIVE: KNOB 4'], ['RELOAD', 'hold SAVE + white 16'], ['perform-record', 'hold FX, press REC'], ['big live spectrum', 'HOME again on LIVE; every LIVE key and knob still works'],
    ['drum steps', 'SEQ; black key = drum, white key = step'], ['pages of 16 up to 64', 'OCT- / OCT+ on STEPS'], ['accent', 'hold ENV + white key'], ['303 pitch, length, slide, accent', 'hold the step: KNOB 1 2 3 4; or black keys act on the last step touched'], ['octave, tie, rest', 'black 1 2; length over 1; black 3'], ['play and record from the keys', 'REC on STEPS: the keys are a piano from F, OCT shifts it; drums: black keys'], ['velocity, trig condition, ratchet, micro-timing', 'hold the step: KNOB 1 2 3 4 (303: SELECT for this page)'], ['parameter locks', 'hold the step, SELECT to THIS HIT / THIS NOTE'], ['ratchet ramp and pitch', 'hold the step, SELECT to ROLL'], ['own length per drum', 'hold SEQ, KNOB 4'], ['part length, rate, direction, transpose', 'hold SEQ: KNOB 1 (or white key), 2, 3, 4'], ['copy, clear, undo, redo', 'hold SAVE: white 1 3 5 7; copy a pattern: hold HOME + SAVE'], ['TB-3PO: new line, mutate, auto', 'ARP: black 1 2 3; from anywhere: hold ARP'], ['density, accents, slides, octaves', 'ARP: KNOB 1-4'], ['root, scale', 'ARP: SELECT, PRESETS'],
    ['drum sound, drive, distortion', 'EDIT: KNOB 1-4, SELECT or EDIT again for more; hold EDIT for a quick look'], ['303 sound, all 13', 'EDIT, four pages'], ['knob-motion recording', 'REC on, playing: every knob you turn on STEPS or SOUND is kept'], ['level, pan, sends, bus B', 'LFO: one value for all four parts, KNOB 1-4; SELECT picks which'], ['EQ, low cut, bells, comp, drive, inserts', 'LFO again (strip): five pages'], ["every drum's level, pan, reverb, delay", 'EDIT, page PLACE'], ['meters', 'the light inside each hill of the mixer'], ['master drive, comp, pump, filter', 'LFO a third time, or black 10 in the mixer'], ['bus compressor and needle', 'black 11 in the mixer'],
    ['reverb, delay, slots C and D', 'FX, then SELECT or FX again; in the mixer black 6-9'], ['return levels', 'the LEVEL knob of each effect'], ['song', 'ENV: white key = bar, KNOB 1-4 = pattern per part, black 1 2 4 5 = mutes, black 3 / 6 = add / cut a bar, PRESETS = repeats, PLAY plays it'], ['record a song by playing', 'ENV, REC, PLAY, then play on LIVE'], ['settings', 'GLO: SELECT, KNOB 1'], ['save, autosave', 'SAVE; settings'], ['yes / no', 'left half of the white keys = yes, right half = no'], ['what does this do', 'hold GLO and touch anything: it says its name and does nothing'], ['big readout', 'any knob'],
  ],
  tour: [
    { title: 'One wire of light', say: 'Four parts, four ridges in the dark, each edged by a wire of light. A kick cuts a gorge, a hat is a crag, a bass note a mesa. The moon is the pattern: full means the bar is over.', do: 'play\nwait 4200' },
    { title: 'Mute the 303A', say: 'One key, and its wire goes straight. Straight always means silent.', do: 'key b3\nwait 2600\nkey b3\nwait 1400' },
    { title: 'Sweep the master filter', say: 'Knob 1. Low-pass rounds every corner off; high-pass takes the weight out.', do: 'turn K1 -8\nwait 300\nturn K1 -8\nwait 900\nturn K1 8\nwait 200\nturn K1 8\nwait 300\nturn K1 9\nwait 1000\nturn K1 -9\nwait 1500' },
    { title: 'Hold a beat repeat', say: 'Black key 6. The bar becomes one slice, again and again. Knob 3 makes the slice shorter; let go and the beat is back.', do: 'hold b5\nwait 1400\nturn K3 -1\nwait 1500\nlet b5\nwait 1200' },
    { title: 'Write a clap', say: 'SEQ, then the black key of the clap, then a white key for the step. The wire below is the rest of the kit.', do: 'press SEQ\nwait 700\nkey b6\nwait 900\nkey w10\nwait 700\nkey w15\nwait 1800' },
    { title: 'Bend a 303 note', say: 'Hold a step and it comes under the lens. Knob 1 lifts the pitch, knob 3 slides it into the next note.', do: 'press SEL\npress SEL\nwait 900\nhold w2\nwait 700\nturn K1 7\nwait 1300\nturn K3 1\nwait 1500\nlet w2\nwait 1800' },
    { title: 'Delay on the 303A', say: 'The mixer is one ridge with four hills. Page to DELAY and knob 3 is the third hill, the 303A. Then the echo itself.', do: 'press LFO\nwait 900\nturn SELECT 3\nwait 900\nturn K3 -40\nwait 900\nturn K3 40\nwait 1500\npress FX\nwait 300\npress FX\nwait 1200\nturn K2 6\nwait 1700' },
    { title: 'Ask it anything', say: 'Hold GLO: words hang from the keys. Touch a key or knob and it says what it is, without doing it.', do: 'press HOME\nwait 600\nhold GLO\nwait 1600\nkey b7\nwait 1000\nturn K4 1\nwait 1200\nlet GLO\nwait 500' },
    { title: 'All the effects at once', say: 'Hold FX: the keys stand in families, REPEAT, TAPE, FILTER, KILL, with a sign for each. Hold one and the whole land bends the way the sound does.', do: 'hold FX\nwait 1200\nhold w9\nwait 1200\nlet w9\nhold b0\nwait 1200\nlet b0\nlet FX\nwait 1200' },
  ],
};
proposal.specimen = specimen;
export default proposal;
function steps2(g, S, ui, dt) { sky(g, 'LENGTH', S.part < 2 ? partName(S) + ' ' + drumName(S) : partName(S), 0, 0, S.cur(S.part).m[S.part].len); strand(g, S, ui, S.part, S.part < 2 ? 128 : 192, 96, { page: S.page, key: 'len' + S.part, dt, w: 4, echo: 0, hero: 1 }); const e = X0 + clamp(S.cur(S.part).m[S.part].len - S.page * 16, 0, 16) * CW; g.rect(clamp(e - 3, 0, 236), 88, 4, 108, K[HOT]); gauges(g, seqKnobs(S)); }
export function specimen(g) { K = ramps[0]; g.noclip(); g.cls(K[0]); T(g, 66, 18, '0', 132, HOT, { a: 0.5, w: 13 }); T(g, 176, 18, '8', 132, INK, { a: 0.5, w: 13 }); T(g, 120, 186, '0 8 6 3 B 5 S 1 I', 26, HOT, { a: 0.5, max: 224 }); }
