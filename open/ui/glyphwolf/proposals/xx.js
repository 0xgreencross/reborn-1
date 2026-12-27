// SLEEVE NOTES (xx): every pattern is a record sleeve you can play. Solid = it sounds, hollow = it is silent.
import { W, H, hex, mix, clamp } from '../core/px.js';
import { PARTS, DRUMS, DNAME, BUTTONS, BLACK_X, NOTES, CONDS, RATCH, SETTINGS, noteName } from '../core/model.js';

// ---- colour: eight sleeve stocks (ground, tone, playhead, shadow), one ink per part, chalk for words, INKY for words on ink
const STOCK = [['#00564A', '#006A5A', '#128573', '#00332D'], ['#223A9C', '#2E49B2', '#4A66CE', '#13225F'], ['#7A1238', '#8E1D47', '#AF3763', '#470820'], ['#5C5200', '#6E6305', '#8B7F1C', '#353000'],
  ['#005C80', '#007098', '#1E93BD', '#00364C'], ['#6E3108', '#864012', '#AB5E2B', '#3F1A02'], ['#3C4650', '#4D5964', '#6F7E8B', '#20272E'], ['#6A1A74', '#7F2A8A', '#A34FAE', '#3C0A43']].map((r) => r.map(hex));
const INK = ['#FF5436', '#FFC414', '#FFA3CB', '#93E2F8'].map(hex), CHALK = hex('#F4F7F0'), INKY = hex('#0A1A1A');
const STEPS = [0.5, 0.667, 1, 1.333, 1.5, 2, 2.667, 3, 4, 5.333, 6, 8, 12];            // delay times, in steps
const REPN = [16, 8, 4, 2, 1, 1, 1, 1];                                                // REPEAT lengths, in columns
const isDrum = (p) => p < 2;

// ---- type: one alphabet cut from round-cornered blocks, rasterised at any size with 4 x 4 coverage (2-bit glyphs on the FM-1)
const FONTS = new Map(), SS = 4;
function glyph(ch, H0, W0, T) {
  let w = ch === ' ' ? W0 * 0.5 : ',.:!'.includes(ch) ? T * 1.15 : ch === '1' ? W0 * 0.62 : ch === 'I' ? T * 1.1 : 'MW'.includes(ch) ? W0 * 1.35 : ch === '-' ? W0 * 0.7 : H0 < 28 && 'EFLT'.includes(ch) ? W0 * 0.88 : ch === '/' ? W0 * 0.7 : W0;
  if (H0 === 14 && '0689'.includes(ch)) w += 1;                                                 // round digits get a wider hole at tag size
  w = Math.max(1, Math.round(w)); const N = (w * SS) | 0, M = H0 * SS, m = new Uint8Array(N * M), R = Math.min(w, W0) * 0.48, r = Math.max(0, R - T), t = T / 2, up = Math.round(H0 / 2 - t), mid = up + t;
  const rr = (x, y, a, b, c, v = 1) => { for (let j = Math.max(0, Math.round(y * SS)); j < Math.min(M, Math.round((y + b) * SS)); j++) for (let i = Math.max(0, Math.round(x * SS)); i < Math.min(N, Math.round((x + a) * SS)); i++) { const px = (i + 0.5) / SS - x, py = (j + 0.5) / SS - y, q = (py < b / 2 ? 0 : 2) + (px < a / 2 ? 0 : 1), k = c ? Math.min(c[q], a / 2, b / 2) : 0, dx = Math.min(px, a - px), dy = Math.min(py, b - py); if (k && dx < k && dy < k && Math.hypot(k - dx, k - dy) > k) continue; m[j * N + i] = v; } };
  const pl = (pts, v = 1) => { for (let j = 0; j < M; j++) for (let i = 0; i < N; i++) { const x = (i + 0.5) / SS, y = (j + 0.5) / SS; let o = false; for (let k = 0, l = pts.length - 1; k < pts.length; l = k++) { const a = pts[k], b = pts[l]; if ((a[1] > y) !== (b[1] > y) && x < (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]) + a[0]) o = !o; } if (o) m[j * N + i] = v; } };
  const bowl = (x, y, a, b, c) => { rr(x, y, a, b, c); rr(x + T, y + T, a - 2 * T, b - 2 * T, c.map((q) => Math.max(0, q - T)), 0); };          // corners: tl tr bl br
  const bar = (y) => rr(0, Math.round(y), w, T), stem = (x, y = 0, b = H0) => rr(Math.round(x), y, T, b), d = T * 1.18, low = Math.round(H0 * 0.6), F = {
    A: () => { rr(0, 0, w, H0, [R, R, 0, 0]); rr(T, T, w - 2 * T, H0, [r, r, 0, 0], 0); bar(H0 * 0.55); }, B: () => { bowl(0, 0, w * 0.93, mid + t, [0, R, 0, R * 0.7]); bowl(0, up, w, H0 - up, [0, R, 0, R]); },
    C: () => { bowl(0, 0, w, H0, [R, R, R, R]); rr(w - T, H0 * 0.33, T, H0 * 0.34, 0, 0); }, D: () => bowl(0, 0, w, H0, [0, R, 0, R]), E: () => { stem(0); bar(0); bar(H0 - T); rr(0, up, w * 0.86, T); }, F: () => { stem(0); bar(0); rr(0, up, w * 0.86, T); },
    G: () => { bowl(0, 0, w, H0, [R, R, R, R]); rr(w - T, H0 * 0.3, T, up + t * 0.6 - H0 * 0.3, 0, 0); rr(w * 0.52, up + t * 0.6, w * 0.48, T); }, H: () => { stem(0); stem(w - T); bar(up); }, I: () => stem((w - T) / 2), J: () => { bowl(0, 0, w, H0, [0, 0, R, R]); rr(0, 0, w - T, low, 0, 0); },
    K: () => { stem(0); pl([[w - d * 1.15, 0], [w, 0], [T + d * 0.7, mid], [w, H0], [w - d * 1.15, H0], [T * 0.6, mid]]); stem(0); }, L: () => { stem(0); bar(H0 - T); }, M: () => { stem(0); stem(w - T); pl([[0, 0], [d, 0], [w / 2, H0 * 0.42], [w - d, 0], [w, 0], [w, T * 0.4], [w / 2, H0 * 0.72], [0, T * 0.4]]); },
    N: () => { stem(0); stem(w - T); pl([[0, 0], [d, 0], [w, H0], [w - d, H0]]); }, O: () => bowl(0, 0, w, H0, [R, R, R, R]), P: () => { bowl(0, 0, w, H0 * 0.62, [0, R, 0, R]); stem(0); }, Q: () => { bowl(0, 0, w, H0, [R, R, R, 0]); pl([[w * 0.45, H0 * 0.62], [w * 0.45 + d, H0 * 0.62], [w, H0], [w - d, H0]]); },
    R: () => { bowl(0, 0, w, H0 * 0.6, [0, R, 0, R]); stem(0); pl([[w * 0.38, H0 * 0.55], [w * 0.38 + d, H0 * 0.55], [w, H0], [w - d, H0]]); }, S: () => { const q = R * 0.95; bowl(0, 0, w, mid + t, [q, q, q, 0]); rr(w - T, H0 * 0.3, T, up - H0 * 0.3, 0, 0); const g = m.slice(); m.fill(0); bowl(0, up, w, H0 - up, [0, q, q, q]); rr(0, mid + t, T, H0 * 0.7 - mid - t, 0, 0); g.forEach((v, i) => { if (v) m[i] = 1; }); rr(T * 0.6, up, w - T * 1.2, T); },
    T: () => { bar(0); stem((w - T) / 2); }, U: () => { bowl(0, -T, w, H0 + T, [0, 0, R, R]); }, V: () => pl([[0, 0], [d, 0], [w / 2, H0 * 0.74], [w - d, 0], [w, 0], [w / 2 + d * 0.52, H0], [w / 2 - d * 0.52, H0]]), W: () => { stem(0); stem(w - T); pl([[0, H0], [d, H0], [w / 2, H0 * 0.58], [w - d, H0], [w, H0], [w, H0 - T * 0.4], [w / 2, H0 * 0.28], [0, H0 - T * 0.4]]); },
    X: () => { pl([[0, 0], [d, 0], [w, H0], [w - d, H0]]); pl([[w - d, 0], [w, 0], [d, H0], [0, H0]]); }, Y: () => { pl([[0, 0], [d, 0], [w / 2, H0 * 0.38], [w - d, 0], [w, 0], [w / 2 + t, H0 * 0.6], [w / 2 - t, H0 * 0.6]]); stem((w - T) / 2, H0 * 0.5, H0 / 2); }, Z: () => { bar(0); bar(H0 - T); pl([[w - d, T * 0.5], [w, T * 0.5], [d, H0 - T * 0.5], [0, H0 - T * 0.5]]); },
    0: () => { rr(0, 0, w, H0, [R, R, R, R]); rr(T, T * 0.95, w - 2 * T, H0 - T * 1.9, [r, r, r, r], 0); }, 1: () => { stem(w - T); pl([[w - T * 0.5, 0], [w - T * 0.5, T * 1.3], [0, H0 * 0.32], [0, H0 * 0.32 - T * 1.05]]); }, 2: () => { bowl(0, 0, w, H0 * 0.62, [R, R, 0, R]); rr(0, H0 * 0.3, w - T, H0, 0, 0); rr(w * 0.3, H0 * 0.42, w, H0, 0, 0); pl([[w - T, H0 * 0.38], [w, H0 * 0.38], [d * 1.15, H0 - T * 0.5], [0, H0 - T * 0.5], [0, H0 - T]]); bar(H0 - T); },
    3: () => { bowl(0, H0 * 0.36, w, H0 * 0.64, [R, R, R, R]); rr(0, H0 * 0.3, T + 1, H0 * 0.4, 0, 0); rr(0, H0 * 0.3, w * 0.34, H0 * 0.06 + T + 1, 0, 0); bar(0); pl([[w - d * 1.2, T * 0.5], [w, T * 0.5], [w * 0.66, H0 * 0.36 + T * 0.6], [w * 0.34, H0 * 0.36 + T], [w * 0.34, H0 * 0.36]]); }, 4: () => { pl([[w * 0.42, 0], [w * 0.42 + d, 0], [d, low], [0, low + T * 0.3], [0, low]]); rr(0, low, w, T); stem(w - T * 1.45, H0 * 0.32, H0); },
    5: () => { bowl(0, H0 * 0.38, w, H0 * 0.62, [0, R, R, R]); rr(0, H0 * 0.38 + T, T, H0 * 0.7 - H0 * 0.38 - T, 0, 0); bar(0); stem(0, 0, H0 * 0.38 + T); }, 6: () => { pl([[w * 0.42, 0], [w * 0.42 + d * 1.05, 0], [T * 1.1, H0 * 0.66], [0, H0 * 0.66]]); bowl(0, H0 * 0.4, w, H0 * 0.6, [R, R, R, R]); }, 7: () => { bar(0); pl([[w - d * 1.1, T * 0.5], [w, T * 0.5], [w * 0.2 + d * 1.1, H0], [w * 0.2, H0]]); },
    8: () => { const a = w * 0.86, x = (w - a) / 2, z = H0 * 0.46; rr(x, 0, a, z + t, [R, R, R, R]); rr(0, z - t, w, H0 - z + t, [R, R, R, R]); rr(x + T, T, a - 2 * T, z - T - t, [r, r, r, r], 0); rr(T, z + t, w - 2 * T, H0 - z - T - t, [r, r, r, r], 0); },
    '%': () => { const q = w * 0.42; rr(0, 0, q, H0 * 0.42, [q, q, q, q]); rr(w - q, H0 * 0.58, q, H0 * 0.42, [q, q, q, q]); pl([[w - d * 0.8, 0], [w, 0], [d * 0.8, H0], [0, H0]]); }, '+': () => { rr(0, up, w, T); rr((w - T) / 2, mid - w / 2, T, w); }, '-': () => rr(0, up, w, T), '.': () => rr(0, H0 - T * 1.1, w, T * 1.1), ':': () => { rr(0, H0 * 0.24, w, T); rr(0, H0 * 0.66, w, T); }, '/': () => pl([[w - d, 0], [w, 0], [d, H0], [0, H0]]),
    '#': () => { const u = T * 0.72; rr(w * 0.2, H0 * 0.12, u, H0 * 0.76); rr(w * 0.8 - u, H0 * 0.12, u, H0 * 0.76); rr(0, H0 * 0.32, w, u); rr(0, H0 * 0.68 - u, w, u); }, '?': () => { bowl(0, 0, w, H0 * 0.6, [R, R, 0, R]); rr(0, H0 * 0.28, w - T, H0, 0, 0); rr((w - T) / 2, H0 * 0.6 - T, w * 0.4, T); stem((w - T) / 2, H0 * 0.6 - T, H0 * 0.18 + T * 0.6); stem((w - T) / 2, H0 - T, T); }, '!': () => { stem(0, 0, H0 * 0.68); stem(0, H0 - T, T); }, '>': () => pl([[0, H0 * 0.12], [w, mid], [0, H0 * 0.88]]),
  };
  if (ch === '9') { const s = glyph('6', H0, W0, T); return { w: s.w, a: s.a.slice().reverse() }; }
  F[ch]?.(); const a = new Uint8Array(w * H0); for (let y = 0; y < H0; y++) for (let x = 0; x < w; x++) { let s = 0; for (let j = 0; j < SS; j++) for (let i = 0; i < SS; i++) s += m[(y * SS + j) * N + x * SS + i]; a[y * w + x] = s; } return { w, a };
}
const FACE = { 12: [7, 2], 14: [9, 3], 20: [15, 4], 28: [20, 6], 36: [26, 8], 48: [34, 11], 64: [44, 15], 150: [98, 36] };
const gl = (h, ch) => { const k = h + ch; let v = FONTS.get(k); if (!v) FONTS.set(k, v = glyph(ch, h, ...FACE[h])); return v; };
const gapOf = (h) => (h < 20 ? 1 : Math.round(h * 0.11));
const tw = (s, h) => { let w = -gapOf(h); for (const c of String(s).toUpperCase()) w += gl(h, c).w + gapOf(h); return w; };
function txt(g, x, y, s, h, c, al = 0) { s = String(s).toUpperCase(); x = Math.round(x - tw(s, h) * al); y = Math.round(y); for (const ch of s) { const q = gl(h, ch); for (let j = 0; j < h; j++) for (let i = 0; i < q.w; i++) { const a = q.a[j * q.w + i]; if (a) g.bl(x + i, y + j, c, a > 13 ? 1 : a / 16); } x += q.w + gapOf(h); } return x; }
const fit = (s, w, hs) => hs.find((h) => tw(s, h) <= w) || hs[hs.length - 1];                    // the biggest size that fits
const fitTxt = (g, x, y, s, w, hs, c, al = 0) => { const h = fit(s, w, hs); txt(g, x, y + (hs[0] - h) / 2, s, h, c, al); };

