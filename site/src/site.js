// SPDX-License-Identifier: GPL-3.0-only
import { FM1, Player } from "./fm1.js";
import { openAudio } from "./audio.js";
import { ask, places } from "./api.js";
import { drawDevice } from "./device.js";
import { PADS } from "./pads.js";
import { screenOn } from "./screen.js";
import { groove } from "./demo-data.js";
import { live, loadStill, onSkin, put, SKINS, silent, skinChooser, startSkins, worn } from "./skins/skins.js";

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
function stills() { for (const [c, show] of screens) loadStill(c.dataset.still, (im) => { if (!c.dataset.live) show(im); }); }

// ------------------------------------------------------------ the firmware: silent on the page until someone presses play
let bytes = null, quiet = null, node = null, ac = null, gain = null, scene = null, ready = false, btn = 0, keys = 0, volume = .82, touched = false;
const wasm = fetch("x0x.wasm").then((r) => { if (!r.ok) throw new Error("x0x.wasm " + r.status); return r.arrayBuffer(); }).then((b) => (bytes = b));

const idle = () => !scene || scene === "off";
const device = drawDevice($("fm1"), {
  touch() { touched = true; if (idle()) play("all"); },
  button(bit, down) {
    touched = true;
    if (idle()) { if (down) play("all"); if (bit === 10) return; }    // PLAY on a silent FM-1: that is what play() does
    btn = down ? btn | 1 << bit : btn & ~(1 << bit);
    send({ t: "btn", v: btn });
  },
  key(i, down) {
    touched = true;
    if (idle() && down) play("all");
    keys = down ? keys | 1 << i : keys & ~(1 << i);
    send({ t: "key", v: keys });
  },
  turn(role, n) { send({ t: "enc", r: role, n }); },
  volume(v) { volume = v; if (gain) gain.gain.value = v * v * 2; },
});
function send(m) { if (node && ready) node.port.postMessage(m); }

