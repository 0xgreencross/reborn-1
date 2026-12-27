// The pixel kit: everything is drawn on 120 x 120 and doubled, so every pixel on the FM-1 is the same 2 x 2 block.
// It holds the pixel fonts and the screens all three interfaces share; an interface (a "skin" K) brings colours, knobs, keys, creatures and its own main screens.
import { Px, W, hex, clamp, font } from './px.js';
import { PARTS, DRUMS, DNAME, CONDS, SETTINGS, SLOTS, INSERTS, BLACK_X, noteName } from './model.js';
import * as H from './hands.js';
export const { ORDER, TITLE, ez, beat, wrap, heldStep, knobs, bankNo } = H, N = 120;

// ================================================================ pixel fonts. One character per row, base 32: 'e' = 14 = .###.
const read = (src, wide, o) => { const g = {}; for (const t of src.trim().split(/\s+/)) { const [k, r, w] = t.split('~'), n = +(w || wide); g[k] = [...r].map((c) => parseInt(c, 32).toString(2).padStart(n, '0').slice(-n).replace(/0/g, '.').replace(/1/g, '#')); } return font(g, o); };
export const MID = read(`A~ehhvhhh B~uhhuhhu C~ehggghe D~uhhhhhu E~vgguggv F~vgguggg G~ehggnhf H~hhhvhhh I~7222227~3 J~1111hhe K~hikokih L~ggggggv M~hrllhhh N~hppljjh O~ehhhhhe P~uhhuggg Q~ehhhlid R~uhhukih S~fgge11u T~v444444 U~hhhhhhe V~hhhhha4 W~hhhllrh X~hha4ahh Y~hha4444 Z~v1248gv
 0~ehhhhhe 1~2622227~3 2~eh168gv 3~u11e11u 4~26aiv22 5~vggu11u 6~68guhhe 7~v124444 8~ehhehhe 9~ehhf12c -~0007000~3 +~044v440 .~0000011~1 :~0100010~1 /~1122244~3 #~aavavaa %~op248j3 !~1111101~1 ?~eh12404 >~8cefec8~4 <~137f731~4`, 5, { gap: 1, sp: 3 });
export const NAR = read(`A~2557555 B~6556556 C~2544452 D~6555556 E~7446447 F~7446444 G~3445553 H~5557555 I~1111111~1 J~1111152 K~5564655 L~4444447 M~hrllhhh~5 N~9ddbb99~4 O~2555552 P~6556444 Q~2555563 R~6556555 S~3442116 T~7222222 U~5555557 V~5555522 W~hhlllla~5 X~5552555 Y~5552222 Z~7112447
 0~7555557 1~1311111~2 2~6112447 3~6112116 4~5557111 5~7446116 6~3447557 7~7112222 8~7552557 9~7557116 -~0007000 +~0027200 .~0000001~1 :~0010100~1 /~1122244 #~aavavaa~5 %~op248j3~5 !~1111101~1 ?~6112202 >~4467644 <~1137311`, 3, { gap: 1, sp: 2 });
export const LOW = read(`a~000e1fhhhf00 b~ggguhhhhhu00 c~000ehggghe00 d~111fhhhhhf00 e~000ehhvggf00 f~344e44444400~4 g~000fhhhhhf1e h~ggguhhhhhh00 i~010111111100~1 j~010111111152~3 k~ggghikokih00 l~222222222100~2 m~000qllllll00 n~000uhhhhhh00 o~000ehhhhhe00 p~000uhhhhhugg q~000fhhhhhf11 r~000bc8888800~4 s~000fgge11u00 t~444e44444300~4 u~000hhhhhhf00 v~000hhhhha400 w~000lllllla00 x~000hha4ahh00 y~000hhhhhhf1e z~000v1248gv00
 0~ehhhhhhhhe00 1~262222222700~3 2~eh11248ggv00 3~u111e1111u00 4~hhhhv1111100 5~vgggu1111u00 6~68gguhhhhe00 7~v11224444400 8~ehhhehhhhe00 9~ehhhhf112c00 .~000000001100~1 -~000000700000~3 +~0000044v4400 :~000001000100~1 /~111222244400~3 %~00op2448j300 !~111111100100~1 ?~eh1124404400 >~0008cefec800~4 #~000aavavaa00`, 5, { gap: 1, sp: 3 });
// a bigger or bolder font from a smaller one: rows and columns are drawn twice, then strokes grow by whole pixels. No pixel is ever stretched.
export const grow = (f, { cols = [], rows = [], dx = 0, dy = 0, gap = 1, sp = 4 } = {}) => {
  const g = {}; for (const k in f.g) { let r = f.g[k].flatMap((l, i) => Array(1 + rows.filter((q) => q === i).length).fill(l)); const w = r[0].length; if (w > 2) { const c = cols.map((q) => (w === 5 ? q : w >> 1)).slice(0, w === 5 ? 9 : 1); r = r.map((l) => [...l].flatMap((p, i) => Array(1 + c.filter((q) => q === i).length).fill(p)).join('')); }
    const w1 = r[0].length + dx, h1 = r.length + dy; g[k] = Array.from({ length: h1 }, (_, y) => Array.from({ length: w1 }, (_, x) => { for (let b = 0; b <= (k === '#' ? 0 : dy); b++) for (let a = 0; a <= (k === '#' ? 0 : dx); a++) if (r[y - b]?.[x - a] === '#') return '#'; return '.'; }).join('')); } return Object.assign(font(g, { gap, sp }), { low: f.low });
};
export const BOLD = grow(MID, { dx: 1 }), FAT = grow(MID, { cols: [2, 2], rows: [1, 2, 5], dx: 1, dy: 1, gap: 1 }), NBOLD = grow(NAR, { dx: 1 }), TALL = grow(NAR, { rows: [1, 2, 5, 5], cols: [1], gap: 1 }), LOWB = grow(LOW, { dx: 1 });
const M3 = '##.##.##'; LOWB.g.m = [...Array(3).fill('........'), '#######.', ...Array(6).fill(M3), ...Array(2).fill('........')]; LOWB.g.w = [...Array(3).fill('........'), ...Array(6).fill(M3), '.######.', ...Array(2).fill('........')]; LOW.low = LOWB.low = 1;
BOLD.g.N = '##..## ###.## ###### ##.### ##..## ##..## ##..##'.split(' '); FAT.g.N = '##....## ###...## ####..## ####..## ##.##.## ##.##.## ##..#### ##..#### ##...### ##....## ##....##'.split(' ');
// numerals built from bars: the 0 is one open ring, the 8 is cut in at the waist
export const numerals = (w, h, t, r = 1) => { const m = (h - t) >> 1, g = {}, S = { 0: 'abcdef', 1: 'i', 2: 'abged', 3: 'abgcd', 4: 'fgbc', 5: 'afgcd', 6: 'afgedc', 7: 'abc', 8: 'abcdefg', 9: 'abcdfg', '-': 'g', '+': 'gp', ' ': '' };
  for (const k in S) { const n = k === '1' ? t * 2 + 1 : w, A = Array.from({ length: h }, () => Array(n).fill('.')), R = (x, y, a, b, c = '#') => { for (let j = y; j < y + b; j++) for (let i = x; i < x + a; i++) if (A[j]?.[i]) A[j][i] = c; }; for (const s of S[k]) ({ a: () => R(0, 0, w, t), d: () => R(0, h - t, w, t), g: () => R(0, m, w, t), f: () => R(0, 0, t, m + t), b: () => R(w - t, 0, t, m + t), e: () => R(0, m, t, h - m), c: () => R(w - t, m, t, h - m), i: () => { R(t, 0, t, h); R(0, t, t, t); R(0, h - t, n, t); }, p: () => R((w - t) >> 1, m - ((w - t) >> 1), t, w) })[s]();
    if (k !== '1' && k !== '4' && k !== '-' && k !== '+') for (let q = 0; q < r; q++) for (let j = 0; j < r - q; j++) for (const [x, y] of [[q, j], [w - 1 - q, j], [q, h - 1 - j], [w - 1 - q, h - 1 - j]]) if (!(k === '7' && y > 3 || k === '7' && x < 3) && !(k === '2' && y > 3) && !(k === '5' && y < 3)) A[y][x] = '.';
    if (k === '8') { const q = m + (t >> 1); for (const x of [0, w - 1]) { A[q][x] = '.'; if (t % 2 === 0) A[q - 1][x] = '.'; } } if (k === '3') R(0, m, 1, t, '.'); g[k] = A.map((l) => l.join('')); }
  g['.'] = Array.from({ length: h }, (_, j) => (j >= h - t ? '#' : '.').repeat(t)); return font(g, { gap: Math.max(1, t - 1), sp: 3 }); };

