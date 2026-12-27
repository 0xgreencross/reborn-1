// SPDX-License-Identifier: GPL-3.0-only
// An FM-1 for the browser's MIDI, simulated: it says who it is, reads the image it's sent as the real update does
// (74 reads, restart, 1167 reads, restart) and checks every byte. After FakeFM1 in open/web/test_web.mjs.
import { pack7, unpack7 } from "./fm1ota.js";

const HS = [0xF0, 0x00, 0x32, 0x45, 0x00, 0x00, 0x00, 0x40, 0x7F, 0xF7], UPGRADE = [0xF0, 0x22, 0x24, 0x35, 0x7F, 0xF7];
const eq = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);

export class FakeFM1 {
  constructor(image, product, { unplugAfter = Infinity, loader = false } = {}) {
    Object.assign(this, { image, product, unplugAfter, served: 0, bad: 0, access: { inputs: new Map(), outputs: new Map() } });
    if (loader) this.boot("ota-FM-1_900", "Felucca Update"); else this.boot("FM-1_016", "FM-1");
  }
  boot(identity, name) {
    this.identity = identity; this.waiting = null; this.queue = [];
    for (const m of [this.access.inputs, this.access.outputs]) { for (const p of m.values()) p.state = "disconnected"; m.clear(); }
    this.input = { name, state: "connected", onmidimessage: null, open: async () => {} };
    const out = this.output = { name, state: "connected", open: async () => {}, send: (d) => {
      if (out.state !== "connected") throw new Error("InvalidStateError");
      setTimeout(() => this.rx(Array.from(d)), 1);
    } };
    this.access.inputs.set("in", this.input);
    this.access.outputs.set("out", out);
  }
  tx(bytes) { const i = this.input; setTimeout(() => { if (i.state === "connected" && i.onmidimessage) i.onmidimessage({ data: Uint8Array.from(bytes) }); }, 1); }
  rx(d) {
    if (eq(d, HS)) {
      const t = [...new TextEncoder().encode(this.identity)];
      this.tx([0xF0, ...pack7([0, 0x59, 0x11, 0, 0, 0, ...t, ...new Array(28 - t.length).fill(0)]), 0xF7]);
    } else if (eq(d, UPGRADE)) {
      const reads = (n) => Array.from({ length: n }, (_, k) => [k * 512, Math.min(512, this.image.length - k * 512)]).filter((r) => r[1] > 0);
      this.queue = this.identity.startsWith("ota-") ? [...reads(1167), [0xF0000000, 8]] : [...reads(74), [0xE0000000, 8]];
      this.next();
    } else if (this.waiting) {
      const u = unpack7(d.slice(1, -1)), [addr, len] = this.waiting, end = addr >= 0xE0000000;
      const want = end ? [...new TextEncoder().encode("success"), 0] : Array.from(this.image.subarray(addr, addr + len));
      if (!eq(u.slice(14, 14 + want.length), want)) this.bad++;
      this.waiting = null;
      if (++this.served >= this.unplugAfter) { this.input.state = this.output.state = "disconnected"; return; }
      if (addr === 0xE0000000) setTimeout(() => this.boot("ota-FM-1_900", "Felucca Update"), 300);
      else if (addr === 0xF0000000) { this.finished = true; setTimeout(() => this.boot(this.product, "ReBorn-1"), 300); }
      else this.next();
    }
  }
  next() {
    const r = this.queue.shift();
    if (!r) return;
    this.waiting = r;
    const [addr, len] = r;
    const u = [0, 0x59, 0x30, 0, 0, 0, 0, addr & 0xFF, (addr >>> 8) & 0xFF, (addr >>> 16) & 0xFF, (addr >>> 24) & 0xFF, len & 0xFF, len >> 8, 0];
    u.push(~u.slice(6).reduce((a, v) => a + v, 0) & 0xFF);
    this.tx([0xF0, ...pack7(u), 0xF7]);
  }
}
