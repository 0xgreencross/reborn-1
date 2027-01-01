// SPDX-License-Identifier: GPL-3.0-only
// The pictures that social networks and messengers show for a link:  node tools/cards.mjs   (after build.sh; writes src/social/*.jpg, 1200 x 630)
// They're made of the site itself: its FM-1 while it plays, its screens and its lettering, so a new firmware only needs a new run.
import { createServer } from "node:http";
import { mkdirSync, readFileSync, statSync, writeFileSync } from "node:fs";
import { extname } from "node:path";
import { createRequire } from "node:module";
import { fileURLToPath } from "node:url";
const { chromium } = createRequire(import.meta.url)("playwright");

const dist = fileURLToPath(new URL("../dist/", import.meta.url)), OUT = fileURLToPath(new URL("../src/social/", import.meta.url));
const TYPE = { ".html": "text/html", ".js": "text/javascript", ".css": "text/css", ".wasm": "application/wasm", ".png": "image/png", ".woff2": "font/woff2", ".svg": "image/svg+xml" };
const server = createServer((q, r) => { let p = new URL(q.url, "http://x").pathname; if (p.endsWith("/")) p += "index.html"; try { const b = readFileSync(dist + p); r.writeHead(200, { "content-type": TYPE[extname(p)] ?? "text/plain" }); r.end(b); } catch { r.writeHead(404); r.end(); } }).listen(0);
const at = `http://localhost:${server.address().port}/`;
mkdirSync(OUT, { recursive: true });
const browser = await chromium.launch({ args: ["--autoplay-policy=no-user-gesture-required"] });
const p = await browser.newPage({ viewport: { width: 1200, height: 630 } });
const save = async (name) => { await p.evaluate(() => document.fonts.ready); await p.screenshot({ path: `${OUT}${name}.jpg`, type: "jpeg", quality: 90 }); console.log(name, statSync(`${OUT}${name}.jpg`).size, "bytes"); };

// the front page: the name, and the FM-1 while it plays
await p.goto(at + "?skin=walnut-and-wire");
await p.waitForTimeout(1500);
await p.addStyleTag({ content: `
  .top, .intro, .rack, main > :not(.hero), footer, #dock, #dress, .skip { display: none !important; }
  body { overflow: hidden; }
  .hero { display: block; padding: 0; width: 1200px; height: 630px; overflow: hidden; }
  .hero h1 { position: absolute; left: 50px; top: 34px; margin: 0; font-size: 280px; line-height: .8; }
  .hero .fm1 { position: absolute; width: 760px; left: 404px; top: 262px; }
  .card { position: absolute; left: 50px; top: 300px; width: 330px; display: grid; gap: 22px; }
  .card b { font: 600 46px/1.04 Barlow; } .card span { font: 600 29px/1.2 Barlow; color: #33373d; }` });
await p.evaluate(() => { const c = document.createElement("div"); c.className = "card"; c.innerHTML = "<b>Turn the FM-1 into a groovebox</b><span>909, 808, two 303s.<br>Play it in your browser.</span>"; document.querySelector(".hero").append(c); document.querySelector("[data-scene=all]").click(); });
await p.waitForTimeout(6500);
await save("reborn-1");

const base = `<base href="${at}"><style>@font-face{font-family:Black;src:url(fonts/reborn-black.woff2)}@font-face{font-family:LvFat;src:url(fonts/level-fat.woff2)}@font-face{font-family:Summer;src:url(fonts/summer.woff2)}@font-face{font-family:Teeth;src:url(fonts/teeth.woff2)}
  @font-face{font-family:Barlow;font-weight:600;src:url(fonts/barlow-sc-semibold.woff2)}*{margin:0;box-sizing:border-box}body{width:1200px;height:630px;overflow:hidden;position:relative}img{image-rendering:pixelated;display:block}</style>`;
const page = async (html) => { await p.goto(at + "robots.txt"); await p.setContent(base + html); await p.waitForLoadState("networkidle"); };

