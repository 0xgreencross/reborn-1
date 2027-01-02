// SPDX-License-Identifier: GPL-3.0-only
// The install page. The link is /install/#KEY: the key goes only to our own server, which answers with what opens the
// encrypted files in beta/ (../../private.py). After X0X's installer page, itself Felucca's.
import { logicalImage, productOf } from "./fm1pkg.js";
import { Updater } from "./fm1ota.js";
import { ask, remember } from "../api.js";
import { pageSkins } from "../skins/page.js";

const $ = (id) => document.getElementById(id);
const hex = async (b) => [...new Uint8Array(await crypto.subtle.digest("SHA-256", b))].map((x) => x.toString(16).padStart(2, "0")).join("");
const VERIFY = 74, WRITE = 1167;                               // the reads the FM-1 makes in each half of an update

// M-VAVE's own firmware. An FM-1 takes only the version whose boot loader it already has
const STOCK = {
  "db1642b2b6fa5c2cccb11ffd13878068bb28601678d3644049f99dc40e7edb8a": "V15",
  "d017fb65e70aca97ee29d944470c3515a74581df5c0576bf70de917c7b2b61d5": "V16",
};
const FAIL = {
  denied: "The browser didn't allow MIDI. Allow it in the site settings, next to the address, then press the button again.",
  nomidi: "This page can't find the FM-1, and the browser doesn't see any other MIDI device. Check that the FM-1 is switched on and that the cable carries data. Some only charge. Then press the button again.",
  quiet: "This browser sees the FM-1, but it doesn't answer. Close other music software, plug the cable in again and press the button again.",
  unknown: "The FM-1 didn't answer under any name this page knows.",
  notit: "That device doesn't answer as an FM-1. Nothing was written. Press another one, or plug the cable in again and press the button again.",
  model: "The connected device isn't an FM-1. Nothing was written.",
  stopped: "The FM-1 stopped answering. Plug the cable in again and press the button again.",
  lost: "The USB connection dropped. Plug the cable in again and press the button again.",
  noloader: "The FM-1 didn't come back in update mode. Plug the cable in again and press the button again. It waits until it's finished.",
  noreturn: "Everything is written, but the FM-1 didn't restart. Switch it off and on.",
  head: "Nothing was written. This FM-1 takes the other version, V15 or V16. Choose that file and press the button again.",
};

const key = location.hash === "#stock" ? "" : location.hash.slice(1);   // #stock is a place on this page, never a key
let ours = null, stock = null, busy = false;

for (let i = 0; i < 16; i++) $("keys").append(document.createElement("i"));
function progress(part) {                                      // 0..1, or null for an idle row
  if (part !== null) part = Math.min(1, part);                 // (an FM-1 may read a few blocks twice)
  const at = part === null ? -1 : Math.min(16, Math.floor(part * 16));
  [...$("keys").children].forEach((k, i) => { k.className = i < at ? "on" : i === at && busy ? "now" : ""; });
  $("keys").setAttribute("aria-valuenow", part === null ? 0 : Math.round(part * 100));
}
const says = (t) => { if ($("says").textContent !== t) $("says").textContent = t; $("fails").textContent = ""; };
const fails = (t) => { $("says").textContent = ""; $("fails").textContent = t; };
function lead(t, more = "") { $("lead").textContent = t; $("more").textContent = more; }
function buttons() { $("go").disabled = busy || !ours; $("stockgo").disabled = busy || !stock || !canInstall; }

// Android is refused: nobody has installed from it yet. /install/?try=android#KEY lets one tester try
const android = /Android/.test(navigator.userAgent), trial = android && new URLSearchParams(location.search).get("try") === "android";
const canInstall = !!navigator.requestMIDIAccess && !/iPhone|iPad/.test(navigator.userAgent) && (!android || trial);

