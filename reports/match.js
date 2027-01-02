// SPDX-License-Identifier: GPL-3.0-only
// Finds the reports someone's words are about. The reports page searches with it, and the feedback form asks it while they type.
// People don't use our words, so each report has some of theirs (`words`), words that mean the same count as one (SAME), and a slip of the finger still counts.
const SAME = [
  "install flash flashing update upload", "find detect recognise recognize see connect", "sound audio", "silent silence mute quiet inaudible",
  "crash freeze frozen hang reboot restart", "stuck hanging endless", "crackle click tick pop glitch noise hiss", "dropout stutter choppy chop gap cut",
  "screen display", "slow lag sluggish", "phone mobile smartphone", "skin theme", "forget lose lost reset", "record recording", "chromebook chromeos",
  "save saving", "colour color", "computer pc laptop", "303 bass acid", "repeat loop", "website page site", "uneven jitter drift", "drum 909 808",
].map((g) => g.split(" "));
const STOP = new Set("a an and any are as at be been but by can cant cannot could did do does doesnt dont for from get goes got had has have i if in into is isnt it its just like me my no not of off on or our out so some than that the then there they this to too up use was we when while with without work works would you your fm fm1 fm-1 1 reborn reborn1 beta please hi hello also after before very really one two first all still try tried every time something thing other want happens issue problem bug broken help".split(" "));

// "drop out", "no sound" and "can't find" in one piece each
const plain = (s) => s.toLowerCase().normalize("NFKD").replace(/[\u0300-\u036f'’]/g, "").replace(/\bdrop(s|ped|ping)?[ -]?outs?\b/g, "dropout").replace(/\bchrome ?os\b/g, "chromeos").replace(/\bno (sound|audio)\b/g, "silent sound").replace(/\b(black|blank) screen\b/g, "blank screen");
const stem = (w) => (/^\d|ss$/.test(w) || w.length < 4 ? w : w.replace(/(?:ies)$/, "y").replace(/([^aeiou])\1(?:ing|ed)$/, "$1").replace(/(...)(?:ing|ed|es|s|e)$/, "$1"));
const GROUP = new Map(SAME.flatMap((g, i) => g.map((w) => [stem(w), `=${i}`])));
export const tokens = (s) => [...new Set((plain(s).match(/[\p{L}\d]+(?:-\d+)?/gu) ?? []).filter((w) => !STOP.has(w)).map(stem).filter((w) => w.length > 1))];

// one letter wrong, missing, extra, or two the wrong way round
function near(a, b) {
  if (Math.min(a.length, b.length) < 4 || Math.max(a.length, b.length) < 5 || Math.abs(a.length - b.length) > 1 || a[0] !== b[0]) return false;
  let i = 0; while (i < a.length && a[i] === b[i]) i++;
  const x = a.slice(i), y = b.slice(i);
  return x.slice(1) === y.slice(1) || x === y.slice(1) || x.slice(1) === y || (x[0] === y[1] && x[1] === y[0] && x.slice(2) === y.slice(2));
}

export function index(reports) {
  const docs = reports.map((r) => {
    const at = new Map();
    for (const [s, n] of [[r.text, 1], [`${r.until ?? ""} ${r.ask ?? ""} ${r.in ?? ""} ${r.fixed ?? ""}`, .5], [r.words, 2], [r.title, 3]])
      for (const w of tokens(s)) { at.set(w, Math.max(n, at.get(w) ?? 0)); const g = GROUP.get(w); if (g) at.set(g, Math.max(n * .8, at.get(g) ?? 0)); }
    return { r, at };
  });
  const seen = new Map();
  for (const { at } of docs) for (const w of at.keys()) seen.set(w, (seen.get(w) ?? 0) + 1);
  return { docs, knows: (w) => seen.has(w), rare: (w) => Math.log(1 + docs.length / (seen.get(w) ?? docs.length)) };
}

function score({ at }, words, { rare, knows }, typing) {
  let sum = 0, hits = 0;
  words.forEach((w, i) => {
    let best = at.has(w) ? at.get(w) * rare(w) : 0;
    const g = GROUP.get(w);
    if (g && at.has(g)) best = Math.max(best, at.get(g) * rare(g));
    if (!best) for (const [d, n] of at) if ((typing && i === words.length - 1 && w.length > 1 && d.startsWith(w)) || (!knows(w) && near(w, d))) best = Math.max(best, n * rare(d) * .7);
    if (best) { hits++; sum += best; }
  });
  return { sum, hits };
}

// the search field: every word has to be in there somewhere. If no report has them all, those with the most
export function search(ix, q) {
  const words = tokens(q);
  if (!words.length) return q.trim() && !/[\p{L}\d]/u.test(q) ? [] : ix.docs.map((d) => d.r);
  const all = ix.docs.map((d) => ({ r: d.r, ...score(d, words, ix, true) })).filter((x) => x.hits);
  const most = Math.max(0, ...all.map((x) => x.hits));
  return most < words.length / 2 ? [] : all.filter((x) => x.hits === most).sort((a, b) => b.sum - a.sum).map((x) => x.r);
}

// the feedback form: only what is really close, three at most. These words are in every second message, and say nothing about the fault
const COMMON = new Set(tokens("turn press hold held play playing project button key knob step note part pattern start stop add set change page firmware"));
export function alike(ix, text) {
  const words = tokens(text).filter((w) => !COMMON.has(w));
  if (words.length < 2) return [];
  const all = ix.docs.map((d) => ({ r: d.r, ...score(d, words, ix, false) })).filter((x) => x.hits > 1 && x.sum >= 7).sort((a, b) => b.sum - a.sum);
  return all.filter((x) => x.sum >= all[0].sum * .6).slice(0, 3).map((x) => x.r);
}

// BETA 17.1 is newer than Beta 17. null: not a beta's name
export const beta = (s) => { const m = /beta\s*(\d+)(?:\.(\d+))?/i.exec(s ?? ""); return m && +m[1] + (+(m[2] ?? 0)) / 100; };
export const OPEN = ["looking", "asking", "fixing", "next"];
export const SAYS = { looking: "We're looking into it", asking: "We need your help", fixing: "Being fixed", next: "Fixed in the next beta", fixed: "Fixed", idea: "Idea" };
