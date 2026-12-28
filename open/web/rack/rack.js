// ReBorn-1 external display: one long rack, its cables, and the PERFORM pads. All of it works the FM-1.
// Talks to the FM-1 over Web MIDI or Web Bluetooth (protocol: open/web/rack/PROTOCOL.md). Without a
// device it runs a demo so the layout can be judged.
'use strict';
const $ = (s, e = document) => e.querySelector(s);
const h = (tag, attrs = {}, ...kids) => {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs)) {
    if (k === 'class') e.className = v; else if (k === 'style') e.style.cssText = v;
    else if (k.startsWith('on')) e.addEventListener(k.slice(2), v); else if (v !== false && v != null) e.setAttribute(k, v === true ? '' : v);
  }
  for (const c of kids.flat()) if (c != null) e.append(c.nodeType ? c : document.createTextNode(c));
  return e;
};

// ---------------------------------------------------------------- model
const COL = { '909': 'var(--c909)', '808': 'var(--c808)', A: 'var(--cA)', B: 'var(--cB)', MIX: 'var(--cMIX)', FX: 'var(--cFX)' };
const KIT808 = [['BD', ['LEVEL', 'TONE', 'DECAY']], ['SD', ['LEVEL', 'TONE', 'SNAPPY']], ['LT', ['LEVEL', 'TUNING']], ['MT', ['LEVEL', 'TUNING']], ['HT', ['LEVEL', 'TUNING']],
  ['RS', ['LEVEL']], ['CP', ['LEVEL']], ['CB', ['LEVEL']], ['CY', ['LEVEL', 'TONE', 'DECAY']], ['OH', ['LEVEL', 'DECAY']], ['CH', ['LEVEL']]];
const KIT909 = [['BD', ['TUNE', 'LEVEL', 'ATTACK', 'DECAY']], ['SD', ['TUNE', 'LEVEL', 'TONE', 'SNAPPY']], ['LT', ['TUNE', 'LEVEL', 'DECAY']], ['MT', ['TUNE', 'LEVEL', 'DECAY']], ['HT', ['TUNE', 'LEVEL', 'DECAY']],
  ['RS', ['LEVEL']], ['CP', ['LEVEL']], ['CH', ['LEVEL', 'DECAY']], ['OH', ['LEVEL', 'DECAY']], ['CR', ['LEVEL', 'TUNE']], ['RD', ['LEVEL', 'TUNE']]];
const NN = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
const NSTEP = 64;                         // a pattern's most steps; the screen shows 16 of them, a page
const S = { play: true, step: 0, bpm: 125, view: 'front', page: {}, len: {}, dlen: {}, bsel: { A: 0, B: 0 }, sel: { '808': 1, '909': 1 }, arm: null };
const rnd = (() => { let s = 7; return () => (s = (s * 16807) % 2147483647) / 2147483647; })();
const drums = k => (k === '808' ? KIT808 : KIT909).map((_, t) => { const a = Array.from({ length: 16 }, (_, s) => (t === 0 && s % 4 === 0) || rnd() < (t < 3 ? .18 : .12)); return Array.from({ length: NSTEP }, (_, s) => a[s % 16]); });
S.pat = { '808': drums('808'), '909': drums('909') };
const line = () => Array.from({ length: NSTEP }, (_, s) => ({ note: rnd() < .72 ? [33, 36, 40, 43, 45, 48][Math.floor(rnd() * 6)] : 0, acc: rnd() < .3, sl: rnd() < .2 }));
S.line = { A: line(), B: line() };
for (const k of ['909', '808', 'A', 'B']) { S.page[k] = 0; S.len[k] = 16; }
S.acc = {};                            // a drum's step with an accent of its own (row 11 of S.pat is every drum's)
for (const k of ['909', '808']) { S.dlen[k] = Array(11).fill(0); S.acc[k] = Array.from({ length: 11 }, () => Array(64).fill(false)); }
S.song = [0, 0, 4, 4, 1, 1, 5, 5].map((p, i) => ({ pat: [p, p, i % 3, p, 0], mute: i < 2 ? 12 : 0, rep: 0 }));
S.bar = 0; S.barPlay = -1; S.songOn = false;                        // the bar picked, the one playing
const abs = (k, s) => S.page[k] * 16 + s;   // the step a column of the page on screen stands for

// ---------------------------------------------------------------- knob
const KNOBS = []; // every control: { label, el, bind: [t, v, name or index], set(x, quiet), p: the device parameter once bound }
const shown = (p, n) => (p.names.length ? p.names[n] ?? n : n);
function knob(label, v = .5, opt = {}) {
  const NS = 'http://www.w3.org/2000/svg', svg = document.createElementNS(NS, 'svg');
  svg.setAttribute('viewBox', '0 0 52 52'); svg.setAttribute('role', 'slider'); svg.setAttribute('tabindex', '0');
  svg.setAttribute('aria-label', label); svg.setAttribute('aria-valuemin', '0'); svg.setAttribute('aria-valuemax', '127');
  const cap = opt.cap || '#1c1d20', hi = opt.hi || '#62666d', ptr = opt.ptr || '#f4f4f4', arc = opt.arc || 'currentColor';
  const id = 'g' + Math.random().toString(36).slice(2, 8);
  svg.innerHTML = `<defs><radialGradient id="${id}" cx=".35" cy=".3" r=".8"><stop offset="0" stop-color="${hi}"/><stop offset="1" stop-color="${cap}"/></radialGradient></defs>
    <path d="${arcPath(26, 26, 23, 0, 1)}" stroke="#0005" stroke-width="3" fill="none"/>
    <path class="val" stroke="${arc}" stroke-width="3" fill="none" opacity=".85"/>
    <circle cx="26" cy="27.5" r="17" fill="#0007"/><circle cx="26" cy="26" r="17" fill="url(#${id})" stroke="#000a"/>
    <line class="ptr" x1="26" y1="26" x2="26" y2="11" stroke="${ptr}" stroke-width="3" stroke-linecap="round"/>`;
  const out = h('output'); const wrap = h('div', { class: 'knob' + (opt.sm ? ' sm' : '') }, svg, h('label', {}, label), out);
  const set = (x, quiet) => {
    v = Math.min(1, Math.max(0, x));
    svg.querySelector('.val').setAttribute('d', arcPath(26, 26, 23, 0, v));
    const a = (-135 + 270 * v) * Math.PI / 180; const l = svg.querySelector('.ptr');
    l.setAttribute('x1', 26 + Math.sin(a) * 5); l.setAttribute('y1', 26 - Math.cos(a) * 5);
    l.setAttribute('x2', 26 + Math.sin(a) * 15); l.setAttribute('y2', 26 - Math.cos(a) * 15);
    const n = Math.round(v * 127); svg.setAttribute('aria-valuenow', n); out.textContent = k.p ? shown(k.p, Math.round(v * k.p.max)) : n;
    if (!quiet && k.p) dev.set(k.p, Math.round(v * k.p.max));
  };
  const k = { label, el: wrap, bind: opt.bind, free: opt.free, set, p: null }; KNOBS.push(k);
  let y0 = 0, v0 = 0;
  svg.addEventListener('pointerdown', e => { svg.setPointerCapture(e.pointerId); y0 = e.clientY; v0 = v; });
  svg.addEventListener('pointermove', e => { if (svg.hasPointerCapture(e.pointerId)) set(v0 + (y0 - e.clientY) / (e.shiftKey ? 600 : 160)); });
  svg.addEventListener('keydown', e => { const d = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1 }[e.key]; if (d) { set(v + d / (k.p ? k.p.max : 127)); e.preventDefault(); } });
  svg.addEventListener('dblclick', () => set(k.p ? k.p.def / k.p.max : .5));
  set(v);
  return wrap;
}
// a two-way switch or button on one device parameter; `lit(on)` shows it
function sw2(label, bind, el, lit) {
  let on = false;
  const k = { label, el, bind, p: null, set(x, quiet) { on = x > .5; lit(on); if (!quiet && k.p) dev.set(k.p, on ? k.p.max : 0); } };
  KNOBS.push(k); el.addEventListener('click', () => k.set(on ? 0 : 1)); return el;
}
function arcPath(cx, cy, r, a, b) {
  const p = t => { const ang = (-135 + 270 * t) * Math.PI / 180; return [cx + Math.sin(ang) * r, cy - Math.cos(ang) * r]; };
  if (b - a < .001) return '';
  const [x0, y0] = p(a), [x1, y1] = p(b); return `M${x0.toFixed(2)} ${y0.toFixed(2)}A${r} ${r} 0 ${(b - a) * 270 > 180 ? 1 : 0} 1 ${x1.toFixed(2)} ${y1.toFixed(2)}`;
}

// ---------------------------------------------------------------- units
const UNITS = [];
function unit(id, title, sub, col, bodyCls, front, rear, extra) {
  const el = h('section', { class: 'unit', id: 'u-' + id, style: `--c:${col}` },
    h('div', { class: 'band' }, h('span', { class: 'tab' }), h('h2', {}, title), h('p', {}, sub), extra ? h('div', { class: 'r' }, extra) : null),
    h('div', { class: 'front ' + bodyCls }, front), h('div', { class: 'rear' }, rear || []));
  UNITS.push({ id, title, col, el }); return el;
}
const jack = (id, name, out) => h('div', { class: 'jack' + (out ? ' out' : '') }, h('button', { 'data-jack': id, 'data-out': out ? 1 : 0, 'aria-label': (out ? 'Output ' : 'Input ') + name, onclick: jackClick }), name);
const jg = (title, ...jacks) => h('div', { class: 'jgroup' }, h('h4', {}, title), h('div', { class: 'jrow' }, jacks));

