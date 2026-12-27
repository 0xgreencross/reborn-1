// SPDX-License-Identifier: GPL-3.0-only
// The trig conditions, as the firmware numbers them (open/firmware/src/seq/sequencer.h, COND_*) and as the manual tells them.
const AB = 101, NOT_AB = 136, FILL = 171, MUTED = 181, PLAYING = 186, SCENE_A = 191, ONCE = 193;
const PARTS = ["909", "808", "303A", "303B"];
const CHANCES = [1, 2, 4, 6, 9, 13, 19, 25, 33, 41, 50, 59, 67, 75, 81, 87, 91, 94, 96, 98, 99];
const cycles = [];
for (let b = 2; b <= 8; b++) for (let a = 1; a <= b; a++) cycles.push(`${a}:${b}`);

const one = (name, value, short, says) => ({ name, first: value, values: [[value, short]], short: () => short, says });
const many = (name, first, values, short, says) => ({ name, first, values, short, says });
export const KINDS = [
  { name: "Always", first: 0, values: [[0, ""]], short: () => "", says: "Plays every time." },
  many("Chance", 50, CHANCES.map((c) => [c, c + "%"]), (c) => c + "%", "Plays some of the time, at random."),
  many("A:B", AB, cycles.map((t, k) => [AB + k, t]), (c) => cycles[c - AB], "Plays on pass A of every B passes. 1:4 is the first time out of four."),
  many("Not A:B", NOT_AB, cycles.map((t, k) => [NOT_AB + k, "Not " + t]), (c) => "\u2260" + cycles[c - NOT_AB], "Plays on every pass except that one."),
  one("Fill", FILL, "FILL", "Plays only while FILL is on: ARP opens PERFORM on the FM-1, then black key 6."),
  one("Not fill", FILL + 1, "\u2260FILL", "Plays only while FILL is off."),
  one("Pre", FILL + 2, "PRE", "Plays when the last condition on this track was true."),
  one("Not pre", FILL + 3, "\u2260PRE", "Plays when the last condition on this track was false."),
  one("Nei", FILL + 4, "NEI", "Plays when the last condition on the track before this one was true."),
  one("Not nei", FILL + 5, "\u2260NEI", "Plays when the last condition on the track before this one was false."),
  one("First", FILL + 6, "1ST", "Plays only the first time through after Play."),
  one("Not first", FILL + 7, "\u22601ST", "Plays every time but the first."),
  one("Last", FILL + 8, "LAST", "Plays only on the pass before the pattern changes. The site loops one pattern, so it won't sound there."),
  one("Not last", FILL + 9, "\u2260LAST", "Plays on every pass but the one before the pattern changes."),
  many("While muted", MUTED, PARTS.map((n, k) => [MUTED + k, n]), (c) => (PARTS[c - MUTED] ?? "-") + " off", "Plays only while that part is muted."),
  many("While playing", PLAYING, PARTS.map((n, k) => [PLAYING + k, n]), (c) => (PARTS[c - PLAYING] ?? "-") + " on", "Plays only while that part isn't muted."),
  one("Scene A", SCENE_A, "SC A", "Plays while PERFORM's crossfader is on A's side."),
  one("Scene B", SCENE_A + 1, "SC B", "Plays while PERFORM's crossfader is on B's side."),
  one("One-shot", ONCE, "ONCE", "Plays once after Play, then not again."),
];
export const kindOf = (c) => (!c || c === 100 ? KINDS[0] : c < AB ? KINDS[1] : KINDS.findLast((k) => k.first <= c && k !== KINDS[1]));
