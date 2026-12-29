#!/usr/bin/env node
// SPDX-License-Identifier: GPL-3.0-only
// The beta list:  SITE=https://... BETA_OWNER_KEY=... node tools/beta.mjs list | feedback | drop ID | invite EMAIL | revoke EMAIL | forget EMAIL
//   news ID FILE [EMAIL | send]
// news: FILE has the subject in its first line and the text under it. With an EMAIL it goes there only, to look at it. With `send` it goes to
// everyone on both lists who hasn't unsubscribed, once for each ID (final, skins). Only when the project's owner says so.
// invite also lets in someone from the waiting list, even when all the places are taken
import { readFileSync } from "node:fs";
const [what, email, file, to] = process.argv.slice(2);
if (!["list", "feedback", "drop", "invite", "revoke", "forget", "news"].includes(what) || (!["list", "feedback"].includes(what) && !email) || (what === "news" && !to)) {
  console.error("list | feedback | drop ID | invite EMAIL | revoke EMAIL | forget EMAIL | news ID FILE EMAIL | news ID FILE send");
  process.exit(2);
}
async function owner(q) {
  const r = await fetch(new URL("/api/owner", process.env.SITE), { method: "POST", headers: { authorization: `Bearer ${process.env.BETA_OWNER_KEY}` }, body: JSON.stringify(q) });
  const v = await r.json();
  if (!r.ok) { console.error(`${r.status}: ${v.error}`); process.exit(1); }
  return v;
}
if (what === "news") {
  const [subject, ...rest] = readFileSync(file, "utf8").split("\n"), q = { do: "news", id: email, subject: subject.trim(), text: rest.join("\n").trim() };
  if (to !== "send") { console.log((await owner({ ...q, to })).sent ? "sent" : "NOT sent"); process.exit(); }
  const skip = [];
  for (let sent = 0; ;) {
    const v = await owner({ ...q, skip });
    sent += v.sent; skip.push(...v.failed);
    if (v.left > skip.length && !v.full && (v.sent || v.failed.length)) continue;
    console.log(`sent ${sent}, unsubscribed ${v.off}, still to send ${v.left}${skip.length ? `, it failed for ${skip.join(" ")}` : ""}${v.full ? "\nThat's enough for one hour. Run the same command again then." : ""}`);
    process.exit();
  }
}
const v = await owner({ do: what, [what === "drop" ? "id" : "email"]: email });
if (v.feedback) for (const f of v.feedback) console.log(`${f.at}  ${f.about}  ${f.version}  ${f.email ?? "(email deleted)"}  ${f.id}\n${f.text}\n`);
else if (v.people) { console.table(v.people); if (v.waiting.length) { console.log("Waiting, first come first:"); console.table(v.waiting); } } else console.log(v.link ?? "done");
