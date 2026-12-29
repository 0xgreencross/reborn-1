#!/usr/bin/env node
// SPDX-License-Identifier: GPL-3.0-only
// The beta list:  SITE=https://... BETA_OWNER_KEY=... node tools/beta.mjs list | feedback | drop ID | invite EMAIL | revoke EMAIL | forget EMAIL
// invite also lets in someone from the waiting list, even when all the places are taken
const [what, email] = process.argv.slice(2);
if (!["list", "feedback", "drop", "invite", "revoke", "forget"].includes(what) || (!["list", "feedback"].includes(what) && !email)) {
  console.error("list | feedback | drop ID | invite EMAIL | revoke EMAIL | forget EMAIL");
  process.exit(2);
}
const r = await fetch(new URL("/api/owner", process.env.SITE), {
  method: "POST", headers: { authorization: `Bearer ${process.env.BETA_OWNER_KEY}` }, body: JSON.stringify({ do: what, [what === "drop" ? "id" : "email"]: email }),
});
const v = await r.json();
if (!r.ok) { console.error(`${r.status}: ${v.error}`); process.exit(1); }
if (v.feedback) for (const f of v.feedback) console.log(`${f.at}  ${f.about}  ${f.version}  ${f.email ?? "(email deleted)"}  ${f.id}\n${f.text}\n`);
else if (v.people) { console.table(v.people); if (v.waiting.length) { console.log("Waiting, first come first:"); console.table(v.waiting); } } else console.log(v.link ?? "done");
