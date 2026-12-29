// SPDX-License-Identifier: GPL-3.0-only
// Who signed up, and who has an install link.
// The first LIMIT people get a place and a link; everybody after that waits, and the next one is let in when a place is given back.
//   people/<sha256 of the address>   { email, os, at, place, invitedAt?, mailedAt? }
//   places/<1 to LIMIT>              { person }
//   waiting/<sha256 of the address>  { email, os, at, mailedAt? }
//   leave/<sha256 of the key>        { waiting }          takes someone off the waiting list
//   invites/<sha256 of the key>      { person }
//   quiet/<sha256 of the address>    { at }               no news, please (news.mjs)
//   news/<which>/<sha256 of the address>   { at }         has had this news
//   feedback/<sha256 of the address>/<when>   { about, text, version, at }
// The key itself is only in the link: the store can't give anyone's link away.
import { createHash, randomBytes, timingSafeEqual } from "node:crypto";
import { getStore } from "@netlify/blobs";
import { canMail, mail } from "./mail.mjs";

export const sha = (s) => createHash("sha256").update(s).digest("hex");
export const SYSTEMS = ["mac", "windows", "linux"];
export const LIMIT = 100, TELL = 50;                                   // from TELL places taken on, everybody sees how many are left

// previews of the site get a list of their own, never the real one
export function store(context) {
  const where = context?.deploy?.context ?? "dev";
  return getStore({ name: where === "production" ? "beta" : `beta-${where}`, consistency: "strong" });
}