let release = null;
async function download(file) {
  const get = async (r) => { r = await r; if (!r.ok) throw Object.assign(new Error(`HTTP ${r.status}`), { status: r.status }); return r; };
  release ??= await (await get(fetch("beta/release.json", { cache: "no-cache" }))).json();
  const { open } = await (await get(ask("key", { key, file, release: release.sha256 }))).json(), f = release.files[file];
  const raw = await (await get(fetch(`beta/${f.path}`))).arrayBuffer();
  const k = await crypto.subtle.importKey("raw", Uint8Array.from(atob(open), (c) => c.charCodeAt(0)), "AES-GCM", false, ["decrypt"]);
  return { ...f, data: await crypto.subtle.decrypt({ name: "AES-GCM", iv: raw.slice(0, 12) }, k, raw.slice(12)) };
}

async function open() {
  if (!key) {
    lead("You need an install link.", "Join the beta on the front page and you get one straight away.");
    const a = document.createElement("a");
    a.className = "alt"; a.href = "../#beta"; a.textContent = "Join the beta";
    $("acts").append(a);
    return;
  }
  try {
    const raw = new Uint8Array((await download("firmware")).data);
    if (await hex(raw) !== release.sha256 || productOf(raw) !== release.product) throw new Error("the download is damaged");
    const version = release.version.replace("BETA", "beta");
    remember(key);
    $("tell").href = `../feedback/#${key}`;
    $("next").hidden = false;
    if (!canInstall) {
      lead("Open this on a computer, in Chrome or Edge.", `Your link works, but this browser can't reach the FM-1 over USB. Send the link to your computer and open it there.`);
      $("copy").hidden = false;
      return;
    }
    ours = { image: logicalImage(raw), product: productOf(raw) };
    lead(`ReBorn-1 ${version} is ready.`, trial ? "You're the first to try this on Android. It takes about two minutes. Leave the cable in and keep this page open, with the screen on, until it says Done. If it stops halfway, the FM-1 waits in update mode, and you can finish on a computer with this same link."
      : "It takes about two minutes. Leave the cable in and the computer awake until it says Done.");
    $("go").hidden = false;
    buttons();
  } catch (e) {
    if (e.status === 403) lead("This link doesn't work any more.", "Join the beta again on the front page, with the same email.");
    else lead("The firmware didn't download.", `Check your connection and reload the page. (${e.message})`);
  }
}

// the devices whose names this page doesn't know: the person says which one is the FM-1, and only then is it asked
function choose(devices, what, isStock) {
  $("picks").replaceChildren(...devices.map(({ id, name }) => {
    const li = document.createElement("li"), b = document.createElement("button"), t = document.createElement("span");
    b.className = "go plain"; b.type = "button"; t.textContent = name || "A device without a name";
    b.append(t); li.append(b);
    b.addEventListener("click", () => run(what, isStock, id));
    return li;
  }));
  $("pick").hidden = !devices.length;
}

