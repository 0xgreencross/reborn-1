// SPDX-License-Identifier: GPL-3.0-only
// The layouts for fingers, with simulated touch: the pattern editor's screens, the FM-1's panel, and that nothing to tap is
// too small.   node test/touch.mjs PREVIEW_DIR [SCREENSHOT_DIR]
import { createRequire } from "node:module";
const { chromium } = createRequire(import.meta.url)("playwright");
const [dir, shots] = process.argv.slice(2);
let bad = 0;
const ok = (c, what) => { console.log((c ? "ok   " : "FAIL ") + what); if (!c) bad++; };
const b = await chromium.launch({ args: ["--autoplay-policy=no-user-gesture-required"] }), errors = [];
const context = (width, height) => b.newContext({ viewport: { width, height }, hasTouch: true, isMobile: true });
const show = (p, v) => p.locator(".v-" + v).tap(), pick = (p, n) => p.locator(".picks button").nth(n).tap();
async function open(c, f = "editor.html") {
  const p = await c.newPage();
  p.on("pageerror", (e) => errors.push(e.message));
  await p.goto(`file://${dir}/${f}`);
  if (f === "editor.html") await p.waitForFunction(() => document.querySelectorAll(".s.on").length > 3 && /\d BPM/.test(document.getElementById("bpmnow").textContent));
  else await p.waitForTimeout(3500);
  return p;
}
async function finger(p) {                                // moves by hand: one or two fingers at a time
  const cdp = await p.context().newCDPSession(p), at = {};
  const send = (type) => cdp.send("Input.dispatchTouchEvent", { type, touchPoints: Object.values(at) });
  return {
    mid: async (l) => { await l.scrollIntoViewIfNeeded(); const r = await l.boundingBox(); return [r.x + r.width / 2, r.y + r.height / 2]; },
    async down(id, [x, y]) { at[id] = { x, y, id }; await send("touchStart"); },
    async move(id, dx, dy, n = 6) { for (let i = 0; i < n; i++) { at[id].x += dx / n; at[id].y += dy / n; await send("touchMove"); await p.waitForTimeout(12); } },
    async up(id) { await p.waitForTimeout(80); await send("touchMove"); const gone = at[id]; delete at[id]; await cdp.send("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: Object.keys(at).length ? [gone] : [] }); await p.waitForTimeout(80); },   // at rest: no fling
  };
}

// ------------------------------------------------------------ how large everything is
async function sizes(name, w, h, least = 39.5) {
  const c = await context(w, h), p = await open(c);
  const small = []; let tabs;
  const look = async (where) => {
    small.push(...(await p.evaluate((least) => {
      const out = [];
      for (const e of document.querySelectorAll("button, .hit, .fader, .pickone, select, .touch .row, summary")) {
        const r = e.getBoundingClientRect(), st = getComputedStyle(e);
        if (!r.width || st.visibility === "hidden" || e.closest("dialog:not([open])") || e.closest(".row") !== null && !e.matches(".row") || e.matches(".pickone select, label select, .off")) continue;
        if (e.matches(".row") && document.body.dataset.all) continue;
        if (r.height < 43.5 || r.width < least) out.push(`${e.getAttribute("aria-label") || e.textContent || e.className} ${r.width.toFixed(0)}x${r.height.toFixed(0)}`);
      }
      return out;
    }, least)).map((t) => where + ": " + t));
    if (await p.evaluate(() => document.documentElement.scrollWidth > innerWidth || document.querySelector(".stage").scrollWidth > document.querySelector(".stage").clientWidth)) small.push(where + " scrolls sideways");
    const bar = await p.evaluate(() => { const r = document.querySelector(".views").getBoundingClientRect(); return `${r.top | 0} ${r.height | 0}`; });
    if ((tabs ??= bar) !== bar) small.push(where + " moves the tabs");
    shots && await p.screenshot({ path: `${shots}/${name}-${where}.png` });
  };
  for (const [i, m] of ["909", "808", "303A", "303B"].entries()) {
    await show(p, "steps"); await pick(p, i); await look("steps-" + m);
    if (await p.locator(".v-sound").isVisible()) { await show(p, "sound"); await look("sound-" + m); }
  }
  for (const v of ["mix", "perform", "fm1"]) { await show(p, v); await look(v); }
  ok(!small.length, `${name} (${w} x ${h}): every control is at least ${Math.round(least)} x 44` + (small.length ? "\n       " + small.join("\n       ") : ""));
  await show(p, "steps"); await pick(p, 0);
  const s = await p.evaluate(() => { const r = [...document.querySelectorAll(document.body.dataset.all ? ".p0 .s" : ".p0 .step")][0].getBoundingClientRect(); return [r.width, r.height].map(Math.round); });
  console.log(`     a step is ${s.join(" x ")}`);
  await c.close();
}

// ------------------------------------------------------------ a phone, played
async function phone() {
  const c = await context(402, 740), p = await open(c), f = await finger(p), text = (q) => p.locator(q).innerText();
  const step = (part, i) => p.locator(`.p${part} .step`).nth(i), pad = (part, i) => p.locator(`.p${part} .row`).nth(i);
  const on = (part) => p.locator(`.p${part} .step`).evaluateAll((s) => s.map((k) => +k.classList.contains("on")).join(""));
  const lane = (part, i) => pad(part, i).locator(".s").evaluateAll((s) => s.map((k) => +k.classList.contains("on")).join(""));
  const val = (k) => p.locator(`.part [data-k="${k}"]`).first().inputValue();

  await pad(0, 9).tap();
  ok(await text(".p0 .which2") === "Crash" && await on(0) === "0".repeat(16), "a pad chooses its drum");
  await step(0, 2).tap(); await step(0, 5).tap();
  ok(await on(0) === "0010010000000000" && await lane(0, 9) === await on(0), "a tap sets a step, and the pad shows it");
  await f.down(1, await f.mid(step(0, 8))); await f.move(1, 290, 0, 12); await f.up(1);
  ok(await on(0) === "0010010011110000", "a finger drawn along a row sets the row");
  await p.tap("#undo");
  ok(await on(0) === "0010010000000000", "one undo takes it back");
  // held still: this step's own settings, and nothing else changes
  await f.down(1, await f.mid(step(0, 2))); await p.waitForTimeout(650); await f.up(1);
  ok(await on(0) === "0010010000000000" && await p.locator(".p0 .step.pick").count() === 1 && await p.locator('.p0 [data-f="Plays"]').isVisible(), "a long press opens a step's settings and leaves the step as it was");
  await p.locator('.p0 [data-f="Plays"]').selectOption({ label: "Chance" });
  ok(await step(0, 2).locator("b").innerText() === "50%", "a condition shows on the step");
  const lock = p.locator(".p0 .locks .fader:not(.hits)").first();
  await f.down(1, await f.mid(lock)); await f.move(1, 60, 0); await f.up(1);
  ok(await p.locator(".p0 .step.lock").count() === 1 && await p.locator(".p0 .locks .locked").count() === 1, "a knob for that step alone");
  shots && await p.screenshot({ path: shots + "/phone-edit.png" });
  await p.tap("#undo");
  ok(await p.locator(".p0 .step.lock").count() === 0, "one undo for the whole drag");
  await step(0, 5).tap();
  ok(await on(0) === "0010010000000000" && await step(0, 5).evaluate((e) => e.classList.contains("pick")), "while editing, a tap chooses");
  await p.locator(".p0 .tools .key", { hasText: "Done" }).tap();

  // back from a step's settings by the Steps tab: the steps are steps again, for a drum and for a 303, and after a lost release
  for (const lost of [false, true]) {
    if (lost) await p.evaluate(() => { for (const t of ["pointerup", "lostpointercapture"]) addEventListener(t, (e) => e.stopImmediatePropagation(), { capture: true, once: true }); });
    await f.down(1, await f.mid(step(0, 2))); await p.waitForTimeout(650); await f.up(1);
    await show(p, "steps"); await step(0, 7).tap();
    ok(await on(0) === "0010010100000000" && await p.locator(".step.pick").count() === 0, "after a long press, the Steps tab brings the steps back" + (lost ? ", also when the release got lost" : ""));
    await step(0, 7).tap();
  }
  await pick(p, 2);
  await f.down(1, await f.mid(step(2, 2))); await p.waitForTimeout(650); await f.up(1);
  await show(p, "steps"); await step(2, 6).tap();
  ok(await p.locator(".p2 .step.cur").getAttribute("data-i") === "6" && await p.locator(".p2 .kb").isVisible(), "the same on a 303");
  await pick(p, 0);

  // sound: a touch or a scroll changes nothing, a drag does, and far from the bar it goes slower
  await pad(0, 0).tap(); await show(p, "sound");
  const bar = p.locator(".p0 .knobs .fader").first(), k = await bar.locator("input").getAttribute("data-k"), was = +await val(k);
  await bar.tap();
  await f.down(1, await f.mid(p.locator(".p0 .knobs .fader").nth(3))); await f.move(1, 0, -160); await f.up(1); await p.waitForTimeout(300);
  ok(+await val(k) === was && await p.evaluate(() => document.querySelector(".stage").scrollTop > 60), "a tap or a scroll over the sound changes nothing");
  await p.evaluate(() => { document.querySelector(".stage").scrollTop = 0; });
  await f.down(1, await f.mid(bar)); await f.move(1, 40, 0); await p.waitForTimeout(60); const near = +await val(k); await f.move(1, 0, 120); await f.move(1, 40, 0); await p.waitForTimeout(60); const far = +await val(k); await f.up(1);
  ok(near - was > 15 && far - near > 1 && far - near < 10, `a drag turns it (${was} to ${near}), and further away it's finer (to ${far})`);
  await p.waitForTimeout(300);
  ok(+await val(k) === far, "the firmware has it");

  // the mixer's faders are the same knobs as on the sound screen
  await show(p, "mix");
  const up = p.locator(".strip.p2 .fader");
  const l0 = +await up.locator("input").inputValue();
  await f.down(1, await f.mid(up)); await f.move(1, 0, 80); await f.up(1); await p.waitForTimeout(300);
  const l1 = +await up.locator("input").inputValue();
  ok(l1 < l0 - 15 && +await p.locator('.p2 .knobs [data-k="5.2.0"]').inputValue() === l1, `mixer: 303A's level, ${l0} to ${l1}, on its sound screen too`);
  await p.locator(".seg .key", { hasText: "Delay" }).tap();
  await f.down(1, await f.mid(up)); await f.move(1, 0, 400); await f.up(1); await p.waitForTimeout(300);
  ok(await up.locator("output").innerText() === "none" && await p.locator('.p2 .knobs [data-k="5.2.2"]').inputValue() === "0", "the same fader for its delay: none");
  await p.locator(".strip.p1 .mute").tap(); await p.waitForTimeout(200);
  ok(await p.locator(".strip.p1 .mute").getAttribute("aria-pressed") === "true" && await p.locator(".strip.p1.off").count() === 1, "mute");
  await p.locator(".strip.p1 .mute").tap();
  ok(await p.locator('.fx [data-k="4.0.9"]').count() === 1, "the effects are below");

  // a 303: a step, then its note
  await show(p, "steps"); await pick(p, 2);
  const note = (i) => step(2, i).locator("b").innerText(), key = (n) => p.locator(".p2 .kb1").first().getByRole("button", { name: n, exact: true }), flag = (n) => p.locator(".p2 .flags .key", { hasText: n });
  await step(2, 3).tap();
  await key("G").tap();
  ok(/^G\d$/.test(await note(3)), "303: a key gives the chosen step its note: " + await note(3));
  await flag("Accent").tap(); await flag("Slide").tap();
  ok(await step(2, 3).evaluate((e) => e.classList.contains("acc")) && await step(2, 3).locator("em").innerText() === "slide", "accent and slide");
  await step(2, 4).tap(); await flag("Hold").tap();
  ok(await note(4) === await note(3) && await step(2, 4).evaluate((e) => e.classList.contains("tie")), "Hold carries the note on");
  await flag("Silent").tap();
  ok(await note(4) === "" , "Silent");
  const g = await note(3);
  await p.locator('.p2 [aria-label="Higher keys"]').tap(); await step(2, 5).tap();
  await p.locator(".p2 .oct .key", { hasText: "next step" }).tap();
  for (const n of ["C", "D#", "F"]) await key(n).tap();
  ok([await note(5), await note(6), await note(7)].map((t) => t.replace(/\d/, "")).join() === "C,D#,F" && await step(2, 8).evaluate((e) => e.classList.contains("cur")), "Go to next step: three keys, three steps");
  ok(await note(3) === g, "and the rest stays");
  await f.down(1, await f.mid(step(2, 3))); await p.waitForTimeout(650); await f.up(1);
  await p.locator('.p2 [data-f="Plays"]').selectOption({ label: "Not first" });
  ok(/1ST/.test(await step(2, 3).locator("em").innerText()), "a 303 step's condition");
  await p.locator(".p2 .tools .key", { hasText: "Done" }).tap();

  await pick(p, 1);
  const before = await on(1);
  await step(1, 0).tap();
  ok(await on(1) !== before, "the 808's steps");

  // tempo and length
  await p.tap("#bpmnow"); await p.locator('.sheet [aria-label="Faster"]').tap(); await p.waitForTimeout(200);
  const bpm = await text("#bpmnow");
  await p.selectOption("#bars", "4");
  shots && await p.screenshot({ path: shots + "/phone-tempo.png" });
  await p.locator(".sheet[open] .key", { hasText: "Done" }).tap();
  ok(bpm === "134 BPM", "tempo: " + bpm);
  await pick(p, 0);
  ok(await p.locator("#which button").count() === 4 && await p.locator("#which button").first().isVisible(), "four bars to choose from");

  // playing, with an effect held
  await show(p, "perform");
  const beat = p.locator(".live .pad").first();
  await f.down(1, await f.mid(beat)); await p.waitForTimeout(500);
  ok(await text("#play") === "Stop" && await beat.evaluate((e) => e.classList.contains("on")), "a pad starts the groove, and stays on while it's held");
  await f.up(1); await p.waitForTimeout(200);
  ok(!await beat.evaluate((e) => e.classList.contains("on")), "and off after");
  await p.locator(".live .key", { hasText: "Keep" }).tap(); await beat.tap(); await p.waitForTimeout(200);
  ok(await beat.evaluate((e) => e.classList.contains("on")), "Keep pads on");
  await p.locator(".live .key", { hasText: "Keep" }).tap();
  ok(!await beat.evaluate((e) => e.classList.contains("on")), "and all off again");
  await show(p, "steps");
  await p.waitForFunction(() => document.querySelector("#which .playing"));
  ok(true, "the bar that plays is marked");

  const all = () => p.evaluate(() => JSON.stringify(Object.entries(localStorage)));
  await p.waitForTimeout(1000); const kept = await on(0);
  await p.reload(); await p.waitForFunction(() => document.querySelectorAll(".s.on").length > 3);
  ok((await all()).includes("reborn-1-groove-draft") && await text("#bpmnow") === "134 BPM" && await on(0) === kept, "a reload brings it all back");
  await c.close();
}
async function panel() {
  const c = await context(402, 740), p = await open(c), f = await finger(p), text = (q) => p.locator(q).innerText(), pad = (part, i) => p.locator(`.p${part} .row`).nth(i);
  const lane = (part, i) => pad(part, i).locator(".s").evaluateAll((s) => s.map((k) => +k.classList.contains("on")).join(""));
  // the FM-1: two fingers, and one finger with Hold
  await show(p, "fm1");
  const fm = (n) => p.locator(`#fm1 [aria-label="${n}"]`), dial = await f.mid(fm("PRESETS knob"));
  await fm("Black key 1").tap(); await p.waitForTimeout(200);
  const kick = (await lane(0, 0)).indexOf("1"), cond = () => pad(0, 0).locator(".s").nth(kick).textContent();
  await f.down(1, await f.mid(fm(`White key ${kick + 1}`))); await p.waitForTimeout(300);
  await f.down(2, dial); await f.move(2, 28, 0); await p.waitForTimeout(300); await f.up(2); await f.up(1); await p.waitForTimeout(500);
  await show(p, "steps"); await pad(0, 0).tap();
  const two = await cond();
  ok(!!two, "FM-1: a step held with one finger, PRESETS turned with another: " + two);
  await show(p, "fm1");
  await p.tap(".dk-hold"); await fm(`White key ${kick + 1}`).tap(); await p.waitForTimeout(300);
  await f.down(1, dial); await f.move(1, 60, 0); await f.up(1); await p.waitForTimeout(300);
  ok(await text(".dk-hold") === "Let go", "Hold: it stays down");
  await p.tap(".dk-hold"); await p.waitForTimeout(500);
  await show(p, "steps");
  ok(!!await cond() && await cond() !== two, "and one finger does the same: " + await cond());

  await c.close();
}
async function tablet() {
  const c = await context(1180, 740), p = await open(c), f = await finger(p), row = p.locator(".p0 .row").nth(9), on = () => row.locator(".s").evaluateAll((s) => s.map((k) => +k.classList.contains("on")).join(""));
  await f.down(1, await f.mid(row.locator(".s").nth(2))); await f.move(1, 130, 0, 9); await f.up(1);
  ok(/^00111+0/.test(await on()), "tablet: every drum at once, and a finger draws along a row: " + await on());
  await row.locator(".name").tap();
  ok(await p.locator(".p0 .knobs b").first().innerText() === "Crash sound" && await p.locator(".p0 .knobs .fader").first().isVisible(), "its sound is beside it");
  await p.locator(".p0 .every").tap();
  ok(await p.locator(".p0 .step").first().isVisible() && await p.locator(".p0 .step.on").count() === (await on()).replaceAll("0", "").length, "One drum: the same steps, larger");
  await p.setViewportSize({ width: 820, height: 1100 }); await p.waitForTimeout(200);
  ok(await p.locator(".p0 .knobs .fader").first().isVisible() && await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth), "turned upright, the sound is below");
  await c.close();
}
async function pages() {
  for (const [w, h] of [[402, 740], [820, 1100], [1180, 740]]) {   // the front page: the FM-1 as it looks, and a tap opens one for fingers
    const c = await context(w, h), p = await open(c, "index.html"), f = await finger(p), sheet = p.locator(".fm1sheet");
    ok(await p.locator("#fm1:not(.deck) .hit").count() > 40 && !await sheet.isVisible(), `the front page at ${w}: the FM-1 as it looks`);
    shots && await p.screenshot({ path: `${shots}/home-${w}.png` });
    await f.down(1, await f.mid(p.locator("#fm1"))); await f.move(1, 0, -150); await f.up(1); await p.waitForTimeout(300);
    ok(await p.evaluate(() => scrollY > 60) && !await sheet.isVisible(), "and the page scrolls under a finger that starts on it"); await p.evaluate(() => scrollTo(0, 0));
    await p.locator(".play-large").tap();
    const r = await p.locator(".fm1sheet .hit").evaluateAll((e) => e.map((x) => x.getBoundingClientRect()).reduce((m, q) => [Math.min(m[0], q.width), Math.min(m[1], q.height)], [999, 999]));
    ok(r[0] >= 39.5 && r[1] >= 43.5, `a tap opens one for fingers: its smallest control is ${r.map(Math.round).join(" x ")}`);
    shots && await p.screenshot({ path: `${shots}/home-${w}-play.png` });
    await p.waitForTimeout(1500); await p.locator('.fm1sheet [aria-label="SEQ"]').tap(); await p.waitForTimeout(700);
    ok(!await p.locator("#dock").evaluate((e) => e.hidden) && await p.locator('.fm1sheet [aria-label="SEQ"]').evaluate((e) => e.classList.contains("on")), "and it plays");
    await p.locator(".fm1sheet .key", { hasText: "Back" }).tap();
    await p.tap("#stop");
    await p.locator('[data-scene="all"]').tap(); await p.waitForTimeout(500);
    ok(await sheet.isVisible() && !await p.locator("#dock").evaluate((e) => e.hidden), "Play it here opens it too, with the groove playing");
    await c.close();
  }
  const c = await context(402, 740), p = await open(c, "manual.html");
  await p.locator(".play-large").tap();
  await p.locator('.fm1sheet [aria-label="SEQ"]').tap(); await p.waitForTimeout(1200);
  ok(await p.locator('.fm1sheet [aria-label="SEQ"]').evaluate((e) => e.classList.contains("on")), "the manual: a large FM-1 to play");
  await p.locator(".fm1sheet .key", { hasText: "Back" }).tap();
  await p.locator(".show").first().tap(); await p.waitForTimeout(2500);
  ok(!await p.locator("#dock").isHidden(), "and Show me still plays the step");
  await c.close();
}
await Promise.all([phone(), panel(), tablet(), pages()]);
await Promise.all([sizes("phone", 402, 740), sizes("small", 360, 600, 37), sizes("tablet", 820, 1100)]);
await Promise.all([sizes("mini", 744, 1050), sizes("tablet-side", 1180, 740), sizes("phone-side", 860, 380)]);
ok(!errors.length, "no errors " + errors.join(" | "));
await b.close();
console.log(bad ? `${bad} FAILED` : "all ok");
process.exit(bad ? 1 : 0);
