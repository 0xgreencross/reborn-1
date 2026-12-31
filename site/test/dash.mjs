// SPDX-License-Identifier: GPL-3.0-only
// The private dashboard, with made-up people:  node test/dash.mjs [SHOTS]
import { mkdtempSync, readFileSync, writeFileSync } from "node:fs";
import http from "node:http";
import { createRequire } from "node:module";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { getStore } from "@netlify/blobs";
import { serve } from "./serve.mjs";

const shots = process.argv[2], { chromium } = createRequire(import.meta.url)("playwright");
let bad = 0; const ok = (c, what) => { console.log((c ? "ok   " : "FAIL ") + what); if (!c) bad++; };
const s = await serve(0), PUB = new URL("../netlify/public/", import.meta.url), KIND = { html: "text/html", css: "text/css", js: "text/javascript", woff2: "font/woff2", svg: "image/svg+xml", png: "image/png" };
const csp = /\/dash\/\*\n\s*Content-Security-Policy: (.*)/.exec(readFileSync(new URL("_headers", PUB), "utf8"))[1];
const web = http.createServer((q, r) => {
  if (q.url.startsWith("/api/")) { const p = http.request(s.url + q.url, { method: q.method, headers: q.headers }, (a) => { r.writeHead(a.statusCode, a.headers); a.pipe(r); }); q.pipe(p); return; }
  const f = q.url.slice(1).split("?")[0].replace(/\/$/, "/index.html");
  try { r.writeHead(200, { "content-type": KIND[f.split(".").pop()], "content-security-policy": csp }).end(readFileSync(new URL(f, PUB))); } catch { r.writeHead(404).end(); }
});
await new Promise((r) => web.listen(0, r));
const at = `http://localhost:${web.address().port}`, me = { authorization: `Bearer ${s.ownerKey}` };
const call = async (path, v, headers = {}) => { const r = await fetch(`${at}/api/${path}`, { method: "POST", headers, body: JSON.stringify(v) }); return { status: r.status, ...(await r.json()) }; };

for (const v of [{ do: "read" }, { do: "tell", told: {} }]) {
  const no = [await call("dash", v), await call("dash", v, { origin: at }), await call("dash", v, { origin: at, cookie: "__Host-reborn-mail=" + "a".repeat(43) }), await call("dash", v, { authorization: "Bearer " + "x".repeat(40) })];
  ok(no.every((a) => a.status === 403 && Object.keys(a).sort().join() === "error,status"), `a stranger can't ${v.do}`);
}
const st = getStore({ name: "beta-dev", consistency: "strong" }), H = 36e5, iso = (h) => new Date(Date.now() - h * H).toISOString();
const names = ["ann", "bo", "cy", "di", "ed", "flo", "gus", "hal", "ida", "jo"];
for (let i = 0; i < 40; i++) await st.setJSON(`people/${String(i).padStart(64, "0")}`, { email: `${names[i % 10]}.${i}.with-a-rather-long-name@example.com`, os: ["mac", "windows", "windows", "linux"][i % 4], at: iso((i * i) / 9) });
await st.setJSON(`people/${"f".repeat(64)}`, { email: "reborn@greencross.art", os: "mac", at: iso(0) });
await st.setJSON(`feedback/${"0".repeat(64)}/a`, { about: "broken", text: "<img src=x onerror=boom()> no sound after installing\nsecond line", version: "BETA 16", at: iso(3) });
await st.setJSON(`feedback/nobody/b`, { about: "idea", text: "A swing knob per drum, please.", version: "", at: iso(70) });

const R = "d".repeat(64), sign = await call("signup", { email: "zoe@example.com", os: "mac" }), key = /#([\w-]{32})/.exec(JSON.stringify(sign))?.[1];
for (const file of ["firmware", "firmware", "manual"]) ok((await call("key", { key, file, release: R })).open, `the key of the ${file} still comes`);
const ours = /#([\w-]{32})/.exec(JSON.stringify(await call("signup", { email: "reborn@greencross.art", os: "mac" })))?.[1];
ok((await call("key", { key: ours, file: "firmware", release: R })).open, "our own test link gets its key, and isn't counted (next line)");
let n = await call("dash", { do: "read" }, me);
ok(n.links[R] === 1, "one link counts once, however often it's opened, and only for the firmware");
const set = st.constructor.prototype.setJSON; st.constructor.prototype.setJSON = async () => { throw new Error("full"); };
ok((await call("key", { key, file: "firmware", release: "e".repeat(64) })).open, "a count that fails doesn't stop the key"); st.constructor.prototype.setJSON = set;
ok(n.signups.length === 41 && !JSON.stringify(n).includes("reborn@greencross.art"), "our own address isn't counted");
ok(n.latest.length === 5 && n.latest[0].email === "zoe@example.com" && !("email" in n.signups[0]), "five addresses at most, newest first");

