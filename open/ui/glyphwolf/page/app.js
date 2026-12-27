// The drawn FM-1 that runs the four proposals, and the page around it.
import { Px, un } from './core/px.js';
import { Model, BLACK_X } from './core/model.js';

const IDS = ['rb', 'm1', 'm2', 'xx'];
const INFO = {
  rb: { kind: 'As close to ReBirth as possible',
    idea: 'You stand right in front of the rack: real faceplates between wooden cheeks, at one and a half to three times life size. Press FX twice and it turns round, with a patch cable for every send, as thick as its amount.',
    good: ['If you know ReBirth you already know this one.', 'All four machines stay in view while you turn knobs.', 'The cables show the routing better than any list.'],
    weak: ['The most detail of the four, so the smallest parts.', 'It looks like a loved classic, not like something new.', 'Its mute, song and pattern pages carry the most words.'],
    cost: ['1.3 %', '36 to 45 KB'] },
  m1: { kind: 'Monochrome, ink on paper',
    idea: 'The four parts are a troupe printed in black ink. The 909 kicks on the kick, tips his hat on the hi-hat and claps on the clap. The 808’s skirt swells with the boom. The 303s are two birds that stretch to the note. Turn a value up and more ink covers the page.',
    good: ['Readable in daylight and from across a table.', 'You see what each part plays without reading a word.', 'Five papers to choose from, including black.'],
    weak: ['The jokes (boot is kick, hat is hi-hat) work in English.', 'Knob names are narrow capitals.', 'Hold FX is its fullest screen.'],
    cost: ['2.1 %', 'about 35 KB'] },
  m2: { kind: 'Monochrome, light on black',
    idea: 'Everything is one wire of light, and sound bends it. A kick cuts a gorge, a hat is a crag, a bass note a flat hill. A silent part lies straight. The moon carries the pattern number and is full when the bar ends.',
    good: ['Made for a dark room.', 'The value you turn is the shape you see.', 'The calmest of the four, and the smallest.'],
    weak: ['Thin lines read slower than solid shapes in daylight.', 'You need a minute to learn what the shapes mean.', 'Hold FX is dense, with 27 small signs.'],
    cost: ['3.8 %', '30 to 36 KB'] },
  xx: { kind: 'Fully innovative, in colour',
    idea: 'Every pattern is a record sleeve that you can play. Kicks are half-discs on the floor, hats are teeth at the top, the 303s are ribbons. One rule covers mutes, filters and chance: solid sounds, hollow is silent. Effects do to the picture what they do to the sound.',
    good: ['I know of no groovebox that looks or works like this.', 'Each pattern has its own face, so you find it by sight.', 'Every black key group is a part: left mutes, right solos.'],
    weak: ['A busy pattern makes a busy poster.', 'It repaints the most, so it needs the most care to keep the sound safe.', 'Fourteen of the effects sit on a second bank.'],
    cost: ['5.2 %', 'about 40 KB'] },
};
const JOBS = [
  ['Mute the 303A', 'First black key', 'Third black key', 'Fourth black key', 'Left key of the third black group'],
  ['Write a clap', 'SEQ, black key 7, a white key', 'SEQ, black key 7, a white key', 'SEQ, black key 7, a white key', 'SEQ, black key 7, a white key'],
  ['Sweep the filter', 'KNOB 1', 'KNOB 1', 'KNOB 1', 'KNOB 1'],
  ['Repeat the beat', 'Hold FX and the first black key', 'Hold FX and the first black key', 'Hold black key 6', 'Hold FX and the first white key'],
  ['Delay on the 303A', 'FX twice, KNOB 2', 'FX, black key 2, KNOB 3', 'LFO, SELECT to DELAY, KNOB 3', 'FX, KNOB 1'],
  ['Bend a 303 note', 'Hold its step, KNOB 1', 'Hold its step, KNOB 1', 'Hold its step, KNOB 1', 'Hold its step, press a piano key'],
];
const $ = (id) => document.getElementById(id);
const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text !== undefined) e.textContent = text; return e; };
const still = (id, n, alt) => { const i = el('img'); i.src = `img/${id}-${n}.png`; i.alt = alt; i.width = i.height = 720; i.loading = n === 'live' ? 'eager' : 'lazy'; return i; };
const P = {};
const calm = matchMedia('(prefers-reduced-motion: reduce)').matches;

