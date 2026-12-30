// SPDX-License-Identifier: GPL-3.0-only
// The site as GitHub Pages serves it, with the sign-ups on another host:  node test/ghpages.mjs FOLDER   (made by pages.py)
import { existsSync, readFileSync } from "node:fs";
import { extname, join } from "node:path";
import { serve } from "./serve.mjs";
import { createRequire } from "node:module";

const dir = process.argv[2], HOME = "https://reborn.greencross.art";
const { chromium } = createRequire(import.meta.url)("playwright");
const KIND = { ".html": "text/html; charset=utf-8", ".css": "text/css", ".js": "text/javascript", ".png": "image/png", ".woff2": "font/woff2", ".wasm": "application/wasm" };
let bad = 0;
const ok = (c, what) => { console.log((c ? "ok   " : "FAIL ") + what); if (!c) bad++; };
const s = await serve(), browser = await chromium.launch(), ctx = await browser.newContext();
const wrong = []; let asked;
await ctx.route(HOME + "/**", (r) => {
  let p = join(dir, decodeURIComponent(new URL(r.request().url()).pathname));
  if (p.endsWith("/")) p += "index.html";
  if (!existsSync(p)) { wrong.push(p); return r.fulfill({ status: 404 }); }
  return r.fulfill({ status: 200, body: readFileSync(p), headers: { "content-type": KIND[extname(p)] ?? "application/octet-stream" } });
});
await ctx.route("https://reborn-1.netlify.app/**", async (r) => {
  if (new URL(r.request().url()).pathname === "/api/places") asked = new URL(r.request().url()).search;
  const q = r.request(), a = await fetch(s.url + new URL(q.url()).pathname, { method: q.method(), body: q.postDataBuffer() });
  await r.fulfill({ status: a.status, headers: Object.fromEntries(a.headers), body: Buffer.from(await a.arrayBuffer()) });
});
const p = await ctx.newPage();
p.on("console", (m) => m.type() === "error" && wrong.push(m.text()));
p.on("pageerror", (e) => wrong.push(String(e)));
for (const at of ["/", "/?skin=level-one", "/?skin=second-summer", "/?skin=sixteen-teeth", "/manual/", "/manual/full.html", "/play/", "/control/", "/feedback/", "/versions/", "/unsubscribe/", "/play/?skin=sixteen-teeth"]) {
  await p.goto(HOME + at, { waitUntil: "networkidle" });
  ok(wrong.length === 0, `${at} loads clean${wrong.length ? ": " + wrong.splice(0).join(" | ") : ""}`);
}
// the one word about where someone came from, and nothing else of it
for (const [referer, at, agent, word] of [["https://t.co/abc?secret=1", "/", "", "x"], ["https://x.com/", "/", "", "x"], ["https://l.instagram.com/?u=secret", "/", "", "instagram"], [undefined, "/", " Instagram 400.0", "instagram"],
  [undefined, "/", " Twitter for iPhone/11", "x"], ["https://example.com/", "/", "", "unknown"], ["https://netflix.com/", "/", "", "unknown"], [undefined, "/", "", "unknown"], [HOME + "/manual/", "/", " Instagram 400.0", "site"],
  ["https://t.co/", "/?from=instagram", "", "instagram"], [undefined, "/?from=X", "", "x"], ["https://l.instagram.com/", "/?from=instagram-profile", " Instagram 400.0", "instagram-profile"], [undefined, "/?from=instagram-story", "", "instagram-story"], [undefined, "/?from=<b>secret", "", "unknown"]]) {
  const q = await ctx.newPage();
  await q.addInitScript(([ref, more]) => {
    Object.defineProperty(document, "referrer", { value: ref ?? "" });
    const was = navigator.userAgent; Object.defineProperty(navigator, "userAgent", { value: was + more });
  }, [referer, agent]);
  asked = null; await q.goto(HOME + at, { waitUntil: "networkidle" });
  ok(asked === `?from=${word}`, `${referer ?? "no address"}${agent} ${at}: ${asked}`);
  await q.close();
}
await p.goto(HOME + "/", { waitUntil: "networkidle" });
await p.fill("#signup [type=email]", "ann@example.com");
await p.click("#signup button");
await p.waitForSelector("#yours:not([hidden])");
const link = await p.getAttribute("#mine", "href");
ok(link.startsWith(HOME + "/install/#"), "the sign-up gives a link on the same address");
await p.goto(link, { waitUntil: "networkidle" });
await p.waitForFunction(() => document.getElementById("lead").textContent !== "Checking your link");
ok(/beta \d/i.test(await p.textContent("#lead")), `the install page: ${await p.textContent("#lead")}`);
await p.click("#tell"); await p.waitForSelector("#form"); await p.fill("#text", "It works"); await p.click("#send");
await p.waitForSelector("#again:not([hidden])").then(() => ok(true, "feedback gets to the other host"), () => ok(false, "feedback gets to the other host"));
await p.goto(link, { waitUntil: "networkidle" }); await p.waitForFunction(() => !document.getElementById("next").hidden);
await p.click("#forget"); await p.click("#forget");
await p.waitForFunction(() => /^Deleted/.test(document.getElementById("gone").textContent), null, { timeout: 5000 }).then(() => ok(true, "the email can be deleted"), () => ok(false, "the email can be deleted"));
ok(wrong.length === 0, "no errors " + wrong.join(" | "));
await browser.close(); await s.close();
console.log(bad ? `${bad} FAILED` : "all ok");
process.exit(bad ? 1 : 0);