// the mixer's strips: the four parts (T_MIX) and the returns of the reverb and the delay (T_FX's voices 4 and 5)
const RETURNS = { REV: 4, DLY: 5 };
function mixerUnit() {
  const ch = [['909', '909'], ['808', '808'], ['A', '303A'], ['B', '303B'], ['REV', 'REVERB'], ['DLY', 'DELAY']];
  const strips = ch.map(([k, n], i) => {
    const part = i < 4, at = name => (part ? [5, i, name] : [4, RETURNS[k], name]);
    const send = (label, name) => (part || (k === 'DLY' && name === 'REV') ? knob(label, rnd() * .4, { sm: 1, cap: '#b9b2a0', hi: '#fff', ptr: '#222', bind: at(part ? name : 'TO REV') }) : h('div', { class: 'knob sm' }));
    const mute = h('button', { class: 'm', 'aria-pressed': 'false', 'aria-label': n + ' mute' }, 'M');
    if (part) mute.addEventListener('click', e => { if (dev.out) dev.send(RK.MUTE, i, 127, mute.getAttribute('aria-pressed') === 'true' ? 0 : 1); else tog(e); });
    else sw2(n + ' mute', at('MUTE'), mute, on => mute.setAttribute('aria-pressed', on));
    return h('div', { class: 'strip' + (part ? '' : ' ret'), style: `--c:${COL[k] || COL.FX}` },
      h('div', { class: 'eq' }, knob('HF', .4 + rnd() * .3, { sm: 1, cap: '#a3261c', hi: '#ff8a7a', bind: at('HF') }), knob('MF', .5, { sm: 1, cap: '#1f6b2b', hi: '#7ee08f', bind: at('MF') }),
        knob('LF', .4 + rnd() * .3, { sm: 1, cap: '#174a8a', hi: '#82b4ff', bind: at('LF') }), knob('COMP', rnd() * .3, { sm: 1, bind: at('COMP') }),
        send('SEND 1', 'REV'), send('SEND 2', 'DLY'), send('SEND 3', 'SEND C'), send('SEND 4', 'SEND D'),
        knob('PAN', .5, { sm: 1, bind: at('PAN') }), knob('DRIVE', 0, { sm: 1, cap: '#5b4a2a', hi: '#d9b86a', bind: at('DRIVE') })),
      h('div', { class: 'fadebox' }, fader(n + ' level', .7, at(part ? 'LEVEL' : 'FADER')), part ? h('div', { class: 'meter', 'data-meter': k }, h('b')) : null),
      h('div', { class: 'ms' }, mute, part ? h('button', { class: 's', 'aria-pressed': 'false', 'aria-label': n + ' solo', onclick: e => { if (dev.out) dev.send(RK.SOLO, i, 127, e.currentTarget.getAttribute('aria-pressed') === 'true' ? 0 : 1); else tog(e); } }, 'S') : null),
      h('div', { class: 'chname' }, n));
  });
  const inBtn = h('button', { class: 'inbtn', 'aria-pressed': 'false', 'aria-label': 'Bus compressor in' }, 'IN');
  const master = h('div', { class: 'master' }, h('strong', {}, 'BUS COMP'), sw2('IN', [6, 1, 'IN'], inBtn, on => inBtn.setAttribute('aria-pressed', on)),
    h('div', { class: 'vu' }, vuSvg()), h('div', { class: 'knobs', style: 'justify-content:center' },
      ...[['THRESH', .5], ['RATIO', .3], ['ATTACK', .4], ['RELEASE', .7], ['MAKEUP', .4], ['MIX', 1]].map(([n, v]) => knob(n, v, { sm: 1, bind: [6, 1] }))),
    h('strong', {}, 'MASTER'), h('div', { class: 'fadebox', style: 'height:120px' }, fader('Master level', .7, [4, 0, 'Volume']),
      h('div', { class: 'meter', 'data-meter': 'L' }, h('b')), h('div', { class: 'meter', 'data-meter': 'R' }, h('b'))));
  const rear = [jg('CHANNEL INPUTS', ...ch.concat([['C', 'FX C'], ['D', 'FX D']]).map(([k, n]) => jack('mix.in.' + k, n, false))),
    jg('BUS', jack('mix.busb', 'BUS B', false), jack('mix.sc', 'PUMP IN', false), jack('mix.main', 'MAIN', true))];
  return unit('mix', 'MIXER', 'FOUR PARTS · TWO RETURNS · BUS COMPRESSOR · MASTER', COL.MIX, 'anth', h('div', { class: 'mixer' }, strips, master), rear);
}
function vuSvg() {
  const NS = 'http://www.w3.org/2000/svg', s = document.createElementNS(NS, 'svg'); s.setAttribute('viewBox', '0 0 130 70');
  let t = ''; for (let i = 0; i <= 5; i++) { const a = (-50 + i * 20) * Math.PI / 180; t += `<text x="${65 + Math.sin(a) * 38}" y="${69 - Math.cos(a) * 38}" font-size="8" text-anchor="middle" fill="#333">${i * 4}</text>`; t += `<line x1="${65 + Math.sin(a) * 46}" y1="${66 - Math.cos(a) * 46}" x2="${65 + Math.sin(a) * 54}" y2="${66 - Math.cos(a) * 54}" stroke="#333" stroke-width="1.5"/>`; }
  s.innerHTML = t + `<text x="65" y="50" font-size="9" text-anchor="middle" fill="#555" font-weight="700">GR dB</text><line id="needle" x1="65" y1="66" x2="65" y2="12" stroke="#c0392b" stroke-width="2"/>`;
  return s;
}
function fader(label, v, bind) {
  const cap = h('i'), fd = h('div', { class: 'fader', role: 'slider', 'aria-label': label, 'aria-valuemin': 0, 'aria-valuemax': 127, tabindex: 0 }, cap);
  const set = (x, quiet) => {
    v = Math.min(1, Math.max(0, x)); cap.style.top = 90 * (1 - v) + '%'; fd.setAttribute('aria-valuenow', Math.round(v * 127));
    if (!quiet && k.p) dev.set(k.p, Math.round(v * k.p.max));
  };
  const k = { label, el: fd, bind, set, p: null }; KNOBS.push(k);
  let y0 = 0, v0 = 0;
  fd.addEventListener('pointerdown', e => { fd.setPointerCapture(e.pointerId); y0 = e.clientY; v0 = v; });
  fd.addEventListener('pointermove', e => { if (fd.hasPointerCapture(e.pointerId)) set(v0 + (y0 - e.clientY) / (fd.clientHeight * .9)); });
  fd.addEventListener('keydown', e => { const d = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1 }[e.key]; if (d) { set(v + d / 127); e.preventDefault(); } });
  set(v, true); return fd;
}
function tog(e) { const b = e.currentTarget; b.setAttribute('aria-pressed', b.getAttribute('aria-pressed') === 'true' ? 'false' : 'true'); }

// under each machine: its pattern (1-8 in bank A-D: the device's 1-32), its length, and which 16 steps are on screen
function patBar(k) {
  const on = (sel, f) => [...bar.querySelectorAll(sel)].findIndex(f || (b => b.classList.contains('on')));
  const psel = (num, bank) => {
    const n = num ?? Math.max(0, on('.pn')), bk = bank ?? Math.max(0, on('.pbk'));
    if (dev.out) return dev.send(RK.PATSEL, PART_IX[k], bk * 8 + n);
    bar.querySelectorAll('.pn').forEach((b, i) => b.classList.toggle('on', i === n)); bar.querySelectorAll('.pbk').forEach((b, i) => b.classList.toggle('on', i === bk));
  };
  const len = d => {
    const n = Math.min(NSTEP, Math.max(1, S.len[k] + d)); if (n === S.len[k]) return;
    S.len[k] = n; dev.edit(k, RK.LENSET, 127, n); drawSteps(k);
  };
  const bar = h('div', { class: 'patsel', 'data-bar': k }, h('span', { class: 'w' }, 'PATTERN'),
    h('span', { class: 'grp eight' }, Array.from({ length: 8 }, (_, i) => h('button', { class: 'pn' + (i ? '' : ' on'), 'aria-label': 'Pattern ' + (i + 1), onclick: () => psel(i, null) }, i + 1))),
    h('span', { class: 'grp' }, ['A', 'B', 'C', 'D'].map((b, i) => h('button', { class: 'pbk' + (i ? '' : ' on'), 'aria-label': 'Bank ' + b, onclick: () => psel(null, i) }, b))),
    h('span', { class: 'grp' }, 'STEPS', h('button', { 'aria-label': 'Shorter', onclick: () => len(-1) }, '−'), h('b', { class: 'len' }, '16'), h('button', { 'aria-label': 'Longer', onclick: () => len(1) }, '+')),
    h('span', { class: 'pages', hidden: true }, 'SHOW', ...[0, 1, 2, 3].map(p => h('button', { class: 'pg' + (p ? '' : ' on'), onclick: () => { S.page[k] = p; drawSteps(k); } }, `${p * 16 + 1}–${p * 16 + 16}`))));
  return bar;
}
function drawSteps(k) {
  const n = Math.ceil(S.len[k] / 16), bar = document.querySelector(`[data-bar="${k}"]`);
  S.page[k] = Math.min(S.page[k], n - 1);
  bar.querySelector('.len').textContent = S.len[k]; bar.querySelector('.pages').hidden = n < 2;
  bar.querySelectorAll('.pg').forEach((b, i) => { b.hidden = i >= n; b.classList.toggle('on', i === S.page[k]); });
  if (k === '808' || k === '909') refreshGrid(k); else drawLane(k);
}

// a 303's arpeggiator: its 16 values, as the FM-1 names them, and the notes of its scale. Without an FM-1 it shows only its defaults
const ARP_DEMO = [['ARP', 'OFF'], ['STYLE', 'UP'], ['RATE', '1/16'], ['OCTS', '2'], ['GATE', '50 %'], ['ACCENT', 'OFF'], ['SLIDE', 'OFF'], ['CHANCE', '100 %'],
  ['HITS', 'ALL'], ['OF', '16'], ['SHIFT', '0'], ['RESTART', 'CHORD'], ['SCALE', 'MINOR'], ['ROOT', 'A'], ['CHORD', 'TRIAD'], ['TURN', '0']];
const ARP_SCALE = 12, ARP_ROOT = 13;
const arpNumber = (name, v) => (name === 'GATE' || name === 'CHANCE' ? (v + 1) * 5 + ' %' : name === 'OCTS' || name === 'OF' ? v + 1 : name === 'HITS' && !v ? 'ALL' : v);
S.arp = { A: null, B: null };          // { val: the 16, mask: the scale's notes from its root up }
function arpPanel(k) {
  const pick = ARP_DEMO.map(([n, v], i) => h('label', {}, n, h('select', { 'data-arp': i, 'aria-label': `${k} arpeggio ${n}`, disabled: true,
    onchange: e => { if (!S.arp[k]) return; S.arp[k].val[i] = e.target.selectedIndex; dev.edit(k, RK.ARPSET, i, e.target.selectedIndex); } }, h('option', {}, v))));
  const notes = NN.map((n, i) => h('button', { 'data-sn': i, disabled: true, 'aria-pressed': 'false', 'aria-label': `${k} scale note ${n}`, onclick: () => dev.edit(k, RK.SCALESET, i) }, n));
  return h('div', { class: 'arp', 'data-arps': k }, h('div', { class: 'arph' }, 'ARPEGGIO', h('span', { class: 'newer arpnew' }, 'NEEDS THE NEXT FM-1 UPDATE')), h('div', { class: 'arpv' }, pick),
    h('div', { class: 'arpn' }, h('span', {}, 'NOTES'), notes),
    h('p', { class: 'say' }, 'ARP at KEYS: hold keys on the FM-1. At STEPS: the line\'s own notes. Tap a note to put it in the scale or take it out; that makes a scale of your own.'));
}
function drawArp(k) {
  const box = document.querySelector(`[data-arps="${k}"]`), a = S.arp[k], on = !!(a && dev.arps);
  box.querySelectorAll('select').forEach((s, i) => { s.disabled = !on; if (!on) return;
    const d = dev.arps[i]; if (s.length !== d.max + 1) s.replaceChildren(...Array.from({ length: d.max + 1 }, (_, v) => h('option', {}, d.names.length ? d.names[v] : arpNumber(d.name, v))));
    s.selectedIndex = a.val[i]; });
  box.querySelectorAll('[data-sn]').forEach((b, n) => { const deg = on ? (n + 12 - a.val[ARP_ROOT]) % 12 : 1;
    b.disabled = !on || !deg; b.setAttribute('aria-pressed', on && !!(a.mask >> deg & 1)); b.classList.toggle('root', on && !deg); });
}

function bassUnit(k, num) {
  const col = COL[k], L = S.line[k].slice(0, 16);
  const wbtn = h('button', { 'aria-pressed': 'false', 'aria-label': 'Waveform saw or square' }); sw2('WAVE', [2, k === 'A' ? 0 : 1, 'Wave'], wbtn, on => wbtn.setAttribute('aria-pressed', on));
  const wave = h('div', { class: 'sw' }, 'WAVE', wbtn, 'SAW / SQR');
  const knobs = h('div', { class: 'knobs' }, wave, ...[['TUNING', .5], ['CUTOFF', .38], ['RESO', .79], ['ENV MOD', .67], ['DECAY', .5], ['ACCENT', .62]].map(([n, v]) => knob(n, v, { arc: col, bind: [2, k === 'A' ? 0 : 1] })),
    h('div', { style: 'width:20px' }), ...[['VOLUME', .8], ['DRIVE', .2], ['SLIDE', .4], ['ACC DEC', .5]].map(([n, v]) => knob(n, v, { sm: 1, arc: col, bind: [2, k === 'A' ? 0 : 1] })));
  // lane editor: note, octave, accent, slide per step
  const g = h('div', { class: 'lane-grid' });
  g.append(h('div', { class: 'h' }, 'STEP'), ...L.map((_, s) => h('div', { class: 'h num', style: 'justify-content:center' }, s + 1)));
  g.append(h('div', { class: 'h' }, 'NOTE'), ...L.map((st, s) => h('button', { class: 'cell note' + (st.note ? ' on' : ''), 'data-s': s, 'aria-label': 'Step ' + (s + 1) + ' note', onclick: () => bassTap(k, s) }, st.note ? NN[st.note % 12] + (Math.floor(st.note / 12) - 1) : '·')));
  g.append(h('div', { class: 'h' }, 'ACC'), ...L.map((st, s) => h('button', { class: 'cell acc' + (st.acc ? ' on' : ''), 'aria-label': 'Step ' + (s + 1) + ' accent', onclick: () => bassFlag(k, s, 4) })));
  g.append(h('div', { class: 'h' }, 'SLIDE'), ...L.map((st, s) => h('button', { class: 'cell sl' + (st.sl ? ' on' : ''), 'aria-label': 'Step ' + (s + 1) + ' slide', onclick: () => bassFlag(k, s, 8) })));
  // keyboard + buttons
  const kb = h('div', { class: 'keys' });
  [0, 2, 4, 5, 7, 9, 11, 12].forEach(n => kb.append(h('button', { class: 'w', 'data-n': n, 'aria-label': NN[n % 12], onclick: () => bassKey(k, n) }, NN[n % 12])));
  [[1, 0], [3, 1], [6, 3], [8, 4], [10, 5]].forEach(([n, i]) => kb.append(h('button', { class: 'b', style: `left:${(i + 1) * 34 - 11}px`, 'data-n': n, 'aria-label': NN[n], onclick: () => bassKey(k, n) })));
  const pbtn = n => h('div', { class: 'pb' }, h('i', { 'data-led': n }), h('button', { 'aria-label': n, onclick: () => bassBtn(k, n) }), n);
  const front = [h('div', { class: 'panel' }, knobs), h('div', { class: 'darkpart b303' }, h('div', { class: 'lane' }, g), h('div', { class: 'kb303' }, kb, h('div', { class: 'pbtns' }, ['REST', 'DOWN', 'UP', 'ACCENT', 'SLIDE'].map(pbtn))), h('p', { class: 'say' }, 'Tap a step, then a key to set its note.'), patBar(k), arpPanel(k))];
  const rear = [jg('AUDIO', jack(`${k}.out`, 'OUT', true))];
  return unit(k, '303' + k, 'BASS LINE', col, 'silver brushed', front, rear);
}

