// SPDX-License-Identifier: GPL-3.0-only
// The private mail page against pretend mail servers on this computer:  HOODIECROW=FOLDER node test/inbox.mjs [SHOTS]
// FOLDER: where `npm i hoodiecrow-imap@3.3.1 --ignore-scripts` ran (old, so not among the site's own packages)
import { readFileSync } from "node:fs";
import http from "node:http";
import { createRequire } from "node:module";
import net from "node:net";
import { join } from "node:path";
import { serve } from "./serve.mjs";

const need = createRequire(join(process.env.HOODIECROW, "x.js")), shots = process.argv[2];
const { chromium } = createRequire(import.meta.url)("playwright");
let bad = 0; const ok = (c, what) => { console.log((c ? "ok   " : "FAIL ") + what); if (!c) bad++; };

const raw = (h, t) => Object.entries(h).map(([k, v]) => `${k}: ${v}`).join("\r\n") + "\r\n\r\n" + t;
const imap = need("hoodiecrow-imap")({ plugins: ["ID", "UIDPLUS", "SPECIAL-USE", "LITERALPLUS", "IDLE", "ENABLE"], users: { "reborn@greencross.art": { password: "right" } }, storage: {
  INBOX: { messages: [
    { internaldate: "29-Dec-2026 10:00:00 +0000", raw: raw({ From: "Ann Tester <ann@example.com>", To: "reborn@greencross.art", Subject: "No sound", "Message-ID": "<1@example.com>", Date: "Tue, 29 Dec 2026 10:00:00 +0000" }, "Hello,\r\nit is silent.") },
    { raw: raw({ From: '"<img src=x onerror=boom()>" <bo@example.com>', "Reply-To": "bo-answers@example.com", To: "reborn@greencross.art", Subject: "<script>boom()</script>", "Message-ID": "<2@example.com>", Date: "Tue, 29 Dec 2026 11:00:00 +0000", "MIME-Version": "1.0", "Content-Type": "text/html; charset=utf-8" }, "<p>Great <b>beat</b></p><script>boom()</script><img src='https://tracker.example.com/x.png'>") },
  ] },
  "": { separator: "/", folders: { Sent: { "special-use": "\\Sent" }, Trash: {} } } } });
await new Promise((r) => imap.listen(0, r));
const post = []; let up = true;
const smtp = net.createServer((c) => { let buf = "", data = false, m = {}; c.on("error", () => {}); c.write("220 t\r\n"); c.on("data", (d) => { buf += d; for (;;) {
  if (data) { const e = buf.indexOf("\r\n.\r\n"); if (e < 0) return; post.push({ ...m, raw: buf.slice(0, e) }); buf = buf.slice(e + 5); data = false; c.write("250 ok\r\n"); continue; }
  const i = buf.indexOf("\r\n"); if (i < 0) return; const l = buf.slice(0, i); buf = buf.slice(i + 2);
  if (/^EHLO/.test(l)) c.write("250-t\r\n250 AUTH PLAIN\r\n"); else if (/^AUTH/.test(l)) c.write("235 ok\r\n"); else if (/^RCPT/.test(l)) { m.to = /<(.*)>/.exec(l)[1]; c.write(up ? "250 ok\r\n" : "550 no\r\n"); } else if (/^DATA/.test(l)) { data = true; c.write("354 go\r\n"); } else c.write("250 ok\r\n"); } }); });
