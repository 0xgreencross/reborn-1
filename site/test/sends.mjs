// SPDX-License-Identifier: GPL-3.0-only
// The delay and reverb amounts, the mixer's sliders and the Effects panel:  node test/sends.mjs PREVIEW_DIR [SCREENSHOT_DIR]
import { createRequire } from "node:module";
import { readFileSync } from "node:fs";
import { FM1 } from "../src/fm1.js";
import { rack } from "../src/play/groove.js";
const { chromium } = createRequire(import.meta.url)("playwright");
const [dir, shots] = process.argv.slice(2);
let bad = 0;
const ok = (c, what) => { console.log((c ? "ok   " : "FAIL ") + what); if (!c) bad++; };

// what the firmware plays on its effects channel: a 303A line with its delay amount at 0, then at 100
{
  const peak = async (amount) => {
    const fm = await FM1.load(readFileSync(new URL("../../open/build/emu/x0x.wasm", import.meta.url))), x = fm.x;
    fm.boot({}); fm.run(200); rack(fm, 51, 4);
    x.web_new_line(0);
    for (let p = 0; p < 4; p++) { rack(fm, 43, 5, p, 1, 0); rack(fm, 43, 5, p, 2, 0); }
    rack(fm, 43, 5, 2, 2, amount); fm.run(300);
    x.web_peaks_clear(); fm.script(["tap PLAY"]); fm.run(3000);
    const pk = new Float32Array(x.memory.buffer, x.web_peaks(), 24);
    return Array.from({ length: 12 }, (_, i) => Math.max(pk[2 * i + 1], -pk[2 * i]));
  };
  const none = await peak(0), some = await peak(100), fx = 8;   // USB_CH_FX
  ok(none[fx] < 1 && some[fx] > 100, `303A into the delay: ${none[fx].toFixed(2)} at 0, ${some[fx].toFixed(0)} at 100`);
}

const b = await chromium.launch(), errors = [];
for (const touch of [false]) {                         // fingers: touch.mjs
  const c = await b.newContext(touch ? { viewport: { width: 390, height: 844 }, hasTouch: true, isMobile: true } : { viewport: { width: 1440, height: 900 } }), how = touch ? "phone: " : "desk: ";
  const p = await c.newPage(), ready = () => p.waitForFunction(() => document.querySelectorAll(".s.on").length > 10);
  p.on("pageerror", (e) => errors.push(e.message));
  await p.goto(`file://${dir}/editor.html`); await ready();
  const knob = (k) => p.locator(`[data-k="${k}"]`), said = (k) => knob(k).locator("..").locator("output").innerText(), turn = (k, v) => knob(k).evaluate((e, v) => { e.value = v; e.dispatchEvent(new Event("input", { bubbles: true })); e.dispatchEvent(new Event("change", { bubbles: true })); }, v);
  const parts = [0, 1, 2, 3].flatMap((n) => [`5.${n}.2`, `5.${n}.1`]);
  let seen = 0;
  for (const k of parts) if (await knob(k).isVisible()) seen++;
  ok(seen === 8, how + "every part shows its Delay amount and Reverb amount");
  ok((await knob("5.2.2").getAttribute("aria-label")) === "Delay amount", how + "in plain words");
  await turn("5.2.2", 0);
  ok(await said("5.2.2") === "none", how + "0 says none");
  await turn("5.3.2", 33); await turn("4.0.9", 20); await turn("4.1.0", 10);
  ok(await said("5.3.2") === "33", how + "and the rest their number");
  await turn("4.0.2", 0);
  const none = await said("4.0.2");
  await turn("4.0.2", 50);
  ok(none === "off" && await said("4.0.2") === "50", how + "the master's drive: off at 0, and on from there");
  await p.locator(".p2 summary").click();
  await turn("5.2.6", 80); await turn("4.5.2", 40);
  ok(await said("4.5.2") === "-24", how + "the delay's own EQ");
  ok(await said("5.2.6") === "+16", how + "the EQ opens");
  await p.waitForTimeout(1200);
  await p.reload(); await ready();
  ok(await said("5.2.2") === "none" && await said("5.3.2") === "33" && await knob("4.0.9").inputValue() === "20" && await knob("4.1.0").inputValue() === "10" && await knob("5.2.6").inputValue() === "80", how + "all kept for the next visit");
  if (!touch) {
    // the drawn FM-1: LFO, DELAY's faders, KNOB 1 is the 303A's
    const tap = async (n) => { await p.getByRole("button", { name: n, exact: true }).click(); await p.waitForTimeout(250); };
    await tap("LFO"); await tap("OCT+"); await tap("OCT+"); await tap("OCT+");
    await p.locator('[aria-label="KNOB 1 knob"]').press("ArrowUp"); await p.waitForTimeout(500);
    ok(await said("4.0.2") === "50", "kept with its kind of distortion");
    ok(await said("5.2.2") !== "none", "turned on the drawn FM-1, the slider follows: " + await said("5.2.2"));
  }
  shots && await p.locator(".fx").screenshot({ path: `${shots}/effects${touch ? "-phone" : ""}.png` });
  ok(await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth), how + "no sideways scroll");
  await c.close();
}
ok(!errors.length, "no errors " + errors.join("; "));
await b.close();
console.log(bad ? `${bad} FAILED` : "all ok");
process.exit(bad ? 1 : 0);