function drumUnit(k) {
  const kit = k === '808' ? KIT808 : KIT909, col = COL[k], is909 = k === '909';
  const inst = h('div', { class: 'inst' }, kit.map(([n, ks], i) => h('div', { class: 'icol' + (i === S.sel[k] ? ' sel' : ''), 'data-i': i },
    ks.map(kn => knob(kn, .3 + rnd() * .5, { sm: 1, cap: is909 ? (kn === 'LEVEL' ? '#e4dfd6' : '#56585d') : (kn === 'LEVEL' ? '#efe4c8' : '#e2552e'), hi: '#fff', ptr: is909 && kn !== 'LEVEL' ? '#fff' : '#222', arc: col, bind: [is909 ? 0 : 1, i] })),
    h('button', { class: 'name', onclick: () => selInst(k, i) }, n))));
  const extra = h('div', { class: 'knobs' }, knob('ACCENT', .6, { sm: 1, arc: col, bind: [is909 ? 0 : 1, 11] }));
  const grid = h('div', { class: 'grid-in', 'data-grid': k });
  // each drum's own mute and solo, beside its name
  const ms = (t, n, solo) => h('button', { class: solo ? 's' : 'm', 'data-t': t, 'aria-pressed': 'false', 'aria-label': `${n} ${solo ? 'solo' : 'mute'}`,
    onclick: e => { if (dev.out) dev.send(solo ? RK.SOLO : RK.MUTE, PART_IX[k], t, e.currentTarget.getAttribute('aria-pressed') === 'true' ? 0 : 1); else tog(e); } }, solo ? 'S' : 'M');
  kit.forEach(([n], t) => { grid.append(h('div', { class: 'h' + (t === S.sel[k] ? ' sel' : '') }, h('span', {}, n), t < 11 ? h('span', { class: 'ms tms' }, ms(t, n, false), ms(t, n, true)) : null));
    S.pat[k][t].slice(0, 16).forEach((on, s) => grid.append(h('button', { class: 'dcell' + (on ? ' on' : '') + (t === S.sel[k] ? ' selrow' : ''), 'data-t': t, 'data-s': s, 'aria-label': `${n} step ${s + 1}`, onclick: () => { drumStep(k, t, abs(k, s)); refreshGrid(k); } }))); });
  const grp = is909 ? ['#f2f0ea', '#f2f0ea', '#f2f0ea', '#f2f0ea'] : ['#d6402e', '#f07a2a', '#f2c23a', '#efe6cc'];
  const keys = h('div', { class: 'stepkeys', 'data-keys': k }, Array.from({ length: 16 }, (_, s) => h('button', { class: 'sk', style: `background:${grp[s >> 2]}`, 'aria-label': 'Step ' + (s + 1), onclick: () => { drumStep(k, S.sel[k], abs(k, s)); refreshGrid(k); } }, h('span', {}, s + 1))));
  const rear = [jg('INDIVIDUAL OUTS', ...kit.slice(0, 6).map(([n]) => jack(`${k}.${n}`, n, true))), jg('\u00a0', ...kit.slice(6).map(([n]) => jack(`${k}.${n}`, n, true))), jg('MIX', jack(`${k}.out`, 'MIX L/R', true), jack(`${k}.kick`, 'BD TRIG', true))];
  return unit(k, k, 'DRUM MACHINE', col, is909 ? 'grey909 brushed' : 'dark808', h('div', { class: 'panel' }, inst, h('div', { class: 'grid' }, grid), keys, patBar(k)), rear, extra);
}
function selInst(k, i) { S.sel[k] = i; document.querySelectorAll(`#u-${k} .icol`).forEach((c, j) => c.classList.toggle('sel', j === i)); refreshGrid(k); }
function refreshGrid(k) {
  const g = document.querySelector(`[data-grid="${k}"]`);
  g.querySelectorAll('.h').forEach((e, t) => e.classList.toggle('sel', t === S.sel[k]));
  g.querySelectorAll('.dcell').forEach(c => { const t = +c.dataset.t, s = abs(k, +c.dataset.s);
    c.classList.toggle('on', !!S.pat[k][t][s]); c.classList.toggle('acc', stepAcc(k, t, s)); c.classList.toggle('selrow', t === S.sel[k]); c.classList.toggle('past', s >= (S.dlen[k][t] || S.len[k])); });
  drawKeys(k); paintHead();
}
const noteName = n => NN[n % 12] + (Math.floor(n / 12) - 1);
function drawLane(k) {
  const at = s => S.line[k][abs(k, s)], u = document.querySelector('#u-' + k), sel = S.line[k][S.bsel[k]];
  u.querySelectorAll('.h.num').forEach((c, s) => { c.textContent = abs(k, s) + 1; });
  u.querySelectorAll('.cell.note').forEach((c, s) => { const st = at(s); c.classList.toggle('on', !!st.note); c.classList.toggle('cur', abs(k, s) === S.bsel[k]); c.textContent = st.note ? noteName(st.note) : '·'; });
  u.querySelectorAll('.cell.acc').forEach((c, s) => c.classList.toggle('on', at(s).acc));
  u.querySelectorAll('.cell.sl').forEach((c, s) => c.classList.toggle('on', at(s).sl));
  for (const c of u.querySelectorAll('.lane .cell')) c.classList.toggle('past', [...c.parentNode.querySelectorAll('.' + c.classList[1])].indexOf(c) + S.page[k] * 16 >= S.len[k]);
  u.querySelectorAll('.keys button').forEach(b => b.classList.toggle('on', !!sel.note && +b.dataset.n === sel.note % 12));
  const led = { REST: !sel.note, DOWN: false, UP: false, ACCENT: sel.acc, SLIDE: sel.sl };
  u.querySelectorAll('[data-led]').forEach(i => i.classList.toggle('on', !!led[i.dataset.led]));
  paintHead();
}
// a 303 step as the screen has it now: to the FM-1. Its flags: gate (1 a note, 2 a tie), 4 accent, 8 slide
function bassSend(k, s) {
  const st = S.line[k][s], gate = st.note ? (st.f & 3) || 1 : 0;
  if (st.note) st.dnote = st.note;
  st.f = gate | (st.acc ? 4 : 0) | (st.sl ? 8 : 0);
  dev.edit(k, RK.STEPSET, s, st.dnote ?? 36, st.f);
  drawLane(k);
}
function bassFlag(k, col, bit) { const s = abs(k, col), st = S.line[k][s]; S.bsel[k] = s; st[bit === 4 ? 'acc' : 'sl'] = !st[bit === 4 ? 'acc' : 'sl']; bassSend(k, s); }
function bassTap(k, col) {             // the first tap picks the step, the next turns its note on or off
  const s = abs(k, col), st = S.line[k][s];
  if (S.bsel[k] !== s) { S.bsel[k] = s; return drawLane(k); }
  st.note = st.note ? 0 : st.dnote || 36; bassSend(k, s);
}
function bassKey(k, n) {               // a key: the picked step's note, in the octave it had
  const st = S.line[k][S.bsel[k]]; st.note = Math.min(96, Math.floor((st.note || st.dnote || 36) / 12) * 12 + n); bassSend(k, S.bsel[k]);
}
function bassBtn(k, b) {
  const s = S.bsel[k], st = S.line[k][s];
  if (b === 'REST') st.note = st.note ? 0 : st.dnote || 36;
  else if (b === 'ACCENT') st.acc = !st.acc;
  else if (b === 'SLIDE') st.sl = !st.sl;
  else if (st.note) { const n = st.note + (b === 'UP' ? 12 : -12); if (n >= 12 && n <= 96) st.note = n; }
  bassSend(k, s);
}
const stepAcc = (k, t, s) => t < 11 && !!(S.pat[k][t][s] && S.acc[k][t][s]);
function drumStep(k, t, s) {           // as the FM-1's keys: on, then accented (that drum alone), then off
  const up = t < 11 && dev.accents !== false && S.pat[k][t][s] && !S.acc[k][t][s];
  if (!up) S.pat[k][t][s] = !S.pat[k][t][s];
  if (t < 11) S.acc[k][t][s] = up;
  dev.edit(k, RK.STEPSET, s, t, up ? 2 : S.pat[k][t][s] ? 1 : 0);
}
function drawKeys(k) { document.querySelectorAll(`[data-keys="${k}"] .sk`).forEach((b, s) => { b.classList.toggle('on', !!S.pat[k][S.sel[k]][abs(k, s)]); b.classList.toggle('acc', stepAcc(k, S.sel[k], abs(k, s))); b.lastChild.textContent = abs(k, s) + 1; }); }
// the running light: only the cells that change (this comes with every step)
let lit = [];
function paintHead() {
  const now = [];
  const col = (k, s) => (s >> 4 === S.page[k] ? s & 15 : -1);
  if (S.play) {
    for (const k of ['808', '909']) {
      const s = stepOf(k), g = document.querySelector(`[data-grid="${k}"]`);
      for (let t = 0; t < 11; t++) { const c = col(k, S.dlen[k][t] && S.ph ? countOf(k) % S.dlen[k][t] : s); if (c >= 0) now.push(g.querySelector(`.dcell[data-t="${t}"][data-s="${c}"]`)); }
      const c = col(k, s); if (c >= 0) now.push(document.querySelectorAll(`[data-keys="${k}"] .sk`)[c]);
    }
    for (const k of ['A', 'B']) { const c = col(k, stepOf(k)); if (c >= 0) now.push(document.querySelector(`#u-${k} .cell.note[data-s="${c}"]`)); }
  }
  for (const e of lit) if (!now.includes(e)) e.classList.remove('ph');
  for (const e of now) e.classList.add('ph');
  lit = now;
}
const stepOf = k => (S.ph ? S.ph[PART_IX[k]] : S.step);
const countOf = k => { const i = 5 + 3 * PART_IX[k]; return S.ph[i] + S.ph[i + 1] * 128 + S.ph[i + 2] * 16384; };

