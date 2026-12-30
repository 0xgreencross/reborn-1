// SPDX-License-Identifier: GPL-3.0-only
// "Install as an app", at any time, also after the app was removed: the browser's own question where it gives us one, else the way there in words.
import { sheet } from "./check.js";
let ask = null, seen = () => {};
addEventListener("beforeinstallprompt", (e) => { e.preventDefault(); ask = e; seen(); });
addEventListener("appinstalled", () => { ask = null; });

const UA = navigator.userAgent, android = /Android/.test(UA), apple = /iPhone|iPad|iPod/.test(UA) || (/Macintosh/.test(UA) && navigator.maxTouchPoints > 1);
const inside = /Instagram/.test(UA) ? "Instagram" : /FBAN|FBAV/.test(UA) ? "Facebook" : /; wv\)/.test(UA) ? "another app" : "";
const installed = () => matchMedia("(display-mode: standalone)").matches || navigator.standalone === true;
const el = (tag, text, cls) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text) e.textContent = text; return e; };
const list = (...steps) => { const o = el("ol"); o.append(...steps.map((s) => el("li", s))); return o; };

function words() {
  if (inside) {
    const where = apple ? "Safari" : "Chrome", out = [el("p", `You're in ${inside}'s own browser, which can't install apps. Open this page in ${where} first.`)];
    if (android) { const a = el("a", "Open in Chrome", "go"); a.href = `intent://${location.host}/play/#Intent;scheme=https;package=com.android.chrome;end`; out.push(a); }
    out.push(el("p", `${android ? "If nothing happens, tap" : "Tap"} the three dots at the top and choose to open it in your browser. Then come back to this button there.`));
    return out;
  }
  if (apple) return [list("Tap the Share button.", "Tap Add to Home Screen.", "Tap Add.")];
  if (android) return [list("Tap the three dots at the top of Chrome.", "Tap Add to Home screen. Some versions say Install app.", "Tap Install, not Create shortcut."), el("p", "Already installed? Then look for ReBorn-1 among your apps.")];
  return [el("p", "In Chrome or Edge, click the install icon at the right end of the address bar. In Safari on a Mac, choose File, then Add to Dock. Firefox may not be able to install it.")];
}

// told(text, button) says a word on the page
export function installer(button, told) {
  if (installed()) { button.remove(); return; }
  const d = sheet("installs", "Install as an app"), box = el("div", "", "words");
  d.append(box);
  const go = async () => {
    const e = ask;
    ask = null;                                          // the browser lets us use each one once
    if (e) { try { await e.prompt(); await e.userChoice; return; } catch { } }
    box.replaceChildren(...words());
    d.showModal();
  };
  button.addEventListener("click", go);
  seen = () => {                                         // the browser's own banner stays away while we hold its question, so the page says it once
    try { if (localStorage.getItem("reborn-install")) return; localStorage.setItem("reborn-install", "said"); } catch { return; }
    const b = el("button", "Install", "key"); b.addEventListener("click", go);
    told("You can install this as an app. ", b);
  };
  if (ask) seen();
}