// ================================================================ the canvas
export let v, S, ui, C, K; const buf = new Px(); buf.noclip = () => { buf.cx0 = buf.cy0 = 0; buf.cx1 = buf.cy1 = N; }; buf.noclip();
export const cut = new Set();                                        // texts that did not fit: the test reads this, it must stay empty
const R = (...a) => v.rect(...a);
export const spr = (x, y, rows, pal) => v.spr(Math.round(x), Math.round(y), rows, pal);
export const mask = (x, y, rows, c) => spr(x, y, rows, { '#': c });
// text: the first font of the list that fits the width
export const T = (x, y, str, wd, fonts, c, al = 0, base = 0) => { str = String(str); const f = fonts.find((q) => v.tw(str, q) <= wd && [...str].every((c) => q.g[c] || q.g[c.toUpperCase()] || q.g[c.toLowerCase()])) || NAR; if (v.tw(str, f) > wd) cut.add(`${ui.page}: "${str}" ${v.tw(str, f)} > ${wd}`); return v.text(x, y + (base ? Math.round((base - f.h) / 2) : 0), f.low ? str.toLowerCase() : str, f, c, { align: al }); };
export const slab = (x, y, w, h, c, r = 1) => { R(x + r, y, w - 2 * r, h, c); R(x, y + r, w, h - 2 * r, c); };
export const cable = (P, c, w) => { for (let i = 1; i < P.length; i++) v.line(...P[i - 1], ...P[i], c, 1); if (w > 1) for (const [x, y] of P) v.rect(Math.round(x - w / 2), Math.round(y - w / 2), w, w, c); };
export const bez = (a, b, c, d, n = 60) => Array.from({ length: n + 1 }, (_, i) => { const t = i / n, u = 1 - t; return [0, 1].map((k) => u * u * u * a[k] + 3 * u * u * t * b[k] + 3 * u * t * t * c[k] + t * t * t * d[k]); });
export const hash = (x, y) => { let h = (x * 374761393 + y * 668265263) | 0; h = Math.imul(h ^ (h >>> 13), 1274126177); return ((h ^ (h >>> 16)) >>> 0) / 4294967296; };

// ================================================================ pieces
const SHORT = { SNAPPY: 'SNAP', 'ENV MOD': 'ENV', 'DRIVE TYPE': 'TYPE', 'ACC DECAY': 'ACC DEC', VELOCITY: 'VELO', FEEDBACK: 'FEEDBK', THRESHOLD: 'THRESH', 'SC LOW CUT': 'LO CUT', 'LOW CUT': 'LO CUT', 'BUS COMP': 'IN/OUT', 'HIGH BELL': 'HI BELL', 'LOW BELL': 'LO BELL', 'INSERT 1': 'INS 1', 'INSERT 2': 'INS 2', 'TO BUS B': 'BUS B', 'RAT PITCH': 'PITCH', 'SCENE A-B': 'A - B', 'DRUM LEN': 'LENGTH', RATCHET: 'RATCH', DENSITY: 'DENSE', ACCENTS: 'ACCENT', OCTAVES: 'OCTS' };
export const header = (title, o = {}) => {
  if (K.header) K.header(title, o); else { R(0, 0, N, 19, C.hdr); R(0, 19, N, 1, C.line); T(4, 1, title, o.dots ? 72 : 88, K.titles, C.hdrInk, 0, 18); }
  const n = S.next[S.part], b = n >= 0 && S.count % 1 < 0.5; K.cap(98, 2, 20, 16, { t: String((n >= 0 ? n : S.pat[S.part]) + 1), lit: n < 0 || b, big: 1 });
  if (o.dots) { const [k, on, live] = o.dots, two = k > 3, c = two ? Math.ceil(k / 2) : k; for (let i = 0; i < k; i++) { const x = 80 + (two ? i % c : i) * 4 + (two ? 0 : (4 - c) * 2), y = two ? 6 + ((i / c) | 0) * 5 : 8; R(x, y, 3, 3, i === on ? C.hot : i === live ? C.hdrInk : C.off); } }
};
export const bankDots = () => { const [, b, n] = bankNo(S, ui); return n > 1 ? [n, b, -1] : null; };
export const knobRow = (y = 20) => { R(0, y, N, 39, C.pan); R(0, y + 39, N, 1, C.line); knobs(S, ui).forEach((c, i) => { if (!c) return; const x = 18 + i * 28; T(x, y + 3, SHORT[c.n] || c.n, 27, [NAR], C.ink, 0.5); K.knob(x, y + 24, 10, ez(ui, 'k' + i, c.q()), c); if (c.lock && c.isSet()) R(x + 10, y + 13, 3, 3, C.hot); }); };
export const quads = (y, h, t4, lit = []) => t4.forEach((t, i) => t && K.cap(4 + i * 28, y, 28, h, { t, lit: lit[i] }));
export const plot = (y, h) => { R(4, y, 112, h, C.plot); };
export const meter = (x, y, w, h, q) => { const n = h >> 2; for (let i = 0; i < n; i++) R(x, y + h - 3 - i * 4, w, 3, q * n > i + 0.3 ? (i > n - 3 ? C.hot : C.on) : C.off); };
const vis = (p) => S.heard(p);
export const beats = (x, y) => { for (let i = 0; i < 4; i++) R(x + i * 5, y, 4, 4, S.playing && ((S.count >> 2) & 3) === i ? C.hot : C.off); };
export const pads = (y, h) => { const m = S.part; BLACK_X.forEach((b, d) => { const x = 4 + b * 7 - 3, sel = d === S.drum[m], on = S.heardD(m, d), hit = on && S.dlev[m][d] > 0.25; R(x, y, 6, h, sel ? C.hot : C.line); R(x + 1, y + 1, 4, h - 2, hit ? C.on : sel ? C.hot : on ? C.key : C.off); }); };
export const stepsRow = (y, h) => { const m = S.part, d = S.drum[m], p = S.cur(m), len = p.dl[m][d] || p.m[m].len, now = S.drumStep(m, d); for (let i = 0; i < 16; i++) { const s = S.page * 16 + i; K.step(4 + i * 7, y, h, s < len ? p.d[m][d][s] : null, p.acc[m][s], now === s, i); } };
// a 303 line: height = pitch. The skin draws the ground, a note and a slide.
export const roll = (part, y, h, page) => {
  const p = S.cur(part), b = p.b[part - 2], len = p.m[part].len, now = S.stepOf(part), on = b.slice(0, len).filter((e) => e.on).map((e) => e.note), lo = Math.min(48, ...on), hi = Math.max(lo + 12, ...on), Y = (n) => Math.round(y + h - 6 - (h - 11) * (n - lo) / (hi - lo));
  K.rollBg(y, h); for (let i = 0; i < 16; i++) { const s = page * 16 + i; K.cell(4 + i * 7, y, h, i, s < len, s === now); }
  for (const pass of K.wire ? [1, 0] : [0, 1]) for (let i = 0; i < 16; i++) { const s = page * 16 + i, e = b[s], x = 4 + i * 7; if (s >= len || !e.on) continue; const nx = b[s + 1]; if (!pass) { if (e.sld && i < 15 && nx?.on) K.slide(x + 3, Y(e.note), x + 10, Y(nx.note)); } else K.note(x, Y(e.note), Math.min(e.len, 16 - i) * 7 - 1, e, s === now || (S.playing && now > s && now < s + e.len), y, h); }
};
const small = () => ['live', 'spectrum', 'mixer', 'wires', 'scenes', 'punch', 'mutes'].includes(ui.page) && heldStep(S, ui) < 0;
const readout = () => { const c = ui.show.c, val = c.v(), q = c.q(); if (small()) { R(0, 0, N, 20, C.hot); T(4, 1, c.n, 50, [...K.titles, NAR], C.hotInk, 0, 18); T(116, 1, val, 58, K.values.filter((f) => f.h < 18), C.hotInk, 1, 18); return; }
  R(0, 0, N, 59, C.hot); R(0, 59, N, 1, C.line); T(4, 4, c.n, 112, K.titles, C.hotInk, 0, 12); K.big(20, 38, 16, q, c); T(116, 22, val, 72, K.values, C.hotInk, 1, 32); };