// the FX rack: the reverb and the delay, then sends C and D, whose knobs are whatever the model chosen there has
const FXK = {
  plate: [['DECAY', 'RvDec'], ['TONE', 'RvTone'], ['LOW CUT', 'RvHPF'], ['LEVEL', 'RvLvl']],
  tape: [['TIME', 'DlTime'], ['FEEDBACK', 'DlFdbk'], ['TONE', 'DlTone'], ['LOW CUT', 'DlHPF'], ['TYPE', 'DlType'], ['WEAR', 'Wear'], ['PING', 'Ping'], ['LEVEL', 'DlLvl']],
};
function fxUnit() {
  const row = (c, n, s, note, knobs) => h('div', { class: 'fxslot ' + c }, h('div', { class: 'who' }, h('h3', {}, n), h('label', {}, s, note)), h('div', { class: 'knobs' }, knobs));
  const fixed = (c, n, s) => row(c, n, s, null, FXK[c].map(([l, name]) => knob(l, .3 + rnd() * .5, { arc: c === 'tape' ? '#2b2419' : '#7fb8ff', bind: [4, 0, name] })));
  const free = (c, v, s) => {
    const pick = h('select', { 'aria-label': s + ' model', onchange: () => { const p = dev.rows['4.' + v]?.[0]; if (p) { dev.set(p, pick.selectedIndex); dev.model(v); } } }, h('option', {}, 'OFF'));
    KNOBS.push({ label: 'MODEL', el: pick, bind: [4, v, 0], p: null, set(x) { if (!this.p) return;
      if (pick.length !== this.p.names.length) pick.replaceChildren(...this.p.names.map(m => h('option', {}, m)));
      pick.selectedIndex = Math.round(x * this.p.max); } });
    return row(c, 'FX ' + (v === 2 ? 'C' : 'D'), s, pick, [1, 2, 3, 4, 5].map(i => knob(i === 1 ? 'LEVEL' : '-', .5, { arc: '#7fb8ff', free: true, bind: [4, v, i] })));
  };
  const slots = [['SEND 1', 'REVERB', 'REV'], ['SEND 2', 'DELAY', 'DLY'], ['SEND 3', 'FX C', 'C'], ['SEND 4', 'FX D', 'D']];
  const rear = slots.map(([s, n, k]) => jg(s + ' · ' + n, jack(`fx.${k}.in`, 'IN', false), jack(`fx.${k}.out`, 'RETURN', true)));
  return unit('fx', 'FX RACK', 'REVERB · DELAY · TWO MORE OF YOUR CHOICE', COL.FX, 'fxu', h('div', {}, fixed('plate', 'REVERB', 'SEND 1'), fixed('tape', 'DELAY', 'SEND 2'), free('spring', 2, 'SEND 3'), free('chorus', 3, 'SEND 4')), rear);
}

const NEWER = () => h('span', { class: 'newer' }, 'NEEDS THE NEXT FM-1 UPDATE');   // shown when the FM-1's build has no command for it
function usbUnit() {
  const chs = ['MAIN L', 'MAIN R', '303A', '303B', '808 L', '808 R', '909 L', '909 R', 'FX L', 'FX R'];
  return unit('usb', 'USB AUDIO', 'TEN CHANNELS TO YOUR DAW', '#cfd2d7', 'anth', h('div', { class: 'panel usb' }, chs.map((c, i) => h('div', { class: 'ch' }, h('div', { class: 'meter', 'data-meter': 'usb' + i }, h('b')), c))),
    [jg('TO COMPUTER', ...chs.slice(0, 5).map((c, i) => jack('usb.' + i, c, false))), jg('\u00a0', ...chs.slice(5).map((c, i) => jack('usb.' + (i + 5), c, false)))], [h('span', { class: 'usbsay' }), NEWER()]);
}

// the song: a bar holds a pattern for each part (five places on the wire: a fifth part's is kept as it came), which parts are silent, and how often it plays
const PARTS = ['909', '808', 'A', 'B'], PART_NAME = ['909', '808', '303A', '303B'], NSONG = 192;
const patName = p => 'ABCD'[p >> 3] + ((p & 7) + 1);
function songUnit() {
  const small = (label, text, f) => h('button', { 'aria-label': label, onclick: f }, text);
  const partRow = PARTS.map((k, p) => h('div', { class: 'sbp', style: `--c:${COL[k]}` }, h('b', {}, PART_NAME[p]),
    small(PART_NAME[p] + ' previous pattern', '‹', () => songPat(p, -1)), h('output', { 'data-sp': p }, 'A1'), small(PART_NAME[p] + ' next pattern', '›', () => songPat(p, 1)),
    h('button', { class: 'm', 'data-sm': p, 'aria-pressed': 'false', 'aria-label': PART_NAME[p] + ' silent in this bar', onclick: () => songSet(b => { b.mute ^= 1 << p; }, 5, b => b.mute) }, 'MUTE')));
  const box = h('div', { class: 'song', id: 'song' }); songDrag(box);
  const edit = h('div', { class: 'songedit' }, h('strong', { id: 'songbar' }, 'BAR 1'), h('div', { class: 'sbps' }, partRow),
    h('div', { class: 'sbt' }, h('span', { class: 'grp' }, 'REPEAT', small('Repeat less', '−', () => songRep(-1)), h('output', { id: 'songrep' }, '×1'), small('Repeat more', '+', () => songRep(1))),
      small('Move the bar earlier', '◀ MOVE', () => songMove(S.bar, S.bar - 1)), small('Move the bar later', 'MOVE ▶', () => songMove(S.bar, S.bar + 1)),
      small('Insert a bar', 'INSERT', songIns), small('Delete the bar', 'DELETE', songDel), small('Add a bar at the end', 'ADD BAR', () => songLen(1)), small('Play from this bar', '▶ PLAY FROM HERE', songPlay)));
  return unit('song', 'SONG', 'TAP A BAR TO EDIT IT · DRAG TO REORDER', '#e8e2cc', 'anth', h('div', { class: 'panel' }, box, edit), [h('p', { class: 'hint' }, 'The song has no cables.')], NEWER());
}
const songSend = (op, bar, v = 0) => { if (!dev.out || !dev.full) return; dev.edited.SONG = Date.now(); dev.send(RK.SONGSET, op, bar & 127, bar >> 7, v); };
function songPick(i) { S.bar = i; songSend(11, i); drawSong(); }                       // (PLAY starts there)
function songSet(f, op, val) {        // change the picked bar (an empty song gets its first)
  if (!S.song.length) return songLen(1);
  const b = S.song[S.bar]; if (!b) return; f(b); songSend(op, S.bar, val(b)); drawSong();
}
const songPat = (p, d) => songSet(b => { b.pat[p] = (b.pat[p] + d + 32) % 32; }, p, b => b.pat[p]);
const songRep = d => songSet(b => { b.rep = Math.min(7, Math.max(0, b.rep + d)); }, 6, b => b.rep);
const copyBar = b => ({ pat: b.pat.slice(), mute: b.mute, rep: b.rep });
function songIns() { if (!S.song.length) return songLen(1); if (S.song.length >= NSONG) return; S.song.splice(S.bar, 0, copyBar(S.song[S.bar])); songSend(8, S.bar); drawSong(); }
function songDel() { if (!S.song.length) return; songSend(9, S.bar); S.song.splice(S.bar, 1); S.bar = Math.max(0, Math.min(S.bar, S.song.length - 1)); drawSong(); }
function songLen(d) {
  const n = S.song.length + d; if (n > NSONG) return;
  S.song.push(S.song.length ? copyBar(S.song[S.song.length - 1]) : { pat: (dev.ppat || [0, 0, 0, 0, 0]).slice(), mute: 0, rep: 0 });
  songSend(7, n); S.bar = n - 1; songSend(11, S.bar); drawSong(true);
}
function songMove(from, to) {         // out, in again elsewhere, and its settings written back
  if (to < 0 || to >= S.song.length || from === to) return;
  const [b] = S.song.splice(from, 1), at = Math.min(to, S.song.length - 1);
  songSend(9, from); songSend(8, at);
  if (to > at) { S.song.push(b); const l = S.song[at]; l.pat.forEach((x, p) => songSend(p, at, x)); songSend(5, at, l.mute); songSend(6, at, l.rep); } else S.song.splice(to, 0, b);
  b.pat.forEach((x, p) => songSend(p, to, x)); songSend(5, to, b.mute); songSend(6, to, b.rep);
  S.bar = to; drawSong(true);
}
function songPlay() { if (!S.song.length) return; songMode(true); songSend(11, S.bar); if (!dev.out) return; if (!S.play) return dev.send(RK.TRANSPORT, 1); S.again = Date.now(); dev.send(RK.TRANSPORT, 0); }        // (playing: once it has stopped)
function songMode(on) { if (dev.out) { if (dev.full) songSend(10, 0, on ? 1 : 0); return; } S.songOn = on; drawMode(); }    // (the lamp follows the FM-1)
const drawMode = () => document.querySelectorAll('[data-mode]').forEach(b => b.classList.toggle('on', (b.dataset.mode === 'song') === S.songOn));
function songDrag(box) {              // a mouse drags at once, a finger after a moment on the bar (sooner it scrolls)
  let from = -1, x0 = 0, on = false, t = 0, over = -1;
  const at = e => { const b = document.elementFromPoint(e.clientX, e.clientY)?.closest('.bar'); return b && box.contains(b) ? +b.dataset.b : -1; };
  const go = () => { on = true; box.children[from]?.classList.add('drag'); };
  const end = drop => { clearTimeout(t); for (const b of box.children) b.classList.remove('drag', 'over'); if (on && drop && over >= 0) { box.dataset.moved = 1; setTimeout(() => delete box.dataset.moved, 50); songMove(from, over); } from = -1; on = false; };
  box.addEventListener('pointerdown', e => { from = at(e); over = -1; x0 = e.clientX; if (from >= 0 && e.pointerType !== 'mouse') t = setTimeout(go, 350); });
  addEventListener('pointermove', e => { if (from < 0) return;
    if (!on) { if (Math.abs(e.clientX - x0) < 6) return; if (e.pointerType !== 'mouse') { clearTimeout(t); from = -1; return; } go(); }
    over = at(e); [...box.children].forEach((b, i) => b.classList.toggle('over', i === over && i !== from)); });
  addEventListener('pointerup', () => end(true)); addEventListener('pointercancel', () => end(false));
  box.addEventListener('touchmove', e => { if (on) e.preventDefault(); }, { passive: false });
  box.addEventListener('contextmenu', e => { if (from >= 0) e.preventDefault(); });
}
function drawSong(show) {
  const box = $('#song'); if (!box) return;
  S.bar = Math.max(0, Math.min(S.bar, S.song.length - 1));
  while (box.children.length > S.song.length) box.lastChild.remove();
  while (box.children.length < S.song.length) { const i = box.children.length;
    box.append(h('button', { class: 'bar', 'data-b': i, 'aria-label': 'Bar ' + (i + 1), onclick: () => { if (!box.dataset.moved) songPick(i); } }, h('span', {}, i + 1), ...PARTS.map(k => h('i', { style: `--c:${COL[k]}` })), h('small'))); }
  S.song.forEach((b, i) => { const e = box.children[i];
    PARTS.forEach((_, j) => { const p = b.pat[j], c = e.children[1 + j]; c.textContent = patName(p); c.classList.toggle('off', !!(b.mute >> j & 1)); });
    e.lastChild.textContent = b.rep ? '×' + (b.rep + 1) : ''; e.classList.toggle('cur', i === S.bar); e.setAttribute('aria-pressed', i === S.bar); });
  const b = S.song[S.bar];
  $('#songbar').textContent = b ? `BAR ${S.bar + 1} OF ${S.song.length}` : 'NO SONG YET: ADD A BAR'; $('#songrep').textContent = '×' + ((b?.rep || 0) + 1);
  document.querySelectorAll('[data-sp]').forEach(o => { o.textContent = b ? patName(b.pat[o.dataset.sp]) : '–'; });
  document.querySelectorAll('[data-sm]').forEach(o => o.setAttribute('aria-pressed', !!(b && b.mute >> o.dataset.sm & 1)));
  drawBarPlay(); if (show) box.children[S.bar]?.scrollIntoView({ block: 'nearest', inline: 'nearest' });
}
function drawBarPlay() { const box = $('#song'); for (const [i, e] of [...box.children].entries()) e.classList.toggle('playing', i === S.barPlay); }

// ---------------------------------------------------------------- cables (back view)
const CABLE_COL = ['#e8463c', '#f2c94c', '#4fb3ff', '#5be36a', '#d678ff', '#ff9628'];
// What a cable stands for on the FM-1. A part into an effect is its send, up; a return into another effect or into
// bus B is that return's send; a drum's own out into the reverb or the delay is the drum's own send; the kick's trigger
// into PUMP IN is the master compressor's PUMP BY. The parts into the mixer and the mixer into USB are always there.
const FIXED = [...[['909', '909'], ['808', '808'], ['A', 'A'], ['B', 'B']].map(([a, b]) => [a + '.out', 'mix.in.' + b]), ...['REV', 'DLY', 'C', 'D'].map(k => [`fx.${k}.out`, 'mix.in.' + k]),
  ['mix.main', 'usb.0'], ['mix.main', 'usb.1'], ['A.out', 'usb.2'], ['B.out', 'usb.3'], ['808.out', 'usb.4'], ['808.out', 'usb.5'], ['909.out', 'usb.6'], ['909.out', 'usb.7']];