await new Promise((r) => smtp.listen(0, r));
const extra = { MAIL_SERVER: `localhost:${smtp.address().port}`, IMAP_SERVER: `localhost:${imap.server.address().port}` };
const s = await serve(0, undefined, extra), PUB = new URL("../netlify/public/mail/", import.meta.url);
// the page and the function on one address, as at Netlify
const KIND = { html: "text/html", css: "text/css", js: "text/javascript", woff2: "font/woff2", svg: "image/svg+xml", png: "image/png" }, csp = /Content-Security-Policy: (.*)/.exec(readFileSync(new URL("../_headers", PUB), "utf8"))[1];
const web = http.createServer((q, r) => {
  if (q.url.startsWith("/api/")) { const p = http.request(s.url + q.url, { method: q.method, headers: q.headers }, (a) => { r.writeHead(a.statusCode, a.headers); a.pipe(r); }); q.pipe(p); return; }
  const f = q.url.replace(/^\/mail\//, "").split("?")[0] || "index.html";
  try { r.writeHead(200, { "content-type": KIND[f.split(".").pop()], "content-security-policy": csp }).end(readFileSync(new URL(f, PUB))); } catch { r.writeHead(404).end(); }
});
await new Promise((r) => web.listen(0, r));
const at = `http://localhost:${web.address().port}`;
const call = async (v, headers = {}) => { const r = await fetch(at + "/api/inbox", { method: "POST", headers, body: JSON.stringify(v) }); return { status: r.status, cookie: r.headers.get("set-cookie"), ...(await r.json()) }; };
const me = { authorization: `Bearer ${s.ownerKey}` };

for (const v of [{ do: "list" }, { do: "read", uid: 1 }, { do: "write", uid: 1, text: "x" }, { do: "link" }, { do: "close" }, {}]) {
  const no = [await call(v), await call(v, { origin: at }), await call(v, { origin: at, cookie: "__Host-reborn-mail=" + "a".repeat(43) }), await call(v, { authorization: "Bearer " + "x".repeat(40) })];
  ok(no.every((a) => a.status === 403 && Object.keys(a).sort().join() === "cookie,error,status"), `a stranger: ${v.do ?? "nothing asked"} is refused`);
}
ok((await call({ do: "list" }, me)).error === "password", "no password at Netlify: says so");
extra.MAIL_PASSWORD = "wrong";
ok((await call({ do: "list" }, me)).status === 502, "the mailbox refuses a wrong password");
extra.MAIL_PASSWORD = "right";
const mine = await call({ do: "list" }, me);
ok(mine.mail?.length === 2 && mine.mail[0].email === "bo@example.com" && !mine.mail[0].seen, "the owner's list, newest first");
const [bo, ann] = mine.mail ?? [];
ok(/it is silent/.test((await call({ do: "read", uid: ann.uid }, me)).text) && !(await call({ do: "list" }, me)).mail[1].seen, "the owner reads without marking it as read");
const { link } = await call({ do: "link" }, me), key = link.split("#")[1];

const b = await chromium.launch(), p = await b.newPage({ viewport: { width: 1200, height: 800 }, deviceScaleFactor: shots ? 2 : 1 }), out = [], errors = [];
const shot = (n) => shots && p.screenshot({ path: `${shots}/mail-${n}.png` });
await p.exposeFunction("boom", () => errors.push("a script from an email ran"));
p.on("pageerror", (e) => errors.push(e.message)); p.on("request", (r) => { if (!r.url().startsWith(at)) out.push(r.url()); });
await p.goto(`${at}/mail/`); await p.waitForFunction(() => /^Not signed in/.test(document.getElementById("says").textContent));
ok(!(await p.locator("main").isVisible()), "without a link the page shows nothing"); await shot("closed");
await p.goto("about:blank"); await p.goto(`${at}/mail/#${key}`); await p.locator("#list button").first().waitFor();
ok(!p.url().includes(key), "a link lets this device in, and leaves the address bar"); await shot("list");
ok((await call({ do: "enter", key }, { origin: at })).status === 403, "the same link a second time: no");
const ck = (await p.context().cookies())[0];
ok(ck.httpOnly && ck.secure && ck.sameSite === "Strict", "the sign-in is out of scripts' reach");
ok((await call({ do: "list" }, { cookie: `${ck.name}=${ck.value}`, origin: "https://evil.example" })).status === 403, "another website can't use it");
await p.locator("#list button").first().click(); await p.locator("#mail .text").waitFor(); await shot("mail");
ok(await p.textContent("#mail h2") === "<script>boom()</script>" && /Great beat/.test(await p.textContent(".text")) && !(await p.locator("#mail img, #mail script").count()), "an email's HTML is only ever text");
await p.fill("#text", "Thanks, Bo."); await p.click("#mail form button"); await p.waitForFunction(() => /^Sent to/.test(document.getElementById("says").textContent));
ok(post.length === 1 && post[0].to === "bo-answers@example.com" && /In-Reply-To: <2@example.com>/.test(post[0].raw) && /Subject: Re: <script>/.test(post[0].raw) && /Thanks, Bo\.[^]*> Great beat/.test(post[0].raw), "an answer goes to the Reply-To address, in its thread");
ok(/Answered/.test(await p.textContent("#list li:first-child")) && await p.locator("#list .new").count() === 1, "it's marked as answered; Ann's is still new");
await p.click('[data-box="sent"]'); await p.waitForFunction(() => /To bo-answers/.test(document.getElementById("list").textContent)); ok(true, "it's in Sent");
await p.click("#new"); await p.fill("#to", "cy@example.com"); await p.fill("#subject", "Hi"); await p.fill("#text", "A new one"); up = false; await shot("new");
await p.click("#mail form button"); await p.waitForFunction(() => /didn't answer/.test(document.getElementById("says").textContent));
ok(await p.inputValue("#text") === "A new one" && post.length === 1, "a refused email isn't lost"); up = true;
await p.click("#mail form button"); await p.waitForFunction(() => /^Sent to cy@/.test(document.getElementById("says").textContent)); ok(post.length === 2 && post[1].to === "cy@example.com", "a new email");
ok((await call({ do: "write", to: "x@example.com", subject: "a\r\nBcc: y@example.com", text: "t" }, me)).status === 400, "no extra headers through the subject");
await p.setViewportSize({ width: 390, height: 800 }); await p.click('[data-box="inbox"]'); await p.locator("#list button").nth(1).click(); await p.locator("#mail .text").waitFor(); await shot("phone");
ok(await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth) && await p.locator("#back").isVisible() && !(await p.locator("#list").isVisible()), "on a phone, one thing at a time");
await p.click("#device"); await p.waitForFunction(() => /#[\w-]{32}$/.test(document.getElementById("says").textContent)); ok(true, "a link for another device");
const app = await b.newContext({ viewport: { width: 390, height: 800 } }), h = await app.newPage(), given = (await p.textContent("#says")).split(": ").pop();
await h.goto(`${at}/mail/`); await h.locator("#door").waitFor(); shots && await h.screenshot({ path: `${shots}/mail-door.png` }); shots && await p.screenshot({ path: `${shots}/mail-pass.png` });
await h.fill("#paste", "nonsense"); await h.click("#door button"); await h.waitForFunction(() => /used already/.test(document.getElementById("says").textContent)); ok(true, "nonsense pasted: refused");
await h.fill("#paste", ` ${given}\n`); await h.click("#door button"); await h.locator("#list button").first().waitFor();
ok(!(await h.locator("#door").isVisible()), "the Home Screen app has its own sign-in, and takes a pasted link");
await h.reload(); await h.locator("#list button").first().waitFor(); await h.goto("about:blank"); await h.goto(`${at}/mail/#${given.split("#")[1]}`); await h.locator("#list button").first().waitFor(); ok(true, "it stays signed in, also with the used link");
for (const i of await h.locator('link[rel*="icon"]').all()) ok((await h.request.get(`${at}/mail/${await i.getAttribute("href")}`)).ok(), `the icon ${await i.getAttribute("href")}`);
await app.close();
await p.click("#leave"); await p.waitForFunction(() => /^Not signed in/.test(document.getElementById("says").textContent)); ok((await call({ do: "list" }, { cookie: `${ck.name}=${ck.value}`, origin: at })).status === 403, "signed out: the old sign-in is dead");
ok(!errors.length && !out.length, `no errors, and nothing asked of anyone else ${errors} ${out}`);
await b.close(); web.close(); web.closeAllConnections(); smtp.close(); await s.close(); console.log(bad ? `${bad} FAILED` : "all ok"); process.exit(bad ? 1 : 0);
