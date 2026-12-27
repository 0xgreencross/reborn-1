// ReBorn-1 on-device UI mock renderer (240x240, ST7789).
// Every primitive here maps to a small C routine in gfx.c (rect, vertical gradient, AA disc,
// arc, 7-segment digit, bitmap text from the fonts the firmware already has). No bitmaps:
// the rack look is all procedural, so it costs code, not flash for art.
'use strict';

const W = 240, H = 240;
const PART = { // part colours, as X0X already uses them
  909: '#ff9628', 808: '#ff4840', A: '#82f05a', B: '#46cdff', BRK: '#d678ff', MIX: '#f2d16b', FX: '#7fb8ff',
};
const F = (px, w = 600) => `${w} ${px}px "Barlow SC"`;

function mk(ctx) {
  const g = {
    ctx,
    rect(x, y, w, h, c) { ctx.fillStyle = c; ctx.fillRect(x, y, w, h); },
    vgrad(x, y, w, h, c0, c1) { // per-row lerp in C
      const gr = ctx.createLinearGradient(0, y, 0, y + h); gr.addColorStop(0, c0); gr.addColorStop(1, c1);
      ctx.fillStyle = gr; ctx.fillRect(x, y, w, h);
    },
    frame(x, y, w, h, c) { ctx.strokeStyle = c; ctx.lineWidth = 1; ctx.strokeRect(x + .5, y + .5, w - 1, h - 1); },
    bevel(x, y, w, h, hi, lo) { g.rect(x, y, w, 1, hi); g.rect(x, y, 1, h, hi); g.rect(x, y + h - 1, w, 1, lo); g.rect(x + w - 1, y, 1, h, lo); },
    disc(x, y, r, c) { ctx.fillStyle = c; ctx.beginPath(); ctx.arc(x, y, r, 0, 7); ctx.fill(); },
    ring(x, y, r, c, lw = 1) { ctx.strokeStyle = c; ctx.lineWidth = lw; ctx.beginPath(); ctx.arc(x, y, r, 0, 7); ctx.stroke(); },
    arc(x, y, r, a0, a1, c, lw = 2) { ctx.strokeStyle = c; ctx.lineWidth = lw; ctx.lineCap = 'butt'; ctx.beginPath(); ctx.arc(x, y, r, a0, a1); ctx.stroke(); },
    line(x0, y0, x1, y1, c, lw = 1) { ctx.strokeStyle = c; ctx.lineWidth = lw; ctx.lineCap = 'round'; ctx.beginPath(); ctx.moveTo(x0, y0); ctx.lineTo(x1, y1); ctx.stroke(); },
    text(s, x, y, font, c, align = 'left') { ctx.font = font; ctx.fillStyle = c; ctx.textAlign = align; ctx.textBaseline = 'alphabetic'; ctx.fillText(s, x, y); },
    tw(s, font) { ctx.font = font; return ctx.measureText(s).width; },
  };
  return g;
}

