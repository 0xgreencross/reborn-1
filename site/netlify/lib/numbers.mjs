// SPDX-License-Identifier: GPL-3.0-only
// What the private dashboard (public/dash) counts.
//   got/<firmware's sha256>/<hash of an install link>   { at }     this link was given that firmware's key (functions/key.mjs)
//   dash/told      what no server can read by itself, sent by whoever has the owner's key (tools/dash.mjs)
import { feedback, people, sha } from "./beta.mjs";
import { FROM } from "./mail.mjs";

// one small entry for each link and release, however often its page is opened. Nobody can tell from it whose link it was.
// Giving out the key never waits for this, and never fails with it
export async function given(st, context, key, release) {
  const count = async () => {
    if ((await st.get(`invites/${sha(key)}`, { type: "json" }))?.person === `people/${sha(FROM)}`) return;      // our own live tests
    await st.setJSON(`got/${release}/${sha(`got/${sha(key)}`)}`, { at: new Date().toISOString() }, { onlyIfNew: true });
  };
  const done = count().catch((e) => console.error("dash: not counted:", e.message));
  if (context?.waitUntil) context.waitUntil(done); else await done;
}

export async function numbers(st) {
  const [all, said, got, off, told] = await Promise.all([people(st), feedback(st), st.list({ prefix: "got/" }), st.list({ prefix: "quiet/" }), st.get("dash/told", { type: "json" })]);
  const them = all.filter((p) => p.email !== FROM), links = {};           // our own tests sign up with our own address
  for (const { key } of got.blobs) { const r = key.split("/")[1]; links[r] = (links[r] ?? 0) + 1; }
  return { at: new Date().toISOString(), signups: them.map(({ at, os }) => ({ at, os })), latest: them.slice(-5).reverse().map(({ email, os, at }) => ({ email, os, at })),
    unsubscribed: off.blobs.length, feedback: said.filter((f) => f.email !== FROM).reverse().slice(0, 50).map(({ about, text, version, at, email }) => ({ about, text, version, at, email })),
    links, told: told ?? {} };
}
export const tell = (st, v) => st.setJSON("dash/told", v);
