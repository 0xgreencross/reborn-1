// SPDX-License-Identifier: GPL-3.0-only
// The four skins on every page:  node test/skins.mjs [PREVIEW_DIR]   (else site/dist, served here)
// The page and its FM-1 change together, a choice is kept on the next page, choosing on the FM-1 changes the page, and nothing is wider than the screen.
import { createServer } from "node:http";
import { readFile } from "node:fs/promises";
import { extname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { createRequire } from "node:module";
const { chromium } = createRequire(import.meta.url)("playwright");

const dir = process.argv[2], root = dir ?? fileURLToPath(new URL("../dist", import.meta.url));
const TYPE = { ".html": "text/html", ".js": "text/javascript", ".css": "text/css", ".wasm": "application/wasm", ".png": "image/png", ".woff2": "font/woff2" };
const csp = dir ? "" : (await readFile(join(root, "_headers"), "utf8")).match(/Content-Security-Policy: (.*)/)[1];      // the live site's rules
const server = createServer(async (q, r) => {
  let p = new URL(q.url, "http://x").pathname;
  if (p.endsWith("/")) p += "index.html";
  try { const b = await readFile(join(root, p)); r.writeHead(200, { "content-type": TYPE[extname(p)] ?? "text/plain", ...(csp && { "content-security-policy": csp }) }); r.end(b); } catch { r.writeHead(p === "/favicon.ico" ? 204 : 404); r.end(); }
}).listen(0);
await new Promise((ok) => server.once("listening", ok));
const at = `http://localhost:${server.address().port}/`;
const PAGES = dir ? ["index.html", "manual.html", "manual-full.html", "install.html", "editor.html"] : ["", "manual/", "manual/full.html", "install/", "play/", "versions/"], NAMES = ["ww", "lv", "sm", "gr"];

let bad = 0;
const ok = (yes, what) => { console.log(yes ? "ok  " : "FAIL", what); if (!yes) bad++; };
const browser = await chromium.launch({ args: ["--autoplay-policy=no-user-gesture-required"] });
const skin = (p) => p.evaluate(() => document.documentElement.dataset.skin ?? "ww");

for (const [w, h] of [[1440, 900], [820, 1180], [390, 844], [320, 568]]) {
  const p = await (await browser.newContext({ viewport: { width: w, height: h } })).newPage(), errors = [];
  await p.route("**/api/places?*", (r) => r.fulfill({ json: { open: true } }));
  p.on("pageerror", (e) => errors.push(e.message));
  p.on("console", (m) => m.type() === "error" && errors.push(m.text()));
  for (const page of PAGES) {
    await p.goto(at + page);
    await p.waitForTimeout(1200);
    const wide = [], wrong = [];
    if (await p.locator("body.touch").count()) await p.locator("#more").click();      // the online version, laid out for fingers
    for (const i of [1, 2, 3, 0]) {
      await p.locator(".pick .skin:visible, .skins .skin:visible").nth(i).click();
      await p.waitForTimeout(1100);
      if (await skin(p) !== NAMES[i]) wrong.push(NAMES[i]);
      const over = await p.evaluate(() => document.documentElement.scrollWidth - innerWidth);
      if (over > 0) wide.push(`${NAMES[i]} by ${over} px`);
      const cut = await p.evaluate(() => { const w = document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT), out = []; while (w.nextNode()) { const n = w.currentNode; if (!n.data.trim()) continue; const r = document.createRange(); r.selectNodeContents(n); const q = r.getBoundingClientRect(); if (!q.width || q.right <= 0 || q.right <= innerWidth && q.left >= 0) continue; let e = n.parentElement; while (e && e !== document.body && getComputedStyle(e).overflowX === "visible") e = e.parentElement; if (e === document.body && !n.parentElement.closest(".sr, .skip")) out.push(n.data.trim().slice(0, 20)); } return out.slice(0, 3); });
      if (cut.length) wide.push(`${NAMES[i]}: cut off: ${cut}`);
      const hit = await p.evaluate(() => { const r = [...document.querySelectorAll(".top nav > *")].map((e) => { const r = document.createRange(); r.selectNodeContents(e); return [e, r.getBoundingClientRect()]; }).filter(([, q]) => q.width); return r.some(([, a], i) => r.some(([, b], j) => j > i && a.left < b.right - 1 && b.left < a.right - 1 && a.top < b.bottom - 1 && b.top < a.bottom - 1)); });
      if (hit) wide.push(`${NAMES[i]}: the header's links overlap`);
    }
    ok(!wrong.length, `${w} px, ${page || "front page"}: every skin can be worn ${wrong}`);
    ok(!wide.length, `${w} px, ${page || "front page"}: it fits ${wide}`);
  }
  ok(!errors.length, `${w} px: no errors ${[...new Set(errors)].join(" | ")}`);
  await p.context().close();
}

