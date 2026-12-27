// SPDX-License-Identifier: GPL-3.0-only
// A drawing of the FM-1's front whose controls work. The layout follows open/docs/img/fm1-panel.svg.
import { BTN, ENC, WHITE, BLACK } from "./fm1.js";
import { screenOn } from "./screen.js";

const NS = "http://www.w3.org/2000/svg";
const LABEL = "#e6e7ea";

// a button or key: held with the pointer, or with Space or Enter. With Shift it stays down until the next press, so that one
// mouse can hold a step and turn a knob; held() does the same for a finger
export function hold(e, g, set, held) {
  let on = false, latched = false, since = 0, timer = 0;
  const put = (v) => { g.classList.toggle("dn", v); set(v); };
  // the firmware scans its buttons, so a quick tap is kept down long enough to be seen
  const go = (v) => {
    if (v === on) return;
    on = v;
    clearTimeout(timer);
    if (v) { since = performance.now(); put(true); }
    else timer = setTimeout(put, Math.max(0, 80 - (performance.now() - since)), false);
  };
  const press = (stay) => {
    if (latched) { latched = false; go(false); return; }
    latched = stay;
    go(true);
  };
  const release = () => { if (!latched) go(false); };
  e.letGo = () => { latched = false; go(false); };
  e.addEventListener("pointerdown", (ev) => { e.setPointerCapture(ev.pointerId); press(ev.shiftKey || held?.()); });
  for (const t of ["pointerup", "pointercancel", "lostpointercapture", "blur"]) e.addEventListener(t, release);
  e.addEventListener("keydown", (ev) => { if (ev.key === " " || ev.key === "Enter") { ev.preventDefault(); if (!ev.repeat) press(ev.shiftKey); } });
  e.addEventListener("keyup", (ev) => { if (ev.key === " " || ev.key === "Enter") release(); });
  e.addEventListener("contextmenu", (ev) => ev.preventDefault());
}

