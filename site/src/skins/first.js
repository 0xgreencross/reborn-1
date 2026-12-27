// SPDX-License-Identifier: GPL-3.0-only
// Before the page is drawn: the skin the address asks for, else the last one worn here, so that no other one flashes up. The rest is skins.js.
{
  let k = ["walnut-and-wire", "level-one", "second-summer", "sixteen-teeth"].indexOf(new URLSearchParams(location.search).get("skin"));
  try { if (k < 0) k = JSON.parse(localStorage.getItem("skins")).now; } catch { /* nothing kept */ }
  document.documentElement.dataset.skin = ["ww", "lv", "sm", "gr"][k] ?? "ww";
}
