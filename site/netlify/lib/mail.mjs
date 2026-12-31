// SPDX-License-Identifier: GPL-3.0-only
// The beta's email with the install link and the news, sent from the project's own mailbox at DreamHost. MAIL_PASSWORD is that mailbox's password, set at Netlify;
// without it nothing is sent, and the pages say nothing about email. MAIL_SERVER is for tests.
import { createTransport } from "nodemailer";
import { PAGES } from "./beta.mjs";
import { offKey } from "./news.mjs";

export const FROM = "reborn@greencross.art";
const env = (k) => Netlify.env.get(k);
export const canMail = () => !!env("MAIL_PASSWORD");

const mistake = `You didn't sign up? Then somebody typed your address by mistake. Open your install link and press Delete my email, and you won't hear from us again.`;
const later = (to) => `We'll write again about new betas, important notices, the final version and printed skins for the FM-1. To unsubscribe from those emails:
${PAGES}/unsubscribe/#${offKey(to)}`;
const install = (key, to) => `You're in the ReBorn-1 beta.

This is your own install link:
${PAGES}/install/#${key}

Open it in Chrome or Edge, on a computer. Connect the FM-1 with a USB cable that carries data, press Install, and leave the cable in until it says Done. It takes about two minutes.

It replaces the FM-1's own firmware and erases the patterns saved in it. You can put M-VAVE's firmware back from the same page.

Is there an M-VAVE logo under your FM-1's screen? Then you have the newer version. One tester has ReBorn-1 running on it, but we haven't confirmed the sound, saving or updating there yet.

ReBorn-1 starts empty, so PLAY is silent until you add a beat. Press SEQ, black key 1, then white keys 1, 5, 9 and 13. Now press PLAY.

The quick guide, from an empty FM-1 to a short song:
${PAGES}/manual/

Something broken, or an idea? Tell us here:
${PAGES}/feedback/

${later(to)}

${mistake}
`;
const TEXT = {
  joined: (key, to) => ["Your ReBorn-1 install link", install(key, to)],
};

export async function mail(to, what, key) {
  const [subject, text] = TEXT[what](key, to);
  return send(to, what, subject, text, { "Auto-Submitted": "auto-generated" });
}

// The button mail programs show beside the sender asks the function itself (RFC 8058); the link in the text opens a page
export const mailNews = (to, subject, text) => send(to, "news", subject, `${text.trim()}

--
You get this because you signed up for the ReBorn-1 beta. Unsubscribe:
${PAGES}/unsubscribe/#${offKey(to)}
`, { "List-Unsubscribe": `<https://reborn-1.netlify.app/api/unsubscribe?key=${offKey(to)}>`, "List-Unsubscribe-Post": "List-Unsubscribe=One-Click" });

export function server() {
  const [host, port] = (env("MAIL_SERVER") ?? "smtp.dreamhost.com:587").split(":"), local = host === "localhost";
  return { host, port: +port, secure: false, requireTLS: !local, ignoreTLS: local, auth: { user: FROM, pass: env("MAIL_PASSWORD") },
    connectionTimeout: 4000, greetingTimeout: 4000, socketTimeout: 5000 };
}

// true: the mail server took it. It never throws, because a sign-up is good without its email too
async function send(to, what, subject, text, headers) {
  if (!canMail()) return false;
  const post = createTransport(server());
  try {
    await post.sendMail({ from: { name: "ReBorn-1", address: FROM }, to: { name: "", address: to }, subject, text, headers });
    return true;
  } catch (e) { console.error("mail:", what, e.code, e.responseCode); return false; } finally { post.close(); }
}
