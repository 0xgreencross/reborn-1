// SPDX-License-Identifier: GPL-3.0-only
// The feedback page: /feedback/#KEY from the install page, or in a browser that opened an install link before. The server
// takes nothing without a link that works.
import { ask, remember, remembered } from "../api.js";
import { pageSkins } from "../skins/page.js";

const $ = (id) => document.getElementById(id);
const keyIn = (s) => /(?:^|#)([\w-]{32})$/.exec(s.trim())?.[1] ?? null;
let key = keyIn(location.hash) ?? remembered();
$("ask").hidden = !!key;
fetch("../install/beta/release.json", { cache: "no-cache" }).then((r) => r.json()).then((v) => { $("version").value ||= v.version; }).catch(() => {});

$("form").addEventListener("submit", async (e) => {
  e.preventDefault();
  $("says").textContent = $("fails").textContent = "";
  if (!$("ask").hidden) key = keyIn($("link").value);
  if (!key) { $("fails").textContent = "That isn't an install link. It ends in # and 32 letters and numbers."; $("link").focus(); return; }
  if (!$("text").value.trim()) { $("fails").textContent = "Write something first."; $("text").focus(); return; }
  const logo = $("form").elements.logo.value;                    // which of the two FM-1s it is: goes with the text
  $("send").disabled = true;
  try {
    const r = await ask("feedback", { key, about: $("form").elements.about.value, text: (logo && `M-VAVE logo under the screen: ${logo}\n\n`) + $("text").value.trim(), version: $("version").value.trim() });
    if (r.status === 403) {
      remember(null); $("ask").hidden = false; $("link").value = "";
      $("fails").textContent = "This link doesn't work any more. Join the beta again on the front page, paste your new link here and press Send feedback. What you wrote is still here.";
    } else if (r.status === 429) $("fails").textContent = "That's a lot at once. Wait a while, then press Send feedback again.";
    else if (!r.ok) throw new Error(r.status);
    else {
      remember(key); $("ask").hidden = true; $("text").value = "";
      $("form").hidden = true; $("again").hidden = false; $("says").textContent = "Sent. Thank you.";
    }
  } catch { $("fails").textContent = "That didn't go through. Check your connection and press Send feedback again."; }
  $("send").disabled = false;
});
$("again").firstElementChild.addEventListener("click", () => { $("again").hidden = true; $("says").textContent = ""; $("form").hidden = false; $("text").focus(); });

pageSkins();
