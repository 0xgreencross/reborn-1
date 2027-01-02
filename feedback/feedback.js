// SPDX-License-Identifier: GPL-3.0-only
// The feedback page: /feedback/#KEY from the install page, or in a browser that opened an install link before. The server
// takes nothing without a link that works. ?same=ID comes from the reports page: "I have this too".
import { ask, remember, remembered } from "../api.js";
import { alike, beta, index, SAYS } from "../reports/match.js";
import { pageSkins } from "../skins/page.js";
import { device } from "./device.js";

const $ = (id) => document.getElementById(id), form = $("form");
const keyIn = (s) => /(?:^|#)([\w-]{32})$/.exec(s.trim())?.[1] ?? null;
let key = keyIn(location.hash) ?? remembered(), ix = null, reports = [], same = null;
$("ask").hidden = !!key;

/* ---- the questions: only those for this kind of problem */
const about = () => form.elements.about.value;
function questions() {
  const fault = about() === "broken", kind = $("kind").value;
  $("more").hidden = $("hint").hidden = !fault;
  for (const e of $("more").querySelectorAll("[data-for]")) e.hidden = !e.dataset.for.split(" ").includes(kind);
  $("unit").hidden = about() === "idea" || (fault && kind === "web");
  $("text-label").textContent = same ? "Anything to add?" : fault ? "What happened?" : about() === "idea" ? "What would you like?" : "What would you like to tell us?";
}
form.addEventListener("change", (e) => { if (e.target.name === "about" || e.target === $("kind")) questions(); if (e.target === $("version")) older(); });
device().then((d) => { $("system").value ||= d.system; $("model").value ||= d.model; $("browser").value ||= d.browser; });

// the answers as lines at the top of the text, which one first is which FM-1 it is
function answers() {
  const seen = (e) => !e.closest("[hidden]"), says = [];
  const add = (what, e, v = e.value.trim()) => { if (v && seen(e)) says.push(`${what}: ${v.replace(/\s+/g, " ")}`); };
  add("M-VAVE logo under the screen", $("which"), form.elements.logo.value);
  if (same) says.push(`Same as: ${same.id} (${same.title})`);
  add("Problem", $("kind"), $("kind").value && $("kind").selectedOptions[0].text);
  add("Happens", form.elements.often[0], form.elements.often.value);
  for (const [what, id] of [["Install page said", "said"], ["Other install pages work", "others"], ["Crash screen", "code"], ["Slots", "slots"], ["Performance", "load"], ["Silent, beat added", "beat"],
    ["Device", "system"], ["Model and version", "model"], ["Browser", "browser"], ["Music app", "app"], ["Plugged into", "power"], ["Firmware before", "before"]]) add(what, $(id));
  return says.join("\n");
}

/* ---- is it known already? */
const el = (tag, text, more = {}) => Object.assign(document.createElement(tag), { textContent: text, ...more });
const state = (r) => (r.status === "fixed" ? `Fixed in ${r.fixed}` : SAYS[r.status]);
function choose(r) {
  same = r; $("same").hidden = !r; $("same-title").textContent = r?.title ?? "";
  if (r) form.elements.about.value = r.status === "idea" ? "idea" : "broken";
  questions(); look();
}
function look() {
  const found = ix && !same ? alike(ix, $("text").value) : [], box = $("alike"), now = found.map((r) => r.id).join();
  if (box.dataset.now === now) return;
  box.dataset.now = now; box.hidden = !found.length;
  const ul = el("ul", "");
  for (const r of found) {
    const li = el("li", ""), p = el("p", "");
    p.append(el("b", state(r)), `. ${r.until ? "Until then: " + r.until : r.text}`);
    const b = el("button", "I have this too", { type: "button" }); b.addEventListener("click", () => { choose(r); $("text").focus(); });
    li.append(el("a", r.title, { href: `../reports/#${r.id}`, target: "_blank", rel: "noopener" }), p, b); ul.append(li);
  }
  box.replaceChildren(el("p", found.length === 1 ? "Is it this? We know about it already." : "Is it one of these? We know about them already."), ul);
}
function older() {
  const mine = beta($("version").value), newest = beta(reports.betas?.[0]), fixed = same?.status === "fixed" && beta(same.fixed), box = $("older");
  const says = !mine || !newest || mine >= newest ? "" : fixed && mine < fixed ? `${same.fixed} fixes this. Open your install link and press Install to update.` : `${reports.betas[0]} is newer. If you can, update and see if it's still there.`;
  box.hidden = !says; box.replaceChildren(el("p", says));
}
let wait; $("text").addEventListener("input", () => { clearTimeout(wait); wait = setTimeout(look, 250); });
$("other").addEventListener("click", () => { choose(null); $("text").focus(); });
try { const s = sessionStorage.getItem("reborn-1-words"); if (s && !$("text").value) $("text").value = s; sessionStorage.removeItem("reborn-1-words"); } catch { /* they type it */ }
fetch("../reports/reports.json", { cache: "no-cache" }).then((r) => r.json()).then((v) => {
  reports = v; ix = index(v.reports);
  $("version").options[0].after(...v.betas.map((b) => el("option", b)));
  choose(v.reports.find((r) => r.id === new URLSearchParams(location.search).get("same")) ?? null);
}).catch(() => {});                                               // the form works without it
questions();

/* ---- send */
form.addEventListener("submit", async (e) => {
  e.preventDefault();
  $("says").textContent = $("fails").textContent = "";
  if (!$("ask").hidden) key = keyIn($("link").value);
  if (!key) { $("fails").textContent = "That isn't an install link. It ends in # and 32 letters and numbers."; $("link").focus(); return; }
  const words = $("text").value.trim();
  if (!words && !same) { $("fails").textContent = "Write something first."; $("text").focus(); return; }
  const more = answers();
  $("send").disabled = true;
  try {
    const r = await ask("feedback", { key, about: about(), text: [more, words || "I have this too."].filter(Boolean).join("\n\n"), version: $("unit").hidden ? "" : $("version").value.toUpperCase() });
    if (r.status === 403) {
      remember(null); $("ask").hidden = false; $("link").value = "";
      $("fails").textContent = "This link doesn't work any more. Join the beta again on the front page, paste your new link here and press Send feedback. What you wrote is still here.";
    } else if (r.status === 429) $("fails").textContent = "That's a lot at once. Wait a while, then press Send feedback again.";
    else if (!r.ok) throw new Error(r.status);
    else {
      remember(key); $("ask").hidden = true; $("text").value = "";
      form.hidden = true; $("again").hidden = false; $("says").textContent = same ? "Sent. Thank you. The reports page shows when something changes." : "Sent. Thank you. Once we've looked at it, it goes on the reports page.";
    }
  } catch { $("fails").textContent = "That didn't go through. Check your connection and press Send feedback again."; }
  $("send").disabled = false;
});
$("again").firstElementChild.addEventListener("click", () => { $("again").hidden = true; $("says").textContent = ""; form.hidden = false; choose(null); $("text").focus(); });

pageSkins();
