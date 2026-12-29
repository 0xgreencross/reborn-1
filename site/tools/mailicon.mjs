// SPDX-License-Identifier: GPL-3.0-only
// The mail page's icons, an envelope on the key of ReBorn-1's own icon:  node tools/mailicon.mjs
import { writeFileSync } from "node:fs";
import { createRequire } from "node:module";
const { chromium } = createRequire(import.meta.url)("playwright");
const INK = ["", "", "", "", "..############..", "..##........##..", "..#.#......#.#..", "..#..#....#..#..", "..#...#..#...#..", "..#....##....#..", "..#..........#..", "..############..", "", "", "", ""];
const px = (x, y, w, h = 1) => `M${x} ${y}h${w}v${h}h-${w}z`, ink = INK.flatMap((r, y) => [...r].map((c, x) => (c === "#" ? px(x, y, 1) : ""))).join("");
const svg = (full) => `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" shape-rendering="crispEdges">` +
  (full ? `<path fill="#ff9322" d="${px(0, 0, 16, 16)}"/>` : `<path fill="#ffe9c9" d="${px(1, 0, 14)}"/><path fill="#ff9322" d="${px(0, 1, 16, 13)}"/><path fill="#b9520f" d="${px(0, 14, 16)}${px(1, 15, 14)}"/>`) +
  `<path fill="#fff6e6" d="${px(2, 4, 12, 8)}"/><path fill="#15171a" d="${ink}"/><path fill="#e02410" d="${px(6, 2, 4)}"/></svg>`;
const out = new URL("../netlify/public/mail/", import.meta.url), b = await chromium.launch();
writeFileSync(new URL("icon.svg", out), svg(false));
for (const [name, size, full] of [["apple-touch-icon.png", 180, true], ["icon-32.png", 32, false]]) {
  const p = await b.newPage({ viewport: { width: size, height: size } });
  await p.setContent(`<style>body{margin:0}svg{display:block;width:${size}px}</style>${svg(full)}`);
  writeFileSync(new URL(name, out), await p.screenshot({ omitBackground: !full }));
}
await b.close();
