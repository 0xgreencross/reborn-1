// SPDX-License-Identifier: GPL-3.0-only
// A velocity for every step in the pattern editor:  node test/velocity.mjs PREVIEW_DIR [SCREENSHOT_DIR]
import { createRequire } from "node:module";
import { readFileSync } from "node:fs";
import { FM1 } from "../src/fm1.js";
import { rack, save } from "../src/play/groove.js";
const { chromium } = createRequire(import.meta.url)("playwright");
const [dir, shots] = process.argv.slice(2);
let bad = 0;
const ok = (c, what) => { console.log((c ? "ok   " : "FAIL ") + what); if (!c) bad++; };

// what the firmware plays: each part's one step, soft, plain and hard, on its own channel; and that it's saved
const wasm = readFileSync(new URL("../../open/build/emu/x0x.wasm", import.meta.url));
for (const [name, p, args, ch] of [["909", 0, [0, 1], 6], ["808", 1, [0, 1], 4], ["303", 2, [36, 1], 2]]) {
  const peak = [];
  let fm;
  for (const vel of [30, 0, 127]) {
    fm = await FM1.load(wasm); fm.boot({}); fm.run(200);
    rack(fm, 48, p, 0, ...args); rack(fm, 66, p, 0, 0, vel);
    fm.x.web_peaks_clear(); fm.script(["tap PLAY"]); fm.run(1000);
    const pk = new Float32Array(fm.x.memory.buffer, fm.x.web_peaks(), 24);
    peak.push(Math.max(pk[ch * 2 + 1], -pk[ch * 2]));
  }
  ok(peak[0] > 0 && peak[0] < peak[1] * .6 && peak[1] < peak[2], `${name}: 30, 88 and 127 get louder (${peak.map((v) => v.toFixed(3)).join(", ")})`);
  const again = await FM1.load(wasm); again.boot(save(fm)); again.run(200);
  ok(rack(again, 65, p, 0, 0).find((f) => f[0] === 65)[6] === 127, `${name}: saved with the project`);
}