// ---- rack parts ---------------------------------------------------------------------------
function screw(g, x, y) {
  g.disc(x, y, 2.6, '#0d0e10'); g.disc(x - .3, y - .3, 2.1, '#8a8f96'); g.disc(x, y, 1.2, '#5a5f66');
  g.line(x - 1.5, y + 1.5, x + 1.5, y - 1.5, '#2a2d31', 0.9);
}
function rails(g, y0, y1) { // rack ears, left and right, with screw holes every unit
  for (const x of [0, 232]) {
    g.vgrad(x, y0, 8, y1 - y0, '#3a3d42', '#26282c');
    g.rect(x + (x ? 0 : 7), y0, 1, y1 - y0, '#121315');
    for (let y = y0 + 6; y < y1 - 3; y += 12) { g.rect(x + 2, y - 2, 4, 5, '#101113'); g.rect(x + 2, y - 2, 4, 1, '#050506'); }
  }
}
// 7-segment LED digits (C: 7 rects per digit)
const SEG = { 0: 'abcdef', 1: 'bc', 2: 'abdeg', 3: 'abcdg', 4: 'bcfg', 5: 'acdfg', 6: 'acdefg', 7: 'abc', 8: 'abcdefg', 9: 'abcdfg', P: 'abefg', '-': 'g', ' ': '', A: 'abcefg', b: 'cdefg' };
function seg7(g, s, x, y, h, on, off) {
  const w = Math.round(h * 0.55), t = Math.max(1, Math.round(h / 8));
  for (const ch of s) {
    if (ch === '.') { g.rect(x - 2, y + h - t, t, t, on); continue; }
    const set = SEG[ch] || '';
    const segs = { a: [t, 0, w - 2 * t, t], b: [w - t, t, t, h / 2 - t], c: [w - t, h / 2, t, h / 2 - t], d: [t, h - t, w - 2 * t, t], e: [0, h / 2, t, h / 2 - t], f: [0, t, t, h / 2 - t], g: [t, h / 2 - t / 2, w - 2 * t, t] };
    for (const k in segs) { const [a, b, c, d] = segs[k]; g.rect(x + a, y + b, c, d, set.includes(k) ? on : off); }
    x += w + t + 2;
  }
  return x;
}
function led(g, x, y, on, col, r = 2) {
  if (on) { g.disc(x, y, r + 1.6, col + '40'); g.disc(x, y, r, col); g.disc(x - r / 3, y - r / 3, r / 3, '#ffffffb0'); }
  else { g.disc(x, y, r, '#1a1210'); g.ring(x, y, r, '#00000080'); }
}
// knob: shaded cap, pointer, value arc. a = 0..1
function knob(g, x, y, r, v, opt = {}) {
  const a0 = Math.PI * 0.75, a1 = Math.PI * 2.25, a = a0 + (a1 - a0) * v;
  const acc = opt.acc || '#fff';
  if (opt.ring !== false) {
    g.arc(x, y, r + 3, a0, a1, '#00000070', 2);
    g.arc(x, y, r + 3, a0, a, opt.active ? acc : (opt.dimArc || '#ffffff50'), 2);
  }
  g.disc(x, y + 1, r, '#00000080');
  const cap = opt.cap || '#2b2d31';
  const gr = g.ctx.createRadialGradient(x - r * .35, y - r * .45, r * .1, x, y, r);
  gr.addColorStop(0, opt.capHi || '#5d6168'); gr.addColorStop(1, cap);
  g.ctx.fillStyle = gr; g.ctx.beginPath(); g.ctx.arc(x, y, r, 0, 7); g.ctx.fill();
  g.ring(x, y, r - .5, '#00000090');
  g.line(x + Math.cos(a) * r * .25, y + Math.sin(a) * r * .25, x + Math.cos(a) * (r - 1.5), y + Math.sin(a) * (r - 1.5), opt.ptr || '#f4f4f4', r > 8 ? 2 : 1.4);
  if (opt.num) { // which encoder (1-4) drives it
    g.disc(x + r + 1, y - r - 1, 4, acc); g.text(String(opt.num), x + r + 1, y - r + 2, F(7, 700), '#111', 'center');
  }
}
function plate(g, x, y, w, h, top, bot, opt = {}) { // module faceplate
  g.vgrad(x, y, w, h, top, bot);
  g.bevel(x, y, w, h, opt.hi || '#ffffff30', opt.lo || '#00000080');
  if (opt.screws !== false) { screw(g, x + 5, y + 5); screw(g, x + w - 6, y + 5); if (h > 30) { screw(g, x + 5, y + h - 6); screw(g, x + w - 6, y + h - 6); } }
}
function brushed(g, x, y, w, h, seed = 1) { // a few faint horizontal streaks (C: per-row tint table)
  let s = seed;
  for (let i = 0; i < h; i++) { s = (s * 1103515245 + 12345) & 0x7fffffff; const a = (s % 9) / 255; g.rect(x, y + i, w, 1, `rgba(255,255,255,${a})`); }
}
// header: transport strip (all screens)
function header(g, st) {
  g.vgrad(0, 0, W, 20, '#18191c', '#0c0d0f'); g.rect(0, 19, W, 1, '#000');
  // part chip
  const chipW = g.tw(st.chip, F(12, 700)) + 10;
  g.rect(3, 3, chipW, 14, st.chipCol); g.text(st.chip, 8, 14.5, F(12, 700), '#0b0b0b');
  if (st.sub) g.text(st.sub, 8 + chipW, 14.5, F(11, 600), '#9a9ca3');
  // LED window: pattern + tempo
  const lx = 132; g.rect(lx, 2, 78, 16, '#120605'); g.frame(lx, 2, 78, 16, '#000');
  g.text('P', lx + 4, 14, F(9, 700), '#8a3a2e'); seg7(g, st.pat, lx + 11, 4, 12, '#ff3b22', '#2a0d09');
  seg7(g, st.bpm, lx + 38, 4, 12, '#ff3b22', '#2a0d09'); g.text('BPM', lx + 76, 15, F(6, 700), '#8a3a2e', 'right');
  // transport
  if (st.play) { g.ctx.fillStyle = '#5be36a'; g.ctx.beginPath(); g.ctx.moveTo(216, 5); g.ctx.lineTo(225, 10); g.ctx.lineTo(216, 15); g.ctx.fill(); }
  else g.rect(216, 6, 8, 8, '#8a8c92');
  led(g, 232, 10, st.rec, '#ff3030', 3);
}
function knobStrip(g, y, items, title, acc) { // bottom strip: KNOB 1-4, rack-styled
  plate(g, 0, y, W, H - y, '#2a2c30', '#1b1c1f', { screws: false });
  g.rect(0, y, W, 12, '#0e0f11'); g.rect(0, y + 12, W, 1, '#000');
  g.rect(4, y + 3, 3, 6, acc); g.text(title, 10, y + 10, F(9, 700), acc);
  items.forEach((it, i) => {
    const x = i * 60, cy = y + 33;
    if (i) g.rect(x, y + 16, 1, H - y - 20, '#00000080');
    knob(g, x + 15, cy, 9, it.v, { acc, active: true, num: i + 1 });
    g.text(it.n, x + 30, cy - 4, F(9, 600), '#a9abb1');
    g.text(it.t, x + 30, cy + 10, F(13, 700), acc);
  });
}

// ---- screens --------------------------------------------------------------------------------
const STEPS = {
  909: [1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1],
  808: [1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0],
  A: [1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0],
  B: [1, 1, 0, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 0, 1, 1],
  BRK: [1, 0, 1, 0, 1, 0, 1, 1, 1, 0, 1, 0, 1, 0, 1, 1],
};
const PLAYHEAD = 6;

