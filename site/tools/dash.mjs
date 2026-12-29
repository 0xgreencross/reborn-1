#!/usr/bin/env node
// SPDX-License-Identifier: GPL-3.0-only
// What the dashboard can't read by itself (Instagram, X, visits, the next beta), for whoever has the owner's key:
//   SITE=… BETA_OWNER_KEY=… node tools/dash.mjs read | tell FILE
// read: everything the dashboard shows, as JSON.  tell: FILE is JSON with any of the parts below; each replaces that part and the rest stays.
//   accounts { instagram, x }                         followers
//   posts    [{ net, title, url, at, views, likes, comments, shares, saves, follows, clicks }]    a post's numbers replace its own older ones (by url)
//   plan     [{ net, title, at }]                     what is scheduled
//   visits   [{ day, instagram, x, other }]           front page loads; a day replaces itself
//   next     { version, items: [{ what, status }], url }
//   releases { firmware's sha256: "BETA 16" }         added to those it has
//   credits  { left, of }
//   since    { links }                                since when install links are counted
// Every part gets the time it was told. Views and followers are also kept per reading, for the change since the one before
import { readFileSync } from "node:fs";
const [what, file] = process.argv.slice(2);
const ask = async (v) => {
  const r = await fetch(new URL("/api/dash", process.env.SITE), { method: "POST", headers: { authorization: `Bearer ${process.env.BETA_OWNER_KEY}` }, body: JSON.stringify(v) }), a = await r.json();
  if (!r.ok) { console.error(`${r.status}: ${a.error}`); process.exit(1); }
  return a;
};
const now = new Date().toISOString();
if (what === "read") console.log(JSON.stringify(await ask({ do: "read" }), null, 1));
else if (what === "tell" && file) {
  const v = JSON.parse(readFileSync(file, "utf8")), { told } = await ask({ do: "read" }), PARTS = ["accounts", "posts", "plan", "visits", "next", "releases", "credits", "since"];
  const odd = Object.keys(v).filter((k) => !PARTS.includes(k));
  if (odd.length) { console.error(`not a part: ${odd}`); process.exit(2); }
  const put = (k, by) => { const m = new Map((told[k] ?? []).map((x) => [x[by], x])); for (const x of v[k]) m.set(x[by], { ...m.get(x[by]), ...x }); return [...m.values()]; };
  const out = { ...told, ...v, read: { ...told.read, ...Object.fromEntries(Object.keys(v).map((k) => [k, now])) } };
  if (v.posts) out.posts = put("posts", "url").sort((a, b) => b.at.localeCompare(a.at));
  if (v.visits) out.visits = put("visits", "day").sort((a, b) => a.day.localeCompare(b.day)).slice(-60);
  if (v.releases) out.releases = { ...told.releases, ...v.releases };
  if (v.posts || v.accounts) out.readings = [...(told.readings ?? []), { at: now, accounts: out.accounts, views: Object.fromEntries((out.posts ?? []).map((p) => [p.url, p.views])) }].slice(-60);
  await ask({ do: "tell", told: out }); console.log("told");
} else { console.error("read, or tell FILE"); process.exit(2); }
