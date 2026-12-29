// SPDX-License-Identifier: GPL-3.0-only
// The manual's screens, from the firmware the site runs:  node tools/manual/shots.mjs   (after build.sh; writes src/manual/img/*.png,
// and the homepage's src/img/*.png)
// Each picture is the display's own 240 x 240 pixels after the presses listed for it, so a new firmware only needs a new run.
import { mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { crc32, deflateSync } from "node:zlib";
import { groove } from "../../src/demo-data.js";
import { FM1, fast } from "../../src/manual/steps.js";

const at = (p) => new URL(p, import.meta.url), OUT = at("../../src/manual/img/");
const wasm = readFileSync(at("../../dist/reborn-1.wasm"));
const store = Object.fromEntries(Object.entries(groove.saved).map(([o, s]) => [o, Buffer.from(s, "base64")]));

function png(fb) {                                    // RGB565, big-endian, into a palette PNG where the colours fit, else true colour
  const px = Array.from(fb, (w) => { const v = (w >> 8 | w << 8) & 0xFFFF, r = v >> 11, g = v >> 5 & 63, b = v & 31; return (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2); });
  const pal = [...new Set(px)], idx = new Map(pal.map((c, i) => [c, i])), few = pal.length <= 256, n = few ? 1 : 3;
  const raw = Buffer.alloc(240 * (240 * n + 1));
  px.forEach((c, i) => {
    const o = Math.floor(i / 240) * (240 * n + 1) + 1 + i % 240 * n;
    if (few) raw[o] = idx.get(c); else raw.writeUIntBE(c, o, 3);
  });
  const chunk = (t, d) => { const b = Buffer.concat([Buffer.from(t), d]), h = Buffer.alloc(4), c = Buffer.alloc(4); h.writeUInt32BE(d.length); c.writeUInt32BE(crc32(b)); return Buffer.concat([h, b, c]); };
  const ihdr = Buffer.from([0, 0, 0, 240, 0, 0, 0, 240, 8, few ? 3 : 2, 0, 0, 0]);
  const plte = Buffer.from(pal.flatMap((c) => [c >> 16, c >> 8 & 255, c & 255]));
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", ihdr), ...(few ? [chunk("PLTE", plte)] : []), chunk("IDAT", deflateSync(raw, { level: 9 })), chunk("IEND", Buffer.alloc(0))]);
}

async function shot(name, script, { blank, out = OUT, skin } = {}) {
  const fm = await FM1.load(wasm.buffer.slice(wasm.byteOffset, wasm.byteOffset + wasm.length));
  fm.boot(blank ? {} : store);
  if (skin) fm.x.web_set_skin(skin);
  fm.run(300);
  fast(fm, script);
  writeFileSync(new URL(name + ".png", out), png(fm.frame()));
}

export const SHOTS = JSON.parse(readFileSync(at("shots.json")));
rmSync(OUT, { recursive: true, force: true });
mkdirSync(OUT, { recursive: true });
for (const [name, s] of Object.entries(SHOTS)) {
  const t = typeof s === "string" ? { do: s } : s;
  await shot(name, t.do, t);
}
// what the homepage shows until a machine plays
const HOMEPAGE = {
  live: "tap PLAY; wait 1400",
  909: "tap SEQ; tap PLAY; wait 1400",
  808: "turn ALGO -1; tap SEQ; tap PLAY; wait 1400",
  "303a": "turn ALGO -3; tap ENV; tap PLAY; wait 1400",
  "303b": "turn ALGO -2; tap SEQ; tap PLAY; wait 1400",
  mix: "tap LFO; tap PLAY; wait 1400",
  fx: "tap FX; tap FX; wait 200; tap PLAY; wait 1400",
  punch: "tap FX; wait 1600; tap PLAY; wait 1400",
};
["", "lv/", "sm/", "gr/"].forEach((d) => mkdirSync(at("../../src/img/" + d), { recursive: true }));
for (const [skin, dir] of ["", "lv/", "sm/", "gr/"].entries()) {
  for (const [name, script] of Object.entries({ ...HOMEPAGE, "q-beat": SHOTS["q-beat"] })) await shot(name, script.do ?? script, { blank: script.blank, out: at("../../src/img/" + dir), skin });
  if (!skin) continue;
  mkdirSync(at("../../src/manual/img/" + dir), { recursive: true });       // the quick guide's, for a page that wears the skin
  for (const name of new Set(["live", ...[...readFileSync(at("../../src/manual/index.html"), "utf8").matchAll(/<figure class="lcd"><img src="img\/([^"]+)\.png/g)].map((m) => m[1])])) await shot(name, SHOTS[name].do ?? SHOTS[name], { ...SHOTS[name], out: at("../../src/manual/img/" + dir), skin });
}
console.log(Object.keys(SHOTS).length + " screens, " + Object.keys(HOMEPAGE).length + " for the homepage");