const p = await (await browser.newContext({ viewport: { width: 1440, height: 900 } })).newPage();
await p.goto(at + PAGES[0] + "?skin=second-summer");
await p.waitForTimeout(1500);
ok(await skin(p) === "sm", "a link can ask for a skin");
await p.goto(at + PAGES[1]);
ok(await skin(p) === "sm", "and the next page keeps it");
await p.goto(at + PAGES[0]);
await p.locator(".hero .go").first().click();
await p.waitForTimeout(6000);
const hit = (n) => p.locator("#fm1 .hit").and(p.locator(`[aria-label="${n}"]`));
await hit("GLO").focus();
await p.keyboard.down("Space");
await p.waitForTimeout(500);
await hit("Black key 4").dispatchEvent("keydown", { key: " " });
await p.waitForTimeout(300);
await hit("Black key 4").dispatchEvent("keyup", { key: " " });
await p.keyboard.up("Space");
await p.waitForTimeout(1800);
ok(await skin(p) === "gr", "GLO and a black key on the FM-1 change the page");
// after Stop too the FM-1's screen and the section that played follow the skin, and the FM-1 can be played again
{
  const p = await (await browser.newContext({ viewport: { width: 1440, height: 900 } })).newPage(), wrong = [];
  const looks = () => p.evaluate(() => ["#fm1 .glass canvas", 'canvas[data-screen="909"]'].map((q) => document.querySelector(q).toDataURL()));
  await p.goto(at + PAGES[0] + "?skin=sixteen-teeth");
  await p.waitForTimeout(1500);
  await p.locator('[data-scene="909"]').click();
  await p.waitForTimeout(3000);
  await p.locator("#stop").click();
  await p.waitForTimeout(500);
  const seen = [await looks()];
  for (const i of [1, 2, 0, 3]) {
    await p.locator(".skins .skin").nth(i).click();
    await p.waitForTimeout(1800);
    const now = await looks();
    now.forEach((v, k) => { if (seen.some((s, n) => s[k] === v && (n || i !== 3))) wrong.push(`${NAMES[i]}: ${k ? "the 909's screen" : "the FM-1's screen"}`); });
    seen.push(now);
  }
  ok(!wrong.length, `after Stop, the screens change with the skin ${wrong}`);
  await p.locator('#fm1 .hit[aria-label="White key 1"]').click();
  await p.waitForTimeout(1500);
  ok(!await p.locator("#dock").isHidden(), "and a key of the FM-1 starts it again");
  await p.context().close();
}

// a button that is on or off never looks the same in both, also while it's under the mouse
for (const [w, h, touch] of [[1360, 850], [390, 844, true]]) for (const [i, name] of ["walnut-and-wire", "level-one", "second-summer", "sixteen-teeth"].entries()) {
  const p = await (await browser.newContext({ viewport: { width: w, height: h }, hasTouch: !!touch, isMobile: !!touch })).newPage(), same = [];
  const fill = (b) => b.evaluate((e) => { e.style.transition = "none"; const s = getComputedStyle(e); return `${s.backgroundColor} ${s.color}`; });
  const both = async (b, what) => {
    const seen = [], pressed = [];
    for (let k = 0; k < 2; k++) { await b[touch ? "tap" : "click"](); await p.waitForTimeout(350); seen.push((await fill(b)).split(") ")[0]); pressed.push(await b.getAttribute("aria-pressed")); }
    if (seen[0] === seen[1] || pressed[0] === pressed[1]) same.push(`${what}: ${seen} ${pressed}`);
  };
  await p.goto(at + PAGES[0] + "?skin=" + name);
  await p.waitForTimeout(1500);
  await both(p.locator(".lane button").nth(1), "a channel's Mute");
  await p.goto(at + PAGES[4] + "?skin=" + name);
  await p.waitForTimeout(2000);
  if (touch) {
    await both(p.locator(".side .key:visible").first(), "a part's Mute");
    await p.locator(".v-mix").tap();
    for (const n of ["mute", "solo"]) await both(p.locator(`.strip .${n}`).nth(1), "the mixer's " + n);
    await p.locator(".v-perform").tap();
    for (let k = 0; k < 4; k++) await both(p.locator(".cuts .key").nth(k), "Parts playing " + k);
  } else for (const n of ["Mute", "Solo"]) await both(p.locator(".p1 .side .key", { hasText: n }).first(), "a part's " + n);
  ok(!same.length, `${w} px, ${NAMES[i]}: mutes and solos show on their buttons ${same}`);
  await p.context().close();
}
await browser.close();
server.close();
console.log(bad ? `${bad} failed` : "all ok");
process.exit(bad ? 1 : 0);
