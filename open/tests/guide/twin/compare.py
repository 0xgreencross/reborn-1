#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Holds a run on the FM-1 (play.py, sound.py) against the simulator's (trace.py), test by test.
    twin/compare.py TRACE_DIR RUN_DIR  -> RUN_DIR/diff.json, and the differences printed
For each step: what it announced, the whole screen in words, the state (playing, tempo, patterns, mutes, song), then at the test's
end every setting and the parts' patterns; dropouts; and the sound, in octave bands, if RUN_DIR/sound.json is there."""
import json, os, re, statistics, sys
T, R = sys.argv[1:3]; J = lambda *p: json.load(open(os.path.join(*p)))
trace = J(T, "trace.json"); sim = J(T, "sim_log.json"); dev = [e for e in map(json.loads, open(os.path.join(R, "log.jsonl"))) if isinstance(e[0], int)]
sound = J(R, "sound.json")["steps"] if os.path.exists(os.path.join(R, "sound.json")) else {}


def cut(log):
    """the log's answers by kind, in time order"""
    k = {"say": [], "state": [], "params": [], "pat": [], "stats": [], "midi": []}
    for t, b in log:
        if b[0] == "midi": k["midi"].append((t, b[1:]))
        elif b[:3] == [0x7D, 0x53, 0x52]:
            if b[3] == 16: k["say"].append((t, bytes(b[5:]).decode("ascii", "replace")))
        elif b[3] in (57, 42, 47, 61): k[{57: "state", 42: "params", 47: "pat", 61: "stats"}[b[3]]].append((t, b[4:]))
    return k
def between(l, a, b):
    import bisect
    i = bisect.bisect_left(l, a, key=lambda e: e[0]); j = bisect.bisect_left(l, b, key=lambda e: e[0]); return [e[1] for e in l[i:j]]


def last(l):
    """of a knob's values said on the way only the last one: which of them get said is a matter of milliseconds"""
    k = {}
    for w in l: n = re.sub(r"[-+]?\d[\d./]*.*", "#", w); k.pop(n, 0); k[n] = w
    return list(k.values())


S, D = cut(sim), cut(dev); out = []; end = max(t for t, _ in dev); gain = []; drops = None
for c in trace:
    for n, s in enumerate(c["steps"]):
        b = sound.get(f"{c['id']}.{n}")
        if b and s["bands"] and s["bands"][0] > -40 and b[0] > -60: gain.append(b[0] - s["bands"][0])
gain = statistics.median(gain) if gain else 0
for c in trace:
    if c["end"] > end + 1000: break
    if c["t"] < min(t for t, _ in dev): continue
    d = []
    for n, s in enumerate(c["steps"]):
        a, l = s["t"], s["look"]["at"]
        x, y = (last(between(k["say"], a, l + 145)) for k in (S, D))
        if x != y and [w for w in x if w not in y] + [w for w in y if w not in x]: d.append([n, "said", [w for w in x if w not in y], [w for w in y if w not in x]])
        x, y = ((between(k["say"], l + 145, l + 500) or [""])[-1] for k in (S, D))
        if x != y: d.append([n, "screen", x, y])
        x, y = ((between(k["state"], l + 200, l + 500) or [[]])[0] for k in (S, D))
        if x[:3] != y[:3] or x[4:] != y[4:]: d.append([n, "state", x, y])
        elif x and abs((x[2] | x[3] << 7) - (y[2] | y[3] << 7)): d.append([n, "tempo", (x[2] | x[3] << 7) / 10, (y[2] | y[3] << 7) / 10])
        b = sound.get(f"{c['id']}.{n}"); w = s["bands"]
        if b and w:
            loud = max(w[1:]); bad = [round(q - p - gain, 1) for p, q in zip(w, b)]
            if (w[0] > -60 or b[0] - gain > -60) and max(abs(v) for v, p in zip(bad, w) if p > loud - 25 or v > 0 and p + v > loud - 25) > 4: d.append([n, "sound", w, bad])
    a, b = c["dump"]["at"], c["end"]
    p, q = ({(v[0], v[1]): v[2:] for v in between(k["params"], a, b)} for k in (S, D))
    for r in p:
        if r not in q: d.append([-1, "no answer", r, 0])
        elif p[r] != q[r]: d.append([-1, "param", [*r], [[i - 3, m, o] for i, (m, o) in enumerate(zip(p[r], q[r])) if m != o]])
    p, q = ({(v[0], v[1]): v[2:] for v in between(k["pat"], a, b)} for k in (S, D))
    for r in p:
        if p[r] != q.get(r): d.append([-1, "pattern", [*r], [[i, m, o] for i, (m, o) in enumerate(zip(p[r], q.get(r, []))) if m != o][:40]])
    st = between(D["stats"], a, b); v = st[-1] if st else None; dr = v and v[2] | v[3] << 7
    if dr is not None and drops is not None and dr > drops: d.append([-1, "dropouts", drops, dr])
    if dr is not None: drops = dr
    out.append(dict(id=c["id"], title=c["title"], diff=d, load=v and v[:2], midi=[len(between(D["midi"], c["t"], c["end"]))]))
json.dump(out, open(os.path.join(R, "diff.json"), "w"), separators=(",", ":"))
bad = [o for o in out if o["diff"]]; print(len(out), "tests,", len(bad), "with a difference; level", round(gain, 1), "dB")
for o in bad:
    print("##", o["id"], o["title"])
    for e in o["diff"][:int(os.environ.get("MOST", 6))]: print("   ", json.dumps(e)[:400])
