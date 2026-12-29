// SPDX-License-Identifier: GPL-3.0-only
// The emails, against a mail server on this computer:  node test/mail.mjs   (after private.py)
import net from "node:net";
import { serve } from "./serve.mjs";
import { LIMIT } from "../netlify/lib/beta.mjs";

let bad = 0, up = true;
const ok = (c, what) => { console.log((c ? "ok   " : "FAIL ") + what); if (!c) bad++; };
const post = [];                                                       // { to, from, subject, text }
const smtp = net.createServer((c) => {
  let buf = "", body = false, m = {};
  c.on("error", () => {});
  c.write("220 test\r\n");
  c.on("data", (d) => {
    buf += d;
    for (;;) {
      if (body) {
        const end = buf.indexOf("\r\n.\r\n");
        if (end < 0) return;
        const [head, ...rest] = buf.slice(0, end).split("\r\n\r\n"), raw = rest.join("\n\n");
        const plain = /quoted-printable/i.test(head) ? raw.replace(/=\r?\n/g, "").replace(/(=[0-9A-F]{2})+/g, (s) => Buffer.from(s.replace(/=/g, ""), "hex").toString()) : raw;
        m.subject = /^Subject: (.*)$/mi.exec(head)[1]; m.head = head; m.text = plain.replace(/\r/g, "");
        post.push(m); m = {}; body = false; buf = buf.slice(end + 5); c.write("250 taken\r\n"); continue;
      }
      const at = buf.indexOf("\r\n");
      if (at < 0) return;
      const l = buf.slice(0, at); buf = buf.slice(at + 2);
      if (/^EHLO/i.test(l)) c.write("250-test\r\n250 AUTH PLAIN\r\n");
      else if (/^AUTH PLAIN/i.test(l)) { const [, user, pass] = Buffer.from(l.split(" ")[2], "base64").toString().split("\0"); c.write(user === "reborn@greencross.art" && pass === "right" ? "235 in\r\n" : "535 no\r\n"); }
      else if (/^MAIL FROM/i.test(l)) { m.from = l; c.write("250 ok\r\n"); }
      else if (/^RCPT TO/i.test(l)) { m.to = /<(.*)>/.exec(l)[1]; c.write(up ? "250 ok\r\n" : "451 later\r\n"); }
      else if (/^DATA/i.test(l)) { body = true; c.write("354 go\r\n"); }
      else c.write("250 ok\r\n");
    }
  });
});
await new Promise((r) => smtp.listen(0, r));
const extra = { MAIL_SERVER: `localhost:${smtp.address().port}` };
const s = await serve(0, undefined, extra);
const call = async (path, v, headers = {}) => (await fetch(s.url + path, { method: "POST", headers, body: JSON.stringify(v) })).json();
const join = (n) => call("/api/signup", { email: `${n}@example.com`, os: "mac" }), owner = (v) => call("/api/owner", v, { authorization: `Bearer ${s.ownerKey}` });
const works = async (key) => (await fetch(s.url + "/api/key", { method: "POST", body: JSON.stringify({ key, file: "firmware", release: "0".repeat(64) }) })).status === 200;
const linkIn = (m) => /\/install\/#([\w-]{32})\n/.exec(m.text)?.[1];

ok((await join("zoe")).mailed === false && !post.length, "no password: no email, and the sign-up works");
await owner({ do: "forget", email: "zoe@example.com" });
extra.MAIL_PASSWORD = "wrong";
const zoe = await join("zoe");
ok(zoe.link && zoe.mailed === false && !post.length, "the mail server says no: the sign-up works all the same");
await owner({ do: "forget", email: "zoe@example.com" });
extra.MAIL_PASSWORD = "right";
const ann = await join("ann");
ok(ann.mailed && post.length === 1 && post[0].to === "ann@example.com" && post[0].subject === "Your ReBorn-1 install link", "Ann gets one email");
ok(linkIn(post[0]) === ann.link.split("#")[1] && await works(linkIn(post[0])), "with the link the page showed her");
ok(/^From: "ReBorn-1" <reborn@greencross\.art>/m.test(post[0].head) && !/[^\x00-\x7f]/.test(post[0].text), "from ReBorn-1, in plain letters");
const again = await join("ann");
ok(again.link && !again.mailed && post.length === 1, "again within the hour: a link on the page, no second email");
for (let n = 2; n <= LIMIT; n++) await join("t" + n);
ok(post.length === LIMIT, "a hundred testers, a hundred emails");
const w = await join("wim"), x = await join("xia"); await join("yan");
ok(w.waiting && w.mailed && post.at(-3).subject === "You're on the ReBorn-1 waiting list" && post.at(-3).text.includes(`/#waiting=${w.waiting}\n`), "the waiting list has its own email, with a way off it");
ok(!linkIn(post.at(-3)), "and no install link");
let n = post.length;
await call("/api/forget", { key: ann.link.split("#")[1] });
let list = await owner({ do: "list" });
ok(post.length === n + 1 && post.at(-1).to === "wim@example.com" && post.at(-1).subject === "Your place in the ReBorn-1 beta" && await works(linkIn(post.at(-1))), "Ann leaves: Wim is next and gets a link that works");
ok(list.people.length === LIMIT && list.waiting.map((v) => v.email).join() === "xia@example.com,yan@example.com", "still 100, and two wait");
up = false; n = post.length;
await owner({ do: "forget", email: "t2@example.com" });
list = await owner({ do: "list" });
ok(post.length === n && list.people.length === LIMIT - 1 && list.waiting[0].email === "xia@example.com", "the mail server is down: Xia keeps her turn");
up = true;
const zed = await join("zed");
list = await owner({ do: "list" });
ok(zed.waiting && post.at(-1).to === "xia@example.com" && list.people.length === LIMIT && list.waiting.map((v) => v.email).join() === "yan@example.com,zed@example.com", "it's back: Xia gets in at the next sign-up, before Zed");
n = post.length;
await Promise.all([owner({ do: "forget", email: "t3@example.com" }), owner({ do: "forget", email: "t4@example.com" })]);
list = await owner({ do: "list" });
ok(post.length === n + 2 && list.people.length === LIMIT && !list.waiting.length && new Set(post.slice(n).map((v) => v.to)).size === 2, "two leave at once: two get in, one email each");
await owner({ do: "forget", email: "t5@example.com" });
ok(post.length === n + 2 && (await join("kim")).link, "nobody waits: the next one to come by gets the place");
if (process.argv[2]) console.log(post[0].head);
if (process.argv[2]) for (const i of [0, LIMIT]) console.log(`\n${post[i].subject}\n\n${post[i].text}`);
await s.close(); smtp.close();
console.log(bad ? `${bad} FAILED` : "all ok");
process.exit(bad ? 1 : 0);