const ROUTES = {};                    // 'out>in': the parameter [t, v, name]
PARTS.forEach((k, p) => [['fx.REV.in', 'REV'], ['fx.DLY.in', 'DLY'], ['fx.C.in', 'SEND C'], ['fx.D.in', 'SEND D'], ['mix.busb', 'BUS B']].forEach(([i, n]) => { ROUTES[`${k}.out>${i}`] = [5, p, n]; }));
const RET_V = { REV: 4, DLY: 5, C: 6, D: 7 }, RET_ORDER = ['C', 'D', 'DLY', 'REV'];     // (each feeds the ones after it only)
RET_ORDER.forEach((k, n) => { RET_ORDER.slice(n + 1).forEach(j => { ROUTES[`fx.${k}.out>fx.${j}.in`] = [4, RET_V[k], 'TO ' + j]; }); ROUTES[`fx.${k}.out>mix.busb`] = [4, RET_V[k], 'TO BUS B']; });
[['909', KIT909], ['808', KIT808]].forEach(([k, kit], t) => kit.forEach(([n], v) => { ROUTES[`${k}.${n}>fx.REV.in`] = [t, v, 'Rev']; ROUTES[`${k}.${n}>fx.DLY.in`] = [t, v, 'Dly']; }));
const PUMP = ['909.kick>mix.sc', '808.kick>mix.sc'];
const demoCable = new Set(['A.out>fx.DLY.in', '909.out>fx.REV.in', PUMP[0]]), lastSend = {};
const param = (t, v, name) => { const row = dev.rows[`${t}.${v}`]; return row && Object.values(row).find(q => norm(q.name) === norm(name)); };
function plugged(r) {
  if (!dev.out) return demoCable.has(r);
  const i = PUMP.indexOf(r);
  if (i >= 0) { const by = param(6, 0, 'PUMP BY')?.val; return param(6, 0, 'PUMP')?.val > 0 && (by === i || by === 2); }
  return param(...ROUTES[r])?.val > 0;
}
function plug(r, on) {                 // a cable in or out; put back, it has the level it had
  if (!dev.out) { on ? demoCable.add(r) : demoCable.delete(r); return drawCables(); }
  const i = PUMP.indexOf(r);
  if (i >= 0) {
    const amt = param(6, 0, 'PUMP'), by = param(6, 0, 'PUMP BY'), other = plugged(PUMP[1 - i]); if (!amt || !by) return;
    if (amt.val) lastSend.pump = amt.val;
    if (on) { dev.set(by, other ? 2 : i); if (!amt.val) dev.set(amt, lastSend.pump || 64); } else if (other) dev.set(by, 1 - i); else dev.set(amt, 0);
  } else {
    const p = param(...ROUTES[r]); if (!p) return;
    if (!on) lastSend[r] = p.val;
    dev.set(p, on ? lastSend[r] || 64 : 0);
  }
  drawCables();
}
const isRoute = r => r in ROUTES || PUMP.includes(r);
const cables = () => [...FIXED.map(c => [...c, true]), ...Object.keys(ROUTES).concat(PUMP).filter(plugged).map(r => [...r.split('>'), false])];
function armJack(b) {                  // the picked jack, and the ones it can go to
  document.querySelectorAll('.jack button').forEach(x => { x.classList.toggle('arm', x === b); x.classList.toggle('can', !!b && x !== b && isRoute(jackPair(b, x))); });
  document.body.classList.toggle('arming', !!b); S.arm = b;
}
const jackPair = (a, b) => (a.dataset.out === b.dataset.out ? '' : a.dataset.out === '1' ? `${a.dataset.jack}>${b.dataset.jack}` : `${b.dataset.jack}>${a.dataset.jack}`);
function jackClick(e) {
  const b = e.currentTarget, a = S.arm, id = b.dataset.jack;
  if (!a) return armJack(b);
  if (a === b) { armJack(null); for (const [o, i, fixed] of cables()) if (!fixed && (o === id || i === id)) plug(`${o}>${i}`, false); return; }   // twice: its cables out
  const r = jackPair(a, b);
  if (!isRoute(r)) return armJack(b);
  armJack(null); plug(r, !plugged(r));
}
let cableSoon = 0;
const cablesLater = () => { if (S.view === 'back' && !cableSoon) cableSoon = requestAnimationFrame(() => { cableSoon = 0; drawCables(); }); };
function drawCables() {
  const svg = $('#cables'); if (S.view !== 'back') return;
  svg.setAttribute('width', 0); svg.setAttribute('height', 0);
  const W = document.documentElement.scrollWidth, H = document.documentElement.scrollHeight;
  svg.setAttribute('width', W); svg.setAttribute('height', H); svg.setAttribute('viewBox', `0 0 ${W} ${H}`);
  const pos = id => { const b = document.querySelector(`[data-jack="${CSS.escape(id)}"]`); if (!b) return null; const r = b.getBoundingClientRect(); return [r.left + r.width / 2 + scrollX, r.top + r.height / 2 + scrollY]; };
  svg.innerHTML = cables().map(([o, i, fixed]) => {
    const p = pos(o), q = pos(i); if (!p || !q) return '';
    const sag = Math.min(220, 40 + Math.hypot(q[0] - p[0], q[1] - p[1]) * .25), c = CABLE_COL[[...o].reduce((x, ch) => x + ch.charCodeAt(0), 0) % CABLE_COL.length];
    const d = `M${p[0]} ${p[1]}C${p[0]} ${p[1] + sag} ${q[0]} ${q[1] + sag} ${q[0]} ${q[1]}`;
    if (fixed) return `<path data-cable="${o}>${i}" d="${d}" stroke="#8a8f98" stroke-width="2.5" fill="none" opacity=".45"/>`;
    return `<path data-cable="${o}>${i}" d="${d}" stroke="#0009" stroke-width="9" fill="none" transform="translate(2 4)"/><path d="${d}" stroke="${c}" stroke-width="7" fill="none" stroke-linecap="round"/><path d="${d}" stroke="#ffffff50" stroke-width="2" fill="none" transform="translate(-1 -1.5)"/>
      <circle cx="${p[0]}" cy="${p[1]}" r="8" fill="${c}" stroke="#000"/><circle cx="${q[0]}" cy="${q[1]}" r="8" fill="${c}" stroke="#000"/>`;
  }).join('');
}

// ---------------------------------------------------------------- perform view: the FM-1's PERFORM layer
const FX_A = ['REPEAT', 'TAPE STOP', 'REVERSE', 'FREEZE', 'HALF-TIME', 'DOUBLE-TIME', 'SEQ REVERSE', 'SHUFFLE', 'SCRATCH', 'GATE', 'SWING KILL', 'JUMP BACK', 'PAGE LOOP'];
const FX_B = ['LOW-PASS', 'HIGH-PASS', 'BAND', 'KILL LOW', 'KILL MID', 'KILL HIGH', 'DELAY THROW', 'ECHO FREEZE', 'REVERB WASH', 'CRUSH', 'DRIVE', 'PUMP', '303 ACID', 'OCTAVE UP', 'BUILD', 'DROP'];
const P = { on: 0, latched: 0, target: 0, len: 0, fall: 0, amt: [64, 64], x: 0, last: 0, flags: 0, held: new Map(), tap: {}, sent: 0 };
const PF = { TARGET: 32, LEN: 33, FALL: 34, AMT: 35, X: 37, STORE: 38, FILL: 39, QUANTISE: 40, RELOAD: 41, REC: 42, FILLBAR: 43, ALIVE: 127 };
const has = (m, fx) => !!(Math.floor(m / 2 ** fx) % 2);
const perf = (what, v) => { const m = { 39: 4, 40: 8 }[what]; if (!dev.out && m) { P.flags = v ? P.flags | m : P.flags & ~m; drawPerform(); }
  if (dev.out && dev.full) { P.sent = Date.now(); dev.send(RK.PERFORM, what, v); } };