const dir = mkdtempSync(join(tmpdir(), "dash-")), tell = (v) => { writeFileSync(join(dir, "t.json"), JSON.stringify(v)); };
const run = async (v) => { tell(v); const { spawn } = await import("node:child_process"); return new Promise((r) => { const c = spawn("node", [fileURLToPath(new URL("../tools/dash.mjs", import.meta.url)), "tell", join(dir, "t.json")], { env: { ...process.env, SITE: s.url, BETA_OWNER_KEY: s.ownerKey }, stdio: "inherit" }); c.on("exit", r); }); };
const P = (net, i, views) => ({ net, title: ["The introduction", "Try it first", "Ten things"][i], url: `https://example.com/${net}/${i}`, at: iso(30 - i * 9), views, likes: 172, comments: 13, shares: 45, saves: 146, follows: 47 });
ok(!(await run({ accounts: { instagram: 1800, x: 10150 }, posts: [P("Instagram", 0, 4000), P("X", 0, 300)], releases: { [R]: "BETA 16" }, visits: [{ day: "2026-12-28", instagram: 6, x: 1, other: 3 }] })), "the first reading");
ok(!(await run({ accounts: { instagram: 1871, x: 10200 }, posts: [P("Instagram", 0, 5617), P("Instagram", 1, 4244)], visits: [{ day: "2026-12-29", instagram: 66, x: 24, other: 57 }], since: { links: iso(5) }, credits: { left: 960, of: 1000 },
  next: { version: "BETA 17", url: "https://example.com/doc", items: [{ what: "No sound after installing, on an FM-1 with the new chip", status: "Waiting for an answer" }, { what: "The second 303 model gets the name RB-2", status: "In the batch" }] },
  plan: Array.from({ length: 9 }, (_, i) => ({ net: i % 2 ? "X" : "Instagram", title: "From nothing", at: iso(-4 - i * 13) })) })), "the second");
ok(await run({ nonsense: 1 }) === 2, "an unknown part is refused");
n = (await call("dash", { do: "read" }, me)).told; ok(n.posts.length === 3 && n.visits.length === 2 && n.readings.length === 2 && n.releases[R] === "BETA 16", "a reading adds to the ones before");

const b = await chromium.launch(), c = await b.newContext({ viewport: { width: 1280, height: 900 }, deviceScaleFactor: shots ? 2 : 1 }), p = await c.newPage(), errors = [], out = new Set();
let git = true; await p.exposeFunction("boom", () => errors.push("feedback ran as a script"));
p.on("pageerror", (e) => errors.push(e.message)); p.on("console", (m) => { if (/Content.Security/i.test(m.text())) errors.push(m.text()); }); p.on("request", (r) => { if (!r.url().startsWith(at)) out.add(new URL(r.url()).host); });
await c.route("https://api.github.com/**", (r) => (git ? r.fulfill({ headers: { "access-control-allow-origin": "*" }, json: /releases/.test(r.request().url()) ? [{ tag_name: "beta-16", published_at: iso(26), html_url: "https://github.com/x", assets: [{ name: "a.zip", download_count: 5 }, { name: "a.fwsc", download_count: 2 }, { name: "SHA256SUMS", download_count: 9 }] }] : [{ title: "x" }, { pull_request: {} }] }) : r.fulfill({ status: 403, body: "{}" })));
const ready = (q) => q.waitForFunction(() => /^\d+:\d+/.test(document.getElementById("says").textContent));
await p.goto(`${at}/dash/`); await p.locator("#door").waitFor(); ok(!(await p.locator("main").isVisible()), "without a sign-in it shows nothing");
const { link } = await call("inbox", { do: "link" }, me);
await p.fill("#paste", link); await p.click("#door button"); await ready(p);
const text = (i) => p.textContent(i);
ok(await text("#n-sign") === "41" && (await text("#latest li")).startsWith("zoe@"), "sign-ups and the latest one"); ok(await text("#n-pub") === "BETA 16" && await text("#n-next") === "BETA 17", "both betas");
ok(await text("#n-git") === "7" && await text("#n-links") === "1", "downloads, without the checksum file"); ok(/<img src=x/.test(await text("#l-said")) && !(await p.locator("#l-said img").count()), "feedback is only ever text");
ok(/5,617 views \(\+1,617\)/.test(await text("#l-posts")) && /1,871 followers \(\+71\)/.test(await text("#nets")), "the change since the reading before");
for (const [w, h] of [[1280, 900], [820, 1100], [390, 844], [320, 640]]) {
  await p.setViewportSize({ width: w, height: h }); await p.click('[data-span="days"]'); const days = await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth); await p.click('[data-span="hours"]');
  ok(days && await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth), `${w} wide: nothing sticks out`); if (shots) await p.screenshot({ path: `${shots}/dash-${w}.png`, fullPage: true });
}
git = false; await p.click("#again"); await ready(p); ok(await text("#n-git") === "7", "GitHub silent: its last numbers stay");
await p.goto(`${at}/mail/`); await p.click('nav a'); await ready(p); ok(true, "from the mail page and back, still signed in");
ok(!errors.length && [...out].join() === "api.github.com", `no errors, and only GitHub is asked ${errors} ${[...out]}`);
await b.close(); web.close(); web.closeAllConnections(); await s.close(); console.log(bad ? `${bad} FAILED` : "all ok"); process.exit(bad ? 1 : 0);