export function address(s) {
  const email = typeof s === "string" ? s.trim().toLowerCase() : "";
  return email.length <= 254 && /^[^\s@"<>,;:]+@[^\s@"<>,;:]+\.[^\s@"<>,;:.]{2,}$/.test(email) ? email : null;
}

// a free place for this person, or null. `onlyIfNew` lets one of two people who ask at the same moment have it, never both
async function takePlace(st, person) {
  const { blobs } = await st.list({ prefix: "places/" }), taken = new Set(blobs.map((b) => b.key));
  for (let n = 1; n <= LIMIT; n++) {
    const at = `places/${n}`;
    if (!taken.has(at) && (await st.setJSON(at, { person }, { onlyIfNew: true })).modified) return n;
  }
  return null;
}

// Does the next one get a place? One that is given back goes to someone who waits (the owner's `invite`), not to whoever comes by
export async function placesLeft(st) {
  const [places, waiting] = await Promise.all(["places/", "waiting/"].map(async (prefix) => (await st.list({ prefix })).blobs.length));
  return waiting ? 0 : Math.max(0, LIMIT - places);
}

// true: they have a place. false: they wait
export async function signUp(st, email, os) {
  const who = sha(email), person = `people/${who}`, v = { email, os, at: new Date().toISOString() };
  if (await st.get(person, { type: "json" })) return true;
  const place = (await placesLeft(st)) ? await takePlace(st, person) : null;
  if (place === null) { await st.setJSON(`waiting/${who}`, v, { onlyIfNew: true }); return false; }
  // the same address twice at the same moment: one place is enough
  if (!(await st.setJSON(person, { ...v, place }, { onlyIfNew: true })).modified) await st.delete(`places/${place}`);
  return true;
}

// a key that takes them off the waiting list again
export async function leaveKey(st, email) {
  const key = randomBytes(24).toString("base64url");
  await st.setJSON(`leave/${sha(key)}`, { waiting: `waiting/${sha(email)}` });
  return key;
}

async function all(st, prefix) {
  const { blobs } = await st.list({ prefix });
  return (await Promise.all(blobs.map((b) => st.get(b.key, { type: "json" })))).filter(Boolean).sort((a, b) => a.at.localeCompare(b.at));
}
export const people = async (st) => (await all(st, "people/")).map(({ email, os, at, place, invitedAt }) => ({ email, os, at, place: place ?? null, invitedAt: invitedAt ?? null }));
export const waiting = async (st) => (await all(st, "waiting/")).map(({ email, os, at }) => ({ email, os, at }));

// someone who waits gets in, also when no place is free (the owner may). false: they don't wait, or somebody else is letting them in
export async function letIn(st, email) {
  const who = sha(email), v = await st.get(`waiting/${who}`, { type: "json" });
  if (!v) return false;
  const place = await takePlace(st, `people/${who}`), mine = (await st.setJSON(`people/${who}`, { email, os: v.os, at: v.at, place }, { onlyIfNew: true })).modified;
  if (!mine && place) await st.delete(`places/${place}`);
  await st.delete(`waiting/${who}`);
  return mine;
}

// A place was given back: the next one who waits gets it, and an email with the link. If the email doesn't go out they keep waiting,
// as the first in line, and it's tried again when somebody signs up or leaves
export async function nextIn(st) {
  if (!canMail()) return;
  for (;;) {
    if ((await st.list({ prefix: "places/" })).blobs.length >= LIMIT) return;
    const [first] = await all(st, "waiting/");
    if (!first) return;
    if (!(await letIn(st, first.email))) return;
    const id = `people/${sha(first.email)}`;
    if (await mail(first.email, "place", await invite(st, first.email))) continue;
    await st.setJSON(`waiting/${sha(first.email)}`, first);
    await takeBack(st, id);
    await dropPerson(st, id);
    return;
  }
}

// one email an hour to one address: anyone can type someone else's into the form
export async function tell(st, email, what, key) {
  const id = `${what === "waiting" ? "waiting" : "people"}/${sha(email)}`, v = await st.get(id, { type: "json" });
  if (!v || Date.now() - Date.parse(v.mailedAt ?? 0) < 3600e3 || !(await mail(email, what, key))) return false;
  await st.setJSON(id, { ...v, mailedAt: new Date().toISOString() });
  return true;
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

async function dropPerson(st, person) {
  const place = (await st.get(person, { type: "json" }))?.place;
  await st.delete(person);
  if (place) await st.delete(`places/${place}`);
}

// what the news keeps about an address goes with it
async function dropNews(st, who) {
  const { blobs } = await st.list({ prefix: "news/" });
  await Promise.all([`quiet/${who}`, ...blobs.map((b) => b.key).filter((k) => k.endsWith(`/${who}`))].map((k) => st.delete(k)));
}

// "Delete my email", by whoever has the link: the address goes, and this link with it. Other links stay, as above
export async function forgetMe(st, key) {
  if (await leave(st, key)) return true;
  if (!(await mayInstall(st, key))) return false;
  const at = `invites/${sha(key)}`, { person } = await st.get(at, { type: "json" });
  await dropPerson(st, person);
  await unsign(st, person);
  await dropNews(st, person.slice(7));
  await st.delete(at);
  return true;
}

// "Take me off the list", by someone who waits
async function leave(st, key) {
  if (typeof key !== "string" || !/^[\w-]{32}$/.test(key)) return false;
  const at = `leave/${sha(key)}`, v = await st.get(at, { type: "json" });
  if (!v) return false;
  // let in since then: this key is from before, and only takes away what still waits
  if (await st.get(v.waiting, { type: "json" })) { await st.delete(v.waiting); await dropNews(st, v.waiting.slice(8)); }
  await st.delete(at);
  return true;
}

// they lose their links and keep their place; `forget` gives that back too
export async function revoke(st, email, forget) {
  const id = `people/${sha(email)}`, p = await st.get(id, { type: "json" });
  if (!p) {
    const w = `waiting/${sha(email)}`;
    if (!forget || !(await st.get(w, { type: "json" }))) return false;
    await st.delete(w);
    await dropNews(st, w.slice(8));
    return true;
  }
  await takeBack(st, id);
  if (forget) { await dropPerson(st, id); await unsign(st, id); await dropNews(st, id.slice(7)); }
  else await st.setJSON(id, { email: p.email, os: p.os, at: p.at, place: p.place });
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
