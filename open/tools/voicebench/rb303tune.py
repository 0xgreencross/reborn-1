#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Tune the 303's voicing constants (bass303_voicing_t) so that our 303, at the SAME knob values,
sounds like ReBirth's 303 at those values (references from rb303.py refs). One set of constants
for every note: the knob curves, envelope times, release, accent and filter details are what
change, never a per-note fudge.

    rb303tune.py REFDIR [--n 48] [--gens 60] [--jobs N] [--start voicing.json] [--out voicing.json]
    rb303tune.py REFDIR --score voicing.json [--n 200]       distance per reference, no tuning
"""
import json
import os
import random
import sys

import numpy as np
from scipy import optimize

import bench

LEN = 0.45
# name, Open303 default, lower, upper, log scale
PARAMS = [
    ("cut_lo_hz", 314.0, 60.0, 1200.0, True),
    ("cut_oct", 2.930586688, 1.0, 7.0, False),
    ("reso_k", 3.0, 0.3, 8.0, True),
    ("decay_lo_ms", 200.0, 20.0, 1500.0, True),
    ("decay_oct", 3.321928095, 0.0, 6.0, False),
    ("env_slo_a", 3.773996325, 0.0, 10.0, False),
    ("env_slo_b", 0.736965594, 0.0, 4.0, False),
    ("env_shi_a", 4.194548788, 0.0, 10.0, False),
    ("env_shi_b", 0.864344901, 0.0, 4.0, False),
    ("env_off_b", 0.294391201, -0.5, 1.5, False),
    ("att1_ms", 3.0, 0.2, 30.0, True),
    ("amp_decay_ms", 1230.0, 100.0, 20000.0, True),
    ("amp_rel_ms", 1.0, 0.5, 300.0, True),
    ("amp_rel_acc_ms", 50.0, 0.5, 300.0, True),
    ("amp_boost", 0.45, 0.0, 3.0, False),
    ("amp_boost_acc", 4.0, 0.0, 10.0, False),
    ("fc_min_hz", 200.0, 20.0, 400.0, True),
    ("fbhp_hz", 150.0, 10.0, 600.0, True),
]
EXTRA = [("gate", 0.07, 0.02, 0.125, False),   # the note's held time in ReBirth's sequencer at 120 BPM
         ("accdec", 64.0, 0.0, 127.0, False)]   # our AccDec knob (an accented note's filter decay; ReBirth has none)
ALL = PARAMS + EXTRA


def to_x(vals):
    return np.array([np.log(vals[n]) if lg else vals[n] for n, _, lo, hi, lg in ALL])


def from_x(x):
    out = {}
    for (n, _, lo, hi, lg), v in zip(ALL, x):
        v = float(np.exp(v)) if lg else float(v)
        out[n] = min(max(v, lo), hi)
    return out


def bounds():
    return [(np.log(lo), np.log(hi)) if lg else (lo, hi) for n, _, lo, hi, lg in ALL]


def norm(x):
    return x / (np.sqrt(np.mean(x[: int(0.3 * bench.SR)] ** 2)) + 1e-12)


class Set:
    def __init__(self, refdir, n, seed=3):
        idx = json.load(open(os.path.join(refdir, "index.json")))
        random.Random(seed).shuffle(idx)
        self.items = idx[:n]
        self.refs = []
        for e in self.items:
            r = norm(bench.trim(bench.load_wav(os.path.join(refdir, e["wav"])), LEN))
            self.refs.append((r, bench.Features(r)))

    def render(self, e, v):
        k = {"Cutoff": e["knobs"]["cutoff"], "Reso": e["knobs"]["resonance"], "EnvMod": e["knobs"]["env_mod"],
             "Decay": e["knobs"]["decay"], "Accent": e["knobs"]["accent"], "Wave": 0 if e["wave"] == "saw" else 1,
             "Tune": 64, "AccDec": int(round(v["accdec"]))}
        extra = {"note": e["note"], "accent": int(e["accent"]), "gate": round(v["gate"], 4)}
        extra.update({f"v.{n}": f"{v[n]:.6g}" for n, *_ in PARAMS})
        return bench.trim(bench.render("303", "-", k, extra, LEN + 0.05), LEN)

    def score(self, v, detail=False):
        ds = []
        for e, (r, fr) in zip(self.items, self.refs):
            c = norm(bench.align(r, self.render(e, v)))
            ds.append(bench.distance(fr, bench.Features(c), bench.ZERO_CHAIN, detail=detail))
        return ds


_SET = None


def _init(refdir, n):
    global _SET
    _SET = Set(refdir, n)


def _cost(x):
    return float(np.mean(_SET.score(from_x(x))))


def main(a):
    refdir = a[0]
    n = int(a[a.index("--n") + 1]) if "--n" in a else 48
    start = {p[0]: p[1] for p in ALL}
    if "--start" in a:
        start.update(json.load(open(a[a.index("--start") + 1])))
    if "--score" in a:
        v = dict(start, **json.load(open(a[a.index("--score") + 1])))
        s = Set(refdir, n, seed=11)
        ds = s.score(v, detail=True)
        tot = [d["total"] for d in ds]
        print(f"{len(ds)} refs: median {np.median(tot):.2f}, mean {np.mean(tot):.2f}, worst {max(tot):.2f}; "
              f"env {np.median([d['env_db'] for d in ds]):.2f} dB, pitch {np.median([d['pitch_cents'] for d in ds]):.1f} c, "
              f"tone {np.median([d['tone_db'] for d in ds]):.2f} dB (medians)")
        return 0
    out = a[a.index("--out") + 1] if "--out" in a else "voicing_rb.json"
    gens = int(a[a.index("--gens") + 1]) if "--gens" in a else 60
    jobs = int(a[a.index("--jobs") + 1]) if "--jobs" in a else os.cpu_count()
    import multiprocessing as mp
    _init(refdir, n)
    print(f"start (Open303 constants): {_cost(to_x(start)):.3f} over {n} references", flush=True)
    gen = [0]

    def progress(xk, convergence=None):
        gen[0] += 1
        v = from_x(xk)
        c = _cost(xk)
        json.dump(v, open(out, "w"), indent=1)
        print(f"generation {gen[0]}: best {c:.3f} (convergence {convergence})", flush=True)

    with mp.get_context("fork").Pool(jobs, _init, (refdir, n)) as pool:
        r = optimize.differential_evolution(_cost, bounds(), maxiter=gens, popsize=8, seed=1, polish=False,
                                            init="sobol", x0=to_x(start), workers=pool.map,
                                            updating="deferred", callback=progress, tol=1e-4)
    v = from_x(r.x)
    json.dump(v, open(out, "w"), indent=1)
    print("best", r.fun, json.dumps(v))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
