// SPDX-License-Identifier: GPL-3.0-only
// The pages beside the front page (the guide, the manual, the install page) in the skin that is worn, with a chooser in their header.
import { live, loadStill, onSkin, skinChooser, startSkins, worn } from "./skins.js";

const edge = (name, before) => { const d = document.createElement("div"); d.dataset.edge = name; before.before(d); };
const EDGE = { u909: "u909", u808: "u808", u303: "u303", uvio: "punch", usong: "effects" };
for (const s of document.querySelectorAll(".step")) edge(Object.entries(EDGE).find(([c]) => s.classList.contains(c))?.[1] ?? "manual", s);
document.querySelectorAll(".wrong, .stock").forEach((s, i) => edge(i ? "manual" : "effects", s));
if (!document.querySelector(".book")) edge("footer", document.querySelector("body > footer"));

// the quick guide's pictures, and the screen of the FM-1 drawn at its start; the full manual's stay as they are, because its text points at things in them
const pictures = [...document.querySelectorAll(".step .lcd img, .quick .panel image")].map((e) => {
  const at = e.localName === "image" ? "href" : "src", first = e.getAttribute(at);
  return [e, at, first, e.dataset.path ?? first];
});
onSkin(() => {
  for (const [e, at, first, path] of pictures) if (worn()) loadStill(path, (im) => e.setAttribute(at, im.src ?? im.toDataURL())); else e.setAttribute(at, first);
});
export function pageSkins(told) {
  const pick = document.createElement("div");
  pick.className = "pick";
  document.querySelector(".top nav").append(pick);
  startSkins({ told });
  skinChooser(pick, { small: true, root: "../" });
}
export { live, worn };
export { put } from "./skins.js";