// ---- the running proposal
let id = 'm1', S, g, ui, latch = false, script = null, stop = -1, all = false;
const parts = {};                                              // control name -> its element, with put(down)
const lcd = $('lcd').getContext('2d'), tiny = $('tiny').getContext('2d'), img = lcd.createImageData(240, 240), px = new Uint32Array(img.data.buffer);
const RGB = new Uint32Array(65536); for (let c = 0; c < 65536; c++) { const [r, gr, b] = un(c); RGB[c] = 0xff000000 | (b << 16) | (gr << 8) | r; }

function send(name, down) {                                     // a key (w3, b0) or a button goes down or up
  const m = /^([wb])(\d+)$/.exec(name), set = m ? S.held[m[1]] : S.held.btn, v = m ? +m[2] : name;
  if (set.has(v) === down) return;
  set[down ? 'add' : 'delete'](v); parts[name].classList.toggle('dn', down);
  if (m) P[id].key(m[1], v, down, S, ui); else P[id].btn(name, down, S, ui);
}
const angle = {};
function turn(name, d) {
  for (let i = 0; i < Math.abs(d); i++) P[id].turn(name, Math.sign(d), S, ui);
  angle[name] = (angle[name] || 0) + d * 15; parts[name].style.setProperty('--a', angle[name] + 'deg');
  const e = parts[name]; e.classList.add('dn'); clearTimeout(e.t); e.t = setTimeout(() => e.classList.remove('dn'), 350);
}
function tick(dt) { S.tick(dt); P[id].frame(g, S, ui, dt); }
function paint() {
  for (let i = 0; i < 57600; i++) px[i] = RGB[g.b[i]];
  lcd.putImageData(img, 0, 0); tiny.putImageData(img, 0, 0);
  const l = P[id].lights(S, ui), lamp = (e, v = 0) => { if (e.v === v) return; e.v = v; e.style.setProperty('--l', Math.min(1, v)); e.classList.toggle('bli', v === 2); };
  l.w.forEach((v, i) => lamp(parts['w' + i], v)); l.b.forEach((v, i) => lamp(parts['b' + i], v)); BTNS.forEach((b) => lamp(parts[b], l.btn[b]));
}
function letAll() { for (const k in parts) if (parts[k].classList.contains('dn') && !parts[k].classList.contains('k')) send(k, false); }
function start(next, playing = true) {
  if (S) letAll(); id = next; script = null; S = new Model(); g = new Px(); ui = P[id].init(S) || {}; tick(50);
  if (playing) { send('PLAY', true); tick(50); send('PLAY', false); }
  $('play').dataset.p = id; [...$('tabs').children].forEach((b) => b.setAttribute('aria-pressed', b.dataset.id === id));
  for (const k of [...BTNS, ...ENC]) parts[k].lastChild.textContent = P[id].relabel[k]?.toLowerCase().replace(/^knob \d$|^column \d$/, 'top row') .replace(/^./, (c) => c.toUpperCase()) || '';
  ['K1', 'K2', 'K3', 'K4'].forEach((k) => { if (parts[k].lastChild.textContent === 'Top row') parts[k].lastChild.textContent = 'See screen'; });
  $('stops').replaceChildren(...P[id].tour.map((t, i) => { const li = el('li'), b = el('button', '', t.title); b.onclick = () => { all = false; goTo(i); }; li.append(b); return li; }));
  note(P[id].name, P[id].line); $('cap').hidden = true; mark(-1); paint();
}
const note = (h, p) => { $('st').textContent = h; $('sx').textContent = p; };
function mark(i) { stop = i; [...$('stops').children].forEach((li, j) => (j === i ? li.firstChild.setAttribute('aria-current', 'step') : li.firstChild.removeAttribute('aria-current'))); $('tour').textContent = all && script ? 'Stop the tour' : 'Play the whole tour'; }

// ---- the tours: a small script language (the same as shot.js)
function* run(text) {
  for (const line of text.split('\n')) {
    const [c, a, b] = line.trim().split(/\s+/);
    if (c === 'play') { if (!S.playing) { send('PLAY', true); yield 60; send('PLAY', false); } }
    else if (c === 'press' || c === 'key') { send(a, true); yield 160; send(a, false); yield 60; }
    else if (c === 'hold') { send(a, true); yield 50; } else if (c === 'let') { send(a, false); yield 50; }
    else if (c === 'turn') { for (let i = 0; i < Math.abs(+b); i++) { turn(a, Math.sign(+b)); yield 25; } }
    else if (c === 'wait') yield +a;
  }
}
function goTo(i) {                                              // each stop goes on from the one before, so play those quickly first
  const keep = all; if (stop !== i - 1 || script) { start(id, false); all = keep; for (let j = 0; j < i; j++) for (const ms of run(P[id].tour[j].do)) { for (let t = ms; t > 0; t -= 50) S.tick(50); tick(1); } }
  const t = P[id].tour[i]; note(t.title, t.say); $('cap').textContent = t.say; $('cap').hidden = false; show(); script = { it: run(t.do), left: 500 }; mark(i);
}
function show() { const r = $('lcd').getBoundingClientRect(); if (r.top < 0 || r.bottom > innerHeight) $('fm').scrollIntoView({ behavior: calm ? 'auto' : 'smooth', block: 'start' }); }   // the screen must be in view while a tour runs
function hands() { $('cap').hidden = true; if (script) { script = null; all = false; letAll(); mark(-1); } }   // the person takes over
function follow(dt) {
  if (!script) return; script.left -= dt;
  while (script && script.left <= 0) { const n = script.it.next(); if (!n.done) script.left += n.value; else { script = null; if (all && stop + 1 < P[id].tour.length) { goTo(stop + 1); script.left = 1400; } else { all = false; mark(stop); } } }
}

