// SPDX-License-Identifier: GPL-3.0-only
// The sign-in of the two private pages, public/mail and public/dash: one cookie for both.
import { randomBytes } from "node:crypto";
import { sha } from "./beta.mjs";

const NAME = "__Host-reborn-mail";
export const cookie = (token, seconds) => ({ "set-cookie": `${NAME}=${token}; Path=/; Max-Age=${seconds}; Secure; HttpOnly; SameSite=Strict` });
export const tokenOf = (req) => new RegExp(`(?:^|; )${NAME}=([\\w-]+)`).exec(req.headers.get("cookie") ?? "")?.[1];

// Who may look: a device that was let in. A link lets one device in, once, within a week; the store has only hashes, as with the install links
//   mail-links/<sha256 of the key>   { until }      mail-devices/<sha256 of the token>   { at, until }
const WEEK = 7 * 864e5, STAY = 90 * 864e5;
export async function newLink(st) {
  const key = randomBytes(24).toString("base64url");
  await st.setJSON(`mail-links/${sha(key)}`, { until: Date.now() + WEEK });
  return key;
}
export async function letDeviceIn(st, key) {
  if (typeof key !== "string" || !/^[\w-]{32}$/.test(key)) return null;
  const at = `mail-links/${sha(key)}`, v = await st.get(at, { type: "json" });
  if (!v) return null;
  await st.delete(at);
  // two who open it at the same moment: one gets in
  if (v.until < Date.now() || !(await st.setJSON(`mail-used/${sha(key)}`, { at: Date.now() }, { onlyIfNew: true })).modified) return null;
  const token = randomBytes(32).toString("base64url");
  await st.setJSON(`mail-devices/${sha(token)}`, { at: new Date().toISOString(), until: Date.now() + STAY });
  return { token, seconds: STAY / 1000 };
}
export async function isDevice(st, token) {
  if (typeof token !== "string" || !/^[\w-]{43}$/.test(token)) return false;
  const v = await st.get(`mail-devices/${sha(token)}`, { type: "json" });
  return !!v && v.until > Date.now();
}
export const dropDevice = (st, token) => st.delete(`mail-devices/${sha(token)}`);
export async function dropDevices(st) {
  for (const prefix of ["mail-devices/", "mail-links/"]) await Promise.all((await st.list({ prefix })).blobs.map((b) => st.delete(b.key)));
}