function scrRack(g, opt = {}) {
  header(g, { chip: 'RACK', chipCol: '#d9dbe0', pat: '01', bpm: '125', play: true });
  rails(g, 20, 181);
  const units = [
    { k: 'MIX', name: 'MIXER', sub: '6 CH + BUS COMP', top: '#353a42', bot: '#23272d', lab: '#e8e2cc' },
    { k: 'A', name: '303 A', sub: 'BASS', top: '#c9ccd1', bot: '#9da1a7', lab: '#1d1f22', dark: true },
    { k: 'B', name: '303 B', sub: 'BASS', top: '#c3c6cc', bot: '#969aa0', lab: '#1d1f22', dark: true },
    { k: '808', name: '808', sub: 'RHYTHM', top: '#34302c', bot: '#1f1c1a', lab: '#f0e6d0' },
    { k: '909', name: '909', sub: 'RHYTHM', top: '#a19d96', bot: '#7c7973', lab: '#1d1f22', dark: true },
    { k: 'BRK', name: 'BREAK', sub: 'SLICER', top: '#2e2838', bot: '#1d1924', lab: '#eadcff' },
    { k: 'FX', name: 'FX RACK', sub: '4 SENDS', top: '#1f2a36', bot: '#151c24', lab: '#d6e6ff' },
  ];
  const sel = opt.sel ?? 1, uh = 23;
  units.forEach((u, i) => {
    const y = 20 + i * uh, x = 8, w = 224;
    g.vgrad(x, y, w, uh, u.top, u.bot);
    if (u.dark) brushed(g, x, y, w, uh, i + 3);
    g.bevel(x, y, w, uh, '#ffffff38', '#00000090');
    screw(g, x + 4, y + uh / 2); screw(g, x + w - 5, y + uh / 2);
    const col = PART[u.k];
    g.rect(x + 9, y + 4, 3, uh - 8, col); // colour tab
    g.text(u.name, x + 15, y + 12, F(11, 700), u.lab);
    g.text(u.sub, x + 15, y + 20, F(7, 600), u.dark ? '#3c3f44' : '#8d8f95');
    if (u.k === 'MIX') { // mini meters for each channel
      ['909', '808', 'A', 'B', 'BRK', 'FX'].forEach((p, j) => {
        const mx = x + 82 + j * 15, lv = [.8, .55, .7, .65, .4, .5][j];
        g.rect(mx, y + 5, 10, 14, '#0b0c0e');
        for (let s = 0; s < 6; s++) g.rect(mx + 2, y + 16 - s * 2, 6, 1, s / 6 < lv ? (s > 4 ? '#ff5040' : PART[p]) : '#1e2024');
      });
      g.text('GR', x + 178, y + 11, F(7, 700), '#9ba2ad');
      g.rect(x + 176, y + 13, 30, 5, '#0b0c0e'); g.rect(x + 196, y + 14, 9, 3, '#f2c94c');
    } else if (u.k === 'FX') {
      ['TAPE ECHO', 'PLATE', 'SPRING', 'CHORUS'].forEach((n, j) => {
        const fx = x + 82 + j * 34; g.rect(fx, y + 6, 31, 12, '#0b0f14'); g.frame(fx, y + 6, 31, 12, '#2d3d52');
        g.text(n.split(' ')[0], fx + 15.5, y + 15, F(7, 700), '#8fb8ff', 'center');
      });
    } else { // 16 step LEDs with the playhead
      const st = STEPS[u.k];
      for (let s = 0; s < 16; s++) {
        const sx = x + 80 + s * 8 + (s >> 2) * 2;
        const on = st[s], ph = s === PLAYHEAD;
        g.rect(sx, y + 7, 6, 10, u.dark ? '#5e6167' : '#121214');
        if (on) g.rect(sx + 1, y + 8, 4, 8, col);
        if (ph) g.frame(sx - 1, y + 6, 8, 12, '#ffffff');
      }
      // level + mute
      g.rect(x + 214 - 11, y + 5, 4, 14, '#0b0c0e'); g.rect(x + 214 - 11, y + 9, 4, 10, col);
      led(g, x + 196, y + 12, i !== 5, i !== 5 ? '#5be36a' : '#ff3b30', 2);
    }
    if (i === sel) { g.frame(x, y, w, uh, col); g.frame(x + 1, y + 1, w - 2, uh - 2, col + '80');
      g.ctx.fillStyle = col; g.ctx.beginPath(); g.ctx.moveTo(1, y + 7); g.ctx.lineTo(6, y + 12); g.ctx.lineTo(1, y + 17); g.ctx.fill(); }
  });
  knobStrip(g, 181, [{ n: 'LEVEL', v: .74, t: '-3dB' }, { n: 'PAN', v: .5, t: 'C' }, { n: 'SEND 1', v: .3, t: '24%' }, { n: 'SEND 2', v: .12, t: '9%' }], '303 A CHANNEL', PART.A);
}

function scr303(g, opt = {}) {
  const acc = PART.A;
  header(g, { chip: '303A', chipCol: acc, sub: ' TONE', pat: '01', bpm: '125', play: true });
  // faceplate
  plate(g, 0, 20, W, 96, '#cfd2d7', '#a3a7ad');
  brushed(g, 1, 21, W - 2, 94, 7);
  g.text('303 A', 14, 34, F(12, 700), '#1d1f22');
  g.text('BASS LINE SYNTH', 52, 34, F(8, 600), '#4a4d52');
  g.rect(14, 37, 212, 1, '#7d8187');
  led(g, 222, 30, true, acc, 2.4);
  const k1 = [['CUTOFF', .38, '48'], ['RESO', .79, '100'], ['ENV MOD', .67, '85'], ['DECAY', .5, '64']];
  const k2 = [['TUNE', .5, '0'], ['ACCENT', .62, '79'], ['VOLUME', .8, '102'], ['DRIVE', .2, '25']];
  const page = opt.page ?? 0;
  [k1, k2].forEach((row, r) => row.forEach((k, i) => {
    const cx = 34 + i * 57, cy = 58 + r * 36, act = r === page;
    knob(g, cx, cy, 10, k[1], { acc: '#1d1f22', active: act, dimArc: '#00000030', cap: '#1e1f22', capHi: '#55585e', num: act ? i + 1 : 0 });
    g.text(k[0], cx, cy + 20, F(8, 700), act ? '#111' : '#55585e', 'center');
  }));
  // rows marker
  g.rect(4, page ? 82 : 46, 3, 30, acc);
  // pattern LCD
  g.rect(0, 116, W, 124, '#1b1c1f');
  g.rect(6, 120, 228, 78, '#0a0d0a'); g.frame(5, 119, 230, 80, '#000');
  const notes = [33, 0, 45, 45, 0, 40, 45, 0, 43, 45, 0, 36, 0, 45, 48, 0], ac = [1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 1, 0, 0], sl = [0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0];
  for (let o = 0; o < 3; o++) { g.rect(7, 132 + o * 18, 226, 1, '#152015'); g.text(['A3', 'A2', 'A1'][o], 8, 131 + o * 18, F(7, 600), '#3c5a3c'); }
  for (let s = 0; s < 16; s++) {
    const sx = 22 + s * 13;
    if (s === PLAYHEAD) g.rect(sx - 1, 121, 13, 76, '#16301a');
    if (notes[s]) { const ny = 186 - (notes[s] - 30) * 2.6; g.rect(sx, ny, sl[s] ? 14 : 11, 4, s === PLAYHEAD ? '#d8ffd0' : acc); }
    led(g, sx + 5, 191, ac[s], '#ff9b3c', 1.6);
  }
  g.text('AC', 8, 194, F(7, 700), '#6b7a6b');
  // step keys
  for (let s = 0; s < 16; s++) {
    const sx = 6 + s * 14.25;
    g.vgrad(sx, 204, 12, 20, notes[s] ? '#e9ebee' : '#5a5d63', notes[s] ? '#b9bcc2' : '#3c3f44');
    g.bevel(sx, 204, 12, 20, '#ffffff60', '#00000090');
    led(g, sx + 6, 209, notes[s], s === PLAYHEAD ? '#ffffff' : acc, 1.6);
  }
  ['1', '5', '9'].forEach((n, i) => g.text(n, 12 + i * 57, 235, F(8, 700), '#7c7f86', 'center'));
  g.text('A MIN · 16 STEPS', 234, 235, F(8, 600), '#7c7f86', 'right');
  if (opt.readout) { // a knob being turned
    g.rect(40, 128, 160, 62, '#000000d8'); g.frame(40, 128, 160, 62, acc);
    g.text('303A  CUTOFF', 120, 145, F(10, 700), '#c8cbd0', 'center');
    g.text('1.24', 112, 178, F(30, 700), acc, 'center'); g.text('kHz', 158, 178, F(12, 600), '#c8cbd0');
  }
}