// ---- controls
const BTNS = ['OCT-', 'OCT+', 'FX', 'SEL', 'ENV', 'LFO', 'EDIT', 'GLO', 'HOME', 'SAVE', 'ARP', 'SEQ', 'PLAY', 'REC'], ENC = ['SELECT', 'PRESETS', 'ALGO', 'K1', 'K2', 'K3', 'K4'];
function press(e, name) {
  let since = 0, down = false;
  const on = (stay) => { hands(); if (e.kept) { e.kept = false; send(name, false); return; } down = true; e.kept = stay; since = performance.now(); send(name, true); };
  const off = () => { if (!down) return; down = false; if (e.kept) return; const s = S; setTimeout(() => { if (s === S && !down && !e.kept) send(name, false); }, Math.max(0, 70 - (performance.now() - since))); };
  e.addEventListener('pointerdown', (ev) => { if (ev.button) return; if (ev.pointerType !== 'touch' || !e.closest('.keys')) e.setPointerCapture(ev.pointerId); on(latch || ev.shiftKey); });
  for (const t of ['pointerup', 'pointercancel', 'lostpointercapture', 'blur']) e.addEventListener(t, off);
  e.addEventListener('keydown', (ev) => { if ((ev.key === ' ' || ev.key === 'Enter') && !ev.repeat) { ev.preventDefault(); on(latch || ev.shiftKey); } });
  e.addEventListener('keyup', (ev) => { if (ev.key === ' ' || ev.key === 'Enter') { ev.preventDefault(); off(); } });
  e.addEventListener('contextmenu', (ev) => ev.preventDefault());
}
function button(name) { const e = el('button', 'b'); e.append(el('span', '', name), el('small')); parts[name] = e; press(e, name); return e; }
function knob(name, label) {
  const e = el('div', 'k'); e.append(el('i'), el('span', '', label), el('small')); parts[name] = e;
  Object.assign(e, { tabIndex: 0 }); e.setAttribute('role', 'spinbutton'); e.setAttribute('aria-label', label + ' knob, arrow keys turn it');
  let y = null, acc = 0; const move = (d) => { hands(); turn(name, d); };
  e.addEventListener('pointerdown', (ev) => { y = ev.clientY - ev.clientX; acc = 0; e.setPointerCapture(ev.pointerId); });
  e.addEventListener('pointermove', (ev) => { if (y === null) return; const n = ev.clientY - ev.clientX; acc += y - n; y = n; const c = Math.trunc(acc / 7); if (c) { acc -= c * 7; move(c); } });
  for (const t of ['pointerup', 'pointercancel']) e.addEventListener(t, () => { y = null; });
  let wh = 0; e.addEventListener('wheel', (ev) => { ev.preventDefault(); wh -= ev.deltaY; const c = Math.trunc(wh / 30); if (c) { wh -= c * 30; move(Math.max(-4, Math.min(4, c))); } }, { passive: false });
  e.addEventListener('keydown', (ev) => { const d = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1, PageUp: 8, PageDown: -8 }[ev.key]; if (d) { ev.preventDefault(); move(d); } });
  return e;
}
{
  const m = el('div', 'k off'); m.append(el('i'), el('span', '', 'MASTER'), el('small', '', 'Volume'));
  const oct = el('div', 'oct'); oct.append(button('OCT-'), button('OCT+'));
  $('enc').append(m, knob('SELECT', 'SELECT'), knob('PRESETS', 'PRESETS'), knob('ALGO', 'ALGORITHM'), oct);
  $('kn').append(...[1, 2, 3, 4].map((n) => knob('K' + n, 'KNOB ' + n)));
  $('bs').append(...BTNS.slice(2).map(button));
  for (let i = 0; i < 16; i++) { const e = el('button', 'w'); e.append(el('span', '', i + 1)); e.setAttribute('aria-label', 'White key ' + (i + 1)); parts['w' + i] = e; press(e, 'w' + i); $('kb').append(e); }
  BLACK_X.forEach((x, i) => { const e = el('button', 'bk'); e.style.left = x / 16 * 100 + '%'; e.setAttribute('aria-label', 'Black key ' + (i + 1)); parts['b' + i] = e; press(e, 'b' + i); $('kb').append(e); });
}
$('latch').onclick = () => { latch = !latch; $('latch').setAttribute('aria-pressed', latch); if (!latch) for (const k in parts) if (parts[k].kept) { parts[k].kept = false; send(k, false); } };
$('reset').onclick = () => { all = false; start(id); };
$('tour').onclick = () => { if (all && script) { hands(); return; } all = true; stop = -2; goTo(0); };

