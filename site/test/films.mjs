// SPDX-License-Identifier: GPL-3.0-only
// The tutorial films: every one is there, loads only when it's pressed, and plays.   node test/films.mjs FOLDER [SHOTS]     (the site as pages.py makes it)
import http from "node:http";
import { readFileSync, statSync } from "node:fs";
import { createRequire } from "node:module";
const { chromium, devices } = createRequire(import.meta.url)("playwright");
const [, , dir, shots] = process.argv, T = { html: "text/html", css: "text/css", js: "text/javascript", svg: "image/svg+xml", png: "image/png", jpg: "image/jpeg", mp4: "video/mp4", woff2: "font/woff2", json: "application/json" };
let bad = 0, asked = []; const ok = (c, w) => { console.log(c ? "ok  " : "FAIL", w); if (!c) bad++; };
const s = http.createServer((q, r) => {
  let f = q.url.split("?")[0]; if (f.endsWith("/")) f += "index.html"; if (/mp4$/.test(f)) asked.push(f);
  try {
    const b = readFileSync(dir + f), m = /bytes=(\d+)-(\d*)/.exec(q.headers.range ?? ""), h = { "content-type": T[f.split(".").pop()] ?? "application/octet-stream", "accept-ranges": "bytes" };
    if (!m) return r.writeHead(200, h).end(b);
    const to = m[2] ? +m[2] : b.length - 1; r.writeHead(206, { ...h, "content-range": `bytes ${m[1]}-${to}/${b.length}` }).end(b.subarray(+m[1], to + 1));
  } catch { r.writeHead(404).end(); }
}).listen(0);
const at = "http://localhost:" + s.address().port + "/manual/", b = await chromium.launch({ channel: undefined, args: ["--autoplay-policy=no-user-gesture-required"] });
const films = [...readFileSync(dir + "/manual/videos.html", "utf8").matchAll(/href="films\/([\w-]+)\.mp4"/g)].map((m) => m[1]);
const full = [...readFileSync(dir + "/manual/full.html", "utf8").matchAll(/href="films\/([\w-]+)\.mp4"/g)].map((m) => m[1]);
ok(films.length && films.length === new Set(films).size && [...films].sort().join() === [...full].sort().join(), `${films.length} films, the same in the manual and on their page`);
ok(films.every((f) => statSync(`${dir}/manual/films/${f}.mp4`).size < 9e6 && statSync(`${dir}/manual/films/${f}.jpg`).size < 2e5), "each is small enough");
for (const k of [0, 1, 2, 3]) for (const [n, o] of [["computer", { viewport: { width: 1440, height: 900 } }], ["phone", devices["iPhone 13"]]]) for (const page of ["videos.html", "full.html"]) {
  const c = await b.newContext({ ...o, deviceScaleFactor: 1 }), p = await c.newPage(), errors = []; p.on("pageerror", (e) => errors.push(e.message)); p.on("response", (r) => r.status() > 399 && errors.push(r.url()));
  await p.addInitScript((k) => localStorage.setItem("skins", JSON.stringify({ now: k })), k); asked = [];
  await p.goto(at + page); await p.waitForTimeout(900);
  const f = p.locator(".film").first(); await f.scrollIntoViewIfNeeded(); await p.waitForTimeout(500);
  const quiet = !asked.length; if (shots) await p.screenshot({ path: `${shots}/${page.slice(0, 4)}-${n}-${k}.png` });
  await f.locator("> a").click(); await p.waitForTimeout(1500);
  const v = await p.evaluate(() => { const v = document.querySelector(".film video"); return { t: v.currentTime, c: v.canPlayType("video/mp4; codecs=avc1.640028"), e: v.error?.code }; });
  ok(quiet && asked.length && !errors.length && (v.t > 0 || !v.c) && await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth), `${page}, ${n}, skin ${k}: nothing before the press, then the film ${v.t > 0 ? "plays" : "is asked for (this browser has no H.264)"} ${errors}`);
  if (shots && k === 0) await p.screenshot({ path: `${shots}/${page.slice(0, 4)}-${n}-on.png` });
  await c.close();
}
await b.close(); s.close(); console.log(bad ? `${bad} FAILED` : "all ok"); process.exit(bad ? 1 : 0);