function drumScreen(g, kind) {
  const is909 = kind === '909', acc = PART[kind];
  header(g, { chip: kind, chipCol: acc, sub: ' SD', pat: '01', bpm: '125', play: true });
  const top = is909 ? '#b2aea7' : '#36322e', bot = is909 ? '#8a867f' : '#221f1c', lab = is909 ? '#1b1c1e' : '#efe5cf';
  plate(g, 0, 20, W, 92, top, bot);
  if (is909) brushed(g, 1, 21, 238, 90, 11);
  g.text(kind, 12, 33, F(12, 700), lab);
  g.text(is909 ? 'RHYTHM COMPOSER' : 'RHYTHM MACHINE', 40, 33, F(8, 600), is909 ? '#4a4946' : '#9b917f');
  const names = is909 ? ['BD', 'SD', 'LT', 'MT', 'HT', 'RS', 'CP', 'CH', 'OH', 'CR', 'RD'] : ['BD', 'SD', 'LT', 'MT', 'HT', 'RS', 'CP', 'CB', 'CY', 'OH', 'CH'];
  const sel = 1;
  names.forEach((n, i) => { // instrument columns, two knobs each
    const cx = 15 + i * 21;
    if (i === sel) { g.rect(cx - 10, 37, 20, 72, is909 ? '#ffffff40' : '#ffffff14'); g.frame(cx - 10, 37, 20, 72, acc); }
    knob(g, cx, 50, 5.5, [.6, .5, .7, .4, .55, .3, .8, .5, .6, .7, .4][i], { ring: false, cap: is909 ? '#d9d4cc' : '#e7dcc4', capHi: '#ffffff', ptr: '#222' });
    knob(g, cx, 68, 5.5, [.4, .7, .3, .5, .6, .5, .4, .6, .3, .5, .7][i], { ring: false, cap: is909 ? '#ff8a1f' : '#d83a2c', capHi: is909 ? '#ffc58a' : '#ff8a70', ptr: '#fff' });
    g.text(n, cx, 89, F(9, 700), i === sel ? acc : lab, 'center');
    led(g, cx, 99, STEPS[kind][(PLAYHEAD + i) % 16] && i < 3, acc, 1.8);
  });
  // grid of all tracks
  g.rect(0, 112, W, 128, '#141416');
  for (let t = 0; t < 11; t++) {
    const y = 115 + t * 7;
    g.text(names[t], 4, y + 6, F(7, 700), t === sel ? acc : '#6b6d73');
    for (let s = 0; s < 16; s++) {
      const x = 20 + s * 13 + (s >> 2) * 2;
      const hit = ((t * 7 + s * 3) % 11 < (t < 2 ? 3 : 2)) || (t === 0 && s % 4 === 0);
      g.rect(x, y + 1, 11, 5, hit ? (t === sel ? acc : acc + '90') : '#25262a');
      if (s === PLAYHEAD) g.rect(x, y + 1, 11, 5, hit ? '#ffffff' : '#3a3b40');
    }
  }
  // step keys: four colour groups
  const grp = is909 ? ['#f08a2a', '#f08a2a', '#e8e4dc', '#e8e4dc'] : ['#d6402e', '#f07a2a', '#f2c23a', '#efe6cc'];
  for (let s = 0; s < 16; s++) {
    const x = 6 + s * 14.25, c = grp[s >> 2];
    g.vgrad(x, 196, 12, 26, c, c); g.vgrad(x, 196, 12, 26, '#ffffff30', '#00000040');
    g.bevel(x, 196, 12, 26, '#ffffff70', '#00000099');
    led(g, x + 6, 202, STEPS[kind][s], s === PLAYHEAD ? '#ffffff' : '#ff2a1a', 1.8);
  }
  g.text('SD: TUNE 64  TONE 68  SNAPPY 64  DECAY 41', 120, 235, F(8, 600), '#8a8c92', 'center');
}

function scrMixer(g) {
  header(g, { chip: 'MIX', chipCol: PART.MIX, sub: ' CHANNELS', pat: '01', bpm: '125', play: true });
  plate(g, 0, 20, W, 220, '#30353c', '#1f2328', { screws: false });
  const ch = [['909', '909'], ['808', '808'], ['A', '303A'], ['B', '303B'], ['BRK', 'BRK'], ['FX', 'RTN']];
  const sel = 2;
  ch.forEach(([k, n], i) => {
    const x = 3 + i * 31, w = 29, col = PART[k];
    if (i === sel) g.rect(x, 22, w, 216, '#ffffff12');
    g.rect(x + w, 24, 1, 212, '#14171b');
    // EQ: HF, HMF, LMF, LF + 2 sends as small coloured caps
    const caps = [['HF', '#c0392b'], ['MF', '#2e7d32'], ['LF', '#1f5fa8'], ['S1', '#d9d2c0'], ['S2', '#d9d2c0']];
    caps.forEach(([l, c], j) => {
      const cy = 32 + j * 17;
      knob(g, x + 9, cy, 5, [.6, .45, .55, .3, .15][j] + (i % 3) * .05, { ring: false, cap: c, capHi: '#ffffffb0', ptr: '#fff' });
      g.text(l, x + 22, cy + 3, F(7, 700), '#8f97a3', 'center');
    });
    // INS slots
    g.rect(x + 2, 116, w - 4, 8, '#0d1014'); g.text(i === 2 ? 'DRV' : i === 0 ? 'CMP' : '—', x + w / 2, 123, F(7, 700), i < 3 && i !== 1 ? '#7fb8ff' : '#3d4652', 'center');
    // fader + meter
    g.rect(x + 9, 130, 3, 76, '#090a0c');
    for (let t = 0; t < 6; t++) g.rect(x + 5, 132 + t * 14, 3, 1, '#5a626d');
    const lv = [.62, .5, .7, .66, .4, .55][i], fy = 200 - lv * 64;
    g.vgrad(x + 3, fy - 5, 15, 10, '#e9ebee', '#9ea3aa'); g.rect(x + 3, fy, 15, 1, '#222');
    const m = lv + .08; for (let s = 0; s < 18; s++) g.rect(x + 21, 203 - s * 4, 4, 3, s / 18 < m ? (s > 15 ? '#ff4d3d' : s > 12 ? '#f2c94c' : '#4fd36a') : '#171a1e');
    // M / S
    g.rect(x + 2, 210, 12, 9, i === 4 ? '#ff6a3d' : '#3a3f46'); g.text('M', x + 8, 217.5, F(7, 700), '#111', 'center');
    g.rect(x + 15, 210, 12, 9, '#3a3f46'); g.text('S', x + 21, 217.5, F(7, 700), '#111', 'center');
    g.rect(x + 2, 222, w - 4, 13, col); g.text(n, x + w / 2, 232, F(9, 700), '#0b0b0b', 'center');
    if (i === sel) g.frame(x, 22, w, 216, col);
  });
  // master + bus comp
  const mx = 192;
  g.rect(mx - 2, 22, 50, 216, '#14171b');
  g.text('BUS COMP', mx + 23, 33, F(8, 700), '#e8e2cc', 'center');
  // GR needle meter
  g.rect(mx + 2, 37, 42, 30, '#efe6c8'); g.frame(mx + 2, 37, 42, 30, '#000');
  for (let t = 0; t <= 4; t++) { const a = Math.PI * (1.2 + t * .15); g.line(mx + 23 + Math.cos(a) * 15, 63 + Math.sin(a) * 15, mx + 23 + Math.cos(a) * 19, 63 + Math.sin(a) * 19, '#333', 1); }
  g.line(mx + 23, 63, mx + 23 + Math.cos(Math.PI * 1.62) * 20, 63 + Math.sin(Math.PI * 1.62) * 20, '#c0392b', 1.2);
  g.text('GR dB', mx + 23, 65, F(6, 700), '#555', 'center');
  [['THR', .5], ['RAT', .3], ['ATK', .4], ['REL', .7]].forEach(([l, v], j) => {
    const cx = mx + 12 + (j % 2) * 22, cy = 80 + (j >> 1) * 24;
    knob(g, cx, cy, 6, v, { ring: false, cap: '#2f3237', capHi: '#7a7f87' }); g.text(l, cx, cy + 14, F(7, 700), '#8f97a3', 'center');
  });
  g.text('MASTER', mx + 23, 136, F(8, 700), '#e8e2cc', 'center');
  g.rect(mx + 10, 142, 3, 64, '#090a0c'); g.vgrad(mx + 4, 160, 15, 10, '#f3d36b', '#b2902c');
  for (const [o, lv] of [[24, .8], [32, .77]]) for (let s = 0; s < 16; s++) g.rect(mx + o, 203 - s * 4, 5, 3, s / 16 < lv ? (s > 13 ? '#ff4d3d' : s > 10 ? '#f2c94c' : '#4fd36a') : '#171a1e');
  g.text('L R', mx + 30, 216, F(7, 700), '#8f97a3', 'center');
  g.rect(mx + 2, 222, 42, 13, PART.MIX); g.text('MAIN', mx + 23, 232, F(9, 700), '#111', 'center');
}

