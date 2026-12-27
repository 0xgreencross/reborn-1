// SPDX-License-Identifier: GPL-3.0-only
// The manual's presses, written as text: "keys b1,w1,w5; tap PLAY". Keys count from 1, as the manual does.
//   tap BTN; press BTN; release BTN; keys w1,b2; down KEY; up KEY; hold KEY MS; turn ENC N; wait MS; READ (until a large readout has gone)
// They run as fast as this computer can (the manual's pictures, and the steps before the one you asked for), or at a hand's pace on the drawn FM-1.
import { BLACK, BTN, ENC, FM1, Player, WHITE } from "../fm1.js";

// -> [what, control, direction, ms after it when fast, ms after it by hand]
export function presses(text) {
  const out = [], add = (...e) => out.push(e);
  for (const line of text.replaceAll("READ", "wait 1100").split(/\s*;\s*/).filter(Boolean)) {
    const [c, a, n] = line.split(" ");
    if (c === "tap") { add("down", a, 0, 50, 170); add("up", a, 0, 50, 480); }
    else if (c === "keys") for (const k of a.split(",")) { add("down", k, 0, 70, 150); add("up", k, 0, 50, 300); }
    else if (c === "press" || c === "down") add("down", a, 0, 60, 300);
    else if (c === "release" || c === "up") add("up", a, 0, 60, 400);
    else if (c === "hold") { add("down", a, 0, +n, +n); add("up", a, 0, 60, 300); }
    else if (c === "turn") { for (let i = 0; i < Math.abs(n); i++) add("turn", a, Math.sign(n), 80, 100); add("wait", "", 0, 0, 400); }
    else if (c === "wait") add("wait", "", 0, +a, +a);
    else throw new Error("press? " + line);
  }
  return out;
}

const bit = (c) => (c in BTN ? BTN[c] : (c[0] === "w" ? WHITE : BLACK)[c.slice(1) - 1]);

export function fast(fm, text) {
  for (const [what, c, n, ms] of presses(text)) {
    if (what === "turn") fm.turn(ENC[c], n);
    else if (what !== "wait") {
      const set = c in BTN ? "buttons" : "keybed", now = c in BTN ? fm.btn : fm.keys;
      fm[set](what === "down" ? now | 1 << bit(c) : now & ~(1 << bit(c)));
    }
    fm.run(ms);
  }
}

// a playing firmware that has done the steps before this one
export class Guide extends Player {
  async take(m) {
    await super.take(m);
    if (m.t !== "scene" || this.id !== m.id) return;
    fast(this.fm, m.before);
    this.say({ ready: m.id });
  }
}
export { FM1 };