const b = await chromium.launch(), errors = [];
const open = async (o) => { const c = await b.newContext(o), p = await c.newPage(); p.on("pageerror", (e) => errors.push(e.message)); await p.goto(`file://${dir}/editor.html`); await p.waitForFunction(() => document.querySelectorAll(".s.on").length > 10); return p; };
const turn = (l, n) => l.evaluate((e, to) => { e.value = to; e.dispatchEvent(new Event("input", { bubbles: true })); e.dispatchEvent(new Event("change", { bubbles: true })); }, n);
{
  const p = await open({ viewport: { width: 1440, height: 900 } }), row = (part, r) => p.locator(`.p${part} .row`).nth(r), knob = (part) => p.locator(`.p${part} [data-vel]`), mode = (part) => p.locator(`.p${part} .side button`, { hasText: "Velocity" });
  ok(await p.locator(".s.soft, .s.hard").count() === 0, "a pattern from before has plain steps only");
  await mode(0).click();
  await row(0, 0).locator(".s.on").nth(0).click();
  ok(await knob(0).inputValue() === "88", "a chosen step has a Velocity, 88 to begin with");
  await turn(knob(0), 30);
  ok(await row(0, 0).locator(".s.soft").count() === 1, "softer: filled part of the way");
  await row(0, 0).locator(".s.on").nth(1).click(); await turn(knob(0), 120);
  ok(await row(0, 0).locator(".s.hard").count() === 1 && await row(0, 0).locator(".s.soft").count() === 1, "louder on another one, by itself");
  await p.waitForTimeout(500);
  ok(await row(0, 0).locator(".s.hard").count() === 1, "it stays while the page watches the FM-1");
  shots && await p.locator(".p0").screenshot({ path: `${shots}/velocity-909.png` });
  await p.click("#undo");
  ok(await row(0, 0).locator(".s.hard").count() === 0 && await row(0, 0).locator(".s.soft").count() === 1, "one undo takes back one turn");
  await p.click("#redo");
  ok(await row(0, 0).locator(".s.hard").count() === 1, "redo");
  await row(0, 0).locator(".s.on").nth(1).click();
  await p.locator(".p0 .hits .off").click();
  ok(await row(0, 0).locator(".s.hard").count() === 0, "the cross puts it back");
  await mode(0).click();
  // straight on the grid, with Alt held
  const s = await row(0, 0).locator(".s.on").nth(1).boundingBox(), n = await row(0, 0).locator(".s.on").count();
  await p.keyboard.down("Alt"); await p.mouse.move(s.x + 5, s.y + 10); await p.mouse.down(); await p.mouse.move(s.x + 5, s.y + 60, { steps: 4 }); await p.mouse.up(); await p.keyboard.up("Alt");
  ok(await p.locator("#told").innerText() === "Velocity 38" && await row(0, 0).locator(".s.soft").count() === 2 && await row(0, 0).locator(".s.on").count() === n, "Alt and a drag on the step itself: " + await p.locator("#told").innerText());
  // a 303 has a row for it
  const vel = p.locator(".p2 .row.vel .s.on");
  ok(await vel.count() > 0 && await vel.first().innerText() === "88", "a 303 shows each note's velocity in a row");
  await vel.first().click(); await turn(knob(2), 40);
  ok(await vel.first().innerText() === "40" && await p.locator(".p2 .row:not(.flag) .s.soft").count() >= 1, "and it's set there");
  shots && await p.locator(".p2").screenshot({ path: `${shots}/velocity-303.png` });
  // taking a step off takes its velocity along
  await mode(1).click();
  const hit = await p.locator(".p1 .row .s.on").first().elementHandle();
  await hit.click(); await turn(knob(1), 50);
  ok(await p.locator(".p1 .s.soft").count() === 1, "the 808 too");
  await mode(1).click();
  await hit.click(); await p.waitForTimeout(100); await hit.click();
  ok(await p.locator(".p1 .s.on").count() > 0 && await p.locator(".p1 .s.soft").count() === 0, "a step taken off and put back is plain");
  // kept for the next visit
  await p.waitForTimeout(1200); await p.reload(); await p.waitForFunction(() => document.querySelectorAll(".s.on").length > 10);
  ok(await row(0, 0).locator(".s.soft").count() === 2 && await vel.first().innerText() === "40", "it's there after a reload");
  if (process.env.RATE) await (await p.context().newCDPSession(p)).send("Emulation.setCPUThrottlingRate", { rate: +process.env.RATE });   // RATE=15: a slow page
  // on the drawn FM-1: SEQ, a step held with Shift, KNOB 1
  const fm = (name) => p.getByRole("button", { name, exact: true }), seq = p.locator(".p0 .row").nth(0).locator(".s.on").nth(2), at = +await seq.getAttribute("data-i") + 1;
  await fm("SEQ").click(); await p.waitForTimeout(300);
  await fm("White key " + at).click({ modifiers: ["Shift"] }); await p.waitForTimeout(500);
  for (let i = 0; i < 6; i++) { await p.locator('[aria-label="KNOB 1 knob"]').press("ArrowDown"); await p.waitForTimeout(40); }
  await fm("White key " + at).click(); await p.waitForTimeout(500);
  ok(/\bsoft\b/.test(await seq.getAttribute("class")), "a held step and KNOB 1 on the drawn FM-1 show here");
  await p.click("#undo");
  ok(!/\bsoft\b/.test(await seq.getAttribute("class")), "and one undo takes that turn back");
  await p.close();
}
{
  const p = await open({ viewport: { width: 390, height: 844 }, hasTouch: true, isMobile: true });
  const on = p.locator(".p0 .step.on").first(), i = await on.getAttribute("data-i"), it = p.locator(`.p0 .step[data-i="${i}"]`);
  await p.locator(".p0 button", { hasText: "Edit steps" }).tap(); await it.tap();
  await turn(p.locator(".p0 [data-vel]"), 30);
  ok(/\bsoft\b/.test(await it.getAttribute("class")), "fingers: Edit steps has the same fader, and the big step shows it");
  const box = await p.locator(".p0 .hits").boundingBox();
  ok(box.height >= 40 && box.width >= 120, `fingers: the fader is ${Math.round(box.width)} x ${Math.round(box.height)}`);
  shots && await p.screenshot({ path: `${shots}/velocity-phone.png` });
}
ok(!errors.length, "no errors" + (errors.length ? ": " + errors[0] : ""));
await b.close();
process.exit(bad ? 1 : 0);