function scrFx(g) {
  header(g, { chip: 'FX', chipCol: PART.FX, sub: ' SENDS', pat: '01', bpm: '125', play: true });
  rails(g, 20, 188);
  const units = [
    { n: 'TAPE ECHO', s: 'SEND 1 · 3 HEADS', top: '#e6dcc0', bot: '#c9bc98', lab: '#2b2419', knobs: [['TIME', .55], ['FDBK', .6], ['WOW', .3], ['MIX', .4]], cap: '#2b2419', dark: true, slot: 1 },
    { n: 'PLATE', s: 'SEND 2 · REVERB', top: '#202226', bot: '#15161a', lab: '#e8e8ea', knobs: [['DECAY', .7], ['PRE', .2], ['DAMP', .5], ['MIX', .35]], cap: '#c9ccd1', slot: 2 },
    { n: 'SPRING', s: 'SEND 3 · REVERB', top: '#2a3b2f', bot: '#1b271f', lab: '#d6f0dc', knobs: [['DWELL', .5], ['TONE', .6], ['DRIP', .4], ['MIX', .3]], cap: '#d9d2c0', slot: 3 },
    { n: 'CHORUS', s: 'SEND 4 · MOD', top: '#2c3346', bot: '#1d2230', lab: '#dfe6ff', knobs: [['RATE', .3], ['DEPTH', .5], ['WIDTH', .8], ['MIX', .5]], cap: '#9aa6c4', slot: 4 },
  ];
  units.forEach((u, i) => {
    const y = 20 + i * 42, x = 8, w = 224, sel = i === 0;
    plate(g, x, y, w, 42, u.top, u.bot);
    if (u.dark) brushed(g, x + 1, y + 1, w - 2, 40, 5 + i);
    g.text(u.n, x + 14, y + 17, F(12, 700), u.lab);
    g.text(u.s, x + 14, y + 27, F(7, 600), u.dark ? '#6d6450' : '#8c919b');
    led(g, x + 18, y + 34, true, '#5be36a', 1.8); g.text('ON', x + 24, y + 37, F(7, 700), u.dark ? '#6d6450' : '#8c919b');
    u.knobs.forEach(([l, v], j) => {
      const cx = x + 98 + j * 33;
      knob(g, cx, y + 18, 8, v, { acc: PART.FX, active: sel, num: sel ? j + 1 : 0, cap: '#1f2125', capHi: '#6a6e76', ring: sel });
      g.text(l, cx, y + 37, F(7, 700), u.lab, 'center');
    });
    if (sel) { g.frame(x, y, w, 42, PART.FX); g.ctx.fillStyle = PART.FX; g.ctx.beginPath(); g.ctx.moveTo(1, y + 16); g.ctx.lineTo(6, y + 21); g.ctx.lineTo(1, y + 26); g.ctx.fill(); }
  });
  knobStrip(g, 188, [{ n: 'TIME', v: .55, t: '3/16' }, { n: 'FDBK', v: .6, t: '58%' }, { n: 'WOW', v: .3, t: '22%' }, { n: 'MIX', v: .4, t: '40%' }], 'SEND 1: TAPE ECHO', PART.FX);
}

