// SECOND SUMMER: acid house, 1988. One huge smiley is the groove: its eyes are the two 303s, its grin is the two drum machines.
import { ramp, soft, out3, back, lerp, grab, put, big, make, v, S, ui, C, T, R, N, spr, mask, slab, hex, clamp, hash, wrap, ORDER, TITLE, vis, ez, numerals, grow, capText, cable, MID, NAR, BOLD, FAT } from '../core/kit.js';

const INK = hex('#120A18'), YEL = hex('#FFE500'), SHD = hex('#FFA300'), WHT = hex('#FFFFFF'), HEAT = hex('#FF3B1F');
// five flyer papers: ground, second ink, third ink
const PAPER = [['PINK', '#FF2E93', '#7A1FD1', '#19E3E3'], ['BLUE', '#1E50FF', '#0B1A8C', '#FF5AC8'], ['GREEN', '#00C46A', '#00594A', '#FF4FA0'], ['ORANGE', '#FF6A1A', '#B3123F', '#25D7FF'], ['ULTRA', '#5B16C9', '#24075E', '#3CFF8A']].map(([n, ...c]) => [n, ...c.map(hex)]);
let A = 0, B = 0, D3 = 0;
const oval = (x, y, rx, ry, c) => { for (let j = -Math.ceil(ry); j <= ry; j++) { const w = Math.round(rx * Math.sqrt(Math.max(0, 1 - (j / (ry + 0.4)) ** 2)) * 2) / 2; if (w > 0) R(Math.round(x - w), Math.round(y + j), Math.max(1, Math.round(w * 2)), 1, c); } };
// a smiley of any size. q 0..1: how happy (flat to wide open); look: a little sideways glance
const face = (x, y, r, q = 0.7, o = {}) => {
  const c = o.c ?? YEL; v.disc(x, y, r + 1, INK); v.disc(x, y, r, c); if (r > 5) v.ring(x, y, r, r - 1.4, o.sh ?? SHD, false, 0.3, 0.6); if (r < 5) { R(x - 2, y - 2, 1, 2, INK); R(x + 1, y - 2, 1, 2, INK); R(x - 2, y + 1, 4, 1, INK); return; }
  const e = r * 0.33, ey = y - r * 0.27; if (o.x) for (const s of [-1, 1]) for (let i = -2; i <= 2; i++) { R(Math.round(x + s * e) + i - 1, Math.round(ey) + i, 1, 1, INK); R(Math.round(x + s * e) + i - 1, Math.round(ey) - i, 1, 1, INK); } else for (const s of [-1, 1]) oval(x + s * e + (o.look || 0), ey, Math.max(0.8, r * 0.11), Math.max(1, r * 0.24 * (o.blink ? 0.2 : 1)), INK);
  const w = Math.round(r * 0.6), d = r * 0.5 * q, t = Math.max(1, Math.round(r * 0.13)); for (let i = -w; i < w; i++) { const u = 1 - ((i + 0.5) / w) ** 2, y0 = y + r * 0.22, a = Math.round(y0 + d * u); R(Math.round(x + i), q > 0.6 ? Math.round(y0 + d * u * 0.35) : a, 1, q > 0.6 ? Math.max(t, a - Math.round(y0 + d * u * 0.35) + t) : t, INK); }
};
const mini = ['.#####.', '##o#o##', '##o#o##', '#######', '#o###o#', '##ooo##', '.#####.'], sad = ['.#####.', '#######', '##o#o##', '#######', '##ooo##', '#######', '.#####.'];
const dot = (x, y, c, off) => spr(x, y, off ? sad : mini, { '#': c, o: INK });
const rays = (x, y, h, a, b, n = 14, cx = 60, cy = 60, tw = 0) => { for (let j = y; j < y + h; j++) for (let i = 0; i < N; i++) { const q = Math.floor((Math.atan2(j + 0.5 - cy, i + 0.5 - cx) / 6.28318 + tw) * n * 2); v.b[j * 240 + i] = q & 1 ? a : b; } };
const K = {
  id: 'sm', name: 'SECOND SUMMER', line: 'Acid house, 1988. One huge smiley is the whole groove: its eyes are the two 303s, its grin is the two drum machines.', themes: PAPER.map((p) => p[0]), C: {},
  titles: [grow(MID, { cols: [2], rows: [2, 5], dx: 2, dy: 1 }), grow(MID, { rows: [2, 5], dx: 1, dy: 1 }), BOLD, MID, NAR], values: [numerals(14, 26, 5, 3), numerals(10, 16, 3, 2), numerals(8, 13, 3, 1), FAT, BOLD, MID, NAR],
  pal(u) { [, A, B, D3] = PAPER[u.hue]; Object.assign(C, { bg: A, pan: WHT, ink: INK, line: INK, track: INK, hdr: INK, hdrInk: YEL, text: INK, dimText: WHT, on: YEL, onInk: INK, off: B, offInk: A, hot: D3, hotInk: INK, key: WHT, white: WHT, plot: INK, plotInk: YEL, plotLo: B, fam: [YEL, D3, WHT, YEL, D3], send: [YEL, D3, WHT, HEAT] }); },
  // a knob is a face that fills up with yellow and cheers up
  knob(x, y, r, q) { r += r > 8 ? 1 : 0; v.disc(x, y, r + 1, INK); v.disc(x, y, r, hex('#CFC9DA')); const Y = Math.round(y + r - q * 2 * r); v.clip(x - r - 1, Y, 2 * r + 3, y + r - Y + 1); v.disc(x, y, r, YEL); v.noclip(); if (q > 0.02 && q < 0.98) { v.clip(x - r, Y, 2 * r, 1); v.disc(x, y, r - 1, SHD); v.noclip(); } const e = Math.max(1, Math.round(r * 0.33)); for (const s of [-1, 1]) oval(x + s * e, y - r * 0.25, r > 9 ? 1 : 0.6, r * 0.25, INK); const w = Math.round(r * 0.55), k = (q - 0.35) * r * 0.75; for (let i = -w; i < w; i++) R(x + i, Math.round(y + r * 0.42 + k * (0.5 - ((i + 0.5) / w) ** 2)), 1, r > 12 ? 3 : 2, INK); },
  big(x, y, r, q) { K.knob(x, y, r, q); },
  cap(x, y, w, h, o) { slab(x, y, w - 1, h, INK, 2); slab(x + 1, y + 1, w - 3, h - 3, o.lit ? YEL : o.off ? B : WHT, 1); capText(x, y, w - 1, h - 2, o, o.off ? A : INK); },
  hit(x, y, w, h, now) { if (h < 1) return; const c = now ? YEL : D3; R(x, y - h, w - 1, h, c); if (h > 9 && w > 6) { R(x + 1, y - h + 2, 1, 2, INK); R(x + 4, y - h + 2, 1, 2, INK); R(x + 1, y - h + 6, 4, 1, INK); } else R(x, y - h, w - 1, 1, WHT); },
  ground(y, h) { R(0, y, N, h, A); R(0, y + h - 5, N, 5, B); },
  step(x, y, h, e, acc, now, i) { // every hit is a balloon; the harder, the higher
    const Y = y + h; if (!e) { R(x + 2, Y - 3, 2, 2, A); return; } R(x + 1, Y - 3, 4, 2, now ? WHT : i % 4 ? INK : YEL); if (now) R(x + 2, y, 2, h - 4, WHT); if (!e.on) return;
    const t = Math.round((h - 13) * (0.15 + 0.85 * e.vel / 127)), n = e.rat ? Math.min(4, [1, 2, 3, 4, 6, 8, 2, 2, 3, 4, 6, 8][e.rat]) : 1, top = Y - 8 - t; R(x + 2, top + 6, 1, Y - 3 - top - 6, INK); for (let k = n - 1; k >= 0; k--) { const yy = top + k * 5; v.disc(x + 3, yy + 3, 4, INK); dot(x - 1 + 0, yy, now ? WHT : acc ? HEAT : e.cond ? A : YEL, e.cond); } if (e.lock) R(x + 1, Y - 7, 4, 3, D3);
  },
  rollBg(y, h) { R(0, y, N, h, B); }, cell(x, y, h, i, on, now) { R(x, y, 6, h, now ? A : on ? (i % 4 ? B : B) : INK); R(x, y + h - 3, 6, 2, !on ? INK : i % 4 ? A : YEL); if (!(i % 4) && !now) R(x, y, 1, h - 4, A); },
  slide(x0, y0, x1, y1) { const P = Array.from({ length: 15 }, (_, i) => { const t = i / 14, u = t * t * (3 - 2 * t); return [x0 + (x1 - x0) * t, y0 + (y1 - y0) * u]; }); cable(P, INK, 7); cable(P, SHD, 5); cable(P, YEL, 3); }, // an acid worm
  note(x, y, w, e, hot) { const c = e.acc ? HEAT : hot ? WHT : YEL; if (w > 7) { slab(x + 2, y - 3, w - 1, 7, INK, 2); slab(x + 2, y - 2, w - 2, 5, c, 1); } v.disc(x + 3, y, 5, INK); dot(x - 1, y - 3, c); },
  pitch(e) { R(4, 62, 71, 56, B); slab(4, 62, 71, 56, INK, 2); slab(5, 63, 69, 54, B, 2); const q = (e.note - 12) / 48, ry = 5 + q * 19; for (const s of [0, 1]) { oval(26 + s * 27, 90, 11, 25, INK); oval(26 + s * 27, 90, 10, 24, WHT); oval(26 + s * 27, 90 + (24 - ry) * (1 - 2 * q) * 0.5, 6, ry, INK); if (e.acc) R(27 + s * 27, 82, 3, 5, YEL); } if (e.sld) { R(25, 106, 3, 11, D3); R(52, 104, 3, 13, D3); } }, // two eyes: high notes open them wide
  patternArt(n, x, y, w, h, lit) { slab(x, y, w, h, INK, 2); const p = PAPER[(ui.hue + 1 + n) % 5]; v.clip(x + 1, y + 1, w - 2, h - 2); rays(y + 1 - y, y + 1, h - 2, p[1], p[2], 5 + n % 7, x + w / 2, y + h / 2, (n * 0.07) % 1); v.noclip(); R(0, y, x, h, A); R(x + w, y, N - x - w, h, A); v.frame(x, y, w, h, INK, 1); v.disc(x + w / 2, y + h / 2, 21, INK); v.disc(x + w / 2, y + h / 2, 20, lit ? YEL : SHD); T(x + w / 2 + 1, y, String(n + 1), 32, [numerals(13, 24, 5, 2), numerals(12, 22, 4, 2)], INK, 0.5, h); },
  avatar(p, x, y, o) { face(x, y, 6, o.on ? 0.55 + (o.hit || 0) * 0.4 : 0, { c: o.on ? YEL : B, sh: o.on ? SHD : B, x: !o.on }); },
  scenes(q) { ['A', 'B'].forEach((t, i) => { const k = i ? q : 1 - q, x = i ? 89 : 31; face(x, 45, 20, k, { c: k > 0.5 ? YEL : k > 0.2 ? SHD : B, sh: SHD, look: i ? -1 : 1 }); T(i ? 113 : 7, 22, t, 14, [FAT], INK, 0.5); }); },
  channel(p, x, q, l, b, t) { if (b) { K.knob(x + 13, 46, 11, q); T(x + 13, 66, t, 27, [BOLD, MID, NAR], INK, 0.5); for (let i = 0; i < 6; i++) R(x + 2 + i * 4, 84, 3, 12, l * 6 > i + 0.3 ? YEL : B); return; } const y = Math.round(92 - q * 58); R(x + 12, y + 8, 2, 98 - y, INK); R(x + 3, 24, 3, 80, INK); R(x + 3, 104 - Math.round(80 * clamp(l * q * 1.15, 0, 1)), 3, Math.round(80 * clamp(l * q * 1.15, 0, 1)), l > 0.85 ? HEAT : YEL); face(x + 15, y, 10, 0.35 + l * 0.65, { x: !vis(p), c: vis(p) ? YEL : B, sh: vis(p) ? SHD : B }); }, // balloons
  squeeze(g) { slab(4, 62, 97, 56, INK, 2); slab(5, 63, 95, 54, B, 2); const h = Math.round(23 - g * 13), w = Math.round(23 + g * 17), y = 113 - h; R(12, 113, 81, 3, INK); R(12, y - h - 5, 81, 4, WHT); R(50, 63, 5, y - h - 68, WHT); oval(52, y, w + 1, h + 1, INK); oval(52, y, w, h, YEL); for (const s of [-1, 1]) oval(52 + s * w * 0.34, y - h * 0.25, 2, Math.max(1.5, h * 0.25), INK); const m = Math.round(w * 0.55); for (let i = -m; i < m; i++) R(52 + i, Math.round(y + h * 0.2 + h * 0.4 * (1 - (i / m) ** 2)), 1, 3, INK); }, // the compressor sits on the smiley
  swatch(i, x, y, w, h) { const p = PAPER[i]; R(x, y, w, h, INK); R(x, y, w, h - 12, p[1]); R(x, y + h - 12, w, 6, p[2]); R(x, y + h - 6, w, 6, p[3]); }, poster() { face(60, 42, 18, 0.9); },
};
const D1 = numerals(8, 14, 3, 1), D2 = numerals(9, 14, 3, 2), D4 = numerals(7, 14, 2, 1);
const drip = Array.from({ length: 120 }, (_, i) => hash(i >> 2, 9)), sparkle = ['..#..', '..#..', '#####', '..#..', '..#..'];
// the big face. Filter: the low pass drains the yellow from the top, the high pass from the bottom
const CX = 60, CY = 65, RR = 52;
const groove = () => {
  const f = S.P['ms.filter'].v, lp = f < 62 ? (62 - f) / 62 : 0, hp = f > 66 ? (f - 66) / 61 : 0, t0 = CY - RR + lp * RR * 1.5, b0 = CY + RR - hp * RR * 1.5, pump = S.playing ? Math.round(S.dlev[0][0] * vis(0) * 2) : 0;
  v.disc(CX, CY, RR + 2, INK); v.disc(CX, CY, RR, B); for (let j = CY - RR; j <= CY + RR; j++) { const w = Math.sqrt(Math.max(0, RR * RR - (j + 0.5 - CY) ** 2)), x0 = Math.round(CX - w), x1 = Math.round(CX + w); for (let i = x0; i < x1; i++) { if ((lp && j < t0 + drip[i] * 9) || (hp && j > b0 - drip[i] * 9)) continue; const d = Math.hypot(i + 0.5 - CX + 7, j + 0.5 - CY + 7); v.b[j * 240 + i] = d > RR + 3 ? SHD : YEL; } }
  if (!lp) { R(CX - 36, CY - 26, 4, 7, WHT); R(CX - 33, CY - 32, 4, 5, WHT); }
  for (const [p, x] of [[2, CX - 19], [3, CX + 19]]) { // eyes: open while a note sounds, tall when it is high, a tear for a slide, a glint for an accent
    const h = S.last[p], on = vis(p), live = S.playing && h && S.count - h.at < h.len * (h.sld ? 1.05 : 0.8), to = !on ? 0 : !S.playing ? 12 : live ? 6 + clamp((h.note - 16) / 28, 0, 1) * 12 : 2.5, ry = ez(ui, 'eye' + p, to, 40), y = CY - 16;
    if (!on) { for (let i = -6; i <= 6; i++) { R(x + i - 1, y + i, 3, 2, INK); R(x + i - 1, y - i, 3, 2, INK); } continue; } if (live && h.sld) { const n = Math.round(6 + 12 * clamp(S.count - h.at, 0, 1)); R(x - 2, y + 4, 5, n + 5, INK); R(x - 1, y + 4, 3, n + 4, D3); } oval(x, y, 7, ry, INK); if (ry > 5) { R(x + 1, Math.round(y - ry * 0.55), 3, Math.round(ry * 0.4), h?.acc && live ? HEAT : WHT); } if (ui.pend.has('m' + p) && S.count % 1 < 0.5) R(x - 7, y - 1, 14, 3, D3); if (S.solo[p]) mask(x - 2, y - 26 + 3, sparkle, INK);
    if (p === S.part) { for (let i = -8; i <= 8; i++) R(x + i, Math.round(CY - 38 + i * i / 22), 1, 3, INK); }
  }
  // the grin: outer row 909, inner row 808, left to right = steps 1 to 16
  const at = (r, i) => { const a = Math.PI * (0.94 - 0.88 * (i + 0.5) / 16); return [CX + Math.cos(a) * r, CY + 3 + Math.sin(a) * r * 0.97]; };
  for (let j = CY - 2; j < CY + 48; j++) for (let i = CX - 44; i < CX + 44; i++) { const dx = i + 0.5 - CX, dy = (j + 0.5 - CY - 3) / 0.97, d = Math.hypot(dx, dy); if (dy >= 0 && d < 42 && d > 21 - pump) v.b[j * 240 + i] = INK; } v.disc(CX - 31.5, CY + 3, 10, INK); v.disc(CX + 31.5, CY + 3, 10, INK);
  for (const p of [0, 1]) { const c = S.cur(p), len = c.m[p].len, now = S.stepOf(p), pg = now > 15 ? now - now % 16 : 0, on = vis(p), r = p ? 26.5 : 36.5; for (let i = 0; i < 16; i++) { const s = pg + i, [x, y] = at(r, i); if (s >= len) continue; let k = 0; c.d[p].forEach((q, d) => { if (q[s % (c.dl[p][d] || len)].on && (S.heardD(p, d) || !on)) k = Math.max(k, d ? (d > 6 ? 1 : 2) : 3); }); const w = s === now, z = p ? 2.5 : 3.6, col = !on ? B : w ? WHT : k === 3 ? HEAT : k === 2 ? YEL : k ? D3 : 0; if (w && on) v.disc(x, y, z + (p ? 0.5 : 1), WHT); if (col && k) v.disc(x, y, k > 1 ? z : z - 1, w ? (k === 3 ? HEAT : SHD) : col); else if (!w) R(Math.round(x) - 1, Math.round(y) - 1, 2, 2, on ? hex('#5A4A66') : B); } }
};
const corners = () => {
  const n = S.next[S.part], bl = n < 0 || S.count % 1 < 0.5; slab(0, 0, 25, 19, INK, 1); T(12, 1, String((n >= 0 ? n : S.pat[S.part]) + 1), 22, [D2, D1, D4], bl ? YEL : B, 0.5, 17); slab(92, 0, 28, 19, INK, 1); T(118, 1, String(Math.round(S.P.bpm.v)), 26, [D4], S.playing ? WHT : D3, 1, 17);
  slab(0, 107, 25, 13, INK, 1); T(12, 107, S.fill ? 'FILL' : TITLE[S.part], 23, [BOLD, MID, NAR], S.fill ? D3 : YEL, 0.5, 13); slab(101, 107, 19, 13, INK, 1); if (S.rec) v.disc(110, 113, 4, HEAT); else for (let i = 0; i < 4; i++) R(103 + i * 4, 111, 3, 5, S.playing && ((S.count >> 2) & 3) === i ? YEL : B);
};
K.screens = {
  live() { rays(0, 0, 120, A, B, 9, CX, CY, S.playing ? (S.step >> 4) % 2 / 18 : 0); groove(); corners(); },
  spectrum() { // lasers over the crowd
    R(0, 0, N, 100, INK); const n = 28; for (let i = 0; i < n; i++) { let q = 0, m = 0; for (let k = Math.floor(i * 120 / n); k < Math.floor((i + 1) * 120 / n); k++) { q = Math.max(q, S.spec[k]); m = Math.max(m, S.specMax[k]); } const x = 4 + i * 4, h = Math.round(q * 74); for (let k = 0; k < h; k += 3) R(x, 98 - k, 3, 2, k > 50 ? HEAT : k > 28 ? YEL : k > 12 ? A : D3); R(x, 98 - Math.round(m * 74) - 3, 3, 1, WHT); } face(60, 13, 11, 0.4 + S.master * 0.6, { blink: S.count % 8 > 7.6 }); const n0 = S.next[S.part]; T(4, 2, String((n0 >= 0 ? n0 : S.pat[S.part]) + 1), 24, [D2, D1], YEL, 0, 17); T(117, 2, String(Math.round(S.P.bpm.v)), 40, [D1], WHT, 1, 17);
    R(0, 100, N, 20, A); ORDER.forEach((p, i) => K.cap(4 + i * 28, 102, 28, 17, { t: TITLE[p], lit: vis(p), off: !vis(p) }));
  },
};
// SPLASH. A yellow dot in the dark swells into the smiley and the rays burst out from behind it. It opens its mouth and sings the name, a letter on every half beat.
// Then it swallows the letters again, grows into the first screen, and its open mouth fills up with the sixteen steps.
const NM = big(40, 14, 5, 7, 3, 2), NY = 74, SING = (i) => 0.56 + i * 0.106;
const smile = (x, y, r, e, m, o = {}) => { // the big face at any size. e: how open the eyes are, m: 0 closed line, 1 the grin of the first screen, up to 2 a wide open mouth
  const k = r / RR, rows = (f) => { for (let j = Math.floor(y - r); j <= y + r; j++) { if (j < 0 || j >= N) continue; const w = Math.sqrt(Math.max(0, r * r - (j + 0.5 - y) ** 2)); f(j, Math.max(0, Math.round(x - w)), Math.min(N, Math.round(x + w))); } };
  v.disc(x, y, r + 2, INK); rows((j, a, b) => { for (let i = a; i < b; i++) v.b[j * 240 + i] = Math.hypot(i + 0.5 - x + 7 * k, j + 0.5 - y + 7 * k) > r + 3 * k ? SHD : YEL; }); if (r > 16) { R(Math.round(x - 36 * k), Math.round(y - 26 * k), Math.round(4 * k), Math.round(7 * k), WHT); R(Math.round(x - 33 * k), Math.round(y - 32 * k), Math.round(4 * k), Math.round(5 * k), WHT); }
  for (const s of [-1, 1]) { const X = x + s * 19 * k + (o.look || 0), Y = y - 16 * k, ry = Math.max(1.2 * k + 0.6, 12 * k * e); oval(X, Y, 7 * k, ry, INK); if (e > 0.5 && r > 20) R(Math.round(X + k), Math.round(Y - ry * 0.55), Math.max(1, Math.round(3 * k)), Math.round(ry * 0.4), WHT); }
  const g = Math.min(1, m), wd = clamp(m - 1, 0, 1), ro = 42 * k, ri = lerp(37, 21, g) * k, cy = y + 3 * k; for (let j = Math.floor(cy); j < cy + 46 * k; j++) for (let i = Math.floor(x - ro - 2); i <= x + ro + 1; i++) { if (i < 0 || i >= N || j < 0 || j >= N) continue; const u = i + 0.5 - x, w = (j + 0.5 - cy) / 0.97; if (Math.hypot(u, w) < ro && w >= Math.sqrt(Math.max(0, ri * ri - u * u)) * (1 - wd)) v.b[j * 240 + i] = m > 1.15 && Math.hypot(i + 0.5 - x, (j + 0.5 - cy - 34 * k) / 0.8) < 20 * k * (m - 0.6) ? HEAT : INK; }
  const c = ((ro + ri) / 2), rr = Math.max(1, (ro - ri) / 2 - 0.5); for (const s of [-1, 1]) v.disc(x + s * lerp(c, ro - 3 * k, wd), cy, Math.min(rr, lerp(10, 3, wd) * k), INK);
};
const letters = (i, x, y, k, col) => { // one letter, grown out of a point: k 0..1
  const g = NM.g[i], w = g[0].length, W = Math.max(1, Math.round(w * k)), H = Math.max(1, Math.round(NM.h * k)), X = Math.round(x - W / 2), Y = Math.round(y - H / 2), on = (a, b) => a >= 0 && b >= 0 && a < W && b < H && g[(b * NM.h / H) | 0][(a * w / W) | 0] === '#';
  for (const [dx, dy, c] of [[2, 3, INK], [1, 2, INK], [-1, 0, INK], [1, 0, INK], [0, -1, INK], [0, 1, INK], [-1, -1, INK], [1, -1, INK], [0, 0, 0]]) for (let b = 0; b < H; b++) for (let a = 0; a < W; a++) if (on(a, b)) R(X + a + dx, Y + b + dy, 1, 1, c || (b < H * 0.5 ? col[0] : b < H * 0.72 ? col[1] : col[2]));
};
K.splash = (t) => {
  K.screens.live(); const F = grab(0, 0, N, N); R(0, 0, N, N, INK);
  const pulse = (a, d) => (t < a ? 0 : 1 - ramp(t, a, a + d)), g = soft(ramp(t, 2.36, 2.72)), open = out3(ramp(t, 0.42, 0.86)), lock = pulse(1.44, 0.44), drop = soft(ramp(t, 0.44, 0.7)); let sing = 0; for (let i = 0; i < 8; i++) { sing = Math.max(sing, t >= SING(i) - 0.04 ? 1 - Math.abs(t - SING(i) - 0.02) / 0.09 : 0); sing = Math.max(sing, 1 - Math.abs(t - 2.02 - i * 0.045) / 0.07); }
  const born = ramp(t, 0.04, 0.42), r0 = born <= 0 ? 0 : 30 * back(born), r = lerp(r0 + lock * 4 + Math.max(0, sing) * 1.5, RR, back(g)), x = CX, y = lerp(lerp(CY, 35, drop), CY, g);
  if (open > 0) { const tw = (1 - out3(ramp(t, 0.42, 2.7))) * 0.62, mix2 = lock > 0.55; v.clip(0, 0, N, N); // the paper: rays that open as a circle and slow down until they stand as on the first screen
    const RO = 4 + open * 108, sw = lock > 0 ? (1 - lock) * 110 : 0; for (let j = 0; j < N; j++) for (let i = 0; i < N; i++) { const d = Math.hypot(i + 0.5 - x, j + 0.5 - y); if (d > RO) { if (d < RO + 4) v.b[j * 240 + i] = D3; continue; } const q = Math.floor((Math.atan2(j + 0.5 - y, i + 0.5 - x) / 6.28318 + tw) * 18) & 1; v.b[j * 240 + i] = lock > 0 && Math.abs(d - sw - 26) < 5 * lock + 1 ? D3 : (q ? A : B); }
  }
  if (r > 0.6) { const m = g > 0 ? lerp(2, 1, g) : t < 0.5 ? 0.15 : lerp(0.45, 1.95, Math.max(0, sing)) + lock * 0.4, e = t < 0.4 ? 0.05 : t < 0.52 ? back(ramp(t, 0.4, 0.5)) : lock > 0.4 ? 1.15 : Math.abs(t - 1.86) < 0.045 ? 0.1 : 1; if (r < 6) v.disc(x, y, r, YEL); else smile(x, y, r, e, t > 2.36 ? lerp(1.95, 1, g) : m, { look: g ? 0 : Math.sin(clamp(t - 0.56, 0, 0.88) / 0.88 * 3.1416 * 2) * -1.6 }); }
  const mouth = [x, y + 3 * r / RR + 20 * r / RR]; for (let i = 0; i < 8; i++) { // sung out one by one, swallowed one by one
    const a = ramp(t, SING(i), SING(i) + 0.22), b = ramp(t, 1.96 + i * 0.045, 2.14 + i * 0.045); if (a <= 0 || b >= 1) continue; const X = NM.x[i] + NM.g[i][0].length / 2, Y = NY + 20, q = b > 0 ? 1 - b * b : out3(a), w = t > 1.44 && b <= 0 ? Math.sin(clamp((t - 1.44 - i * 0.03) * 12, 0, 3.1416)) * 7 : 0, k = b > 0 ? 1 - b * b * 0.92 : 0.08 + 0.92 * back(a);
    letters(i, lerp(mouth[0], X, q), lerp(mouth[1], Y, q) + (b > 0 ? 0 : Math.sin(a * 3.1416) * 7) - w, k, w > 2 ? [WHT, WHT, WHT] : [WHT, YEL, SHD]); }
  const f = ramp(t, 2.6, 2.94); if (f > 0) { const lim = Math.PI * (1 - f * 1.04), br = ramp(t, 2.56, 2.8); // the steps come up along the grin, the brow comes down, the four plates slide in
    if (g >= 1) for (let j = CY - 2; j < CY + 50; j++) for (let i = 4; i < 116; i++) { const an = Math.atan2(Math.max(0, j - CY - 3), i + 0.5 - CX); if (an >= lim) v.b[j * 240 + i] = F.o[j * N + i]; } }
  if (g >= 1) { const br = out3(ramp(t, 2.7, 2.9)); for (const s of [2, 3]) if (s === S.part) for (let i = -8; i <= 8; i++) R((s === 2 ? CX - 19 : CX + 19) + i, Math.round(CY - 38 + i * i / 22 - (1 - br) * 6), 1, 3, INK); }
  const c = out3(ramp(t, 2.52, 2.88)); if (c > 0) for (const [X, Y, w, h, dx, dy] of [[0, 0, 25, 19, -1, 0], [92, 0, 28, 19, 1, 0], [0, 107, 25, 13, -1, 0], [101, 107, 19, 13, 1, 0]]) { const p = { w, h, o: new Uint16Array(w * h) }; for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) p.o[j * w + i] = F.o[(Y + j) * N + X + i]; put(p, X + dx * (1 - c) * 34, Y + dy); }
  if (t >= 2.995) put(F, 0, 0);
};
K.tour = [
  { title: 'Wake it up', say: 'Press PLAY. The left eye is the 303A, the right eye the 303B. The grin has two rows of steps: 909 outside, 808 inside.', do: 'play\nwait 3200' },
  { title: 'Mute the 303A', say: 'First black key: the left eye is crossed out. Press again and it opens.', do: 'key b0\nwait 1900\nkey b0\nwait 900' },
  { title: 'Sweep the filter', say: 'KNOB 1. A low pass drains the yellow from the top, a high pass from the bottom.', do: 'turn K1 -12\nwait 1300\nturn K1 -12\nwait 1600\nturn K1 40\nwait 1600\nturn K1 -20\nwait 900' },
  { title: 'Write a clap', say: 'SEQ goes to the steps. Every hit is a balloon: the harder it hits, the higher it flies. Red ones are accents.', do: 'press SEQ\nwait 900\nkey b6\nwait 700\nkey w4\nwait 500\nkey w12\nwait 1700' },
  { title: 'Bend a bass note', say: 'Hold a step of the 303A. KNOB 1 opens the eyes for higher notes. KNOB 3 is the slide, and it brings a tear.', do: 'turn ALGO -2\nwait 1400\nhold w8\nwait 500\nturn K1 8\nwait 1500\nturn K3 1\nwait 1500\nlet w8\nwait 1200' },
  { title: 'Plug in the delay', say: 'FX twice shows the cables. KNOB 2 makes the delay cable thicker or thinner.', do: 'press FX\nwait 300\npress FX\nwait 900\nturn K2 -30\nwait 1200\nturn K2 40\nwait 1500' },
  { title: 'Hold a beat repeat', say: 'Hold FX and every key is an effect, sorted into named families. Let go and you are back.', do: 'press HOME\nwait 500\nhold FX\nwait 600\nhold b0\nwait 1000\nturn K1 2\nwait 1500\nlet b0\nwait 200\nhold w0\nwait 1100\nlet w0\nlet FX\nwait 700' },
  { title: 'Change the paper', say: 'Hold GLO and press a white key: five flyer papers.', do: 'hold GLO\nwait 600\nkey w1\nwait 700\nkey w2\nwait 700\nkey w3\nwait 700\nkey w4\nwait 700\nlet GLO\nwait 1500' },
];
K.stills = [['Writing drums: a balloon for every hit, higher is harder', 'play\nwait 600\npress SEQ\nwait 1500'], ['The 303 line: slides turn the notes into an acid worm', 'play\nwait 600\nturn ALGO -2\npress SEQ\nwait 1700'], ['The mixer: four faces on strings', 'play\nwait 600\npress LFO\nwait 1300'], ['The bus compressor sits on the smiley', 'play\nwait 600\npress LFO\nwait 100\npress LFO\nwait 100\npress LFO\nwait 900']];
export default make(K);