// ---- shapes: a silhouette per drum in a unit box; the same ones draw the poster, the step columns, the sound and the pickers
const arc = (a0, a1, n = 14, cx = 0.5, cy = 0.5, rx = 0.5, ry = 0.5) => Array.from({ length: n + 1 }, (_, i) => { const a = (a0 + (a1 - a0) * i / n) * 6.28318; return [cx + Math.cos(a) * rx, cy + Math.sin(a) * ry]; });
const box = (x, y, w, h) => [[x, y], [x + w, y], [x + w, y + h], [x, y + h]];
const SHAPE = {
  BD: [arc(0.5, 1, 18, 0.5, 1, 0.5, 1)], SD: [[[0, 1], [0.5, 0], [1, 1]]], LT: [arc(0, 0.96, 20)], MT: [arc(0, 0.96, 20)], HT: [arc(0, 0.96, 20)], RS: [[[0.5, 0], [1, 0.5], [0.5, 1], [0, 0.5]]],
  CP: [box(0, 0.25, 0.24, 0.55), box(0.38, 0, 0.24, 1), box(0.76, 0.2, 0.24, 0.65)], CH: [box(0.22, 0, 0.56, 1)], OH: [[[0, 0], [1, 0], [0.5, 1]]], CR: [[[0, 0], [1, 0], [0.9, 0.55], [0.74, 0.5], [0.64, 0.92], [0.5, 0.66], [0.36, 0.92], [0.26, 0.5], [0.1, 0.55]]], RD: [[...arc(0, 0.5, 14, 0.5, 0, 0.5, 1), ...arc(0.5, 0, 14, 0.5, 0, 0.22, 0.45)]],
  CB: [[[0.22, 0], [0.78, 0], [1, 1], [0, 1]]], CY: [arc(0, 0.5, 16, 0.5, 0, 0.5, 1)],
};
// the same drums stretched over one step's column: heavier, so 13 px still carry them
const TALL = { ...SHAPE, BD: [[...arc(0.5, 1, 12, 0.5, 0.18, 0.5, 0.18), [1, 1], [0, 1]]], CP: [box(0, 0.3, 0.28, 0.5), box(0.36, 0, 0.28, 1), box(0.72, 0.2, 0.28, 0.65)], CH: [box(0.12, 0, 0.76, 1)] };
const BIG = { ...SHAPE, CH: [box(0, 0, 0.26, 1), box(0.37, 0, 0.26, 0.8), box(0.74, 0, 0.26, 1)] };
const HANG = new Set(['CH', 'OH', 'CR', 'RD', 'CY']);
function shape(g, d, x, y, w, h, c, hollow = 0, set = SHAPE) {                                              // hollow: the wall's thickness, painted as an outline
  for (const u of set[d]) {
    const p = u.map(([a, b]) => [x + a * w, y + b * h]); if (!hollow) { g.poly(p, c, true); continue; }
    for (let i = 0; i < p.length; i++) { const a = p[i], b = p[(i + 1) % p.length]; g.line(a[0], a[1], b[0], b[1], c, hollow, true); }
  }
}
// a bass note as a cut-paper ribbon from x0 to x1 at y; slides bend into y2 over the last part
function ribbon(g, x0, x1, y, t, c, y2 = null, x2 = 0, hollow = 0, acc = 1, clear = null) {        // an accent is a wedge: a hard front edge
  const lay = (d, k) => { g.poly([[x0 + d, y - t * acc / 2 + d], [x1 - (y2 === null ? d : 0), y - t / 2 + d], [x1 - (y2 === null ? d : 0), y + t / 2 - d], [x0 + d, y + t * acc / 2 - d]], k, true); if (y2 === null) return;
    let a = [x1, y]; for (let i = 1; i <= 8; i++) { const u = i / 8, b = [x1 + (x2 - x1) * u, y + (y2 - y) * u * u * (3 - 2 * u)]; g.line(...a, ...b, k, t - 2 * d, true); if (i < 8) g.disc(...b, t / 2 - d - 0.3, k, true); a = b; } g.disc(x1, y, t / 2 - d - 0.3, k, true); };
  lay(0, c); if (hollow) lay(hollow, clear || c);
}

// ---- the poster: one bar of any four patterns, at any size
const PH = 200;                                                                               // its own height; its width is 240
const colOf = (S, part, len, i) => ((S.playing ? Math.floor(S.step / 16) * 16 : S.page * 16) + i) % len;

function score(g, S, pats, o = {}) {
  const under = g.b.slice(), clear = (x, y) => under[y * W + x];                                 // what a hollow ribbon lets through (the FM-1 asks the ground, not a copy)
  const { x: X = 0, y: Y = 0, w = 240, h = PH, live = false, ground = 0, T = {}, hollow = 0, ink = INK, only = -1 } = o, sx = w / 240, sy = h / PH, fat = Math.min(sx, sy);
  let lo = 99, hi = 0; for (const b of [2, 3]) for (const e of S.pats[pats[b]].b[b - 2]) if (e.on) { lo = Math.min(lo, e.note); hi = Math.max(hi, e.note); }
  const span = Math.max(14, hi - lo), pitchY = (n) => 120 - clamp((n - lo) / span, -0.12, 1.2) * 62;                                // the two lines share one stave, stretched to what they use
  const px = T.x || ((i) => i), src = T.src || ((i) => i), at = (i) => X + px(i) * 15 * sx, sw = live ? (S.P.swing.v - 50) / 25 * 5 * (T.noswing ? 0 : 1) : 0, now = S.playing ? S.step % 16 : -1, line = Math.max(1, 1.8 * fat), dy = T.dy || (() => 0);
  const hol = (p, d = -1) => hollow || (T.mute && T.mute(p, d)) || (live && !(d < 0 ? S.heard(p) : S.heardD(p, d)));
  let top = false;                                                                              // the second pass: only what sounds now, over everything else
  const drum = (m, names) => {
    const p = S.pats[pats[m]], ds = DRUMS[m], amp = (live ? 0.62 + 0.5 * S.norm(`m${m}.level`) : 1) * (T.amp || 1);
    for (let i = 0; i < 16; i++) for (const nm of names) {
      const d = ds.indexOf(nm); if (d < 0) continue; const s = live ? colOf(S, m, p.dl[m][d] || p.m[m].len, src(i)) : src(i), e = p.d[m][d][s]; if (!e.on) continue;
      const x0 = at(i), cw = at(i + 1) - x0, hot = live && now === src(i) ? S.dlev[m][d] : 0; if (top && hot <= 0.45) continue; const v = Math.min(1.1, e.vel / 127 + (p.acc[m][s] ? 0.12 : 0)) * amp * (1 + hot * 0.4), cx = x0 + cw / 2 + ((i & 1 ? sw : 0) + e.micro / 48 * 15) * sx, k = cw / 15 / sx, c = hot > 0.45 ? CHALK : ink[m], hw = hol(m, d) ? line : 0, q = (ww, y, hh) => shape(g, nm, cx - ww * k * sx / 2, Y + (y + dy(i, nm)) * sy, ww * k * sx, hh * sy, c, hw);
      if (nm === 'BD') { const r = (m ? 42 : 28) * v, rx = r; if (!hw && ground >= 0 && !m) g.disc(cx, Y + (PH + dy(i, nm)) * sy, (r + 2.5) * fat * k, (a, b) => (b < Y + (PH + dy(i, nm)) * sy ? ground : -1), true); q(rx * 2, PH - r, r); }
      else if (nm === 'CH') { const l = 8 + v * 16; shape(g, nm, x0 + (m ? 7.6 : 1.4) * sx * k + (i & 1 ? sw : 0) * sx, Y + dy(i, nm) * sy, 8.5 * sx * k, l * sy, c, hw); } else if (nm === 'OH') q(m ? 12 : 17, 0, 18 + v * 32); else if (nm === 'CR' || nm === 'CY') q(50 * v, 0, 44 * v); else if (nm === 'RD') q(24, 0, 20 * v);
      else if (nm === 'CP') q(20, (m ? 160 : 139) - 13 * v, 26 * v); else if (nm === 'SD') q(17, (m ? 174 : 153) - 30 * v, 30 * v); else if (nm === 'RS') q(15, m ? 152 : 131, 15); else if (nm === 'CB') q(14, 153, 14); else { const r = 6 + 5 * v; q(r * 1.7, { LT: 146, MT: 140, HT: 134 }[nm] + (m ? 21 : 0) - r * 0.85, r * 1.7); }
    }
  };
  const bass = (b) => {
    const p = S.pats[pats[b]], st = p.b[b - 2], len = p.m[b].len, tr = p.m[b].trans + (T.oct || 0), dly = S.norm(`m${b}.dly`), rev = S.norm(`m${b}.rev`), t0 = (live ? 4.5 + 6 * S.norm(`m${b}.level`) : 9) * (T.fatBass || 1);
    const lay = (off, down, c, thin = 0, hw = 0, flash = 0) => {
      for (let i = 0; i < 16; i++) {
        const s = live ? colOf(S, b, len, src(i)) : src(i) % len, e = st[s]; if (!e.on) continue; const n = st[(s + 1) % len], x0 = at(i) + off * 15 * sx + (i & 1 ? sw : 0) * sx, slide = e.sld && n.on, x1 = at(Math.min(20, i + e.len)) + (off * 15 - (slide ? 6 : 3)) * sx, y = Y + (pitchY(e.note + tr) + down + dy(i, 'B')) * sy;
        const hot = flash && now === src(i) && S.level[b] > 0.22, wob = T.acid ? Math.sin(i * 2.4 + S.t / 90) * 7 * sy : 0;
        if (top && !hot) continue; if (x0 < X + w) ribbon(g, x0, Math.min(x1, X + w), y + wob, (thin ? 2 : hot ? t0 * 1.5 : t0) * sy, hot ? CHALK : c, slide ? Y + (pitchY(n.note + tr) + down + dy(i + 1, 'B')) * sy + wob : null, at(i + e.len) + (off * 15 + 1) * sx, hw, e.acc && !thin ? 2.6 : 1, clear);
      }
    };
    const hw = hol(b) ? line : 0;
    if (live && ground >= 0 && !hw && !top) { const tint = (a) => mix(ground, ink[b], a); if (rev > 0.12 || T.wash) lay(0.2, 2 + (T.wash ? 26 : rev * 12), tint(T.wash ? 0.24 : 0.1)); const d = STEPS[Math.round(S.P['fx.dtime'].v)], a = T.throw ? 1 : dly; if (a > 0.1) for (let k = T.throw ? 4 : a > 0.8 ? 2 : 1; k > 0; k--) lay(d * k, 0, tint(T.throw ? 0.7 - k * 0.12 : (0.14 + 0.3 * a) / k), 99); }
    lay(0, 0, ink[b], 0, hw, live);
  };
  const seq = [() => drum(1, ['BD']), () => drum(0, ['BD']), () => drum(0, ['CR', 'RD', 'OH', 'CH']), () => drum(1, ['CY', 'OH', 'CH']), () => bass(3), () => bass(2), () => drum(0, ['SD', 'CP', 'LT', 'MT', 'HT', 'RS']), () => drum(1, ['SD', 'CP', 'LT', 'MT', 'HT', 'RS', 'CB'])];
  const run = only < 0 ? seq : only < 2 ? [() => drum(only, DRUMS[only])] : [() => bass(only)]; run.forEach((f) => f()); if (live && now >= 0 && ground >= 0) { top = true; run.forEach((f) => f()); }
}

// ---- the FM-1's black keys come in groups of 3 2 3 2 1; everywhere (except inside one drum machine) a group is one part: left key mutes, right key solos
const GROUP = [[0, 1, 2], [3, 4], [5, 6, 7], [8, 9], [10]], groupOf = (i) => GROUP.findIndex((k) => k.includes(i)), isRight = (i) => [2, 4, 7, 9].includes(i);
const GX = [[3, 51], [59, 46], [110, 51], [166, 46], [217, 20]], BY = 210, BH = 26;
const ground = (S, ui) => STOCK[S.pat[0] % 8];
const TITLE = { live: 'LIVE', beat: 'BEAT', sound: 'SOUND', mix: 'MIXER', strip: 'CHANNEL', master: 'MASTER', fx: 'EFFECTS', arp: 'LINE WRITER', spec: 'SPECTRUM', song: 'SONG', set: 'SETTINGS' };
const SHORT = { THRESHOLD: 'THRES', 'SC LOW CUT': 'SC CUT', 'DRIVE TYPE': 'TYPE', 'ACC DECAY': 'A DEC', 'INSERT 1': 'INS 1', 'INSERT 2': 'INS 2', FEEDBACK: 'FEED', 'LOW BELL': 'LO EQ', 'HIGH BELL': 'HI EQ', 'BUS COMP': 'BUS', 'TO BUS B': 'BUS B', 'LOW CUT': 'LO CUT', 'ENV MOD': 'ENV', SNAPPY: 'SNAP', MAKEUP: 'GAIN', RELEASE: 'REL', VOLUME: 'VOL', DENSITY: 'NOTES', ACCENTS: 'ACCENT', SLIDES: 'SLIDE', OCTAVES: 'RANGE', MUTATE: 'AUTO' };
// every button: [word, what a tap does, what holding does]
const HELP = {
  FX: ['EFFECTS', 'TAP: DELAY REVERB', 'HOLD: PUNCH IN'], SEL: ['LISTEN', 'TAP: SPECTRUM', 'HOLD: DRUMS KEYS'], ENV: ['ACCENT', 'HOLD + WHITE KEY', 'MAKES A STEP HIT'], LFO: ['MIXER', 'TAP: LEVELS', 'AGAIN: MORE DESK'], EDIT: ['SOUND', 'SHAPE THIS DRUM', 'OR BASS LINE'], GLO: ['SETTINGS', 'TAP: THE LIST', 'HOLD + ANY: HELP'],
  HOME: ['LIVE', 'WHITE KEY: PATTERN', 'HOLD: CRATE, TEMPO'], SAVE: ['SAVE', 'TAP: SAVE ALL', 'HOLD: COPY UNDO'], ARP: ['WRITER', 'TAP: NEW 303 LINE', 'HOLD: SCENES'], SEQ: ['WRITE', 'TAP: STEPS, SONG', 'HOLD: LENGTH'], PLAY: ['PLAY', 'START AND STOP', ''], REC: ['RECORD', 'WHITE KEYS WRITE', 'KNOBS ARE KEPT'], 'OCT-': ['BACK', '16 STEPS BACK', 'OR OCTAVE DOWN'], 'OCT+': ['NEXT', '16 STEPS ON', 'OR OCTAVE UP'],
};

