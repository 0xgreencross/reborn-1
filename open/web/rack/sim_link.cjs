// The rack page over a pretend Web Bluetooth link to the firmware itself, running in the simulator (needs Playwright and
// build/host/x0x_host, or SIM=PATH): for test_sim.cjs and test_random.cjs. The link is as the FM-1's: 20-byte notifications,
// one write at a time, 15 ms each way. RACK=URL opens a page that is online.
const { chromium } = require('playwright'), { spawn, execFileSync } = require('child_process');
const fs = require('fs'), os = require('os'), path = require('path');
const root = path.join(__dirname, '../..');
module.exports = async ok => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'rack-')), fifo = path.join(dir, 'in');
  execFileSync('mkfifo', [fifo]);
  const sim = spawn('stdbuf', ['-oL', process.env.SIM || path.join(root, 'build/host/x0x_host'), fifo, dir], { env: { ...process.env, X0X_RACK_HEADS: '1' } });
  const pipe = fs.createWriteStream(fifo), clock = setInterval(() => pipe.write('wait 20\n'), 20);
  const b = await chromium.launch(process.env.RACK && process.env.HTTPS_PROXY ? { proxy: { server: process.env.HTTPS_PROXY } } : {}), cx = await b.newContext({ viewport: { width: 1280, height: 900 } }), pg = await cx.newPage();
  pg.on('pageerror', e => ok(false, 'page error: ' + e.message));
  pg.on('console', m => { if (m.type() !== 'log') console.log('console:', m.text()); });
  const last = {}; let buf = '';            // the newest frame of each command, as the firmware sent it
  sim.stdout.on('data', d => {
    buf += d; const lines = buf.split('\n'); buf = lines.pop();
    for (const l of lines) {
      let m, f;
      if ((m = /^rack reply: (.*)/.exec(l))) f = m[1].trim().split(' ').map(x => parseInt(x, 16));
      else if ((m = /^rack push (\d+):(.*)/.exec(l))) f = [0xF0, 0x7D, 0x46, 0x4C, +m[1], ...m[2].trim().split(' ').map(Number), 0xF7];
      else continue;
      last[f[4]] = last[`${f[4]}.${f[5]}.${f[6]}`] = f.slice(5, -1); pg.evaluate(f => window.__notify && window.__notify(f), f).catch(() => {});
    }
  });
  // (the page asks too, all the time: the answer about this row, pattern or bar)
  const ask = async (...a) => { const k = [42, 47, 68, 71, 72].includes(a[0]) ? a.slice(0, 3).join('.') : a[0]; delete last[k]; pipe.write('rack ' + a.join(' ') + '\n'); for (let i = 0; i < 200 && !last[k]; i++) await new Promise(r => setTimeout(r, 5)); return last[k]; };
  const value = async (t, v, i) => (await ask(42, t, v))[5 + i];
  await pg.exposeFunction('__write', f => { pipe.write('rack ' + f.join(' ') + '\n'); });
  await pg.addInitScript(() => {
    const on = {}; window.__bad = 0; window.__writes = 0; let busy = false;
    const io = { async startNotifications() {}, addEventListener(e, f) { on[e] = f; },
      async writeValueWithoutResponse(p) {
        if (busy) { window.__bad++; throw new Error('GATT operation already in progress'); }
        busy = true; await new Promise(r => setTimeout(r, 15)); busy = false; window.__writes++; window.__write([...p.slice(6, -2)]);
      } };
    window.__notify = f => {
      let out = [0x80, 0x85]; const flush = () => { const u = new Uint8Array(out); setTimeout(() => on.characteristicvaluechanged({ target: { value: new DataView(u.buffer) } }), 15); out = [0x80]; };
      for (const c of f.slice(0, -1)) { if (out.length === 20) flush(); out.push(c); }
      if (out.length > 18) flush(); out.push(0x85, 0xF7); flush();
    };
    const d = window.__dev = { addEventListener(e, f) { on[e] = f; }, gatt: { async connect() { return { async getPrimaryService() { return { async getCharacteristic() { return io; } }; } }; } } };
    window.__drop = () => on.gattserverdisconnected();
    Object.defineProperty(navigator, 'bluetooth', { value: { async requestDevice() { return d; } } });
  });
  const wait = ms => pg.waitForTimeout(ms), txt = s => pg.textContent(s);
  const up = () => pg.waitForFunction(() => document.querySelector('#btLabel').textContent === 'FM-1 connected', null, { timeout: 30000 });
  await pg.goto(process.env.RACK || 'file://' + __dirname + '/index.html');
  const close = async () => { clearInterval(clock); pipe.end(); sim.kill(); await b.close(); fs.rmSync(dir, { recursive: true }); };
  process.on('exit', () => sim.kill());
  sim.on('exit', c => { if (c) ok(false, 'the simulator stopped: ' + c); });
  return { pg, pipe, last, ask, value, wait, txt, up, close };
};
