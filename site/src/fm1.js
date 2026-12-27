// SPDX-License-Identifier: GPL-3.0-only
// The ReBorn-1 firmware, compiled to WebAssembly (open/web/emu), as one object: buttons in, screen, lights and sound out.
// Used by the page (the silent preview) and by the AudioWorklet (with sound). No browser APIs here.
export const BTN = { FX: 0, SEL: 1, ENV: 2, LFO: 3, EDIT: 4, GLO: 5, HOME: 6, SAVE: 7, ARP: 8, SEQ: 9, PLAY: 10, REC: 11, "OCT-": 12, "OCT+": 13 };
export const ENC = { SELECT: 0, ALGO: 1, PRESET: 2, K1: 3, K2: 4, K3: 5, K4: 6 };
export const WHITE = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26];
export const BLACK = [1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25];

const MS = 44.1;
const SEEN = 48;                              // a button or key stays as it is for this many of the firmware's ms, or its scan can miss it

export class FM1 {
  constructor(instance, clock) {
    this.x = instance.exports;
    this.clock = clock;                       // {ns}: the time the firmware sees, moved on by the samples it renders
    this.btn = 0;
    this.keys = 0;
    this.frac = 0;
    this.changed = [new Array(32).fill(-1e9), new Array(32).fill(-1e9)];   // when each button and each key last changed, in the firmware's ms
    this.later = [];                          // what is still to come: [due, do it]
    if (this.x._initialize) this.x._initialize();
  }

  static async load(module) {
    const clock = { ns: 0 };
    let mem;
    const wasi = {
      clock_time_get: (id, prec, out) => { new DataView(mem.buffer).setBigUint64(out, BigInt(Math.round(clock.ns)), true); return 0; },
      fd_write: (fd, iov, n, out) => { new DataView(mem.buffer).setUint32(out, 0, true); return 0; },
      proc_exit: () => {},
    };
    const any = (t) => new Proxy(t, { get: (o, k) => (k in o ? o[k] : () => 0) });
    const r = await WebAssembly.instantiate(module, { wasi_snapshot_preview1: any(wasi), env: any({}) });
    const instance = r.instance || r;
    mem = instance.exports.memory;
    return new FM1(instance, clock);
  }

  boot(store) {
    for (const [obj, bytes] of Object.entries(store || {})) {
      new Uint8Array(this.x.memory.buffer, this.x.web_store(+obj), bytes.length).set(bytes);
      this.x.web_store_set_len(+obj, bytes.length);
    }
    this.x.web_master(4096);
    this.x.web_boot();
  }

  // n frames (1024 at most) of sound; the device's clock runs on by as much
  render(n) {
    while (this.later.length && this.later[0][0] <= this.clock.ns / 1e6) this.later.shift()[1]();
    this.x.web_render(n);
    this.clock.ns += n / 44100 * 1e9;
  }
  sound(n) {
    const b = this.x.memory.buffer;
    return [new Float32Array(b, this.x.web_out_l(), n), new Float32Array(b, this.x.web_out_r(), n)];
  }
  run(ms) {
    this.frac += ms * MS;
    while (this.frac >= 1) { const n = Math.min(1024, Math.floor(this.frac)); this.render(n); this.frac -= n; }
  }

  buttons(mask) { this.hold(0, this.btn ^ mask, () => this.x.web_buttons(mask >>> 0)); this.btn = mask; }
  keybed(mask) { this.hold(1, this.keys ^ mask, () => this.x.web_keys(mask >>> 0)); this.keys = mask; }
  turn(role, n) { if (this.later.length) this.later.push([this.later.at(-1)[0], () => this.x.web_enc(role, n | 0)]); else this.x.web_enc(role, n | 0); }
  // On a slow page the firmware can stand still between a press and its release, and would never see the tap. So a change that
  // comes too soon after the last one of the same button waits, and whatever follows it waits its turn.
  hold(kind, bits, put) {
    const at = this.changed[kind];
    let due = this.later.length ? this.later.at(-1)[0] : this.clock.ns / 1e6;
    for (let i = 0; i < 32; i++) if (bits >>> i & 1) due = Math.max(due, at[i] + SEEN);
    for (let i = 0; i < 32; i++) if (bits >>> i & 1) at[i] = due;
    if (due <= this.clock.ns / 1e6 && !this.later.length) put(); else this.later.push([due, put]);
  }