// ---- items: whatever four knobs can hold: a model parameter, a step's property, a pattern's length
const item = (S, id, over = {}) => { const p = S.P[id]; return { id, n: SHORT[p.n] || p.n, txt: () => S.fmt(id), norm: () => S.norm(id), bi: ['pan', 'eq', 'semi', 'dj'].includes(p.k), opt: !!p.opts, turn: (d, fast) => S.turn(id, p.opts || p.k === 'raw' ? d : p.k === 'db' ? d * (fast ? 1.5 : 1 / 3) : d * (fast ? 2 : 1)), ...over }; };
const val = (n, get, put, lo, hi, show = String, bi = false, opt = false) => ({ n, txt: () => show(get()), norm: () => (get() - lo) / (hi - lo), bi, opt, turn: (d, fast) => put(clamp(get() + d * (fast && hi - lo > 40 ? 3 : 1), lo, hi)) });
const ids = (S, pre, names) => names.filter((n) => S.P[pre + n]).map((n) => item(S, pre + n));
const chunk = (a) => Array.from({ length: Math.ceil(a.length / 4) }, (_, i) => a.slice(i * 4, i * 4 + 4));
const SOUND_D = ['tune', 'decay', 'attack', 'tone', 'snappy', 'pitch', 'pdepth', 'drive', 'dist', 'level', 'pan', 'rev', 'dly'], SOUND_B = ['cutoff', 'reso', 'env', 'decay', 'accent', 'wave', 'drive', 'dtype', 'slide', 'tune', 'vol', 'adec', 'model'];
const MIXROWS = ['level', 'pan', 'rev', 'dly', 'c', 'd', 'busb'], MIXN = ['LEVEL', 'PAN', 'REVERB', 'DELAY', 'SEND C', 'SEND D', 'BUS B'];
const sndPre = (S, part = S.part) => (isDrum(part) ? `d${part}.${S.drum[part]}.` : `b${part}.`);
const other = (S) => (S.part === 3 ? 3 : 2);                                                    // the 303 that K3 and K4 hold on the poster
function pages(S, ui) {                                                                          // the pages of four that SELECT turns through on this screen
  const m = `m${S.part}.`, scr = ui.scr;
  if (scr === 'live' || scr === 'spec') return [[item(S, 'ms.filter'), item(S, 'ms.pump'), item(S, `b${other(S)}.cutoff`, { part: other(S) }), item(S, `b${other(S)}.reso`, { part: other(S) })]];
  if (scr === 'sound' || scr === 'beat') return chunk(ids(S, sndPre(S), isDrum(S.part) ? SOUND_D : SOUND_B));
  if (scr === 'mix') return MIXROWS.map((r) => PARTS.map((n, i) => item(S, `m${i}.${r}`, { n, part: i, what: r })));
  if (scr === 'strip') return chunk(ids(S, m, ['lf', 'mf', 'hf', 'hpf', 'lfb', 'hfb', 'comp', 'drive', 'i1', 'i1mix', 'i1p0', 'i1p1', 'i1p2', 'i1p3', 'i2', 'i2mix', 'i2p0', 'i2p1', 'i2p2', 'i2p3']));
  if (scr === 'master') return chunk([...ids(S, 'ms.', ['drive', 'comp', 'pump', 'filter']), ...ids(S, 'bc.', ['in', 'thr', 'gain', 'ratio', 'att', 'rel', 'hpf', 'mix']), item(S, 'ms.reso')]);
  if (scr === 'arp') return chunk(ids(S, `b${other(S)}.`, ['dens', 'gacc', 'gsld', 'octs', 'root', 'scale', 'oct', 'mut']));
  if (scr === 'fx') { const snd = (k) => item(S, m + k, { n: 'SEND' }), f = (a) => ids(S, 'fx.', a); return [[snd('dly'), ...f(['dtime', 'dfb', 'dtone'])], f(['dtape', 'dwid', 'dlo', 'dmid']), f(['dhi', 'dcut', 'dlev']), [snd('rev'), ...f(['rdec', 'rtone', 'rcut'])], f(['rlev']), [snd('c'), ...f(['c', 'c0', 'c1'])], f(['c2', 'c3']), [snd('d'), ...f(['d', 'd0', 'd1'])], f(['d2', 'd3'])]; }
  return [[]];
}
const FXP = ['DELAY', 'DELAY', 'DELAY', 'REVERB', 'REVERB', 'SLOT C', 'SLOT C', 'SLOT D', 'SLOT D'];
const odds = (i) => { const c = CONDS[i]; return c.endsWith('%') ? parseInt(c) / 100 : c.startsWith('NOT') && c.includes(':') ? 1 - 1 / +c.split(':')[1] : c.includes(':') ? 1 / +c.split(':')[1] : 0.5; };   // how often a step plays, as a height
const CORDER = [5, 4, 3, 2, 1, 0, ...CONDS.keys()].filter((v, i) => i < 6 || v > 5);             // left of 100 %: rarer; right of it: the conditions
function stepItems(S, ui) {                                                                      // a held white key: this step's own pages, then the sound's knobs as locks
  const e = S.stepAt(S.part, S.drum[S.part] || 0, ui.step.s), f = (n, k, lo, hi, show, bi, opt) => val(n, () => e[k] ?? 0, (v) => { e[k] = v; S.touch(); }, lo, hi, show, bi, opt), pre = sndPre(S);
  const base = [{ ...val('CHANCE', () => CORDER.indexOf(e.cond), (v) => { e.cond = CORDER[v]; S.touch(); }, 0, CONDS.length - 1, () => CONDS[e.cond], false, true), norm: () => odds(e.cond) }, f('ROLL', 'rat', 0, RATCH.length - 1, (v) => RATCH[v], false, true), f('NUDGE', 'micro', -23, 23, (v) => (v > 0 ? '+' : '') + v, true)], more = [f('RAMP', 'ramp', -64, 64, (v) => (v > 0 ? '+' : '') + v, true), f('CLIMB', 'rpitch', -12, 12, (v) => (v > 0 ? '+' : '') + v, true), f('SILENT', 'trigless', 0, 1, (v) => ['NO', 'YES'][v], false, true)];
  const locks = chunk((isDrum(S.part) ? SOUND_D : SOUND_B).filter((k) => S.P[pre + k] && !S.P[pre + k].opts).map((k) => ({ ...item(S, pre + k), lock: e.lock && k in e.lock, txt: () => { const p = S.P[pre + k], v = p.v; p.v = e.lock?.[k] ?? v; const t = S.fmt(pre + k); p.v = v; return t; }, norm: () => (e.lock?.[k] ?? S.P[pre + k].v) / 127, turn: (d, fast) => S.lock(S.part, S.drum[S.part], ui.step.s, pre + k, d * (fast ? 2 : 1)) })));
  if (isDrum(S.part)) return [[f('FORCE', 'vel', 1, 127), ...base], more, ...locks];
  return [[f('NOTE', 'note', 12, 60, noteName), f('LENGTH', 'len', 1, 16, String, false, true), f('SLIDE', 'sld', 0, 1, (v) => ['NO', 'YES'][v], false, true), f('ACCENT', 'acc', 0, 1, (v) => ['NO', 'YES'][v], false, true)], [f('FORCE', 'vel', 1, 127), ...base], more, ...locks];
}
function lengthItems(S, ui) {
  const p = S.cur(S.part), m = p.m[S.part], d = S.drum[S.part], own = ui.own && isDrum(S.part);
  return [own ? val('LENGTH', () => p.dl[S.part][d] || m.len, (v) => { p.dl[S.part][d] = v; }, 1, 64) : val('LENGTH', () => m.len, (v) => { m.len = v; }, 1, 64), val('RATE', () => m.rate, (v) => { m.rate = v; }, 0, 12, (v) => S.P['fx.dtime'].opts[v], false, true), val('RUN', () => m.dir, (v) => { m.dir = v; }, 0, 3, (v) => ['FWD', 'BACK', 'SWAY', 'DICE'][v], false, true), val('PITCH', () => m.trans, (v) => { m.trans = v; }, -24, 24, (v) => (v > 0 ? '+' : '') + v, true)];
}
const songItems = (S, ui) => PARTS.map((n, i) => ({ ...val(n, () => S.song[ui.bar].p[i], (v) => { S.song[ui.bar].p[i] = v; S.touch(); }, 0, 31, (v) => String(v + 1), false, true), part: i }));
const isGeneric = (scr) => ['sound', 'mix', 'strip', 'master', 'fx', 'arp'].includes(scr);
const pageOf = (S, ui, k = ui.scr) => { const n = pages(S, ui).length; return Math.min(n - 1, ui.pg[k] || 0); };
const knobs = (S, ui, L = layer(S, ui)) => (L === 'step' ? stepItems(S, ui)[Math.min(ui.spg, stepItems(S, ui).length - 1)] : L === 'length' ? lengthItems(S, ui) : L === 'crate' ? [item(S, 'bpm'), item(S, 'swing')] : L === 'scenes' ? [item(S, 'xf', { n: 'A TO B' })] : L === 'punch' ? [item(S, 'fx.rep'), item(S, 'fx.amt'), item(S, 'fx.amt2')] : ui.scr === 'song' ? songItems(S, ui) : ui.scr === 'set' ? [] : pages(S, ui)[pageOf(S, ui)]);

// ---- which sheet lies on the poster. A tap is over in under 0.2 s, so a tap never flashes a sheet; a key pressed under a held button calls it at once.
const HOLD = { HOME: 'crate', FX: 'punch', SEL: 'hands', ENV: 'accent', ARP: 'scenes', SEQ: 'length', SAVE: 'tools', EDIT: 'help', LFO: 'help', GLO: 'help', REC: 'help' };
const heldB = (S, ui) => (ui.hb && S.held.btn.has(ui.hb) ? ui.hb : null);
function layer(S, ui, any = false) { const b = heldB(S, ui); if (b && HOLD[b] && (any || ui.used || S.t - ui.ht > 180) && !(HOLD[b] === 'help' && b !== 'GLO' && S.t - ui.ht < 420)) return HOLD[b]; return ui.step && (ui.step.used || S.t - ui.step.t > 260) ? 'step' : null; }

// ---- painting helpers
const say = (ui, S, name, value, k = 1, norm = 0, part = -1, bi = false) => { ui.tag = { name, value, k, norm, part, bi, t: S.t }; };
function sticker(g, S, ui, st) {                                                                 // the sticker on a sleeve: whatever knob turns, huge, on the side of its knob, for a second
  const q = ui.tag; if (!q || S.t - q.t > 1100) return; const x = 62 + q.k * 38.7, y = 70, r = 58, lv = y + r - 2 * r * q.norm, c = q.part >= 0 ? INK[q.part] : hex('#FFC414');
  g.disc(x, y, r + 4, st[3], true); g.disc(x, y, r, CHALK, true); if (q.norm > 0 && !(q.bi && Math.abs(q.norm - 0.5) < 0.02)) g.disc(x, y, r, (a, b) => ((q.bi ? (b >= Math.min(y, lv) && b <= Math.max(y, lv)) : b >= lv) ? c : -1));
  fitTxt(g, x, y - 34, q.value, 98, [48, 36, 28, 20, 14], INKY, 0.5); fitTxt(g, x, y + 22, q.name, 88, [14, 12], INKY, 0.5);
}
function groups(g, S, ui, st, o = {}) {                                                          // the bottom row: the black-key groups, as blocks in the same 3 2 3 2 1 rhythm
  const { words = PARTS, on = (i) => S.heard(i), ink = (i) => INK[i], tail = 'FILL', live = true } = o;
  GX.forEach(([x, w], i) => {
    if (i === 4) { if (!tail) return; const f = S.fill || o.tailOn; if (tail === 'FILL') { for (let k = 0; k < 3; k++) g.rect(x + k * 7, BY + BH - (k + 1) * 8 - 2, 6, (k + 1) * 8 + 2, f ? CHALK : st[2]); } else g.poly([[x, BY], [x + 20, BY + BH / 2], [x, BY + BH]], f ? CHALK : st[2], true); return; }
    if (!words[i]) return; const ok = on(i), up = live && ok ? Math.round(S.level[i] * 7) : 0, c = ink(i), foc = live && S.part === i;
    if (foc) g.rect(x, BY + BH, w, 4, CHALK); if (ok) g.rect(x, BY - up, w, BH + up, c); else g.frame(x, BY, w, BH, c, 2); txt(g, x + w / 2, BY + 6, words[i], tw(words[i], 14) <= w - 3 ? 14 : 12, ok ? INKY : c, 0.5);
    if (live && S.pat[i] !== S.pat[0]) { g.rect(x, BY - 20, 24, 18, CHALK); txt(g, x + 12, BY - 18, S.pat[i] + 1, 14, INKY, 0.5); }
  });
}
function strips(g, S, st, its, c, y0 = 134, y1 = 214) {                                          // four paper strips under four knobs: height is value
  const ns = its.every((it) => tw(it.n, 14) <= 58) ? [14] : [12];
  its.forEach((it, k) => {
    const x = k * 60, col = it.part >= 0 ? INK[it.part] : c, h = y1 - y0, n = clamp(it.norm(), 0, 1), dead = it.part >= 0 && it.what && !S.heard(it.part); g.rect(x + 2, y0, 56, h, st[3]);
    const a = it.bi ? Math.min(n, 0.5) : 0, b = it.bi ? Math.max(n, 0.5) : n, f = h - 30, yy = Math.min(y1 - 3, y1 - b * f), hh = Math.max(3, (b - a) * f), t = it.txt(), hs = tw(t, 20) <= 52 ? 20 : tw(t, 14) <= 54 ? 14 : 12, ty = y0 + 4 + (20 - hs) / 2; g.rect(x + 2, y0 + 28, 56, 2, st[2]);                              // the number has a band of its own; the strip starts under it
    if (dead) g.frame(x + 2, yy, 56, hh, col, 2); else g.rect(x + 2, yy, 56, hh, col); if (it.lock) g.rect(x + 2, y1 - 6, 56, 6, CHALK);
    if (tw(t, hs) > 56) t.split(' ').slice(0, 2).forEach((u, j) => txt(g, x + 30, y0 + 1 + j * 13, u, 12, CHALK, 0.5)); else txt(g, x + 30, ty, t, hs, CHALK, 0.5);
    fitTxt(g, x + 30, y1 + 6, it.n, 58, ns, CHALK, 0.5);
  });
}
function dots(g, st, n, i, y = 12) { if (n < 2) return; for (let k = 0; k < n; k++) g.disc(232 - (n - 1 - k) * 10, y, k === i ? 4 : 2.2, k === i ? CHALK : st[2], true); }
function backdrop(g, S, st, str, h = 150, x = 120, y = 26) { txt(g, x, y, str, h, st[1], 0.5); }

