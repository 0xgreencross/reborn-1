// node web/rack/test_link.cjs (needs Playwright). The fixture is the simulator's replies: rack 40/41/42 in
// build/host/x0x_host (see tests/scenarios/rackproto.x0x for the command form).
// the rack page against a fake FM-1 that answers with replies captured from the simulator
const { chromium } = require('playwright');
const fix = require(__dirname + '/test_fixture.json');
(async () => {
  const b = await chromium.launch(); const pg = await b.newPage({ viewport: { width: 1400, height: 900 } });
  await pg.addInitScript(fix => {
    const sent = []; window.__sent = sent;
    const key = d => { const a = d.slice(4, d.length - 1); const c = a[0];
      return c === 47 ? `47.${a[1]}.${a[2]}` : c === 42 ? `42.${a[1]}.${a[2]}` : c === 41 ? `41.${a[1]}.${a[2]}.${a[3]}` : `${c}`; };
    const map = {}; for (const r of fix) { const a = r.slice(4, r.length - 1); const c = a[0];
      map[c === 47 ? `47.${a[1]}.${a[2]}` : c === 42 ? `42.${a[1]}.${a[2]}` : c === 41 ? `41.${a[1]}.${a[2]}.${a[3]}` : `${c}`] = r; }
    const inp = { name: 'FM-1 MIDI', onmidimessage: null };
    const out = { name: 'FM-1 MIDI', send(d) { d = [...d]; sent.push(d); const r = map[key(d)];
      if (r) setTimeout(() => inp.onmidimessage({ data: new Uint8Array(r) }), 1); } };
    window.__frame = a => inp.onmidimessage({ data: new Uint8Array([0xF0, 0x7D, 0x46, 0x4C, ...a, 0xF7]) });
    window.__push = (t, v, i, val) => inp.onmidimessage({ data: new Uint8Array([0xF0, 0x7D, 0x46, 0x4C, 56, t, v, i, val, 0xF7]) });
    navigator.requestMIDIAccess = async () => ({ inputs: new Map([['i', inp]]), outputs: new Map([['o', out]]) });
  }, fix);
  pg.on('pageerror', e => console.log('PAGEERR', e.message));
  await pg.goto('file://' + __dirname + '/index.html?still');
  await pg.click('#connect');
  await pg.waitForFunction(() => /connected/.test(document.querySelector('#connLabel').textContent), null, { timeout: 30000 });
  console.log(await pg.textContent('#connLabel'));
  // which knobs got bound
  console.log('unmatched:', await pg.evaluate(() => KNOBS.filter(k => k.bind && !k.p).map(k => k.label + '@' + k.bind.join('.'))));
  // a push from the device moves 303 A cutoff
  await pg.evaluate(() => window.__push(2, 0, 0, 10));
  const cut = await pg.evaluate(() => [...document.querySelectorAll('#u-A [aria-label="CUTOFF"]')].map(e => e.getAttribute('aria-valuenow')));
  console.log('303A cutoff after push 10/127:', cut);
  // turn a knob with the keyboard: a PARAM_SET goes out
  await pg.focus('#u-A [aria-label="RESO"]'); await pg.keyboard.press('ArrowUp');
  const last = await pg.evaluate(() => window.__sent.filter(d => d[4] === 43).slice(-1)[0]);
  console.log('last SET:', last);
  const unbound = await pg.evaluate(() => [...document.querySelectorAll('.knob label')].length);
  console.log('knobs total', unbound);
  // a STATE push: playing, 126.0 BPM, 303 A on pattern 11 (B3), 303 B muted
  await pg.evaluate(() => window.__frame([57, 1, 0, 108, 9, 0, 0, 10, 0, 0, 127, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 2, 0, 0, 32]));
  console.log('state:', await pg.evaluate(() => [document.querySelector('#play').getAttribute('aria-pressed'), document.querySelector('#bpmLed').textContent,
    [...document.querySelectorAll('#u-A .patsel .grp button.on')].slice(0, 2).map(b => b.textContent).join(''), document.querySelectorAll('.strip')[3].querySelector('.m').getAttribute('aria-pressed')]));
  // the STATE's solos (the 909's SD, the whole 808), and the S buttons
  const lit = await pg.evaluate(() => [...document.querySelectorAll('.ms button[aria-pressed="true"]')].map(b => b.getAttribute('aria-label') || b.textContent).join(', '));
  console.log(lit === '909 solo, 808 solo, 303 2 mute, SD solo' ? 'mutes and solos lit' : 'FAIL lit: ' + lit);
  await pg.click('[data-grid="909"] .tms .s[data-t="2"]');
  console.log('drum solo sends:', await pg.evaluate(() => window.__sent.slice(-1)[0].slice(4, -1)));
  await pg.click('.strip .s');
  console.log('strip solo sends:', await pg.evaluate(() => window.__sent.slice(-1)[0].slice(4, -1)));
  await pg.click('#play');
  console.log('play click sends:', await pg.evaluate(() => window.__sent.slice(-1)[0].slice(4, -1)));
  await pg.click('#u-A .patsel .pn >> nth=3');
  console.log('pattern click sends:', await pg.evaluate(() => window.__sent.slice(-1)[0].slice(4, -1)));
  // the patterns come over with the STATE: the 909 grid shows the FM-1's hits; a grid click writes a step
  await pg.evaluate(() => window.__frame([57, 0, 0, 108, 9, 0, 0, 0, 0, 0, 127, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]));
  await pg.waitForTimeout(500);
  console.log('909 hits on screen:', await pg.evaluate(() => document.querySelectorAll('[data-grid="909"] .dcell.on').length),
    '303 A notes:', await pg.evaluate(() => [...document.querySelectorAll('#u-A .cell.note.on')].map(c => c.textContent).join(' ')));
  await pg.click('[data-grid="909"] .dcell[data-t="1"][data-s="3"]');
  console.log('grid click sends:', await pg.evaluate(() => window.__sent.slice(-1)[0].slice(4, -1)));
  await pg.screenshot({ path: '/tmp/rb/linked.png', clip: { x: 0, y: 0, width: 1400, height: 900 } });
  await b.close();
})();
