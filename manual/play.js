// SPDX-License-Identifier: GPL-3.0-only
// The quick guide's FM-1: it runs the firmware on an empty project, and "Show me" plays a step on it at a hand's pace.
import { openAudio } from "../audio.js";
import { drawPlayable } from "../deck.js";
import { FM1, Guide, presses } from "./steps.js";
import { live as follow, pageSkins, put, worn } from "../skins/page.js";

const $ = (id) => document.getElementById(id);
const steps = [...document.querySelectorAll(".step")];
const DO = steps.map((s) => s.dataset.do);

// ------------------------------------------------------------ the screen
const pixels = new ImageData(240, 240), px = new Uint32Array(pixels.data.buffer);
const small = document.createElement("canvas");
small.width = small.height = 240;
const smallCtx = small.getContext("2d");
function draw(fb) {                            // RGB565, big-endian, as the display takes it
  for (let i = 0; i < fb.length; i++) {
    const v = (fb[i] >> 8 | fb[i] << 8) & 0xFFFF, r = v >> 11, g = v >> 5 & 63, b = v & 31;
    px[i] = 0xFF000000 | (b << 3 | b >> 2) << 16 | (g << 2 | g >> 4) << 8 | (r << 3 | r >> 2);
  }
  smallCtx.putImageData(pixels, 0, 0);
  device.show(small);
}

// ------------------------------------------------------------ the FM-1
let ac = null, gain = null, node = null, volume = .82, btn = 0, keys = 0;
let live = false, ready = false, waiting = null, turn = 0;      // live: it has started; turn: which start this is
let hand = false, done = -1, showing = -1, stopShow = null;     // hand: this press is ours; done: the last step shown, with nothing pressed since

$("bench").hidden = false;
const input = {
  touch() { yours(); },
  button(b, down) { if (down) yours(); btn = down ? btn | 1 << b : btn & ~(1 << b); send({ t: "btn", v: btn }); },
  key(i, down) { if (down) yours(); keys = down ? keys | 1 << i : keys & ~(1 << i); send({ t: "key", v: keys }); },
  turn(role, n) { send({ t: "enc", r: role, n }); },
  volume(v) { volume = v; if (gain) gain.gain.value = v * v * 2; },
};
const device = drawPlayable($("fm1"), input, "Back to the guide");
const hit = {};
for (const e of $("fm1").querySelectorAll(".hit")) {
  const n = e.getAttribute("aria-label");
  hit[n.replace(/^White key /, "w").replace(/^Black key /, "b").replace(/^KNOB (\d) knob$/, "K$1").replace("ALGORITHM knob", "ALGO").replace("PRESETS knob", "PRESET").replace("SELECT knob", "SELECT")] = e;
}
function send(m) { if (node && ready) node.port.postMessage(m); }
function yours() {                              // someone plays it: a running demonstration ends
  if (hand) return;
  done = -1;
  if (stopShow) stopShow();
  if (!live) start(""); else if (ac.state !== "running") ac.resume();
  if (showing < 0) dock("Your FM-1");
}

let first = null, asking = -1;                  // the silent one; and the skin sent to the playing one, until it wears it
function look() { first.wear(worn()); first.run(60); draw(first.frame()); }
pageSkins((iface) => { asking = iface; if (ready) send({ t: "skin", v: iface }); if (first && (!live || ac?.state !== "running")) look(); });      // (stopped, the one that played draws nothing)
const wasm = fetch("../reborn-1.wasm").then((r) => { if (!r.ok) throw new Error("reborn-1.wasm " + r.status); return r.arrayBuffer(); });
wasm.then(async (b) => {                        // silent until someone presses something
  const fm = await FM1.load(b.slice(0));
  fm.boot({});
  fm.run(300);
  first = fm;
  if (live) return;
  look();
  const l = fm.lights();
  device.lights(l.b, l.k, l.d);
}).catch((e) => console.error(e));

