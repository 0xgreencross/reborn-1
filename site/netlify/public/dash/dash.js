// SPDX-License-Identifier: GPL-3.0-only
// The numbers at a glance. What people wrote is set as text, never as HTML. It reads once when opened, when it comes back to the front, and on Refresh.
const $ = (id) => document.getElementById(id), says = (t = "") => { $("says").textContent = t; };
const el = (tag, cls, ...in_) => { const e = document.createElement(tag); if (cls) e.className = cls; e.append(...in_.filter((x) => x !== null && x !== undefined)); return e; };
const num = (n) => (typeof n === "number" ? n.toLocaleString("en") : "–"), many = (n, one, more = one + "s") => `${num(n)} ${n === 1 ? one : more}`;
const DAY = 864e5, day = (t) => new Date(t).toDateString(), clock = (t) => new Date(t).toLocaleTimeString([], { timeStyle: "short" });
const date = (t) => new Date(t).toLocaleDateString("en", { month: "short", day: "numeric" });
const when = (t) => (day(t) === day(Date.now()) ? clock(t) : day(t) === day(Date.now() - DAY) ? `Yesterday ${clock(t)}` : day(t) === day(Date.now() + DAY) ? `Tomorrow ${clock(t)}` : `${date(t)}, ${clock(t)}`);
function ago(t) { const m = Math.max(0, Math.round((Date.now() - Date.parse(t)) / 6e4)); return m < 1 ? "just now" : m < 60 ? `${m} min ago` : m < 2880 ? `${Math.round(m / 60)} h ago` : `${Math.round(m / 1440)} days ago`; }
const link = (url, text) => { if (!/^https:\/\//.test(url ?? "")) return document.createTextNode(text); const a = el("a", "", text); a.href = url; a.target = "_blank"; a.rel = "noopener"; return a; };
const BATCH = "https://api.github.com/repos/0xgreencross/reborn-1/", OS = { mac: "Mac", windows: "Windows", linux: "Linux" }, ABOUT = { broken: "Problem", idea: "Idea", other: "Other" };

async function ask(path, v) {
  const r = await fetch(path, { method: "POST", body: JSON.stringify(v) }), a = await r.json().catch(() => ({}));
  if (!r.ok) throw Object.assign(new Error(r.status === 429 ? "Too many requests. Wait a minute and press Refresh." : "The numbers didn't come. Press Refresh."), { what: a.error });
  return a;
}
// GitHub answers anyone, 60 times an hour; its last answer is kept for when it doesn't
async function github(what) {
  try {
    const r = await fetch(BATCH + what); if (!r.ok) throw 0;
    const v = await r.json(); try { localStorage.setItem("dash " + what, JSON.stringify(v)); } catch { /* not kept */ }
    return v;
  } catch { try { return JSON.parse(localStorage.getItem("dash " + what)); } catch { return null; } }
}

let span = "hours", ups = [];
function chart() {
  const now = new Date(), n = span === "hours" ? 24 : 14, bins = [];
  for (let i = n - 1; i >= 0; i--) {
    const a = span === "hours" ? new Date(now.getFullYear(), now.getMonth(), now.getDate(), now.getHours() - i) : new Date(now.getFullYear(), now.getMonth(), now.getDate() - i);
    const b = span === "hours" ? new Date(a.getTime() + 36e5) : new Date(a.getFullYear(), a.getMonth(), a.getDate() + 1);
    bins.push({ a, n: ups.filter((u) => Date.parse(u.at) >= a && Date.parse(u.at) < b).length });
  }
  const top = Math.max(1, ...bins.map((b) => b.n)), all = bins.reduce((s, b) => s + b.n, 0), name = (b) => (span === "hours" ? clock(b.a) : date(b.a));
  $("c-says").textContent = `${num(all)} in the last ${span === "hours" ? "24 hours" : "14 days"}`;
  $("bars").setAttribute("aria-label", `Sign-ups per ${span === "hours" ? "hour" : "day"}: ${bins.filter((b) => b.n).map((b) => `${name(b)} ${b.n}`).join(", ") || "none"}`);
  $("bars").replaceChildren(...bins.map((b) => { const i = el("i"), d = el("div", "", b.n ? el("span", "", String(b.n)) : null, i); i.style.height = `${(b.n / top) * 82}%`; d.title = `${name(b)}: ${many(b.n, "sign-up")}`; return d; }));
  const every = span === "hours" ? 6 : innerWidth < 760 ? 4 : 2;
  $("ticks").replaceChildren(...bins.map((b, i) => el("span", "", i % every ? "" : span === "hours" ? clock(b.a) : date(b.a))));
}
const meter = (at, rows) => { const top = Math.max(1, ...rows.map((r) => r[1])); $(at).replaceChildren(...rows.map(([name, n]) => { const i = el("i"); i.style.width = `${(n / top) * 100}%`; return el("li", "", el("span", "", name), el("b", "", num(n)), i); })); };

function draw(v, releases, issues) {
  const t = v.told, read = t.read ?? {}, look = [], since = (h) => (x) => Date.now() - Date.parse(x.at) < h * 36e5;
  ups = v.signups; chart();
  const today = ups.filter((u) => day(u.at) === day(Date.now())).length;
  $("n-sign").textContent = num(ups.length); $("d-sign").textContent = `${num(today)} today`;
  $("latest").replaceChildren(...v.latest.map((p) => { const a = el("span", "", p.email); a.title = p.email; return el("li", "", a, el("time", "", when(p.at))); }));

  const all = (Array.isArray(releases) ? releases : []).filter((r) => !r.draft), rel = all[0], got = (r) => (r.assets ?? []).filter((a) => /\.(zip|fwsc)$/.test(a.name)).reduce((s, a) => s + a.download_count, 0);
  $("n-pub").textContent = rel ? rel.tag_name.replace("-", " ").toUpperCase() : "–";
  $("d-pub").replaceChildren(...(rel ? [`Out ${date(rel.published_at)}, `, link(rel.html_url, "release")] : ["GitHub didn't answer"]));
  $("n-next").textContent = t.next?.version ?? "–";
  $("c-next").textContent = t.next ? `${many((t.next.items ?? []).filter((i) => i.status === "In the batch" || i.status === "Fixed").length, "change")} in so far` : "";
  $("l-next").replaceChildren(...(t.next?.items ?? []).map((i) => el("li", "", el("div", "top", el("span", "", i.what), el("span", "pill", i.status)))));
  $("d-next").replaceChildren(...(t.next ? [link(t.next.url, "The whole list"), `, read ${ago(read.next)}`] : ["Not read yet"]));

  const known = t.releases ?? {}, links = Object.entries(v.links).filter(([r]) => known[r]);
  $("s-links").textContent = t.since?.links ? ` since ${date(t.since.links)}` : "";
  $("n-links").textContent = num(links.reduce((s, [, n]) => s + n, 0)); $("n-git").textContent = rel ? num(all.reduce((s, r) => s + got(r), 0)) : "–";
  $("d-down").textContent = `How downloads are counted. ${links.map(([r, n]) => `${known[r]}: ${many(n, "link")}. `).join("")}An opened install link has loaded the firmware, ready to install.${t.since?.links ? ` Counted since ${when(t.since.links)}, so earlier ones are missing.` : ""} GitHub counts every download of the .zip and the .fwsc, ours too. Finished installs can't be measured. Our own test sign-ups are left out.`;

  const issue = (Array.isArray(issues) ? issues : []).filter((i) => !i.pull_request);
  $("n-said").textContent = num(v.feedback.length);
  $("c-said").textContent = v.feedback.length ? `Latest ${when(v.feedback[0].at)}` : "Nothing yet";
  $("l-said").replaceChildren(...v.feedback.slice(0, 4).map((f) => el("li", "", el("div", "top", el("span", `pill ${f.about === "broken" ? "broken" : ""}`, ABOUT[f.about] ?? "Other"), el("time", "", when(f.at))), el("p", "text", f.text.length > 400 ? f.text.slice(0, 400) + " …" : f.text), el("p", "sub", `${f.email ?? "Email deleted"}${f.version ? `, ${f.version}` : ""}`))));
  $("d-said").replaceChildren(...(v.feedback.length ? [] : ["Nothing written yet. "]), ...(issues ? [link("https://github.com/0xgreencross/reborn-1/issues", many(issue.length, "open report")), " on GitHub"] : ["GitHub didn't answer"]));
  const fresh = v.feedback.filter(since(24)); if (fresh.length) look.push(`${many(fresh.length, "new feedback message", "new feedback messages")} in the last 24 hours`);
  if (issue.length) look.push(`${many(issue.length, "open report")} on GitHub`);

  const vs = t.visits ?? [], sum = (k) => vs.reduce((s, d) => s + (d[k] ?? 0), 0), loads = sum("instagram") + sum("x") + sum("other");
  $("n-visits").textContent = vs.length ? num(loads) : "–";
  meter("l-visits", vs.length ? [["Instagram", sum("instagram")], ["X", sum("x")], ["Elsewhere or unknown", sum("other")]] : []);
  $("d-visits").textContent = vs.length ? `Front page openings since ${date(vs[0].day + "T12:00")}. One person can count several times. Read ${ago(read.visits)}.` : "Not read yet";

  const posts = t.posts ?? [], back = (t.readings ?? []).at(-2), up = (a, b) => (typeof b === "number" && a > b ? ` (+${num(a - b)})` : "");
  $("nets").replaceChildren(...[["Instagram", "instagram"], ["X", "x"]].map(([name, k]) => { const its = posts.filter((p) => p.net === name); return el("div", "", el("p", "big", num(its.reduce((s, p) => s + (p.views ?? 0), 0))), el("p", "", `views on ${name}`), el("p", "sub", `${many(its.length, "post")}, ${many(t.accounts?.[k], "follower")}${up(t.accounts?.[k], back?.accounts?.[k])}`)); }));
  $("l-posts").replaceChildren(...posts.slice(0, 8).map((p) => el("li", "", el("div", "top", el("span", "", link(p.url, p.title), ` on ${p.net}`), el("time", "", when(p.at))),
    el("div", "stats", ...[["views", "view"], ["likes", "like"], ["comments", "comment"], ["shares", "share"], ["saves", "save"], ["follows", "new follower"], ["clicks", "link click"]].filter(([k]) => typeof p[k] === "number")
      .map(([k, w]) => el("span", "", el("b", "", num(p[k])), ` ${w}${p[k] === 1 ? "" : "s"}${k === "views" ? up(p.views, back?.views?.[p.url]) : ""}`))))));
  $("d-posts").textContent = read.posts ? `Read ${ago(read.posts)}, from your own accounts.${back ? " + is since the reading before." : ""}` : "Not read yet";
  const plan = (t.plan ?? []).filter((p) => Date.parse(p.at) > Date.now()).sort((a, b) => a.at.localeCompare(b.at));
  $("l-plan").replaceChildren(...plan.slice(0, 5).map((p) => el("li", "", el("div", "top", el("span", "", p.title), el("time", "", when(p.at))), el("p", "sub", p.net))), el("li", "sub", plan.length > 5 ? `${plan.length - 5} more until ${date(plan.at(-1).at)}` : plan.length ? "" : "Nothing scheduled"));

  meter("l-os", Object.entries(OS).map(([k, name]) => [name, ups.filter((u) => u.os === k).length]));
  $("d-who").textContent = `${v.unsubscribed ? `${many(v.unsubscribed, "person has", "people have")} unsubscribed from the news.` : "Nobody has unsubscribed."}${t.credits ? ` Netlify credits left: about ${num(t.credits.left)} of ${num(t.credits.of)}, read ${ago(read.credits)}.` : ""}`;
  if (t.credits && t.credits.left < 100) look.push(`Only about ${num(t.credits.left)} Netlify credits left`);
  if (read.posts && Date.now() - Date.parse(read.posts) > 1.5 * DAY) look.push(`The Instagram and X numbers are from ${ago(read.posts)}`);
  $("look").replaceChildren(...look.map((x) => el("li", "", x)));
}

let last = 0, busy = false;
async function load() {
  if (busy) return;
  busy = $("again").disabled = true; says("Reading the numbers");
  ask("/api/inbox", { do: "list", box: "inbox" }).then(({ mail }) => { const n = mail.filter((m) => !m.seen).length; $("unread").hidden = !n; $("unread").textContent = n; $("unread").setAttribute("aria-label", `${n} unread`); }, () => { $("unread").hidden = true; });
  try {
    const [v, releases, issues] = await Promise.all([ask("/api/dash", { do: "read" }), github("releases?per_page=100"), github("issues?state=open&per_page=100")]);
    $("door").hidden = true; $("main").hidden = false; draw(v, releases, issues); last = Date.now(); says(clock(last));
  } catch (e) {
    if (e.what === "device") { $("main").hidden = true; $("door").hidden = false; says("Not signed in here. Open the mail page where you're signed in, press Add a device, and paste the link."); }
    else says(e.what || e.message.startsWith("T") ? e.message : `Something went wrong: ${e.message}`);
  }
  busy = $("again").disabled = false;
}
$("again").onclick = load;
for (const b of document.querySelectorAll("[data-span]")) b.onclick = () => { span = b.dataset.span; for (const o of document.querySelectorAll("[data-span]")) o.setAttribute("aria-pressed", o === b); chart(); };
addEventListener("resize", () => { if (last) chart(); });
// back on the phone's screen after a while: fresh numbers
document.addEventListener("visibilitychange", () => { if (!document.hidden && last && Date.now() - last > 3e5) load(); });
async function enter(key) {
  try { await ask("/api/inbox", { do: "enter", key }); return true; } catch (e) { $("door").hidden = false; says(e.what === "link" ? "That link was used already, or it's too old. Get a new one from the mail page, or ask Claude." : e.message); }
}
$("door").onsubmit = async (e) => { e.preventDefault(); if (await enter(/[\w-]{32}$/.exec($("paste").value.trim())?.[0] ?? "")) { $("paste").value = ""; load(); } };
const key = location.hash.slice(1);
if (key) history.replaceState(null, "", location.pathname);
if (key) await enter(key);
load();
