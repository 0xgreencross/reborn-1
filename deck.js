// SPDX-License-Identifier: GPL-3.0-only
// The FM-1 for fingers: the same screen, knobs, buttons and keys as device.js draws, laid out so that each is wide enough
// for a fingertip. On a phone the sixteen step keys are two rows of eight.
import { BTN, ENC, WHITE, BLACK } from "./fm1.js";
import { drawDevice, hold } from "./device.js";
import { screenOn } from "./screen.js";

// where a finger is the pointer, or the page is too narrow for the drawing
export const fingers = matchMedia("(pointer: coarse), (max-width: 860px)").matches;

const el = (tag, cls, parent) => { const e = document.createElement(tag); if (cls) e.className = cls; parent?.append(e); return e; };
const AFTER = [0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14];      // each black key's white key on its left
const DETENT = 9;                                         // how far a finger moves for one click of a knob

// input: as for drawDevice
export function drawDeck(root, input) {
  root.classList.add("deck");
  const body = el("div", "case", root), glass = el("div", "dk-glass", body), c = el("canvas", "", glass);
  c.setAttribute("role", "img");
  c.setAttribute("aria-label", "The FM-1's screen");
  const screen = screenOn(c, glass), btns = [], keys = [];
  const hit = (tag, cls, name, parent) => {
    const e = el(tag, "hit " + cls, parent);
    if (tag === "button") e.type = "button";
    e.setAttribute("aria-label", name);
    return e;
  };

  // Hold: the next press stays down, for a hand that has only one finger free
  let armed = false;
  const down = new Set(), keep = el("button", "key dk-hold");
  keep.type = "button";
  const say = () => {
    keep.textContent = down.size ? "Let go" : armed ? "Now press the one to hold" : "Hold a button down";
    keep.setAttribute("aria-pressed", String(armed || down.size > 0));
  };
  keep.addEventListener("click", () => {
    if (down.size) { for (const e of [...down]) e.letGo(); down.clear(); armed = false; } else armed = !armed;
    say();
  });
  const press = (e, set) => hold(e, e, (v) => { if (!v) down.delete(e); set(v); say(); }, () => {
    if (!armed) return false;
    armed = false;
    down.add(e);
    return true;
  });

  const knobs = el("div", "dk-knobs", body);
  for (const [label, role] of [["MASTER", null], ["SELECT", ENC.SELECT], ["PRESETS", ENC.PRESET], ["ALGORITHM", ENC.ALGO], ...[1, 2, 3, 4].map((n) => ["KNOB " + n, ENC["K" + n]])]) {
    const e = hit("div", "knob", label + " knob", knobs), dial = el("i", "", e);
    el("span", "", e).textContent = label;
    e.tabIndex = 0;
    e.setAttribute("role", "spinbutton");
    let angle = role === null ? 90 : 0, x = null, y = 0, acc = 0;
    const put = () => dial.style.setProperty("--turn", angle + "deg");
    put();
    const turn = (n) => {
      if (role === null) { angle = Math.max(-135, Math.min(135, angle + n * 6)); input.volume((angle + 135) / 270); }
      else { angle += n * 15; input.turn(role, n); }
      put();
    };
    e.addEventListener("pointerdown", (ev) => { e.setPointerCapture(ev.pointerId); x = ev.clientX; y = ev.clientY; acc = 0; e.classList.add("dn"); input.touch(); });
    e.addEventListener("pointermove", (ev) => {        // right or up turns it up
      if (x === null) return;
      acc += ev.clientX - x + y - ev.clientY;
      x = ev.clientX; y = ev.clientY;
      const n = Math.trunc(acc / DETENT);
      if (n) { acc -= n * DETENT; turn(n); }
    });
    for (const t of ["pointerup", "pointercancel", "lostpointercapture"]) e.addEventListener(t, () => { x = null; e.classList.remove("dn"); });
    e.addEventListener("keydown", (ev) => {
      const n = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1 }[ev.key];
      if (n) { ev.preventDefault(); input.touch(); turn(n); }
    });
  }

  const panel = el("div", "dk-btns", body);
  for (const n of ["OCT-", "FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "OCT+", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC"]) {
    const e = hit("button", "dk-btn", n, panel);
    e.textContent = n;
    if (n === "PLAY") e.append(el("br"), "STOP");
    btns.push([e, BTN[n]]);
    press(e, (v) => input.button(BTN[n], v));
  }

  const bed = el("div", "dk-keys", body), halves = [el("div", "half", bed), el("div", "half", bed)];
  AFTER.forEach((a, k) => {
    const e = keys[BLACK[k]] = hit("button", "dk-key black", `Black key ${k + 1}`, halves[a >> 3]);
    e.style.setProperty("--at", a % 8);
    if (a === 7) e.classList.add("end");
    press(e, (v) => input.key(BLACK[k], v));
  });
  WHITE.forEach((n, i) => {
    const e = keys[n] = hit("button", "dk-key white", `White key ${i + 1}`, halves[i >> 3]);
    e.textContent = i + 1;
    press(e, (v) => input.key(n, v));
  });
  root.append(keep);
  say();
  root.addEventListener("contextmenu", (e) => e.preventDefault());

  let last = "";
  return {
    show: screen,
    lights(b, k, d) {
      const now = b + "," + k + "," + d;
      if (now === last) return;
      last = now;
      for (const [e, bit] of btns) e.classList.toggle("on", !!(b >>> bit & 1));
      keys.forEach((e, i) => { const on = k >>> i & 1; e.classList.toggle("on", !!on); e.classList.toggle("dim", !on && !!(d >>> i & 1)); });
    },
  };
}

// The FM-1 as it looks. For fingers it is a picture that opens one with room for them, as open() does; input.opened hears of it.
export function drawPlayable(root, input, back) {
  const views = [drawDevice(root, input)];
  let show = () => {};
  if (fingers) {
    const large = document.createElement("dialog"), head = document.createElement("div"), box = document.createElement("div"), done = document.createElement("button"), open = document.createElement("button");
    large.className = "fm1sheet"; box.className = "fm1"; done.className = "key"; open.className = "play-large";
    large.setAttribute("aria-label", "A working FM-1"); box.setAttribute("role", "group");
    head.append(done); done.textContent = back; done.type = open.type = "button";
    open.innerHTML = "<span>Play this FM-1</span>";
    open.setAttribute("aria-label", "Play this FM-1");
    show = () => { if (!large.open) large.showModal(); input.opened?.(); };
    done.addEventListener("click", () => large.close());
    open.addEventListener("click", show);
    large.append(head, box);
    document.body.append(large);
    views.push(drawDeck(box, input));
    head.prepend(box.querySelector(".dk-hold"));           // always in reach, however short the screen
    root.append(open);
  }
  return { open: () => show(), show(p) { for (const v of views) v.show(p); }, lights(...a) { for (const v of views) v.lights(...a); } };
}
