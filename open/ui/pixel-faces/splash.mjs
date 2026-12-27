// node splash.mjs <id> <out dir> [colour]     the start-up splash: 25 frames a second, 3.0 s plus the first screen held. Writes frames.rgb (240 x 240) and sheet.png
import fs from 'node:fs'; import { Px, W, H } from './core/px.js'; import { png } from './png.js'; import { Model } from './core/model.js';
const [id, out, hue] = process.argv.slice(2), P = (await import('./proposals/' + id + '.js')).default; fs.mkdirSync(out, { recursive: true });
const S = new Model(), g = new Px(), ui = P.init(S) || {}; if (hue) ui.hue = +hue; S.tick(0.001);
const F = [], fd = fs.openSync(out + '/frames.rgb', 'w'), rgb = Buffer.alloc(W * H * 3); let ch = 0, peak = 0;
for (let f = 0; f <= 75; f++) { P.splash(g, S, ui, f / 25); F.push(g.b.slice()); if (f) { let n = 0; for (let i = 0; i < W * H; i++) if (F[f - 1][i] !== g.b[i]) n++; ch += n; peak = Math.max(peak, n); } for (let i = 0; i < W * H; i++) { const c = g.b[i], r = c >> 11, q = (c >> 5) & 63, b = c & 31; rgb[i * 3] = (r << 3) | (r >> 2); rgb[i * 3 + 1] = (q << 2) | (q >> 4); rgb[i * 3 + 2] = (b << 3) | (b >> 2); } fs.writeSync(fd, rgb); }
P.frame(g, S, ui, 0); let d = 0; for (let i = 0; i < W * H; i++) if (g.b[i] !== F[75][i]) d++;
const n = 8, at = Array.from({ length: 40 }, (_, k) => Math.min(75, Math.round(k * 75 / 39))), G = 6; fs.writeFileSync(out + '/sheet.png', png(n * (W + G), 5 * (H + G), (x, y) => { const a = Math.floor(x / (W + G)), b = Math.floor(y / (H + G)), i = x - a * (W + G), j = y - b * (H + G); return i < W && j < H ? F[at[b * n + a]][j * W + i] : 0x4208; }));
console.log(`${id}: mean ${(100 * ch / 75 / W / H).toFixed(1)} % of the screen changes a frame, peak ${(100 * peak / W / H).toFixed(1)} %; last frame differs from the first screen in ${d} pixels`);
