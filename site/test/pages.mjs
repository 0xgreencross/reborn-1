// SPDX-License-Identifier: GPL-3.0-only
// The pages in Chromium against the functions and a simulated FM-1:  node test/pages.mjs [SCREENSHOT_DIR]
// (after build.sh and private.py; needs playwright)
import { readFileSync } from "node:fs";
import { createRequire } from "node:module";
import { opened, release, serve } from "./serve.mjs";

const { chromium, devices } = createRequire(import.meta.url)("playwright");
const shots = process.argv[2], here = (f) => new URL(f, import.meta.url);
let bad = 0;
const ok = (c, what) => { console.log((c ? "ok   " : "FAIL ") + what); if (!c) bad++; };
const s = await serve(), b = await chromium.launch();
const owner = async (v) => (await fetch(s.url + "/api/owner", { method: "POST", headers: { authorization: `Bearer ${s.ownerKey}` }, body: JSON.stringify(v) })).json();

const firmware = await (async () => {
  const post = async (path, v) => (await fetch(s.url + path, { method: "POST", body: JSON.stringify(v) })).json();
  const key = (await post("/api/signup", { email: "test@example.com", os: "mac" })).link.split("#")[1];
  const { open } = await post("/api/key", { key, file: "firmware", release: release().sha256 });
  await post("/api/forget", { key });
  return opened("firmware", open);
})();

// a page whose browser has a simulated FM-1 on USB (fake: its options; null: no FM-1; "denied": MIDI refused)
async function page(path, fake = {}, opt = {}) {
  const c = await b.newContext({ viewport: { width: 1440, height: 900 }, acceptDownloads: true, ...opt }), p = await c.newPage(), errors = [];
  p.on("pageerror", (e) => errors.push(e.message));
  p.on("console", (m) => { if (m.type() === "error" && !/status of 4\d\d/.test(m.text())) errors.push(m.text()); });
  await p.route("**/install/fake-fm1.js", (r) => r.fulfill({ contentType: "text/javascript", body: readFileSync(here("fake-fm1.js")) }));
  await p.route("**/install/truth", (r) => r.fulfill({ body: firmware }));
  await p.addInitScript((fake) => {
    navigator.requestMIDIAccess = async () => {
      if (fake === "denied") throw new Error("denied");
      if (fake === null) return { inputs: new Map(), outputs: new Map() };
      if (!window.dev) {
        const [{ FakeFM1 }, { logicalImage, productOf }, r] = await Promise.all([import("/install/fake-fm1.js"), import("/install/fm1pkg.js"), fetch("/install/truth")]);
        const raw = new Uint8Array(await r.arrayBuffer());
        window.dev = new FakeFM1(logicalImage(raw), productOf(raw), fake);
      }
      return window.dev.access;
    };
  }, fake);
  await p.goto(s.url + path);
  return { p, errors, text: (id) => p.locator("#" + id).innerText() };
}
const shot = (p, n, full = false) => shots && p.screenshot({ path: `${shots}/${n}.png`, fullPage: full });
const settled = (p) => p.waitForFunction(() => document.getElementById("fails").textContent || /^Done/.test(document.getElementById("says").textContent), null, { timeout: 90000 });

