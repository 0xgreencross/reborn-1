// SPDX-License-Identifier: GPL-3.0-only
// Parts of different lengths: the firmware brings them round together after as many bars as cycle() says:  node test/lengths.mjs
import { readFileSync } from "node:fs";
import { FM1 } from "../src/fm1.js";
import { cycle, frames, rack } from "../src/play/groove.js";

const wasm = readFileSync(new URL("../../open/build/emu/x0x.wasm", import.meta.url));
let bad = 0;
const ok = (c, what) => { console.log((c ? "ok   " : "FAIL ") + what); if (!c) bad++; };
for (const [lens, want] of [[[16, 16, 16, 16], 4], [[16, 16, 15, 16], 15], [[16, 12, 16, 16], 6], [[16, 16, 16, 14], 7], [[16, 16, 20, 16], 5], [[16, 64, 16, 32], 4], [[15, 14, 13, 16], 16]]) {
  const bars = cycle(lens.map((n) => [n, 0, 0]));
  const fm = await FM1.load(wasm);
  fm.boot({}); fm.run(200);
  rack(fm, 49, 3, 2400 & 127, 2400 >> 7);
  lens.forEach((n, p) => fm.x.web_set_len(p, n));
  rack(fm, 51, 4); fm.run(40); frames(fm);
  fm.script(["tap PLAY"]);
  // each part's steps as they come, and how many 16ths had passed when all were on their first at once
  let last = null, sixteenths = -1, first = 0;
  const seen = [new Set(), new Set(), new Set(), new Set()];
  for (let ms = 0; ms < 17000 && !first; ms += 5) {
    fm.run(5);
    for (const f of frames(fm)) if (f[0] === 59 && f[1] < 127) {
      if (last === null || f[1] !== last) { sixteenths++; last = f[1]; }
      f.slice(1, 5).forEach((s, p) => seen[p].add(s));
      if (sixteenths > 0 && sixteenths % 16 === 0 && f.slice(1, 5).every((s) => s === 0)) first = sixteenths / 16;
    }
  }
  const capped = want === 16;
  ok(bars === want && (capped ? !first : bars % first === 0) && seen.every((s, p) => s.size === lens[p]), `${lens.join(", ")}: ${capped ? "not within 16 bars" : `together after ${first}`}, ${bars} drawn`);
}
ok(cycle([[16, 1, 0], [16, 0, 0], [16, 0, 0], [16, 0, 0]]) === 4 && cycle([[16, 0, 0], [16, 0, 0], [9, 0, 2], [16, 0, 0]]) === 4, "triplets and ping-pong");
console.log(bad ? `${bad} FAILED` : "all ok");
process.exit(bad ? 1 : 0);
