// SPDX-License-Identifier: GPL-3.0-only
// The full manual: the contents follow the page, and the table at the start can be searched.
import { pageSkins } from "../skins/page.js";
pageSkins();
const toc = document.querySelector(".toc details"), wide = matchMedia("(min-width: 1101px)");
const fit = () => { toc.open = wide.matches; };
fit();
wide.addEventListener("change", fit);
toc.addEventListener("click", (e) => { if (e.target.closest("a") && !wide.matches) toc.open = false; });

const items = new Map([...toc.querySelectorAll("a")].map((a) => [a.hash.slice(1), a]));
const marks = [...document.querySelectorAll(".ch, .sec h3[id]")].filter((e) => items.has(e.id));
let now = null, asked = false;
function follow() {
  asked = false;
  let at = marks[0];
  for (const m of marks) if (m.getBoundingClientRect().top < innerHeight * .3) at = m;
  if (at === now) return;
  now = at;
  for (const e of toc.querySelectorAll(".here")) e.classList.remove("here");
  const a = items.get(at.id), chapter = a.closest(".toc details > ol > li");
  a.classList.add("here");
  chapter.classList.add("here");
  const box = toc.parentElement, top = a.offsetTop - box.scrollTop;
  if (wide.matches && (top < 60 || top > box.clientHeight - 100)) box.scrollTop = a.offsetTop - box.clientHeight / 2;
}
addEventListener("scroll", () => { if (!asked) { asked = true; requestAnimationFrame(follow); } }, { passive: true });
follow();

const find = document.getElementById("seek"), rows = [...document.querySelectorAll("#find tbody tr")];
find.parentElement.hidden = false;
find.addEventListener("input", () => {
  const words = find.value.toLowerCase().split(/\s+/).filter(Boolean);
  let n = 0;
  for (const r of rows) { const t = r.textContent.toLowerCase(), hit = words.every((w) => t.includes(w)); r.hidden = !hit; n += hit; }
  document.getElementById("none").hidden = n > 0;
});
