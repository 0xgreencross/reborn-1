// SPDX-License-Identifier: GPL-3.0-only
// Where the sign-ups are. GitHub Pages serves reborn.greencross.art and runs no functions, so there the pages ask Netlify.
const API = location.hostname === "reborn.greencross.art" ? "https://reborn-1.netlify.app" : "";
export const ask = (what, v) => fetch(`${API}/api/${what}`, { method: "POST", body: JSON.stringify(v) });

// the install link's key, so that the feedback page knows a tester who comes back in the same browser
export function remember(key) { try { if (key) localStorage.setItem("reborn-1-link", key); else localStorage.removeItem("reborn-1-link"); } catch { /* a browser that keeps nothing */ } }
export function remembered() { try { return localStorage.getItem("reborn-1-link"); } catch { return null; } }
