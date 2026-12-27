// node web/rack/test_bt.cjs (needs Playwright): the rack page over Web Bluetooth, against a fake FM-1 that
// speaks Bluetooth MIDI: 20-byte notifications, 30 ms late, one write at a time, and the link drops once.
const { chromium } = require('playwright');
const fix = require(__dirname + '/test_fixture.json');
const ok = (c, m) => { console.log(`${c ? 'ok' : 'FAIL'} ${m}`); if (!c) process.exitCode = 1; };
(async () => {
  const b = await chromium.launch(); const pg = await b.newPage({ viewport: { width: 1400, height: 900 } });
  await pg.addInitScript(fix => {
    const sent = window.__sent = [], map = {}; window.__bad = 0; window.__links = 0;
    const key = f => { const a = f.slice(4, -1), n = { 41: 3, 42: 2, 47: 2 }[a[0]] || 0; return a.slice(0, n + 1).join('.'); };
    for (const r of fix) map[key(r)] = r;
    const io = { oncharacteristicvaluechanged: null, busy: false,
      async startNotifications() {},
      async writeValueWithoutResponse(p) {
        if (this.busy) { window.__bad++; throw new Error('GATT operation already in progress'); }
        this.busy = true; await new Promise(r => setTimeout(r, 2)); this.busy = false;
        p = [...p];                           // header, time, F0 .. , time, F7
        if (!(p[0] & 0x80) || !(p[1] & 0x80) || p[2] !== 0xF0 || !(p.at(-2) & 0x80) || p.at(-1) !== 0xF7) { window.__bad++; return; }
        const f = [...p.slice(2, -2), 0xF7]; sent.push(f);
        const r = map[key(f)]; if (r) setTimeout(() => window.__notify(r), 30);
      } };
    window.__notify = f => {                  // as the FM-1 splits a long one: a header on every packet
      let out = [0x80, 0x85];
      const flush = () => { const u = new Uint8Array([0, ...out]); io.oncharacteristicvaluechanged({ target: { value: new DataView(u.buffer, 1) } }); out = [0x80]; };
      for (const c of f.slice(0, -1)) { if (out.length === 20) flush(); out.push(c); }
      if (out.length > 18) flush();         // (the closing time and F7 stay together)
      out.push(0x85, 0xF7); flush();
    };
    const d = window.__dev = { gatt: { async connect() { window.__links++; return { async getPrimaryService() { return { async getCharacteristic() { return io; } }; } }; } } };
    Object.defineProperty(navigator, 'bluetooth', { value: { async requestDevice(o) { window.__asked = o; return d; } } });
  }, fix);
  pg.on('pageerror', e => ok(false, 'page error: ' + e.message));
  await pg.goto('file://' + __dirname + '/index.html?still');
  const up = () => pg.waitForFunction(() => /connected/.test(document.querySelector('#btLabel').textContent), null, { timeout: 15000 }).catch(async e => { console.log('stuck at', await pg.textContent('#btLabel'), await pg.evaluate(() => [window.__bad, window.__sent.length, JSON.stringify(window.__sent.at(-1))])); throw e; });
  const t = Date.now(); await pg.click('#connectBt'); await up();
  console.log(await pg.textContent('#btLabel'), Date.now() - t, 'ms');
  ok(await pg.evaluate(() => KNOBS.every(k => k.p)), 'every control is live');
  ok(await pg.evaluate(() => window.__bad) === 0, 'one write at a time, well formed');
  await pg.evaluate(() => window.__notify([0xF0, 0x7D, 0x46, 0x4C, 56, 2, 0, 0, 10, 0xF7]));
  ok(await pg.evaluate(() => rackDev.rows['2.0'][0].val) === 10, 'a change on the FM-1 arrives');
  await pg.focus('#u-A [aria-label="RESO"]'); await pg.keyboard.press('ArrowUp'); await pg.waitForTimeout(50);
  ok(await pg.evaluate(() => window.__sent.at(-1)[4]) === 43, 'a turned knob goes out');
  await pg.evaluate(() => window.__dev.ongattserverdisconnected());
  await up(); ok(await pg.evaluate(() => window.__links) === 2, 'a lost link comes back');
  await b.close();
})();
