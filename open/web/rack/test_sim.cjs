// node web/rack/test_sim.cjs [SCREENSHOT_DIR]: every control of the rack page against the firmware in the simulator (sim_link.cjs):
// what the page does must arrive there, and what happens there must show.
const shots = process.argv[2], ok = (c, m) => { console.log(`${c ? 'ok' : 'FAIL'} ${m}`); if (!c) process.exitCode = 1; };
(async () => {
  const { pg, pipe, last, ask, value, wait, txt, up, close } = await require('./sim_link.cjs')(ok);
  let t0 = Date.now(); await pg.click('#connectBt'); await up().catch(async e => { console.log('stuck:', await txt('#btLabel')); throw e; }); console.log('connected in', Date.now() - t0, 'ms'); await wait(1200);
  const loose = await pg.evaluate(() => KNOBS.filter(k => k.bind && !k.p).map(k => k.label + '@' + k.bind.join('.')));
  ok(!loose.length, 'every control has its parameter ' + loose);
  ok(await pg.evaluate(() => KNOBS.every(k => k.bind)), 'and none is only for show');
  // knobs and faders
  const drag = async (sel, dy) => { const e = pg.locator(sel).first(); await e.scrollIntoViewIfNeeded(); const r = await e.boundingBox(), x = r.x + r.width / 2, y = r.y + r.height / 2;
    await pg.mouse.move(x, y); await pg.mouse.down(); for (let i = 1; i <= 30; i++) { await pg.mouse.move(x, y + dy * i / 30); await wait(8); } await pg.mouse.up(); await wait(700); };
  const shown = s => pg.locator(s).first().getAttribute('aria-valuenow').then(Number);
  const w0 = await pg.evaluate(() => window.__writes);
  await drag('#u-A [aria-label="CUTOFF"]', -60); ok(await value(2, 0, 0) === await shown('#u-A [aria-label="CUTOFF"]') && await value(2, 0, 0) !== 48, 'a dragged knob ends on the same value on both');
  console.log('writes for a 30-move drag:', await pg.evaluate(() => window.__writes) - w0);
  for (const [n, t, v, i] of [['909 level', 5, 0, 0], ['303B level', 5, 3, 0], ['REVERB level', 4, 4, 8], ['Master level', 4, 0, 0]]) {
    const was = await value(t, v, i); await drag(`[aria-label="${n}"]`, 40); const is = await value(t, v, i); ok(is !== was && is === await shown(`[aria-label="${n}"]`), `fader ${n}: ${was} to ${is}`); }
  await pg.click('.inbtn'); await pg.click('[aria-label="REVERB mute"]'); await pg.click('#u-A .sw button'); await wait(200);
  ok(await value(6, 1, 8) === 1 && await value(4, 4, 10) === 1 && await value(2, 0, 5) === 1, 'the bus compressor\'s IN, a return\'s mute, the 303\'s wave');
  await pg.click('[aria-label="REVERB mute"]');
  // a 303 line
  await pg.click('#u-B .cell.note[data-s="2"]'); await pg.click('#u-B .keys [data-n="7"]'); await pg.click('#u-B .pb [aria-label="ACCENT"]'); await wait(300);
  let p = await ask(47, 3, 0); const n0 = p[10], f0 = p[11];
  ok(n0 % 12 === 7 && f0 & 1 && await txt('#u-B .cell.note[data-s="2"]') === await pg.evaluate(n => noteName(n), n0), 'a 303 step gets the key\'s note');
  await pg.click('#u-B .pb [aria-label="UP"]'); await pg.click('#u-B .pb [aria-label="ACCENT"]'); await wait(300); p = await ask(47, 3, 0); ok(p[10] === n0 + 12 && (p[11] ^ f0) === 4, 'UP and ACCENT');
  await pg.click('#u-B .pb [aria-label="REST"]'); await wait(300); p = await ask(47, 3, 0); ok(!(p[11] & 3), 'REST');
  // its arpeggiator: every value, every name, a scale of one's own
  const arp = async () => (await ask(72, 3, 0)).slice(2), pickArp = async (i, v) => { await pg.selectOption(`[data-arps="B"] [data-arp="${i}"]`, { index: v }); await wait(700); };
  ok(await pg.evaluate(() => { const l = [...document.querySelectorAll('[data-arps="B"] select')]; return l.length === 16 && l.every((s, i) => !s.disabled && s.length === rackDev.arps[i].max + 1 && [...s.options].every(o => o.text && o.text !== 'undefined')); }), 'the arpeggiator: 16 values, each with all its names');
  { let good = true; for (let i = 0; i < 16; i++) { const m = await pg.evaluate(i => rackDev.arps[i].max, i), v = i === 12 ? 3 : Math.max(1, m >> 1); await pickArp(i, v); if ((await arp())[i] !== v) { good = false; console.log('value', i, v, await arp()); } } ok(good, 'each one arrives'); }
  const a0 = await arp(); await pg.click('[data-arps="B"] [data-sn]:not([disabled]) >> nth=0'); await wait(900); const a1 = await arp();
  ok(a1[12] === 47 && ((a0[16] | a0[17] << 7) ^ (a1[16] | a1[17] << 7)).toString(2).replace(/0/g, '') === '1' && await pg.locator('[data-arps="B"] [data-arp="12"]').evaluate(s => s.selectedOptions[0].text) === 'USER 1', 'a note tapped: a scale of the user\'s, one note apart');
  if (shots) await pg.locator('#u-B').screenshot({ path: shots + '/303B.png' });
  pipe.write('rack 73 3 0 0\n'); await wait(900); ok(await pg.locator('[data-arps="B"] [data-arp="0"]').evaluate(s => s.selectedIndex) === 0, 'set on the FM-1, it shows here');
  // drums, lengths, pages
  const hit = async (s, t = 0) => { const q = await ask(47, 0, 0); return q[6 + t * 10 + Math.floor(s / 7)] >> s % 7 & 1; };
  for (let i = 0; i < 4; i++) await pg.click('#u-909 [aria-label="Longer"]'); await wait(400);
  ok((await ask(47, 0, 0))[2] === 20 && await txt('#u-909 .len') === '20', 'the 909 is 20 steps long');
  await pg.click('#u-909 .pg >> nth=1'); const h0 = await hit(18); await pg.click('#u-909 .dcell[data-t="0"][data-s="2"]'); await wait(300); ok(await hit(18) === 1 - h0, 'a step on its second page');
  const own = async (s, t = 0) => (await ask(71, 0, 0))[2 + t * 10 + Math.floor(s / 7)] >> s % 7 & 1, cell = '#u-909 .dcell[data-t="3"][data-s="5"]';
  if (await hit(21, 3)) { await pg.click(cell); await wait(300); if (await hit(21, 3)) { await pg.click(cell); await wait(300); } }
  await pg.click(cell); await wait(300); ok(await hit(21, 3) === 1 && await own(21, 3) === 0, 'a step on');
  await pg.click(cell); await wait(900); ok(await hit(21, 3) === 1 && await own(21, 3) === 1 && await pg.locator(cell + '.acc').count() === 1, 'pressed again, it is accented');
  await pg.click(cell); await wait(300); ok(await hit(21, 3) === 0 && await own(21, 3) === 0, 'and then off');
  if (shots) await pg.locator('#u-909').screenshot({ path: shots + '/909.png' });
  for (let i = 0; i < 4; i++) await pg.click('#u-909 [aria-label="Shorter"]');
  // effects
  for (const [n, i] of [['TAPE', 0], ['WIDTH', 1]]) { const s = `#u-fx [aria-label="${n}"]`, was = await value(4, 1, i); await drag(s, was > 64 ? 40 : -40);
    const is = await value(4, 1, i); ok(is !== was && is === await shown(s), `the delay's ${n}, by its own number: ${was} to ${is}`); }
  await pg.selectOption('[aria-label="SLOT C model"]', { index: 1 }); await wait(900);
  const names = await pg.locator('.fxslot.spring .knob:not([hidden]) label').allTextContents(); ok(await value(4, 2, 0) === 1 && names.length > 1 && !names.includes('-'), 'send C\'s model brings its knobs: ' + names);
  // what the FM-1 changes without a word (an undo): the page reads it by itself
  for (const c of ['press HOME', 'tap REC', 'release HOME']) { pipe.write(c + '\n'); await wait(150); }
  let undone = false; for (let i = 0; i < 24 && !undone; i++) { await wait(500); undone = await value(4, 2, 0) === 0 && await pg.evaluate(() => rackDev.rows['4.2'][0].val) === 0; } ok(undone, 'an undo on the FM-1 shows on the page');
  // the transport
  await pg.locator('[data-bpm="1"]').click(); await wait(200); await pg.click('#play'); await wait(900);
  const st = last[57]; ok(st[0] === 1 && (st[2] | st[3] << 7) === Math.round(parseFloat(await txt('#bpmLed')) * 10), 'PLAY, and the tempo'); console.log('tempo', await txt('#bpmLed'));
  ok(await pg.evaluate(() => S.ph && document.querySelectorAll('.ph').length) > 3, 'the step lights run');
  if (shots) { await pg.evaluate(() => scrollTo(0, 0)); await pg.screenshot({ path: shots + '/desk.png' }); await pg.screenshot({ path: shots + '/desk-full.png', fullPage: true }); }
  await pg.click('#u-808 .pn >> nth=2'); await wait(2600); ok(last[57][5] === 2 && await pg.evaluate(() => document.querySelectorAll('[data-bar="808"] .pn')[2].classList.contains('on')), 'the 808 changes pattern at the bar');
  await pg.click('[aria-label="909 mute"]'); await wait(300); ok(await pg.getAttribute('[aria-label="909 mute"]', 'aria-pressed') === 'true', 'a mute comes back from the FM-1');
  await pg.click('#play'); await wait(300); ok(last[57][0] === 0, 'stop');
  // the song: bars made, set, moved, played
  const song = async () => { const r = await ask(68, 0, 0), o = []; for (let i = 4; i + 6 < r.length; i += 7) o.push(r.slice(i, i + 7).join(',')); return o; };
  const click = async s => { await pg.click(s); await wait(60); }, mine = () => pg.evaluate(() => S.song.map(b => [...b.pat, b.mute, b.rep].join(',')));
  const alike = async m => { await wait(700); const a = await song(), b = await mine(); ok(a.length && a.join('|') === b.join('|'), `${m}: ${a.length} bars, the same on both` + (a.join('|') === b.join('|') ? '' : `\n  FM-1 ${a.join('|')}\n  page ${b.join('|')}`)); return a; };
  for (let i = 0; i < 3; i++) await click('[aria-label="Add a bar at the end"]');
  await click('.bar >> nth=1'); await click('[aria-label="808 next pattern"]'); await click('[aria-label="808 next pattern"]'); await click('[aria-label="303B silent in this bar"]'); await click('[aria-label="Repeat more"]');
  let sg = await alike('a song made on the page'); ok(sg.length === 3 && sg[1].split(',')[5] === '8' && sg[1].split(',')[6] === '1' && sg[1] !== sg[0], 'its second bar as set: ' + sg[1]);
  await click('[aria-label="Move the bar later"]'); let s2 = await alike('a bar moved to the end'); ok(s2[2] === sg[1] && s2[1] === sg[2], 'and it is that bar');
  await click('[aria-label="Move the bar earlier"]'); await click('[aria-label="Insert a bar"]'); await click('[aria-label="Delete the bar"]'); await alike('moved back, one in, one out');
  { const A = await pg.locator('.bar >> nth=0').boundingBox(), B = await pg.locator('.bar >> nth=2').boundingBox(); await pg.mouse.move(A.x + 20, A.y + 30); await pg.mouse.down(); await pg.mouse.move(A.x + 50, A.y + 30, { steps: 4 }); await pg.mouse.move(B.x + 20, B.y + 30, { steps: 6 }); await pg.mouse.up(); s2 = await alike('a bar dragged'); }
  pipe.write('rack 69 0 1 0 9\n'); await wait(700); ok((await mine())[1].startsWith('9,'), 'a song edit on the FM-1 shows here');
  await click('.bar >> nth=1'); await click('[aria-label="Play from this bar"]'); await wait(500);
  ok(last[57][0] === 1 && last[57][10] === 1 && last[57][24] === 1 && await pg.evaluate(() => S.barPlay === 1 && document.querySelector('[data-mode="song"]').classList.contains('on')), 'the song plays from the picked bar: ' + last[57].slice(0, 28) + ' page ' + await pg.evaluate(() => [S.play, S.songOn, S.barPlay, S.bar]));
  await click('.bar >> nth=0'); await click('[aria-label="Play from this bar"]'); await wait(700); ok(last[57][0] === 1 && last[57][10] === 1 && last[57][24] === 0, 'and, playing, again from another');
  if (shots) await pg.locator('#u-song').screenshot({ path: shots + '/song.png' });
  {                                                          // muted on the mixer here, it stays so over the song's bars
    const m = pg.locator('[aria-label="303A mute"]').first(), on = async () => await m.getAttribute('aria-pressed') === 'true'; let kept = true; const bars = new Set();
    await m.click(); await wait(300); for (let i = 0; i < 24; i++) { kept = kept && await on(); bars.add(last[57][24]); await wait(250); }
    ok(kept && bars.size > 1, `a part muted on the mixer stays muted while the song plays (${bars.size} bars)`); await m.click(); await wait(300); ok(!await on(), 'and is heard once it is taken off'); }
  // the levels
  pipe.write('rack 69 0 1 0 0\n');
  await pg.click('[data-mode="pattern"]'); for (let i = 0; i < 16; i += 4) pipe.write(`rack 48 0 ${i} 0 1\n`);
  await drag('[aria-label="Master level"]', -60); pipe.write('rack 53 0 127 0\n'); await wait(400);
  pipe.write('usbrec 1\n'); await wait(1000); const lv = await pg.evaluate(() => ['L', '909', 'usb0', 'usb6'].map(k => parseFloat(document.querySelector(`[data-meter="${k}"] b`).style.height)));
  ok(lv.every(x => x > 5) && await txt('.usbsay') === 'STREAMING', 'the levels move: ' + lv + ' from ' + last[58] + ' state ' + last[57] + ' master ' + await value(4, 0, 0)); if (shots) await pg.locator('#u-usb').screenshot({ path: shots + '/usb.png' }); pipe.write('usbrec 0\n');
  await click('[data-mode="pattern"]'); await wait(300); ok(last[57][10] === 0, 'back to the patterns, playing'); await wait(300); ok(await txt('.usbsay') === 'WAITING FOR A DAW', 'nobody records');
  // PERFORM
  await click('[data-view="perform"]'); const push = i => last[67]?.[i], on = fx => (last[67]?.[Math.floor(fx / 7)] ?? 0) >> fx % 7 & 1, stays = fx => last[67][5 + Math.floor(fx / 7)] >> fx % 7 & 1;
  const down = async fx => { const r = await pg.locator(`[data-fx="${fx}"]`).boundingBox(); await pg.mouse.move(r.x + 20, r.y + 20); await pg.mouse.down(); };
  await pg.evaluate(() => scrollTo(0, 0)); await down(16); await wait(4500); ok(on(16) === 1, 'a pad held 4.5 s holds its effect'); await pg.mouse.up(); await wait(200); ok(on(16) === 0, 'and lets it go');
  await down(4); await pg.mouse.up(); await wait(80); await down(4); await pg.mouse.up(); await wait(300); ok(on(4) && stays(4), 'twice: it stays'); if (shots) await pg.screenshot({ path: shots + '/perform.png', fullPage: true });
  await wait(300); await down(4); await pg.mouse.up(); await wait(300); ok(!on(4), 'once more: off');
  await click('[data-tg="2"]'); await click('[data-rl="5"]'); await click('[aria-label="More fall"]'); await click('#pq'); await click('#pfill'); await click('#psa'); await click('#psb');
  await pg.fill('[aria-label="Scene crossfader"]', '90'); await pg.fill('[aria-label="Effect amount"]', '33'); await wait(400);
  ok(push(10) === 2 && push(11) === 5 && push(12) === 1 && push(13) === 33 && push(15) === 90 && push(17) === 15, 'target, repeat, fall, amount, crossfader, scenes, FILL, QUANTISE: ' + last[67].slice(10));
  await click('#pq'); await click('#pfill'); await click('[data-pm="2"]'); await wait(300); ok(await pg.getAttribute('[data-pm="2"]', 'aria-pressed') === 'false' && await pg.getAttribute('[aria-label="303A mute"]', 'aria-pressed') === 'true', 'a part muted from here'); await click('[data-pm="2"]');
  { const r = await pg.locator('.xy').boundingBox(); await pg.mouse.move(r.x + r.width * .2, r.y + r.height * .3); await pg.mouse.down(); await pg.mouse.move(r.x + r.width * .25, r.y + r.height * .25, { steps: 5 }); await pg.mouse.up(); await wait(400); const f = await value(6, 0, 13), q = await value(6, 0, 10); ok(Math.abs(f - 32) < 3 && Math.abs(q - 95) < 3, `the filter pad: ${f} ${q}`); }
  await click('#prec'); await wait(300); ok(push(17) & 16, 'REC to the song'); await click('#prec'); await wait(300); ok(!(push(17) & 16), 'and off');
  await click('#preload'); await wait(500); ok(push(15) === 0, 'RELOAD');
  // the cables
  await click('[data-view="back"]'); const cable = async (o, i) => { await click(`[data-jack="${o}"]`); await click(`[data-jack="${i}"]`); await wait(200); }, drawn = c => pg.evaluate(c => !!document.querySelector(`[data-cable="${c}"]`), c);
  for (const [o, i, t, v, n] of [['A.out', 'fx.D.in', 5, 2, 14], ['B.out', 'mix.busb', 5, 3, 15], ['fx.DLY.out', 'fx.REV.in', 4, 5, 11], ['fx.C.out', 'fx.D.in', 4, 6, 14], ['909.CP', 'fx.REV.in', 0, 6, null], ['808.CH', 'fx.DLY.in', 1, 10, null]]) {
    const ix = n ?? await pg.evaluate(([t, v, w]) => param(t, v, w).i, [t, v, i === 'fx.REV.in' ? 'Rev' : 'Dly']); const w = await value(t, v, ix); await cable(o, i); const x = await value(t, v, ix), d = await drawn(o + '>' + i); await cable(o, i); const y = await value(t, v, ix);
    ok(w === 0 && x === 64 && d && y === 0 && !await drawn(o + '>' + i), `cable ${o} to ${i}: ${w}, ${x}, ${y}`); }
  await cable('808.kick', 'mix.sc'); ok(await value(6, 0, 6) === 64 && await value(6, 0, 7) === 1, 'the 808\'s kick pumps'); await cable('909.kick', 'mix.sc'); ok(await value(6, 0, 7) === 2, 'both'); await cable('808.kick', 'mix.sc'); ok(await value(6, 0, 7) === 0, 'the 909\'s alone');
  await cable('A.out', 'fx.REV.in'); await pg.evaluate(() => scrollTo(0, 0)); if (shots) await pg.screenshot({ path: shots + '/cables.png', fullPage: true });
  await click('[data-view="front"]'); if (last[57][0]) { await click('#play'); await wait(300); }
  // from the FM-1's side
  pipe.write('rack 43 2 1 1 7\n'); await wait(900); ok(await shown('#u-B [aria-label="RESO"]') === 7, 'a knob turned on the FM-1 turns here');
  // a lost link
  t0 = Date.now(); await pg.evaluate(() => { window.__drop(); }); await wait(200); await up(); ok(true, `a lost link is back after ${Date.now() - t0} ms`);
  ok(await pg.evaluate(() => window.__bad) === 0, 'one write at a time');
  // phones and tablets
  if (shots) for (const [n, w, h] of [['phone', 390, 844], ['tablet', 820, 1180], ['tablet-wide', 1180, 820]]) {
    await pg.setViewportSize({ width: w, height: h }); await wait(150); ok(await pg.evaluate(() => document.documentElement.scrollWidth <= innerWidth), n + ': nothing sticks out');
    await pg.click('#jump a >> nth=4'); await wait(300); await pg.screenshot({ path: `${shots}/${n}.png` });
    ok(await pg.evaluate(() => { const p = $('#play').getBoundingClientRect(), j = $('#jump').getBoundingClientRect(); return p.top >= 0 && j.top >= p.bottom && $('#u-909').getBoundingClientRect().top >= j.bottom; }), n + ': PLAY stays in sight, the machine below it'); await pg.screenshot({ path: `${shots}/${n}-full.png`, fullPage: true }); }
  await close();
})().catch(e => { console.log('FAIL', e); process.exit(1); });
