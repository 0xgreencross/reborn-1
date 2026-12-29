// SPDX-License-Identifier: GPL-3.0-only
// The pattern editor's preview build in Chromium: what is drawn is what the firmware has and plays.
//   node test/editor.mjs PREVIEW_DIR [SCREENSHOT_DIR]
import { readFileSync } from "node:fs";
import { createServer } from "node:http";
import { capture, unpack } from "../src/play/groove.js";
import { createRequire } from "node:module";
const { chromium } = createRequire(import.meta.url)("playwright");
const [dir, shots] = process.argv.slice(2);
// (over http: in a file:// page Chromium can come back from a reload before it has what the page last kept)
const server = createServer((q, r) => { try { const b = readFileSync(dir + new URL(q.url, "http://x").pathname); r.writeHead(200, { "content-type": "text/html" }); r.end(b); } catch { r.writeHead(204); r.end(); } }).listen(0);
const at = `http://localhost:${server.address().port}`;
let bad = 0;
const ok = (c, what) => { console.log((c ? "ok   " : "FAIL ") + what); if (!c) bad++; };
const b = await chromium.launch({ args: ["--autoplay-policy=no-user-gesture-required"] }), c = await b.newContext({ viewport: { width: 1440, height: 900 } });
const before = JSON.stringify(JSON.parse(readFileSync(new URL("groove.json", import.meta.url), "utf8")).saved);     // the pattern from last time
const lastTime = (c) => c.addInitScript((d) => { try { if (!localStorage.getItem("reborn-1-groove-draft")) localStorage.setItem("reborn-1-groove-draft", d); } catch { /* not a page yet */ } }, before);
const wasm = readFileSync(new URL("../dist/reborn-1.wasm", import.meta.url));
const taken = async (p) => { await p.waitForTimeout(900); return capture(wasm, unpack(JSON.parse(await p.evaluate(() => localStorage.getItem("reborn-1-groove-draft"))))); };
await lastTime(c);
const errors = [];
const open = async (f) => { const p = await c.newPage(); p.on("pageerror", (e) => errors.push(e.message)); p.on("console", (m) => m.type() === "error" && errors.push(m.text())); await p.goto(`${at}/${f}`); return p; };

