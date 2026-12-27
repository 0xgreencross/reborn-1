// SPDX-License-Identifier: GPL-3.0-only
// The letters of the three pixel skins (open/ui/pixel-faces/core/kit.js) as JSON, for make_fonts.py. A page needs a few signs a screen does not: , ' ( ) & "
import { MID, LOW, grow } from "../open/ui/pixel-faces/core/kit.js";
import { font } from "../open/ui/pixel-faces/core/px.js";
const MORE = { ",": [".#", ".#", "#."], "'": ["#", "#"], "(": [".#", "#.", "#.", "#.", "#.", "#.", ".#"], ")": ["#.", ".#", ".#", ".#", ".#", ".#", "#."], "&": [".##..", "#..#.", "#.#..", ".#...", "#.#.#", "#..#.", ".##.#"], '"': ["#.#", "#.#"] };
const more = (f, h, top) => {                     // h rows a glyph, its capitals between top and top + 7
  const g = { ...f.g };
  for (const [k, r] of Object.entries(MORE)) {
    const at = k === "," ? top + 6 : top, w = r[0].length;
    g[k] = Array.from({ length: h }, (_, y) => r[y - at] ?? ".".repeat(w));
  }
  return font(g, { gap: f.gap, sp: f.sp });
};
const M = more(MID, 9, 0), L = more(LOW, 12, 2);    // two rows below the line, for the comma
for (const k in MID.g) M.g[k] = [...MID.g[k], ...Array(2).fill(".".repeat(MID.g[k][0].length))];
const B = grow(M, { dx: 1 }), F = grow(M, { cols: [2, 2], rows: [1, 2, 5], dx: 1, dy: 1 }), S = grow(M, { cols: [2], rows: [2, 5], dx: 2, dy: 1 }), LB = grow(L, { dx: 1 });
const { BOLD, FAT, LOWB } = await import("../open/ui/pixel-faces/core/kit.js");
B.g.N = [...BOLD.g.N, "......", "......"]; F.g.N = [...FAT.g.N, "........", "........"]; LB.g.m = LOWB.g.m; LB.g.w = LOWB.g.w;
const out = (name, f, cap) => ({ name, cap, gap: f.gap, sp: f.sp, g: f.g });
console.log(JSON.stringify([out("Level Bold", B, 7), out("Level Fat", F, 11), out("Summer", S, 10), out("Teeth", LB, 10), out("Teeth Thin", L, 10)]));