function scrSong(g) {
  header(g, { chip: 'SONG', chipCol: '#e8e2cc', pat: '05', bpm: '125', play: true });
  plate(g, 0, 20, W, 220, '#26282c', '#191a1d', { screws: false });
  g.text('PATTERNS', 8, 33, F(9, 700), '#b6b8be');
  const parts = [['909', '909'], ['808', '808'], ['A', '303A'], ['B', '303B'], ['BRK', 'BRK']];
  parts.forEach(([k, n], r) => {
    const y = 38 + r * 16;
    g.text(n, 6, y + 10, F(8, 700), PART[k]);
    for (let p = 0; p < 16; p++) {
      const x = 32 + p * 12.8, used = (p * 5 + r * 3) % 7 < 4 || p < 4, play = p === [4, 4, 2, 5, 0][r];
      g.rect(x, y, 11, 12, used ? '#3b3e44' : '#202226');
      if (used) g.rect(x + 1, y + 1, 9, 2, PART[k] + (play ? '' : '70'));
      if (play) g.frame(x, y, 11, 12, '#fff');
    }
  });
  g.text('SONG  ·  BAR 3 OF 12', 8, 135, F(9, 700), '#b6b8be');
  const bars = [1, 1, 5, 5, 2, 2, 6, 6, 3, 3, 7, 8];
  bars.forEach((b, i) => {
    const x = 6 + i * 19, y = 142;
    g.rect(x, y, 17, 30, i === 2 ? '#e8e2cc' : '#33363c');
    seg7(g, String(b), x + 5, y + 5, 12, i === 2 ? '#1b1c1e' : '#ff3b22', i === 2 ? '#d6d0bb' : '#2a0d09');
    g.text('x' + (i % 3 ? 1 : 2), x + 8.5, y + 27, F(7, 700), i === 2 ? '#1b1c1e' : '#7c7f86', 'center');
  });
  knobStrip(g, 188, [{ n: 'BAR', v: .2, t: '3' }, { n: 'PATTERN', v: .3, t: 'P05' }, { n: 'REPEAT', v: .1, t: 'x1' }, { n: 'MUTES', v: 0, t: 'NONE' }], 'SONG', '#e8e2cc');
}

const SCREENS = {
  rack: g => scrRack(g),
  '303': g => scr303(g),
  '303-readout': g => scr303(g, { readout: true }),
  '808': g => drumScreen(g, '808'),
  '909': g => drumScreen(g, '909'),
  mixer: g => scrMixer(g),
  fx: g => scrFx(g),
  song: g => scrSong(g),
};
if (typeof module !== 'undefined') module.exports = { SCREENS };

// ---- UX option storyboards ---------------------------------------------------------------------
function clipDraw(g, y0, y1, dy, fn) {
  const c = g.ctx; c.save(); c.beginPath(); c.rect(0, y0, W, y1 - y0); c.clip(); c.translate(0, dy); fn(g); c.restore();
}
function minimap(g, at, span) { // right-edge rack map: where the window is in the long rack
  const mods = [['MIX', PART.MIX], ['A', PART.A], ['B', PART.B], ['808', PART['808']], ['909', PART['909']], ['BRK', PART.BRK], ['FX', PART.FX]];
  g.rect(233, 20, 7, 220, '#0b0c0e');
  mods.forEach(([k, c], i) => g.rect(235, 23 + i * 31, 3, 29, c + '90'));
  g.frame(232, 22 + at * 31, 8, span * 31, '#ffffff');
}
function hintBar(g, s, acc = '#cfd2d7') { g.rect(0, 228, W, 12, '#000000e0'); g.text(s, 120, 237.5, F(8, 700), acc, 'center'); }
function tabs(g, list, on, acc) { // page tabs under the header (option B)
  const w = W / list.length;
  list.forEach((t, i) => { g.rect(i * w, 20, w - 1, 12, i === on ? acc : '#1c1d20'); g.text(t, i * w + w / 2, 29.5, F(8, 700), i === on ? '#111' : '#8d8f95', 'center'); });
}
const UX = {
  // A: one long rack, SELECT scrolls it; what is in view is what the knobs turn
  'A1': g => { scr303(g); header(g, { chip: 'RACK', chipCol: '#d9dbe0', sub: ' 303 A', pat: '01', bpm: '125', play: true }); minimap(g, 1.2, 1.1); },
  'A2': g => { clipDraw(g, 20, 132, -100, g => scr303(g)); clipDraw(g, 132, 240, 112, g => drumScreen(g, '808'));
    g.rect(0, 131, W, 2, '#000'); header(g, { chip: 'RACK', chipCol: '#d9dbe0', sub: ' SCROLLING', pat: '01', bpm: '125', play: true }); minimap(g, 2.6, 1.1); },
  'A3': g => { drumScreen(g, '808'); header(g, { chip: 'RACK', chipCol: '#d9dbe0', sub: ' 808 · SD', pat: '01', bpm: '125', play: true }); minimap(g, 3, 1); hintBar(g, 'KNOBS 1-4: SD LEVEL · TONE · DECAY · TUNE', PART['808']); },
  // B: machine + page buttons, two presses to anything
  'B1': g => { drumScreen(g, '808'); tabs(g, ['SOUND', 'STEPS', 'FX', 'MIX', 'PERF'], 0, PART['808']); hintBar(g, 'ALGORITHM: MACHINE · EDIT/SEQ/FX/LFO/ARP: PAGE', PART['808']); },
  'B2': g => { scr303(g); tabs(g, ['SOUND', 'STEPS', 'FX', 'MIX', 'PERF'], 0, PART.A); },
  'B3': g => { scrFx(g); tabs(g, ['SOUND', 'STEPS', 'FX', 'MIX', 'PERF'], 2, PART.B); header(g, { chip: '303B', chipCol: PART.B, sub: ' FX', pat: '01', bpm: '125', play: true }); },
  // C: performance overview, hold to peek
  'C1': g => { scrRack(g, { sel: 3 }); header(g, { chip: 'PLAY', chipCol: '#5be36a', sub: ' ALL', pat: '01', bpm: '125', play: true });
    knobStrip(g, 181, [{ n: 'DECAY', v: .5, t: '64' }, { n: 'TONE', v: .6, t: '72' }, { n: 'ACCENT', v: .7, t: '88' }, { n: 'FILTER', v: .5, t: 'OFF' }], '808 MACROS · ALWAYS LIVE', PART['808']); },
  'C2': g => { scrRack(g, { sel: 3 });
    g.rect(14, 30, 212, 150, '#000000e8'); g.frame(14, 30, 212, 150, PART['808']);
    g.text('HOLDING BLACK KEY 2 · SD', 120, 44, F(9, 700), PART['808'], 'center');
    [['LEVEL', .7, '96'], ['TONE', .5, '64'], ['DECAY', .32, '41'], ['TUNE', .5, '64']].forEach(([n, v, t], i) => {
      const cx = 42 + i * 52; knob(g, cx, 82, 13, v, { acc: PART['808'], active: true, num: i + 1 });
      g.text(n, cx, 112, F(9, 700), '#b6b8be', 'center'); g.text(t, cx, 130, F(14, 700), PART['808'], 'center'); });
    g.text('RELEASE TO GO BACK · TAP TWICE TO STAY', 120, 168, F(8, 600), '#8d8f95', 'center'); },
  'C3': g => { drumScreen(g, '808');
    g.rect(14, 118, 212, 100, '#000000ec'); g.frame(14, 118, 212, 100, '#fff');
    g.text('HOLDING STEP 7 · SD', 120, 132, F(9, 700), '#fff', 'center');
    [['COND', '1:2'], ['PROB', '75%'], ['MICRO', '+3'], ['DECAY', 'P-LOCK']].forEach(([n, t], i) => {
      const cx = 40 + i * 53; g.text(n, cx, 158, F(9, 700), '#b6b8be', 'center'); g.text(t, cx, 180, F(14, 700), i === 3 ? PART['808'] : '#ffd34a', 'center'); });
    g.text('TRIG CONDITIONS + P-LOCKS, ON THE STEP', 120, 206, F(8, 600), '#8d8f95', 'center'); },
};
Object.assign(SCREENS, Object.fromEntries(Object.entries(UX).map(([k, f]) => ['ux' + k, f])));