let p = await open("editor.html");
const ready = (p) => p.waitForFunction(() => document.querySelectorAll(".s.on").length > 10);
await ready(p);
const cell = (part, row, i) => p.locator(`.p${part} .row`).nth(row).locator(".s").nth(i);
const on = (part, row) => p.locator(`.p${part} .row`).nth(row).locator(".s").evaluateAll((s) => s.map((k) => +k.classList.contains("on")).join(""));
const line = (part) => p.evaluate((part) => [...document.querySelectorAll(`.p${part} .row:not(.flag)`)].flatMap((r) => [...r.querySelectorAll(".s")].map((k, i) => k.classList.contains("on") && `${i}:${r.firstChild.textContent}${k.classList.contains("tie") ? "~" : ""}`).filter(Boolean)).sort((a, b) => parseInt(a) - parseInt(b)).join(" "), part);
shots && await p.screenshot({ path: shots + "/editor.png", fullPage: true });
ok(await on(0, 0) === "1000100010001000", "opens with the pattern from last time");
await cell(0, 0, 2).click();
ok(await on(0, 0) === "1010100010001000", "a click sets a step");
await cell(1, 7, 0).hover(); await p.mouse.down(); await cell(1, 7, 6).hover(); await p.mouse.up();
ok((await on(1, 7)).startsWith("1111111"), "a drag sets a run of steps");
await p.keyboard.press("Control+z");
ok(!(await on(1, 7)).startsWith("1111111") && await on(0, 0) === "1010100010001000", "undo takes back the drag, not the click");
await p.click("#redo");
ok((await on(1, 7)).startsWith("1111111"), "redo");
await p.locator(".p2 .side button", { hasText: "Clear" }).click();
await cell(2, 12, 0).hover(); await p.mouse.down(); await cell(2, 12, 3).hover(); await p.mouse.up();
ok(/^0:\S+ 1:\S+~ 2:\S+~ 3:\S+~$/.test(await line(2)), "a held bass note: " + await line(2));
await cell(2, 25, 0).click();
ok((await on(2, 25)).startsWith("1"), "an accent");
await cell(2, 12, 0).click();
ok(await line(2) === "", "a note goes with its ties");
await p.locator(".p2 .side button", { hasText: "New line" }).click();
ok((await line(2)).length > 8, "a new line: " + await line(2));
await p.selectOption("#bars", "2");
await p.locator("#which button").nth(1).click();
ok(await on(0, 0) === "1010100010001000", "two bars: the second starts as a copy of the first");
await cell(0, 0, 15).click();
await p.fill("#bpm", "140"); await p.press("#bpm", "Enter");
await p.click("#play");
await p.waitForSelector(".s.now", { state: "attached", timeout: 4000 }).catch(() => 0);     // bar 2 is the one shown: it plays after bar 1
ok(await p.locator(".s.now").count() > 0 && await p.locator("#play").innerText() === "Stop", "it plays, and the playhead shows");
const second = await line(3);
await p.locator(".p3 .side button", { hasText: "Mute" }).click();
await p.waitForTimeout(200);
ok(await p.locator('.p3 .side button[aria-pressed="true"]').count() === 1, "mute");
await p.click("#play");
// the FM-1's own keys write into the same grid: 909, its kick, step 4
await p.getByRole("button", { name: "Black key 1", exact: true }).click(); await p.waitForTimeout(150);
await p.getByRole("button", { name: "White key 4", exact: true }).click(); await p.waitForTimeout(400);
await p.locator("#which button").nth(0).click();
ok((await on(0, 0)) === "1011100010001000", "the FM-1's own keys write into the grid");
shots && await p.screenshot({ path: shots + "/editor2.png" });
// trig conditions
const says = (part, row) => p.locator(`.p${part} .row`).nth(row).locator(".s").evaluateAll((s) => s.map((k) => k.textContent).join(","));
const cond = (part) => p.locator(`.p${part} .side button`, { hasText: "Conditions" });
await cond(0).click();
await cell(0, 0, 1).click();
ok(await p.locator(".p0 .knobs [data-f]").count() === 0 && await on(0, 0) === "1011100010001000", "conditions: an empty step has none, and isn't set");
await cell(0, 0, 4).click();
await p.locator('.p0 [data-f="Plays"]').selectOption({ label: "Chance" });
await p.locator('.p0 [data-f="How often"]').selectOption({ label: "25%" });
await cell(0, 0, 8).hover(); await p.mouse.down(); await cell(0, 0, 15).hover(); await p.mouse.up();
await p.locator('.p0 [data-f="Plays"]').selectOption({ label: "A:B" });
await p.locator('.p0 [data-f="Pass"]').selectOption({ label: "2:4" });
ok(await says(0, 0) === ",,,,25%,,,,2:4,,,,2:4,,,", "a chance on one step, 2:4 on a run: " + await says(0, 0));
await p.keyboard.press("Control+z"); await p.keyboard.press("Control+z");
ok(await says(0, 0) === ",,,,25%,,,,,,,,,,,", "undo takes the run's back");
await p.click("#redo"); await p.click("#redo");
ok(await says(0, 0) === ",,,,25%,,,,2:4,,,,2:4,,,", "redo");
shots && await p.screenshot({ path: shots + "/cond.png" });
// solo and mute: the buttons here, and the FM-1's own, with SAVE held by Shift
const quiet = () => p.evaluate(() => [...document.querySelectorAll(".part:not(.fx)")].map((e) => [...e.querySelectorAll(".row")].map((r) => +r.classList.contains("quiet")).join("")).map((r) => (/^0+$/.test(r) ? "on" : /^1+$/.test(r) ? "off" : r)).join(" "));
const fm = (n) => p.getByRole("button", { name: n, exact: true });
ok(await quiet() === "on on on off", "the 303B is still muted, and dimmed: " + await quiet());
await p.locator(".p3 .side button", { hasText: "Mute" }).click(); await p.waitForTimeout(200);
await p.locator(".p0 .row").nth(1).locator(".solo").click(); await p.waitForTimeout(200);
ok(await quiet() === "101111111110 off off off", "a drum's solo: " + await quiet());
await p.locator(".p2 .side button", { hasText: "Solo" }).click(); await p.waitForTimeout(200);
ok(await quiet() === "101111111110 off on off", "solos add up");
shots && await p.screenshot({ path: shots + "/solo.png" });
await fm("SAVE").click({ modifiers: ["Shift"] }); await p.waitForTimeout(200);
await fm("SEL").click(); await p.waitForTimeout(200);
await fm("SAVE").click(); await p.waitForTimeout(300);
ok(await quiet() === "on on on on", "SAVE held + SEL ends them");
const screen = () => p.evaluate(() => document.querySelector("#fm1 canvas").toDataURL());
await fm("HOME").click(); await p.waitForTimeout(300); await fm("Black key 7").click(); await p.waitForTimeout(400);
ok(await quiet() === "off off off on", "LIVE's black key 7 solos the 303B");
shots && await p.locator("#fm1").screenshot({ path: shots + "/solo-key.png" });
await fm("Black key 7").click(); await p.waitForTimeout(2500);
const plain = await screen();
await fm("SEL").click(); await p.waitForTimeout(500);
ok(await screen() !== plain, "SEL on its own opens MUTES");
await fm("HOME").click(); await p.waitForTimeout(300); await fm("SEQ").click(); await p.waitForTimeout(300);
await p.locator(".p0 .row").nth(0).locator(".mute").click(); await p.waitForTimeout(200);
ok(await quiet() === "100000000000 on on on", "a drum's mute");
await p.locator(".p0 .row").nth(0).locator(".mute").click(); await p.waitForTimeout(200);
await cond(2).click();
const first = parseInt(await line(2));
await cell(2, 28, first).click();
await p.locator('.p2 [data-f="Plays"]').selectOption({ label: "Not first" });
ok((await says(2, 28)).split(",")[first] === "\u22601ST", "a bass step's condition, in its own row");
shots && await p.locator(".p2").screenshot({ path: shots + "/cond303.png" });
await cond(2).click();
await cell(0, 0, 4).click(); await cell(0, 0, 4).click();
ok(await says(0, 0) === ",,,,,,,,2:4,,,,2:4,,,", "a step taken away takes its condition with it");
// with one mouse on the FM-1: SEQ, a step held with Shift, PRESETS turned
const fkey = (n) => p.getByRole("button", { name: n, exact: true });
await fkey("White key 1").click({ modifiers: ["Shift"] });
await p.waitForTimeout(300);
const knob = await p.locator('[aria-label="PRESETS knob"]').boundingBox();
await p.mouse.move(knob.x + 20, knob.y + 20); await p.mouse.down(); await p.mouse.move(knob.x + 20, knob.y + 12); await p.mouse.up();
await p.waitForTimeout(500);
shots && await p.locator("#fm1").screenshot({ path: shots + "/hold.png" });
await fkey("White key 1").click();
await p.waitForTimeout(400);
ok((await says(0, 0)).startsWith("50%,") && (await on(0, 0))[0] === "1", "the FM-1: a step held with Shift-click, PRESETS sets its condition: " + await says(0, 0));
await p.waitForTimeout(900);
await p.reload(); await ready(p);
ok(await p.locator("#bpm").inputValue() === "140" && await p.locator("#which button").count() === 2, "a reload brings the draft back");
ok(await says(0, 0) === "50%,,,,,,,,2:4,,,,2:4,,,", "with its conditions");
ok(await p.locator("#use").count() === 0 && !/on the site(?! )/i.test(await p.locator(".bar").innerText()), "nothing here changes the website");
const g = await taken(p);
ok(g.bpm === 140 && Math.abs(g.loop - 960 / 140) < .01 && Object.keys(g.peaks).length === 6, "what the browser keeps can be built into the site");

