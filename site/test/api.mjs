// SPDX-License-Identifier: GPL-3.0-only
// The sign-up and the install links, end to end:  node test/api.mjs   (after private.py)
import { createHash } from "node:crypto";
import { LIMIT } from "../netlify/lib/beta.mjs";
import { opened, release, serve } from "./serve.mjs";

let bad = 0;
const ok = (c, what) => { console.log((c ? "ok   " : "FAIL ") + what); if (!c) bad++; };
const s = await serve();
const post = async (path, v, headers = {}) => {
  const r = await fetch(s.url + path, { method: "POST", headers, body: typeof v === "string" ? v : JSON.stringify(v) });
  return { status: r.status, r, json: (r.headers.get("content-type") ?? "").includes("json") ? await r.json() : null };
};
const owner = (v, key = s.ownerKey) => post("/api/owner", v, { authorization: `Bearer ${key}` });
const get = (key, file = "firmware") => post("/api/key", { key, file, release: release().sha256 });

const first = await post("/api/signup", { email: " Ann@Example.com ", os: "mac" }), again = await post("/api/signup", { email: "ann@example.com", os: "linux" });
const own = [first, again].map((v) => v.json.link?.split("#")[1]);
ok(first.status === 200 && /^\/install\/#[\w-]{32}$/.test(first.json.link), "signs up, and gets a link");
ok(again.status === 200 && Object.keys(again.json).join() === Object.keys(first.json).join() && own[0] !== own[1], "again: the same answer, with another link");
ok((await get(own[0])).status === 200 && (await get(own[1])).status === 200, "both links open the firmware");
for (const [v, what] of [[{ email: "nope", os: "mac" }, "no address"], [{ email: "a@b.co", os: "amiga" }, "another system"], ["{", "broken JSON"],
  [{ email: "a".repeat(3000) + "@b.co", os: "mac" }, "too long"], [{ email: "a@b.co\nBcc: x@y.z", os: "mac" }, "a line break"], ["null", "null"]])
  ok((await post("/api/signup", v)).status === 400, `refused: ${what}`);
ok((await post("/api/signup", { email: "robot@example.com", os: "mac", company: "x" })).status === 200, "a robot is told yes");
let list = (await owner({ do: "list" })).json.people;
ok(list.length === 1 && list[0].email === "ann@example.com" && list[0].os === "mac", "and only Ann is on the list, once");
ok((await owner({ do: "list" }, "wrong")).status === 403 && (await post("/api/owner", { do: "list" })).status === 403, "the list needs the owner's key");
ok((await owner({ do: "invite", email: "bob@example.com" })).status === 404, "no link for someone who didn't sign up");

ok((await get(undefined)).status === 403 && (await get("x".repeat(32))).status === 403 && (await get("../people")).status === 403, "no firmware without a link");
const link = (await owner({ do: "invite", email: "ann@example.com" })).json.link, key = link.split("#")[1];
ok((await get(own[0])).status === 403 && (await get(own[1])).status === 403, "the owner's new link replaces the ones they had");
ok(link.startsWith(s.url + "/install/#") && key.length === 32, "a link for Ann");
const f = await get(key), raw = opened("firmware", f.json.open);
ok(raw.length > 500000 && createHash("sha256").update(raw).digest("hex") === release().sha256, `it opens the firmware, ${raw.length} bytes, as the package has it`);
for (const n of ["source", "manual", "backup"]) ok(opened(n, (await get(key, n)).json.open).length > 1000, `and the ${n}`);
let shut = false; try { opened("source", f.json.open); } catch { shut = true; } ok(shut, "one file's key opens no other");
ok((await post("/api/key", { key, file: "firmware", release: "0".repeat(64) })).json.open !== f.json.open && (await post("/api/key", { key, file: "firmware", release: "x" })).status === 404, "and another release has another key");
ok((await get(key, "__proto__")).status === 404 && (await get(key, "x")).status === 404, "nothing else");
list = (await owner({ do: "list" })).json.people;
ok(list[0].invitedAt && !JSON.stringify(list).includes(key), "the list shows who has a link, not the link");
const key2 = (await owner({ do: "invite", email: "ann@example.com" })).json.link.split("#")[1];
ok((await get(key)).status === 403 && (await get(key2)).status === 200, "a new link replaces the old one");
ok((await owner({ do: "revoke", email: "ann@example.com" })).status === 200 && (await get(key2)).status === 403, "taken back");
await owner({ do: "invite", email: "ann@example.com" });
await owner({ do: "forget", email: "ann@example.com" });
ok((await owner({ do: "list" })).json.people.length === 0, "forgotten");
const bob = (await post("/api/signup", { email: "bob@example.com", os: "linux" })).json.link.split("#")[1];
ok((await post("/api/forget", { key: "x".repeat(32) })).status === 403 && (await post("/api/forget", {})).status === 403, "nobody is forgotten without a link");
ok((await post("/api/forget", { key: bob })).status === 200 && (await owner({ do: "list" })).json.people.length === 0 && (await get(bob)).status === 403, "Bob deletes his own email");
const say = (v) => post("/api/feedback", v), dan = (await post("/api/signup", { email: "dan@example.com", os: "mac" })).json.link.split("#")[1];
ok((await say({ about: "idea", text: "x" })).status === 403 && (await say({ key: "x".repeat(32), about: "idea", text: "x" })).status === 403, "no feedback without a link");
ok((await say({ key: dan, about: "idea", text: " " })).status === 400 && (await say({ key: dan, about: "spam", text: "x" })).status === 400 && (await say({ key: dan, about: "idea", text: "x".repeat(4001) })).status === 400, "nor empty, odd or endless");
for (let i = 0; i < 30; i++) await say({ key: dan, about: "idea", text: "é".repeat(3000) + i });
ok((await say({ key: dan, about: "idea", text: "x" })).status === 429, "thirty a day are enough");
let said = (await owner({ do: "feedback" })).json.feedback;
ok(said.length === 30 && said[0].email === "dan@example.com" && (await post("/api/owner", { do: "feedback" })).status === 403, "the owner reads them, nobody else");
await owner({ do: "drop", id: said[0].id }); await post("/api/forget", { key: dan });
said = (await owner({ do: "feedback" })).json.feedback;
ok(said.length === 29 && said.every((x) => !x.email && x.id.startsWith("nobody/")), "one dropped; Dan gone, the rest has no name");
const from = f.r.headers;
ok(from.get("access-control-allow-origin") === "https://reborn.greencross.art" &&
  first.r.headers.get("access-control-allow-origin") === "https://reborn.greencross.art", "the pages on reborn.greencross.art may read the answers, nobody else's");

// the first 100 get in, the rest wait
const places = async () => (await fetch(s.url + "/api/places")).json(), join = (n) => post("/api/signup", { email: `t${n}@example.com`, os: "mac" });
const all = async () => (await owner({ do: "list" })).json;
ok((await places()).open === true && Object.keys(await places()).join() === "open", "there are places, and how many is not told");
const told = [];
for (let n = 1; n <= 97; n++) { if (!(await join(n)).json.link) ok(false, `tester ${n} gets a link`); if (n === 49 || n === 50 || n === 97) told.push((await places()).left); }
ok(told[0] === undefined && told[1] === 50 && told[2] === 3, "from the 50th on it's told how many are left");
const same = await Promise.all([join(98), join(98), join(98)]);
ok(same.every((v) => v.json.link) && (await all()).people.length === 98, "one address three times at once is one tester");
const rush = await Promise.all(Array.from({ length: 12 }, (_, i) => join(99 + i)));
const inside = rush.filter((v) => v.json.link).length;
ok(inside === 2 && rush.filter((v) => v.json.waiting).length === 10, `twelve at once for the last two places: ${inside} get in, ten wait`);
let now = await all();
ok(now.people.length === LIMIT && new Set(now.people.map((v) => v.place)).size === LIMIT && now.waiting.length === 10 && (await places()).open === false, "100 testers, ten waiting, and it's full");
const wait1 = await join(200), w1 = wait1.json.waiting;
ok(!wait1.json.link && (await get(w1)).status === 403 && (await post("/api/feedback", { key: w1, about: "idea", text: "x" })).status === 403, "the waiting list's key opens nothing");
const back = await join(5);
ok((await get(back.json.link.split("#")[1])).status === 200 && (await all()).people.length === LIMIT, "a tester who lost the link still gets a new one");
ok((await post("/api/forget", { key: w1 })).status === 200 && (await all()).waiting.length === 10 && (await post("/api/forget", { key: w1 })).status === 403, "someone takes themselves off the waiting list, once");
await post("/api/forget", { key: back.json.link.split("#")[1] });
ok((await join(300)).json.waiting && (await places()).open === false, "a place given back isn't for whoever comes by while others wait");
const next = (await all()).waiting[0].email, letin = await owner({ do: "invite", email: next });
ok(letin.status === 200 && (await get(letin.json.link.split("#")[1])).status === 200, "the owner lets the next one in");
const over = await owner({ do: "invite", email: (await all()).waiting[0].email });
now = await all();
ok(over.status === 200 && now.people.length === LIMIT + 1, "and one more than 100, by hand");
for (const { email } of now.waiting) await owner({ do: "forget", email });
ok((await all()).waiting.length === 0 && (await places()).open === false && (await join(400)).json.waiting, "nobody waits, and it's still full");
await owner({ do: "forget", email: "t400@example.com" }); await owner({ do: "revoke", email: "t7@example.com" });
ok((await places()).open === false, "a link taken back keeps the place");
await owner({ do: "forget", email: "t7@example.com" });
ok((await places()).open === true && (await join(500)).json.link && (await join(501)).json.waiting, "a tester forgotten frees one place, for one person");
await s.close();
console.log(bad ? `${bad} FAILED` : "all ok");
process.exit(bad ? 1 : 0);
