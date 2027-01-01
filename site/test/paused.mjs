// SPDX-License-Identifier: GPL-3.0-only
// The pages while a beta is paused (tools/pause.py):  node test/paused.mjs FOLDER [SHOTS]
import http from "node:http";
import { createDecipheriv, createHash, createHmac } from "node:crypto";
import { existsSync, readFileSync } from "node:fs";
import { createRequire } from "node:module";
import { SECRET } from "../netlify/lib/private.mjs";
const { chromium, devices } = createRequire(import.meta.url)("playwright");
const [, , dir, shots] = process.argv, KEY = "k".repeat(32), T = { html: "text/html", css: "text/css", js: "text/javascript", svg: "image/svg+xml", wasm: "application/wasm", json: "application/json", woff2: "font/woff2" };
const rel = JSON.parse(readFileSync(dir + "/install/beta/release.json", "utf8")), fw = rel.files.firmware;
const open = (file) => createHmac("sha256", Buffer.from(SECRET, "hex")).update(`${rel.sha256}/${file}`).digest("base64");
const plain = (file) => { const x = readFileSync(`${dir}/install/beta/${rel.files[file].path}`), e = x.length - 16, d = createDecipheriv("aes-256-gcm", Buffer.from(open(file), "base64"), x.subarray(0, 12)).setAuthTag(x.subarray(e)); return Buffer.concat([d.update(x.subarray(12, e)), d.final()]); };
let bad = 0; const ok = (c, w) => { console.log(c ? "ok  " : "FAIL", w); if (!c) bad++; };
const s = http.createServer(async (q, r) => {
  let f = q.url.split("?")[0], b = ""; if (q.method === "POST") for await (const c of q) b += c;
  if (f === "/api/key") { const v = JSON.parse(b); return v.key === KEY && v.release === rel.sha256 ? r.end(JSON.stringify({ open: open(v.file) })) : r.writeHead(403).end("{}"); }
  if (f.startsWith("/api/")) return r.end("{}");
  if (f === "/install/fake-fm1.js") return r.writeHead(200, { "content-type": T.js }).end(readFileSync(new URL("fake-fm1.js", import.meta.url)));
  if (f === "/install/truth") return r.end(plain("firmware"));
  if (f.endsWith("/")) f += "index.html";
  if (!existsSync(dir + f)) return r.writeHead(404).end();
  r.writeHead(200, { "content-type": T[f.split(".").pop()] ?? "application/octet-stream" }).end(readFileSync(dir + f));
}).listen(0);
const at = "http://localhost:" + s.address().port, b = await chromium.launch();
for (const f of Object.keys(rel.files)) { const x = plain(f); ok(x.length > 1000 && (f !== "firmware" || createHash("sha256").update(x).digest("hex") === rel.sha256), `${f} opens${f === "firmware" ? ": " + rel.version + " " + rel.sha256.slice(0, 12) : ""}`); }
for (const [name, opt] of [["computer", { viewport: { width: 1440, height: 900 } }], ["phone", devices["iPhone 13"]]]) for (const [path, n] of [["/", 1], ["/install/#" + KEY, 1], ["/install/#" + "x".repeat(32), 1], ["/install/", 1], ["/versions/", 1]]) {
  const p = await (await b.newContext({ ...opt, deviceScaleFactor: 1 })).newPage(), errors = []; p.on("pageerror", (e) => errors.push(e.message));
  await p.goto(at + path); await p.waitForTimeout(1500);
  ok(await p.locator("#paused").count() === n && await p.locator("#paused").isVisible() && !errors.length && await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth), `${name} ${path.slice(0, 14)}: the note, no errors, no sideways scroll ${errors}`);
  if (path.startsWith("/install/")) console.log("    ", await p.locator("#lead").innerText(), "|", await p.locator("#more").innerText(), "| Install:", await p.locator("#go").isVisible(), "| files:", await p.locator("#next").isVisible());
  if (path.includes("kkk")) ok(await p.locator("#next").isVisible() && await p.locator("#go").isVisible() === (!!fw && name === "computer"), "what this page offers is right");
  if (shots) { await p.locator("#paused").scrollIntoViewIfNeeded(); if (path === "/") await p.locator("#beta").scrollIntoViewIfNeeded(); await p.locator("#paused").evaluate((e) => scrollTo(0, e.getBoundingClientRect().top + scrollY - 150)); await p.waitForTimeout(300); await p.screenshot({ path: `${shots}/${name}-${path.replace(/\W/g, "").slice(0, 9) || "front"}.png` }); }
  await p.context().close();
}
if (fw) {
  const p = await (await b.newContext()).newPage();
  await p.addInitScript(() => { navigator.requestMIDIAccess = async () => { if (!window.dev) { const [{ FakeFM1 }, { logicalImage, productOf }, r] = await Promise.all([import("/install/fake-fm1.js"), import("/install/fm1pkg.js"), fetch("/install/truth")]), raw = new Uint8Array(await r.arrayBuffer()); window.dev = new FakeFM1(logicalImage(raw), productOf(raw), {}); } return window.dev.access; }; });
  await p.goto(at + "/install/#" + KEY); await p.locator("#go").click();
  await p.waitForFunction(() => document.getElementById("fails").textContent || /^Done/.test(document.getElementById("says").textContent), null, { timeout: 90000 });
  ok(/^Done/.test(await p.locator("#says").innerText()) && await p.evaluate(() => dev.bad === 0), "a simulated FM-1 takes it, every byte right");
} else {
  const p = await (await b.newContext({ acceptDownloads: true })).newPage(); await p.goto(at + "/install/#" + KEY); await p.locator("#next").waitFor();
  for (const f of Object.keys(rel.files)) { const [d] = await Promise.all([p.waitForEvent("download"), p.click(`[data-file=${f}]`)]); ok(d.suggestedFilename() === rel.files[f].name, `downloads ${d.suggestedFilename()}`); }
}
await b.close(); s.close(); console.log(bad ? `${bad} FAILED` : "all ok"); process.exit(bad ? 1 : 0);
