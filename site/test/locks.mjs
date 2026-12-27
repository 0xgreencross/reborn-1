// SPDX-License-Identifier: GPL-3.0-only
// Parameter locks in the pattern editor, by mouse (fingers are in touch.mjs):  node test/locks.mjs PREVIEW_DIR [SCREENSHOT_DIR]
import { createRequire } from "node:module";
import { readFileSync } from "node:fs";
import { FM1 } from "../src/fm1.js";
import { frames, rack, save } from "../src/play/groove.js";
const { chromium } = createRequire(import.meta.url)("playwright");
const [dir, shots] = process.argv.slice(2);
let bad = 0;
const ok = (c, what) => { console.log((c ? "ok   " : "FAIL ") + what); if (!c) bad++; };

// what the firmware plays: a kick on steps 1 and 9, step 9 with its own LEVEL of 0
{
  const wasm = readFileSync(new URL("../../open/build/emu/x0x.wasm", import.meta.url)), fm = await FM1.load(wasm), x = fm.x;
  fm.boot({}); fm.run(200); rack(fm, 51, 4);
  rack(fm, 48, 0, 0, 0, 1); rack(fm, 48, 0, 8, 0, 1);
  const level = Array.from({ length: 16 }, (_, i) => i).find((i) => { const r = rack(fm, 41, 0, 0, i).find((f) => f[0] === 41); return r && String.fromCharCode(...r.slice(8)).startsWith("Level"); });
  ok(x.web_set_lock(0, 0, 0, level, 8, 0) === 0 && x.web_locks(0) === 1, "a lock goes in");
  ok(x.web_set_lock(0, 1, 0, level, 8, 0) === -1 && x.web_set_lock(0, 0, 0, level, 64, 0) === -1, "not on another part's knob, nor past step 64");
  const loud = () => {
    x.web_peaks_clear(); fm.script(["tap PLAY"]);
    const out = [], at = () => frames(fm).filter((f) => f[0] === 59).pop()?.[1];
    // the 909's own channel, just after each half's first step
    for (let ms = 0, was = -1; out.length < 6 && ms < 9000; ms += 5) {
      fm.run(5);
      const s = at() ?? was;
      if (s === was || s > 15) continue;
      if (s % 8 === 1) x.web_peaks_clear();
      if (s % 8 === 3) { const pk = new Float32Array(x.memory.buffer, x.web_peaks(), 24); out.push(Math.round(Math.max(pk[13], -pk[12]))); }
      was = s;
    }
    fm.script(["tap PLAY"]); fm.run(2500);
    return out;
  };
  const a = loud();
  ok(a[0] > 100 && [1, 3, 5].every((i) => a[i] < a[0] / 8 && a[i - 1] > a[0] / 2), `the locked step is quiet, the other isn't (${a.join(", ")})`);
  const again = await FM1.load(wasm);
  again.boot(save(fm)); again.run(200);
  ok(again.x.web_locks(0) === 1, "it's saved with the project");
  x.web_set_lock(0, 0, 0, level, 8, 255);
  ok(x.web_locks(0) === 0, "and it goes");
}

