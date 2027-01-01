// SPDX-License-Identifier: GPL-3.0-only
// What search engines and social networks find:  node test/found.mjs FOLDER     (the site as pages.py makes it)
import { existsSync, readFileSync } from "node:fs";
import { join } from "node:path";
import { createRequire } from "node:module";
const { chromium } = createRequire(import.meta.url)("playwright");
const dir = process.argv[2], HOME = "https://reborn.greencross.art/", ALL = { "": 1, "play/": 1, "manual/": 1, "manual/full.html": 1, "manual/videos.html": 1, "control/": 1, "versions/": 1, "install/": 0, "feedback/": 0, "unsubscribe/": 0 };
let bad = 0;
const ok = (yes, what) => { console.log(yes ? "ok  " : "FAIL", what); if (!yes) bad++; };
const file = (url) => join(dir, new URL(url, HOME).pathname.replace(/\/$/, "/index.html"));
const size = (f) => { const b = readFileSync(f); if (b[0] === 0x89) return [b.readUInt32BE(16), b.readUInt32BE(20), b.length]; for (let i = 2; i < b.length;) { const m = b[i + 1], n = b.readUInt16BE(i + 2); if (m >= 0xC0 && m <= 0xC2) return [b.readUInt16BE(i + 7), b.readUInt16BE(i + 5), b.length]; i += 2 + n; } };
const b = await chromium.launch(), p = await (await b.newContext({ javaScriptEnabled: false })).newPage(), titles = new Set();      // as a crawler that runs no scripts
for (const [at, listed] of Object.entries(ALL)) {
  await p.setContent(readFileSync(file(HOME + at), "utf8"), { waitUntil: "domcontentloaded" });
  const h = await p.evaluate(() => ({ title: document.title, meta: Object.fromEntries([...document.querySelectorAll("meta[name], meta[property]")].map((m) => [m.getAttribute("name") ?? m.getAttribute("property"), m.content])),
    links: [...document.querySelectorAll("link[rel]")].map((l) => [l.rel, l.getAttribute("href")]), ld: [...document.querySelectorAll('script[type="application/ld+json"]')].map((s) => s.textContent), h1: document.querySelectorAll("h1").length }));
  const m = h.meta, link = (r) => h.links.filter(([k]) => k === r).map(([, u]) => u), name = "/" + at;
  ok(h.title && !titles.has(h.title) && h.h1 === 1, `${name}: a title of its own and one h1`); titles.add(h.title);
  ok(link("canonical").join() === HOME + at && m["og:url"] === HOME + at, `${name}: one address`);
  ok(listed ? m.description?.length > 99 && m.description.length < 161 && !m.robots : m.robots === "noindex", `${name}: ${listed ? "a description, and it may be listed" : "not listed"}`);
  const [w, t, n] = size(file(m["og:image"]));
  ok(w === 1200 && t === 630 && n < 300e3 && m["og:image"].startsWith(HOME) && m["og:title"] && m["og:description"] && m["og:image:alt"] && m["twitter:card"] === "summary_large_image", `${name}: a card of ${w} x ${t}, ${n >> 10} KB`);
  ok([...link("icon"), ...link("apple-touch-icon"), ...link("manifest")].length === 4 && [...link("icon"), ...link("apple-touch-icon"), ...link("manifest")].every((u) => existsSync(file(new URL(u, HOME + at)))), `${name}: its icons are there`);
  if (listed) { const g = JSON.parse(h.ld[0])["@graph"]; ok(g.length === 2 && g.every((x) => x["@type"]), `${name}: for machines: ${g.map((x) => x["@type"])}`); }
}
const map = [...readFileSync(join(dir, "sitemap.xml"), "utf8").matchAll(/<loc>(.*?)<\/loc>/g)].map((m) => m[1]);
ok(map.join() === Object.keys(ALL).filter((k) => ALL[k]).map((k) => HOME + k).join(), "the sitemap has the pages that may be listed");
ok(readFileSync(join(dir, "robots.txt"), "utf8").includes(`Sitemap: ${HOME}sitemap.xml`), "robots.txt names it");
for (const i of JSON.parse(readFileSync(join(dir, "site.webmanifest"), "utf8")).icons) ok(size(file(HOME + i.src.slice(1)))[0] === parseInt(i.sizes), i.src);
ok(existsSync(join(dir, "404.html")), "a page for addresses that don't exist");
await b.close();
console.log(bad ? `${bad} failed` : "all ok");
process.exit(bad ? 1 : 0);
