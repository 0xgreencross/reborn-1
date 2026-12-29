// SPDX-License-Identifier: GPL-3.0-only
// The private mail page's only door (public/mail), and the owner's (tools/mail.mjs): no answer has any mail in it unless the asker is let in.
import { address, body, isOwner, store } from "../lib/beta.mjs";
import { dropDevice, dropDevices, isDevice, letDeviceIn, list, newLink, read, write } from "../lib/inbox.mjs";
import { canMail } from "../lib/mail.mjs";

const NAME = "__Host-reborn-mail";
const answer = (status, v, headers = {}) => Response.json(v, { status, headers: { "cache-control": "no-store", ...headers } });
const cookie = (token, seconds) => ({ "set-cookie": `${NAME}=${token}; Path=/; Max-Age=${seconds}; Secure; HttpOnly; SameSite=Strict` });

export default async (req, context) => {
  const owner = isOwner(req, Netlify.env.get("BETA_OWNER_KEY")), here = new URL(req.url).origin;
  if (!owner && req.headers.get("origin") !== here) return answer(403, { error: "origin" });      // only our own page may use the cookie
  const b = await body(req, 60000), st = store(context);
  if (b?.do === "enter") {
    const in_ = await letDeviceIn(st, b.key);
    return in_ ? answer(200, { ok: true }, cookie(in_.token, in_.seconds)) : answer(403, { error: "link" });
  }
  const token = new RegExp(`(?:^|; )${NAME}=([\\w-]+)`).exec(req.headers.get("cookie") ?? "")?.[1];
  if (!owner && !(await isDevice(st, token))) return answer(403, { error: "device" });
  if (b?.do === "leave" && token) { await dropDevice(st, token); return answer(200, { ok: true }, cookie("", 0)); }
  if (b?.do === "link") return answer(200, { link: `${here}/mail/#${await newLink(st)}` });
  if (b?.do === "close" && owner) { await dropDevices(st); return answer(200, { ok: true }); }
  if (!canMail()) return answer(503, { error: "password" });
  const box = b?.box === "sent" ? "sent" : "inbox", uid = Number.isSafeInteger(b?.uid) && b.uid > 0 ? b.uid : null;
  try {
    if (b?.do === "list") return answer(200, { mail: await list(box) });
    if (b?.do === "read" && uid) { const m = await read(box, uid, !owner); return m ? answer(200, m) : answer(404, { error: "gone" }); }
    if (b?.do === "write") {
      const to = address(b.to), text = typeof b.text === "string" ? b.text.trim() : "", subject = typeof b.subject === "string" ? b.subject.trim() : "";
      if (!text || (!uid && (!to || !subject || /[\r\n]/.test(subject)))) return answer(400, { error: "text" });
      const r = await write(uid ? { uid, text } : { to, subject, text });
      return r.error ? answer(404, r) : answer(200, r);
    }
  } catch (e) { console.error("inbox:", b?.do, e.code ?? "", e.authenticationFailed ? "password" : e.message); return answer(502, { error: e.authenticationFailed ? "password" : "mailbox" }); }
  return answer(400, { error: "do" });
};

export const config = {
  path: "/api/inbox",
  method: "POST",
  rateLimit: { action: "rate_limit", aggregateBy: ["ip", "domain"], windowSize: 60, windowLimit: 60 },
};