export const curve = (y, h, f, c, fill = -1) => { let p = null; for (let i = 0; i < 112; i++) { const Y = Math.round(y + h - 1 - clamp(f(i / 111), 0, 1) * (h - 2)); if (fill !== -1) R(4 + i, Y, 1, y + h - Y, fill); if (p !== null) v.rect(4 + i, Math.min(p, Y), 1, Math.abs(p - Y) + 2, c); p = Y; } };

// ================================================================ punch-in signs, 7 x 7, drawn by hand
const IC = {};
const pic = (s) => s.trim().split(/\s+/);
Object.assign(IC, {
  REPEAT: pic('#.#.#.# #.#.#.# #.#.#.# #.#.#.# #.#.#.# #.#.#.# #.#.#.#'), 'PAGE LOOP': pic('..#.... .#####. #.#...# #.....# #...#.# .#####. ....#..'), 'JUMP BACK': pic('..#.... .##.... ######. .##...# ..#...# ......# ..####.'), REVERSE: pic('...#... ..##... .###### ####### .###### ..##... ...#...'), 'SEQ REV': pic('...#..# ..##.## .###### ####### .###### ..##.## ...#..#'), 'TAPE STOP': pic('#...... ##..... ###.... ####... #####.. ######. #######'),
  FREEZE: pic('#..#..# .#.#.#. ..###.. ####### ..###.. .#.#.#. #..#..#'), GATE: pic('##.##.# ##.##.# ##.##.# ##.##.# ##.##.# ##.##.# ##.##.#'), DOUBLE: pic('.....## #.#...# .#...## #.#..#. .....## ....... #######'), SCRATCH: pic('....... .#..... ###..#. #.#.#.# #..##.# ...#..# .......'),
  'LOW PASS': pic('####... #####.. ######. ######. ####### ####### #######'), 'HIGH PASS': pic('...#### ..##### .###### .###### ####### ####### #######'), BAND: pic('...#... ..###.. ..###.. .#####. .#####. ####### #######'), ACID: pic('....#.. ....#.. ...###. ...###. ####### ####### #######'), 'KILL LOW': pic('....... ...#.## ...#.## #.##.## .#.#.## #.##.## .......'), 'KILL MID': pic('....... ##...## ##...## ###.### ##.#.## ###.### .......'), 'KILL HIGH': pic('....... ##.#... ##.#... ##.##.# ##.#.#. ##.##.# .......'),
  'DLY THROW': pic('#...... #...... #.#.... #.#.... #.#.#.. #.#.#.# #.#.#.#'), 'ECHO FRZ': pic('####### #.#.#.# #.#.#.# #.#.#.# #.#.#.# #.#.#.# #######'), 'REV WASH': pic('#...... ##..... #.#.... ##.#... #.#.#.. ##.#.#. #.#.#.#'), CRUSH: pic('.....## .....## ...#### ...#### .###### .###### #######'), DRIVE: pic('....##. ...##.. ..##... .#####. ...##.. ..##... .##....'), PUMP: pic('#...... ##....# ##...## ###..## ###.### ####### #######'), 'OCT UP': pic('...#... ..###.. .#####. ...#... ...#... ...#... ...#...'), BUILD: pic('......# .....## ....### ...#### ..##### .###### #######'), DROP: pic('...#... ...#... ...#... ...#... .#####. ..###.. ...#...'),
  SHUFFLE: pic('....... ##..### ..#.#.. ...#... ..#.#.. ##..### .......'), 'SWING KILL': pic('####### ....... #..#..# #..#..# #..#..# #..#..# .......'),
});
IC.HALF = pic('#...#.. #..#... #.#.... .#.##.. #....#. ....#.. ....###');
const FB = [['REPEAT', 4, 28], ['BACK', 32, 21], ['STOP', 53, 28], ['SPEED', 81, 21], ['DJ', 102, 14]], FW = [['FILTER', 0, 4], ['KILL', 4, 3], ['ECHO', 7, 3], ['DIRT', 10, 3], ['RISE', 13, 3]];
const chip = (n, cx, y) => { const on = S.fx.held.has(n) || S.fx.latched.has(n); slab(cx - 5, y, 11, 11, on ? C.hot : C.chip ?? C.pan); mask(cx - 3, y + 2, IC[n], on ? C.hotInk : C.ink); };
// what an effect does to one bar, as sixteen hits
const HITS = [1, 0.3, 0.55, 0.3, 0.9, 0.3, 0.6, 0.35, 1, 0.3, 0.5, 0.45, 0.9, 0.3, 0.6, 0.75], SHUF = [4, 0, 6, 2, 12, 8, 14, 10, 1, 5, 3, 7, 9, 13, 11, 15];
const bend = { REPEAT: (i) => { const n = [16, 8, 4, 2, 1.34, 1, 0.67, 0.5][S.P['fx.rep'].v]; return HITS[Math.floor(i % n)]; }, 'PAGE LOOP': (i) => HITS[i % 8], 'JUMP BACK': (i) => HITS[i < 8 ? i : i - 4], REVERSE: (i) => HITS[15 - i], 'SEQ REV': (i) => HITS[15 - i], 'TAPE STOP': (i) => HITS[(i * 0.6) | 0] * (1 - i / 15), FREEZE: () => 0.8, GATE: (i) => (i % 2 ? 0.05 : 0.95), HALF: (i) => (i % 2 ? 0.05 : HITS[i >> 1]), DOUBLE: (i) => HITS[(i * 2) % 16], SCRATCH: (i) => 0.5 + 0.45 * Math.sin(i * 1.3), SHUFFLE: (i) => HITS[SHUF[i]], 'SWING KILL': (i) => (i % 2 ? 0.5 : 0.9), 'DLY THROW': (i) => 0.82 ** i, 'ECHO FRZ': (i) => (i % 3 ? 0.05 : 0.9), 'REV WASH': (i) => 0.9 * Math.exp(-i / 6), PUMP: (i) => 0.25 + 0.7 * (i % 4) / 3, BUILD: (i) => (i + 1) / 16, DROP: (i) => (i < 8 ? 0.05 : 1) };
const tone = { 'LOW PASS': (i) => (i < 6 ? 1 : 0.12), 'HIGH PASS': (i) => (i > 8 ? 1 : 0.12), BAND: (i) => (i > 4 && i < 11 ? 1 : 0.12), ACID: (i) => (i === 8 ? 2 : i < 8 ? 0.8 : 0.1), 'KILL LOW': (i) => (i < 5 ? 0 : 1), 'KILL MID': (i) => (i > 4 && i < 11 ? 0 : 1), 'KILL HIGH': (i) => (i > 10 ? 0 : 1), CRUSH: () => 1, DRIVE: () => 1.6, 'OCT UP': () => 1 };
const fxPic = (n, y, h) => { plot(y, h); for (let i = 0; i < 16; i++) { const a = bend[n] ? bend[n](i) : (n === 'CRUSH' ? (q) => Math.ceil(q * 3) / 3 : (q) => q)(clamp((0.35 + S.spec[clamp((n === 'OCT UP' ? i - 2 : i) * 7 + 5, 0, 119)] * 0.9) * tone[n](i), 0, 1)); const now = bend[n] ? S.playing && (S.step & 15) === i : 0; K.hit(4 + i * 7, y + h - 2, 7, Math.max(0, Math.round(a * (h - 5))), now, i); } };

