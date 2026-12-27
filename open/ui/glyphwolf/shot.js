// node shot.js <id> <script file> <out dir>     renders a proposal's screens to PNG (x3) and measures what changes.
// Script, one command a line (# comments):  play | press BTN | hold BTN | let BTN | key w4 | hold w4 | let w4 | turn K1 5 | wait 500 | shot name | sheet
import fs from 'node:fs'; import zlib from 'node:zlib'; import { Px, un, W, H } from './core/px.js'; import { Model } from './core/model.js';
const [id, script, out] = process.argv.slice(2); const P = (await import('./proposals/' + id + '.js')).default; fs.mkdirSync(out, { recursive: true });
const crcT = Array.from({ length: 256 }, (_, n) => { for (let k = 0; k < 8; k++) n = n & 1 ? 0xedb88320 ^ (n >>> 1) : n >>> 1; return n >>> 0; });
const crc = (b) => { let c = ~0; for (const x of b) c = crcT[(c ^ x) & 255] ^ (c >>> 8); return ~c >>> 0; };
const chunk = (t, d) => { const b = Buffer.concat([Buffer.from(t), d]), l = Buffer.alloc(4), c = Buffer.alloc(4); l.writeUInt32BE(d.length); c.writeUInt32BE(crc(b)); return Buffer.concat([l, b, c]); };
export const png = (w, h, get) => { const r = Buffer.alloc((w * 3 + 1) * h); for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const c = un(get(x, y)), o = y * (w * 3 + 1) + 1 + x * 3; r[o] = c[0]; r[o + 1] = c[1]; r[o + 2] = c[2]; } const i = Buffer.alloc(13); i.writeUInt32BE(w); i.writeUInt32BE(h, 4); i[8] = 8; i[9] = 2; return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', i), chunk('IDAT', zlib.deflateSync(r)), chunk('IEND', Buffer.alloc(0))]); };
const S = new Model(), g = new Px(), ui = P.init ? P.init(S) || {} : {}, FR = 50; let prev = null, ch = 0, fr = 0, peak = 0, ms = 0; const shots = [];
const frame = (dt = FR) => { S.tick(dt); const a = performance.now(); P.frame(g, S, ui, dt); ms += performance.now() - a; if (prev) { let n = 0; for (let i = 0; i < W * H; i++) if (prev[i] !== g.b[i]) n++; ch += n; peak = Math.max(peak, n); fr++; } prev = g.b.slice(); };
const ev = (n, down) => { const m = /^([wb])(\d+)$/.exec(n); if (m) { S.held[m[1]][down ? 'add' : 'delete'](+m[2]); P.key?.(m[1], +m[2], down, S, ui); } else { S.held.btn[down ? 'add' : 'delete'](n); P.btn?.(n, down, S, ui); } };
frame();
for (const l of fs.readFileSync(script, 'utf8').split('\n')) {
  const [c, a, b] = l.replace(/#.*/, '').trim().split(/\s+/); if (!c) continue;
  if (c === 'play') { ev('PLAY', true); frame(); ev('PLAY', false); } else if (c === 'press' || c === 'key') { ev(a, true); frame(); ev(a, false); frame(); } else if (c === 'hold') { ev(a, true); frame(); } else if (c === 'let') { ev(a, false); frame(); }
  else if (c === 'turn') { for (let i = 0; i < Math.abs(+b); i++) P.turn?.(a, Math.sign(+b), S, ui); frame(); } else if (c === 'wait') { for (let t = 0; t < +a; t += FR) frame(); }
  else if (c === 'reset') { ch = fr = peak = 0; } else if (c === 'stat') { console.log(`${a || ''} changed per frame: mean ${(100 * ch / fr / W / H).toFixed(1)} %, peak ${(100 * peak / W / H).toFixed(1)} % over ${fr} frames`); ch = fr = peak = 0; }
  else if (c === 'shot') { shots.push([a, g.b.slice()]); fs.writeFileSync(`${out}/${a}.png`, png(W * 3, H * 3, (x, y) => g.b[((y / 3) | 0) * W + ((x / 3) | 0)])); fs.writeFileSync(`${out}/${a}.1x.png`, png(W, H, (x, y) => g.b[y * W + x])); } else if (c !== 'sheet') console.log('? ' + l);
}
if (shots.length) { const n = Math.min(4, shots.length), r = Math.ceil(shots.length / n), G = 12, w = n * (W * 2 + G) + G, h = r * (H * 2 + G) + G; fs.writeFileSync(`${out}/sheet.png`, png(w, h, (x, y) => { const cx = Math.floor((x - G) / (W * 2 + G)), cy = Math.floor((y - G) / (H * 2 + G)), px = (x - G - cx * (W * 2 + G)) >> 1, py = (y - G - cy * (H * 2 + G)) >> 1, s = shots[cy * n + cx]; return x < G || y < G || cx >= n || !s || px >= W || py >= H || px < 0 || py < 0 ? 0x4208 : s[1][py * W + px]; })); console.log(`${out}/sheet.png: ${shots.map((s) => s[0]).join(', ')}`); }
console.log(`all: mean ${(100 * ch / Math.max(1, fr) / W / H).toFixed(1)} % changed, ${(ms / Math.max(1, fr)).toFixed(1)} ms a frame here`);
