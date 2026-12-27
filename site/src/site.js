// SPDX-License-Identifier: GPL-3.0-only
import { FM1, Player } from "./fm1.js";
import { openAudio } from "./audio.js";
import { drawPlayable } from "./deck.js";
import { PADS } from "./pads.js";
import { screenOn } from "./screen.js";
import { groove } from "./demo-data.js";

const $ = (id) => document.getElementById(id);
const all = (q) => [...document.querySelectorAll(q)];
let store, peaks, loop, bars;                    // the saved project, its channels' shapes, how long they are, and in bars
function useGroove(g) {
  store = Object.fromEntries(Object.entries(g.saved).map(([o, s]) => [o, Uint8Array.from(atob(s), (c) => c.charCodeAt(0))]));
  ({ peaks, loop, bars = 4 } = g);
}
useGroove(groove);

// ------------------------------------------------------------ what each Play button does, in button presses
// it starts on LIVE, whose black keys 1 to 4 mute 303A, 303B, 808 and 909
const mute = (...k) => k.map((n) => "tapkey b" + n);
const SCENES = {
  all: { name: "The whole groove", script: ["tap PLAY"] },
  909: { name: "909", script: [...mute(0, 1, 2), "tap SEQ", "tap PLAY"] },
  808: { name: "808", script: [...mute(0, 1, 3), "turn ALGO -1", "tap SEQ", "tap PLAY"] },
  303: { name: "303A and 303B", script: [...mute(2, 3), "turn ALGO -3", "tap SEQ", "tap PLAY"] },
  punch: { name: "The whole groove", script: ["tap FX", "wait 1600", "tap PLAY"] },
  daw: { name: "The whole groove", script: [] },
};

// ------------------------------------------------------------ screens
const pixels = new ImageData(240, 240), px = new Uint32Array(pixels.data.buffer);
const small = document.createElement("canvas");
small.width = small.height = 240;
const smallCtx = small.getContext("2d");
function decode(fb) {                          // RGB565, big-endian, as the display takes it
  for (let i = 0; i < fb.length; i++) {
    const v = (fb[i] >> 8 | fb[i] << 8) & 0xFFFF, r = v >> 11, g = v >> 5 & 63, b = v & 31;
    px[i] = 0xFF000000 | (b << 3 | b >> 2) << 16 | (g << 2 | g >> 4) << 8 | (r << 3 | r >> 2);
  }
  smallCtx.putImageData(pixels, 0, 0);
}
const screens = new Map(all("canvas[data-still]").map((c) => [c, screenOn(c)]));
for (const [c, put] of screens) {
  const im = new Image();
  im.onload = () => { if (!c.dataset.live) put(im); };
  im.src = c.dataset.still;
}

// ------------------------------------------------------------ the firmware: silent on the page until someone presses play
let bytes = null, quiet = null, node = null, ac = null, gain = null, scene = null, ready = false, btn = 0, keys = 0, volume = .82, touched = false;
const wasm = fetch("x0x.wasm").then((r) => { if (!r.ok) throw new Error("x0x.wasm " + r.status); return r.arrayBuffer(); }).then((b) => (bytes = b));

const device = drawPlayable($("fm1"), {
  opened() { if (!scene || scene === "off") play("all"); },
  touch() { touched = true; if (!scene) play("all"); },
  button(bit, down) {
    touched = true;
    if (!scene) { if (down) play("all"); if (bit === 10) return; }    // PLAY on a silent FM-1: that is what play() does
    btn = down ? btn | 1 << bit : btn & ~(1 << bit);
    send({ t: "btn", v: btn });
  },
  key(i, down) {
    touched = true;
    if (!scene && down) play("all");
    keys = down ? keys | 1 << i : keys & ~(1 << i);
    send({ t: "key", v: keys });
  },
  turn(role, n) { send({ t: "enc", r: role, n }); },
  volume(v) { volume = v; if (gain) gain.gain.value = v * v * 2; },
}, "Back to the page");
function send(m) { if (node && ready) node.port.postMessage(m); }

const still = matchMedia("(prefers-reduced-motion: reduce)").matches;
let heroSeen = true;
new IntersectionObserver(([e]) => { heroSeen = e.isIntersecting; }).observe($("fm1"));
wasm.then(async (b) => {
  const fm = await FM1.load(b.slice(0));
  if (scene) return;
  fm.boot(store);
  if (still) fm.script(["tap PLAY", "wait 900"]);
  quiet = { fm, t0: performance.now(), last: performance.now(), splash: !still, blits: -1 };
  if (still) paint(); else requestAnimationFrame(tick);
}).catch((e) => console.error(e));
function paint() {
  const { fm } = quiet, l = fm.lights();
  if (fm.blits !== quiet.blits) { quiet.blits = fm.blits; decode(fm.frame()); device.show(small); }
  device.lights(l.b, l.k, l.d);
}
function tick(now) {
  if (scene) { quiet = null; return; }
  const q = quiet;
  if (heroSeen) {
    if (q.splash) {                            // the boot splash, then the groove
      if (!q.fm.x.web_splash(Math.round(now - q.t0))) { q.splash = false; q.fm.script(["tap PLAY"]); }
      decode(q.fm.frame());
      device.show(small);
    } else {
      q.fm.run(Math.min(60, now - q.last));
      paint();
    }
  }
  q.last = now;
  requestAnimationFrame(tick);
}