// ---- what punch-ins do to the picture: a change of the poster's own geometry, not a filter over it
function punched(S, ui) {
  const on = new Set([...S.fx.held, ...S.fx.latched]), T = { on, zones: [], amp: 1 }, h = (n) => on.has(n), age = clamp((S.t - ui.pt) / 700, 0, 1), a0 = ui.pcol, zone = (a, b) => T.zones.push([Math.round(a), Math.round(b)]);
  const f = S.P['ms.filter'].v; if (f < 62) zone(0, (62 - f) / 62 * 186); if (f > 66) zone(PH - (f - 66) / 61 * 186, PH);
  if (h('REPEAT') || h('PAGE LOOP')) { const n = h('REPEAT') ? REPN[Math.round(S.P['fx.rep'].v)] : 16, b = Math.floor(a0 / n) * n; T.src = (i) => (b + i % n) % 16; T.cut = n; }
  if (h('JUMP BACK')) T.src = (i) => (i + 12) % 16; if (h('SHUFFLE')) T.src = (i) => [0, 5, 2, 11, 4, 9, 14, 3, 8, 1, 6, 15, 12, 7, 10, 13][i];
  if (h('REVERSE') || h('SEQ REV')) { const q = T.src || ((i) => i); T.src = (i) => q(15 - i); } if (h('HALF')) T.x = (i) => i * 2; if (h('DOUBLE')) { T.src = (i) => (i * 2) % 16; T.cut = 8; }
  if (h('TAPE STOP')) { T.x = (i) => 16 * Math.pow(i / 16, 1 + age * 1.4); T.dy = (i) => (i / 16) ** 2 * 34 * age; } if (h('SCRATCH')) T.x = (i) => i + Math.sin(i * 1.5 + S.t / 110) * 1.1; if (h('SWING KILL')) T.noswing = 1;
  if (h('LOW PASS')) zone(0, 128); if (h('HIGH PASS')) zone(90, PH); if (h('BAND')) { zone(0, 56); zone(126, PH); } if (h('KILL HIGH')) zone(0, 54); if (h('KILL MID')) zone(54, 167); if (h('KILL LOW')) zone(167, PH);
  if (h('DLY THROW') || h('ECHO FRZ')) T.throw = 1; if (h('REV WASH')) T.wash = 1; if (h('CRUSH')) T.crush = 8; if (h('DRIVE')) { T.amp = 1.35; T.fatBass = 1.8; } if (h('PUMP')) T.amp = 0.45 + 0.75 * ((S.count % 4) / 4); if (h('ACID')) { T.acid = 1; T.fatBass = 1.5; } if (h('OCT UP')) T.oct = 9;
  if (h('BUILD')) { T.src = (i) => (i < 8 ? 4 + i % 4 : i < 12 ? 12 + i % 2 : 12); T.dy = (i, nm) => (nm === 'B' ? 40 - i * 5 : 0); } if (h('DROP')) T.mute = (p, d) => !(p < 2 && d === 0); if (h('GATE')) T.slit = 1; if (h('FREEZE')) T.freeze = a0; return T;
}
const curtain = (g, st, T, paint) => { for (const [a, b] of T.zones) { if (b <= a) continue; g.clip(0, a, W, b - a); g.rect(0, a, W, b - a, st[3]); paint(); g.clip(0, 0, W, PH); g.rect(0, a > 0 ? a : b - 3, W, 3, CHALK); } };
function poster(g, S, ui, st) {
  const T = punched(S, ui), now = S.playing ? S.step % 16 : -1, clip = g.clip.bind(g, 0, 0, W, PH); clip(); backdrop(g, S, st, S.pat[0] + 1);
  if (now >= 0 && !T.x) g.rect(now * 15, 0, 15, PH, (x, y) => (g.b[y * W + x] === st[0] ? st[2] : mix(st[2], CHALK, 0.12)));
  const aim = S.fx.target, all = (o) => { if (aim < 0) return score(g, S, S.pat, { live: true, T, ...o }); for (let p = 0; p < 4; p++) if (p !== aim) score(g, S, S.pat, { live: true, only: p, ...o }); score(g, S, S.pat, { live: true, T, only: aim, ...o }); };
  all({ ground: st[0] });
  if (T.freeze !== undefined) for (let y = 0; y < PH; y++) { const c = g.b[y * W + T.freeze * 15 + 7]; g.rect(T.freeze * 15, y, W, 1, c); } if (T.slit) for (let i = 0; i < 16; i++) g.rect(i * 15 + 8, 0, 7, PH, st[3]); if (T.cut < 16) for (let i = T.cut; i < 16; i += T.cut) g.rect(i * 15 - 1, 0, 2, PH, CHALK);
  curtain(g, st, T, () => all({ ground: -1, hollow: 1, ink: INK.map((c) => mix(st[3], c, 0.62)) }));
  if (T.crush) for (let y = 0; y < PH; y += 8) for (let x = 0; x < W; x += 8) g.rect(x, y, 8, 8, g.b[(y + 4) * W + x + 4]); g.noclip(); return T;
}