// a length for each part, in an editor of its own
{
  const own = await b.newContext({ viewport: { width: 1440, height: 900 } });
  await lastTime(own);
  const t = await own.newPage();
  t.on("pageerror", (e) => errors.push(e.message));
  await t.goto(`${at}/editor.html`); await ready(t);
  const count = (p) => t.locator(`.p${p} .side .count input`), less = (p) => t.locator(`.p${p} .count button`).nth(0), more = (p) => t.locator(`.p${p} .count button`).nth(1);
  const s = (p, r, i) => t.locator(`.p${p} .row`).nth(r).locator(".s").nth(i), past = (p) => t.locator(`.p${p} .row`).nth(0).locator(".s.past").count();
  const before = await t.locator(".p2 .s").evaluateAll((k) => k.map((v) => +v.classList.contains("on")).join(""));
  ok(await count(2).inputValue() === "16" && await t.inputValue("#bars") === "1", "lengths: every part starts with 16 steps");
  await less(2).click();
  ok(await count(2).inputValue() === "15" && await past(2) === 1 && await past(0) === 0 && await t.inputValue("#bars") === "0", "one step less for the 303A alone");
  await s(2, 3, 15).click();
  await more(2).click();
  ok(await t.locator(".p2 .s").evaluateAll((k) => k.map((v) => +v.classList.contains("on")).join("")) === before, "a step past the end can't be drawn on, and comes back as it was");
  await t.keyboard.press("Control+z");
  ok(await count(2).inputValue() === "15", "undo");
  await count(1).fill("20"); await count(1).press("Enter");
  ok(await t.locator("#which button").count() === 2, "20 steps: a second bar to edit");
  await t.locator("#which button").nth(1).click();
  ok(await past(1) === 12 && await past(0) === 16, "of which only the first four play, on that part alone");
  await count(1).fill("99"); await count(1).press("Enter");
  ok(await count(1).inputValue() === "64", "64 at most");
  await count(1).fill("16"); await count(1).press("Enter"); await count(1).evaluate((e) => e.blur());
  await t.click("#play");
  // the 303A comes round a step sooner each bar: the two playheads part
  const heads = () => t.evaluate(() => [0, 2].map((p) => [...document.querySelectorAll(`.p${p} .row`)][0].querySelectorAll(".s")).map((r) => [...r].findIndex((k) => k.classList.contains("now"))));
  await t.waitForTimeout(4600);
  const apart = new Set();
  for (let i = 0; i < 30; i++) { const [x, y] = await heads(); if (x >= 0 && y >= 0) apart.add((y - x + 15) % 15); await t.waitForTimeout(40); }
  ok(apart.size && ![...apart].every((v) => v === 0), "playing, the 303A runs ahead of the 909: " + [...apart]);
  shots && await t.screenshot({ path: shots + "/len.png" });
  await t.selectOption("#bars", "1");
  ok(await count(2).inputValue() === "16" && await t.locator(".p2 .s").evaluateAll((k) => k.map((v) => +v.classList.contains("on")).join("")) === before, "1 bar for all brings the 16th step back untouched");
  await less(2).click();
  await t.waitForTimeout(900);
  await t.reload(); await ready(t);
  ok(await count(2).inputValue() === "15", "a reload keeps it");
  const g = await taken(t);
  ok(g.bars === 15 && Math.abs(g.loop - 15 * 240 / g.bpm) < .01, "it takes 15 bars to repeat: " + g.loop.toFixed(1) + " s");
}