// ------------------------------------------------------------ with sound
let turnId = 0;
async function start(wasm) {
  try {
    await ac.audioWorklet.addModule("worklet.js");
    node = new AudioWorkletNode(ac, "reborn", { numberOfInputs: 0, outputChannelCount: [2] });
    node.port.onmessage = ({ data }) => heard(data);
  } catch (e) {                                // no worklet here: the same player on the page's own thread
    const player = new Player(heard);
    node = ac.createScriptProcessor(2048, 0, 2);
    node.onaudioprocess = ({ outputBuffer: o }) => player.fill(o.getChannelData(0), o.getChannelData(1), ac.currentTime);
    node.port = { postMessage: (m) => player.take(m) };
  }
  node.port.postMessage({ t: "load", wasm });
  node.connect(gain);
}
async function play(id, script = SCENES[id].script) {
  const me = ++turnId;
  scene = id;
  ready = false;
  touched = false;
  btn = keys = 0;
  marks();
  try {
    if (!ac) {
      ac = openAudio(() => scene && scene !== "off");
      gain = ac.createGain();
      gain.gain.value = volume * volume * 2;
      const limit = new DynamicsCompressorNode(ac, { threshold: -3, ratio: 20, attack: .002, release: .1, knee: 0 });
      gain.connect(limit).connect(ac.destination);
      ac.loading = wasm.then((b) => start(b.slice(0)));
    }
    ac.resume();
    await ac.loading;
    if (me !== turnId) return;
    node.port.postMessage({ t: "scene", id: me, store, script });
    ready = true;
    if (btn) send({ t: "btn", v: btn });
    if (keys) send({ t: "key", v: keys });
  } catch (e) {
    scene = null;
    marks();
    $("hint").textContent = "This browser couldn't start the sound (" + e.message + "). A current Chrome, Edge, Firefox or Safari can.";
  }
}
function stop() {
  turnId++;
  if (ac) ac.suspend();
  scene = "off";
  marks();
}
function heard(m) {
  if (scene === "off") return;
  if (m.fb) {
    decode(m.fb);
    device.show(small);
    const c = document.querySelector(`canvas[data-screen="${scene}"]`);
    if (c) { c.dataset.live = 1; screens.get(c)(small); }
  }
  device.lights(m.b, m.k, m.d);
  playhead(m.at);
}
const isGroove = () => scene === "all" || scene === "daw" || scene === "punch";
function marks() {
  const on = scene && scene !== "off";
  for (const b of all("[data-scene]")) {
    const mine = scene === b.dataset.scene;
    b.classList.toggle("on", mine);
    const s = b.firstElementChild;
    s.dataset.off ??= s.textContent;
    s.textContent = mine ? "Stop" : s.dataset.off;
  }
  $("dock").hidden = !on;
  if (on) $("now").textContent = SCENES[scene].name;
  if (!isGroove()) $("ph").style.display = "none";
}

// ------------------------------------------------------------ the channels
const LANES = [["1, 2", "Main mix", "MAIN", "#e9e9ea"], ["3", "303A", "303A", "#e3e7ea", 0], ["4", "303B", "303B", "#a9bac6", 1], ["5, 6", "808", "808", "#ffa53c", 2],
  ["7, 8", "909", "909", "#ff5a4e", 3], ["9, 10", "Effects", "FX", "#a9bbe8"]];