// ---- the sheets and screens
const NATURAL = [0, 2, 4, 6, 7, 9, 11], keyNote = (S, kind, i) => { const w = (j) => Math.floor(j / 7) * 12 + NATURAL[j % 7], b = S.P[`b${other(S)}.oct`].v; return 5 + 12 * b + (kind === 'w' ? w(i) : w(BLACK_X[i] - 1) + 1); };   // the keybed runs from F, as its black keys do
const title = (g, s, c = CHALK, w = 200) => fitTxt(g, 8, 8, s, w, [28, 20, 14], c);
const accents = (S) => (s) => (isDrum(S.part) ? S.cur(S.part).acc[S.part][s] : S.cur(S.part).b[S.part - 2][s].acc);
function columns(g, S, ui, st, y0, y1, len) {                                                     // the sixteen columns over the sixteen white keys: beats shaded, playhead lit, past the end dark
  for (let i = 0; i < 16; i++) { const s = S.page * 16 + i; g.rect(i * 15, y0, 15, y1 - y0, s >= len ? st[3] : (i >> 2) & 1 ? st[0] : st[1]); }
}
const head = (S, len) => { const s = S.playing ? S.step % len : -1; return s >= 0 && s >> 4 === S.page ? s & 15 : -1; };
function hit(g, nm, e, x, w, y0, y1, c, st, acc) {                                               // one step, drawn as its drum: height = force, slices = ratchet, hollow part = chance, sideways = timing
  const h = Math.max(10, (y1 - y0) * (0.12 + 0.88 * e.vel / 127)), y = HANG.has(nm) ? y0 : y1 - h, cx = x + e.micro / 48 * w; if (e.trigless) { shape(g, nm, cx, y, w, h, c, 2, TALL); return; }
  const pc = odds(e.cond);
  if (pc < 1) { shape(g, nm, cx, y, w, h, c, Math.max(1.6, w / 40), TALL); const o = [g.cx0, g.cy0, g.cx1, g.cy1]; g.clip(0, y + h * (1 - pc), W, h * pc + 1); shape(g, nm, cx, y, w, h, c, 0, TALL); [g.cx0, g.cy0, g.cx1, g.cy1] = o; } else shape(g, nm, cx, y, w, h, c, 0, TALL);
  const n = +(/x(\d)/.exec(RATCH[e.rat])?.[1] || (e.rat ? 2 : 1)); for (let k = 1; k < n; k++) g.rect(cx - 1, y + h * k / n - Math.max(1, w / 26), w + 2, Math.max(2, w / 13), (a, b) => st(a)); if (acc) g.rect(x, y1 + 3, w, 5, CHALK); if (e.lock) g.disc(x + w / 2, y1 + 12, w > 20 ? 5 : 3, CHALK, true);
}
function beat(g, S, ui, st, L) {
  const m = S.part, d = S.drum[m], nm = DRUMS[m][d], p = S.cur(m), len = p.dl[m][d] || p.m[m].len, now = head(S, len), y0 = 48, y1 = 182, acc = L === 'accent'; columns(g, S, ui, st, y0, 200, len); title(g, acc ? 'ACCENT' : DNAME[nm], acc ? CHALK : INK[m], 180); pager(g, S, st, len);
  for (let i = 0; i < 16; i++) { const s = S.page * 16 + i, e = p.d[m][d][s], bg = () => (i === now ? st[2] : (i >> 2) & 1 ? st[0] : st[1]); if (i === now) g.rect(i * 15, y0, 15, 152, st[2]); if (s >= len) continue; if (acc && p.acc[m][s]) g.rect(i * 15 + 1, y0, 13, 152, CHALK);
    if (e.on) { if (S.heardD(m, d)) hit(g, nm, e, i * 15 + 1, 13, y0 + 6, y1, i === now && S.dlev[m][d] > 0.5 ? CHALK : INK[m], bg, p.acc[m][s]); else shape(g, nm, i * 15 + 1, HANG.has(nm) ? y0 + 6 : y1 - e.vel, 13, e.vel, INK[m], 1.6, TALL); } else { g.disc(i * 15 + 7.5, y1 - 3, i % 4 ? 2 : 3.4, st[2], true); if (p.acc[m][s]) g.rect(i * 15 + 1, y1 + 3, 13, 5, CHALK); } }
  DRUMS[m].forEach((n, k) => { const x = BLACK_X[k] * 15 - 6.5, c = k === d ? CHALK : INK[m], hot = S.heardD(m, k) ? 0 : 1.4, big = { BD: 0.55, LT: 0.62, MT: 0.55, HT: 0.45, RS: 0.55, CB: 0.55, RD: 0.6, CY: 0.6 }[n] || 0.9, h = 26 * big; if (k === d) g.rect(x - 1, 235, 15, 5, CHALK); shape(g, n, x, HANG.has(n) ? 206 : 232 - h, 13, h, c, hot); });
}
const pager = (g, S, st, len) => { const n = Math.ceil(len / 16); if (n < 2 && !S.page) return; for (let k = 0; k < 4; k++) g.rect(180 + k * 14, 14, 12, 14, k === S.page ? CHALK : k < n ? st[2] : st[3]); };
function line(g, S, ui, st, L) {
  const b = S.part, p = S.cur(b), len = p.m[b].len, now = head(S, len), y0 = 48, y1 = 200, acc = L === 'accent', q = p.b[b - 2], ink = INK[b], ok = S.heard(b); columns(g, S, ui, st, y0, y1, len);
  let lo = 99, hi = 0; for (let i = 0; i < len; i++) if (q[i].on) { lo = Math.min(lo, q[i].note); hi = Math.max(hi, q[i].note); } if (hi < lo) lo = hi = 33; const c = (lo + hi) / 2, sp = Math.max(15, hi - lo), Y = (n) => (y0 + y1) / 2 - (n - c) / sp * 112;
  if (now >= 0) g.rect(now * 15, y0, 15, y1 - y0, st[2]);
  for (let i = 0; i < 16; i++) { const s = S.page * 16 + i, e = q[s]; if (s >= len) break; if (!e.on) continue; const n = q[(s + 1) % len], sl = e.sld && n.on, x0 = i * 15 + 1; if (acc && e.acc) g.rect(i * 15 + 1, y0, 13, y1 - y0, CHALK);
    ribbon(g, x0, Math.min(W, (i + e.len) * 15 - (sl ? 6 : 1)), Y(e.note), 13, now === i && S.level[b] > 0.35 ? CHALK : e.vel < 60 ? mix(st[0], ink, 0.7) : ink, sl ? Y(n.note) : null, (i + e.len) * 15 + 1, ok ? 0 : 2, e.acc ? 2.3 : 1); if (e.lock) g.disc(x0 + 6, y1 - 6, 3, CHALK, true); }
  const cur = now >= 0 && q[S.page * 16 + now].on ? q[S.page * 16 + now].note : S.last[b]?.note; title(g, acc ? 'ACCENT' : PARTS[b], acc ? CHALK : ink, 180); if (len > 16 || S.page) pager(g, S, st, len); else if (cur !== undefined && S.last[b] && !acc) txt(g, 232, 8, noteName(S.playing ? S.last[b].note : cur), 28, CHALK, 1); groups(g, S, ui, st);
}
function stepSheet(g, S, ui, st) {
  const s = ui.step.s, m = S.part, e = S.stepAt(m, S.drum[m], s), c = INK[m], pg = stepItems(S, ui), i = Math.min(ui.spg, pg.length - 1); g.cls(st[1]); txt(g, 8, 8, s + 1, 48, CHALK); dots(g, st, pg.length, i);
  if (isDrum(m)) hit(g, DRUMS[m][S.drum[m]], e, 96, 90, 24, 118, c, () => st[1], S.cur(m).acc[m][s]);
  else { const n = S.cur(m).b[m - 2][s + 1], sl = e.sld && n?.on, w = Math.min(120, 26 + e.len * 14), y = 78, y2 = sl ? clamp(y - (n.note - e.note) * 4, 30, 116) : null; ribbon(g, 82, 82 + w - (sl ? 14 : 0), y, 22, c, y2, 82 + w + 24, 0, e.acc ? 2.4 : 1); if (sl) g.rect(82 + w + 24, y2 - 11, 60, 22, c); }
  strips(g, S, st, pg[i], c);
}
function picture(g, S, ui, st) {                                                                  // the top half of every four-knob screen: the thing itself, bent by its values
  const scr = ui.scr, m = S.part, c = INK[m], n = (k) => (S.P[k] ? S.norm(k) : 0), F = 122, ground0 = st[0];
  if (scr === 'sound' && isDrum(m)) {
    const nm = DRUMS[m][S.drum[m]], q = sndPre(S), w = 130 - n(q + 'tune') * 84, h = (58 + n(q + 'level') * 26), hot = S.dlev[m][S.drum[m]], x = 20, y = F - h; title(g, DNAME[nm], c, 200);
    for (let k = 1; k <= 9; k++) { const a = Math.exp(-k * 0.55 / (0.25 + n(q + 'decay') * 2.6)); if (a > 0.08) g.rect(x + w + 6 + (k - 1) * 14, F - h * a, 10, h * a, mix(st[0], c, 0.25 + 0.6 * a)); }
    shape(g, nm, x, y, w, h, hot > 0.6 ? CHALK : c, 0, BIG); const dr = n(q + 'drive'); if (dr) for (let k = 0; k < w; k += 10) g.poly([[x + k, F], [x + k + 5, F - 6 - dr * 34], [x + k + 10, F]], ground0, true); const at = n(q + 'attack') * 84; g.poly([[4, F], [16, F - at], [16, F]], CHALK, true);
  } else if (scr === 'sound') {
    const q = sndPre(S), hill = (cut) => { const x = 20 + cut * 180, pk = n(q + 'reso') * 62; return [[0, F], [0, 84], [x - 26, 84], [x - 10, 84 - pk * 0.35], [x, 80 - pk], [x + 9, 84 - pk * 0.3], [x + 40, F]]; }; const cu = n(q + 'cutoff'), en = n(q + 'env') * 0.42, live = S.last[m] ? S.level[m] : 0;
    g.poly(hill(Math.min(1.05, cu + en)), mix(st[0], c, 0.28), true); g.poly(hill(Math.min(1.05, cu + en * live)), c, true); const sq = Math.round(S.P[q + 'wave'].v), xe = 20 + cu * 180 - 20; for (let x = 6; x + 22 < Math.max(30, xe); x += 28) g.poly(sq ? [[x, 118], [x, 96], [x + 11, 96], [x + 11, 118]] : [[x, 118], [x + 22, 96], [x + 22, 118]], st[0], true); title(g, PARTS[m], c);
  } else if (scr === 'strip' && pageOf(S, ui) > 1) {                                                // an insert: a box in the part's cable
    const pn = pageOf(S, ui), k = pn < 3 || (pn === 3 && ui.k3 < 2) ? 1 : 2, nm = S.fmt(`m${m}.i${k}`), off = nm === 'OFF', w = Math.max(90, tw(nm, 36) + 28), x = 120 - w / 2; g.path([[-10, 60], [30, 60], [44, 90], [x + 4, 90]], c, 10, true); g.path([[x + w - 4, 90], [196, 90], [210, 60], [250, 60]], c, 10, true); g.rect(x, 62, w, 56, off ? st[0] : c); if (off) g.frame(x, 62, w, 56, c, 3); txt(g, 120, 72, nm, 36, off ? c : INKY, 0.5); txt(g, 8, 8, PARTS[m], 28, c); txt(g, 120, 16, k, 20, CHALK, 0);
  } else if (scr === 'strip') {
    const q = `m${m}.`, y = (k) => 82 - (n(q + k) - 0.5) * 70, hp = n(q + 'hpf') * 90, bl = Math.round(S.P[q + 'lfb'].v), bh = Math.round(S.P[q + 'hfb'].v), pts = [[0, F], [hp, F]]; for (let x = Math.ceil(hp / 6) * 6 + 6; x <= 240; x += 6) { const g1 = (a, w) => Math.exp(-(((x - a) / w) ** 2)), lo = bl ? g1(50, 26) : 1 / (1 + Math.exp((x - 66) / 12)), hi = bh ? g1(196, 26) : 1 / (1 + Math.exp((172 - x) / 12)); pts.push([x, Math.min(F, 82 + (y('lf') - 82) * lo + (y('mf') - 82) * g1(120, 32) + (y('hf') - 82) * hi + Math.max(0, 40 - (x - hp) * 2) * (hp > 4))]); } pts.push([240, F]); g.poly(pts, c, true);
    if (n(q + 'comp')) g.rect(0, F - 26 - 0.5, 240, 3, st[0]); title(g, PARTS[m], c); 
  } else if (scr === 'master') {
    g.poly(arc(0.5, 1, 40).map(([a, b]) => [150 + (a - 0.5) * 168, F + (b - 0.5) * 168]), CHALK, true); for (let k = 0; k < 6; k++) { const a = Math.PI * (0.14 + k * 0.145); g.line(150 - Math.cos(a) * 62, F - Math.sin(a) * 62, 150 - Math.cos(a) * 74, F - Math.sin(a) * 74, k > 3 ? INK[0] : INKY, 5, true); }
    const a = Math.PI * (0.14 + 0.72 * clamp(S.P['bc.in'].v ? S.gr : 0, 0, 1)); g.line(150, F, 150 - Math.cos(a) * 70, F - Math.sin(a) * 70, INKY, 7, true); g.poly(arc(0.5, 1, 20).map(([a, b]) => [150 + (a - 0.5) * 36, F + (b - 0.5) * 36]), INKY, true); g.rect(12, F - 74 * Math.min(1, S.master), 34, 74 * Math.min(1, S.master) + 1, INK[1]); txt(g, 8, 8, 'MASTER', 20, CHALK);
  } else if (scr === 'fx') {
    const pg = FXP[pageOf(S, ui)], who = (x, y, z, k) => { if (isDrum(m)) shape(g, m ? 'RS' : 'BD', x - z / 2, m ? y - z : y - z / 2, z, m ? z : z / 2, k); else ribbon(g, x - z / 2, x + z / 2, y - z * 0.35, z * 0.4, k, null, 0, 0, 1.7); }; title(g, pg, CHALK); txt(g, 232 - (0), 12, PARTS[m], 20, c, 1); g.rect(0, F, W, 3, st[2]);
    if (pg === 'DELAY') { const d = STEPS[Math.round(S.P['fx.dtime'].v)], snd = n(`m${m}.dly`), fb = n('fx.dfb'); for (let k = 9; k > 0; k--) { const a = snd * Math.pow(0.25 + fb * 0.72, k - 1), x = 32 + d * k * 12.5; if (a > 0.05 && x < 260) who(x, F - (k & 1 ? 0 : n('fx.dwid') * 36), 14 + 36 * a, mix(st[0], c, 0.25 + 0.65 * a)); } who(32, F, 54, c); }
    else { const k0 = pg === 'REVERB' ? 'rev' : pg === 'SLOT C' ? 'c' : 'd', snd = n(`m${m}.${k0}`), dec = pg === 'REVERB' ? n('fx.rdec') : 0.5; for (let k = 4; k > 0; k--) { const r = 30 + k * dec * 30; if (snd > 0.01) g.poly(arc(0.5, 1, 30).map(([a, b]) => [120 + (a - 0.5) * 2 * r, F + (b - 0.5) * 2 * Math.min(r, 80)]), mix(st[0], c, (0.25 + 0.5 * snd) * (1.2 - k * 0.2)), true); } who(120, F, 54, c); }
  } else if (scr === 'arp') { score(g, S, S.pat, { only: other(S), y: -54, ground: st[0] }); }
}
function generic(g, S, ui, st) {
  const pg = pages(S, ui), i = pageOf(S, ui), its = pg[i], c = INK[ui.scr === 'arp' ? other(S) : S.part];
  if (ui.scr === 'mix') { title(g, MIXN[i]); strips(g, S, st, its, c, 44, 214); its.forEach((it, k) => { const h = S.level[k] * 110; g.rect(k * 60 + 24, 214 - h, 12, h, CHALK); }); }
  else if (ui.scr === 'arp') { picture(g, S, ui, st); strips(g, S, st, its, c, 96, 172); groups(g, S, ui, st, { words: ['NEW', 'VARY', '303A', '303B'], on: (k) => k < 2 || other(S) === k, ink: (k) => (k < 2 ? CHALK : INK[k]), tail: null, live: false }); }
  else { picture(g, S, ui, st); strips(g, S, st, its, ui.scr === 'master' ? CHALK : c); }
  dots(g, st, ui.scr === 'fx' ? 0 : pg.length, i, ui.scr === 'arp' ? 199 : 12);
}
function cover(g, S, n, x, y, w) { const k = STOCK[n % 8]; g.clip(x, y, w, w); g.rect(x, y, w, w, k[0]); txt(g, x + w / 2, y + w / 2 - 32, n + 1, 64, k[1], 0.5); score(g, S, [n, n, n, n], { x, y, w, h: w, ground: k[0] }); g.noclip(); const q = tw(n + 1, 28) + 12; g.rect(x + w - q, y + w - 38, q, 38, CHALK); txt(g, x + w - q + 6, y + w - 33, n + 1, 28, INKY); }
function spines(g, S, ui, y, bank, up) {                                                          // the crate: sixteen record spines over sixteen white keys, each a miniature: paper colour, the 303A's line downwards, its rare hits, its number
  for (let i = 0; i < 16; i++) { const n = bank * 16 + i, k = STOCK[n % 8], x = i * 15, yy = y - (up(n) ? 12 : 0), p = S.pats[n]; const num = (c) => { const d = String(n + 1), y0 = yy + 91 - d.length * 15; [...d].forEach((q, j) => txt(g, x + 7.5, y0 + j * 15, q, 14, c, 0.5)); }; if (S.empty(n)) { g.frame(x + 1, yy, 13, 88 - String(n + 1).length * 15, k[2], 2); num(mix(k[2], CHALK, 0.35)); continue; } g.rect(x + 1, yy, 13, 96, k[2]);
    g.clip(x + 1, yy, 13, 96); const pts = []; let lo = 99, hi = 0; for (const e of p.b[0].slice(0, 16)) if (e.on) { lo = Math.min(lo, e.note); hi = Math.max(hi, e.note); }
    for (let s = 0; s < 16; s += 2) { const e = p.b[0][s].on ? p.b[0][s] : p.b[0][s + 1]; if (e.on) pts.push([x + 4 + (e.note - lo) / Math.max(1, hi - lo) * 7, yy + s * 4 + 4]); }
    if (pts.length > 1) g.path([[pts[0][0], yy], ...pts], INK[2], 5, true); const one = (m, d, c) => { const s = p.d[m][DRUMS[m].indexOf(d)].findIndex((e) => e.on); if (s >= 0) shape(g, d, x + 1, yy + (d === 'CR' ? 0 : s * 3.4), 13, 14, c); };
    one(0, 'CR', INK[0]); one(0, 'SD', INK[0]); one(1, 'LT', INK[1]); one(0, 'RD', INK[0]); g.rect(x + 1, yy + 92 - String(n + 1).length * 15 - 4, 13, 96, k[3]); num(CHALK); g.noclip(); }
}
function crate(g, S, ui) {
  const st = ground(S, ui), one = ui.one, f = one < 0 ? 0 : one, nx = S.next[f]; g.cls(st[3]); cover(g, S, S.pat[f], 6, 6, 104);
  if (nx >= 0) { cover(g, S, nx, 130, 6, 104); g.poly([[113, 48], [127, 58], [113, 68]], CHALK, true); } else { txt(g, 122, 8, S.fmt('bpm'), 48, CHALK); txt(g, 122, 62, 'TEMPO', 14, CHALK); txt(g, 122, 90, S.fmt('swing'), 20, CHALK); txt(g, 176, 94, 'SWING', 14, CHALK); }
  if (one >= 0) { g.rect(6, 82, 104, 28, INK[one]); txt(g, 58, 86, PARTS[one], 20, INKY, 0.5); } const c = S.chain; spines(g, S, ui, 136, ui.bank, (n) => n === S.pat[f] || (n === nx && S.t % 400 < 260) || (c && n >= c[0] && n <= c[1]));
}
function song(g, S, ui, st) {
  const b0 = ui.bar & ~15, live = S.songMode && S.playing ? S.songPos : -1; g.cls(st[3]); txt(g, 8, 8, ui.bar + 1, 28, CHALK); txt(g, 232, 12, 'X' + S.song[ui.bar].rep, 20, CHALK, 1);
  g.rect((ui.bar - b0) * 15, 40, 15, 164, CHALK); if (live >= b0 && live < b0 + 16) g.poly([[(live - b0) * 15, 34], [(live - b0) * 15 + 15, 34], [(live - b0) * 15 + 7.5, 43]], CHALK, true);
  for (let p = 0; p < 4; p++) for (let i = 0; i < 16;) { const a = S.song[b0 + i]; if (!a) break; let n = 1; while (i + n < 16 && S.song[b0 + i + n] && S.song[b0 + i + n].p[p] === a.p[p] && S.song[b0 + i + n].mute[p] === a.mute[p]) n++; const x = i * 15 + 1, y = 47 + p * 39, w = n * 15 - 2, t = String(a.p[p] + 1); if (a.mute[p]) { g.rect(x, y, w, 35, st[3]); g.frame(x, y, w, 35, INK[p], 2); } else g.rect(x, y, w, 35, INK[p]); const h = tw(t, 28) <= w - 2 ? 28 : tw(t, 14) <= w ? 14 : 12; txt(g, x + w / 2, y + (35 - h) / 2, t, h, a.mute[p] ? INK[p] : INKY, 0.5); i += n; }
  groups(g, S, ui, st, { on: (k) => !S.song[ui.bar].mute[k], tail: 'PLAY', tailOn: S.songMode, live: false });
}
function settings(g, S, ui, st) {
  for (let k = -2; k <= 2; k++) { const i = (ui.set + k + SETTINGS.length) % SETTINGS.length, [n] = SETTINGS[i]; if (k) txt(g, 12, k < 0 ? 12 + (k + 2) * 26 : 178 + (k - 1) * 28, n, 14, st[2] === STOCK[1][2] ? mix(st[2], CHALK, 0.4) : mix(st[2], CHALK, 0.3)); }
  const [n, o] = SETTINGS[ui.set]; g.rect(0, 66, W, 98, INK[ui.set % 4]); fitTxt(g, 12, 76, n, 216, [28, 20, 14], INKY); if (o === '!') { g.poly([[12, 122], [38, 137], [12, 152]], INKY, true); txt(g, 48, 129, 'ANY WHITE KEY', 14, INKY); } else fitTxt(g, 12, 118, Array.isArray(o) ? o[S.set[ui.set]] : S.set[ui.set], 216, [36, 28, 20], INKY);
}
function scenes(g, S, ui, st) {
  const x = Math.round(W * (1 - S.norm('xf'))); g.rect(0, 0, x, 200, INK[3]); g.rect(x, 0, W - x, 200, INK[2]); g.rect(x - 3, 0, 6, 200, CHALK); txt(g, 8, 8, 'A', 28, INKY); txt(g, 232, 8, 'B', 28, INKY, 1); txt(g, 66, 34, S.scene[0], 150, INKY, 0.5); txt(g, 174, 34, S.scene[1], 150, INKY, 0.5); for (let i = 0; i < 16; i++) { const on = S.scene[i >> 3] === (i & 7) + 1; g.rect(i * 15 + 2, on ? 188 : 194, 11, on ? 12 : 6, INKY); }
  groups(g, S, ui, st, { words: ['WAIT', 'TAKE', 'RELOAD', 'KEEP'], on: (k) => [S.quant, S.perfRec, ui.flash > S.t, ui.latch][k], ink: () => CHALK, live: false });
}
function hands(g, S, ui, st) {                                                                    // SEL held: the whole hand. A drum machine: eleven drums to silence or solo. A 303: the keys become a piano
  g.cls(st[3]); const m = S.part;
  if (isDrum(m)) { title(g, ui.lastD < 0 ? (ui.sol ? 'SOLO' : 'MUTE') : DNAME[DRUMS[m][ui.lastD]], ui.sol ? CHALK : INK[m], 224); txt(g, 8, 222, ui.sol ? 'OCT-  MUTE' : 'OCT+  SOLO', 14, CHALK); DRUMS[m].forEach((n, k) => { const g0 = groupOf(k), x = 5 + k * 19 + g0 * 6, on = S.heardD(m, k), big = { BD: 0.5, LT: 0.42, MT: 0.36, HT: 0.3, RS: 0.3, CB: 0.36, RD: 0.4, CY: 0.4, CR: 0.7 }[n] || 0.9, h = 140 * big + S.dlev[m][k] * 12; shape(g, n, x, HANG.has(n) ? 52 : 204 - h, 17, h, S.dsolo[m][k] ? CHALK : INK[m], on ? 0 : 2); }); return; }
  const c = INK[m]; txt(g, 8, 8, ui.note < 0 ? PARTS[m] : noteName(ui.note), 48, c); if (S.rec) g.disc(214, 32, 14, INK[0], true);
  for (let i = 0; i < 16; i++) { const n = keyNote(S, 'w', i), on = S.held.w.has(i); g.rect(i * 15 + 1, 84, 13, 146, on ? c : n % 12 === 0 ? CHALK : mix(st[0], CHALK, 0.72)); if (n % 12 === 0) txt(g, i * 15 + 7.5, 212, 'C', 12, INKY, 0.5); } BLACK_X.forEach((x, i) => { g.rect(x * 15 - 5, 84, 10, 84, S.held.b.has(i) ? c : st[3]); });
}
function lengthSheet(g, S, ui, st) {
  const p = S.cur(S.part), m = S.part, its = lengthItems(S, ui), n = +its[0].txt(), own = ui.own && isDrum(m); g.cls(st[0]); txt(g, 8, 8, n, 64, CHALK); fitTxt(g, 232, 10, own ? DNAME[DRUMS[m][S.drum[m]]] : PARTS[m], 124, [28, 20, 14], INK[m], 1); txt(g, 232, 48, 'STEPS', 14, CHALK, 1);
  for (let r = 0; r < 4; r++) { const a = clamp(n - r * 16, 0, 16); g.rect(0, 84 + r * 10, W, 8, st[3]); g.rect(0, 84 + r * 10, a * 15, 8, INK[m]); } const s = S.stepOf(m); if (s >= 0) g.rect((s & 15) * 15, 84 + (s >> 4) * 10, 15, 8, CHALK); strips(g, S, st, its, INK[m]);
}
function help(g, S, ui, st, name) {
  const h = HELP[name] || ['HELP', 'NOW PRESS ANY', 'BUTTON']; g.cls(st[0]); for (let r = 0; r < 2; r++) for (let k = 0; k < 6; k++) { const b = BUTTONS[2 + r * 6 + k], on = b === name; g.rect(8 + k * 38, 10 + r * 38, 34, 32, on ? CHALK : st[2]); } if (name.startsWith('OCT')) { for (let r = 0; r < 2; r++) for (let k = 0; k < 6; k++) g.rect(8 + k * 38, 10 + r * 38, 34, 32, st[1]); g.poly(name === 'OCT-' ? [[90, 48], [140, 16], [140, 80]] : [[150, 48], [100, 16], [100, 80]], CHALK, true); }
  fitTxt(g, 8, 104, h[0], 224, [36, 28], INK[1]); fitTxt(g, 8, 162, h[1], 224, [20, 14], CHALK); fitTxt(g, 8, 194, h[2], 224, [20, 14], CHALK);
}
function spectrum(g, S, ui, st) {
  const x = (i) => i * 2 + 1, y = (v) => PH - 8 - v * 162, a = [...S.spec], T = punched(S, ui), f = S.P['ms.filter'].v; for (const [t, i] of [['100', 28], ['1K', 68], ['10K', 108]]) g.rect(i * 2, 0, 2, PH, st[1]);
  const pts = [[0, PH], ...a.map((v, i) => [x(i), y(v)]), [W, PH]]; g.poly(pts, st[2]); if (f < 62) g.rect(W * (0.15 + 0.85 * f / 62), 0, W, PH, st[3]); if (f > 66) g.rect(0, 0, (f - 66) / 61 * 190, PH, st[3]); g.path([...S.specMax].map((v, i) => [x(i), y(v)]), INK[1], 2, true); g.path(a.map((v, i) => [x(i), y(v)]), CHALK, 3, true);
  for (const [t, i] of [['100', 28], ['1K', 68], ['10K', 108]]) txt(g, i * 2 - 5, 6, t, 14, CHALK, 1); groups(g, S, ui, st);
}
// ---- punch-ins: 29 pictograms in a 26 px box, all cut from the same bars, wedges and discs
const B = (g, c, ...r) => { for (let i = 0; i < r.length; i += 4) g.rect(r[i], r[i + 1], r[i + 2], r[i + 3], c); }, V = (g, c, x, y, ...p) => { const q = []; for (let i = 0; i < p.length; i += 2) q.push([x + p[i], y + p[i + 1]]); g.poly(q, c, true); };
const half = (g, c, x, y, r) => g.poly(arc(0.5, 1, 16).map(([a, b]) => [x + (a - 0.5) * 2 * r, y + (b - 0.5) * 2 * r]), c, true);
const PIC = {
  REPEAT: (g, x, y, c) => [0, 9, 18].forEach((k) => half(g, c, x + k + 4, y + 20, 5)), 'TAPE STOP': (g, x, y, c) => B(g, c, x, y + 2, 3, 22, x + 5, y + 2, 4, 22, x + 12, y + 2, 5, 22, x + 21, y + 2, 5, 22), REVERSE: (g, x, y, c) => V(g, c, x, y, 26, 2, 26, 24, 2, 13), FREEZE: (g, x, y, c) => B(g, c, x, y + 3, 26, 4, x, y + 11, 26, 4, x, y + 19, 26, 4),
  HALF: (g, x, y, c) => half(g, c, x + 13, y + 20, 13), DOUBLE: (g, x, y, c) => { half(g, c, x + 6, y + 20, 6); half(g, c, x + 20, y + 20, 6); }, 'SEQ REV': (g, x, y, c) => B(g, c, x, y + 2, 5, 22, x + 7, y + 8, 5, 16, x + 14, y + 13, 5, 11, x + 21, y + 18, 5, 6), SHUFFLE: (g, x, y, c) => { g.line(x + 2, y + 4, x + 24, y + 22, c, 5, true); g.line(x + 2, y + 22, x + 24, y + 4, c, 5, true); },
  SCRATCH: (g, x, y, c) => g.path([[x + 1, y + 20], [x + 7, y + 5], [x + 13, y + 20], [x + 19, y + 5], [x + 25, y + 20]], c, 4, true), GATE: (g, x, y, c) => B(g, c, x, y + 5, 5, 16, x + 10, y + 5, 5, 16, x + 20, y + 5, 5, 16), 'SWING KILL': (g, x, y, c) => B(g, c, x, y + 3, 4, 14, x + 7, y + 3, 4, 14, x + 14, y + 3, 4, 14, x + 21, y + 3, 4, 14, x, y + 20, 25, 3), 'JUMP BACK': (g, x, y, c) => { V(g, c, x, y, 14, 2, 14, 24, 0, 13); B(g, c, x + 18, y + 2, 6, 22); }, 'PAGE LOOP': (g, x, y, c) => g.ring(x + 13, y + 13, 12, 7, c, true, 0.08, 0.92),
  'LOW PASS': (g, x, y, c) => V(g, c, x, y, 0, 6, 13, 6, 25, 24, 0, 24), 'HIGH PASS': (g, x, y, c) => V(g, c, x, y, 26, 6, 13, 6, 1, 24, 26, 24), BAND: (g, x, y, c) => V(g, c, x, y, 13, 2, 25, 24, 1, 24), 'KILL LOW': (g, x, y, c) => { B(g, c, x, y + 2, 26, 5, x, y + 10, 26, 5); g.frame(x, y + 18, 26, 6, c, 1); }, 'KILL MID': (g, x, y, c) => { B(g, c, x, y + 2, 26, 5, x, y + 18, 26, 6); g.frame(x, y + 10, 26, 5, c, 1); }, 'KILL HIGH': (g, x, y, c) => { B(g, c, x, y + 10, 26, 5, x, y + 18, 26, 6); g.frame(x, y + 2, 26, 5, c, 1); },
  'DLY THROW': (g, x, y, c) => B(g, c, x, y + 2, 7, 22, x + 10, y + 8, 5, 16, x + 18, y + 14, 3, 10, x + 24, y + 19, 2, 5), 'ECHO FRZ': (g, x, y, c) => B(g, c, x, y + 4, 4, 18, x + 7, y + 4, 4, 18, x + 14, y + 4, 4, 18, x + 21, y + 4, 4, 18), 'REV WASH': (g, x, y, c) => { g.ring(x + 13, y + 22, 13, 9.5, c, true, 0.75, 1.25); half(g, c, x + 13, y + 22, 6); }, CRUSH: (g, x, y, c) => B(g, c, x, y + 16, 8, 8, x + 9, y + 8, 8, 16, x + 18, y + 1, 8, 23), DRIVE: (g, x, y, c) => V(g, c, x, y, 0, 24, 4, 6, 8, 15, 13, 0, 18, 15, 22, 6, 26, 24),
  PUMP: (g, x, y, c) => { V(g, c, x, y, 0, 2, 26, 2, 13, 12); half(g, c, x + 13, y + 24, 9); }, ACID: (g, x, y, c) => ribbon(g, x, x + 7, y + 20, 7, c, y + 6, x + 25), 'OCT UP': (g, x, y, c) => { V(g, c, x, y, 13, 1, 25, 13, 1, 13); B(g, c, x + 1, y + 17, 24, 6); }, BUILD: (g, x, y, c) => V(g, c, x, y, 0, 24, 26, 24, 26, 2), DROP: (g, x, y, c) => { V(g, c, x, y, 1, 2, 25, 2, 13, 13); B(g, c, x, y + 18, 26, 6); },
};
// families sit together under one name: [name, first key, card x, card width, lower tier, effects]
const FAM = [[['LOOP', 0, 0, 75, 0, ['REPEAT', 'PAGE LOOP', 'JUMP BACK']], ['TAPE', 3, 30, 75, 1, ['TAPE STOP', 'REVERSE', 'FREEZE']], ['FILTER', 6, 77, 86, 0, ['LOW PASS', 'HIGH PASS', 'BAND']], ['KILL', 9, 120, 75, 1, ['KILL LOW', 'KILL MID', 'KILL HIGH']], ['ECHO', 12, 165, 75, 0, ['DLY THROW', 'ECHO FRZ', 'REV WASH']]],
  [['SPEED', 0, 0, 84, 0, ['HALF', 'DOUBLE', 'SCRATCH']], ['STEPS', 3, 30, 102, 1, ['SEQ REV', 'SHUFFLE', 'SWING KILL', 'GATE']], ['DIRT', 7, 87, 126, 0, ['CRUSH', 'DRIVE', 'PUMP', 'ACID', 'OCT UP']], ['BUILD', 12, 159, 78, 1, ['BUILD', 'DROP']]]];
