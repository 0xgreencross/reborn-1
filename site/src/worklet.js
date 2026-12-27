// SPDX-License-Identifier: GPL-3.0-only
// The firmware with sound, on the browser's audio thread.
import { Player } from "./fm1.js";

registerProcessor("reborn", class extends AudioWorkletProcessor {
  constructor() {
    super();
    this.player = new Player((m) => this.port.postMessage(m, m.fb ? [m.fb.buffer] : []));
    this.port.onmessage = (e) => this.player.take(e.data);
  }
  process(_, [out]) {
    this.player.fill(out[0], out[1], currentTime);
    return true;
  }
});