{ // before its script runs, the form can't be sent: the address would end up in the page's address
  const p = await b.newPage();
  await p.route("**/site.js", (r) => r.abort());
  await p.goto(s.url + "/");
  await p.fill("#email", "early@example.com");
  await p.press("#email", "Enter");
  await p.waitForTimeout(300);
  ok(new URL(p.url()).search === "" && await p.locator("#signup button").isDisabled(), "nothing is sent before the page is ready");
  await p.close();
}
{ // sign up on the front page, then use the link
  const { p, errors, text } = await page("/");
  await p.fill("#email", "ann@example.com");
  await p.check("#os-win");
  await p.click("#signup button");
  await p.locator("#yours").waitFor();
  const mine = await p.locator("#mine").getAttribute("href");
  const { people } = await owner({ do: "list" });
  ok(people.length === 1 && people[0].email === "ann@example.com" && people[0].os === "windows", "the form signs someone up");
  const g = await page(new URL(mine).pathname + new URL(mine).hash);
  await g.p.locator("#go").waitFor();
  ok(true, "and gives them a link that works");
  await g.p.click("#forget");
  await g.p.click("#forget");
  await g.p.waitForFunction(() => /^Deleted/.test(document.getElementById("gone").textContent));
  ok((await owner({ do: "list" })).people.length === 0, "the install page deletes the email");
  await g.p.close();
  await p.evaluate(() => fetch("/api/signup", { method: "POST", body: JSON.stringify({ email: "ann@example.com", os: "windows" }) }));
  await p.locator("#beta").scrollIntoViewIfNeeded();
  await shot(p, "signed");
  await p.click('button[data-scene="808"]');
  await p.waitForFunction(() => !document.getElementById("dock").hidden);
  await p.waitForTimeout(1500);
  ok(!errors.length, "front page: no errors " + errors);
}
{ // more than half taken: the front page counts what is left
  const p = await b.newPage({ viewport: { width: 1280, height: 900 } });
  await p.route("**/api/places?*", (r) => r.fulfill({ json: { open: true, left: 37 } }));
  await p.goto(s.url + "/");
  await p.waitForFunction(() => /37 are left/.test(document.getElementById("hundred").textContent));
  ok(await p.textContent("#join") === "Join the beta", "the front page says how many places are left");
  await shot(p, "left");
  await p.close();
}
{ // when all the places are taken, the same form is for the waiting list
  const p = await b.newPage({ viewport: { width: 1280, height: 900 } });
  await p.route("**/api/places?*", (r) => r.fulfill({ json: { open: false } }));
  await p.route("**/api/signup", (r) => r.fulfill({ json: { waiting: "w".repeat(32) } }));
  let left = null;
  await p.route("**/api/forget", (r) => { left = r.request().postDataJSON().key; return r.fulfill({ json: { ok: true } }); });
  await p.goto(s.url + "/");
  await p.waitForFunction(() => document.getElementById("join").textContent === "The beta is full");
  ok(/All 100 places/.test(await p.textContent("#hundred")) && await p.textContent("#signup .go") === "Join the waiting list", "a full beta says so");
  await p.locator("#beta").scrollIntoViewIfNeeded();
  await shot(p, "full");
  await p.fill("#email", "eve@example.com");
  await p.click("#signup button");
  await p.locator("#waits").waitFor();
  await shot(p, "waiting");
  await p.click("#leave");
  await p.waitForFunction(() => /deleted/.test(document.getElementById("waited").textContent));
  ok(left === "w".repeat(32) && !(await p.locator("#leave").isVisible()), "someone who waits takes themselves off the list");
  await p.close();
}
{ // feedback, in the browser that opened an install link, and in another
  const mine = (await (await fetch(s.url + "/api/signup", { method: "POST", body: JSON.stringify({ email: "cat@example.com", os: "mac" }) })).json()).link;
  const { p, errors, text } = await page(mine);
  await p.locator("#go").waitFor();
  await p.click("#tell");
  await p.locator("#form").waitFor();
  await p.goto(s.url + "/feedback/");
  ok(!(await p.locator("#ask").isVisible()) && await p.inputValue("#version") === release().version, "the feedback page knows a tester, and the newest version");
  await p.fill("#text", "The snare <b>clicks</b>\non step 5"); await p.click("#send");
  await p.locator("#again").waitFor();
  let { feedback } = await owner({ do: "feedback" });
  ok(feedback.length === 1 && feedback[0].email === "cat@example.com" && feedback[0].text === "The snare <b>clicks</b>\non step 5" && feedback[0].about === "broken", "and what they write arrives");
  const o = await page("/feedback/");
  await shot(o.p, "feedback", true);
  await o.p.fill("#text", "Hello"); await o.p.fill("#link", "nonsense"); await o.p.click("#send");
  ok(/isn't an install link/.test(await o.text("fails")), "without a link: it asks for one");
  await o.p.fill("#link", "https://reborn.greencross.art/install/#" + "x".repeat(32)); await o.p.click("#send");
  await o.p.waitForFunction(() => /any more/.test(document.getElementById("fails").textContent));
  ok((await owner({ do: "feedback" })).feedback.length === 1 && await o.p.inputValue("#text") === "Hello", "a dead link sends nothing and keeps the text");
  await o.p.fill("#link", s.url + mine); await o.p.click('[value="idea"]'); await o.p.click('[name="logo"][value="yes"]'); await o.p.click("#send"); await o.p.locator("#again").waitFor();
  ok((await owner({ do: "feedback" })).feedback[1].text === "M-VAVE logo under the screen: yes\n\nHello", "which FM-1 it is goes with the text");
  ok((await owner({ do: "feedback" })).feedback[1].about === "idea", "pasted, a link that works does");
  await shot(o.p, "feedback-sent");
  const f = await page("/feedback/", {}, devices["iPhone 13"]);
  ok(await f.p.evaluate(() => document.documentElement.scrollWidth <= innerWidth), "it fits a phone"); await shot(f.p, "feedback-phone", true);
  await owner({ do: "forget", email: "cat@example.com" });
  ({ feedback } = await owner({ do: "feedback" }));
  ok(feedback.length === 2 && feedback.every((x) => x.email === null) && !JSON.stringify(feedback).includes("cat@"), "a deleted email leaves the feedback without a name");
  ok(!errors.length && !o.errors.length, "feedback page: no errors " + errors + o.errors);
}
{ // unsubscribing, from an email
  const { offKey } = await import("../netlify/lib/news.mjs");
  await fetch(s.url + "/api/signup", { method: "POST", body: JSON.stringify({ email: "una@example.com", os: "mac" }) });
  const { p, errors } = await page("/unsubscribe/#" + offKey("una@example.com"), {}, devices["iPhone 13"]), news = async () => (await owner({ do: "list" })).people.find((v) => v.email === "una@example.com").news;
  ok(await news() && await p.evaluate(() => document.querySelector("h1").scrollWidth <= innerWidth && document.documentElement.scrollWidth <= innerWidth), "opening the link does nothing yet, and it fits a phone");
  await p.click("#go"); await p.waitForFunction(() => /unsubscribed/.test(document.getElementById("lead").textContent)); await shot(p, "unsubscribed");
  ok(!(await news()), "the button unsubscribes");
  await p.click("#go"); await p.waitForFunction(() => /again/.test(document.getElementById("lead").textContent));
  ok(await news() && !errors.length, "and subscribes again " + errors);
}
const { link } = await owner({ do: "invite", email: "ann@example.com" }), path = new URL(link).pathname + new URL(link).hash;
await owner({ do: "list" });

await Promise.all([
  (async () => {
    const { p, errors, text } = await page(path);
    await p.locator("#go").waitFor();
    await shot(p, "ready", true);
    ok(await p.evaluate(() => { const w = document.querySelector(".which"), g = document.getElementById("acts"); return w.nextElementSibling === g && w.offsetHeight > 0 && document.getElementById("go").getBoundingClientRect().bottom < innerHeight; }), "the newer FM-1's warning is right above Install, and both are in view");
    await p.click("#go");
    await p.waitForFunction(() => +document.getElementById("keys").getAttribute("aria-valuenow") > 45, null, { timeout: 60000 });
    await shot(p, "writing");
    ok(await p.locator("#go").isDisabled() && await p.locator("#stockgo").isDisabled(), "both buttons are off while it writes");
    await settled(p);
    await shot(p, "done");
    const d = await p.evaluate(() => ({ bad: dev.bad, finished: dev.finished, served: dev.served }));
    ok(d.finished && d.bad === 0 && /as ReBorn-1/.test(await text("says")), `installs, and every byte of ${d.served} reads is right`);
    const [dl] = await Promise.all([p.waitForEvent("download"), p.click('[data-file="source"]')]);
    ok(/source\.zip$/.test(dl.suggestedFilename()), "the source downloads");
    ok(!errors.length, "install page: no errors " + errors);
  })(),
  (async () => {
    const { p, text } = await page(path, { unplugAfter: 300 });
    await p.click("#go"); await settled(p); await shot(p, "lost");
    ok(/dropped/.test(await text("fails")), "unplugged halfway: says so");
    await p.evaluate(() => { dev.unplugAfter = Infinity; dev.boot("ota-FM-1_900", "Felucca Update"); });
    await p.click("#go"); await settled(p);
    ok(/^Done/.test(await text("says")) && await p.evaluate(() => dev.finished && dev.bad === 0), "plugged in again: carries on to the end");
  })(),
  (async () => { const { p, text } = await page(path, null); await p.click("#go"); await settled(p); ok(/can't find/.test(await text("fails")), "no FM-1: says so"); })(),
  (async () => { const { p, text } = await page(path, "denied"); await p.click("#go"); await settled(p); ok(/allow MIDI/.test(await text("fails")), "MIDI refused: says so"); })(),
  (async () => { const { p, text } = await page("/install/"); ok(/need an install link/.test(await text("lead")) && !(await p.locator("#go").isVisible()), "no link: no install button"); await shot(p, "nolink"); })(),
  ...[{}, devices["iPad Pro 11"], devices["Pixel 7"]].map(async (opt, i) => {                 // #stock is a place on the page, not a key
    const on = ["computer", "iPad", "Android"][i], { p, text } = await page("/", {}, opt), asked = [], seen = () => p.evaluate(() => { const r = document.getElementById("stock").getBoundingClientRect(); return r.top < innerHeight - 100 && r.bottom > 100; });
    p.on("request", (r) => { if (/api\/key/.test(r.url())) asked.push(JSON.parse(r.postData()).key); });
    await Promise.all([p.waitForURL("**/install/#stock"), p.locator('a[href="install/#stock"]').click()]);
    await p.waitForFunction(() => /need an install link/.test(document.getElementById("lead").textContent)); await p.waitForTimeout(600);
    ok(asked.length === 0 && await seen(), `${on}: the front page's way to M-VAVE's firmware asks for no key and shows that part`);
    const there = () => p.waitForFunction(() => !/Checking/.test(document.getElementById("lead").textContent) && (!document.getElementById("next").hidden || /any more|need/.test(document.getElementById("lead").textContent)));
    await p.goto("about:blank"); await p.goto(link); await there();
    const ready = await text("lead");
    await p.click('a[href="#stock"]'); await p.waitForTimeout(900);
    ok(p.url() === new URL(link).href && await seen(), `${on}: with a link, the way down keeps the key in the address`);
    await p.reload(); await there();
    ok(await text("lead") === ready && !/any more|need/.test(ready) && asked.every((k) => k.length === 32), `${on}: and a reload still works: ${ready}`);
    await p.context().close();
  }),
  (async () => {
    const { p, text } = await page("/install/#" + "x".repeat(32));
    await p.waitForFunction(() => /any more/.test(document.getElementById("lead").textContent));
    ok(!(await p.locator("#go").isVisible()) && !(await p.locator("#next").isVisible()), "a dead link: no install button, no files");
    await p.setInputFiles("#stockfile", { name: "x.fwsc", mimeType: "application/octet-stream", buffer: Buffer.from("not it") });
    await p.waitForFunction(() => document.getElementById("stocksays").textContent);
    ok(await p.locator("#stockgo").isDisabled() && /isn't/.test(await text("stocksays")), "the wrong stock file is refused");
  })(),
  (async () => {
    const { p, text } = await page(path, {}, devices["iPhone 13"]);
    await p.locator("#copy").waitFor();
    ok(/on a computer/.test(await text("lead")) && !(await p.locator("#go").isVisible()), "a phone: open it on a computer");
    ok(await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth), "no sideways scroll on a phone");
    await shot(p, "phone", true);
  })(),
]);
await b.close(); await s.close();
console.log(bad ? `${bad} FAILED` : "all ok");
process.exit(bad ? 1 : 0);
