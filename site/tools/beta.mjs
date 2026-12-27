#!/usr/bin/env node
// SPDX-License-Identifier: GPL-3.0-only
// The beta list:  SITE=https://... BETA_OWNER_KEY=... node tools/beta.mjs list | invite EMAIL | revoke EMAIL | forget EMAIL
const [what, email] = process.argv.slice(2);
if (!["list", "invite", "revoke", "forget"].includes(what) || (what !== "list" && !email)) {
  console.error("list | invite EMAIL | revoke EMAIL | forget EMAIL");
  process.exit(2);
}
const r = await fetch(new URL("/api/owner", process.env.SITE), {
  method: "POST", headers: { authorization: `Bearer ${process.env.BETA_OWNER_KEY}` }, body: JSON.stringify({ do: what, email }),
});
const v = await r.json();
if (!r.ok) { console.error(`${r.status}: ${v.error}`); process.exit(1); }
if (v.people) console.table(v.people); else console.log(v.link ?? "done");