const still = matchMedia("(prefers-reduced-motion: reduce)").matches;
let heroSeen = true;
new IntersectionObserver(([e]) => { heroSeen = e.isIntersecting; }).observe($("fm1"));
wasm.then(async (b) => {
  const fm = await FM1.load(b.slice(0));
  if (scene) return;
  fm.boot(store);
  fm.wear(worn());
  if (still) fm.script(["tap PLAY", "wait 900"]);
  quiet = { fm, t0: performance.now(), last: performance.now(), splash: !still, blits: -1 };
  if (still) paint(); else requestAnimationFrame(tick);
}).catch((e) => console.error(e));
function paint() {
  const { fm } = quiet, l = fm.lights();
  live({ around: fm.around() }, false);
  if (fm.blits !== quiet.blits) { quiet.blits = fm.blits; decode(fm.frame()); device.show(small); }
  device.lights(l.b, l.k, l.d);
}
function tick(now) {
  if (scene) { quiet = null; return; }
  const q = quiet;
  if (heroSeen || worn() & 3) {                // (the pixel skins draw the groove all the way down the page)
    if (q.splash) {                            // the boot splash, then the groove
      if (!q.fm.x.web_splash(Math.max(0, Math.round(now - q.t0)))) { q.splash = false; if (q.fm.x.web_step(0) === 255) q.fm.script(["tap PLAY"]); }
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

let rest = null;
async function resting() {                     // stopped, or its sound was taken away: the one that played draws nothing now, so another shows the new skin
  if (!rest) { const fm = await FM1.load((await wasm).slice(0)); fm.boot(store); fm.run(300); rest ??= fm; }
  if (scene !== "off" && ac?.state === "running") return;
  rest.wear(worn());
  rest.run(60);
  const l = rest.lights();
  decode(rest.frame());
  device.show(small);
  device.lights(l.b, l.k, l.d);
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
  printed(id);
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
    node.port.postMessage({ t: "scene", id: me, store, script, skin: worn() });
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
  printed();
  silent();
  marks();
}
function printed(but) {                        // the pictures of the sections that don't play (any more)
  let any = false;
  for (const c of screens.keys()) if (c.dataset.live && c.dataset.screen !== but) { delete c.dataset.live; any = true; }
  if (any) stills();
}
function heard(m) {
  if (scene === "off") return;
  live(m, true);
  if (m.skin !== undefined && m.skin !== worn() && m.skin !== asking) put(m.skin, { said: false });   // chosen on the FM-1 itself
  if (m.skin === asking) asking = -1;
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
      b.textContent = off ? "Muted" : "Mute";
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
    const skin = SKINS[worn() & 3][1];
    x.clearRect(0, 0, w, h);
    x.fillStyle = getComputedStyle(daw).getPropertyValue("--grid") || "#262b31";
    const lines = bars > 4 ? bars : bars * 4;               // the bars, and their beats while there is room
    for (let b = 1; b < lines; b++) x.fillRect(Math.round(w * b / lines), 0, bars <= 4 && b % 4 ? 1 : 2, h);
    x.fillStyle = skin.lane ? skin.lane(draws.indexOf(draw), x, h) : color;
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

// ------------------------------------------------------------ the four skins: the page and its FM-1 wear the same one
let asking = -1;                               // sent to the FM-1, not there yet
onSkin(() => { stills(); requestAnimationFrame(() => draws.forEach((d) => d())); });
startSkins({ told(iface) {
  asking = iface;
  if (scene) { if (scene !== "off") send({ t: "skin", v: iface }); if (scene === "off" || ac?.state !== "running") resting(); }
  else if (quiet) {                            // it starts again, with that skin's own splash
    const other = (quiet.fm.skin & 3) !== (iface & 3);
    quiet.fm.wear(iface);
    if (other && !still) { quiet.splash = true; quiet.t0 = performance.now() + 420; }
    else paint();
  }
} });
skinChooser($("skins"));
skinChooser($("pick"), { small: true });
skinChooser($("dress"), { small: true });
new IntersectionObserver(([e]) => { $("dress").classList.toggle("away", e.isIntersecting || e.boundingClientRect.top > 0); }).observe($("skins"));

$("inserts").innerHTML = ("CLIP,FAT,CH COMP,FET,OPTO,VARI-MU,VCA,TRANS,LISTEN,CH EQ,TUBE EQ,TAPE,CONSOLE,RAT,SCREAM,MUFF,CRUSH,OTT,DEVIL,DECAP,TRASH,PUMP,PUNCH,SATURN," +
  "ONEKNOB,CHORUS,FLANGE,PHASER,AUTOFILT,SP12,BITS,TREMOLO").split(",").map((n) => `<span>${n}</span>`).join(" ");

for (const b of all("[data-scene]")) b.addEventListener("click", () => {
  if (scene === b.dataset.scene) return stop();
  play(b.dataset.scene);
});
$("stop").addEventListener("click", stop);
addEventListener("keydown", (e) => { if (e.key === "Escape" && scene && scene !== "off") stop(); });

// the beta has 100 places; when they're taken, the form is for the waiting list
let verb = "Join the beta";
places().then(({ open, left }) => {
  if (left) $("hundred").textContent = `The beta has 100 places. ${left} ${left === 1 ? "is" : "are"} left.`;
  if (open !== false) return;
  verb = "Join the waiting list";
  $("hundred").textContent = "All 100 places in the beta are taken. You can join the waiting list.";
  $("join").textContent = "The beta is full";
  $("offer").textContent = "All 100 places are taken. Leave your email to go on the waiting list, and we'll write to you if a place opens up.";
  $("signup").querySelector(".go span").textContent = verb;
  $("signed").textContent = "We don't use your email for anything else, and you can take it off the list again right away.";
});
function waits(key, mailed) {
  if (mailed) $("waited").textContent += " We've emailed you a confirmation.";
  $("signup").hidden = true;
  $("waits").hidden = false;
  $("waits").focus();
  $("leave").onclick = async () => {
    $("leave").disabled = true;
    try {
      if (!(await ask("forget", { key })).ok) throw new Error();
      $("waits").firstElementChild.textContent = "You're off the list.";
      $("waited").textContent = "Your email is deleted.";
      $("leave").hidden = true;
    } catch { $("waited").textContent = "That didn't go through. Check your connection and press it again."; }
    $("leave").disabled = false;
  };
}
// from the email that says someone waits
const off = /^#waiting=([\w-]{32})$/.exec(location.hash);
if (off) { waits(off[1]); $("beta").scrollIntoView(); }
$("signup").addEventListener("submit", async (e) => {
  e.preventDefault();
  const f = e.target, b = f.querySelector("button"), v = Object.fromEntries(new FormData(f));
  b.disabled = true;
  $("signed").textContent = "Sending";
  try {
    const r = await ask("signup", v);
    if (r.status === 400) $("signed").textContent = `That doesn't look like an email address. Check it and press ${verb} again.`;
    else if (r.status === 429) $("signed").textContent = `Too many tries from here. Wait a minute and press ${verb} again.`;
    else if (!r.ok) throw new Error();
    else {
      const { link, waiting, mailed } = await r.json();
      if (waiting) return waits(waiting, mailed);
      if (!link) throw new Error();
      const url = new URL(link, location.href).href, here = !!navigator.requestMIDIAccess && !/Android|iPhone|iPad/.test(navigator.userAgent);
      $("mine").href = url;
      $("mine").hidden = !here;
      $("where").textContent = (here ? "Copy it if you want to install later." : "Installing needs Chrome or Edge on a computer. Copy the link and open it there.") + (mailed ? " We've emailed it to you too." : " Keep it somewhere safe.");
      $("keep").onclick = async () => {
        try { await navigator.clipboard.writeText(url); $("keep").firstElementChild.textContent = "Copied"; } catch { $("where").textContent = `Copy this address: ${url}`; }
      };
      f.hidden = true;
      $("yours").hidden = false;
      $("yours").focus();
    }
  } catch { $("signed").textContent = `That didn't go through. Check your connection and press ${verb} again.`; }
  b.disabled = false;
});
$("signup").querySelector("button").disabled = false;     // off until now: the browser would send the form itself