// ---- draft 2: as close to the ReBirth layout as possible ------------------------------------------
function stripe(g, y, title, sub, top, bot, lab, acc) { // dark name band across a module's top
  g.vgrad(0, y, W, 13, top, bot); g.rect(0, y + 13, W, 1, '#000');
  g.rect(5, y + 3, 3, 7, acc); g.text(title, 11, y + 10.5, F(10, 700), lab); g.text(sub, 11 + g.tw(title, F(10, 700)) + 5, y + 10.5, F(8, 600), lab + '99');
}
function badge(g, x, y, n, acc) { g.disc(x, y, 4.2, acc); g.text(String(n), x, y + 3, F(7, 700), '#111', 'center'); }

function rb303(g, opt = {}) {
  const acc = opt.acc || PART.A, name = opt.name || '303 · 1';
  header(g, { chip: opt.chip || '303A', chipCol: acc, sub: ' SYNTH', pat: 'A1', bpm: '125', play: true });
  // silver panel
  g.vgrad(0, 20, W, 220, '#d3d6da', '#a9adb3'); brushed(g, 0, 20, W, 220, 9);
  stripe(g, 20, name, 'COMPUTER CONTROLLED BASS LINE', '#2a2c30', '#17181b', '#e9eaec', acc);
  // knob row: waveform switch + six knobs, ReBirth order
  const ks = [['TUNING', .5], ['CUTOFF', .38], ['RESO', .79], ['ENV MOD', .67], ['DECAY', .5], ['ACCENT', .62]];
  const live = opt.live ?? [1, 2, 3, 4];
  // waveform toggle
  g.text('WAVE', 15, 44, F(7, 700), '#2b2d31', 'center');
  g.rect(9, 48, 12, 22, '#1d1e21'); g.vgrad(10, 49, 10, 10, '#f1f2f4', '#a4a8ae');
  g.text('SAW', 15, 79, F(6, 700), '#2b2d31', 'center');
  ks.forEach(([n, v], i) => {
    const cx = 47 + i * 35, cy = 60, li = live.indexOf(i);
    knob(g, cx, cy, 11, v, { acc: '#151618', active: li >= 0, dimArc: '#00000022', cap: '#18191b', capHi: '#5e6168', ring: true });
    if (li >= 0) badge(g, cx + 11, cy - 12, li + 1, acc);
    g.text(n, cx, cy + 22, F(7, 700), '#232528', 'center');
  });
  // pattern section (dark)
  g.vgrad(0, 90, W, 150, '#2c2e32', '#1d1e21'); g.rect(0, 90, W, 1, '#000');
  // step display: pitch lane like the 303 write-mode readout
  g.rect(6, 95, 228, 42, '#0b0d0b'); g.frame(5, 94, 230, 44, '#000');
  const notes = [33, 0, 45, 45, 0, 40, 45, 0, 43, 45, 0, 36, 0, 45, 48, 0], ac = [1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 1, 0, 0], sl = [0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0];
  const NN = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
  for (let s = 0; s < 16; s++) {
    const sx = 8 + s * 14;
    if (s === PLAYHEAD) g.rect(sx - 1, 96, 14, 40, '#173019');
    if (notes[s]) { const ny = 127 - (notes[s] - 30) * 1.5; g.rect(sx, ny, sl[s] ? 15 : 12, 3, s === PLAYHEAD ? '#d8ffd0' : acc);
      g.text(NN[notes[s] % 12], sx + 6, 104, F(6, 700), '#5e7a5e', 'center'); }
    if (ac[s]) g.rect(sx + 2, 133, 8, 2, '#ff9b3c');
  }
  // the 303 keyboard: 13 keys C..C, then DOWN UP ACCENT SLIDE
  const kx = 6, ky = 143, wk = 14, held = opt.held ?? 9;
  const whites = [0, 2, 4, 5, 7, 9, 11, 12];
  whites.forEach((n, i) => { const x = kx + i * wk; const on = n === held;
    g.vgrad(x, ky, wk - 1, 40, on ? acc : '#eceef0', on ? acc : '#b7bbc0'); g.bevel(x, ky, wk - 1, 40, '#ffffff', '#00000080');
    g.text(NN[n % 12], x + 6.5, ky + 37, F(6, 700), '#555', 'center'); });
  [[1, 0], [3, 1], [6, 3], [8, 4], [10, 5]].forEach(([n, i]) => { const x = kx + (i + 1) * wk - 5;
    g.vgrad(x, ky, 9, 24, n === held ? acc : '#2c2d30', n === held ? acc : '#0e0e10'); g.bevel(x, ky, 9, 24, '#ffffff30', '#000'); });
  [['DOWN', 0], ['UP', 0], ['ACC', 1], ['SLIDE', 0]].forEach(([n, on], i) => {
    const x = 124 + i * 28; g.vgrad(x, ky + 8, 25, 24, '#4a4c51', '#2a2b2f'); g.bevel(x, ky + 8, 25, 24, '#ffffff30', '#000');
    led(g, x + 12.5, ky + 4, on, '#ff3b22', 1.8); g.text(n, x + 12.5, ky + 40, F(7, 700), '#b8bbc1', 'center'); });
  // pattern select 1-8, bank A-D, mode
  g.text('PATTERN', 6, 197, F(7, 700), '#8d9096');
  for (let p = 0; p < 8; p++) { const x = 6 + p * 18; g.vgrad(x, 200, 15, 14, '#45474c', '#2a2b2f'); g.bevel(x, 200, 15, 14, '#ffffff30', '#000');
    g.text(String(p + 1), x + 7.5, 210.5, F(8, 700), p === 0 ? acc : '#b8bbc1', 'center'); }
  ['A', 'B', 'C', 'D'].forEach((b, i) => { const x = 158 + i * 19; led(g, x + 7, 203, i === 0, acc, 2); g.text(b, x + 7, 213, F(8, 700), '#b8bbc1', 'center'); });
  // step LEDs 1-16
  for (let s = 0; s < 16; s++) { const x = 9 + s * 14; led(g, x + 4, 224, notes[s], s === PLAYHEAD ? '#ffffff' : acc, 2.2); }
  ['1', '5', '9', '13'].forEach((n, i) => g.text(n, 13 + i * 56, 237, F(7, 700), '#6f7278', 'center'));
  g.text('STEPS', 234, 237, F(7, 700), '#6f7278', 'right');
}

