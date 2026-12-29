// SPDX-License-Identifier: GPL-3.0-only
// /unsubscribe/#KEY, from any of our emails. It waits for the button: some mail programs open every link by themselves.
import { ask } from "../api.js";
import { pageSkins } from "../skins/page.js";

const $ = (id) => document.getElementById(id), key = /^#([\w-]{64})$/.exec(location.hash)?.[1];
const dead = () => { $("fails").textContent = "This link isn't complete. Open the unsubscribe link in one of our emails."; $("acts").hidden = true; };
let back = false;                                                      // what the button does now
if (!key) dead();
$("go").addEventListener("click", async () => {
  $("go").disabled = true;
  $("says").textContent = $("fails").textContent = "";
  try {
    const r = await ask("unsubscribe", { key, back });
    if (r.status === 403) dead();
    else if (!r.ok) throw new Error(r.status);
    else {
      $("lead").textContent = back ? "You're subscribed again." : "You're unsubscribed.";
      $("more").textContent = back ? "We'll email you when the final version is ready and when printed skins are for sale." : "You keep your place in the beta or on the waiting list, and your install link.";
      back = !back;
      $("go").classList.toggle("plain", back);
      $("go").firstElementChild.textContent = back ? "Subscribe again" : "Unsubscribe";
    }
  } catch { $("fails").textContent = "That didn't go through. Check your connection and press it again."; }
  $("go").disabled = false;
});

pageSkins();