const BANK = FAM.map((b) => b.flatMap((f) => f[5])), bankOf = (ui) => BANK[ui.pb ? 1 : 0];                    // all 29: PUNCH_A and PUNCH_B, sorted by what the hand looks for
const scaled = (g, X, Y, k) => { const a = (v) => X + v * k, b = (v) => Y + v * k, m = (p) => p.map(([x, y]) => [a(x), b(y)]); return { rect: (x, y, w, h, c) => g.rect(a(x), b(y), w * k, h * k, c), frame: (x, y, w, h, c) => g.frame(Math.round(a(x)), Math.round(b(y)), Math.round(w * k), Math.round(h * k), c, 1), poly: (p, c, q) => g.poly(m(p), c, q), line: (x, y, z, w, c, t, q) => g.line(a(x), b(y), a(z), b(w), c, t * k, q), path: (p, c, t, q) => g.path(m(p), c, t * k, q), disc: (x, y, r, c, q) => g.disc(a(x), b(y), r * k, c, q), ring: (x, y, r, i, c, ...q) => g.ring(a(x), b(y), r * k, i * k, c, ...q) }; };
function punchSheet(g, S, ui, st) {                                                               // FX held, no key yet: every family is a card with its name and signs, on a stalk down to its own keys
  g.cls(st[3]); txt(g, 8, 6, ui.pb ? 'OCT- BACK' : 'OCT+ MORE', 14, CHALK); if (ui.latch) txt(g, 232, 6, 'LATCH', 14, INK[0], 1);
  for (const low of [0, 1]) for (const [name, k0, x, w, tier, list] of FAM[ui.pb ? 1 : 0]) {
    if (tier !== low) continue; const c = low ? CHALK : INK[1], y = low ? 104 : 28, n = list.length, kx = k0 * 15; g.rect(kx + 1, y + 60, n * 15 - 2, 122 + 60 - y - 60, c); g.rect(x - 2, y - 2, w + 4, 70, st[3]); g.rect(x, y, w, 66, c); fitTxt(g, x + w / 2, y + 6, name, w - 4, [20, 14], INKY, 0.5);
    list.forEach((e, i) => { const sx = x + w / 2 + (i - (n - 1) / 2) * 25 - 11, on = S.fx.latched.has(e); if (on) g.rect(sx - 1, y + 33, 24, 28, INK[0]); PIC[e](scaled(g, Math.round(sx), y + 36, 22 / 26), 0, 0, INKY); g.rect(kx + i * 15 + 1, 184, 13, 18, on ? INK[0] : c); });
  }
  groups(g, S, ui, st, { on: (k) => S.fx.target < 0 || S.fx.target === k, tail: 'LATCH', tailOn: ui.latch, live: false });
}

