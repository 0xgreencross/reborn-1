// SPDX-License-Identifier: GPL-3.0-only
// The page wears the FM-1's four skins. WALNUT & WIRE is the page as style.css has it; each of the others brings its own drawings
// (lv.js, sm.js, gr.js) and its own part of skins.css. The skin is one number, as in the firmware: skin | colour << 2 | 64 (dark on light).
import { Art, clamp, hash, out3 } from "./art.js";
import { lv } from "./lv.js";
import { sm } from "./sm.js";
import { gr } from "./gr.js";
import { screenOn } from "../screen.js";

const ww = {
  id: "ww", colours: [], use: () => ({}),
  wipe(a, q) {                                                             // two faceplates slide into the rack
    const w = a.w / 2 * out3(q), h = a.h / 4;
    for (let i = 0; i < 4; i++) for (const s of [0, 1]) {
      const x = s ? a.w - w : w - a.w / 2, c = ["#bfc4cc", "#29251e", "#aaa89f", "#e3b52f"][i];
      a.rect(x, i * h, a.w / 2, h, c); a.rect(x, i * h, a.w / 2, 1, "#0c0d0f"); a.rect(x, i * h + 1, a.w / 2, 1, "#ffffff66");
      const X = s ? x + a.w / 2 - 10 : x + 10; for (const y of [i * h + 10, i * h + h - 9]) { a.disc(X, y, 4, "#0c0d0f"); a.disc(X, y, 3, "#d9dce1"); a.rect(X - 2, y, 4, 1, "#33373d"); }
    }
  },
};
export const SKINS = [["Walnut & Wire", ww], ["Level One", lv], ["Second Summer", sm], ["Sixteen Teeth", gr]];
const SLUG = ["walnut-and-wire", "level-one", "second-summer", "sixteen-teeth"];
const still = matchMedia("(prefers-reduced-motion: reduce)");
const root = document.documentElement;

// ------------------------------------------------------------ which skin: the address, else the last one worn here
const asked = SLUG.indexOf(new URLSearchParams(location.search).get("skin"));
let kept = [0, 1, 2, 3];
try { const k = JSON.parse(localStorage.getItem("skins")); if (Array.isArray(k?.kept) && k.kept.every((v, i) => Number.isInteger(v) && v >= 0 && v < 128 && (v & 3) === i)) kept = k.kept.map((v, i) => ((v >> 2 & 15) < (SKINS[i][1].colours.length || 5) ? v : i)); if (asked < 0 && k?.now in kept) kept.now = k.now; } catch { /* a browser that keeps nothing */ }
let iface = kept[asked < 0 ? kept.now ?? 0 : asked];
const which = () => SKINS[iface & 3][1], hue = () => iface >> 2 & 15, flip = () => !!(iface & 64);
function keep() {
  kept[iface & 3] = iface;
  try { localStorage.setItem("skins", JSON.stringify({ now: iface & 3, kept: [...kept] })); } catch { /* the same */ }
}

// ------------------------------------------------------------ the pictures of screens that are not playing
const five = (c) => { const n = parseInt(c.slice(1), 16), r = n >> 19 & 31, g = n >> 10 & 63, b = n >> 3 & 31; return [r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2]; };
export function stillPath(path) { const k = which().id; return k === "ww" ? path : path.replace(/img\/([^/]+)$/, `img/${k}/$1`); }
export function loadStill(path, done) {
  const at = iface, k = which(), im = new Image(), p = stillPath(path);
  im.onload = () => {
    if (at !== iface) return;
    if (k === ww || !(hue() || flip())) return done(im);
    const c = document.createElement("canvas"), x = c.getContext("2d");    // the picture is of the first colour
    c.width = c.height = 240;
    x.drawImage(im, 0, 0);
    const d = x.getImageData(0, 0, 240, 240), a = k.palette(0).map(five), b = k.palette(hue(), flip()).map(five), seen = new Map();
    for (let i = 0; i < d.data.length; i += 4) {
      const key = d.data[i] << 16 | d.data[i + 1] << 8 | d.data[i + 2];
      if (!seen.has(key)) seen.set(key, b[a.findIndex((q) => Math.abs(q[0] - d.data[i]) + Math.abs(q[1] - d.data[i + 1]) + Math.abs(q[2] - d.data[i + 2]) < 14)]);
      const to = seen.get(key);
      if (to) [d.data[i], d.data[i + 1], d.data[i + 2]] = to;
    }
    x.putImageData(d, 0, 0);
    done(c);
  };
  im.src = globalThis.STILLS?.[p] ?? p;
}

