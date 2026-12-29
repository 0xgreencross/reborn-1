// SPDX-License-Identifier: GPL-3.0-only
// The beta's three emails and the news, sent from the project's own mailbox at DreamHost. MAIL_PASSWORD is that mailbox's password, set at Netlify;
// without it nothing is sent, and the pages say nothing about email. MAIL_SERVER is for tests.
import { createTransport } from "nodemailer";
import { PAGES } from "./beta.mjs";
import { offKey } from "./news.mjs";

const FROM = "reborn@greencross.art";
const env = (k) => Netlify.env.get(k);
export const canMail = () => !!env("MAIL_PASSWORD");

const mistake = (link, what) => `You didn't sign up? Then somebody typed your address by mistake. Open ${link} and press ${what}, and you won't hear from us again.`;
const later = (to) => `We'll write again when the final version is ready, and when printed skins for the FM-1 are for sale. To unsubscribe from those emails:
${PAGES}/unsubscribe/#${offKey(to)}`;
const install = (first, key, to) => `${first}

This is your own install link:
${PAGES}/install/#${key}

Open it in Chrome or Edge, on a computer. Connect the FM-1 with a USB cable that carries data, press Install, and leave the cable in until it says Done. It takes about two minutes.

It replaces the FM-1's own firmware and erases the patterns saved in it. You can put M-VAVE's firmware back from the same page.

The quick guide, from an empty FM-1 to a short song:
${PAGES}/manual/

Something broken, or an idea? Tell us here:
${PAGES}/feedback/

${later(to)}

${mistake("your install link", "Delete my email")}
`;
const TEXT = {
  joined: (key, to) => ["Your ReBorn-1 install link", install("You're in the ReBorn-1 beta.", key, to)],
  place: (key, to) => ["Your place in the ReBorn-1 beta", install("A place in the ReBorn-1 beta opened up, and it's yours. You were next on the waiting list.", key, to)],
  waiting: (key, to) => ["You're on the ReBorn-1 waiting list", `You're on the waiting list for the ReBorn-1 beta. All 100 places are taken. When one opens up and you're next, you get an email with your own install link.

Until then you can play ReBorn-1 in your browser:
${PAGES}/play/

To take yourself off the list, open this link and press Take me off the list:
${PAGES}/#waiting=${key}

${later(to)}

${mistake("the link to take yourself off the list", "Take me off the list")}
`],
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

// true: the mail server took it. It never throws, because a sign-up is good without its email too
async function send(to, what, subject, text, headers) {
  if (!canMail()) return false;
  const [host, port] = (env("MAIL_SERVER") ?? "smtp.dreamhost.com:587").split(":"), local = host === "localhost";
  const post = createTransport({ host, port: +port, secure: false, requireTLS: !local, ignoreTLS: local, auth: { user: FROM, pass: env("MAIL_PASSWORD") },
    connectionTimeout: 4000, greetingTimeout: 4000, socketTimeout: 5000 });
  try {
    await post.sendMail({ from: { name: "ReBorn-1", address: FROM }, to: { name: "", address: to }, subject, text, headers });
    return true;
  } catch (e) { console.error("mail:", what, e.code, e.responseCode); return false; } finally { post.close(); }
}
