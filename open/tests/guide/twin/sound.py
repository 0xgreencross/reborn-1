#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The recordings of play.py made small, in the script's own time: sound.py TRACE.json OUT_DIR
  -> env.npy (each 50 ms, each of 10 channels: lowest, highest), sound.json (per test step the octave bands of the main pair;
     jumps between neighbouring samples no signal of ours makes; runs of zeros while sounding)"""
import json, os, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from common import bands
trace = json.load(open(sys.argv[1])); out = sys.argv[2]; log = [json.loads(l) for l in open(os.path.join(out, "log.jsonl"))]
seg = [e for e in log if e[0] == "seg"]; end = [e for e in log if e[0] == "end"]; last = max(e[1] for e in end); B = 2205
env = np.full((int(last / 50) + 2, 20), np.nan, "float32"); steps = {}; info = []
for i, (_, t, mono) in enumerate(seg):
    f = os.path.join(out, f"seg{i}")
    if not os.path.exists(f + ".raw"): continue
    x = np.memmap(f + ".raw", "int16", "r"); x = x[:len(x) // 10 * 10].reshape(-1, 10); m = np.load(f + "_marks.npy"); w = m[:, 1] > m[0, 1] + 2
    if w.sum() < 10: w[:] = True
    r, c = np.polyfit(m[w, 1] - mono, m[w, 0], 1)                    # sample number = r * seconds since the start + c
    at = lambda ms: int(round((ms - t) / 1000 * r + c)); k = int(np.ceil(t / 50)); zero = []; held = []
    while at(k * 50 + 50) < len(x) and k < len(env):
        y = x[max(0, at(k * 50)):at(k * 50 + 50)]
        if len(y): env[k, ::2] = y.min(0) / 32768; env[k, 1::2] = y.max(0) / 32768
        k += 1
    for a in range(0, len(x) - 1, 441000):
        y = x[a:a + 441001]; eq = np.diff(np.r_[0, (y[1:] == y[:-1]).all(1) & (np.abs(y[1:].astype("int32")).max(1) > 328), 0].astype("int8"))
        held += [[round((a + p - c) / r * 1000 + t), int(q - p)] for p, q in zip(np.flatnonzero(eq == 1), np.flatnonzero(eq == -1))]
        z = np.diff(np.r_[0, (y == 0).all(1), 0].astype("int8"))
        for p, q in zip(np.flatnonzero(z == 1), np.flatnonzero(z == -1)):
            if 22 <= q - p < 4410 and p > 100 and q < len(y) - 100 and min(np.abs(y[p - 40:p].astype(int)).max(), np.abs(y[q:q + 40].astype(int)).max()) > 328: zero.append([round((a + p - c) / r * 1000 + t), int(q - p)])
    info.append(dict(seg=i, t=t, secs=len(x) / 44100, rate=float(r), held=held, zero=zero, full=(np.abs(x[::1].astype("int32")) >= 32767).sum(0).tolist() if len(x) < 44100 * 1200 else None))
    e = next((q[1] for q in end if q[1] >= t), last)
    for card in trace:
        for n, s in enumerate(card["steps"]):
            a, b = s["t"], s["look"]["at"] + 500
            if a >= t and b <= e: steps[f"{card['id']}.{n}"] = bands(x[max(0, at(a)):at(b), :2].mean(1) / 32768)
np.save(os.path.join(out, "env.npy"), env); json.dump(dict(steps=steps, info=info), open(os.path.join(out, "sound.json"), "w"), separators=(",", ":"))
print(len(steps), "steps with sound;", [dict(i, held=len(i["held"]), zero=len(i["zero"])) for i in info])