// ------------------------------------------------------------ what the firmware is doing, for the drawings
const L = { t: 0, playing: false, loud: false, lev: [0, 0, 0, 0], rows: [0, 1, 2, 3].map(() => new Uint8Array(64)), on: 15, mx: 0, my: 0, my2: 0, edgeY: 0, scroll: 0, markX: 0, markY: 0 };
const step = [255, 255, 255, 255], since = [0, 0, 0, 0], took = [.12, .12, .12, .12], want = [0, 0, 0, 0], FULL = [11000, 8000, 4200, 4200];
L.off = (p) => !(L.on >> p & 1);
L.pos = (p) => (L.playing ? (step[p] & 15) + clamp((performance.now() / 1000 - since[p]) / took[p], 0, .99) : 0);
export function live(m, loud) {
  if (!m.around) return;
  const { s, v, on, rows } = m.around, now = performance.now() / 1000;
  L.loud = loud;
  L.playing = s[0] !== 255 || s[2] !== 255;
  L.on = on;
  if (rows) for (let p = 0; p < 4; p++) L.rows[p] = rows.subarray(p * 64, p * 64 + 64);
  for (let p = 0; p < 4; p++) {
    if (s[p] !== step[p]) { const d = now - since[p]; if (d > .03 && d < .5) took[p] += (d - took[p]) * .3; since[p] = now; step[p] = s[p]; }
    want[p] = clamp(v[p] / FULL[p]);
  }
}
export function silent() { L.playing = L.loud = false; step.fill(255); want.fill(0); }

