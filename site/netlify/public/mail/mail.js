// SPDX-License-Identifier: GPL-3.0-only
// The project's mailbox. Everything an email says is set as text, never as HTML.
const $ = (id) => document.getElementById(id), says = (t = "") => { $("says").textContent = t; $("pass").hidden = true; };
const el = (tag, text, cls) => { const e = document.createElement(tag); if (text !== undefined) e.textContent = text; if (cls) e.className = cls; return e; };
const when = (at) => { const d = new Date(at); return d.toLocaleString([], new Date().toDateString() === d.toDateString() ? { timeStyle: "short" } : { dateStyle: "medium" }); };
let box = "inbox", turn = 0, typed = false;

const WRONG = { device: "Not signed in here. Paste a sign-in link: press Add a device where you're signed in, or ask Claude for one.", password: "The mailbox refused the saved password.", gone: "That email isn't there any more.", mailbox: "The mailbox didn't answer. Try again in a minute.", text: "Something is missing. Check the address, the subject and the text." };
async function ask(v) {
  const r = await fetch("/api/inbox", { method: "POST", body: JSON.stringify(v) }), a = await r.json().catch(() => ({}));
  if (!r.ok) throw Object.assign(new Error(r.status === 429 ? "Too many requests. Wait a minute and try again." : WRONG[a.error] ?? "That didn't work. Try again."), { what: a.error });
  return a;
}
const lose = () => !typed || confirm("Throw away what you wrote?");
const clear = () => { typed = false; $("mail").replaceChildren(); $("main").classList.remove("one"); };
function show(...parts) {
  const back = el("button", "Back to the list"); back.id = "back"; back.onclick = () => { if (lose()) clear(); };
  $("mail").replaceChildren(back, ...parts); $("main").classList.add("one"); $("mail").focus();
}

async function load() {
  const mine = ++turn;
  says("Opening the mailbox");
  try {
    const { mail } = await ask({ do: "list", box });
    if (mine !== turn) return;
    $("nav").hidden = $("main").hidden = false; $("door").hidden = true;
    $("list").replaceChildren(...mail.map((m) => {
      const li = el("li"), b = el("button"); b.className = m.seen || box === "sent" ? "" : "new";
      b.append(el("span", (box === "sent" ? "To " : "") + (m.name || m.email || "Unknown"), "from"), el("span", when(m.at)), el("span", (m.answered ? "Answered: " : "") + (m.subject || "No subject"), "what"));
      b.onclick = () => open(m, b); li.append(b); return li;
    }));
    says(mail.length ? "" : box === "sent" ? "Nothing sent from here yet." : "No emails.");
  } catch (e) { if (mine === turn) { says(e.message); if (e.what === "device") { $("nav").hidden = $("main").hidden = true; $("door").hidden = false; } else $("nav").hidden = false; } }
}

async function open(m, b) {
  if (!lose()) return;
  const mine = ++turn; typed = false;
  for (const o of $("list").querySelectorAll("button")) o.removeAttribute("aria-current");
  b.setAttribute("aria-current", "true"); says("Opening the email");
  try {
    const v = await ask({ do: "read", box, uid: m.uid });
    if (mine !== turn) return;
    b.className = ""; says();
    const name = (l) => l.map((a) => (a.name ? `${a.name} <${a.email}>` : a.email)).join(", ") || "Unknown";
    const parts = [el("h2", v.subject || "No subject"), el("div", `From ${name(v.from)}`), el("div", `To ${name(v.to)}`), el("div", new Date(v.at).toLocaleString([], { dateStyle: "full", timeStyle: "short" })), el("div", v.text || "This email has no text.", "text")];
    if (v.files.length) parts.push(el("p", `Attached, not shown here: ${v.files.map((f) => f.name).join(", ")}`));
    if (box !== "sent") parts.push(form({ uid: v.uid }, (v.replyTo[0] ?? v.from[0])?.email ?? ""));
    show(...parts);
  } catch (e) { if (mine === turn) says(e.message); }
}

function form(v, to) {
  const f = el("form"), field = (id, label, tag, type) => { const l = el("label", label), i = el(tag); l.htmlFor = i.id = id; if (type) i.type = type; i.required = true; i.oninput = () => { typed = true; }; f.append(l, i); return i; };
  const t = v.uid ? null : field("to", "To", "input", "email"), s = v.uid ? null : field("subject", "Subject", "input", "text");
  const x = field("text", v.uid ? `Your answer to ${to}` : "Text", "textarea"), b = el("button", v.uid ? "Send the answer" : "Send the email", "go");
  f.append(b);
  f.onsubmit = async (e) => {
    e.preventDefault(); b.disabled = true; says("Sending");
    try {
      const r = await ask({ do: "write", ...v, text: x.value, ...(t && { to: t.value, subject: s.value }) });
      clear(); await load(); says(`Sent to ${r.to}.`);
    } catch (e) { says(e instanceof TypeError ? "The connection broke while sending. Look in Sent before you send it again." : e.message); b.disabled = false; }
  };
  return f;
}

for (const b of document.querySelectorAll("[data-box]")) b.onclick = () => {
  if (!lose()) return;
  box = b.dataset.box; clear();
  for (const o of document.querySelectorAll("[data-box]")) o.setAttribute("aria-pressed", o === b);
  $("list").replaceChildren(); load();
};
$("again").onclick = load;
$("new").onclick = () => { if (lose()) { typed = false; turn++; says(); show(el("h2", "New email"), form({}, "")); $("to").focus(); } };
$("device").onclick = async () => {
  try { const { link } = await ask({ do: "link" }); says(`Open this on the other device, or paste it into the Home Screen app. It works once, within a week: ${link}`); $("pass").hidden = false; $("copy").textContent = "Copy the link"; $("copy").onclick = async () => { try { await navigator.clipboard.writeText(link); $("copy").textContent = "Copied"; } catch { $("copy").textContent = "Select the link and copy it"; } }; } catch (e) { says(e.message); }
};
$("leave").onclick = async () => { try { await ask({ do: "leave" }); location.reload(); } catch (e) { says(e.message); } };

const USED = "That link was used already, or it's too old. Get a new one: press Add a device where you're signed in, or ask Claude.";
async function enter(key) {
  try { await ask({ do: "enter", key }); return true; } catch (e) { $("door").hidden = false; says(e.what === "link" ? USED : e.message); }
}
// a Home Screen app on an iPhone has its own sign-in, apart from Safari's, and links don't open in it: so it takes a pasted one
$("door").onsubmit = async (e) => { e.preventDefault(); if (await enter(/[\w-]{32}$/.exec($("paste").value.trim())?.[0] ?? "")) { $("paste").value = ""; load(); } };
const key = location.hash.slice(1);
if (key) history.replaceState(null, "", location.pathname);
// a used link still opens the page on a device that's signed in
if (!key || await enter(key) || await ask({ do: "list", box }).then(() => true, () => false)) load();
