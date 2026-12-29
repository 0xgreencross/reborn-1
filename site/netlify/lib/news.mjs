// SPDX-License-Identifier: GPL-3.0-only
// News for everyone who signed up or waits: the final version, the printed skins. Nothing here sends by itself, the owner does
// (tools/beta.mjs news). Unsubscribing stops the news only: a tester keeps their place, their link and the email that brings it.
import { createHmac, timingSafeEqual } from "node:crypto";
import { people, sha, waiting } from "./beta.mjs";
import { mailNews } from "./mail.mjs";
import { SECRET } from "./private.mjs";

const mark = (who) => createHmac("sha256", Buffer.from(SECRET, "hex")).update(`unsubscribe/${who}`).digest().subarray(0, 16);
// the address's hash and our mark on it: the link works for as long as there are emails, and nobody can make one for someone else
export const offKey = (email) => Buffer.concat([Buffer.from(sha(email), "hex"), mark(sha(email))]).toString("base64url");
function whose(key) {
  if (typeof key !== "string" || !/^[\w-]{64}$/.test(key)) return null;
  const b = Buffer.from(key, "base64url"), who = b.subarray(0, 32).toString("hex");
  return timingSafeEqual(b.subarray(32), mark(who)) ? who : null;
}

export async function unsubscribe(st, key, back = false) {
  const who = whose(key);
  if (!who) return false;
  if (back) await st.delete(`quiet/${who}`);
  else await st.setJSON(`quiet/${who}`, { at: new Date().toISOString() });
  return true;
}

export async function quiet(st) { return new Set((await st.list({ prefix: "quiet/" })).blobs.map((b) => b.key.slice(6))); }

const HOURLY = 80, ONCE = 5;                                           // DreamHost takes 100 an hour, and sign-ups need some of them
// The next few who haven't had `id` yet, each of them once however often this runs. `skip`: whom it didn't work for just now
export async function sendNews(st, id, subject, text, skip = []) {
  const everyone = [...await people(st), ...await waiting(st)].map((v) => v.email), off = await quiet(st);
  const { blobs } = await st.list({ prefix: "news/" }), had = new Set(blobs.map((b) => b.key));
  const times = await Promise.all(blobs.map((b) => st.get(b.key, { type: "json" })));
  let room = HOURLY - times.filter((v) => v && Date.now() - Date.parse(v.at) < 3600e3).length;
  const todo = everyone.filter((e) => !off.has(sha(e)) && !had.has(`news/${id}/${sha(e)}`)), failed = [];
  let sent = 0;
  for (const email of todo.filter((e) => !skip.includes(e)).slice(0, Math.min(ONCE, Math.max(0, room)))) {
    const at = `news/${id}/${sha(email)}`;
    if (!(await st.setJSON(at, { at: new Date().toISOString() }, { onlyIfNew: true })).modified) continue;
    if (await mailNews(email, subject, text)) { sent++; room--; } else { await st.delete(at); failed.push(email); }
  }
  return { sent, failed, left: todo.length - sent, off: everyone.filter((e) => off.has(sha(e))).length, full: room <= 0 };
}
