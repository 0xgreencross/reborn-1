// SPDX-License-Identifier: GPL-3.0-only
// Taps that begin and end while the firmware stands still (a slow page) still reach it, in order: node site/test/taps.mjs
import { readFileSync } from "node:fs";
import { BTN, ENC, FM1, WHITE } from "../src/fm1.js";
const wasm = await WebAssembly.compile(readFileSync(new URL("../../open/build/emu/x0x.wasm", import.meta.url)));
let bad = 0;
const ok = (is, what) => { console.log(is ? "ok  " : "FAIL", what); if (!is) bad++; };
const fresh = async () => { const fm = await FM1.load(wasm); fm.boot(); fm.run(3000); return fm; };
const picture = (fm) => { const f = fm.frame(); let h = 0; for (const v of f) h = Math.imul(h, 31) + v | 0; return h; };
const tap = (fm, b, ms) => { fm.buttons(1 << b); fm.run(ms); fm.buttons(0); fm.run(ms); };
const key = (fm, k, ms) => { fm.keybed(1 << k); fm.run(ms); fm.keybed(0); fm.run(ms); };

const slow = await fresh(), quick = await fresh(), still = picture(quick);
tap(slow, BTN.SEQ, 100); tap(quick, BTN.SEQ, 0);
slow.run(2000); quick.run(2000);
ok(picture(quick) !== still && picture(quick) === picture(slow), "a button tapped in no time opens its screen");
key(slow, WHITE[2], 100); key(quick, WHITE[2], 0);
slow.run(2000); quick.run(2000);
ok(picture(quick) === picture(slow), "and a key tapped in no time sets its step");
const steps = picture(quick);
key(quick, WHITE[2], 0); key(quick, WHITE[2], 0); quick.run(2000);
ok(picture(quick) !== steps, "two quick taps count as two: accented, then off");
key(slow, WHITE[2], 100); key(slow, WHITE[2], 100); slow.run(2000);
ok(picture(quick) === picture(slow), "and leave what two slow ones leave");
tap(quick, BTN.HOME, 0); quick.turn(ENC.ALGO, 1); quick.run(2000);
tap(slow, BTN.HOME, 100); slow.run(300); slow.turn(ENC.ALGO, 1); slow.run(2000);
ok(picture(quick) === picture(slow), "a knob turned right after a tap turns on the screen the tap opened");
const two = await fresh(); two.keybed(1 << WHITE[0]); two.run(5); two.keybed(1 << WHITE[0] | 1 << WHITE[4]);
ok(!two.later.length, "a second key pressed right after another isn't held back");
process.exit(bad ? 1 : 0);