// ------------------------------------------------------------ the drawings: canvases behind the page's top and between its sections
const fields = [];
const unit = () => (innerWidth < 640 ? 2 : innerWidth < 1000 ? 3 : innerWidth < 1900 ? 4 : 5);
let U = unit();
function field(name, before) {
  const c = document.createElement("canvas"), f = { name, c, a: new Art(c), S: {}, seen: false };
  c.className = "art art-" + name;
  c.setAttribute("aria-hidden", "true");
  before.before(c);
  new IntersectionObserver(([e]) => { f.seen = e.isIntersecting; if (f.seen) draw(f); }, { rootMargin: "60px" }).observe(c);
  fields.push(f);
  return f;
}
const hero = document.querySelector(".hero"), h1 = hero?.querySelector("h1"), top = document.querySelector(".top");
function rectOf(e, base) { const r = e.getBoundingClientRect(); return { x: Math.round((r.left - base.left) / U), y: Math.round((r.top - base.top) / U), w: Math.round(r.width / U), h: Math.round(r.height / U) }; }
function draw(f) {
  const k = which();
  if (k === ww) return;
  const p = f.c.parentElement.getBoundingClientRect(), w = Math.ceil(p.width / U);
  if (f.name === "hero") {
    const b = hero.getBoundingClientRect(), base = { left: p.left, top: p.top }, H = Math.ceil((b.bottom - p.top) / U);
    f.a.size(w, H);
    f.c.style.width = w * U + "px"; f.c.style.height = H * U + "px";
    const r = { mark: rectOf(h1, base), fm1: rectOf(document.getElementById("fm1").firstElementChild ?? document.getElementById("fm1"), base) }, t = top.getBoundingClientRect().height / U;
    r.eye = Math.round(Math.min(t * .36, w * .09)); r.eyeY = Math.round(t * (w < 200 ? .66 : .54) + (top.getBoundingClientRect().top - p.top) / U); if (w < 200) r.eye = Math.round(Math.min(t * .28, w * .11));
    L.mx = (mouse.x - p.left) / U; L.my = (mouse.y - p.top) / U; L.scroll = scrollY / U / 4; L.markX = r.mark.x; L.markY = r.mark.y;
    f.a.clear();
    k.hero(f.a, L, r);
    return;
  }
  const e = k.edge[f.name];
  if (!e) return;
  f.a.size(w, e[0]);
  f.c.style.width = w * U + "px"; f.c.style.height = e[0] * U + "px";
  const b = f.c.getBoundingClientRect();
  L.mx = (mouse.x - b.left) / U; L.edgeY = (mouse.y - b.top) / U; L.my2 = (mouse.y - b.top) / 200;
  f.a.clear();
  e[1](f.a, L, f.S);
}
const mouse = { x: innerWidth * .6, y: innerHeight * .5 };
addEventListener("pointermove", (e) => { mouse.x = e.clientX; mouse.y = e.clientY; }, { passive: true });
let last = 0, over = null;
function frame(now) {
  requestAnimationFrame(frame);
  if (which() === ww || now - last < 30) return;
  const dt = Math.min(.1, (now - last) / 1000);
  last = now;
  L.t += dt;
  for (let p = 0; p < 4; p++) L.lev[p] = Math.max(want[p], L.lev[p] - dt * 3.2);
  for (const f of fields) if (f.seen) draw(f);
  const k = which(), beat = L.playing ? step[0] >> 4 & 1 : 0;
  if (beat !== root.dataset.bar * 1) root.dataset.bar = beat;
  if (k.over && L.loud && !document.body.classList.contains("studio")) {   // (never over the controls of the online version)
    if (!over) { over = new Art(document.createElement("canvas")); over.canvas.className = "over"; document.body.append(over.canvas); }
    over.size(Math.ceil(innerWidth / 4), Math.ceil(innerHeight / 4));
    over.clear();
    L.mx = mouse.x / 4;
    k.over(over, L);
  } else if (over) { over.canvas.remove(); over = null; }
}
function redraw() { U = unit(); lay(); for (const f of fields) draw(f); }
function lay() {
  const k = which();
  root.style.setProperty("--u", U + "px");
  if (h1) h1.style.height = k === ww ? "" : k.markHeight(Math.floor(h1.clientWidth / U)) * U + "px";
}
addEventListener("resize", redraw);

// ------------------------------------------------------------ putting one on
let tell = () => {}, changed = [], busy = 0;
export function onSkin(f) { changed.push(f); }
function wear() {
  const k = which(), v = k.use(hue(), flip());
  root.dataset.skin = k.id;
  root.dataset.flip = flip() ? 1 : 0;
  for (const n of [...root.style]) if (n.startsWith("--s-")) root.style.removeProperty(n);
  for (const n in v) root.style.setProperty("--s-" + n, v[n]);
  redraw();
  chooser();
  document.querySelector('meta[name="theme-color"]')?.setAttribute("content", getComputedStyle(document.body).backgroundColor);      // a phone's bars
  for (const f of changed) f();
}
export function worn() { return iface; }
export async function put(to, { said = true } = {}) {
  if (to === iface) return;
  const other = (to & 3) !== (iface & 3), me = ++busy;
  iface = to;
  keep();
  if (asked >= 0 || new URLSearchParams(location.search).has("skin")) { const u = new URL(location.href); u.searchParams.delete("skin"); history.replaceState(null, "", u); }
  if (said) tell(iface);
  if (!other || still.matches) return wear();
  const k = which(), a = new Art(document.createElement("canvas"), Math.ceil(innerWidth / U), Math.ceil(innerHeight / U));
  a.canvas.className = "wipe";
  document.body.append(a.canvas);
  k.use(hue(), flip());
  const run = (from, till, ms) => new Promise((done) => { const t0 = performance.now(); (function go() { const q = clamp((performance.now() - t0) / ms); a.clear(); k.wipe(a, from + (till - from) * q); q < 1 && !document.hidden ? requestAnimationFrame(go) : done(); })(); });
  await run(0, 1, 420);
  if (me === busy) wear();
  await new Promise((r) => setTimeout(r, 160));
  await run(1, 0, 460);
  a.canvas.remove();
}

