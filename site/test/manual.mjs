// SPDX-License-Identifier: GPL-3.0-only
// The manual in a browser: every "Show me" plays its step to the end, the search works, and links lead somewhere.
//   node test/manual.mjs [FOLDER for a picture after each step]     (after build.sh and private.py; needs playwright)
import assert from "node:assert/strict";
import { createRequire } from "node:module";
import { serve } from "./serve.mjs";
const { chromium } = createRequire(import.meta.url)("playwright");

const shots = process.argv[2], site = await serve(), browser = await chromium.launch(), errors = [];
async function open(path, w, h) {
  const p = await browser.newPage({ viewport: { width: w, height: h }, hasTouch: w < 500 });
  p.on("pageerror", (e) => errors.push(e.message));
  p.on("console", (m) => { if (m.type() === "error") errors.push(m.text()); });
  p.on("response", (r) => { if (r.status() >= 400) errors.push(r.status() + " " + r.url()); });
  await p.goto(site.url + "/manual/" + path);
  return p;
}
const screen = (p) => p.evaluate(() => { const c = document.querySelector("#fm1 canvas"); return [...c.getContext("2d").getImageData(0, 0, c.width, c.height).data].reduce((a, v, i) => (a * 31 + v * (i & 3 ? 1 : 0)) >>> 0, 7); });
async function step(p, i) {
  await p.locator(".show").nth(i).click();
  await p.waitForFunction((n) => document.querySelectorAll(".show")[n].textContent === "Stop", i);
  await p.waitForFunction((n) => document.querySelectorAll(".show")[n].textContent === "Show me", i, { timeout: 40000 });
  assert.equal(await p.locator(".hit.now").count(), 0, "every control let go after step " + (i + 1));
}

await Promise.all([
  (async () => {                                // the ten steps one after another, on a computer
    const p = await open("", 1440, 900), n = await p.locator(".show").count();
    assert.equal(n, 10);
    let before = await screen(p);
    for (let i = 0; i < n; i++) {
      await step(p, i);
      const now = await screen(p);
      assert.notEqual(now, before, `step ${i + 1} shows on the screen`);
      before = now;
      if (shots) await p.locator("#fm1 canvas").screenshot({ path: `${shots}/step-${i + 1}.png` });
    }
    await p.locator("#stop").click();
    assert.ok(await p.locator("#dock").isHidden());
    await p.locator('[aria-label="HOME"]').click();     // it still answers after Stop
    await p.waitForTimeout(500);
    assert.notEqual(await screen(p), before, "the FM-1 plays on after Stop");
  })(),
  ...[4, 8].map(async (i) => {                  // a step on its own, on a phone: the ones before it are done first
    const p = await open("", 390, 844);
    await step(p, i);
    if (shots) await p.screenshot({ path: `${shots}/phone-${i + 1}.png` });
    const at = await p.evaluate(() => [document.documentElement.scrollWidth, innerWidth]);
    assert.equal(at[0], at[1], "no sideways scroll");
  }),
  (async () => {
    const p = await open("full.html", 1440, 900);
    await p.locator("#seek").fill("undo");
    assert.ok(await p.locator("#find tbody tr:visible").count() < 4);
    await p.locator("#seek").fill("zzz");
    assert.ok(await p.locator("#none").isVisible());
    for (const q of ["", "full.html", "videos.html"]) {
      await p.goto(site.url + "/manual/" + q);
      for (const u of new Set(await p.locator("a[href]").evaluateAll((as) => as.map((a) => a.href).filter((u) => !/\.mp4$/.test(u))))) {   // (the films: films.mjs)
        const [page, id] = u.split("#"), text = await (await p.request.get(page)).text();
        assert.ok(!id || text.includes(`id="${id}"`), u);
      }
    }
  })(),
]);
await browser.close();
await site.close();
assert.deepEqual(errors, []);
console.log("manual: ok");
