// SPDX-License-Identifier: GPL-3.0-only
// The list is in the page already (tools/reports.py); this searches it and puts the best first.
import { index, OPEN, search } from "./match.js";
import { pageSkins } from "../skins/page.js";

const $ = (id) => document.getElementById(id);
const list = $("list"), rows = new Map([...list.querySelectorAll(".rep")].map((e) => [e.id, e])), first = [...list.children];
const kind = (r) => (OPEN.includes(r.status) ? "open" : r.status);
let ix = null, reports = [];

function draw() {
  if (!ix) return;
  const q = $("q").value, show = $("find").elements.show.value, found = search(ix, q);
  for (const e of document.querySelectorAll("[data-n]")) e.textContent = found.filter((r) => e.dataset.n === "all" || kind(r) === e.dataset.n).length;
  const now = found.filter((r) => show === "all" || kind(r) === show);
  if (q.trim()) list.replaceChildren(...now.map((r) => rows.get(r.id)));
  else { list.replaceChildren(...first); for (const r of reports) rows.get(r.id).hidden = !now.includes(r); for (const h of list.querySelectorAll("h2")) h.hidden = show !== "all"; }
  if (q.trim()) for (const r of now) rows.get(r.id).hidden = false;
  document.querySelector("main").classList.toggle("searching", !!q.trim());
  $("none").hidden = now.length > 0;
  $("count").textContent = q.trim() ? (now.length ? `${now.length} ${now.length === 1 ? "report looks" : "reports look"} like that` : "No report looks like that") : "";
}
$("q").addEventListener("input", draw);
$("show").addEventListener("change", draw);
$("find").addEventListener("submit", (e) => { e.preventDefault(); $("q").blur(); });       // a phone's keyboard goes, and the list shows
// what they typed goes with them to the form; it stays in this browser
for (const a of [$("tell"), $("first")]) a.addEventListener("click", () => { try { if ($("q").value.trim()) sessionStorage.setItem("reborn-1-words", $("q").value.trim()); } catch { /* they type it again */ } });

fetch("reports.json", { cache: "no-cache" }).then((r) => r.json()).then((v) => {
  reports = v.reports.filter((r) => rows.has(r.id)); ix = index(reports);
  const q = new URLSearchParams(location.search).get("q"); if (q) $("q").value ||= q;
  draw();
}).catch(() => { $("find").hidden = true; });                     // without it the whole list is still there to read
pageSkins();
