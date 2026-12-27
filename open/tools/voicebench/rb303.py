#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""ReBorn-1's 303 against ReBirth's 303, by measurement.

The reference audio comes from openrb-338's `orb` command-line tool (a separate program, run as
it is: no code or sample of it goes into ReBorn-1). It renders single 303 notes at known knob
settings; the bench then finds the settings of our 303 (Open303) that come closest to each one,
and reports how close that is. What is left over says what to change in the voice.

    ORB=/path/to/orb rb303.py refs  OUTDIR            render the reference grid (WAV + index.json)
    rb303.py match OUTDIR [--limit N]                 fit our 303 to each reference, print a table
"""
import itertools
import json
import os
import subprocess
import sys

import numpy as np

import bench

TEMPO = 120.0                       # a 16th = 125 ms
GRID = {
    "cutoff": [0, 32, 64, 96, 127],
    "resonance": [0, 64, 127],
    "env_mod": [0, 64, 127],
    "decay": [0, 64, 127],
}
NOTES = [("C", 36), ("C^", 48)]     # 65.4 Hz and an octave up (our note numbers)
WAVES = ["saw", "square"]
ACCENTS = [False, True]


def song(knobs, wave, note, accent):
    step = note + ("!" if accent else "")
    rest = ["."] * 16
    return {
        "$schema": "https://pingw33n.github.io/OpenRB-338/schema/song-v1.json",
        "global": {"mode": "song", "tempo": TEMPO, "shuffle": 0, "vintage": False,
                   "loop": {"on": False, "start": "2.1", "end": "3.1"}},
        "mixer": {"master": 100, "comp": "off", "pcf": "off",
                  "channels": {"303-1": {"level": 100, "pan": 64, "delay_send": 0, "dist": False}}},
        "patterns": {"303-1": {"A1": {"steps": rest}, "A2": {"steps": [step] + rest[1:]}}},
        "song": {
            "303-1": {"1.1": dict({"enabled": True, "pattern": "A1", "waveform": wave, "tune": 64}, **knobs),
                      "2.1": {"pattern": "A2"}},
            "303-2": {"1.1": {"enabled": False}},
            "808": {"1.1": {"enabled": False}},
            "909": {"1.1": {"enabled": False}},
        },
    }


def refs(outdir):
    orb = os.environ.get("ORB", "orb")
    os.makedirs(outdir, exist_ok=True)
    index = []
    keys = list(GRID)
    for vals in itertools.product(*GRID.values()):
        knobs = dict(zip(keys, vals), accent=64)
        for wave, (nname, nnum), acc in itertools.product(WAVES, NOTES, ACCENTS):
            name = f"{wave}_{nname.replace('^', 'hi')}_{'acc' if acc else 'nrm'}_" + "_".join(f"{k[:3]}{v}" for k, v in knobs.items())
            js, rbs, wav = (os.path.join(outdir, name + e) for e in (".json", ".rbs", ".wav"))
            with open(js, "w") as f:
                json.dump(song(knobs, wave, nname, acc), f)
            subprocess.run([orb, "from-json", js, "-o", rbs], check=True, capture_output=True)
            subprocess.run([orb, "render", rbs, "-o", wav, "--range", "1:2"], check=True, capture_output=True)
            os.remove(js)
            os.remove(rbs)
            index.append({"wav": name + ".wav", "knobs": knobs, "wave": wave, "note": nnum, "accent": acc})
    with open(os.path.join(outdir, "index.json"), "w") as f:
        json.dump(index, f, indent=0)
    print(f"{len(index)} references in {outdir}")


def norm(x):
    return x / (np.sqrt(np.mean(x[: int(0.3 * bench.SR)] ** 2)) + 1e-12)


LEN = 0.5


def match_one(outdir, e, maxiter=25):
    ref = norm(bench.trim(bench.load_wav(os.path.join(outdir, e["wav"])), LEN))
    fr = bench.Features(ref)
    extra = {"note": e["note"], "accent": int(e["accent"]), "gate": 0.07}
    fixed = {"Wave": 0 if e["wave"] == "saw" else 1, "Tune": 64}
    free = {"Cutoff": (0, 127), "Reso": (0, 127), "EnvMod": (0, 127), "Decay": (0, 127)}
    if e["accent"]:
        free["Accent"] = (0, 127)
    names = list(free)
    from scipy import optimize

    def cand(v):
        k = dict(fixed, **dict(zip(names, v)))
        c = bench.trim(bench.render("303", "-", k, extra, LEN + 0.05), LEN)
        return norm(bench.align(ref, c))

    def cost(v):
        return bench.distance(fr, bench.Features(cand(v)), bench.ZERO_CHAIN)

    r = optimize.differential_evolution(cost, [free[k] for k in names], seed=1, maxiter=maxiter, popsize=8,
                                        tol=1e-3, polish=False, init="sobol")
    best = {k: round(float(v)) for k, v in zip(names, r.x)}
    d = bench.distance(fr, bench.Features(cand(r.x)), bench.ZERO_CHAIN, detail=True)
    return best, d


def match(outdir, limit=None, stride=1):
    index = json.load(open(os.path.join(outdir, "index.json")))[::stride]
    if limit:
        index = index[:limit]
    rows = []
    for e in index:
        best, d = match_one(outdir, e)
        rows.append({"ref": e, "ours": best, "distance": d})
        k = e["knobs"]
        print(f"{e['wave']:6} n{e['note']} {'acc' if e['accent'] else '   '} cut {k['cutoff']:3} res {k['resonance']:3} "
              f"env {k['env_mod']:3} dec {k['decay']:3} -> ours {best}  d {d['total']:.2f} "
              f"(env {d['env_db']:.2f} dB, pitch {d['pitch_cents']:.1f} c, tone {d['tone_db']:.2f} dB)", flush=True)
    with open(os.path.join(outdir, "match.json"), "w") as f:
        json.dump(rows, f, indent=0)
    tot = [r["distance"]["total"] for r in rows]
    print(f"median distance {np.median(tot):.2f}, worst {max(tot):.2f} over {len(rows)} references")


if __name__ == "__main__":
    a = sys.argv[1:]
    if len(a) >= 2 and a[0] == "refs":
        refs(a[1])
    elif len(a) >= 2 and a[0] == "match":
        lim = int(a[a.index("--limit") + 1]) if "--limit" in a else None
        st = int(a[a.index("--stride") + 1]) if "--stride" in a else 1
        match(a[1], lim, st)
    else:
        print(__doc__)
        sys.exit(2)
