// SPDX-License-Identifier: GPL-3.0-only
// The conditions the pattern editor sets are the ones the firmware plays, before and after a save:  node test/conditions.mjs
import { readFileSync } from "node:fs";
import { FM1 } from "../src/fm1.js";
import { frames, rack, save } from "../src/play/groove.js";
import { KINDS, kindOf } from "../src/play/conditions.js";

const wasm = readFileSync(new URL("../../open/build/emu/x0x.wasm", import.meta.url));
let bad = 0;
const ok = (c, what) => { console.log((c ? "ok   " : "FAIL ") + what); if (!c) bad++; };
async function boot(store) {
  const fm = await FM1.load(wasm);
  fm.boot(store); fm.run(200); rack(fm, 49, 3, 2000 & 127, 2000 >> 7);
  return fm;
}
// a 909 kick on step 1 with condition c: which of the first passes it is heard on
async function heard(c, passes, setup) {
  let fm = await boot({});
  rack(fm, 48, 0, 0, 0, 1);
  if (fm.x.web_set_cond(0, 0, 0, c)) throw new Error("not set");
  setup?.(fm);
  fm = await boot(save(fm));                             // from the saved project, as the site plays it
  setup?.(fm);
  if (new Uint8Array(fm.x.memory.buffer, fm.x.web_conds(0), 1)[0] !== c) throw new Error("not saved");
  fm.script(["tap PLAY"]);
  const bar = 4 * 60 / 200 * 44100;
  let out = "", at = 0;
  while (at < 4410) { fm.render(441); at += 441; }       // PLAY is pressed for a moment first; listen from there
  for (let i = 0; i < passes; i++) {
    let peak = 0;
    for (const end = 4410 + (i + 1) * bar - 8820; at < end; at += 441) { fm.render(441); for (const v of fm.sound(441)[0]) peak = Math.max(peak, Math.abs(v)); }
    for (const end = 4410 + (i + 1) * bar - 4410; at < end; at += 441) fm.render(441);
    out += peak > .01 ? "x" : ".";
  }
  return out;
}
const k = (name) => KINDS.find((v) => v.name === name).first, val = (name, text) => KINDS.find((v) => v.name === name).values.find((v) => v[1] === text)[0];
for (const [c, want, setup] of [
  [val("A:B", "1:2"), "x.x.x.x."], [val("A:B", "3:4"), "..x...x."], [val("Not A:B", "Not 3:4"), "xx.xxx.x"], [val("A:B", "8:8"), ".......x"],
  [k("Fill"), "........"], [k("Not fill"), "xxxxxxxx"], [k("First"), "x......."], [k("Not first"), ".xxxxxxx"], [k("Last"), "........"], [k("Not last"), "xxxxxxxx"],
  [k("One-shot"), "x......."], [k("Scene A"), "xxxxxxxx"], [k("Scene B"), "........"],
  [val("While playing", "808"), "xxxxxxxx"], [val("While muted", "808"), "........"], [val("While muted", "808"), "xxxxxxxx", (fm) => rack(fm, 53, 1, 127, 1)],
]) { const got = await heard(c, 8, setup); ok(got === want, `${kindOf(c).name} ${kindOf(c).short(c)}: ${got}${got === want ? "" : ", want " + want}`); }
const some = await heard(50, 24);
ok(/x/.test(some) && /\./.test(some), "Chance 50%: " + some);
// every value has one name, and every name is a value
const all = KINDS.flatMap((v) => v.values.map(([c]) => c));
ok(new Set(all).size === all.length && KINDS.every((v) => v.values.every(([c]) => kindOf(c) === v)), "every value belongs to one kind");
console.log(bad ? `${bad} FAILED` : "all ok");
process.exit(bad ? 1 : 0);