const b = await chromium.launch(), errors = [];
const open = async (c) => { const p = await c.newPage(); p.on("pageerror", (e) => errors.push(e.message)); await p.goto(`file://${dir}/editor.html`); await p.waitForFunction(() => document.querySelectorAll(".s.on").length > 10); return p; };
for (const touch of [false]) {                         // fingers: touch.mjs
  const c = await b.newContext(touch ? { viewport: { width: 390, height: 844 }, hasTouch: true, isMobile: true } : { viewport: { width: 1440, height: 900 } }), how = touch ? "touch: " : "mouse: ";
  const p = await open(c), hit = (l) => (touch ? l.tap() : l.click());
  const before = await p.evaluate(() => [...document.querySelectorAll(".s")].map((s) => s.className).join());
  const mode = p.locator(".p0 .side button", { hasText: "Locks" }), row = (part, r) => p.locator(`.p${part} .row`).nth(r), knobs = p.locator(".p0 .locks");
  await hit(mode);
  ok(await p.locator(".p0 .knobs p").innerText() !== "", how + "it says what to do");
  await hit(row(0, 0).locator(".s.on").nth(0));
  ok(await knobs.locator("label").count() > 6 && await p.locator('.p0 [data-f="Plays"]').count() === 1, how + "one step: when it plays, and its knobs");
  const decay = knobs.locator("label", { hasText: "Decay" }).first().locator("input"), was = await decay.inputValue();
  await decay.scrollIntoViewIfNeeded();
  const box = await decay.boundingBox();
  if (touch) await p.touchscreen.tap(box.x + box.width * .25, box.y + box.height / 2);
  else { await p.mouse.move(box.x + box.width * .8, box.y + box.height / 2); await p.mouse.down(); await p.mouse.move(box.x + box.width * .5, box.y + box.height / 2); await p.mouse.move(box.x + box.width * .25, box.y + box.height / 2); await p.mouse.up(); }
  const now = await decay.inputValue();
  ok(now !== was && await knobs.locator(".locked").count() === 1 && await row(0, 0).locator(".s.lock").count() === 1, `${how}the Decay of that step alone, ${was} to ${now}, with a dot on the step`);
  shots && await p.locator(".p0").screenshot({ path: `${shots}/locks${touch ? "-phone" : ""}.png` });
  await p.waitForTimeout(500);
  ok(await knobs.locator(".locked").count() === 1, how + "it stays while the page watches the FM-1");
  await hit(p.locator("#undo"));
  ok(await row(0, 0).locator(".s.lock").count() === 0, how + "one undo takes back the whole turn");
  await hit(p.locator("#redo"));
  ok(await row(0, 0).locator(".s.lock").count() === 1, how + "redo");
  await hit(row(0, 0).locator(".s.on").nth(0));
  await hit(knobs.locator(".off:visible").first());
  ok(await row(0, 0).locator(".s.lock").count() === 0, how + "the cross clears it");
  const empty = row(0, 9).locator(".s:not(.on)").first();
  await hit(empty);
  ok(await p.locator('.p0 [data-f="Plays"]').count() === 0 && await knobs.count() === 1, how + "a silent step has knobs, and no condition");
  await knobs.locator("select, input").first().evaluate((e) => { e.value = 3; e.dispatchEvent(new Event("input")); e.dispatchEvent(new Event("change")); });
  ok(await row(0, 9).locator(".s.lock:not(.on)").count() === 1, how + "a lock without a hit");
  await hit(knobs.getByRole("button", { name: "Clear locks" }));
  await hit(mode);
  await p.waitForTimeout(400);
  ok(await p.evaluate(() => [...document.querySelectorAll(".s")].map((s) => s.className).join()) === before, how + "nothing else in the pattern has changed");
  // a 303: the Locks row
  await hit(row(2, 29).locator(".s").nth(5));
  await p.locator(".p2 .locks label:not(.hits) input").first().evaluate((e) => { e.value = 9; e.dispatchEvent(new Event("input")); e.dispatchEvent(new Event("change")); });
  ok(await row(2, 29).locator(".s.on").count() === 1, how + "a 303's step, on its Locks row");
  if (!touch) {
    // the drawn FM-1: ENV, a step held with Shift, KNOB 1
    await p.locator(".p0 .side button", { hasText: "Locks" }).click();
    await p.locator('.fm1 [aria-label="ENV"]').click(); await p.waitForTimeout(200);
    const n = await p.locator(".s.lock").count();
    await p.getByRole("button", { name: "White key 1", exact: true }).click({ modifiers: ["Shift"] }); await p.waitForTimeout(300);
    await p.locator('[aria-label="KNOB 1 knob"]').press("ArrowUp"); await p.waitForTimeout(500);
    await p.getByRole("button", { name: "White key 1", exact: true }).click(); await p.waitForTimeout(400);
    ok(await p.locator(".s.lock").count() === n + 1, "a lock made on the drawn FM-1 shows in the grid");
  }
  await p.waitForTimeout(1200);
  const all = await p.evaluate(() => [...document.querySelectorAll(".s.lock")].length);
  await p.reload(); await p.waitForFunction(() => document.querySelectorAll(".s.on").length > 10);
  ok(await row(2, 29).locator(".s.on").count() === 1 && await p.locator(".s.lock").count() === all, how + "kept for the next visit");
  ok(await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth), how + "no sideways scroll");
  await c.close();
}
ok(!errors.length, "no errors " + errors.join("; "));
await b.close();
console.log(bad ? `${bad} FAILED` : "all ok");
process.exit(bad ? 1 : 0);
