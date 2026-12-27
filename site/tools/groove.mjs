#!/usr/bin/env node
// SPDX-License-Identifier: GPL-3.0-only
// The pattern editor's groove into the site:  node tools/groove.mjs GROOVE.json     (then build.sh)
// GROOVE.json has at least { saved }. The firmware plays it again here, so the waveforms are this build's.
import { readFileSync, writeFileSync } from "node:fs";
import { capture, unpack } from "../src/play/groove.js";

const here = (f) => new URL(f, import.meta.url);
const { saved } = JSON.parse(readFileSync(process.argv[2]));
for (const [k, s] of Object.entries(saved)) if (!/^\d+$/.test(k) || !/^[\w+/=]*$/.test(s)) throw new Error("not a groove");
const { bpm, silent, ...g } = await capture(readFileSync(here("../../open/build/emu/x0x.wasm")), unpack(saved));
if (silent) throw new Error("it plays nothing");
writeFileSync(here("../src/demo-data.js"), "// Made by tools/groove.mjs: the saved project the page plays, and what each USB channel records until it repeats, as the firmware plays them.\n" +
  `export const groove = ${JSON.stringify(g)};\n`);
console.log(`${bpm} BPM, ${g.bars} bars, ${g.loop.toFixed(2)} s`);