const muted = new Set();
const daw = $("daw"), draws = [];
for (const [ch, name, id, color, part] of LANES) {
  const lane = document.createElement("div");
  lane.className = "lane";
  lane.innerHTML = `<div><span>${ch}</span>${name}</div><canvas role="img" aria-label="${name}, recorded on channel ${ch}"></canvas>`;
  if (part !== undefined) {
    const b = document.createElement("button");
    b.type = "button";
    b.textContent = "Mute";
    b.setAttribute("aria-label", "Mute " + name);
    b.setAttribute("aria-pressed", "false");
    b.addEventListener("click", () => {
      const off = !muted.has(part);
      off ? muted.add(part) : muted.delete(part);
      lane.classList.toggle("off", off);
      b.setAttribute("aria-pressed", String(off));
      if (scene === "daw" && !touched) send({ t: "script", script: mute(part) });
      else play("daw", [...mute(...muted), "tap PLAY"]);
    });
    lane.firstElementChild.append(b);
  }
  daw.append(lane);
  const c = lane.querySelector("canvas");
  const draw = () => {
    const r = devicePixelRatio, w = c.clientWidth, h = c.clientHeight, x = c.getContext("2d"), p = peaks[id], n = p.length / 2;
    c.width = w * r; c.height = h * r;
    x.scale(r, r);
    x.fillStyle = "#262b31";
    const lines = bars > 4 ? bars : bars * 4;               // the bars, and their beats while there is room
    for (let b = 1; b < lines; b++) x.fillRect(Math.round(w * b / lines), 0, bars <= 4 && b % 4 ? 1 : 2, h);
    x.fillStyle = color;
    for (let i = 0; i < w; i++) {
      let lo = 0, hi = 0;
      for (let k = Math.floor(i / w * n); k <= Math.min(n - 1, Math.floor((i + 1) / w * n)); k++) { lo = Math.min(lo, p[2 * k]); hi = Math.max(hi, p[2 * k + 1]); }
      const m = h / 2, s = (h / 2 - 5) / 100;
      x.fillRect(i, m - hi * s, 1, Math.max(1, (hi - lo) * s));
    }
  };
  draws.push(draw);
  new ResizeObserver(draw).observe(c);
}
const ph = document.createElement("div");
ph.className = "head2";
ph.id = "ph";
daw.append(ph);
function playhead(at) {
  if (!isGroove()) return;
  const c = daw.querySelector("canvas");
  ph.style.display = "block";
  ph.style.transform = `translateX(${c.offsetLeft + c.clientWidth * (at % loop) / loop}px)`;
}

// ------------------------------------------------------------ the pads: keys of PUNCH-INS
PADS.forEach(([name, key, color]) => {
  const b = document.createElement("button");
  b.type = "button";
  b.className = "pad";
  b.style.setProperty("--c", color);
  b.textContent = name;
  const set = (on) => {
    if (b.classList.contains("on") === on) return;
    b.classList.toggle("on", on);
    if (on && (scene !== "punch" || touched)) play("punch");
    keys = on ? keys | 1 << key : keys & ~(1 << key);
    send({ t: "key", v: keys });
  };
  b.addEventListener("pointerdown", (e) => { b.setPointerCapture(e.pointerId); set(true); });
  for (const t of ["pointerup", "pointercancel", "lostpointercapture", "blur"]) b.addEventListener(t, () => set(false));
  b.addEventListener("keydown", (e) => { if ((e.key === " " || e.key === "Enter")) { e.preventDefault(); if (!e.repeat) set(true); } });
  b.addEventListener("keyup", () => set(false));
  b.addEventListener("contextmenu", (e) => e.preventDefault());
  $("pads").append(b);
});

$("inserts").innerHTML = ("CLIP,FAT,CH COMP,FET,OPTO,VARI-MU,VCA,TRANS,LISTEN,CH EQ,TUBE EQ,TAPE,CONSOLE,RAT,SCREAM,MUFF,CRUSH,OTT,DEVIL,DECAP,TRASH,PUMP,PUNCH,SATURN," +
  "ONEKNOB,CHORUS,FLANGE,PHASER,AUTOFILT,SP12,BITS,TREMOLO").split(",").map((n) => `<span>${n}</span>`).join(" ");

for (const b of all("[data-scene]")) b.addEventListener("click", () => {
  if (scene === b.dataset.scene) return stop();
  play(b.dataset.scene);
  if (b.dataset.scene === "all") device.open();
});
$("stop").addEventListener("click", stop);
addEventListener("keydown", (e) => { if (e.key === "Escape" && scene && scene !== "off") stop(); });

$("signup").addEventListener("submit", async (e) => {
  e.preventDefault();
  const f = e.target, b = f.querySelector("button"), v = Object.fromEntries(new FormData(f));
  b.disabled = true;
  $("signed").textContent = "Sending";
  try {
    const r = await fetch("/api/signup", { method: "POST", body: JSON.stringify(v) });
    if (r.status === 400) $("signed").textContent = "That doesn't look like an email address. Check it and press Join the beta again.";
    else if (r.status === 429) $("signed").textContent = "Too many tries from here. Wait a minute and press Join the beta again.";
    else if (!r.ok) throw new Error();
    else { f.reset(); $("signed").textContent = `You're on the list. Your install link will come to ${v.email}.`; }
  } catch { $("signed").textContent = "That didn't go through. Check your connection and press Join the beta again."; }
  b.disabled = false;
});