// a phone (more in touch.mjs): the sound starts again after something else took it
const phone = await b.newContext({ viewport: { width: 390, height: 844 }, hasTouch: true, isMobile: true });
await phone.addInitScript(() => {
  Object.defineProperty(navigator, "audioSession", { value: { type: "auto" } });
  const A = AudioContext;
  window.AudioContext = class extends A { constructor(o) { super(o); window.ac = this; window.typeThen = navigator.audioSession.type; } };
});
for (const f of ["editor.html", "index.html"]) {
  const t = await phone.newPage(), text = () => t.locator("body").innerText(), state = () => t.evaluate(() => ac.state);
  t.on("pageerror", (e) => errors.push(e.message));
  await t.goto(`${at}/${f}`);
  await t.waitForTimeout(3000);
  if (f[0] === "i") ok(!/Shift-click/.test(await text()) && await t.locator(".play-large, dialog").count() === 0 && await t.locator("#fm1 .hit").count() > 30, f + ": the FM-1 is the physical one on a phone too");
  await t.locator(f[0] === "e" ? "#play" : 'button[data-scene="all"]').first().tap();
  await t.waitForTimeout(800);
  ok(await t.evaluate(() => typeThen) === "playback" && await state() === "running", f + ": plays as media");
  await t.evaluate(() => ac.suspend()); await t.waitForTimeout(500);
  ok(await state() === "running", f + ": the sound comes back when it was taken away");
  if (f[0] === "i") {
    await t.locator('button[data-scene="all"]').first().tap(); await t.waitForTimeout(500);
    ok(await state() === "suspended", f + ": Stop stays stopped");
    continue;
  }
}

const q = await open("index.html");
await q.waitForTimeout(4500);
shots && await q.screenshot({ path: shots + "/withmine.png" });
for (const s of ["909", "808", "303", "all"]) {
  await q.locator(`button[data-scene="${s}"]`).first().click();
  await q.waitForTimeout(700);
  shots && await q.screenshot({ path: `${shots}/scene_${s}.png` });
}
await q.locator(".daw").scrollIntoViewIfNeeded();
shots && await q.screenshot({ path: shots + "/daw.png" });
ok(!errors.length, "no errors " + errors.join(" | "));
await b.close();
server.close();
console.log(bad ? `${bad} FAILED` : "all ok");
process.exit(bad ? 1 : 0);