const KIT808 = [ // ReBirth / TR order and knobs per instrument
  ['BD', ['LEVEL', 'TONE', 'DECAY']], ['SD', ['LEVEL', 'TONE', 'SNAPPY']], ['LT', ['LEVEL', 'TUNING']], ['MT', ['LEVEL', 'TUNING']], ['HT', ['LEVEL', 'TUNING']],
  ['RS', ['LEVEL']], ['CP', ['LEVEL']], ['CB', ['LEVEL']], ['CY', ['LEVEL', 'TONE', 'DECAY']], ['OH', ['LEVEL', 'DECAY']], ['CH', ['LEVEL']],
];
const KIT909 = [
  ['BD', ['TUNE', 'LEVEL', 'ATTACK', 'DECAY']], ['SD', ['TUNE', 'LEVEL', 'TONE', 'SNAPPY']], ['LT', ['TUNE', 'LEVEL', 'DECAY']], ['MT', ['TUNE', 'LEVEL', 'DECAY']], ['HT', ['TUNE', 'LEVEL', 'DECAY']],
  ['RS', ['LEVEL']], ['CP', ['LEVEL']], ['CH', ['LEVEL', 'DECAY']], ['OH', ['LEVEL', 'DECAY']], ['CR', ['LEVEL', 'TUNE']], ['RD', ['LEVEL', 'TUNE']],
];
function rbDrum(g, kind) {
  const is909 = kind === '909', acc = PART[kind], kit = is909 ? KIT909 : KIT808, sel = 1;
  header(g, { chip: kind, chipCol: acc, sub: ' RHYTHM', pat: 'A1', bpm: '125', play: true });
  const top = is909 ? '#bdbab4' : '#3a3733', bot = is909 ? '#96938d' : '#25221f', lab = is909 ? '#1b1c1e' : '#f1e7d2';
  g.vgrad(0, 20, W, 220, top, bot); if (is909) brushed(g, 0, 20, W, 220, 13);
  stripe(g, 20, is909 ? '909' : '808', is909 ? 'RHYTHM COMPOSER' : 'RHYTHM COMPOSER', is909 ? '#3b3d41' : '#141210', is909 ? '#25272a' : '#0a0908', '#efe6d0', acc);
  // instrument columns
  kit.forEach(([n, ks], i) => {
    const cx = 13 + i * 21.4;
    if (i === sel) { g.rect(cx - 10.5, 36, 21, 96, is909 ? '#ffffff55' : '#ffffff14'); g.frame(cx - 10.5, 36, 21, 96, acc); }
    ks.forEach((k, j) => {
      const cy = 46 + j * 17;
      const cap = is909 ? (k === 'LEVEL' ? '#e4dfd6' : '#56585d') : (k === 'LEVEL' ? '#efe4c8' : '#e2552e');
      knob(g, cx, cy, 6.8, [.6, .5, .7, .4][j], { ring: false, cap, capHi: '#ffffff', ptr: is909 && k !== 'LEVEL' ? '#fff' : '#222' });
      if (i === sel) badge(g, cx + 7.5, cy - 6, j + 1, acc);
    });
    // name box like the hardware's instrument label
    g.rect(cx - 10, 114, 20, 11, is909 ? '#2c2e32' : '#efe4c8'); g.text(n, cx, 122.5, F(8, 700), is909 ? '#f3eee4' : '#1b1917', 'center');
  });
  // accent + level master
  g.rect(0, 133, W, 1, '#00000060');
  // compact all-track view (extra over ReBirth: every track at once)
  g.rect(4, 137, 232, 50, '#121214'); g.frame(3, 136, 234, 52, '#000');
  for (let t = 0; t < 11; t++) for (let s = 0; s < 16; s++) {
    const x = 20 + s * 13.4 + (s >> 2), y = 139 + t * 4.4;
    const hit = ((t * 7 + s * 3) % 11 < (t < 2 ? 3 : 2)) || (t === 0 && s % 4 === 0);
    g.rect(x, y, 12, 3.2, hit ? (t === sel ? acc : acc + '88') : '#232427'); if (s === PLAYHEAD) g.rect(x, y, 12, 3.2, hit ? '#fff' : '#3a3b40');
    if (s === 0 && t === sel) g.text(kit[t][0], 5, y + 4.5, F(7, 700), acc);
  }
  // 16 step buttons: the four-colour groups, labels 1-16 above
  const grp = is909 ? ['#f2f0ea', '#f2f0ea', '#f2f0ea', '#f2f0ea'] : ['#d6402e', '#f07a2a', '#f2c23a', '#efe6cc'];
  for (let s = 0; s < 16; s++) {
    const x = 5 + s * 14.4, c = grp[s >> 2];
    g.text(String(s + 1), x + 6, 198, F(6, 700), is909 ? '#3c3d40' : '#a79c86', 'center');
    g.vgrad(x, 201, 12, 30, c, c); g.vgrad(x, 201, 12, 30, '#ffffff30', '#00000040'); g.bevel(x, 201, 12, 30, '#ffffff80', '#000000aa');
    if (is909) g.rect(x + 2, 226, 8, 3, '#f08a2a');
    led(g, x + 6, 207, STEPS[kind][s], s === PLAYHEAD ? '#ffffff' : '#ff2a1a', 1.9);
  }
  g.text(kit[sel][0] + ' · ' + kit[sel][1].join(' · '), 120, 238.5, F(7, 700), is909 ? '#2c2e32' : '#a79c86', 'center');
}
Object.assign(SCREENS, {
  rb303: g => rb303(g),
  rb303b: g => rb303(g, { acc: PART.B, chip: '303B', name: '303 · 2', held: 4 }),
  rb808: g => rbDrum(g, '808'),
  rb909: g => rbDrum(g, '909'),
});