const slide = (what, v) => { if (dev.out && dev.full) dev.late.set('perf' + what, [RK.PERFORM, what, v]), dev.timer || dev.flush(); };
function padDown(fx) {                 // held: on while held. Twice quickly: it stays. On a pad that stays: off
  if (has(P.latched, fx)) { P.latched -= 2 ** fx; P.on -= has(P.on, fx) ? 2 ** fx : 0; P.tap[fx] = 0; perf(fx, 0); return drawPerform(); }
  const twice = Date.now() - (P.tap[fx] || 0) < 300; P.tap[fx] = twice ? 0 : Date.now();
  P.last = fx; P.held.set(fx, twice); perf(fx, 1); drawPerform();
}
function padUp(fx) {
  if (!P.held.has(fx)) return;
  const stay = P.held.get(fx); P.held.delete(fx); perf(fx, stay ? 2 : 0);
  if (has(P.on, fx) !== stay) P.on += stay ? 2 ** fx : -(2 ** fx);
  if (stay && !has(P.latched, fx)) P.latched += 2 ** fx;
  drawPerform();
}
const letGo = () => [...P.held.keys()].forEach(fx => { P.held.set(fx, false); padUp(fx); });
setInterval(() => { if (P.held.size && Date.now() - P.sent > 700) perf(PF.ALIVE, 0); }, 500);     // (an FM-1 that hears nothing for 3 s lets go by itself)
addEventListener('pagehide', letGo); addEventListener('blur', letGo); document.addEventListener('visibilitychange', () => { if (document.hidden) letGo(); });
function buildPerform() {
  const pad = (n, fx, c) => { const b = h('button', { class: 'pad', 'data-fx': fx, style: `--c:${c}`, 'aria-pressed': 'false' }, n, h('i', {}, 'STAYS'));
    b.addEventListener('pointerdown', e => { if (e.button) return; try { b.setPointerCapture(e.pointerId); } catch (x) { /* a test's finger */ } padDown(fx); });
    for (const ev of ['pointerup', 'pointercancel', 'lostpointercapture']) b.addEventListener(ev, () => padUp(fx));
    b.addEventListener('keydown', e => { if ((e.key === ' ' || e.key === 'Enter') && !e.repeat) padDown(fx); if (e.key === ' ' || e.key === 'Enter') e.preventDefault(); });
    b.addEventListener('keyup', e => { if (e.key === ' ' || e.key === 'Enter') padUp(fx); }); b.addEventListener('blur', () => padUp(fx)); b.addEventListener('contextmenu', e => e.preventDefault()); return b; };
  const pick = (cls, names, key, what) => h('div', { class: 'seg wrap', role: 'group' }, names.map((n, i) => h('button', { [`data-${cls}`]: i, onclick: () => { P[key] = i; perf(what, i); drawPerform(); } }, n)));
  const range = (label, max, f) => { const r = h('input', { type: 'range', min: 0, max, 'aria-label': label }); r.addEventListener('input', () => f(+r.value)); return r; };
  const flag = (id, text, f) => h('button', { class: 'pbig', id, 'aria-pressed': 'false', onclick: f }, text);
  const xy = h('div', { class: 'xy', role: 'group', 'aria-label': 'Filter pad: sideways the master filter, up its resonance' }, h('span', { class: 'xl' }, 'LOW-PASS'), h('span', { class: 'xr' }, 'HIGH-PASS'), h('span', { class: 'xt' }, 'RESONANCE'), h('i'));
  const X = { label: 'FILTER', el: xy, bind: [6, 0, 13], p: null, v: .5, set(x) { this.v = x; dot(); } }, Y = { label: 'RESO', el: xy, bind: [6, 0, 10], p: null, v: .16, set(x) { this.v = x; dot(); } };
  const dot = () => { const i = xy.querySelector('i'); i.style.left = X.v * 100 + '%'; i.style.top = (1 - Y.v) * 100 + '%'; };
  KNOBS.push(X, Y); dot();
  const go = (k, x) => { x = Math.min(1, Math.max(0, x)); k.set(x); if (k.p) dev.set(k.p, Math.round(x * k.p.max)); };
  const to = e => { const r = xy.getBoundingClientRect(); let x = (e.clientX - r.left) / r.width; if (Math.abs(x - .504) < .025) x = 64 / 127; go(X, x); go(Y, 1 - (e.clientY - r.top) / r.height); };     // (the middle: open)
  xy.addEventListener('pointerdown', e => { xy.setPointerCapture(e.pointerId); to(e); }); xy.addEventListener('pointermove', e => { if (xy.hasPointerCapture(e.pointerId)) to(e); });
  const mutes = PARTS.map((k, i) => h('button', { class: 'pad mute', 'data-pm': i, 'aria-pressed': 'true', style: `--c:${COL[k]}`, 'aria-label': PART_NAME[i] + ' playing', onclick: e => { if (dev.out) dev.send(RK.MUTE, i, 127, e.currentTarget.getAttribute('aria-pressed') === 'true' ? 1 : 0); else tog(e); } }, PART_NAME[i]));
  $('#perform').append(h('p', { class: 'hint' }, 'Hold a pad for the effect. Tap it twice quickly and it stays; tap once more to stop it. ', NEWER()),
    h('div', { class: 'pset' }, h('b', {}, 'EFFECTS HIT'), pick('tg', ['ALL', 'DRUMS', 'BASSES', '909', '808', '303A', '303B'], 'target', PF.TARGET)),
    h('h3', { class: 'ph3' }, 'TIME AND RHYTHM'), h('div', { class: 'pads' }, FX_A.map((n, i) => pad(n, i, i ? 'var(--c909)' : 'var(--cMIX)'))),
    h('div', { class: 'pset' }, h('b', {}, 'REPEAT'), pick('rl', ['1 BAR', '1/2', 'BEAT', '1/8', '1/8T', '1/16', '1/16T', '1/32'], 'len', PF.LEN),
      h('span', { class: 'grp' }, 'PITCH FALL', h('button', { class: 'pstep', 'aria-label': 'Less fall', onclick: () => fall(-1) }, '−'), h('output', { id: 'pfall' }, '0'), h('button', { class: 'pstep', 'aria-label': 'More fall', onclick: () => fall(1) }, '+'))),
    h('h3', { class: 'ph3' }, 'TONE AND SPACE'), h('div', { class: 'pads' }, FX_B.map((n, i) => pad(n, 16 + i, i > 13 ? 'var(--cHOT)' : 'var(--cB)'))),
    h('div', { class: 'pset two' }, h('label', {}, h('b', { id: 'pamt' }, 'AMOUNT'), range('Effect amount', 127, v => { P.amt[0] = v; slide(PF.AMT, v); })), h('label', {}, h('b', {}, 'RESONANCE (LOW-PASS, HIGH-PASS, BAND)'), range('Effect resonance', 127, v => { P.amt[1] = v; slide(PF.AMT + 1, v); }))),
    h('div', { class: 'perfrow' }, h('div', {}, h('div', { class: 'pset', style: 'margin:0 0 8px' }, h('b', {}, 'MASTER FILTER'), h('button', { class: 'pstep wide', onclick: () => go(X, 64 / 127) }, 'OPEN')), xy),
      h('div', { class: 'xf' }, h('b', {}, 'PARTS'), h('div', { class: 'pads four' }, mutes),
        h('div', { class: 'pbigs' }, flag('pfill', 'FILL', () => perf(PF.FILL, P.flags & 4 ? 0 : 1)), flag('pbar', 'FILL NEXT BAR', () => perf(PF.FILLBAR, 1)), flag('pq', 'QUANTISE', () => perf(PF.QUANTISE, P.flags & 8 ? 0 : 1)),
          flag('prec', 'REC TO SONG', () => { if (dev.out && !S.play) return psay('Press PLAY first: the song records what you mute and cue.'); perf(PF.REC, P.flags & 16 ? 0 : 1); }), flag('preload', 'RELOAD', () => perf(PF.RELOAD, 1))),
        h('div', { class: 'ab' }, h('button', { class: 'pbig', id: 'psa', onclick: () => perf(PF.STORE, 0) }, 'STORE SCENE A'), h('button', { class: 'pbig', id: 'psb', onclick: () => perf(PF.STORE, 1) }, 'STORE SCENE B')),
        range('Scene crossfader', 127, v => { P.x = v; if (dev.full && (P.flags & 3) !== 3) psay('Store a sound as scene A and another as scene B, then slide between them.'); slide(PF.X, v); }), h('p', { class: 'say', id: 'psay' }, 'RELOAD stops every effect and brings back the sound as last saved.'))));
  drawPerform();
}
const psay = t => { $('#psay').textContent = t; };
const fall = d => { P.fall = Math.min(12, Math.max(0, P.fall + d)); perf(PF.FALL, P.fall); drawPerform(); };
const FX_AMT = new Set([1, 2, 3, 8, 9, 16, 17, 18, 25, 26, 27, 28]);                       // the effects with an amount
function drawPerform() {
  document.querySelectorAll('[data-fx]').forEach(b => { const fx = +b.dataset.fx, on = P.held.has(fx) || has(P.on, fx); b.classList.toggle('hot', on); b.classList.toggle('stays', has(P.latched, fx)); b.setAttribute('aria-pressed', on); });
  document.querySelectorAll('[data-tg]').forEach((b, i) => b.classList.toggle('on', i === P.target)); document.querySelectorAll('[data-rl]').forEach((b, i) => b.classList.toggle('on', i === P.len));
  $('#pfall').textContent = P.fall; const put = (l, v) => { const r = $(`[aria-label="${l}"]`); if (r && !r.matches(':active')) r.value = v; };
  put('Effect amount', P.amt[0]); put('Effect resonance', P.amt[1]); put('Scene crossfader', P.x);
  $('#pamt').textContent = 'AMOUNT: ' + (FX_AMT.has(P.last) ? (P.last < 16 ? FX_A[P.last] : FX_B[P.last - 16]) : 'THIS EFFECT HAS NONE');
  [['#psa', 1], ['#psb', 2], ['#pfill', 4], ['#pq', 8], ['#prec', 16]].forEach(([id, m]) => { $(id).setAttribute('aria-pressed', !!(P.flags & m)); });
}
function perfState(a) {               // PERFORM as the FM-1 has it
  const five = i => a.slice(i, i + 5).reduce((n, x, j) => n + x * 2 ** (7 * j), 0);
  Object.assign(P, { on: five(0), latched: five(5), target: a[10], len: a[11], fall: a[12], x: a[15], last: a[16], flags: a[17] }); P.amt = [a[13], a[14]];
  drawPerform();
}

// ---------------------------------------------------------------- build + demo clock
function build() {
  const r = $('#rack');
  r.append(h('p', { class: 'hint', id: 'backhint', hidden: true }, 'Tap an output, then an input: a cable goes in, and the send it stands for comes up. Do the same again to pull it out, or tap one jack twice to pull all of its cables. The thin grey lines are always there.'));
  r.append(mixerUnit(), bassUnit('A', 1), bassUnit('B', 2), drumUnit('808'), drumUnit('909'), fxUnit(), usbUnit(), songUnit());
  const j = $('#jump'); UNITS.forEach(u => j.append(h('a', { href: '#u-' + u.id, style: `--c:${u.col}` }, u.title)));
  buildPerform();
  drawSong();
  document.querySelectorAll('[data-view]').forEach(b => b.addEventListener('click', () => setView(b.dataset.view)));
  document.querySelectorAll('[data-mode]').forEach(b => b.addEventListener('click', () => songMode(b.dataset.mode === 'song')));
  $('#play').addEventListener('click', e => { if (dev.out) return dev.send(RK.TRANSPORT, S.play ? 0 : 1); S.play = !S.play; e.currentTarget.setAttribute('aria-pressed', S.play); paintHead(); });
  $('#connect').addEventListener('click', connect); $('#connectBt').addEventListener('click', connectBt);
  addEventListener('resize', () => { drawCables(); bars(); }); document.fonts?.ready.then(bars);
  $('#rec').addEventListener('click', e => { if (dev.out) dev.send(RK.TRANSPORT, 2); else tog(e); });
  document.querySelectorAll('[data-bpm]').forEach(b => hold(b, () => {
    S.bpm = Math.min(275, Math.max(20, Math.round(S.bpm) + +b.dataset.bpm)); $('#bpmLed').textContent = S.bpm.toFixed(1);
    const x = Math.round(S.bpm * 10); dev.send(RK.TRANSPORT, 3, x & 127, x >> 7); }));
  document.querySelectorAll('[data-pat]').forEach(b => b.addEventListener('click', () => {      // every part's pattern
    const p = ((dev.ppat?.[0] ?? 0) + +b.dataset.pat + 32) % 32; dev.send(RK.PATSEL, 127, p); }));
  ['A', 'B', '808', '909'].forEach(drawSteps);
  help(); bars();
  const p = new URLSearchParams(location.search); if (p.get('view')) setView(p.get('view'));
  if (p.get('step')) S.step = +p.get('step');
  tick();
}
function setView(v) {
  S.view = v; document.body.classList.toggle('back', v === 'back');
  document.querySelectorAll('[data-view]').forEach(x => x.classList.toggle('on', x.dataset.view === v));
  if (S.arm) armJack(null); letGo();
  $('#rack').hidden = v === 'perform'; $('#perform').hidden = v !== 'perform'; $('#jump').hidden = v === 'perform';
  $('#backhint').hidden = v !== 'back'; requestAnimationFrame(drawCables);
}
const reduce = matchMedia('(prefers-reduced-motion: reduce)');
function tick() {                      // the demo's clock: it stops when an FM-1 is there
  if (S.dev) return;
  if (S.play && !reduce.matches && !new URLSearchParams(location.search).has('still')) S.step = (S.step + 1) % 16;
  paintHead();
  document.querySelectorAll('[data-meter] b').forEach((b, i) => { b.style.height = (S.play ? 35 + ((Math.sin(S.step * 1.7 + i * 2.3) + 1) * 28) : 0) + '%'; });
  needle(S.play ? (S.step % 4 ? 2 : 5) : 0);
  setTimeout(tick, 60000 / S.bpm / 4);
}
const needle = db => $('#needle').setAttribute('transform', `rotate(${-50 + Math.min(20, db) * 5} 65 66)`);
// the FM-1's levels, 0.75 dB a step, 119 full: the main output, the parts (five places, the fifth is empty), the bus compressor in quarter dB, then what a computer records
const METER = ['909', '808', 'A', 'B'], bar = {};
function meters(a) {
  const put = (k, v) => { const b = bar[k] ||= document.querySelector(`[data-meter="${k}"] b`), now = Date.now(), x = Math.max(v ? Math.max(0, (v - 39) / 80) : 0, (b.lv || 0) - (now - (b.at || now)) / 700);   // (it falls 60 dB in 0.7 s)
    b.lv = Math.min(1, x); b.at = now; b.style.height = b.lv * 100 + '%'; };
  const usb = a.length > 7; put('L', usb ? a[7] : a[0]); put('R', usb ? a[8] : a[0]);
  METER.forEach((k, i) => put(k, a[1 + i])); needle(a[6] / 4);
  for (let i = 0; i < 10; i++) put('usb' + i, a[7 + i] || 0);
  const say = $('.usbsay'), t = usb ? 'STREAMING' : 'WAITING FOR A DAW'; if (say.textContent !== t) say.textContent = t;
}
// the transport stays in sight while the rack scrolls. On a phone only its row with PLAY does: the rows above it scroll away
function bars() {
  const t = $('#transport'), up = matchMedia('(max-width: 720px)').matches ? $('#play').offsetTop - 6 : 0;
  t.style.top = -up + 'px'; $('#jump').style.top = t.offsetHeight - up + 'px';
  document.documentElement.style.setProperty('--bars', t.offsetHeight - up + $('#jump').offsetHeight + 8 + 'px');
}
function hold(b, f) {                  // a button that repeats while held
  let t = 0; const stop = () => { clearTimeout(t); t = 0; };
  b.addEventListener('pointerdown', () => { f(); const again = ms => { t = setTimeout(() => { f(); again(90); }, ms); }; again(450); });
  for (const e of ['pointerup', 'pointerleave', 'pointercancel']) b.addEventListener(e, stop);
  b.addEventListener('keydown', e => { if (e.key === 'Enter' || e.key === ' ') { f(); e.preventDefault(); } });
}
// how to connect from this device, above the rack until an FM-1 is there
const iOS = /iPhone|iPad/.test(navigator.userAgent) || (navigator.maxTouchPoints > 1 && /Mac/.test(navigator.platform));
function help() {
  const say = $('#say'); if (!say) return;
  if (navigator.bluetooth) say.textContent = 'This is a demo until you connect. Turn the FM-1 on, press Bluetooth and choose the name that starts with ReBorn-1. If it isn\'t listed, disconnect it from any other device first.';
  else if (iOS) say.replaceChildren('On an iPhone or iPad, no regular browser can use Bluetooth: not Safari, Chrome or Brave. Install ',
    h('a', { href: 'https://apps.apple.com/app/bluefy-web-ble-browser/id1492822055' }, 'Bluefy'), ' from the App Store, open this page in it and press Bluetooth.');
  else say.textContent = 'This browser can\'t use Bluetooth. Open this page in Chrome or Edge, on a computer or on Android.' + (navigator.requestMIDIAccess ? ' With a cable, press USB.' : '');
}

