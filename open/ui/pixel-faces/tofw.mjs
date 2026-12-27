// node tofw.mjs > ../../firmware/src/app/pixel_data.h     the pixel fonts, signs, creatures, big letters and colours, packed for the firmware (app/pixel.c)
import fs from 'node:fs'; import { MID, NAR, LOW, LOWB, BOLD, FAT, IC, big, hex } from './core/kit.js'; import { rgb } from './core/px.js';
const O = [], n = (r) => parseInt(r.replace(/[^#]/g, '0').replace(/#/g, '1'), 2) || 0, src = (f) => fs.readFileSync(new URL('./proposals/' + f + '.js', import.meta.url), 'utf8');
const CH = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-+./:#%!?><'; let bytes = 0;
const arr = (t, name, dim, v) => { const w = t === 'uint16_t' ? 2 : 1; bytes += v.flat(9).length * w; O.push(`static const ${t} ${name}${dim} = {\n    ${v.map((r) => (Array.isArray(r) ? '{' + r.join(', ') + '}' : r)).join(',\n    ')}};`); };
const glyph = (f, c) => f.g[c] || f.g[c.toLowerCase()] || (c === '<' && f.g['>'].map((r) => [...r].reverse().join('')));
O.push('/* SPDX-License-Identifier: GPL-3.0-only */', '/* Made by ui/pixel-faces/tofw.mjs: do not edit. A glyph: a byte a row, the first with the width in its top three bits */', `#define PX_CHARS "${CH}"`, `#define PX_NG ${CH.length}`);
for (const [f, nm] of [[MID, 'PX_MID'], [NAR, 'PX_NAR'], [LOW, 'PX_LOW']]) arr('uint8_t', nm, `[PX_NG][${f.h}]`, [...CH].map((c) => { const g = glyph(f, c); return g.map((r, i) => n(r) | (i ? 0 : g[0].length << 5)); }));
arr('uint8_t', 'PX_BOLD_N', '[7]', BOLD.g.N.map(n)); arr('uint8_t', 'PX_FAT_N', '[11]', FAT.g.N.map(n)); arr('uint8_t', 'PX_LOWB_MW', '[2][12]', [LOWB.g.m.map(n), LOWB.g.w.map(n)]);
const PF = { REPEAT: 'REPEAT', 'TAPE STOP': 'TAPESTOP', REVERSE: 'REVERSE', FREEZE: 'FREEZE', HALF: 'HALF', DOUBLE: 'DOUBLE', 'SEQ REV': 'SEQREV', SHUFFLE: 'SHUFFLE', SCRATCH: 'SCRATCH', GATE: 'GATE', 'SWING KILL': 'SWINGKILL', 'JUMP BACK': 'JUMPBACK', 'PAGE LOOP': 'PAGELOOP', 'LOW PASS': 'LPF', 'HIGH PASS': 'HPF', BAND: 'BAND', 'KILL LOW': 'KILLLO', 'KILL MID': 'KILLMID', 'KILL HIGH': 'KILLHI', 'DLY THROW': 'THROW', 'ECHO FRZ': 'ECHOFRZ', 'REV WASH': 'WASH', CRUSH: 'CRUSH', DRIVE: 'DRIVE', PUMP: 'PUMP', ACID: 'ACID', 'OCT UP': 'OCTUP', BUILD: 'BUILD', DROP: 'DROP' };
for (const k in IC) if (!PF[k]) throw k; arr('uint8_t', 'PX_SIGN', '[NPF][7]', Object.keys(PF).map((k) => `[PF_${PF[k]}] = {${IC[k].map(n).join(', ')}}`)); bytes += 29 * 7;
// LEVEL ONE: the runners (#, then o), the shades of its 16 colours
const RUN = eval(src('lv').match(/const RUN = (\[[\s\S]*?\n\]);/)[1]); arr('uint16_t', 'LV_RUN', '[4][12][2]', RUN.map(([b, a, c]) => [...b, ...a, ...c].map((r) => `{${n(r)}, ${parseInt(r.replace(/[^o]/g, '0').replace(/o/g, '1'), 2) || 0}}`))); bytes += 4 * 12 * 2;
const hsl = eval('(' + src('lv').match(/const hsl = (.*);\n/)[1] + ')'), INKS = eval(src('lv').match(/const INKS = (\[.*\]);/)[1]);
arr('uint16_t', 'LV_INK', '[16][4]', INKS.map(([, h, s]) => [hsl(h, s * 0.9, 0.055), hsl(h, s * 0.85, 0.2), hsl(h, s, 0.47), hsl(h, Math.min(1, s * 1.1), 0.84)]));
const list = (f, nm) => { const s = src(f).match(new RegExp(`const ${nm} = (\\[\\[.*?\\]\\])\\.map`))[1]; return eval(s); };
const PAPER = list('sm', 'PAPER'), SKIN = list('gr', 'SKIN'); arr('uint16_t', 'SM_PAPER', '[5][3]', PAPER.map(([, ...c]) => c.map(hex)));
arr('uint16_t', 'GR_SKIN', '[5][5]', SKIN.map(([, ...c]) => c.map(hex)));
arr('uint16_t', 'GR_SPEC', '[8]', eval(src('gr').match(/const FALSE = (\[.*?\])\.map/)[1]).map(hex));
// the name in big letters: R E B O N 1 -, each a run of equal rows after the other: how many, then the row's 14 pixels
for (const [nm, a] of [['LV_NAME', [46, 14, 4, 6, 2, 2]], ['SM_NAME', [40, 14, 5, 7, 3, 2]], ['GR_NAME', [34, 13, 5, 6, 1, 2]]]) {
  const B = big(...a), d = [], at = []; [0, 1, 2, 3, 5, 7, 6].forEach((i) => { at.push(d.length); let p = -1, c = 0; for (const r of [...B.g[i], null]) { const q = r === null ? -2 : n(r.padEnd(14, '.')); if (q === p && c < 3) c++; else { if (p >= 0) d.push(p | (c - 1) << 14); p = q; c = 1; } } });
  arr('uint16_t', nm, `[${d.length}]`, [d.join(', ')]); bytes += (d.length - 1) * 2; arr('uint8_t', nm + '_AT', '[7]', [at.join(', ')]); O.push(`/* ${nm}: left edges ${B.x.join(' ')}; widths ${B.g.map((g) => g[0].length).join(' ')} */`);
}
console.log(O.join('\n')); console.error(bytes + ' bytes');