// ------------------------------------------------------------ the choosers: one under the page's first words, one that stays in reach
const boxes = [];
const thumbs = new Map();
export function thumb(i, c) { const go = () => { const im = new Image(); im.onload = () => c(im); const p = i ? `img/${SKINS[i][1].id}/live.png` : "img/live.png"; im.src = globalThis.STILLS?.[p] ?? base + p; }; go(); }
let base = "";
export function skinChooser(box, { small = false, root: b = "" } = {}) {
  base = b;
  const row = document.createElement("div"), inks = document.createElement("div");
  row.className = "skinrow"; inks.className = "inks";
  row.setAttribute("role", "group"); row.setAttribute("aria-label", "Skin");
  SKINS.forEach(([name, k], i) => {
    const e = document.createElement("button"), c = document.createElement("canvas"), t = document.createElement("span");
    e.type = "button"; e.className = "skin skin-" + k.id; e.dataset.k = i;
    t.textContent = name;
    e.append(c, t);
    e.addEventListener("click", () => put(kept[i]));
    row.append(e);
    thumb(i, screenOn(c));
  });
  box.append(row);
  if (!small) box.append(inks);
  boxes.push({ row, inks, small });
  chooser();
}
function chooser() {
  for (const { row, inks, small } of boxes) {
    for (const e of row.children) e.setAttribute("aria-pressed", String(+e.dataset.k === (iface & 3)));
    if (small) continue;
    const k = which(), had = inks.contains(document.activeElement) && [...inks.children].indexOf(document.activeElement);
    inks.hidden = k === ww;
    inks.setAttribute("role", "group"); inks.setAttribute("aria-label", "Colour");
    inks.replaceChildren(...k.colours.map((n, i) => {
      const e = document.createElement("button");
      e.type = "button"; e.className = "ink"; e.title = n; e.style.setProperty("--c", k.swatch(i));
      e.setAttribute("aria-label", n); e.setAttribute("aria-pressed", String(i === hue()));
      e.addEventListener("click", () => put(iface & 67 | i << 2));
      return e;
    }));
    if (k.flip) { const e = document.createElement("button"); e.type = "button"; e.className = "ink turn"; e.textContent = flip() ? "Dark" : "Light"; e.addEventListener("click", () => put(iface ^ 64)); inks.append(e); }
    if (typeof had === "number") inks.children[had]?.focus();
  }
}

// ------------------------------------------------------------ start
export function startSkins({ told } = {}) {
  if (told) tell = told;
  keep();
  if (hero) {
    field("hero", document.querySelector(".top"));
    for (const [name, q] of [["u909", ".u909"], ["u808", ".u808"], ["u303", ".u303"], ["recording", "#recording"], ["punch", "#punch"], ["effects", "#effects"], ["manual", "#manual"], ["beta", "#beta"], ["footer", "footer"]]) field(name, document.querySelector(q));
    h1.addEventListener("pointerdown", (e) => { const x = (e.clientX - h1.getBoundingClientRect().left) / U; which().touch?.(null, L, x); });
  } else for (const e of document.querySelectorAll("[data-edge]")) field(e.dataset.edge, e);
  wear();
  if (!still.matches) requestAnimationFrame(frame); else setTimeout(redraw, 900);
}