// ================================================================ the shared screens
const dly = [0.125, 1 / 6, 0.25, 1 / 3, 0.375, 0.5, 2 / 3, 0.75, 1, 4 / 3, 1.5, 2, 3], P7 = (k) => S.P[k].v / 127;
const fxPage = (t, f) => { header(t, { dots: bankDots() }); knobRow(); R(0, 60, N, 60, C.bg); plot(62, 56); f(); };
const slot = (s) => { const t = SLOTS[S.P['fx.' + s].v], k = (i) => P7(`fx.${s}${i}`); fxPage(t === 'OFF' ? 'SLOT ' + s : t, () => { if (t === 'OFF') return T(60, 82, 'EMPTY', 100, K.titles, C.plotLo, 0.5, 14); if (/BBD|ECHO|TAPE|EP3/.test(t)) { for (let i = 0; i < 12; i++) { const x = 6 + Math.round(i * (9 + k(0) * 24)), a = (0.35 + 0.6 * k(1)) ** i; if (x < 108 && a > 0.06) K.hit(x, 116, 9, Math.round(a * 48), !i, i); } } else for (let i = 0; i < 16; i++) { const q = i / 16, a = t === 'GATED' ? (q < 0.3 + k(0) * 0.6 ? 0.9 : 0) : Math.exp(-q / (0.15 + k(0) * 0.8)) * (t === 'SPRING' ? 0.6 + 0.4 * Math.sin(i * 2) : 1); K.hit(4 + i * 7, 116, 7, Math.round(a * 48), !i, i); } }); };
const minis = (y, h) => ORDER.forEach((p, i) => { const x = 4 + i * 28; slab(x, y, 27, h, vis(p) ? C.on : C.off); T(x + 14, y, TITLE[p], 25, [BOLD, MID, NAR], vis(p) ? C.onInk : C.offInk, 0.5, h); });
const avatar = (p, x, y, o) => K.avatar(p, Math.round(x), Math.round(y), o || { on: vis(p), hit: S.level[p] });
export const capText = (x, y, w, h, o, ink) => { const L = String(o.t ?? '').split('|'), F = o.big ? [...K.titles, BOLD, MID, NAR] : [BOLD, MID, NAR], n = L.length; L.forEach((t, i) => t && T(x + (w >> 1), y + (n > 1 ? Math.round((h - 17) / 2) + i * 9 : 0), t, w - 4, n > 1 ? [MID, NAR] : F, ink, 0.5, n > 1 ? 8 : h)); };
export const D = {
  steps() { const p = S.part, d = S.drum[p]; header(dname(), { dots: [4, S.page, S.playing ? S.drumStep(p, d) >> 4 : -1] }); knobRow(); K.ground(60, 60); pads(62, 11); stepsRow(75, 43); },
  bass() { const p = S.part; header(TITLE[p], { dots: [4, S.page, S.playing ? S.stepOf(p) >> 4 : -1] }); knobRow(); roll(p, 60, 60, S.page); if (S.rec) R(2, 62, 4, 4, C.hot); },
  sound() {
    const p = S.part, dr = p < 2, pre = dr ? `d${p}.${S.drum[p]}.` : `b${p}.`, q = (k) => (S.P[pre + k] ? S.P[pre + k].v / S.P[pre + k].max : 0); header(dr ? dname() : TITLE[p], { dots: bankDots() }); knobRow(); R(0, 60, N, 60, C.bg);
    if (!dr) { plot(62, 56); const h = S.last[p], en = S.playing && h && S.heard(p) ? Math.exp(-(S.count - h.at) * (0.25 + (1 - q('decay')) * 0.9)) * q('env') * (h.acc ? 1.2 : 1) : 0, c0 = 0.12 + q('cutoff') * 0.75, F = (c) => (x) => Math.min(1, 0.6 / (1 + Math.exp((x - c) * 26)) + q('reso') * 0.7 * Math.exp(-(((x - c) * 15) ** 2))); curve(62, 56, F(Math.min(0.97, c0 + en * 0.3)), C.plotInk, C.plotLo); const X = 88, sq = q('wave') > 0.5; for (let i = 0; i < 24; i++) { const u = i % 12, y = sq ? (u < 6 ? 0 : 9) : 9 - Math.round(u * 9 / 11); R(X + i, 66 + y, 1, 2, C.hot); if (!u && i || (sq && u === 6)) R(X + i, 66, 1, 11, C.hot); } return; }
    plot(62, 42); const nm = DRUMS[p][S.drum[p]], noise = /SD|CP|CH|OH|CR|RD|CY/.test(nm) ? (nm === 'SD' ? 0.3 + 0.5 * q('snappy') : 0.85) : 0, dec = 0.04 + q('decay') ** 2 * 0.55, f = (nm === 'BD' ? 8 : 16) * (0.5 + q('tune')), sw = nm === 'BD' ? 1 + 2 * q('pdepth') : 0.4, dv = 1 + q('drive') * 6, now = S.dlev[p][S.drum[p]] > 0.4;
    for (let i = 0; i < 56; i++) { const t = i / 56, en = Math.exp(-t / dec) * (0.35 + 0.65 * q('level')) + q('attack') * 0.4 * Math.exp(-t * 60), a = clamp((Math.sin(6.283 * (f * t + sw * (1 - Math.exp(-t * 18)))) * (1 - noise) + (hash(i, 7) * 2 - 1) * noise * 1.3) * en * dv, -1, 1), h = Math.round(Math.abs(a) * 19); R(4 + i * 2, a > 0 ? 83 - h : 83, 2, h + 1, now ? C.hot : i % 2 && noise ? C.plotLo : C.plotInk); } pads(106, 13);
  },
  held() {
    const p = S.part, s = ui.step, e = S.stepAt(p, S.drum[p] ?? 0, s), bk = bankNo(S, ui)[1]; header('STEP ' + (s + 1), { dots: bankDots() }); knobRow(); R(0, 60, N, 60, C.bg);
    if (p > 1 && bk !== 1) { K.pitch(e); K.cap(78, 62, 38, 17, { t: noteName(e.note), lit: e.on, big: 1 }); K.cap(78, 81, 38, 17, { t: 'SLIDE', lit: e.sld }); K.cap(78, 100, 38, 17, { t: 'ACCENT', lit: e.acc }); return; }
    plot(62, 38); const k = [1, 2, 3, 4, 6, 8, 2, 2, 3, 4, 6, 8][e.rat], span = e.rat > 6 ? 72 : e.rat === 6 ? 16 : 66; R(38, 62, 1, 38, C.plotLo); for (let i = 0; i < k; i++) { const f = clamp(e.vel / 127 * (1 + (e.ramp / 64) * (k > 1 ? i / (k - 1) - 0.5 : 0)), 0.06, 1), x = Math.round(38 + e.micro * 1.3 + i * span / k); K.hit(clamp(x, 4, 106), 98, Math.min(9, Math.floor(span / k)), Math.round(f * 33), 1, i); }
    const t = CONDS[e.cond], m = /^(NOT )?(\d):(\d)$/.exec(t), pc = /^(\d+)%$/.exec(t), n = m ? +m[3] : pc ? 10 : 0; if (!n) return K.cap(4, 102, 112, 16, { t, lit: 1, big: 1 }); for (let i = 0; i < n; i++) { const w = Math.floor(112 / n), on = m ? (i === m[2] - 1) !== !!m[1] : i < pc[1] / 10; slab(4 + i * w, 102, w - 1, 16, on ? C.on : C.off); }
  },
  patterns() {
    const cp = ui.page === 'copyto', who = S.held.b.size ? ORDER[Math.min(3, ...S.held.b)] : -1, q = who >= 0 ? who : S.part, cur = S.pat[q], nx = S.next[q], big = cp || nx < 0 ? cur : nx; R(0, 0, N, N, C.bg); R(0, 0, N, 19, C.hdr); R(0, 19, N, 1, C.line); T(4, 1, cp ? 'COPY TO' : S.chain ? `CHAIN ${S.chain[0] + 1} > ${S.chain[1] + 1}` : who >= 0 ? TITLE[who] : K.patName?.(big) ?? 'PATTERNS', 112, K.titles, C.hdrInk, 0, 18);
    K.patternArt(big, 4, 23, 54, 46, nx < 0 || S.count % 1 < 0.5); ORDER.forEach((p, i) => { const x = 60 + (i & 1) * 28, y = 23 + (i >> 1) * 23; K.cap(x, y, 28, 23, { t: TITLE[p] + '|' + ((S.next[p] >= 0 && !cp ? S.next[p] : S.pat[p]) + 1), lit: who === p, off: who >= 0 && who !== p }); });
    if (!cp) ORDER.forEach((p, i) => { const x = 4 + BLACK_X[i] * 7 - 3; slab(x, 71, 7, 14, who < 0 || who === p ? C.key : C.off); }); for (let i = 0; i < 16; i++) { const n = ui.bank * 16 + i, x = 4 + i * 7, on = n === cur && !cp, bl = n === nx && S.count % 1 < 0.5; slab(x, 87, 6, 22, on || bl ? C.hot : S.empty(n) ? C.off : C.key); if (i % 4 === 0) T(x, 111, String(n + 1), 14, [NAR], C.text); }
  },
  mutes() {
    const m = S.part < 2 ? S.part : ui.lastDrum, d = ui.dn && S.t < ui.dn.t ? ui.dn : null; R(0, 0, N, N, C.bg); if (d) { R(0, 0, N, 19, C.hot); T(4, 1, d.n, 66, K.titles, C.hotInk, 0, 18); T(116, 1, d.w, 46, [MID, NAR], C.hotInk, 1, 18); } else { R(0, 0, N, 19, C.hdr); T(4, 1, 'MUTES', 54, K.titles, C.hdrInk, 0, 18); ['MUTE', 'SOLO'].forEach((t, i) => K.cap(60 + i * 29, 2, 28, 16, { t, lit: !!ui.dsol === !!i })); }
    DRUMS[m].forEach((n, i) => { const r = i > 4 ? 1 : 0, w = r ? 19 : 23, x = 3 + (r ? i - 5 : i) * w, y = 21 + r * 20, on = S.heardD(m, i), hit = on && S.dlev[m][i] > 0.3; slab(x, y, w - 1, 19, S.dsolo[m][i] ? C.hot : on ? C.on : C.off); T(x + (w >> 1), y + 2, n, w - 3, [BOLD, MID, NAR], S.dsolo[m][i] ? C.hotInk : on ? C.onInk : C.offInk, 0.5); R(x + 3, y + 12, w - 7, 4, hit ? C.hot : on ? C.onInk : C.line); });
    ORDER.forEach((p, i) => { const x = 4 + i * 28; avatar(p, x + 14, 76); T(x + 14, 85, TITLE[p], 27, [MID, NAR], vis(p) ? C.text : C.dimText, 0.5); K.cap(x, 95, 14, 23, { t: 'M', lit: S.mute[p] }); K.cap(x + 14, 95, 14, 23, { t: 'S', lit: S.solo[p] }); });
  },
  scenes() { header('SCENES'); R(0, 20, N, 100, C.bg); const q = ez(ui, 'xf', S.norm('xf')); K.scenes(q); R(8, 80, 104, 4, C.track); for (let i = 0; i < 9; i++) R(9 + i * 12.5, 76, 2, 12, C.track); K.cap(Math.round(5 + q * 96), 72, 14, 20, { t: '', lit: 1 }); quads(96, 22, ['KEEP|A', 'KEEP|B', 'RELOAD', S.perfRec ? 'REC|ON' : 'REC|MOVES'], [0, 0, 0, S.perfRec]); },
  punch() {
    const act = [...S.fx.held, ...S.fx.latched].pop(), up = act && H.PB.includes(act), t = S.fx.target; R(0, 0, N, N, C.bg); R(0, 0, N, 19, act ? C.hot : C.hdr); if (act) T(4, 1, act, 78, K.titles, C.hotInk, 0, 18); else { T(4, 1, t < 0 ? 'PUNCH' : TITLE[t], 48, K.titles, C.hdrInk, 0, 18); chip('SHUFFLE', 62, 4); chip('SWING KILL', 76, 4); } K.cap(86, 2, 32, 16, { t: 'LATCH', lit: ui.latch });
    if (act && up) fxPic(act, 22, 42); else { FB.forEach(([n, x, w]) => T(x + (w >> 1), 21, n, w, [NAR], C.text, 0.5)); BLACK_X.forEach((b, i) => { const x = 4 + b * 7, on = S.fx.held.has(H.PA[i]) || S.fx.latched.has(H.PA[i]); slab(x - 3, 30, 6, 36, on ? C.hot : C.track); }); BLACK_X.forEach((b, i) => chip(H.PA[i], 4 + b * 7, (i % 2) ^ (i > 4 ? 1 : 0) ? 47 : 33)); }
    if (act && !up) return fxPic(act, 72, 46); FW.forEach(([n, a, k], f) => { T(4 + (a + k / 2) * 7, 71, n, k * 7 - 1 + (k === 4 ? 1 : 0), [NAR], C.text, 0.5); for (let i = a; i < a + k; i++) { const m = H.PB[i], on = S.fx.held.has(m) || S.fx.latched.has(m); slab(4 + i * 7, 80, 6, 39, on ? C.hot : C.fam[f]); } }); H.PB.forEach((n, i) => chip(n, 7 + i * 7 + ({ 0: 2, 2: 1, 13: -1, 15: -2 }[i] || 0), i % 2 ? 97 : 83));
  },
  mixer() { const b = bankNo(S, ui)[1], k = H.MIXROWS[b]; header(H.MIXN[b], { dots: [6, b, -1] }); R(0, 20, N, 100, C.bg); ORDER.forEach((p, i) => { const id = `m${p}.${k}`, x = 4 + i * 28; if (p === S.part) R(x, 118, 27, 2, C.hot); K.channel(p, x, ez(ui, 'm' + i, S.norm(id)), S.heard(p) ? S.level[p] : 0, b, S.fmt(id)); slab(x, 106, 27, 11, vis(p) ? C.on : C.off); T(x + 14, 106, TITLE[p], 26, [MID, NAR], vis(p) ? C.onInk : C.offInk, 0.5, 11); }); },
  strip() {
    const p = S.part, q = (k) => S.P[`m${p}.${k}`].v; header(TITLE[p], { dots: bankDots() }); knobRow(); R(0, 60, N, 60, C.bg); plot(62, 36); const E = (x) => { const g = (c, w, k) => (q(k) - 64) / 64 * Math.exp(-(((x - c) / w) ** 2)); return clamp(0.5 + 0.42 * ((q('lfb') ? g(0.25, 0.12, 'lf') : (q('lf') - 64) / 64 / (1 + Math.exp((x - 0.28) * 18))) + g(0.52, 0.13, 'mf') + (q('hfb') ? g(0.78, 0.12, 'hf') : (q('hf') - 64) / 64 / (1 + Math.exp((0.74 - x) * 18)))), 0, 1) * (q('hpf') < 1 ? 1 : 1 / (1 + Math.exp((q('hpf') / 127 * 0.55 - x) * 30))); };
    curve(62, 36, E, C.plotInk, C.plotLo); [1, 2].forEach((s) => { const t = q('i' + s); K.cap(4 + (s - 1) * 56, 101, 56, 17, { t: INSERTS[t], lit: t > 0, off: !t, big: 1 }); });
  },
  master() { header('MASTER', { dots: bankDots() }); knobRow(); R(0, 60, N, 60, C.bg); K.squeeze(ez(ui, 'gr', S.P['bc.in'].v ? clamp(S.gr * 0.85, 0, 1) : 0, 60)); meter(104, 62, 5, 56, S.master); meter(110, 62, 5, 56, S.master * 0.94); },
  wires() {
    header('WIRES'); R(0, 20, N, 100, C.bg); const sw = ui.sway * Math.sin(S.t / 70); ORDER.forEach((p, i) => { const x = 4 + i * 28; if (p === S.part) slab(x, 21, 27, 28, C.hot); avatar(p, x + 14, 29); T(x + 14, 39, TITLE[p], 25, [NAR], p === S.part ? C.hotInk : C.text, 0.5); });
    ORDER.forEach((p, i) => { if (p === S.part) return; wire(p, i, sw); }); wire(S.part, ORDER.indexOf(S.part), sw); ['REVERB', 'DELAY', 'C', 'D'].forEach((t, i) => { if (i > 1 && S.P['fx.' + 'cd'[i - 2]].v) t = SLOTS[S.P['fx.' + 'cd'[i - 2]].v]; K.cap(4 + i * 28, 100, 28, 19, { t }); });
  },
  reverb() { fxPage('REVERB', () => { const d = 0.08 + P7('fx.rdec') ** 2 * 0.9, l = 0.25 + 0.75 * P7('fx.rlev'), t = P7('fx.rtone'); for (let i = 0; i < 16; i++) K.hit(4 + i * 7, 116, 7, Math.round(Math.exp(-i / 16 / d) * l * (0.85 + 0.15 * hash(i, 3)) * 50), !i || i / 16 < t * 0.4, i); }); },
  delay() { fxPage('DELAY', () => { const w = dly[S.P['fx.dtime'].v] * 28, fb = P7('fx.dfb'), pg = P7('fx.dwid'); for (let i = 0; i < 24; i++) { const x = Math.round(5 + i * w), a = (i ? fb ** (i * 0.75) * (0.3 + 0.7 * P7('fx.dlev')) : 1); if (x > 108 || a < 0.05) break; const h = Math.round(a * 48), up = i % 2 ? Math.round(pg * 22 * (1 - a * 0.5)) : 0; K.hit(x, 116 - Math.min(up, 50 - h), Math.min(9, Math.max(3, Math.floor(w))), h, !i, i); } }); },
  slotc() { slot('c'); }, slotd() { slot('d'); },
  edit() { const p = S.part, c = S.cur(p), b = bankNo(S, ui)[1], len = p < 2 && b ? c.dl[p][S.drum[p]] || c.m[p].len : c.m[p].len, now = S.stepOf(p); header('EDIT ' + PARTS[p], { dots: bankDots() }); knobRow(); R(0, 60, N, 60, C.bg); plot(61, 34); for (let i = 0; i < 64; i++) { const on = p < 2 ? (b ? c.d[p][S.drum[p]][i].on : c.d[p].some((d) => d[i].on)) : c.b[p - 2][i].on, x = 5 + (i % 16) * 7, y = 63 + (i >> 4) * 8; if (i < len) R(x, y, 6, 6, i === now ? C.hot : on ? C.plotInk : C.plotLo); else R(x + 2, y + 2, 2, 2, C.plotLo); } quads(97, 21, ['UNDO', 'REDO', ui.clip ? 'PASTE' : 'COPY', 'CLEAR'], [0, 0, ui.clip, 0]); },
  line() { const p = Math.max(2, S.part); header(p === 2 ? 'LINE A' : 'LINE B', { dots: bankDots() }); knobRow(); roll(p, 60, 36, 0); R(0, 96, N, 24, C.bg); quads(97, 21, ['NEW|LINE', 'BEND|IT', 'UNDO', p === 2 ? 'GO|TO B' : 'GO|TO A'], [ui.flash > S.t]); },
  song() {
    const bar = S.songMode && S.playing ? S.songPos : ui.bar, v0 = clamp(ui.bar - 2, 0, Math.max(0, S.song.length - 6)); R(0, 0, N, 19, C.hdr); R(0, 19, N, 1, C.line); T(4, 1, 'SONG', 60, K.titles, C.hdrInk, 0, 18); K.cap(82, 2, 36, 16, { t: String(bar + 1), lit: 1, big: 1 }); R(0, 20, N, 100, C.bg);
    ORDER.forEach((p, r) => { const y = 21 + r * 19; if (p === S.part) R(0, y, 18, 18, C.hot); T(9, y, TITLE[p].replace('303', ''), 16, [MID, NAR], p === S.part ? C.hotInk : C.text, 0.5, 18); for (let c = 0; c < 6; c++) { const b = v0 + c, s = S.song[b]; if (!s) continue; K.cap(19 + c * 17, y, 17, 18, { t: s.mute[p] ? '' : String(s.p[p] + 1), off: s.mute[p], lit: S.songMode && b === S.songPos && !s.mute[p], big: 1 }); if (!r && s.rep > 1) for (let k = 0; k < Math.min(5, s.rep); k++) R(21 + c * 17 + k * 3, 21, 2, 2, C.hot); } });
    v.frame(18 + (ui.bar - v0) * 17, 20, 18, 77, C.hot, 1); quads(98, 21, ['ADD|BAR', 'CUT|BAR', 'MUTE', ui.songRec ? 'REC|SONG' : 'PLAY|SONG'], [0, 0, S.song[ui.bar].mute[S.part], S.songMode || ui.songRec]);
  },
  setup() { header('SETUP'); R(0, 20, N, 100, C.bg); const r = ui.row, nm = (i) => (SETTINGS[i][0] === 'THEME' ? 'COLOUR' : SETTINGS[i][0]); for (const [k, y] of [[-2, 24], [-1, 36], [1, 92], [2, 104]]) if (SETTINGS[r + k]) T(5, y, nm(r + k), 104, [MID, NAR], Math.abs(k) > 1 ? C.dimText : C.text); slab(2, 48, 110, 39, C.on); T(6, 51, nm(r), 102, [BOLD, MID, NAR], C.onInk); T(108, 63, H.setVal(S, r, ui), 102, K.titles, C.onInk, 1, 20); const h = 96 / SETTINGS.length; R(115, 22, 3, 96, C.track); R(115, Math.round(22 + r * h), 3, 5, C.hot); },
  colours() { const T0 = ui.themes; header('COLOUR'); R(0, 20, N, 100, C.bg); K.poster?.(); T(60, 62, T0[ui.hue], 112, K.titles, C.text, 0.5, 16); T0.forEach((_, i) => { const x = 4 + i * 7, on = i === ui.hue; K.swatch(i, x, on ? 82 : 88, 6, on ? 34 : 28); if (on) R(x + 1, 118, 4, 2, C.hot); }); if (ui.canFlip) { slab(4 + 7 - 3, 20, 6, 12, C.key); T(16, 22, ui.flip ? 'INK ON LIGHT' : 'LIGHT ON DARK', 100, [NAR], C.text); } },
};
const wire = (p, i, sw) => ['rev', 'dly', 'c', 'd'].forEach((k, j) => { const q = S.norm(`m${p}.${k}`); if (q < 0.01) return; const a = [12 + i * 28 + j * 3, 49], b = [12 + j * 28 + i * 3, 99], P = bez(a, [a[0] + sw * 10, 84], [b[0] - sw * 14, 60], b), w = 1 + Math.round(q * 5), sel = p === S.part; cable(P, C.line, w + 2); cable(P, sel ? C.send[j] : C.key, w); if (sel && S.heard(p) && S.level[p] > 0.1) for (let u = 0; u < 3; u++) { const t = P[Math.floor(((S.count * 0.35 + u / 3) % 1) * 60)]; R(Math.round(t[0]) - 2, Math.round(t[1]) - 2, 4, 4, C.hot); } });