// ---- frame
function frame(g, S, ui, dt) {
  const st = ground(S, ui), L = layer(S, ui); g.noclip(); g.cls(st[0]); follow(S, ui);
  if (ui.ask) { g.rect(0, 0, W, 240, st[3]); fitTxt(g, 120, 26, ui.ask.q, 224, [28, 20, 14], CHALK, 0.5); g.rect(0, 92, 119, 148, st[1]); g.rect(121, 92, 119, 148, INK[1]); txt(g, 60, 142, 'NO', 48, CHALK, 0.5); txt(g, 180, 146, 'YES', 36, INKY, 0.5); return; }
  if (L === 'step') stepSheet(g, S, ui, st); else if (L === 'crate') crate(g, S, ui); else if (L === 'scenes') scenes(g, S, ui, st); else if (L === 'hands') hands(g, S, ui, st); else if (L === 'length') lengthSheet(g, S, ui, st); else if (L === 'help') help(g, S, ui, st, ui.hk || (heldB(S, ui) === 'GLO' ? '' : ui.hb));
  else if (L === 'tools') { g.cls(st[3]); txt(g, 8, 8, 'COPY', 36, CHALK); cover(g, S, S.pat[0], 144, 6, 90); txt(g, 8, 58, 'TO A KEY', 20, CHALK); spines(g, S, ui, 100, ui.bank, (n) => n === ui.copied); g.rect(0, 199, W, 41, st[3]); groups(g, S, ui, st, { words: ['UNDO', 'REDO', 'RELOAD', 'WIPE'], on: () => 1, ink: () => CHALK, tail: null, live: false }); }
  else if (L === 'punch' && !S.fx.held.size) punchSheet(g, S, ui, st);
  else if (L === 'punch' || ui.scr === 'live') { const T = poster(g, S, ui, st), n = [...S.fx.held].pop(); if (n) fitTxt(g, 120, 206, n, 228, [28, 20], CHALK, 0.5); else groups(g, S, ui, st); const nx = S.next.find((v) => v >= 0), o = nx === undefined ? 0 : 66; if (!n) [...S.fx.latched].slice(0, 4).forEach((q, k) => { g.rect(204 - o - k * 38, 0, 36, 34, CHALK); PIC[q](g, 209 - o - k * 38, 4, INKY); }); if (!n && o) peek(g, nx); }
  else if (L === 'accent' || ui.scr === 'beat') (isDrum(S.part) ? beat : line)(g, S, ui, st, L); else if (ui.scr === 'spec') spectrum(g, S, ui, st); else if (ui.scr === 'song') song(g, S, ui, st); else if (ui.scr === 'set') settings(g, S, ui, st); else generic(g, S, ui, st);
  if (S.rec) g.frame(0, 0, W, H, S.playing || S.t % 800 < 500 ? hex('#FF2414') : st[0], 4);
  if (S.log && ui.logged !== S.log && /^(SAVED|COPIED|CLEARED|UNDO|REDO|NEW|MUTATED|RELOAD)/.test(S.log)) { const w = S.log.split(' '); const n = /\d+$/.test(S.log); say(ui, S, n ? w[0] : w[1] || 'DONE', n ? w[w.length - 1] : w[0], 1.5, 0); } ui.logged = S.log; sticker(g, S, ui, st);
}
const peek = (g, n) => { const k = STOCK[n % 8]; g.rect(178, 0, 62, 46, CHALK); g.rect(181, 0, 59, 43, k[2]); g.poly([[186, 12], [196, 21], [186, 30]], CHALK, true); txt(g, 236, 8, n + 1, 28, CHALK, 1); };   // the next record shows its corner until the bar turns
function follow(S, ui) {                                                                          // things that wait for the bar: quantised mutes, song recording
  const bar = S.playing ? S.step >> 4 : -1; if (bar !== ui.bar0) { ui.bar0 = bar; ui.qm.splice(0).forEach((f) => f()); if (bar > 0 && S.rec && ui.scr === 'song' && !S.songMode && S.song.length < 192) { S.song.push({ p: [...S.pat], mute: [...S.mute], rep: 1 }); ui.bar = S.song.length - 1; } }
}

// ---- hands on
const later = (S, ui, f) => (S.quant && S.playing ? ui.qm.push(f) : f());
function part(S, ui, i) { ui.step = null; S.part = clamp(i, 0, 3); }
function groupKey(S, ui, i, down) {
  const k = groupOf(i); if (k === 4) { S.fill = down ? 1 : 0; return; } if (!down) return; later(S, ui, () => { if (isRight(i)) S.solo[k] ^= 1; else if (S.solo.some(Boolean) && !S.solo[k]) S.solo = [0, 0, 0, 0]; else S.mute[k] ^= 1; });
}
function reload(S, ui) { S.pats[S.pat[0]] = structuredClone(ui.snap[S.pat[0]]); ui.flash = S.t + 500; S.log = 'RELOADED'; }
function stepKey(S, ui, i, down) {
  if (!down) { const q = ui.step; if (q && q.i === i) { if (q.was && !q.used && S.t - q.t < 260) S.toggleStep(S.part, S.drum[S.part], q.s); ui.step = null; } return; }
  const len = S.cur(S.part).m[S.part].len, s = ui.scr === 'beat' ? S.page * 16 + i : colOf(S, S.part, len, i); if (ui.scr === 'beat' && s >= len) { S.cur(S.part).m[S.part].len = (S.page + 1) * 16; }
  const e = S.stepAt(S.part, S.drum[S.part], s); ui.step = { i, s, was: e.on, used: false, t: S.t }; ui.spg = 0; if (!e.on) S.toggleStep(S.part, S.drum[S.part], s);
}
function playNote(S, ui, kind, i, down) {                                                         // the piano: sounds, and with REC on writes at the playhead (or step by step when stopped)
  if (!down) return; const n = keyNote(S, kind, i), b = S.part, p = S.cur(b), len = p.m[b].len; ui.note = n; S.level[b] = 0.8; S.last[b] = { note: n, len: 1 }; if (!S.rec) return; const s = S.playing ? S.step % len : ui.wr++ % len; Object.assign(p.b[b - 2][s], { on: 1, note: n }); S.touch();
}
const writes = (S, ui) => ui.scr === 'beat' || ui.scr === 'sound' || (S.rec && ui.scr === 'live');   // where white keys write steps; everywhere else they choose patterns
function patKey(S, ui, i, down, bank, one = -1) {                                                 // one key: that pattern, at the next bar. A second key while the first is held: a chain from one to the other
  if (!down) { if (ui.ck === i) ui.ck = -1; return; } const n = bank * 16 + i; if (ui.ck >= 0) { const a = bank * 16 + ui.ck; S.queue(Math.min(a, n)); S.chain = [Math.min(a, n), Math.max(a, n)]; } else { S.queue(n, one); ui.ck = i; }
}
function key(kind, i, down, S, ui) {
  if (ui.ask) { if (down && kind === 'w') { if (i > 7) ui.ask.yes(); ui.ask = null; } return; }
  const b = heldB(S, ui), L = b && !(HOLD[b] === 'help') ? HOLD[b] : null; if (b && down) ui.used = true;
  if (b === 'GLO') { if (down) ui.hk = ''; return; }
  if (!down && kind === 'w' && ui.ck === i) ui.ck = -1; if (!down) { S.fx.held.delete(ui.pk[kind + i]); delete ui.pk[kind + i]; }
  if (ui.step && ui.step.i === i && kind === 'w' && !down) return stepKey(S, ui, i, false); if (kind === 'b' && i === 10 && !down) S.fill = 0;
  if (ui.step && !isDrum(S.part) && down && !(kind === 'w' && i === ui.step.i)) { ui.step.used = true; const e = S.stepAt(S.part, 0, ui.step.s); e.note = clamp(keyNote(S, kind, i), 12, 60); S.touch(); say(ui, S, 'NOTE', noteName(e.note), 0, (e.note - 12) / 48, S.part); return; }
  if (L === 'punch') { if (kind === 'b') { if (!down) return; if (i === 10) { ui.latch ^= 1; if (!ui.latch) S.fx.latched.clear(); } else S.fx.target = S.fx.target === groupOf(i) ? -1 : groupOf(i); return; } const n = bankOf(ui)[i]; if (!n || !down) return; if (ui.latch) { S.fx.latched.has(n) ? S.fx.latched.delete(n) : S.fx.latched.add(n); } if (!ui.latch || S.fx.latched.has(n)) { S.fx.held.add(n); ui.pk[kind + i] = n; } ui.pt = S.t; ui.pcol = S.playing ? S.step % 16 : 0; return; }
  if (L === 'crate') { if (kind === 'b') { if (i === 10) { if (down) S.tap(); } else ui.one = down ? groupOf(i) : -1; return; } return patKey(S, ui, i, down, ui.bank, ui.one); }
  if (L === 'hands') { if (!isDrum(S.part)) return playNote(S, ui, kind, i, down); if (kind === 'b' && down) { ui.lastD = i; later(S, ui, () => { (ui.sol ? S.dsolo : S.dmute)[S.part][i] ^= 1; }); } return; }
  if (L === 'accent') { if (kind === 'w' && down) S.accent(S.part, S.page * 16 + i); return; }
  if (L === 'scenes') { if (!down) return; if (kind === 'w') { S.scene[i >> 3] = (i & 7) + 1; return; } [() => { S.quant ^= 1; }, () => { S.perfRec ^= 1; }, () => reload(S, ui), () => { ui.latch ^= 1; if (!ui.latch) S.fx.latched.clear(); }, () => { S.fill = 1; }][groupOf(i)](); return; }
  if (L === 'length') { if (kind === 'w' && down) { lengthItems(S, ui)[0].turn(S.page * 16 + i + 1 - +lengthItems(S, ui)[0].txt()); } return; }
  if (L === 'tools') { if (!down) return; if (kind === 'w') { ui.copied = ui.bank * 16 + i; S.copyPat(S.pat[0], ui.copied); return; } [() => S.undo(), () => S.redo(), () => reload(S, ui), () => { ui.ask = { q: 'WIPE ' + PARTS[S.part] + '?', yes: () => S.clearPart(S.part) }; }, () => {}][groupOf(i)](); return; }
  const scr = ui.scr;
  if (scr === 'set') { const [n, o] = SETTINGS[ui.set]; if (down && kind === 'w' && o === '!') ui.ask = { q: n + '?', yes: () => { if (/SAVE/.test(n)) S.save(); if (/CLEAR/.test(n)) [0, 1, 2, 3].forEach((p) => S.clearPart(p)); } }; return; }
  if (scr === 'song') { if (!down) return; if (kind === 'w') { ui.bar = (ui.bar & ~15) + i; while (S.song.length <= ui.bar) S.song.push(structuredClone(S.song[S.song.length - 1])); } else if (i === 10) { S.songMode ^= 1; S.songPos = ui.bar; S.pat = [...S.song[ui.bar].p]; } else { S.song[ui.bar].mute[groupOf(i)] ^= 1; S.touch(); } return; }
  if (scr === 'arp' && kind === 'b') { if (!down) return; const k = groupOf(i), p = other(S); ui.logged = ''; if (k === 0) S.generate(p); else if (k === 1) S.mutate(p); else if (k < 4) S.part = k; return; }
  if (kind === 'b') { if (isDrum(S.part) && (scr === 'beat' || scr === 'sound')) { if (!down) return; S.drum[S.part] = i; S.dlev[S.part][i] = 1; if (S.rec && S.playing) { const e = S.stepAt(S.part, i, S.step % S.cur(S.part).m[S.part].len); e.on = 1; S.touch(); } return; } return groupKey(S, ui, i, down); }
  if (writes(S, ui)) return stepKey(S, ui, i, down); if (scr === 'arp') return; patKey(S, ui, i, down, ui.lb); if (down && (scr !== 'live' || S.chain)) say(ui, S, S.chain ? 'CHAIN' : S.playing ? 'NEXT BAR' : 'PATTERN', S.chain ? S.chain.map((n) => n + 1).join('-') : ui.lb * 16 + i + 1, 0, 0);
}
const go = (S, ui, scr) => { ui.scr = scr; ui.tag = null; };
const TAP = { HOME: (S, ui) => go(S, ui, 'live'), FX: (S, ui) => go(S, ui, 'fx'), SEL: (S, ui) => go(S, ui, 'spec'), ENV: (S, ui) => { say(ui, S, 'HOLD ENV', 'ACCENT', 2, 0); }, LFO: (S, ui) => go(S, ui, { mix: 'strip', strip: 'master', master: 'mix' }[ui.scr] || 'mix'), EDIT: (S, ui) => go(S, ui, 'sound'), GLO: (S, ui) => go(S, ui, 'set'), SAVE: (S, ui) => { ui.logged = ''; S.save(); ui.snap = structuredClone(S.pats); }, ARP: (S, ui) => { if (S.part < 2) S.part = 2; go(S, ui, 'arp'); }, SEQ: (S, ui) => go(S, ui, ui.scr === 'beat' ? 'song' : 'beat') };
function btn(name, down, S, ui) {
  if (down && S.held.btn.has('GLO') && name !== 'GLO') { ui.hk = name; ui.used = true; return; }
  if (name === 'PLAY') { if (down) S.play(); return; } if (name === 'REC') { if (down) { S.rec = !S.rec; ui.wr = 0; ui.hb = 'REC'; ui.ht = S.t; ui.used = false; } return; }
  if (name.startsWith('OCT')) { if (!down) return; const d = name === 'OCT+' ? 1 : -1, L = heldB(S, ui) && HOLD[ui.hb]; if (L) ui.used = true; if (L === 'punch') ui.pb = d > 0 ? 1 : 0; else if (L === 'crate' || L === 'tools') ui.bank = d > 0 ? 1 : 0; else if (L === 'hands' && isDrum(S.part)) { ui.sol = d > 0 ? 1 : 0; ui.lastD = -1; } else if (L === 'hands' || ui.step && !isDrum(S.part)) { const p = S.P[`b${other(S)}.oct`]; S.turn(p.id, d); if (ui.step) ui.step.used = true; say(ui, S, 'OCTAVE', S.fmt(p.id), 0, S.norm(p.id), S.part); } else if (ui.scr === 'song') ui.bar = clamp(ui.bar + d * 16, 0, S.song.length - 1); else if (writes(S, ui)) S.page = clamp(S.page + d, 0, 3); else { ui.lb = d > 0 ? 1 : 0; say(ui, S, 'PATTERNS', d > 0 ? '17-32' : '1-16', 0, 0); } return; }
  if (down) { ui.hb = name; ui.ht = S.t; ui.used = false; ui.tag = null; ui.hk = ''; ui.lastD = -1; ui.note = -1; ui.one = -1; ui.ck = -1; ui.bank = S.pat[0] >> 4; ui.ask = null; return; }
  if (ui.hb !== name) return; if (!ui.used && S.t - ui.ht < 300) TAP[name]?.(S, ui); if (name === 'FX') { S.fx.held.clear(); ui.pk = {}; } ui.hb = null; ui.hk = '';
}
function turn(enc, d, S, ui) {
  const b = heldB(S, ui), raw = b && HOLD[b], L = raw === 'help' ? null : raw || (ui.step ? 'step' : null), fast = S.t - ui.lt < 45; if (b) ui.used = true; ui.lt = S.t;
  if (b === 'GLO') return; if (enc === 'PRESETS') { const n = clamp((S.next[S.part] >= 0 ? S.next[S.part] : S.pat[S.part]) + d, 0, 31); S.queue(n); say(ui, S, S.playing ? 'NEXT BAR' : 'PATTERN', n + 1, 0, 0); return; }
  if (enc === 'ALGO') { if (L === 'punch') { S.fx.target = clamp(S.fx.target + d, -1, 3); return; } part(S, ui, S.part + d); say(ui, S, isDrum(S.part) && ui.scr !== 'mix' ? DNAME[DRUMS[S.part][S.drum[S.part]]] : 'PART', PARTS[S.part], 0, 1, S.part); return; }
  if (enc === 'SELECT') {
    if (L === 'step') { ui.step.used = true; ui.spg = clamp(ui.spg + d, 0, stepItems(S, ui).length - 1); return; } if (L === 'length') { ui.own = d > 0; return; } if (L === 'crate' || L === 'tools') { ui.bank = d > 0 ? 1 : 0; return; }
    if (ui.scr === 'set') { ui.set = (ui.set + d + SETTINGS.length) % SETTINGS.length; return; } if (ui.scr === 'song') { if (S.held.w.size) S.song[ui.bar].rep = clamp(S.song[ui.bar].rep + d, 1, 16); else ui.bar = clamp(ui.bar + d, 0, S.song.length - 1); return; }
    if (isGeneric(ui.scr) || ui.scr === 'beat') { ui.pg[ui.scr] = clamp(pageOf(S, ui) + d, 0, pages(S, ui).length - 1); if (ui.scr === 'beat') say(ui, S, knobs(S, ui)[0].n, 'K1', 0, 0, S.part); return; } S.turn('xf', d * (fast ? 4 : 2)); say(ui, S, 'A TO B', Math.round(S.norm('xf') * 100) + '%', 0, S.norm('xf')); return;
  }
  const k = +enc[1] - 1; if (ui.scr === 'set' && !L) { const o = SETTINGS[ui.set][1]; if (Array.isArray(o)) S.set[ui.set] = clamp(S.set[ui.set] + d, 0, o.length - 1); else if (o !== '!') S.set[ui.set] = clamp(S.set[ui.set] + d, 1, 16); return; }
  ui.k3 = k; if (ui.step) ui.step.used = true; const its = knobs(S, ui, L), it = its[k]; if (!it) return; it.turn(d, fast); if (S.rec && S.playing && it.id) S.motion[it.id] = 1;
  say(ui, S, it.n, it.txt(), k, clamp(it.norm(), 0, 1), it.part ?? (it.id ? (/^[dmb]\d/.test(it.id) ? +it.id[1] : -1) : L === 'step' || L === 'length' ? S.part : -1), it.bi);
}
function lights(S, ui) {
  const w = Array(16).fill(0), b = Array(11).fill(0), hb = heldB(S, ui), L = hb && HOLD[hb], now = S.playing ? S.step % 16 : -1, on = { live: 'HOME', fx: 'FX', spec: 'SEL', mix: 'LFO', strip: 'LFO', master: 'LFO', sound: 'EDIT', set: 'GLO', arp: 'ARP', beat: 'SEQ', song: 'SEQ' }[ui.scr], bt = Object.fromEntries(BUTTONS.map((n) => [n, n === on || n === hb ? 1 : 0.4])); bt.PLAY = S.playing ? 1 : 0.4; bt.REC = S.rec ? 2 : 0.4; bt.SAVE = S.dirty ? 1 : 0.4;
  const grp = (f) => b.forEach((_, i) => { b[i] = i < 10 ? f(groupOf(i)) : S.fill ? 1 : 0.4; });
  for (let i = 0; i < 16; i++) {
    if (ui.ask) w[i] = i > 7 ? 2 : 0.4; else if (L === 'punch') { const n = bankOf(ui)[i]; w[i] = !n ? 0 : S.fx.held.has(n) || S.fx.latched.has(n) ? 1 : 0.4; } else if (L === 'crate' || L === 'tools') { const n = ui.bank * 16 + i; w[i] = n === S.pat[0] ? 1 : S.next.includes(n) ? 2 : S.empty(n) ? 0 : 0.4; } else if (L === 'scenes') w[i] = S.scene[i >> 3] === (i & 7) + 1 ? 1 : 0.4; else if (L === 'hands') w[i] = isDrum(S.part) ? 0 : 0.4;
    else if (ui.scr === 'song') w[i] = i === (ui.bar & 15) ? 1 : S.song[(ui.bar & ~15) + i] ? 0.4 : 0; else if (ui.scr === 'set' || (ui.scr === 'arp' && !L)) w[i] = 0; else if (!L && !writes(S, ui)) { const n = ui.lb * 16 + i; w[i] = S.next.includes(n) ? 2 : n === S.pat[0] || (S.chain && n >= S.chain[0] && n <= S.chain[1]) ? 1 : S.empty(n) ? 0 : 0.4; }
    else { const len = S.cur(S.part).m[S.part].len, s = ui.scr === 'beat' ? S.page * 16 + i : colOf(S, S.part, len, i), a = L === 'accent' ? accents(S)(s) : S.stepAt(S.part, S.drum[S.part], s).on; w[i] = i === now ? (a ? 2 : 1) : a ? 1 : 0; }
  }
  if (L === 'hands' && isDrum(S.part)) b.forEach((_, i) => { b[i] = S.heardD(S.part, i) ? 1 : 0.4; }); else if (L === 'hands') b.fill(0.4); else if (!L && isDrum(S.part) && (ui.scr === 'beat' || ui.scr === 'sound')) b.forEach((_, i) => { b[i] = i === S.drum[S.part] ? 1 : S.dlev[S.part][i] > 0.4 ? 1 : 0.4; }); else if (ui.scr === 'arp' || L === 'tools' || L === 'scenes') grp(() => 0.4); else grp((k) => (S.heard(k) ? 1 : 0.4));
  return { w, b, btn: bt };
}

