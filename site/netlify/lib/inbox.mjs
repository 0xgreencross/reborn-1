// SPDX-License-Identifier: GPL-3.0-only
// The project's own mailbox, for its private mail page (public/mail): read, reply, write. The password stays here (MAIL_PASSWORD, as
// for lib/mail.mjs). Mail is shown as plain text only, and nothing is ever deleted. IMAP_SERVER is for tests.
import { randomBytes } from "node:crypto";
import { ImapFlow } from "imapflow";
import { simpleParser } from "mailparser";
import { createTransport } from "nodemailer";
import { sha } from "./beta.mjs";
import { FROM, server } from "./mail.mjs";

const env = (k) => Netlify.env.get(k);
const SHOWN = 60, BIGGEST = 8e6;

async function mailbox(work) {
  const [host, port] = (env("IMAP_SERVER") ?? "imap.dreamhost.com:993").split(":"), local = host === "localhost";
  const c = new ImapFlow({ host, port: +port, secure: !local, ...(local && { doSTARTTLS: false }), auth: { user: FROM, pass: env("MAIL_PASSWORD") }, logger: false,
    connectionTimeout: 5000, greetingTimeout: 5000, socketTimeout: 9000 });
  c.on("error", () => {});                                            // it also rejects what was being asked
  await c.connect();
  try { return await work(c); } finally { await c.logout().catch(() => c.close()); }
}
const sentBox = async (c) => {
  const all = await c.list();
  return (all.find((b) => b.specialUse === "\\Sent") ?? all.find((b) => /^(INBOX\.)?Sent( Items| Messages)?$/i.test(b.path)))?.path ?? null;
};
const open = async (c, box) => {
  const path = box === "sent" ? await sentBox(c) : "INBOX";
  return path ? c.mailboxOpen(path) : null;
};
const who = (a) => (a?.[0] ? { name: a[0].name ?? "", email: a[0].address ?? "" } : { name: "", email: "" });

// the newest first
export const list = (box) => mailbox(async (c) => {
  const m = await open(c, box);
  if (!m?.exists) return [];
  const all = [];
  for await (const v of c.fetch(`${Math.max(1, m.exists - SHOWN + 1)}:*`, { uid: true, envelope: true, flags: true, internalDate: true })) {
    all.push({ uid: v.uid, ...who(box === "sent" ? v.envelope.to : v.envelope.from), subject: v.envelope.subject ?? "", at: new Date(v.internalDate ?? v.envelope.date).toISOString(),
      seen: v.flags.has("\\Seen"), answered: v.flags.has("\\Answered") });
  }
  return all.sort((a, b) => b.at.localeCompare(a.at));
});

async function whole(c, uid) {
  const size = await c.fetchOne(String(uid), { size: true }, { uid: true });
  if (!size) return null;
  const { source } = await c.fetchOne(String(uid), { source: size.size > BIGGEST ? { start: 0, maxLength: BIGGEST } : true }, { uid: true });
  return simpleParser(source, { skipImageLinks: true, skipTextToHtml: true });
}
const people = (v) => (v?.value ?? []).map((a) => ({ name: a.name ?? "", email: a.address ?? "" }));

export const read = (box, uid, mark = true) => mailbox(async (c) => {
  if (!(await open(c, box))) return null;
  const m = await whole(c, uid);
  if (!m) return null;
  if (mark && box !== "sent") await c.messageFlagsAdd(String(uid), ["\\Seen"], { uid: true });
  return { uid, from: people(m.from), to: people(m.to), replyTo: people(m.replyTo), subject: m.subject ?? "", at: (m.date ?? new Date()).toISOString(), text: (m.text ?? "").trim(),
    files: m.attachments.map((a) => ({ name: a.filename ?? a.contentType, size: a.size })) };
});

// a new email (to, subject), or the answer to `uid`: then who gets it, the subject and the thread come from that email
export const write = ({ uid, to, subject, text }) => mailbox(async (c) => {
  const mail = { from: { name: "ReBorn-1", address: FROM }, to, subject, text: text.trim() };
  if (uid) {
    await open(c, "inbox");
    const m = await whole(c, uid), back = m && (people(m.replyTo)[0] ?? people(m.from)[0]);
    if (!back?.email) return { error: "gone" };
    Object.assign(mail, { to: back.email, subject: /^re:/i.test(m.subject ?? "") ? m.subject : `Re: ${m.subject ?? ""}`, inReplyTo: m.messageId,
      references: [m.references ?? [], m.messageId ?? []].flat() });
    mail.text += `\n\nOn ${(m.date ?? new Date()).toUTCString().slice(0, 16)}, ${back.name || back.email} wrote:\n${(m.text ?? "").trim().split("\n").map((l) => `> ${l}`).join("\n")}\n`;
  }
  const { message: raw } = await createTransport({ streamTransport: true, buffer: true }).sendMail(mail), post = createTransport(server());
  try { await post.sendMail({ envelope: { from: FROM, to: [mail.to] }, raw }); } finally { post.close(); }
  // it's sent: what follows is only for our own records, and mustn't make anyone send it twice
  try {
    if (uid) await c.messageFlagsAdd(String(uid), ["\\Answered", "\\Seen"], { uid: true });
    const sent = await sentBox(c);
    if (sent) await c.append(sent, raw, ["\\Seen"]);
  } catch (e) { console.error("inbox: sent, but not filed:", e.code ?? e.message); }
  return { sent: true, to: mail.to };
});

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
