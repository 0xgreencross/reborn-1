#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The voice bench on references whose truth we know: our own voices at hidden knob settings, sent
through a made-up recording chain (low cut, high cut, a tilt and a presence bump, gain, noise floor,
pre-roll, a 48 kHz round trip). The bench must find the hidden knobs again without being told the
chain, and score the right setting far better than a wrong one. If it can do this, a real recording
with undocumented knobs and unknown gear is a fair test."""
import sys

import numpy as np
from scipy import signal

import bench

rng = np.random.default_rng(7)


def colour(x):
    sos = np.vstack([
        signal.butter(2, 35, "highpass", fs=bench.SR, output="sos"),
        signal.butter(3, 13000, "lowpass", fs=bench.SR, output="sos"),
    ])
    y = signal.sosfilt(sos, x)
    # tilt: a gentle low shelf cut and a presence bump (peaking biquad)
    f0, g, q = 3000.0, 10 ** (3.0 / 40), 0.9
    w0 = 2 * np.pi * f0 / bench.SR
    al = np.sin(w0) / (2 * q)
    b = [1 + al * g, -2 * np.cos(w0), 1 - al * g]
    a = [1 + al / g, -2 * np.cos(w0), 1 - al / g]
    y = signal.lfilter(b, a, y)
    y = 0.4 * y + 10 ** (-75 / 20) * rng.standard_normal(len(y))
    y = np.concatenate([10 ** (-75 / 20) * rng.standard_normal(int(0.013 * bench.SR)), y])
    y = signal.resample_poly(signal.resample_poly(y, 160, 147), 147, 160)   # through 48 kHz and back
    return y


CASES = [
    # machine, voice, hidden knobs (estimated), fixed knobs, extra, length
    ("909", "HT", {"Tune": 30, "Decay": 95}, {"Attack": 60}, {"vel": 1}, 0.8),
    ("808", "SD", {"Tone": 90, "Snappy": 35}, {}, {"vel": 0.5}, 0.5),
    ("808", "LT", {"Tune": 100, "Decay": 40}, {}, {"vel": 0.5}, 0.6),
    ("303", "-", {"Cutoff": 45, "Reso": 100, "EnvMod": 80}, {"Decay": 60}, {"note": 36, "gate": 0.2}, 0.4),
]
# the session's documented takes (same made-up gear): they pin the chain's EQ
ANCHORS = {
    "909": [("909", "SD", {"Tune": 64, "Tone": 64, "Snappy": 64}, {"vel": 1}), ("909", "LT", {}, {"vel": 1}),
            ("909", "CR", {}, {"vel": 1})],
    "808": [("808", "CY", {}, {"vel": 0.5}), ("808", "MT", {}, {"vel": 0.5}), ("808", "CB", {}, {"vel": 0.5})],
    "303": [("303", "-", {"Cutoff": 100, "Reso": 20, "EnvMod": 30}, {"note": 48, "gate": 0.3}),
            ("303", "-", {"Cutoff": 127, "Reso": 0, "EnvMod": 0, "Wave": 1}, {"note": 36, "gate": 0.3})],
}
TOL = 8          # knob steps of 127


def main():
    ok = True
    for machine, voice, hidden, fixed, extra, length in CASES:
        ref = colour(bench.render(machine, voice, dict(fixed, **hidden), extra, length + 0.1))
        rt = bench.trim(ref, length)
        chain = bench.estimate_chain([(colour(bench.render(m, v, k, e, length + 0.1)), m, v, k, e)
                                      for m, v, k, e in ANCHORS[machine]], length)
        cand = lambda k: bench.align(rt, bench.trim(bench.apply_chain(
            bench.render(machine, voice, dict(fixed, **k), extra, length + 0.1), chain), length))
        right = bench.distance(rt, cand(hidden), bench.ZERO_CHAIN)
        wrong_knobs = {k: (v + 50) % 128 for k, v in hidden.items()}
        wrong = bench.distance(rt, cand(wrong_knobs), bench.ZERO_CHAIN)
        knobs, d = bench.fit([ref], machine, voice, fixed, {k: (0, 127) for k in hidden}, extra, length, chain=chain)
        err = max(abs(knobs[k] - v) for k, v in hidden.items())
        good = err <= TOL and right * 3 < wrong
        ok &= good
        print(f"{'ok ' if good else 'BAD'} {machine} {voice:2}: hidden {hidden} found "
              f"{ {k: knobs[k] for k in hidden} } (off {err}); distance right {right:.2f}, wrong {wrong:.2f}, "
              f"fit {d['total']:.2f} (env {d['env_db']:.2f} dB, pitch {d['pitch_cents']:.1f} c, tone {d['tone_db']:.2f} dB)")
    print("voicebench selftest:", "ok" if ok else "FAILED")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
