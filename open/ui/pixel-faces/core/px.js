// The drawing kit: a 240 x 240 RGB565 screen with only what the FM-1 can do cheaply.
export const W = 240, H = 240;
export const rgb = (r, g, b) => ((r & 0xf8) << 8) | ((g & 0xfc) << 3) | (b >> 3);
export const hex = (s) => { const n = parseInt(s.replace('#', ''), 16); return rgb(n >> 16, (n >> 8) & 255, n & 255); };
export const un = (c) => [((c >> 11) * 255 / 31) | 0, (((c >> 5) & 63) * 255 / 63) | 0, ((c & 31) * 255 / 31) | 0];
export const mix = (a, b, t) => {          // t 0..1: a to b
  const p = un(a), q = un(b); return rgb(...p.map((v, i) => Math.round(v + (q[i] - v) * t)));
};
const BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];

export class Px {
  constructor() { this.b = new Uint16Array(W * H); this.noclip(); }
  clip(x, y, w, h) { this.cx0 = Math.max(0, x | 0); this.cy0 = Math.max(0, y | 0); this.cx1 = Math.min(W, (x + w) | 0); this.cy1 = Math.min(H, (y + h) | 0); }
  noclip() { this.cx0 = this.cy0 = 0; this.cx1 = W; this.cy1 = H; }
  cls(c = 0) { this.b.fill(c); }
  px(x, y, c) { x |= 0; y |= 0; if (x >= this.cx0 && x < this.cx1 && y >= this.cy0 && y < this.cy1) this.b[y * W + x] = c; }
  get(x, y) { return this.b[(y | 0) * W + (x | 0)]; }
  bl(x, y, c, a) {                         // blend, a 0..1 (edges only: anti-aliasing)
    if (a <= 0) return; x |= 0; y |= 0;
    if (x < this.cx0 || x >= this.cx1 || y < this.cy0 || y >= this.cy1) return;
    const i = y * W + x; this.b[i] = a >= 1 ? c : mix(this.b[i], c, a);
  }
  // c: a colour, or a function (x, y) => colour or -1 for "leave" (patterns, dithers, gradients)
  rect(x, y, w, h, c) {
    const x0 = Math.max(this.cx0, Math.round(x)), x1 = Math.min(this.cx1, Math.round(x + w));
    const y0 = Math.max(this.cy0, Math.round(y)), y1 = Math.min(this.cy1, Math.round(y + h));
    const f = typeof c === 'function';
    for (let j = y0; j < y1; j++) for (let i = x0; i < x1; i++) { const v = f ? c(i, j) : c; if (v >= 0) this.b[j * W + i] = v; }
  }
  frame(x, y, w, h, c, t = 1) { this.rect(x, y, w, t, c); this.rect(x, y + h - t, w, t, c); this.rect(x, y + t, t, h - 2 * t, c); this.rect(x + w - t, y + t, t, h - 2 * t, c); }
  // filled polygon [[x,y],...], even-odd; aa: smooth edges (4 x 4 samples), else hard pixels
  poly(pts, c, aa = false) {
    let y0 = 1e9, y1 = -1e9; for (const p of pts) { y0 = Math.min(y0, p[1]); y1 = Math.max(y1, p[1]); }
    y0 = Math.max(this.cy0, Math.floor(y0)); y1 = Math.min(this.cy1, Math.ceil(y1));
    const N = aa ? 4 : 1, f = typeof c === 'function', cov = new Float32Array(W);
    for (let y = y0; y < y1; y++) {
      cov.fill(0); let any = 0;
      for (let s = 0; s < N; s++) {
        const sy = y + (s + 0.5) / N, xs = [];
        for (let i = 0, n = pts.length; i < n; i++) {
          const a = pts[i], b = pts[(i + 1) % n];
          if ((a[1] <= sy) !== (b[1] <= sy)) xs.push(a[0] + (sy - a[1]) * (b[0] - a[0]) / (b[1] - a[1]));
        }
        xs.sort((p, q) => p - q);
        for (let k = 0; k + 1 < xs.length; k += 2) {
          if (!aa) { for (let x = Math.max(0, Math.ceil(xs[k] - 0.5)); x < Math.min(W, Math.ceil(xs[k + 1] - 0.5)); x++) { cov[x] = 1; any = 1; } }
          else {
            const l = Math.max(0, xs[k]), r = Math.min(W, xs[k + 1]); if (r <= l) continue; any = 1;
            for (let x = Math.floor(l); x < Math.min(W, Math.ceil(r)); x++) cov[x] += (Math.min(r, x + 1) - Math.max(l, x)) / N;
          }
        }
      }
      if (any) for (let x = this.cx0; x < this.cx1; x++) if (cov[x] > 0.02) { const v = f ? c(x, y) : c; if (v >= 0) this.bl(x, y, v, cov[x] > 0.98 ? 1 : cov[x]); }
    }
  }
  line(x0, y0, x1, y1, c, w = 1, aa = false) {
    if (w <= 1 && !aa) {
      x0 = Math.round(x0); y0 = Math.round(y0); x1 = Math.round(x1); y1 = Math.round(y1);
      const dx = Math.abs(x1 - x0), dy = -Math.abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1; let e = dx + dy;
      for (;;) { this.px(x0, y0, c); if (x0 === x1 && y0 === y1) break; const q = 2 * e; if (q >= dy) { e += dy; x0 += sx; } if (q <= dx) { e += dx; y0 += sy; } }
      return;
    }
    const l = Math.hypot(x1 - x0, y1 - y0) || 1, nx = -(y1 - y0) / l * w / 2, ny = (x1 - x0) / l * w / 2;
    this.poly([[x0 + nx, y0 + ny], [x1 + nx, y1 + ny], [x1 - nx, y1 - ny], [x0 - nx, y0 - ny]], c, aa);
  }
  path(pts, c, w = 1, aa = false) { for (let i = 1; i < pts.length; i++) { this.line(...pts[i - 1], ...pts[i], c, w, aa); if (w > 2 && i < pts.length - 1) this.disc(pts[i][0], pts[i][1], w / 2, c, aa); } }
  disc(x, y, r, c, aa = false) { this.ring(x, y, r, 0, c, aa); }
  // ring from radius r in to ri; a0..a1 in turns, clockwise from 12 o'clock (omit: whole)
  ring(x, y, r, ri, c, aa = false, a0 = 0, a1 = 1) {
    const f = typeof c === 'function', part = a1 - a0 < 1;
    for (let j = Math.floor(y - r - 1); j <= y + r + 1; j++) for (let i = Math.floor(x - r - 1); i <= x + r + 1; i++) {
      const dx = i + 0.5 - x, dy = j + 0.5 - y, d = Math.hypot(dx, dy);
      let a = Math.min(r + 0.5 - d, ri > 0 ? d - ri + 0.5 : 1); if (!aa) a = a >= 0.5 ? 1 : 0;
      if (a <= 0) continue;
      if (part) { let t = Math.atan2(dx, -dy) / 6.283185; t = ((t - a0) % 1 + 1) % 1; if (t > a1 - a0) continue; }
      const v = f ? c(i, j) : c; if (v >= 0) this.bl(i, j, v, Math.min(1, a));
    }
  }
  rrect(x, y, w, h, r, c, aa = false) {
    r = Math.min(r, w / 2, h / 2); this.rect(x + r, y, w - 2 * r, h, c); this.rect(x, y + r, r, h - 2 * r, c); this.rect(x + w - r, y + r, r, h - 2 * r, c);
    const o = [this.cx0, this.cy0, this.cx1, this.cy1], q = (a, b, cx, cy) => {
      this.cx0 = Math.max(o[0], Math.round(a)); this.cy0 = Math.max(o[1], Math.round(b)); this.cx1 = Math.min(o[2], Math.round(a + r)); this.cy1 = Math.min(o[3], Math.round(b + r));
      if (this.cx1 > this.cx0 && this.cy1 > this.cy0) this.disc(cx, cy, r, c, aa); [this.cx0, this.cy0, this.cx1, this.cy1] = o;
    };
    q(x, y, x + r, y + r); q(x + w - r, y, x + w - r, y + r); q(x, y + h - r, x + r, y + h - r); q(x + w - r, y + h - r, x + w - r, y + h - r);
  }
  invert(x, y, w, h, a, b) { for (let j = Math.max(0, y | 0); j < Math.min(H, y + h); j++) for (let i = Math.max(0, x | 0); i < Math.min(W, x + w); i++) { const k = j * W + i; this.b[k] = this.b[k] === a ? b : this.b[k] === b ? a : this.b[k]; } }
  // sprite: array of strings, pal maps a character to a colour ('.' and ' ' are clear)
  spr(x, y, rows, pal, s = 1) { rows.forEach((r, j) => { for (let i = 0; i < r.length; i++) { const c = pal[r[i]]; if (c !== undefined) this.rect(x + i * s, y + j * s, s, s, c); } }); }
  // text in a font made by font(): returns the x after it. align: 0 left, 0.5 centre, 1 right
  text(x, y, str, fnt, c, { s = 1, align = 0, gap = fnt.gap } = {}) {
    str = String(str); x = Math.round(x - this.tw(str, fnt, { s, gap }) * align); y = Math.round(y);
    const f = typeof c === 'function';
    for (const ch of str) {
      const g = fnt.g[ch] || fnt.g[ch.toUpperCase()] || fnt.g['?'];
      if (!g) { x += (fnt.sp + gap) * s; continue; }
      g.forEach((r, j) => { for (let i = 0; i < r.length; i++) if (r[i] === '#') { f ? this.rect(x + i * s, y + j * s, s, s, c) : this.rect(x + i * s, y + j * s, s, s, c); } });
      x += (g[0].length + gap) * s;
    }
    return x - gap * s;
  }
  tw(str, fnt, { s = 1, gap = fnt.gap } = {}) { let w = 0; for (const ch of String(str)) { const g = fnt.g[ch] || fnt.g[ch.toUpperCase()] || fnt.g['?']; w += ((g ? g[0].length : fnt.sp) + gap) * s; } return w ? w - gap * s : 0; }
}
// a font from drawn glyphs: { 'A': ['.##.', '#..#', ...], ... } (rows of '#' and '.'); any width per glyph
export const font = (g, { gap = 1, sp = 3 } = {}) => {
  const o = {}; for (const k in g) o[k] = typeof g[k] === 'string' ? g[k].trim().split(/\s+/) : g[k]; if (!o[' ']) o[' '] = Array(Object.values(o)[0].length).fill('.'.repeat(sp)); return { g: o, gap, sp, h: Object.values(o)[0].length };
};
// a font from strokes: draw(px, ch) paints a glyph in colour 1 into a cell w x h at 0,0; it is read back as 1-bit rows (big numerals without typing pixels)
export const fontFrom = (chars, w, h, draw, opt = {}) => {
  const g = {}; for (const ch of chars) { const p = new Px(); const cw = draw(p, ch) || w; g[ch] = Array.from({ length: h }, (_, y) => Array.from({ length: cw }, (_, x) => (p.get(x, y) ? '#' : '.')).join('')); }
  return font(g, opt);
};
// ordered-dither fill for rect/poly/disc: level 0..16 of a over b (b -1: clear). Locked to the screen, so it doesn't crawl.
export const dither = (level, a, b = -1) => (x, y) => (BAYER[(y & 3) * 4 + (x & 3)] < level ? a : b);
export const vgrad = (y0, y1, a, b) => { const n = Math.max(1, y1 - y0 - 1), t = []; for (let i = 0; i <= n; i++) t.push(mix(a, b, i / n)); return (x, y) => t[Math.max(0, Math.min(n, y - y0))]; };
export const ease = (cur, to, dt, ms = 80) => { const v = cur + (to - cur) * (1 - Math.exp(-dt / ms)); return Math.abs(v - to) < 0.004 ? to : v; };
export const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
