// SPDX-License-Identifier: GPL-3.0-only
// The tutorial films: a still until someone presses it, so nothing of a film is loaded before.
import { pageSkins } from "../skins/page.js";
if (document.body.classList.contains("watch")) pageSkins();
document.addEventListener("click", (e) => {
  const a = e.target.closest(".film > a");
  if (!a || e.ctrlKey || e.metaKey || e.shiftKey) return;
  e.preventDefault();
  const v = Object.assign(document.createElement("video"), { src: a.href, poster: a.firstElementChild.src, controls: true, playsInline: true, width: 960, height: 540 });
  v.setAttribute("aria-label", a.querySelector("b").lastChild.textContent);
  const said = document.createElement("p");
  said.append(...[...a.children].slice(1));
  a.replaceWith(v, said);
  v.addEventListener("play", () => { for (const o of document.querySelectorAll(".film video")) if (o !== v) o.pause(); });   // one at a time
  v.addEventListener("error", () => { said.textContent = "The video didn't load. Check your connection and reload the page."; });
  v.focus();
  v.play().catch(() => {});                                     // its own PLAY is there
});