// ---- the page below
function build() {
  for (const i of IDS) {
    const p = P[i], t = INFO[i], b = el('button'), d = el('span'); b.dataset.id = i; d.append(el('b', '', p.name), el('span', '', t.kind)); b.append(still(i, 'live', ''), d); b.onclick = () => { all = false; start(i); }; $('tabs').append(b);
    const s = el('section', 'band prop'), n = el('div', 'in'), h = el('header'), x = el('div'), go = el('button', 'go', 'Play it on the FM-1'); s.dataset.p = i; s.id = p.name.toLowerCase().replace(/[^a-z]+/g, '-');
    go.onclick = () => { all = false; start(i); $('play').scrollIntoView({ behavior: calm ? 'auto' : 'smooth' }); };
    x.append(el('h2', '', p.name), el('p', '', t.kind + '. ' + t.idea), go); h.append(x, still(i, 'live', p.name + ', main screen while playing'));
    const st = el('div', 'st'); p.stills.forEach(([c], k) => { const f = el('figure'); f.append(still(i, 's' + (k + 1), ''), el('figcaption', '', c)); st.append(f); });
    const gb = el('div', 'gb'); for (const [w, l] of [['What is good', t.good], ['What is weak', t.weak]]) { const c = el('div'), u = el('ul'); u.append(...l.map((q) => el('li', '', q))); c.append(el('h3', '', w), u); gb.append(c); }
    const q = el('div'); q.append(el('h3', '', 'What it needs'), el('p', '', `It repaints ${t.cost[0]} of the screen per frame on its main screen, and should take ${t.cost[1]} of memory. The memory is an estimate.`)); gb.append(q);
    const de = el('details'), dl = el('dl'); de.append(el('summary', '', `Where every feature is (${p.coverage.length})`), dl); p.coverage.forEach(([f, k]) => { const r = el('div'); r.append(el('dt', '', f[0].toUpperCase() + f.slice(1)), el('dd', '', k)); dl.append(r); });
    n.append(h, st, gb, de); s.append(n); $('props').append(s);
    const z = el('figure'); z.append(still(i, 'zero', `${p.name}: its 0 beside its 8`), el('figcaption', '', p.name)); $('zero').append(z);
  }
  const table = (t, head, rows) => { const th = el('thead'), tr = el('tr'), tb = el('tbody'); tr.append(...head.map((c) => el('th', '', c))); th.append(tr); rows.forEach((r) => { const e = el('tr'); r.forEach((c, k) => { const q = el(k ? 'td' : 'th', '', c); if (k) q.dataset.l = head[k]; e.append(q); }); tb.append(e); }); t.append(th, tb); };
  table($('jobs'), ['', ...IDS.map((i) => P[i].name)], JOBS);
  table($('cost'), ['', 'Screen repainted per frame', 'Memory'], IDS.map((i) => [P[i].name, ...INFO[i].cost]));
}
await Promise.all(IDS.map(async (i) => { P[i] = (await import(`./proposals/${i}.js`)).default; }));
build(); start('m1', !calm);

let last = 0, seen = true; const eye = new IntersectionObserver((e) => { seen = e[0].isIntersecting; }); eye.observe($('fm'));
requestAnimationFrame(function loop(now) {
  requestAnimationFrame(loop); if (now - last < 32) return; const dt = Math.min(100, now - last || 33); last = now; if (!seen) return;
  follow(dt); tick(dt); paint();
});
window.addEventListener('blur', () => { if (!script) for (const k in parts) if (!parts[k].kept && parts[k].classList.contains('dn') && !parts[k].classList.contains('k')) send(k, false); });