async function open(b) {
  try {
    await ac.audioWorklet.addModule("worklet.js");
    node = new AudioWorkletNode(ac, "guide", { numberOfInputs: 0, outputChannelCount: [2] });
    node.port.onmessage = ({ data }) => heard(data);
  } catch {                                     // no worklet here: the same player on the page's own thread
    const player = new Guide(heard);
    node = ac.createScriptProcessor(2048, 0, 2);
    node.onaudioprocess = ({ outputBuffer: o }) => player.fill(o.getChannelData(0), o.getChannelData(1), ac.currentTime);
    node.port = { postMessage: (m) => player.take(m) };
  }
  node.port.postMessage({ t: "load", wasm: b });
  node.connect(gain);
}
async function start(before) {                  // from an empty project, with these presses already made
  const me = ++turn;
  live = true;
  ready = false;
  try {
    if (!ac) {
      ac = openAudio(() => !$("dock").hidden);
      gain = ac.createGain();
      gain.gain.value = volume * volume * 2;
      const limit = new DynamicsCompressorNode(ac, { threshold: -3, ratio: 20, attack: .002, release: .1, knee: 0 });
      gain.connect(limit).connect(ac.destination);
      ac.loading = wasm.then((b) => open(b.slice(0)));
    }
    ac.resume();
    await ac.loading;
    if (me !== turn) return false;
    const up = new Promise((ok) => { waiting = ok; });
    node.port.postMessage({ t: "scene", id: me, store: {}, script: [], before, skin: worn() });
    await up;
    if (me !== turn) return false;
    ready = true;
    if (btn) send({ t: "btn", v: btn });
    if (keys) send({ t: "key", v: keys });
    return true;
  } catch (e) {
    live = false;
    $("dock").hidden = true;
    $("sorry").textContent = "This browser couldn't start the sound (" + e.message + "). A current Chrome, Edge, Firefox or Safari can.";
    return false;
  }
}
function heard(m) {
  if (m.ready) { if (m.ready === turn) waiting(); return; }
  if (!ready) return;                           // still the one before
  follow(m, true);
  if (m.skin !== worn() && m.skin !== asking) put(m.skin, { said: false });
  if (m.skin === asking) asking = -1;
  if (m.fb) draw(m.fb);
  device.lights(m.b, m.k, m.d);
}

// ------------------------------------------------------------ "Show me"
function dock(text) { $("dock").hidden = false; $("now").textContent = text; }
function mark() {
  steps.forEach((s, i) => {
    const b = s.querySelector(".show");
    b.classList.toggle("on", i === showing);
    b.firstElementChild.textContent = i === showing ? "Stop" : "Show me";
  });
}
const key = (c, type, k) => { hand = true; hit[c].dispatchEvent(new KeyboardEvent(type, { key: k })); hand = false; };
async function show(i) {
  if (stopShow) stopShow();
  let over = false;
  const held = new Set();
  const stop = stopShow = () => {
    over = true;
    stopShow = null;
    for (const c of held) { key(c, "keyup", " "); hit[c].classList.remove("now"); }
    showing = -1;
    mark();
  };
  const on = done === i - 1 && ready && i > 0;   // the step before has just been shown: go straight on
  showing = i;
  done = -1;
  mark();
  dock(`Step ${i + 1} of ${steps.length}`);
  if (on) ac.resume();
  else if (!await start(DO.slice(0, i).join(";"))) { if (!over) stop(); return; }
  if (over) return;
  await new Promise((ok) => setTimeout(ok, 700));
  for (const [what, c, n, , ms] of presses(DO[i])) {
    if (over) return;
    if (what === "turn") { hit[c].classList.add("now"); key(c, "keydown", n > 0 ? "ArrowUp" : "ArrowDown"); }
    else if (what === "down") { held.add(c); hit[c].classList.add("now"); key(c, "keydown", " "); }
    else if (what === "up") { held.delete(c); key(c, "keyup", " "); hit[c].classList.remove("now"); }
    await new Promise((ok) => setTimeout(ok, ms));
    if (what === "wait") for (const e of Object.values(hit)) if (e.classList.contains("knob")) e.classList.remove("now");
  }
  if (over) return;
  stop();
  done = i;
}
function silence() {
  if (stopShow) stopShow();
  done = -1;
  turn++;                                       // a start still on its way is dropped
  if (!ready) live = false;
  if (ac) ac.suspend();
  $("dock").hidden = true;
}
steps.forEach((s, i) => {
  const b = s.querySelector(".show");
  b.hidden = false;
  b.addEventListener("click", () => (showing === i ? silence() : show(i)));
});
$("stop").addEventListener("click", silence);
addEventListener("keydown", (e) => { if (e.key === "Escape" && !$("dock").hidden) silence(); });

// the controls of the step you're reading have a ring
const used = DO.map((d) => new Set(presses(d).map((e) => e[1]).filter(Boolean)));
const seen = new IntersectionObserver((es) => {
  for (const e of es) if (e.isIntersecting) {
    const mine = used[steps.indexOf(e.target)];
    for (const c in hit) hit[c].classList.toggle("cue", mine.has(c));
  }
}, { rootMargin: matchMedia("(max-width: 860px)").matches ? "-65% 0px -30% 0px" : "-50% 0px -45% 0px" });
steps.forEach((s) => seen.observe(s));