// ---------------------------------------------------------------- Web MIDI
// The rack protocol (PROTOCOL.md): F0 7D 46 4C cmd args.. F7. On connect: HELLO, then each bound row's
// values (PARAM_GET) and names (PARAM_DESC), then SUBSCRIBE so the FM-1 tells us what changes on it.
const RK = { HELLO: 40, DESC: 41, GET: 42, SET: 43, TRANSPORT: 49, SUB: 51, PATSEL: 52, MUTE: 53, SOLO: 55, PERFORM: 54, PERF: 67, SONGGET: 68, SONGSET: 69, SONGCHANGED: 70, METERS: 58, CHANGE: 56, STATE: 57, PLAYHEAD: 59, PATGET: 47, STEPSET: 48, LENSET: 64, PATCHANGED: 60, ACCGET: 71, ARPGET: 72, ARPSET: 73, ARPDESC: 74, SCALESET: 75 };
const PART_IX = { '909': 0, '808': 1, A: 2, B: 3 };
const MUTE_MASK = [0x7FF, 0x7FF << 11, 1 << 22, 1 << 23];
const norm = s => s.toUpperCase().replace(/[^A-Z0-9]/g, '');
const ALIAS = { TUNING: 'TUNE', RELEASE: 'RELEAS', ENVMOD: 'ENVMOD', ACCDEC: 'ACCDEC', VOLUME: 'VOLUME' };
const dev = {
  out: null, rows: {}, wait: new Map(), lanes: [Promise.resolve()], lane: 0, patience: 400,
  send(cmd, ...a) { if (this.out) this.out.send([0xF0, 0x7D, 0x46, 0x4C, cmd, ...a.map(x => x & 127), 0xF7]); },
  // over Bluetooth a reply takes tens of milliseconds, so several requests are on their way at once (the FM-1 queues 16)
  link(out, lanes, patience) { this.out = S.out = out; this.lanes = Array.from({ length: lanes }, () => Promise.resolve()); this.patience = patience; },
  ask(cmd, key, ...a) {     // one request at a time in each lane, its reply or a timeout (no reply = no such thing)
    const l = this.lane++ % this.lanes.length, out = this.out;
    return (this.lanes[l] = this.lanes[l].then(() => new Promise(res => {
      if (!out || out !== this.out) return res(null);      // (that link is gone)
      const t = setTimeout(() => { this.wait.delete(key); res(null); }, this.patience);
      this.wait.set(key, d => { clearTimeout(t); this.wait.delete(key); res(d); });
      this.send(cmd, ...a);
    })));
  },
  // a turned knob: at once, then at most one value every 40 ms, the newest (Bluetooth would fall behind a fast hand)
  late: new Map(), timer: 0, edited: {}, reread: {},
  edit(k, cmd, ...a) { if (!this.out) return; this.edited[k] = Date.now(); this.send(cmd, PART_IX[k], ...a); },   // a part's steps, from the screen
  set(p, val) {
    p.touched = Date.now();
    if (val === p.val) { for (const k of KNOBS) if (k.p === p) k.set(val / p.max, true); return; }      // (between two values of a list: back onto the one it has)
    p.val = val; this.late.set(p, [RK.SET, p.t, p.v, p.i, val]); if (!this.timer) this.flush();
    for (const k of KNOBS) if (k.p === p) k.set(val / p.max, true);       // (another control may show it too)
    cablesLater();
  },
  flush() {
    this.timer = 0; if (!this.late.size) return;
    for (const f of this.late.values()) this.send(...f);
    this.late.clear(); this.timer = setTimeout(() => this.flush(), 40);
  },
  recv(d) {
    if (d[0] !== 0xF0 || d[1] !== 0x7D || d[2] !== 0x46 || d[3] !== 0x4C) return;
    const cmd = d[4], a = [...d.slice(5, d.length - 1)];
    if (cmd === RK.CHANGE) return this.changed(a[0], a[1], a[2], a[3]);
    if (cmd === RK.STATE) return this.state(a);
    if (cmd === RK.PERF) return perfState(a);
    if (cmd === RK.METERS) return meters(a);
    if (cmd === RK.SONGCHANGED) return this.readSong();
    if (cmd === RK.PLAYHEAD) { S.ph = a; paintHead(); return; }
    if (cmd === RK.PATCHANGED) return this.readPat(Object.keys(PART_IX).find(k => PART_IX[k] === a[0]));
    const key = cmd === RK.SONGGET || cmd === RK.PATGET || cmd === RK.ACCGET || cmd === RK.ARPGET || cmd === RK.ARPDESC ? `${cmd}.${a[0]}.${a[1]}` : cmd === RK.GET ? `${cmd}.${a[0]}.${a[1]}` : cmd === RK.DESC ? `${cmd}.${a[0]}.${a[1]}.${a[2]}` : `${cmd}`;
    const f = this.wait.get(key); if (f) f(a);
  },
  changed(t, v, i, val) {
    const p = this.rows[`${t}.${v}`]?.[i]; if (!p) return;
    const wait = 400 - (Date.now() - (p.touched || 0)); clearTimeout(p.echo);
    if (wait > 0) { p.echo = setTimeout(() => this.changed(t, v, i, val), wait); return; }     // (its echo must not pull at the hand)
    p.val = val; for (const k of KNOBS) if (k.p === p) k.set(val / p.max, true);
    cablesLater();
    if (t === 4 && (v === 2 || v === 3) && i === 0) this.model(v);
  },
  async model(v) {          // send C or D has another effect in it: other knobs
    await new Promise(r => setTimeout(r, 120));
    const g = await this.ask(RK.GET, `${RK.GET}.4.${v}`, 4, v); if (!g) return;
    await this.descs(4, v, g, [1, 2, 3, 4, 5]); this.bind(k => k.bind[0] === 4 && k.bind[1] === v);
  },
  // An undo, RELOAD or FACTORY RESET on the FM-1 changes many values and tells us none, so while a link is up the rows are
  // read again, one at a time; the first that differs has all the others read at once.
  async reread1(key) {
    const [t, v] = key.split('.').map(Number), row = this.rows[key], at = Date.now(), g = await this.ask(RK.GET, `${RK.GET}.${key}`, t, v);
    if (!g || this.rows[key] !== row) return false;
    const off = Object.values(row).filter(p => g[5 + p.i] !== p.val && !this.late.has(p) && (p.touched || 0) < at - 400);     // (not what a hand here just set)
    if ((t === 4 && (v === 2 || v === 3)) && off.some(p => p.i === 0)) this.changed(t, v, 0, g[5]);          // another effect: its knobs come with it
    else for (const p of off) this.changed(t, v, p.i, g[5 + p.i]);
    return off.length > 0;
  },
  async keepUp() {
    const out = this.out;
    for (let n = 0; this.out === out && out; n++) {
      await new Promise(r => setTimeout(r, 200));
      if (this.out !== out) return;
      if (document.visibilityState !== 'visible' || this.late.size) continue;
      const keys = Object.keys(this.rows);
      if (await this.reread1(keys[n % keys.length])) await Promise.all(keys.map(k => this.reread1(k)));
    }
  },
  async readPat(k, again) {        // a machine's steps in the pattern it plays
    if (!k) return;
    const own = () => Date.now() - (this.edited[k] || 0) < 400;       // steps on their way there: an answer now would be old
    if (own()) { clearTimeout(this.reread[k]); this.reread[k] = setTimeout(() => this.readPat(k), 450); return; }
    const p = PART_IX[k], pat = this.ppat?.[p] ?? 0, r = await this.ask(RK.PATGET, `${RK.PATGET}.${p}.${pat}`, p, pat);
    if (pat !== (this.ppat?.[p] ?? 0)) return;        // (it plays another by now, which is being read)
    if (!r) { if (this.out && !again) this.readPat(k, true); return; }
    if (own()) return this.readPat(k);
    S.len[k] = r[2];
    if (p < 2) {
      S.dlen[k] = Array.from({ length: 11 }, (_, t) => r[126 + t] || 0);
      S.pat[k].forEach((row, t) => row.forEach((_, s2) => { row[s2] = !!(r[6 + t * 10 + Math.floor(s2 / 7)] >> (s2 % 7) & 1); }));
    } else {
      S.line[k].forEach((st, s2) => { const note = r[6 + s2 * 2], f = r[7 + s2 * 2]; st.dnote = note; st.f = f; st.note = (f & 3) ? note : 0; st.acc = !!(f & 4); st.sl = !!(f & 8); });
    }
    drawSteps(k);
    if (p < 2 && this.accents !== false) await this.readAcc(k, p, pat);
    if (p >= 2 && this.arps) await this.readArp(k, p, pat);
  },
  async readArp(k, p, pat) {
    const q = await this.ask(RK.ARPGET, `${RK.ARPGET}.${p}.${pat}`, p, pat);
    if (!q || pat !== (this.ppat?.[p] ?? 0) || Date.now() - (this.edited[k] || 0) < 400) return;     // (a newer read comes)
    S.arp[k] = { val: q.slice(2, 18), mask: q[18] | q[19] << 7 }; drawArp(k);
  },
  async arpDescs() {             // what the arpeggiator's values are, and their names; a build before BETA 14 has none
    const one = async i => {
      let d = null, at = 0;
      do {
        const key = `arp.${i}.${at}`, r = this.known[key] || await this.ask(RK.ARPDESC, `${RK.ARPDESC}.${i}.${at}`, i, at); if (!r) return null;
        this.known[key] = r;
        const str = String.fromCharCode(...r.slice(4)).split('\0').slice(0, -1);
        d ||= { max: r[2], name: str[0], names: [] }; d.names.push(...str.slice(1));
        at = str.length > 1 ? d.names.length : 0;
      } while (at && at <= d.max);
      return d;
    };
    const first = await one(0); if (!first) return null;
    const all = [first, ...await Promise.all(Array.from({ length: 15 }, (_, i) => one(i + 1)))];
    return all.every(Boolean) ? all : null;
  },
  async readAcc(k, p, pat) {     // the drums' own accents; a build before BETA 14 has none, and doesn't answer
    const q = await this.ask(RK.ACCGET, `${RK.ACCGET}.${p}.${pat}`, p, pat);
    if (!q) { if (this.out && !this.accents) this.accents = false; return; }
    this.accents = true;
    if (pat !== (this.ppat?.[p] ?? 0) || Date.now() - (this.edited[k] || 0) < 400) return;     // (a newer read comes)
    S.acc[k].forEach((row, t) => row.forEach((_, s2) => { row[s2] = !!(q[2 + t * 10 + Math.floor(s2 / 7)] >> (s2 % 7) & 1); }));
    drawSteps(k);
  },
  async readSong(again) {        // the whole song, 16 bars an answer
    const own = () => Date.now() - (this.edited.SONG || 0) < 400;
    if (own()) { clearTimeout(this.reread.SONG); this.reread.SONG = setTimeout(() => this.readSong(), 450); return; }
    const bars = [], run = this.songRun = (this.songRun || 0) + 1;
    for (let at = 0, n = 1; at < n; at += 16) {
      const r = await this.ask(RK.SONGGET, `${RK.SONGGET}.${at & 127}.${at >> 7}`, at & 127, at >> 7);
      if (run !== this.songRun) return;
      if (!r) { if (this.out && !again) this.readSong(true); return; }
      if (own()) return this.readSong();
      n = r[2] | r[3] << 7;
      for (let i = 4; i + 6 < r.length; i += 7) bars.push({ pat: r.slice(i, i + 5), mute: r[i + 5], rep: r[i + 6] });
    }
    S.song = bars; drawSong();
  },
  state(a) {                // playing, rec, BPM x10, patterns, cue, song, part mutes, track mutes, solos
    const pp = a.slice(4, 9), was = this.ppat; this.ppat = pp;
    if (!was || pp.some((x, i) => x !== was[i])) Object.keys(PART_IX).forEach(k => { if (!was || pp[PART_IX[k]] !== was[PART_IX[k]]) this.readPat(k); });
    S.dev = true; S.play = !!a[0]; S.bpm = (a[2] | a[3] << 7) / 10;
    $('#play').setAttribute('aria-pressed', S.play); $('#rec').setAttribute('aria-pressed', !!a[1]); if (!S.play) paintHead();
    S.songOn = !!a[10]; drawMode();
    if (S.again && !S.play) { if (Date.now() - S.again < 3000) this.send(RK.TRANSPORT, 1); S.again = 0; }
    if (a.length > 24) { const at = a[24] | a[25] << 7, was = S.barPlay; S.barPlay = S.play && S.songOn ? at : -1; if (was !== S.barPlay) drawBarPlay(); if (!S.play && at !== S.bar && at < S.song.length && Date.now() - (this.edited.SONG || 0) > 400) { S.bar = at; drawSong(); } }
    $('#bpmLed').textContent = S.bpm.toFixed(1);
    const pat = a[4]; $('#patLed').textContent = 'ABCD'[pat >> 3] + ((pat & 7) + 1);
    let mute = 0; for (let i = 0; i < 5; i++) mute += a[11 + i] * 2 ** (7 * i);
    let vmute = 0, solo = 0; for (let i = 0; i < 4; i++) { vmute += (a[16 + i] || 0) * 2 ** (7 * i); solo += (a[20 + i] || 0) * 2 ** (7 * i); }
    document.querySelectorAll('.strip').forEach((st, i) => { if (i > 3) return;
      st.querySelector('.m').setAttribute('aria-pressed', (mute & MUTE_MASK[i]) === MUTE_MASK[i]);
      st.querySelector('.s').setAttribute('aria-pressed', !!(solo & (MUTE_MASK[i] | (i < 2 ? 1 << 25 + i : 0)))); });   // (or a drum of it)
    document.querySelectorAll('[data-pm]').forEach((b, i) => b.setAttribute('aria-pressed', (mute & MUTE_MASK[i]) !== MUTE_MASK[i]));
    ['909', '808'].forEach((k, i) => document.querySelectorAll(`[data-grid="${k}"] .tms button`).forEach(b =>
      b.setAttribute('aria-pressed', !!((b.className === 's' ? solo : vmute) >> (i * 11 + +b.dataset.t) & 1))));
    for (const k of ['909', '808', 'A', 'B']) {
      const p = pp[PART_IX[k]], bar = document.querySelector(`[data-bar="${k}"]`);
      bar.querySelectorAll('.pn').forEach((b, j) => b.classList.toggle('on', j === (p & 7))); bar.querySelectorAll('.pbk').forEach((b, j) => b.classList.toggle('on', j === p >> 3));
    }
  },
  // a row's parameters (name, range, names of its values). They only change with the firmware, so a page that
  // comes back reads them from the browser: seconds less over Bluetooth
  async descs(t, v, g, which) {
    const key = `${t}.${v}`, row = this.rows[key] ||= {}, free = t === 4 && (v === 2 || v === 3);
    const got = await Promise.all(which.map(async i => (!free && this.known[`${key}.${i}`]) || this.ask(RK.DESC, `${RK.DESC}.${key}.${i}`, t, v, i)));
    for (const [j, d] of got.entries()) {
      const i = which[j]; if (!d) continue;
      if (!free) this.known[`${key}.${i}`] = d;
      const str = d.slice(7), parts = []; let cur = [];
      for (const c of str) { if (c === 0) { parts.push(String.fromCharCode(...cur)); cur = []; } else cur.push(c); }
      row[i] = Object.assign(row[i] || {}, { t, v, i, list: d[3], max: d[4] || 127, def: d[5], val: g[5 + i], name: parts[0], unit: parts[1], names: parts.slice(2) });
    }
  },
  bind(which) {             // each control to its parameter, by name (or by index: sends C and D)
    for (const k of KNOBS) {
      if (!k.bind || (which && !which(k))) continue;
      const row = this.rows[`${k.bind[0]}.${k.bind[1]}`]; if (!row) continue;
      const by = k.bind[2], want = norm(typeof by === 'string' ? by : ALIAS[norm(k.label)] || k.label);
      const p = typeof by === 'number' ? row[by] : Object.values(row).find(q => norm(q.name) === want) || Object.values(row).find(q => norm(q.name).startsWith(want.slice(0, 4)));
      k.p = p || null; if (!p) continue;
      if (k.free) { k.el.hidden = p.name === '-'; k.el.querySelector('label').textContent = p.name; k.el.querySelector('svg').setAttribute('aria-label', p.name); }
      k.set(p.val / p.max, true);
    }
  },
  async load(lab) {
    const hello = await this.ask(RK.HELLO, `${RK.HELLO}`, 1);
    if (!hello) { lab.textContent = 'FM-1: not ReBorn-1'; return false; }
    const want = [...new Set(KNOBS.filter(k => k.bind).map(k => `${k.bind[0]}.${k.bind[1]}`).concat('4.6', '4.7'))];      // (C's and D's returns: the cables)
    const cache = 'rack ' + String.fromCharCode(...hello), ver = /DEV/i.test(cache) ? null : cache;
    try { this.known = JSON.parse(ver && localStorage.getItem(ver)) || {}; } catch (e) { this.known = {}; }
    let n = 0; this.rows = {};
    await Promise.all(want.map(async key => {
      const [t, v] = key.split('.').map(Number), g = await this.ask(RK.GET, `${RK.GET}.${t}.${v}`, t, v);
      if (!g) return;
      const mask = g[2] | g[3] << 7 | g[4] << 14;
      await this.descs(t, v, g, [...Array(16).keys()].filter(i => mask >> i & 1));
      lab.textContent = `FM-1: reading ${++n}/${want.length}`;
    }));
    this.arps = await this.arpDescs(); document.body.classList.toggle('noarp', !this.arps); S.arp = { A: null, B: null }; ['A', 'B'].forEach(drawArp);
    if (!this.out) return false;
    try { if (ver) localStorage.setItem(ver, JSON.stringify(this.known)); } catch (e) { /* a private window: read again next time */ }
    this.bind();
    S.dev = true; this.ppat = null;
    this.edited = {}; this.full = !!await this.ask(RK.SONGGET, `${RK.SONGGET}.0.0`, 0, 0);     // an older build has no song, PERFORM or levels to give
    if (!this.out) return false;
    document.body.classList.toggle('older', !this.full);
    this.send(RK.SUB, 1 | 2 | 4); if (this.full) this.readSong(); else { S.song = []; drawSong(); }
    cablesLater();
    this.keepUp();
    return true;
  },
};
let awake = null;                      // the screen stays on while an FM-1 is there
const stayAwake = async () => { try { if (dev.out && document.visibilityState === 'visible') awake = await navigator.wakeLock?.request('screen'); } catch (e) { /* not here */ } };
document.addEventListener('visibilitychange', stayAwake);
async function start(lab, how) {       // a link is up: read the FM-1's state
  lab.textContent = 'FM-1: connecting';
  const out = dev.out;
  if (!await dev.load(lab) || dev.out !== out) return;
  $('#connect').classList.toggle('ok', how === 'usb');
  $('#connectBt').classList.toggle('ok', how === 'bt');
  lab.textContent = 'FM-1 connected'; bars();
  document.body.classList.add('live');
  document.querySelectorAll('[data-meter] b').forEach(b => { b.style.height = 0; }); needle(0);
  stayAwake();
}
async function connect() {
  const lab = $('#connLabel');
  if (!navigator.requestMIDIAccess) { lab.textContent = 'No USB here'; return; }
  try {
    const m = await navigator.requestMIDIAccess({ sysex: true });
    const out = [...m.outputs.values()].find(o => /FM-?1|ReBorn|X0X/i.test(o.name));
    const inp = [...m.inputs.values()].find(o => /FM-?1|ReBorn|X0X/i.test(o.name));
    if (!out || !inp) { lab.textContent = 'FM-1 not found'; return; }
    inp.onmidimessage = e => onMidi(e.data);
    const air = /ReBorn-1 [0-9A-F]{4}/i.test(out.name);      // the computer's own Bluetooth MIDI port: slower replies
    dev.link(out, air ? 6 : 1, air ? 2000 : 400);
    await start(lab, 'usb');
  } catch (e) { lab.textContent = 'MIDI blocked'; }
}
function onMidi(d) { if (d[0] === 0xF0) dev.recv(d); }

