// SPDX-License-Identifier: GPL-3.0-only
// Where the sign-ups are. GitHub Pages serves reborn.greencross.art and runs no functions, so there the pages ask Netlify.
const API = location.hostname === "reborn.greencross.art" ? "https://reborn-1.netlify.app" : "";
export const ask = (what, v) => fetch(`${API}/api/${what}`, { method: "POST", body: JSON.stringify(v) });
