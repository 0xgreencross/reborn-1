// SPDX-License-Identifier: GPL-3.0-only
// Where the sign-ups are. GitHub Pages serves reborn.greencross.art and runs no functions, so there the pages ask Netlify.
const API = location.hostname === "reborn.greencross.art" ? "https://reborn-1.netlify.app" : "";
export const ask = (what, v) => fetch(`${API}/api/${what}`, { method: "POST", body: JSON.stringify(v) });
// { open, left? }: is there a place in the beta, and how many once half are taken. If nobody answers there is: the sign-up itself has the last word
// The question also says where the visitor came from, in one word: one of SOURCES, site (another page of ours) or unknown. The host's log then
// counts the words. Nothing about the visitor is kept, and the address they came from stays here
const SOURCES = ["x", "instagram", "instagram-profile", "instagram-story"];   // ?from= in the links we post
export function source() {
  const says = new URLSearchParams(location.search).get("from")?.toLowerCase();
  if (SOURCES.includes(says)) return says;
  let from = "";
  try { from = new URL(document.referrer).hostname; } catch { /* a typed address, or an app that doesn't say */ }
  if (from && from === location.hostname) return "site";
  const of = (...hosts) => hosts.some((h) => from === h || from.endsWith("." + h)), app = navigator.userAgent;   // their apps' own browsers often send no address
  return of("t.co", "x.com", "twitter.com") || /\bTwitter/.test(app) ? "x" : of("instagram.com") || /\bInstagram\b/.test(app) ? "instagram" : "unknown";
}
export const places = () => fetch(`${API}/api/places?from=${source()}`).then((r) => r.json()).catch(() => ({ open: true }));

// the install link's key, so that the feedback page knows a tester who comes back in the same browser
export function remember(key) { try { if (key) localStorage.setItem("reborn-1-link", key); else localStorage.removeItem("reborn-1-link"); } catch { /* a browser that keeps nothing */ } }
export function remembered() { try { return localStorage.getItem("reborn-1-link"); } catch { return null; } }