// ---------------------------------------------------------------- Web Bluetooth
// The same frames over Bluetooth MIDI, straight from the page: no pairing, no MIDI settings. Chrome and Edge on
// computers and Android have it; Safari has neither this nor Web MIDI, so an iPhone or iPad needs a browser app that does.
const BT_MIDI = '03b80e5a-ede8-4b33-a751-6ce34ec4c700', BT_IO = '7772e5db-3868-4112-a1a9-f2669d106bf3';
function btPacket(d, ms) {              // one SysEx frame as a BLE MIDI packet: header, time, F0 .., time, F7
  const lo = 0x80 | ms & 127;
  return new Uint8Array([0x80 | ms >> 7 & 63, lo, ...d.slice(0, -1), lo, 0xF7]);
}
function btReader(done) {                 // the SysEx frames out of BLE MIDI packets; a frame may span several
  let sx = null;
  return d => {
    for (let i = 1; i < d.length; i++) {
      if (!(d[i] & 0x80)) { if (sx) sx.push(d[i]); continue; }
      const st = d[i + 1];                // a time, then a status (or a running status's data)
      if (!(st & 0x80)) continue;
      i++;
      if (st === 0xF0) sx = [0xF0];
      else if (st === 0xF7) { if (sx) done(new Uint8Array([...sx, 0xF7])); sx = null; }
      else if (st < 0xF8) sx = null;
    }
  };
}
async function connectBt() {
  const lab = $('#btLabel');
  if (!navigator.bluetooth) { lab.textContent = 'No Bluetooth here'; $('#say').scrollIntoView({ block: 'center' }); $('#say').classList.add('look'); return; }
  try {
    const d = await navigator.bluetooth.requestDevice({ filters: [{ services: [BT_MIDI] }, { namePrefix: 'ReBorn-1' }], optionalServices: [BT_MIDI] });
    let tries = 0, heard = null, read = null;
    const listen = (o, ev, f) => { if (o.addEventListener) o.addEventListener(ev, f); else o['on' + ev] = f; };
    const link = async () => {
      lab.textContent = 'FM-1: connecting';
      const io = await (await (await d.gatt.connect()).getPrimaryService(BT_MIDI)).getCharacteristic(BT_IO);
      read = btReader(onMidi);
      if (heard !== io) { heard = io; listen(io, 'characteristicvaluechanged', e => { if (heard === io) read(new Uint8Array(e.target.value.buffer, e.target.value.byteOffset, e.target.value.byteLength)); }); }
      await io.startNotifications();
      let q = Promise.resolve();        // (one write at a time: the browser refuses a second)
      dev.link({ send(f) { q = q.then(() => (io.writeValueWithoutResponse ? io.writeValueWithoutResponse(btPacket(f, Date.now() & 8191)) : io.writeValue(btPacket(f, Date.now() & 8191)))).catch(() => {}); } }, 6, 2000);
      await start(lab, 'bt');
      tries = 0;
    };
    const lost = async () => {
      if (dev.out) dev.link(null, 1, 400);
      P.held.clear(); drawPerform();
      $('#connectBt').classList.remove('ok'); document.body.classList.remove('live');
      while (tries++ < 5) {
        lab.textContent = 'FM-1 lost: trying again';
        await new Promise(r => setTimeout(r, 1000 * tries));
        try { return await link(); } catch (e) { /* again */ }
      }
      lab.textContent = 'Bluetooth';
    };
    listen(d, 'gattserverdisconnected', lost);
    await link();
  } catch (e) { console.warn(e); lab.textContent = e.name === 'NotFoundError' ? 'Bluetooth' : 'Bluetooth failed: try again'; }
}
window.rackDev = dev; // (for tests: a fake MIDI port can drive it)

build();