// ---- help while a button is held, and yes / no
const HELP = { SEL: ['MUTES', 'DRUMS', 'MUTE  SOLO', 'FILTER'], ENV: ['SOUND', 'PICK DRUM', 'STEPS', 'SOUND'], LFO: ['MIXER', 'MUTES', 'PICK PART', 'FADERS'], EDIT: ['EDIT', 'PICK DRUM', 'UNDO COPY', 'LENGTH'], HOME: ['LIVE', 'ONE PART', 'PATTERNS', 'FILTER'], SAVE: ['SAVE', 'MUTES', 'COPY TO', 'FILTER'], ARP: ['LINES', 'MUTES', 'NEW LINE', 'RECIPE'], SEQ: ['STEPS', 'PICK DRUM', 'STEPS', 'SOUND'] }, MORE = { SEL: 'SCENES', LFO: 'CHANNEL', HOME: 'SPECTRUM' };
const help = () => { const n = ui.hb, h = HELP[n]; if (!h) return; const more = MORE[n], hh = more ? 88 : 73; R(0, 0, N, hh, C.pan); R(0, hh, N, 2, C.line); H.BPOS.forEach((b, i) => slab(4 + (i % 6) * 7, 4 + (i > 5 ? 7 : 0), 6, 6, b === n ? C.hot : C.off)); T(50, 3, h[0], 66, K.titles, C.ink, 0, 14); R(4, 20, 112, 1, C.track); const row = (y, f, t) => { f(y); T(28, y + 2, t, 90, [BOLD, MID, NAR], C.ink); }; row(25, (y) => slab(10, y - 1, 8, 13, C.line), h[1]); row(41, (y) => { slab(9, y - 1, 10, 13, C.line); slab(10, y, 8, 11, C.white); }, h[2]); row(57, (y) => K.knob(14, y + 6, 6, 0.7), h[3]); if (more) row(73, (y) => { slab(6, y + 1, 7, 9, C.hot); slab(15, y + 1, 7, 9, C.hot); }, more); };
const ask = () => { const a = ui.ask; R(0, 0, N, N, C.bg); R(0, 0, N, 19, C.hdr); T(4, 1, a.h || 'SURE?', 112, K.titles, C.hdrInk, 0, 18); a.q.forEach((t, i) => T(60, (a.q.length > 1 ? 26 : 34) + i * 17, t, 114, K.titles, C.text, 0.5, 14)); if (a.info) return K.cap(4, 66, 112, 50, { t: 'OK', lit: 1, big: 1 }); K.cap(4, 66, 55, 50, { t: 'NO', big: 1 }); K.cap(61, 66, 55, 50, { t: 'YES', lit: 1, big: 1 }); };