export function drawDevice(root, input) {
  const svg = document.createElementNS(NS, "svg");
  svg.setAttribute("viewBox", "0 0 1000 640");
  svg.setAttribute("aria-hidden", "true");
  svg.innerHTML = `<defs>
    <linearGradient id="body" x2="0" y2="1"><stop offset="0" stop-color="#4a4e55"/><stop offset=".5" stop-color="#3b3f45"/><stop offset="1" stop-color="#303338"/></linearGradient>
    <linearGradient id="well" x2="0" y2="1"><stop offset="0" stop-color="#1b1d20"/><stop offset="1" stop-color="#292c30"/></linearGradient>
    <linearGradient id="btn" x2="0" y2="1"><stop offset="0" stop-color="#43474d"/><stop offset="1" stop-color="#2c2f34"/></linearGradient>
    <linearGradient id="btnOn" x2="0" y2="1"><stop offset="0" stop-color="#ffc172"/><stop offset="1" stop-color="#f29125"/></linearGradient>
    <linearGradient id="kw" x2="1" y2="0"><stop offset="0" stop-color="#c4c6ca"/><stop offset=".3" stop-color="#eeeff1"/><stop offset="1" stop-color="#c9cbcf"/></linearGradient>
    <linearGradient id="kb" x2="1" y2="0"><stop offset="0" stop-color="#a7a9ae"/><stop offset=".3" stop-color="#cfd1d5"/><stop offset="1" stop-color="#a9abb0"/></linearGradient>
    <linearGradient id="kOn" x2="0" y2="1"><stop offset="0" stop-color="#ffd596"/><stop offset=".6" stop-color="#ffa73c"/><stop offset="1" stop-color="#f08d1c"/></linearGradient>
    <linearGradient id="kDim" x2="0" y2="1"><stop offset="0" stop-color="#ecd9ba"/><stop offset="1" stop-color="#d8b682"/></linearGradient>
    <radialGradient id="cap" cx=".4" cy=".3" r=".9"><stop offset="0" stop-color="#4c5057"/><stop offset=".55" stop-color="#25282c"/><stop offset="1" stop-color="#121315"/></radialGradient>
    <filter id="drop" x="-10%" y="-10%" width="120%" height="130%"><feGaussianBlur stdDeviation="16"/></filter>
    <filter id="glow" x="-60%" y="-40%" width="220%" height="180%"><feGaussianBlur stdDeviation="9"/></filter>
  </defs>
  <style>.t{font:600 16px Barlow,'Arial Narrow',sans-serif;fill:${LABEL};text-anchor:middle;letter-spacing:.04em}.g{opacity:0}.on>.g{opacity:.75}.on>.f{fill:url(#btnOn)}.on>.t{fill:#1c1002}
  .key.on>.f{fill:url(#kOn)}.key.dim>.f{fill:url(#kDim)}.dn>.f,.dn>.t{transform:translateY(2px)}</style>
  <rect x="14" y="30" width="972" height="612" rx="46" fill="#000" opacity=".42" filter="url(#drop)"/>
  <rect x="4" y="8" width="992" height="632" rx="46" fill="#1a1c1f"/>
  <rect x="4" y="2" width="992" height="630" rx="46" fill="url(#body)"/>
  <rect x="5.5" y="3.5" width="989" height="627" rx="44.5" fill="none" stroke="#7b818a" stroke-opacity=".55" stroke-width="1.5"/>`;
  const add = (tag, at, parent = svg) => {
    const e = document.createElementNS(NS, tag);
    for (const k in at) e.setAttribute(k, at[k]);
    parent.append(e);
    return e;
  };
  const text = (p, x, y, s, size) => { const t = add("text", { x, y, class: "t" }, p); if (size) t.style.fontSize = size + "px"; t.textContent = s; };
  const well = (x, y, w, h, r) => { add("rect", { x, y, width: w, height: h, rx: r, fill: "url(#well)" }); add("path", { d: `M${x + r} ${y + h}h${w - 2 * r}`, stroke: "#5b6067", "stroke-width": 1.5, opacity: .8 }); };

  const hits = [], btns = [], keys = [];
  function hit(tag, name, x, y, w, h) {
    const e = document.createElement(tag);
    e.className = "hit";
    e.style.cssText = `left:${x / 10}%;top:${y / 6.4}%;width:${w / 10}%;height:${h / 6.4}%`;
    e.setAttribute("aria-label", name);
    if (tag === "button") e.type = "button";
    e.addEventListener("touchstart", (ev) => ev.preventDefault(), { passive: false });
    hits.push(e);
    return e;
  }
  function knob(x, y, r, label, role, angle = 0) {
    text(svg, x, y - r - 13, label);
    add("circle", { cx: x, cy: y + 5, r: r + 6, fill: "#000", opacity: .35 });
    add("circle", { cx: x, cy: y, r: r + 5, fill: "#17191b" });
    const g = add("g", {});
    for (let i = 0; i < 24; i++) add("line", { x1: x, y1: y - r - 1, x2: x, y2: y - r + 3, stroke: "#3c4046", "stroke-width": 2, transform: `rotate(${i * 15} ${x} ${y})` }, g);
    add("line", { x1: x, y1: y - r + 1, x2: x, y2: y - r + 13, stroke: "#fff", "stroke-width": 3.5, "stroke-linecap": "round" }, g);
    const cap = add("circle", { cx: x, cy: y, r: r - 4, fill: "url(#cap)" });
    g.append(g.lastChild);
    svg.insertBefore(cap, g);
    const put = () => g.setAttribute("transform", `rotate(${angle} ${x} ${y})`);
    put();
    const e = hit("div", label + " knob", x - r - 10, y - r - 10, 2 * r + 20, 2 * r + 20);
    e.classList.add("knob");
    e.tabIndex = 0;
    e.setAttribute("role", "spinbutton");
    const turn = (n) => {
      if (role === null) { const v = Math.max(-135, Math.min(135, angle + n * 6)); angle = v; input.volume((v + 135) / 270); }
      else { angle += n * 15; input.turn(role, n); }
      put();
    };
    let y0 = null, acc = 0;
    e.addEventListener("pointerdown", (ev) => { e.setPointerCapture(ev.pointerId); y0 = ev.clientY; acc = 0; input.touch(); });
    e.addEventListener("pointermove", (ev) => {
      if (y0 === null) return;
      acc += y0 - ev.clientY; y0 = ev.clientY;
      const n = Math.trunc(acc / 6);
      if (n) { acc -= n * 6; turn(n); }
    });
    for (const t of ["pointerup", "pointercancel"]) e.addEventListener(t, () => { y0 = null; });
    e.addEventListener("keydown", (ev) => {
      const n = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1 }[ev.key];
      if (n) { ev.preventDefault(); input.touch(); turn(n); }
    });
  }
  function button(x, y, w, h, name, two) {
    const g = add("g", {});
    add("rect", { x: x - 1.5, y: y - 1.5, width: w + 3, height: h + 5, rx: 10, fill: "#0e0f11" }, g);
    add("rect", { x, y, width: w, height: h, rx: 9, fill: "#ff9a2e", class: "g", filter: "url(#glow)" }, g);
    add("rect", { x, y, width: w, height: h, rx: 9, fill: "url(#btn)", class: "f", stroke: "#5a5f66", "stroke-width": 1 }, g);
    if (two) { text(g, x + w / 2, y + h / 2 - 2, name, 13); text(g, x + w / 2, y + h / 2 + 13, two, 13); } else text(g, x + w / 2, y + h / 2 + 6, name);
    btns.push([g, BTN[name]]);
    hold(hit("button", name, x, y, w, h), g, (v) => input.button(BTN[name], v));
  }

  knob(105, 100, 25, "MASTER", null, 90); knob(215, 100, 25, "SELECT", ENC.SELECT);
  knob(105, 206, 25, "PRESETS", ENC.PRESET); knob(215, 206, 25, "ALGORITHM", ENC.ALGO);
  well(58, 258, 210, 58, 14);
  button(70, 267, 88, 38, "OCT-"); button(168, 267, 88, 38, "OCT+");
  add("rect", { x: 280, y: 24, width: 276, height: 276, rx: 26, fill: "#08090a" });
  add("rect", { x: 280.8, y: 24.8, width: 274.4, height: 274.4, rx: 25, fill: "none", stroke: "#5b6067", "stroke-width": 1.2 });
  for (let i = 0; i < 4; i++) knob(610 + i * 104, 98, 22, "KNOB " + (i + 1), ENC["K" + (i + 1)]);
  well(568, 160, 400, 142, 18);
  ["FX", "SEL", "ENV", "LFO", "EDIT", "GLO"].forEach((n, i) => button(582 + i * 63, 173, 56, 50, n));
  ["HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC"].forEach((n, i) => button(582 + i * 63, 237, 56, 50, n, n === "PLAY" && "STOP"));

  const x0 = 36, y0 = 338, w = 928, h = 272, pitch = (w - 24) / 16, kw = pitch * .8;
  well(x0, y0, w, h, 20);
  function key(i, x, y, kh, name, white) {
    const g = add("g", { class: "key" });
    add("rect", { x: x - 2, y: y - 2, width: kw + 4, height: kh + 6, rx: kw / 2 + 2, fill: "#0b0c0d" }, g);
    add("rect", { x, y, width: kw, height: kh, rx: kw / 2, fill: "#ff9a2e", class: "g", filter: "url(#glow)" }, g);
    add("rect", { x, y, width: kw, height: kh, rx: kw / 2, fill: white ? "url(#kw)" : "url(#kb)", class: "f" }, g);
    keys[i] = g;
    hold(hit("button", name, x, y, kw, kh), g, (v) => input.key(i, v));
  }
  [0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14].forEach((a, k) => key(BLACK[k], x0 + 12 + (a + 1) * pitch - kw / 2, y0 + 17, h * .33, `Black key ${k + 1}`, false));
  WHITE.forEach((n, i) => key(n, x0 + 12 + i * pitch + (pitch - kw) / 2, y0 + h * .44, h * .5, `White key ${i + 1}`, true));

  const canvas = (box, name) => {
    const c = document.createElement("canvas");
    box.className = name;
    box.append(c);
    c.setAttribute("role", "img");
    c.setAttribute("aria-label", "The FM-1's screen");
    return c;
  };
  const glass = document.createElement("div"), large = document.createElement("div");
  const screens = [screenOn(canvas(glass, "glass"), glass), screenOn(canvas(large, "large"))];
  root.append(svg, glass, ...hits);
  root.before(large);                             // the same screen again, where the drawn one is too small to read

  let last = "";
  return {
    show(picture) { for (const s of screens) s(picture); },
    lights(b, k, d) {
      const now = b + "," + k + "," + d;
      if (now === last) return;
      last = now;
      for (const [g, bit] of btns) g.classList.toggle("on", !!(b >>> bit & 1));
      keys.forEach((g, i) => { const on = k >>> i & 1; g.classList.toggle("on", !!on); g.classList.toggle("dim", !on && !!(d >>> i & 1)); });
    },
  };
}