async function run(what, isStock, picked) {
  const { image, product } = what;
  busy = true; buttons(); choose([]);
  progress(0);
  says("Looking for the FM-1");
  $("keys").scrollIntoView({ block: "center", behavior: matchMedia("(prefers-reduced-motion: reduce)").matches ? "auto" : "smooth" });
  const done = () => {
    busy = false; progress(1);
    says(isStock ? "Done. The FM-1 has restarted with M-VAVE's firmware." : "Done. The FM-1 has restarted as ReBorn-1. It starts empty, so PLAY is silent until you add a beat: press SEQ, black key 1, then white keys 1, 5, 9 and 13. Now press PLAY.");
  };
  const part = (n) => progress((VERIFY + n) / (VERIFY + WRITE));
  let up;
  try {
    let midi;
    try { midi = await navigator.requestMIDIAccess({ sysex: true }); } catch { throw Object.assign(new Error(), { code: "denied" }); }
    up = new Updater(midi);
    if (picked !== undefined) up.pick(picked);
    const step = (k, n) => {
      if (k === "start") says("Found the FM-1. It's getting ready. Leave the cable in.");
      if (k === "verify") { progress(n / (VERIFY + WRITE)); says("The FM-1 is checking the firmware. Leave the cable in."); }
      if (k === "loader") says("The FM-1 is restarting to update. Leave the cable in.");
      if (k === "write") { part(n); says("Writing. Leave the cable in."); }
      if (k === "reboot") says("The FM-1 is restarting.");
    };
    const waiting = await up.find((id) => /^ota-/i.test(id.model));   // stopped halfway earlier: carry on
    if (waiting) {
      waiting.link.close();
      if (!(await up.resume(image, step))) throw Object.assign(new Error(), { code: "stopped" });
    } else await up.install(image, product, step);
    done();
  } catch (e) {
    busy = false;
    if (isStock && e.code === "mismatch") done();                     // M-VAVE's firmware gives its own name
    else {
      progress(null);
      if (e.code === "notfound" || e.code === "noloader") {
        const seen = up.devices(), strange = seen.filter((d) => !d.known);
        if (e.code === "notfound") e.code = picked !== undefined && seen.some((d) => d.id === picked) ? "notit" : strange.length ? "unknown" : seen.length ? "quiet" : "nomidi";
        choose(strange, what, isStock);
      }
      fails(isStock && e.code === "stopped" && e.step === 1 ? FAIL.head
        : e.code === "mismatch" ? `Everything is written, but the FM-1 says it's ${e.detail}. Switch it off and on, then press Install again.`
        : FAIL[e.code] ?? `Something unexpected happened: ${e.message}. Press the button again.`);
    }
  }
  buttons();
}

$("go").addEventListener("click", () => run(ours, false));
$("stockgo").addEventListener("click", () => run(stock, true));
$("copy").addEventListener("click", async () => {
  try { await navigator.clipboard.writeText(location.href); $("copy").firstElementChild.textContent = "Copied"; }
  catch { $("more").textContent = `Copy this address: ${location.href}`; }
});
// the way down to M-VAVE's firmware leaves the key in the address, for a reload or a bookmark
document.querySelector('a[href="#stock"]').addEventListener("click", (e) => {
  if (!key) return;
  e.preventDefault();
  $("stock").tabIndex = -1; $("stock").focus({ preventScroll: true }); $("stock").scrollIntoView();
});
let sure = false;
$("forget").addEventListener("click", async () => {
  if (!sure) { sure = true; $("forget").textContent = "Yes, delete it"; $("gone").textContent = "This link stops working too, so install or download first."; return; }
  $("forget").disabled = true;
  try {
    const r = await ask("forget", { key });
    if (!r.ok) throw new Error();
    remember(null);
    $("forget").hidden = true;
    $("gone").textContent = "Deleted. You can join again whenever you like.";
  } catch { $("forget").disabled = false; $("gone").textContent = "That didn't go through. Check your connection and press it again."; }
});
$("stockfile").addEventListener("change", async (e) => {
  stock = null; buttons();
  const f = e.target.files[0];
  if (!f) return;
  const raw = new Uint8Array(await f.arrayBuffer()), v = STOCK[await hex(raw)];
  if (v) stock = { image: logicalImage(raw), product: productOf(raw) };
  $("stocksays").textContent = !v ? "That isn't M-VAVE's V15 or V16 file for the FM-1. Choose one from the links above."
    : canInstall ? `That's M-VAVE's ${v}. Press the button to install it.` : `That's M-VAVE's ${v}. Open this page in Chrome or Edge on a computer to install it.`;
  buttons();
});
for (const b of document.querySelectorAll("[data-file]")) b.addEventListener("click", async () => {
  $("got").textContent = "Downloading";
  try {
    const f = await download(b.dataset.file), a = document.createElement("a");
    a.href = URL.createObjectURL(new Blob([f.data], { type: f.type }));
    a.download = f.name;
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 60000);
    $("got").textContent = `Saved ${a.download} to your downloads.`;
  } catch (e) { $("got").textContent = `That didn't download. Reload the page and try again. (${e.message})`; }
});
addEventListener("beforeunload", (e) => { if (busy) e.preventDefault(); });
addEventListener("hashchange", () => { if (!/^#(stock)?$/.test(location.hash)) location.reload(); });

buttons();
open();

pageSkins();