// ================================================================ start-up splashes: 3 s at 125 BPM, from nothing to the first screen
export const BT = 0.48, ramp = (t, a, b) => clamp((t - a) / (b - a), 0, 1), soft = (q) => q * q * (3 - 2 * q), out3 = (q) => 1 - (1 - q) ** 3, back = (q) => 1 + 2.4 * (q - 1) ** 3 + 1.4 * (q - 1) ** 2, lerp = (a, b, q) => a + (b - a) * q;
export const grab = (x, y, w, h) => { const o = new Uint16Array(w * h); for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) o[j * w + i] = v.b[(y + j) * W + x + i]; return { w, h, o }; };
export const put = (p, x, y, y1 = N, key = -1) => { x = Math.round(x); y = Math.round(y); for (let j = 0; j < p.h; j++) for (let i = 0; i < p.w; i++) if (y + j >= 0 && y + j < y1 && x + i >= 0 && x + i < N && p.o[j * p.w + i] !== key) v.b[(y + j) * W + x + i] = p.o[j * p.w + i]; };
export const NAME = [...'REBORN-1'];
// The name in big letters: every letter is built from bars, w x h with strokes t wide and u high, corners cut by c. Returns { g, x, w, h }: masks and left edges.
export const big = (h, w, t, u, c = 2, gap = 2) => {
  const make = (ch) => {
    const W0 = ch === '-' ? Math.round(w * 0.6) : ch === '1' ? t + 3 : w, G = Array.from({ length: h }, () => Array(W0).fill('.')), m = (h - u) >> 1;
    const bar = (x, y, a, b) => { for (let j = y; j < y + b; j++) for (let i = x; i < x + a; i++) if (G[j]?.[i]) G[j][i] = '#'; }, cut = (x, y) => { for (let j = 0; j < c; j++) for (let i = 0; i < c - j; i++) { const X = x ? W0 - 1 - i : i; if (G[y < 0 ? h - 1 - j : y + j]) G[y < 0 ? h - 1 - j : y + j][X] = '.'; } };
    if (ch === '-') bar(0, m, W0, u); else if (ch === '1') { bar(3, 0, t, h); bar(0, 2, 3, u); }
    else { bar(0, 0, t, h); if (ch !== 'E') bar(w - t, 0, t, h); if (ch !== 'N') bar(0, 0, w, u); if ('EB'.includes(ch)) bar(0, m, w - (ch === 'E' ? 2 : 0), u); if ('EBO'.includes(ch)) bar(0, h - u, w, u); }
    if (ch === 'R') { bar(0, m, w, u); cut(1, 0); for (let j = m + 1; j < h; j++) for (let i = t; i < w; i++) if (j >= m + u || i > w - 1 - c + (m + u - 1 - j > c ? c : 0)) G[j][i] = '.'; const a = m + u - 1; for (let j = a; j < h; j++) bar(Math.round(lerp(w - t - c - 1, w - t, clamp((j - a) / (h * 0.22), 0, 1))), j, t, 1); } if (ch === 'B') for (let j = m; j < m + u; j++) for (let i = w - 1; i > w - 1 - Math.max(1, c - 1); i--) G[j][i] = '.';
    if (ch === 'N') for (let j = 0; j < h; j++) { const q = clamp((j - h * 0.12) / (h * 0.76), 0, 1); if (q > 0 && q < 1) bar(Math.round(t - 1 + (w - 2 * t - 1) * q), j, 3, 1); }
    if ('RBON'.includes(ch) && ch !== 'N') cut(1, 0); if (ch === 'O') { cut(0, 0); cut(0, -1); } if ('BO'.includes(ch)) cut(1, -1); return G.map((r) => r.join(''));
  };
  const g = NAME.map(make), tw = g.reduce((a, q) => a + q[0].length + gap, -gap), x = []; let X = (N - tw) >> 1; for (const q of g) { x.push(X); X += q[0].length + gap; } return { g, x, h };
};