export default {
  id: 'xx', name: 'SLEEVE NOTES', line: 'Every pattern is a record sleeve you can play: what is solid sounds, what is hollow is silent.',
  init: (S) => ({ scr: 'live', pg: {}, spg: 0, tag: null, hb: null, ht: 0, used: false, hk: '', step: null, bank: 0, lb: 0, one: -1, ck: -1, pb: 0, pk: {}, pt: 0, pcol: 0, latch: 0, sol: 0, lastD: -1, note: -1, own: false, bar: 0, bar0: -1, set: 0, ask: null, qm: [], flash: 0, copied: -1, wr: 0, lt: 0, logged: '', snap: structuredClone(S.pats) }),
  frame, key, btn, turn, lights,
  relabel: { FX: 'EFFECTS / punch', SEL: 'SPECTRUM / hands', ENV: 'hold: ACCENT', LFO: 'MIXER', EDIT: 'SOUND', GLO: 'SETTINGS / help', HOME: 'LIVE / crate', SAVE: 'SAVE / copy', ARP: 'WRITER / scenes', SEQ: 'STEPS, SONG / length', PLAY: 'PLAY', REC: 'RECORD', 'OCT-': '16 BACK', 'OCT+': '16 ON', SELECT: 'CROSSFADE / page', PRESETS: 'PATTERN', ALGO: 'PART', K1: 'FILTER', K2: 'PUMP', K3: 'CUTOFF', K4: 'RESO' },
  coverage: [
    ['play, stop', 'PLAY'], ['record', 'REC: a red edge; white keys on LIVE then write steps; keys, knobs and song bars are written'], ['switch pattern', 'one white key on LIVE (OCT+: 17-32); also PRESETS, or hold HOME + white key'], ['pattern of one part', 'hold HOME + a key of its black group + white key'], ['chain patterns', 'on LIVE: hold the first white key, press the last'], ['mute part', 'left black key(s) of its group'], ['solo part', 'right black key of its group'], ['mute, solo one drum', 'hold SEL + black key; OCT+ solo, OCT- mute'], ['choose part', 'ALGORITHM'], ['choose drum', 'black key on STEPS or SOUND'],
    ['tempo, swing', 'hold HOME + KNOB 1, 2'], ['tap tempo', 'hold HOME + last black key'], ['master filter, PUMP', 'KNOB 1, KNOB 2 on LIVE'], ['303 cutoff and reso', 'KNOB 3, 4 on LIVE'], ['FILL', 'hold the last black key'], ['29 punch-ins', 'hold FX + white key: LOOP TAPE FILTER KILL ECHO; OCT+: SPEED STEPS DIRT BUILD'], ['repeat length, effect amount, fall', 'hold FX + KNOB 1, 2, 3'], ['latch punch-ins', 'hold FX + last black key'], ['aim punch-ins', 'hold FX + black group, or ALGORITHM'], ['quantise mutes', 'hold ARP + first black group (WAIT)'], ['scenes A and B', 'hold ARP + white 1-8, 9-16'], ['crossfader', 'SELECT on LIVE'], ['RELOAD', 'hold ARP or SAVE + third black group'], ['record a performance', 'hold ARP + second black group (TAKE)'], ['spectrum', 'SEL; LIVE knobs, mutes and patterns stay'],
    ['drum steps', 'white keys on STEPS and SOUND, or on LIVE with REC on'], ['up to 64 steps', 'OCT- and OCT+ on STEPS'], ['accent', 'hold ENV + white key'], ['303 pitch, octave', 'hold a step + piano key or KNOB 1; OCT shifts'], ['303 length, tie, rest, slide, accent', 'hold a step + KNOB 2, 3, 4; key off = rest'], ['play and record notes', 'hold SEL: the keybed is a piano; REC writes'], ['record drums', 'STEPS, REC on, black keys'], ['force, chance and conditions, ratchet, micro-timing', 'hold a step + KNOB 1-4 (303: SELECT once)'], ['ratchet ramp and pitch, silent step', 'hold a step, SELECT, KNOB 1-3'], ['parameter locks', 'hold a step, SELECT further, turn'], ['length of a machine or one drum', 'hold SEQ + white key or KNOB 1; SELECT picks drum'], ['rate, direction, transpose', 'hold SEQ + KNOB 2, 3, 4'], ['copy pattern', 'hold SAVE + white key'], ['undo, redo, clear', 'hold SAVE + black group 1, 2, 4'], ['new line, mutate', 'ARP, black group 1, 2'], ['density, accents, slides, octaves, root, scale, auto-mutate', 'ARP, KNOB 1-4, SELECT'],
    ['every drum sound knob, drive, distortion, level, pan, reverb, delay', 'EDIT, KNOB 1-4, SELECT'], ['every 303 sound knob', 'EDIT, KNOB 1-4, SELECT'], ['knob-motion recording', 'REC on, turn'], ['part level, pan, reverb, delay, sends C D, bus B', 'LFO, KNOB 1-4 = the four parts, SELECT'], ['EQ, low cut, bells, comp, drive, two inserts', 'LFO twice, SELECT'], ['master drive, comp, pump, filter, bus comp', 'LFO three times, SELECT'], ['meters, gain reduction', 'on LIVE blocks, MIXER, MASTER'], ['reverb, delay, slots C and D, return levels', 'FX, SELECT'], ['song: patterns and mutes per bar', 'SEQ twice; white = bar, KNOB 1-4 = parts, black = mute'], ['song repeat', 'hold bar key + SELECT'], ['play the song', 'SONG, last black key'], ['record a song', 'SONG, REC on, play'], ['settings, autosave', 'GLO, SELECT, KNOB 1'], ['save', 'SAVE'], ['yes or no', 'left half of the white keys no, right half yes'], ['what does this do', 'hold GLO, press any button; or hold EDIT, LFO, REC'], ['big readout', 'turn anything'],
  ],
  stills: [
    ['The curtain: the master filter cuts the picture, and what it covers goes hollow', 'play\nwait 1500\nturn K1 -16\nwait 1400'],
    ['The crate: the next record beside the one that plays', 'play\nwait 900\nhold HOME\nwait 300\nkey w6\nwait 100'],
    ['Beat repeat: the poster repeats one slice of itself', 'play\nwait 600\nhold FX\nwait 300\nhold w0\nwait 300'],
    ['The mixer: four parts under four knobs', 'play\nwait 1000\npress LFO\nwait 500'],
  ],
  specimen(g, S) { const st = STOCK[0]; g.noclip(); g.cls(st[0]); txt(g, 14, 8, '0', 150, CHALK); txt(g, 226, 8, '8', 150, INK[1], 1); txt(g, 120, 170, '0863B5S1I', 20, CHALK, 0.5); txt(g, 120, 200, '0 8 6 3 B 5 S 1 I', 14, INK[2], 0.5); txt(g, 120, 220, '909 808 303A 303B', 14, INK[3], 0.5); },
  tour: [
    { title: 'Read the sleeve', say: 'One bar is one poster. The big 1 is the pattern, half-discs are kicks, teeth at the top are hats, ribbons are the two 303s. The light column is now.', do: 'wait 400\nplay\nwait 2600' },
    { title: 'Mute the 303A', say: 'The black keys come in five groups; each group is a part. The left key of the third group mutes the 303A: its ribbon goes hollow. Hollow always means silent.', do: 'key b5\nwait 2000\nkey b5\nwait 800' },
    { title: 'Sweep the master filter', say: 'KNOB 1 lowers a curtain over the top of the poster. What it covers goes hollow, highs first.', do: 'turn K1 -10\nwait 300\nturn K1 -14\nwait 1600\nturn K1 24\nwait 900' },
    { title: 'Hold a beat repeat', say: 'Hold FX: the effects stand in named families over their keys. The first key of LOOP repeats one slice of the poster. Let go and it is whole again.', do: 'hold FX\nwait 900\nhold w0\nwait 1600\nlet w0\nwait 300\nlet FX\nwait 700' },
    { title: 'Write a clap', say: 'SEQ opens one drum over the sixteen white keys. The seventh black key picks the clap; white key 8 adds a hit. Hold a key and that one step fills the screen.', do: 'press SEQ\nwait 700\nkey b6\nwait 900\nkey w7\nwait 900\nhold w7\nwait 500\nturn K3 2\nwait 1300\nlet w7\nwait 500' },
    { title: 'Bend the 303 line', say: 'ALGORITHM moves to the 303A. Hold step 9 and press a piano key: the ribbon jumps to that note. KNOB 3 makes it slide into the next one.', do: 'turn ALGO 2\nwait 1300\nhold w8\nwait 500\nkey w9\nwait 1200\nturn K3 1\nwait 1300\nlet w8\nwait 1300' },
    { title: 'Put delay on the 303A', say: 'FX opens the delay. KNOB 1 sends the 303A into it (here from nothing to full): each echo is a copy, as far away as the delay is long. On LIVE the echoes trail the ribbon.', do: 'press FX\nwait 800\nturn K1 -45\nwait 1400\nturn K1 60\nwait 1500\npress HOME\nwait 1500' },
    { title: 'Change the record', say: 'On LIVE one white key is one pattern. Press the sixth: its corner shows at the top until the bar turns, then the whole sleeve changes. Hold HOME to see the crate: sixteen spines over sixteen keys.', do: 'key w5\nwait 900\nwait 2200\nhold HOME\nwait 1400\nlet HOME\nwait 900' },
  ],
};
