// SPDX-License-Identifier: GPL-3.0-only
// The FM-1's screen at many sizes: a line one pixel wide must show wherever it is, across and down.
import { createRequire } from "node:module";
import { readFileSync } from "node:fs";
const { chromium } = createRequire(import.meta.url)("playwright");
const code = readFileSync(new URL("../src/screen.js", import.meta.url), "utf8").replace("export function", "function");
const browser = await chromium.launch();
let bad = 0;
for (const dpr of [1, 1.25, 2, 3]) {
  const page = await browser.newPage({ deviceScaleFactor: dpr });
  await page.setContent("<body></body>");
  await page.addScriptTag({ content: code });
  for (const css of [86, 130, 161, 197, 214, 235, 246, 302, 411]) {
    const worst = await page.evaluate(({ css }) => {
      const box = document.createElement("div"), canvas = document.createElement("canvas"), src = document.createElement("canvas");
      box.style.cssText = `width:${css}px;height:${css}px`;
      box.append(canvas);
      document.body.replaceChildren(box);
      src.width = src.height = 240;
      const s = src.getContext("2d"), put = screenOn(canvas, box);
      let low = 255;
      for (let i = 0; i < 240; i += 3) for (const down of [0, 1]) {
        s.fillStyle = "#000"; s.fillRect(0, 0, 240, 240);
        s.fillStyle = "#fff"; down ? s.fillRect(0, i, 240, 1) : s.fillRect(i, 0, 1, 240);
        put(src);
        const d = canvas.width, p = canvas.getContext("2d").getImageData(down ? d >> 1 : 0, down ? 0 : d >> 1, down ? 1 : d, down ? d : 1).data;
        let top = 0;
        for (let k = 0; k < p.length; k += 4) top = Math.max(top, p[k]);
        low = Math.min(low, top);
      }
      return { low, d: canvas.width };
    }, { css });
    const want = worst.d < 120 ? 100 : 120;
    if (worst.low < want) { bad++; console.log(`FAIL ${css} px at ${dpr}x (${worst.d}): faintest line ${worst.low}`); }
    else console.log(`ok   ${css} px at ${dpr}x (${worst.d}): faintest line ${worst.low}`);
  }
  await page.close();
}
await browser.close();
console.log(bad ? `${bad} FAILED` : "all ok");
process.exit(bad ? 1 : 0);