// ================================================================ an interface = the hands + a skin
export function make(skin) {
  const paint = (g, s, u) => { v = buf; S = s; ui = u; K = skin; C = skin.C; v.noclip(); skin.pal(u); };
  const out = (g) => { for (let y = 0; y < N; y++) for (let x = 0; x < N; x++) { const c = buf.b[y * W + x], i = (y * W + x) * 2; g.b[i] = g.b[i + 1] = g.b[i + W] = g.b[i + W + 1] = c; } };
  const scr = { ...D, ...skin.screens };
  return {
    id: skin.id, name: skin.name, line: skin.line, tour: skin.tour, stills: skin.stills, relabel: H.relabel, coverage: H.coverage, key: H.key, btn: H.btn, turn: H.turn, lights: H.lights,
    init(s) { s.part = skin.part ?? 1; return H.start(s, { themes: skin.themes, canFlip: skin.canFlip, name: skin.name, ...skin.own?.() }); },
    frame(g, s, u, dt) {
      H.advance(s, u, dt); paint(g, s, u); const glo = s.held.btn.has('GLO') && (s.t - u.ht > 200 || u.used);
      if (u.ask) ask(); else if (glo) scr.colours(); else if (heldStep(s, u) >= 0) scr.held(); else scr[u.page === 'copyto' ? 'patterns' : u.page === 'steps' && s.part > 1 ? 'bass' : u.page]();
      v.noclip(); if (!u.ask && !glo) { if (u.show) readout(); if (u.hb && u.hb !== 'FX' && !u.used && s.t - u.ht > 700) help(); } v.noclip(); out(g);
    },
    colours: () => skin.C,
    splash(g, s, u, t) { paint(g, s, u); u.dt = 1000; skin.splash(t); v.noclip(); out(g); },  // t: seconds since power-on; at 3.0 it is the first screen
    specimen(g, s) { const u = this.init(s); u.page = 'specimen'; u.dt = 50; paint(g, s, u); R(0, 0, N, N, C.bg); T(30, 8, '0', 60, [skin.values[0]], C.text, 0.5, 50); T(90, 8, '8', 60, [skin.values[0]], C.text, 0.5, 50); T(60, 66, '0 8 6 3 B 5 S', 116, [skin.titles[0], MID, NAR], C.text, 0.5, 14); T(60, 90, '0123456789', 116, [skin.values[1]], C.text, 0.5, 16); out(g); },
  };
}
const dname = () => DNAME[DRUMS[S.part][S.drum[S.part]]];
export { R, dname, clamp, hex, vis, avatar, IC };
