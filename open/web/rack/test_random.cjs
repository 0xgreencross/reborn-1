// node web/rack/test_random.cjs SEED [ROUNDS]: a restless hand on the rack page, another on the FM-1's own panel (the simulator:
// sim_link.cjs), links that drop. After each round both must agree on everything: every parameter, pattern, length, the song,
// the transport, mutes, solos, PERFORM. The same SEED does the same things; the actions before a fault are printed.
const seed = +process.argv[2] || 1, rounds = +process.argv[3] || 40; let bad = 0; const log = [];
const ok = (c, m) => { if (c) return; bad++; process.exitCode = 1; console.log(`FAIL seed ${seed}: ${m}\n   after ${log.slice(-14).join(' | ')}`); };
let r = seed * 7919 % 2147483647; const rnd = n => { r = r * 16807 % 2147483647; return r % n; }, pick = a => a[rnd(a.length)];
(async () => {
  const { pg, pipe, last, ask, wait, up, close } = await require('./sim_link.cjs')(ok);
  pg.on('dialog', d => ok(false, 'a dialog: ' + d.message()));
  await pg.click('#connectBt'); await up(); await wait(1500);
  const box = l => l.boundingBox({ timeout: 1000 }).catch(() => null);
  const seen = async sel => { const n = await pg.locator(sel).count(); if (!n) return null; const l = pg.locator(sel).nth(rnd(n)); if (!await l.isVisible()) return null; await l.scrollIntoViewIfNeeded({ timeout: 1000 }).catch(() => {}); return l; };
  const name = l => l.evaluate(e => e.getAttribute('aria-label') || e.dataset.jack || (e.dataset.s ? `${e.className} t${e.dataset.t ?? ''} s${e.dataset.s}` : e.textContent.slice(0, 20)));
  const act = {
    async click(sel = 'button:not(.connect):not([data-view])') { const l = await seen(sel); if (!l) return; log.push('click ' + await name(l)); await l.click({ timeout: 1000 }).catch(() => log.push('(covered)')); },
    async drag(sel = 'svg[role="slider"], .fader') { const l = await seen(sel); if (!l) return; const b = await box(l); if (!b) return; const dy = rnd(200) - 100; log.push(`drag ${await name(l)} ${dy}`);
      const x = b.x + b.width / 2, y = b.y + b.height / 2; await pg.mouse.move(x, y); await pg.mouse.down(); for (let i = 1; i <= 8; i++) { await pg.mouse.move(x, y + dy * i / 8); await wait(rnd(20)); } await pg.mouse.up(); },
    async range() { const l = await seen('input[type="range"]'); if (!l) return; const v = rnd(128); log.push(`range ${await name(l)} ${v}`); await l.fill(String(v)); },
    async xy() { const l = await seen('.xy'); if (!l) return; const b = await box(l); log.push('xy'); await pg.mouse.move(b.x + rnd(b.width | 0), b.y + rnd(b.height | 0)); await pg.mouse.down(); for (let i = 0; i < 6; i++) await pg.mouse.move(b.x + rnd(b.width | 0), b.y + rnd(b.height | 0)); await pg.mouse.up(); },
    async select() { const l = await seen('select'); if (!l) return; const n = await l.evaluate(e => e.length), i = rnd(n); log.push(`${await name(l)} ${i}`); await l.selectOption({ index: i }); },
    async key() { const l = await seen('svg[role="slider"], .fader, .pad, button'); if (!l || await l.evaluate(e => e.matches('.connect'))) return; const k = pick(['ArrowUp', 'ArrowDown', 'Enter', ' ']); log.push(`key ${k} on ${await name(l)}`); await l.focus(); await pg.keyboard.press(k); },
    async pad() { const l = await seen('[data-fx]'); if (!l) return; const b = await box(l); log.push('hold ' + await name(l)); await pg.mouse.move(b.x + 20, b.y + 20); await pg.mouse.down(); await wait(rnd(6) ? rnd(250) : 3500); await pg.mouse.up(); if (rnd(2)) { await wait(rnd(200)); await pg.mouse.down(); await pg.mouse.up(); } },
    async view() { const v = pick(['front', 'front', 'back', 'perform']); log.push('view ' + v); await pg.click(`[data-view="${v}"]`); },
    async bar() { const n = await pg.locator('.bar').count(); if (n < 2) return; const a = await box(pg.locator('.bar').nth(rnd(n))), z = await box(pg.locator('.bar').nth(rnd(n))); if (!a || !z) return; log.push('drag a bar'); await pg.mouse.move(a.x + 20, a.y + 20); await pg.mouse.down(); await pg.mouse.move(z.x + 20, z.y + 20, { steps: 5 }); await pg.mouse.up(); },
    async song() { await act.click('#u-song button'); }, async jack() { await act.click('.jack button'); await act.click('.jack button.can'); }, async steps() { await act.click('.cell, .dcell, .sk, .keys button, .pb button, .patsel button, .arpn button:not([disabled])'); },
    async panel() {                    // a hand on the FM-1
      const c = pick([() => 'turn ' + pick(['SELECT', 'ALGO', 'PRESET', 'K1', 'K2', 'K3', 'K4']) + ' ' + (rnd(9) - 4), () => 'tapkey ' + rnd(27), () => 'tap ' + pick(['SEL', 'ENV', 'LFO', 'EDIT', 'GLO', 'HOME', 'ARP', 'SEQ', 'PLAY', 'REC', 'OCT-', 'OCT+']), () => 'midi ' + pick(['FA', 'FC', 'B1 4A 40'])])();
      log.push('panel ' + c); pipe.write(c + '\n'); },
    async drop() { if (rnd(8)) return; log.push('link lost'); await pg.evaluate(() => window.__drop()); await wait(300); await up(); },
    async size() { if (rnd(5)) return; const [w, h] = pick([[1280, 900], [390, 844], [820, 1180]]); log.push(`size ${w}`); await pg.setViewportSize({ width: w, height: h }); },
  };
  const bag = [...Array(9).fill('click'), 'drag', 'drag', 'drag', 'drag', 'range', 'xy', 'select', 'key', 'key', 'pad', 'pad', 'view', 'view', 'bar', 'song', 'song', 'song', 'jack', 'jack', 'steps', 'steps', 'steps', 'panel', 'panel', 'panel', 'panel', 'drop', 'size'];
  for (let n = 0; n < rounds && bad < 3; n++) {
    for (let i = 0; i < 25; i++) { const a = pick(bag); try { await act[a](); } catch (e) { ok(false, `${a}: ${e.message.split('\n')[0]}`); } await wait(rnd(60)); }
    await wait(1900 + 250 * await pg.evaluate(() => Object.keys(rackDev.rows).length));       // (every row read again: an undo or RELOAD on the FM-1)
    // both sides, now
    const dev = { rows: {}, pats: [] }, keys = await pg.evaluate(() => Object.keys(rackDev.rows));
    for (const k of keys) { const [t, v] = k.split('.').map(Number); dev.rows[k] = await ask(42, t, v); }
    pipe.write('rack 51 7\n'); await wait(500);          // (the state afresh, for both)
    const st = last[57], pf = last[67];
    for (let p = 0; p < 4; p++) dev.pats.push(await ask(47, p, st[4 + p])); dev.acc = [await ask(71, 0, st[4]), await ask(71, 1, st[5])]; dev.arp = [await ask(72, 2, st[6]), await ask(72, 3, st[7])];
    const song = []; for (let at = 0, len = 1; at < len; at += 16) { const q = await ask(68, at & 127, at >> 7); len = q[2] | q[3] << 7; for (let i = 4; i + 6 < q.length; i += 7) song.push(q.slice(i, i + 7).join()); }
    await wait(300);
    const page = await pg.evaluate(() => ({ vals: Object.fromEntries(Object.entries(rackDev.rows).map(([k, r]) => [k, Object.values(r).map(p => [p.i, p.val, p.name])])),
      shown: KNOBS.filter(k => k.p && k.el.getAttribute && (k.el.querySelector('svg') || k.el).getAttribute('aria-valuenow') != null).map(k => [k.label, +(k.el.querySelector('svg') || k.el).getAttribute('aria-valuenow'), Math.round(k.p.val / k.p.max * 127)]),
      lens: { 909: S.len['909'], 808: S.len['808'], A: S.len.A, B: S.len.B }, pat: S.pat, acc: S.acc, line: S.line, arp: [S.arp.A, S.arp.B], dlen: S.dlen, song: S.song.map(b => [...b.pat, b.mute, b.rep].join()), play: S.play, songOn: S.songOn, bpm: S.bpm, ppat: rackDev.ppat, P: { ...P, held: P.held.size },
      mutes: [...document.querySelectorAll('.strip .m')].slice(0, 4).map(b => b.getAttribute('aria-pressed') === 'true'), wide: document.documentElement.scrollWidth - innerWidth, bad: window.__bad }));
    // (6.0's FILTER 8 and CUTOFF 9 follow the one FILTER knob, 13, on the FM-1; the page shows neither)
    for (const [k, r2] of Object.entries(page.vals)) for (const [i, v, nm] of r2) if (k !== '6.0' || (i !== 8 && i !== 9)) ok(dev.rows[k][5 + i] === v, `round ${n}: ${k}.${i} ${nm}: the FM-1 has ${dev.rows[k][5 + i]}, the page ${v}`);
    for (const [l, a, b] of page.shown) ok(a === b, `round ${n}: ${l} shows ${a} for ${b}`);
    ['909', '808', 'A', 'B'].forEach((k, p) => { const q = dev.pats[p]; if (st[0] && page.ppat[p] !== st[4 + p]) return;          // (the bar turned while we looked)
      ok(q[2] === page.lens[k], `round ${n}: ${k}'s length ${q[2]}, the page ${page.lens[k]}`);
      if (p > 1) ok(dev.arp[p - 2].slice(2, 20).join() === [...page.arp[p - 2].val, page.arp[p - 2].mask & 127, page.arp[p - 2].mask >> 7].join(), `round ${n}: ${k}'s arpeggio ${dev.arp[p - 2].slice(2)}, the page ${JSON.stringify(page.arp[p - 2])}`);
      if (p < 2) { for (let t = 0; t < 11; t++) { for (let s = 0; s < 64; s++) ok(!!(q[6 + t * 10 + Math.floor(s / 7)] >> s % 7 & 1) === page.pat[k][t][s], `round ${n}: ${k} track ${t} step ${s + 1}`); for (let s = 0; s < 64; s++) if (page.pat[k][t][s]) ok(!!(dev.acc[p][2 + t * 10 + Math.floor(s / 7)] >> s % 7 & 1) === page.acc[k][t][s], `round ${n}: ${k} track ${t} step ${s + 1}'s accent`); ok((q[126 + t] || 0) === page.dlen[k][t], `round ${n}: ${k} drum ${t} length`); } }
      else for (let s = 0; s < 64; s++) { const f = q[7 + s * 2], l = page.line[k][s]; ok((f & 3 ? q[6 + s * 2] : 0) === l.note && !!(f & 4) === l.acc && !!(f & 8) === l.sl, `round ${n}: 303 ${k} step ${s + 1}: ${q[6 + s * 2]}/${f}, the page ${JSON.stringify(l)}`); } });
    ok(st[10] || song.join('|') === page.song.join('|') || st[0], `round ${n}: the song\n   FM-1 ${song.join('|')}\n   page ${page.song.join('|')}`);
    ok(!!st[0] === page.play && !!st[10] === page.songOn && (st[2] | st[3] << 7) === Math.round(page.bpm * 10), `round ${n}: the transport ${st.slice(0, 11)} ${page.play} ${page.songOn} ${page.bpm}`);
    const five = i => pf.slice(i, i + 5).reduce((x, y, j) => x + y * 2 ** (7 * j), 0), P = page.P;
    ok(five(0) === P.on && five(5) === P.latched && !P.held && [P.target, P.len, P.fall, ...P.amt, P.x, P.last, P.flags].join() === pf.slice(10).join(), `round ${n}: PERFORM ${pf} the page ${JSON.stringify(P)}`);
    ok(five(0) === five(5), `round ${n}: an effect nobody holds: ${five(0)}, latched ${five(5)}`);
    const m = st.slice(11, 16).reduce((x, y, j) => x + y * 2 ** (7 * j), 0); [0x7FF, 0x7FF * 2048, 2 ** 22, 2 ** 23].forEach((k, i) => ok(((m & k) === k) === page.mutes[i], `round ${n}: mute ${i}`));
    ok(page.wide <= 0, `round ${n}: the page sticks out by ${page.wide}`); ok(!page.bad, 'two writes at once');
  }
  console.log(`seed ${seed}: ${rounds} rounds, ${bad} faults`); await close();
})().catch(e => { console.log('FAIL', e, log.slice(-10)); process.exit(1); });