// the online version: PLAY, a letter in each skin over that skin's screen
await page(`<style>
  body { display: grid; grid-template-columns: repeat(4, 300px); }
  div { position: relative; height: 562px; overflow: hidden; }
  i { position: absolute; font-style: normal; line-height: 1; white-space: pre; }
  p { position: absolute; left: 0; right: 0; bottom: 0; height: 68px; background: #15171a; color: #eee6cf; font: 600 38px/66px Barlow; text-align: center; }
  img { width: 300px; height: 300px; position: absolute; left: 0; bottom: 0; image-rendering: auto; }
  .w { background: #bfc4cc; color: #15171a; } .w i { font: 280px/1 Black; }
  .l { background: #061d11; color: #bdf5da; } .l i { font: 260px/1 LvFat; text-shadow: 10px 10px #30c07c; }
  .s { background: #ff2e93; color: #ffe500; } .s i { font: 240px/1 Summer; -webkit-text-stroke: 22px #120a18; paint-order: stroke; }
  .g { background: #8e93a8; color: #c9f73a; } .g i { font: 288px/1 Teeth; -webkit-text-stroke: 24px #0d0610; paint-order: stroke; }
</style><div class="w"><i>P</i><img src="img/live.png"></div><div class="l"><i>L</i><img src="img/lv/live.png"></div><div class="s"><i>A</i><img src="img/sm/live.png"></div><div class="g"><i>Y</i><img src="img/gr/live.png"></div><p>ReBorn-1 online: make a groove in your browser</p>`);
await p.evaluate(async () => {                                 // each letter's ink in the middle of its field, 300 x 262
  await document.fonts.ready;
  for (const e of document.querySelectorAll("i")) {
    const s = getComputedStyle(e), c = new OffscreenCanvas(600, 600).getContext("2d", { willReadFrequently: true });
    c.font = `${s.fontSize} ${s.fontFamily}`; c.fillText(e.textContent, 100, 450);
    const d = c.getImageData(0, 0, 600, 600).data; let l = 600, r = 0, t = 600, b = 0;
    for (let y = 0; y < 600; y++) for (let x = 0; x < 600; x++) if (d[(y * 600 + x) * 4 + 3] > 99) { l = Math.min(l, x); r = Math.max(r, x); t = Math.min(t, y); b = Math.max(b, y); }
    const m = c.measureText(e.textContent), base = (parseFloat(s.fontSize) - m.fontBoundingBoxAscent - m.fontBoundingBoxDescent) / 2 + m.fontBoundingBoxAscent;
    e.style.left = 150 - (l + r) / 2 + 100 + "px"; e.style.top = 131 - ((t + b) / 2 - 450) - base + "px";
  }
});
await save("play");

// the two manuals: a screen of the FM-1 as large as the card, and what it's about in the site's titles
const manual = (bg, ink, words, line, img) => page(`<style>
  body { background: ${bg}; color: ${ink}; }
  h1 { position: absolute; left: 50px; top: 52px; font: 120px/.9 Black; }
  p { position: absolute; left: 50px; bottom: 50px; width: 520px; font: 600 40px/1.12 Barlow; }
  div { position: absolute; right: 48px; top: 51px; padding: 24px; background: #08090a; border-radius: 20px; box-shadow: 0 0 0 3px #2a2d33, 0 14px 30px #0006; } img { width: 480px; height: 480px; }
</style><h1>${words}</h1><p>${line}</p><div><img src="${img}"></div>`);
await manual("#e3b52f", "#15171a", "TEN<br>STEPS<br>TO A<br>SONG", "The ReBorn-1 quick guide", "img/q-beat.png");
await save("guide");
await manual("#29251e", "#eee6cf", "EVERY<br>KNOB<br>AND<br>KEY", "The full ReBorn-1 manual", "img/fx.png");
await save("manual");
// the videos: the still of one, under what the page is for
await page(`<style>
  body { background: #15171a; color: #eee6cf; }
  h1 { position: absolute; left: 50px; top: 44px; font: 120px/.9 Black; }
  p { position: absolute; left: 50px; bottom: 44px; width: 300px; font: 600 40px/1.12 Barlow; }
  img { position: absolute; left: 392px; top: 176px; width: 960px; height: 540px; border-radius: 12px 0 0 0; box-shadow: 0 0 0 3px #3a3e45; image-rendering: auto; }
</style><h1>WATCH AND PLAY</h1><p>ReBorn-1 in short videos, button by button</p><img src="manual/films/play-an-arpeggio.jpg">`);
await save("watch");
// the control page: its picture for the front page and the manual (img/control.jpg), and its card
await p.setViewportSize({ width: 1280, height: 800 });
await p.goto(at + "control/", { waitUntil: "networkidle" });
await p.addStyleTag({ content: ".say.top { display: none !important; }" });
await p.waitForTimeout(700);
writeFileSync(dist + "img/control.jpg", await p.screenshot({ path: `${OUT}../img/control.jpg`, type: "jpeg", quality: 82 }));
await p.setViewportSize({ width: 1200, height: 630 });
await page(`<style>
  body { background: #15171a; color: #eee6cf; }
  h1 { position: absolute; left: 50px; top: 52px; font: 120px/.9 Black; }
  p { position: absolute; left: 50px; bottom: 50px; width: 400px; font: 600 40px/1.12 Barlow; }
  img { position: absolute; left: 560px; top: 60px; width: 960px; height: 600px; border-radius: 12px 0 0 0; box-shadow: 0 0 0 3px #3a3e45; image-rendering: auto; }
</style><h1>ALL OF<br>IT IN<br>REACH</h1><p>Control your FM-1 from a phone, tablet or computer</p><img src="img/control.jpg">`);
await save("control");
await browser.close();
server.close();
