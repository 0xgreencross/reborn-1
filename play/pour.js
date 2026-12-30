// SPDX-License-Identifier: GPL-3.0-only
// The online version's sound on its way out. The page makes it a little ahead (reserve.js) and this plays it on the browser's audio thread, so a
// page that is busy for a moment, as on a phone, leaves no hole. After a hole it waits until the reserve is full again.
registerProcessor("pour", class extends AudioWorkletProcessor {
  constructor() {
    super();
    this.q = []; this.at = 0; this.have = 0; this.played = 0; this.told = 0; this.want = 0; this.dry = true; this.level = 0;
    this.port.onmessage = ({ data }) => { if (data.want) this.want = data.want; if (data.l) { this.q.push(data); this.have += data.l.length; } };
  }
  process(_, [out]) {
    const n = out[0].length;
    if (this.dry && this.want && this.have >= this.want) this.dry = false;
    if (!this.dry && this.have < n) { this.dry = true; this.port.postMessage({ dry: true, played: this.played }); }
    if (!this.dry) {
      for (let k = 0; k < n; k++) {
        const c = this.q[0];
        if (this.level < 1) this.level = Math.min(1, this.level + 1 / 256);    // no click where it comes back
        out[0][k] = c.l[this.at] * this.level;
        if (out[1]) out[1][k] = c.r[this.at] * this.level;
        if (++this.at === c.l.length) { this.q.shift(); this.at = 0; }
      }
      this.have -= n; this.played += n;
    } else this.level = 0;
    if (++this.told >= 3) { this.told = 0; this.port.postMessage({ played: this.played }); }
    return true;
  }
});