  // the test scripts' commands (open/host/x0x_host.c), as fast as this computer can: "tap HOME", "turn ALGO 2"
  script(lines) {
    for (const line of lines) {
      const [c, a, n] = line.split(" ");
      if (c === "wait") this.run(+a);
      else if (c === "tap") { this.buttons(this.btn | 1 << BTN[a]); this.run(50); this.buttons(this.btn & ~(1 << BTN[a])); this.run(50); }
      else if (c === "tapkey") { const k = (a[0] === "w" ? WHITE : BLACK)[a.slice(1)]; this.keybed(this.keys | 1 << k); this.run(70); this.keybed(this.keys & ~(1 << k)); this.run(50); }
      else if (c === "turn") for (let i = 0; i < Math.abs(n); i++) { this.turn(ENC[a], Math.sign(n)); this.run(80); }
    }
  }

  get blits() { return this.x.web_blits(); }
  frame() { return new Uint16Array(this.x.memory.buffer, this.x.web_fb(), 240 * 240).slice(); }
  // what a page draws around the FM-1: where each part is (255: stopped), how loud it was since the last time, which sound, their 16 steps
  around() {
    const x = this.x, m = x.memory.buffer, s = [0, 1, 2, 3].map((p) => x.web_step(p)), pk = new Float32Array(m, x.web_peaks(), 20);
    const v = [6, 4, 2, 3].map((c) => Math.max(-pk[c * 2], pk[c * 2 + 1])), rows = new Uint8Array(256);
    x.web_peaks_clear();
    for (let p = 0; p < 4; p++) rows.set(new Uint8Array(m, x.web_row(p, s[p] === 255 ? 0 : s[p] & 48), 64), p * 64);
    return { s, v, on: x.web_parts_on(), rows };
  }
  get skin() { return this.x.web_skin(); }
  wear(iface) { this.x.web_set_skin(iface); }
  lights() { return { b: this.x.web_lit_buttons() >>> 0, k: this.x.web_lit_keys() >>> 0, d: this.x.web_dim_keys() >>> 0 }; }
}

// The page's messages to a playing firmware, wherever it runs: in the AudioWorklet, or on the page where that can't load.
export class Player {
  constructor(say) { this.say = say; this.fm = null; this.id = 0; this.last = -1; }
  async take(m) {
    if (m.t === "load") this.wasm = m.wasm;
    else if (m.t === "scene") {
      this.id = m.id;
      const fm = await FM1.load(this.wasm);
      if (this.id !== m.id) return;                 // another scene was asked for meanwhile
      fm.boot(m.store);
      if (m.skin !== undefined) fm.wear(m.skin);
      fm.script(m.script);
      this.sent = -1;
      this.frames = 0;
      this.fm = fm;
    } else if (!this.fm) return;
    else if (m.t === "btn") this.fm.buttons(m.v);
    else if (m.t === "key") this.fm.keybed(m.v);
    else if (m.t === "enc") this.fm.turn(m.r, m.n);
    else if (m.t === "skin") this.fm.wear(m.v);
    else if (m.t === "script") this.fm.script(m.script);
  }
  // n frames into l and r; about 30 times a second the screen (if it changed) and the lights go to the page
  fill(l, r, now) {
    const fm = this.fm;
    if (!fm) return;
    for (let at = 0; at < l.length; at += 1024) {
      const n = Math.min(1024, l.length - at);
      fm.render(n);
      const [a, b] = fm.sound(n);
      l.set(a, at);
      if (r) r.set(b, at);
      this.frames += n;
    }
    if (now - this.last < 1 / 31 && now >= this.last) return;
    this.last = now;
    const m = { ...fm.lights(), at: this.frames / 44100, skin: fm.skin, around: fm.around() }, b = fm.blits;
    if (b !== this.sent) { this.sent = b; m.fb = fm.frame(); }
    this.say(m);
  }
}
