// SPDX-License-Identifier: GPL-3.0-only
// The beta's three emails, sent from the project's own mailbox at DreamHost. MAIL_PASSWORD is that mailbox's password, set at Netlify;
// without it nothing is sent, and the pages say nothing about email. MAIL_SERVER is for tests.
import { createTransport } from "nodemailer";
import { PAGES } from "./beta.mjs";

const FROM = "reborn@greencross.art";
const env = (k) => Netlify.env.get(k);
export const canMail = () => !!env("MAIL_PASSWORD");

const mistake = (what) => `You didn't sign up? Then somebody typed your address by mistake. Open the link and press ${what}, and you won't hear from us again.`;
const install = (first, key) => `${first}

This is your own install link:
${PAGES}/install/#${key}

Open it in Chrome or Edge, on a computer. Connect the FM-1 with a USB cable that carries data, press Install, and leave the cable in until it says Done. It takes about two minutes.

It replaces the FM-1's own firmware and erases the patterns saved in it. You can put M-VAVE's firmware back from the same page.

The quick guide, from an empty FM-1 to a short song:
${PAGES}/manual/

Something broken, or an idea? Tell us here:
${PAGES}/feedback/

${mistake("Delete my email")}
`;
const TEXT = {
  joined: (key) => ["Your ReBorn-1 install link", install("You're in the ReBorn-1 beta.", key)],
  place: (key) => ["Your place in the ReBorn-1 beta", install("A place in the ReBorn-1 beta opened up, and it's yours. You were next on the waiting list.", key)],
  waiting: (key) => ["You're on the ReBorn-1 waiting list", `You're on the waiting list for the ReBorn-1 beta. All 100 places are taken. When one opens up and you're next, you get an email with your own install link.

Until then you can play ReBorn-1 in your browser:
${PAGES}/play/

To take yourself off the list, open this link and press Take me off the list:
${PAGES}/#waiting=${key}

${mistake("Take me off the list")}
`],
};

// true: the mail server took it. It never throws, because a sign-up is good without its email too
export async function mail(to, what, key) {
  if (!canMail()) return false;
  const [subject, text] = TEXT[what](key), [host, port] = (env("MAIL_SERVER") ?? "smtp.dreamhost.com:587").split(":"), local = host === "localhost";
  const post = createTransport({ host, port: +port, secure: false, requireTLS: !local, ignoreTLS: local, auth: { user: FROM, pass: env("MAIL_PASSWORD") },
    connectionTimeout: 4000, greetingTimeout: 4000, socketTimeout: 5000 });
  try {
    await post.sendMail({ from: { name: "ReBorn-1", address: FROM }, to: { name: "", address: to }, subject, text, headers: { "Auto-Submitted": "auto-generated" } });
    return true;
  } catch (e) { console.error("mail:", what, e.code, e.responseCode); return false; } finally { post.close(); }
}
