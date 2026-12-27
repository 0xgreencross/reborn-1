// The pictures on the page: each interface's main screen, its four stills and its numerals.
import fs from 'node:fs'; import os from 'node:os'; import path from 'node:path'; import { execFileSync } from 'node:child_process'; import { Px, W, H } from './core/px.js'; import { Model } from './core/model.js'; import { png } from './png.js';
const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'px3-')); fs.mkdirSync('page/img', { recursive: true });
for (const id of ['lv', 'sm', 'gr']) {
  const P = (await import(`./proposals/${id}.js`)).default, shots = [['live', 'play\nwait 3300'], ...P.stills.map(([, s], i) => ['s' + (i + 1), s])];
  for (const [n, s] of shots) { fs.writeFileSync(`${tmp}/q.txt`, `${s}\nshot ${n}`); execFileSync('node', ['shot.js', id, `${tmp}/q.txt`, tmp]); fs.copyFileSync(`${tmp}/${n}.png`, `page/img/${id}-${n}.png`); }
  const g = new Px(); P.specimen(g, new Model()); fs.writeFileSync(`page/img/${id}-zero.png`, png(W * 3, H * 3, (x, y) => g.b[((y / 3) | 0) * W + ((x / 3) | 0)]));
}
