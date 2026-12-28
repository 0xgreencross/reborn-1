// SPDX-License-Identifier: GPL-3.0-only
// Who signed up, and who has an install link.
//   people/<sha256 of the address>   { email, os, at, invitedAt? }
//   invites/<sha256 of the key>      { person }
//   feedback/<sha256 of the address>/<when>   { about, text, version, at }
// The key itself is only in the link: the store can't give anyone's link away.
import { createHash, randomBytes, timingSafeEqual } from "node:crypto";
import { getStore } from "@netlify/blobs";

const sha = (s) => createHash("sha256").update(s).digest("hex");
export const SYSTEMS = ["mac", "windows", "linux"];

// previews of the site get a list of their own, never the real one
export function store(context) {
  const where = context?.deploy?.context ?? "dev";
  return getStore({ name: where === "production" ? "beta" : `beta-${where}`, consistency: "strong" });
}

export function address(s) {
  const email = typeof s === "string" ? s.trim().toLowerCase() : "";
  return email.length <= 254 && /^[^\s@"<>,;:]+@[^\s@"<>,;:]+\.[^\s@"<>,;:.]{2,}$/.test(email) ? email : null;
}

export async function signUp(st, email, os) {
  await st.setJSON(`people/${sha(email)}`, { email, os, at: new Date().toISOString() }, { onlyIfNew: true });
}

export async function people(st) {
  const { blobs } = await st.list({ prefix: "people/" });
  const all = await Promise.all(blobs.map((b) => st.get(b.key, { type: "json" })));
  return all.filter(Boolean).map(({ email, os, at, invitedAt }) => ({ email, os, at, invitedAt: invitedAt ?? null }))
    .sort((a, b) => a.at.localeCompare(b.at));
}

// a new key for someone who signed up. null: they haven't
// The ones they had keep working, because anyone can type someone else's address into the form: `only` takes them back
export async function invite(st, email, only = false) {
  const id = `people/${sha(email)}`, p = await st.get(id, { type: "json" });
  if (!p) return null;
  if (only) await takeBack(st, id);
  const key = randomBytes(24).toString("base64url");
  await st.setJSON(`invites/${sha(key)}`, { person: id });
  await st.setJSON(id, { ...p, invitedAt: new Date().toISOString() });
  return key;
}

async function takeBack(st, id) {
  const { blobs } = await st.list({ prefix: "invites/" });
  await Promise.all(blobs.map(async (b) => { if ((await st.get(b.key, { type: "json" }))?.person === id) await st.delete(b.key); }));
}

const DAILY = 30;                                                      // from one person
export async function addFeedback(st, key, v) {
  const { person } = await st.get(`invites/${sha(key)}`, { type: "json" }), at = new Date().toISOString(), of = `feedback/${person.slice(7)}/`;
  const { blobs } = await st.list({ prefix: of + at.slice(0, 10) });
  if (blobs.length >= DAILY) return false;
  await st.setJSON(`${of}${at}-${randomBytes(3).toString("hex")}`, { ...v, at });
  return true;
}

// what everybody wrote, oldest first, with the address of whoever is still on the list
export async function feedback(st) {
  const { blobs } = await st.list({ prefix: "feedback/" }), who = {};
  const all = await Promise.all(blobs.map(async ({ key }) => {
    const id = key.split("/")[1];
    return { id: key.slice(9), email: (await (who[id] ??= st.get(`people/${id}`, { type: "json" })))?.email ?? null, ...(await st.get(key, { type: "json" })) };
  }));
  return all.sort((a, b) => a.at.localeCompare(b.at));
}

// someone's address goes: what they wrote stays, without a trace of who
async function unsign(st, person) {
  const { blobs } = await st.list({ prefix: `feedback/${person.slice(7)}/` });
  await Promise.all(blobs.map(async ({ key }) => {
    await st.setJSON(`feedback/nobody/${key.split("/")[2]}`, await st.get(key, { type: "json" }));
    await st.delete(key);
  }));
}

// "Delete my email", by whoever has the link: the address goes, and this link with it. Other links stay, as above
export async function forgetMe(st, key) {
  if (!(await mayInstall(st, key))) return false;
  const at = `invites/${sha(key)}`, { person } = await st.get(at, { type: "json" });
  await st.delete(person);
  await unsign(st, person);
  await st.delete(at);
  return true;
}

export async function revoke(st, email, forget) {
  const id = `people/${sha(email)}`, p = await st.get(id, { type: "json" });
  if (!p) return false;
  await takeBack(st, id);
  if (forget) { await st.delete(id); await unsign(st, id); }
  else await st.setJSON(id, { email: p.email, os: p.os, at: p.at });
  return true;
}

export async function mayInstall(st, key) {
  if (typeof key !== "string" || !/^[\w-]{32}$/.test(key)) return false;
  return (await st.get(`invites/${sha(key)}`, { type: "json" })) !== null;
}

export function isOwner(req, secret) {
  if (!secret || secret.length < 24) return false;                    // not set up: nobody is
  const got = (req.headers.get("authorization") ?? "").replace(/^Bearer /, "");
  return timingSafeEqual(Buffer.from(sha(got)), Buffer.from(sha(secret)));
}

// a small JSON body, or null
export async function body(req, most = 2000) {
  try {
    const s = await req.text();
    const v = s.length <= most ? JSON.parse(s) : null;
    return v && typeof v === "object" ? v : null;
  } catch { return null; }
}

// the pages people see are on another host (src/api.js), and the browser lets only them read the answers
export const PAGES = "https://reborn.greencross.art";
export const shared = { "cache-control": "no-store", "access-control-allow-origin": PAGES };
export const answer = (status, v) => Response.json(v, { status, headers: shared });
