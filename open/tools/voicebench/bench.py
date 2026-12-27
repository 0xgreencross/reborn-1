#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""ReBorn-1 voice bench: measure how close a voice comes to a reference recording, by numbers.

Recordings are coloured by the gear they went through and taken at knob settings nobody may have
written down, so the bench is built around that:

  * chain-invariant features first: each band's envelope normalised to its own peak (a static EQ
    or gain changes a band's level, not its shape over time), and the pitch track of the main
    partial (a sweep's cents do not depend on the recording chain);
  * the spectral balance is compared only after fitting out a smooth recording-chain EQ and gain,
    shared by every take of one session (the same gear), so it cannot hide a single voice's tone;
  * knob positions that are not documented are estimated (parameters of the fit), with bounds
    from whatever is known; documented ones are fixed.

Use as a library (score, fit) or from the command line:

  bench.py score REF.wav 909 BD Tune=64 Decay=90 vel=1
  bench.py fit   REF.wav 909 BD Tune=? Decay=? Attack=40 vel=1     (? = estimate, ?lo:hi = bounded)
"""
import json
import os
import subprocess
import sys
import wave

import numpy as np
from scipy import optimize, signal

SR = 44100
HERE = os.path.dirname(os.path.abspath(__file__))
RENDER = os.environ.get("VB_RENDER", os.path.join(HERE, "..", "..", "build", "vb", "vb_render"))

# 1/3-octave band edges, 31.5 Hz .. 16 kHz
CENTRES = 1000.0 * 2.0 ** (np.arange(-15, 13) / 3.0)
EDGES = np.concatenate([CENTRES / 2 ** (1 / 6), [CENTRES[-1] * 2 ** (1 / 6)]])
NFFT, HOP = 2048, 220                      # 5 ms hop
NFFT_P = 2048                              # the pitch track's window (shorter cannot part a low bass's harmonics)


# ------------------------------------------------------------------------------------- audio --
def render(machine, voice, knobs, extra=None, length=1.0):
    args = [RENDER, str(machine), voice] + [f"{k}={int(round(v))}" for k, v in knobs.items()]
    args += [f"{k}={v}" for k, v in (extra or {}).items()] + [f"len={length}"]
    out = subprocess.run(args, capture_output=True, check=True).stdout
    return np.frombuffer(out, "<f4").astype(np.float64)


def load_wav(path):
    with wave.open(path, "rb") as w:
        ch, sw, sr, n = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
        raw = w.readframes(n)
    if sw == 2:
        x = np.frombuffer(raw, "<i2") / 32768.0
    elif sw == 3:
        b = np.frombuffer(raw, np.uint8).reshape(-1, 3)
        x = ((b[:, 0].astype(np.int32) | b[:, 1].astype(np.int32) << 8 | b[:, 2].astype(np.int32) << 16) << 8 >> 8) / 8388608.0
    elif sw == 4:
        x = np.frombuffer(raw, "<i4") / 2147483648.0
    else:
        raise SystemExit(f"{path}: {sw * 8}-bit WAV not supported")
    x = x.reshape(-1, ch).mean(axis=1)
    if sr != SR:
        g = np.gcd(sr, SR)
        x = signal.resample_poly(x, SR // g, sr // g)
    return x


def onset(x, rel_db=-30.0):
    """the first sample within rel_db of the peak's envelope, minus 2 ms"""
    env = np.abs(signal.hilbert(x)) if len(x) < 400000 else np.abs(x)
    thr = env.max() * 10 ** (rel_db / 20)
    i = int(np.argmax(env >= thr))
    return max(0, i - int(0.002 * SR))


def trim(x, length):
    i = onset(x)
    y = x[i:i + int(length * SR)]
    return np.pad(y, (0, int(length * SR) - len(y)))


def _env(x):
    sos = signal.butter(2, 300, "lowpass", fs=SR, output="sos")
    return signal.sosfiltfilt(sos, np.abs(x))


def align(ref, cand, max_ms=12.0):
    """shift cand (both trimmed) so its amplitude envelope lines up with ref's: the recording chain
    smears an attack differently from a render, so an onset threshold alone is off by milliseconds"""
    m = int(max_ms * 1e-3 * SR)
    er, ec = _env(ref), _env(cand)
    n = min(len(er), len(ec), int(0.15 * SR))       # the attack and early body decide
    a, b = er[:n] / (np.linalg.norm(er[:n]) + 1e-30), ec[:n] / (np.linalg.norm(ec[:n]) + 1e-30)
    xc = signal.correlate(a, b, mode="full", method="fft")
    mid = n - 1
    lag = int(np.argmax(xc[mid - m:mid + m + 1])) - m
    if lag > 0:
        return np.concatenate([np.zeros(lag), cand[:-lag]])
    if lag < 0:
        return np.concatenate([cand[-lag:], np.zeros(-lag)])
    return cand


# ---------------------------------------------------------------------------------- features --
class Features:
    def __init__(self, x):
        f, _, z = signal.stft(x, SR, nperseg=NFFT, noverlap=NFFT - HOP, boundary=None, padded=True)
        p = np.abs(z) ** 2
        self.freqs = f
        self.power = p
        bands = np.zeros((len(CENTRES), p.shape[1]))
        for b in range(len(CENTRES)):
            m = (f >= EDGES[b]) & (f < EDGES[b + 1])
            if m.any():
                bands[b] = p[m].sum(axis=0)
        self.bands = bands                          # band power over time
        tot = bands.sum(axis=1)
        self.longterm_db = 10 * np.log10(tot + 1e-20)
        self.band_weight = tot / (tot.sum() + 1e-30)
        peak = bands.max(axis=1, keepdims=True) + 1e-30
        self.band_env_db = np.maximum(10 * np.log10(bands / peak + 1e-12), -60.0)
        # instantaneous frequency per bin from the phase advance between frames: unlike a magnitude
        # peak it does not move when the recording chain tilts the spectrum around a partial. A
        # shorter window than the bands' (23 ms): a fast sweep's tilt biases a long window's average
        fp, _, zp = signal.stft(x, SR, nperseg=NFFT_P, noverlap=NFFT_P - HOP, boundary=None, padded=True)
        m = min(zp.shape[1], p.shape[1])
        zp = np.pad(zp[:, :m], ((0, 0), (0, p.shape[1] - m)))
        pp = np.abs(zp) ** 2
        ph = np.angle(zp)
        k = np.arange(len(fp))[:, None]
        dphi = np.diff(ph, axis=1, prepend=ph[:, :1]) - 2 * np.pi * k * HOP / NFFT_P
        dphi = (dphi + np.pi) % (2 * np.pi) - np.pi
        self.ifreq = (k + dphi * NFFT_P / (2 * np.pi * HOP)) * SR / NFFT_P
        self.ppower, self.pfreqs = pp, fp
        f, p = fp, pp
        self.pitch_hz, self.pitch_w = self._pitch(p, self.ifreq, f)

    @staticmethod
    def _pitch(p, ifreq, f):
        """the strongest partial under 2 kHz per frame (its bin's instantaneous frequency), weighted by its level"""
        lim = np.nonzero((f > 20.0) & (f < 2000.0))[0]
        pl = p[lim]
        kk = np.argmax(pl, axis=0)
        cols = np.arange(pl.shape[1])
        hz = ifreq[lim[kk], cols]
        w = pl[kk, cols]
        w = w / (w.max() + 1e-30)
        w[0] = 0.0                                   # no phase advance for the first frame
        return hz, w


def _follow(a, b, n, max_lag=3):
    """cents between a's main partial and the nearest peak to it in b (+-3 semitones), weighted by
    a's strength; the best of a few frames' lag, since a recording chain's low cut delays a low
    sweep by milliseconds (its group delay) without changing the sweep"""
    pm = np.nonzero(a.pitch_w[:n] > 0.05)[0]
    if len(pm) < 3:
        return 0.0
    w = a.pitch_w[pm]
    best = None
    for lag in range(-max_lag, max_lag + 1):
        cents = np.full(len(pm), 300.0)
        for j, t in enumerate(pm):
            tb = t + lag
            if tb < 1 or tb >= n:
                continue
            hz = a.pitch_hz[t]
            bw = SR / NFFT_P                         # at least the bins either side: low partials
            idx = np.nonzero((b.pfreqs >= min(hz * 2 ** (-3 / 12), hz - 1.5 * bw)) &
                             (b.pfreqs <= max(hz * 2 ** (3 / 12), hz + 1.5 * bw)))[0]
            if len(idx) == 0 or b.ppower[idx, tb].max() <= 1e-20:
                continue
            f = b.ifreq[idx[np.argmax(b.ppower[idx, tb])], tb]
            if f > 0 and hz > 0:
                cents[j] = min(300.0, 1200 * abs(np.log2(f / hz)))
        c = float(np.average(cents, weights=w))
        best = c if best is None else min(best, c)
    return best


def chain_fit(ref_db, cand_db, weight, degree=3):
    """a smooth recording-chain EQ (polynomial in log2 f, dB) and gain that take cand to ref;
    returns the correction per band, limited to +-18 dB"""
    x = np.log2(CENTRES / 1000.0)
    w = np.sqrt(weight + 1e-6)
    coef = np.polyfit(x, ref_db - cand_db, degree, w=w)
    return np.clip(np.polyval(coef, x), -18.0, 18.0)


def distance(ref, cand, chain=None, detail=False):
    """0 = the same sound. Terms (all in dB or cents, then weighted):
       env   : each band's own envelope shape (chain-invariant), weighted by the band's energy
       pitch : the main partial's track, cents, where both are strong (chain-invariant)
       tone  : the long-term spectrum after the chain EQ (given, or fitted here)"""
    fr, fc = (ref if isinstance(ref, Features) else Features(ref)), (cand if isinstance(cand, Features) else Features(cand))
    n = min(fr.bands.shape[1], fc.bands.shape[1])
    w = np.sqrt(fr.band_weight * fc.band_weight)
    w = w / (w.sum() + 1e-30)
    # env: frames that matter (either above -50 dB of its band peak)
    er, ec = fr.band_env_db[:, :n], fc.band_env_db[:, :n]
    floor = np.maximum(np.percentile(er, 10, axis=1, keepdims=True), np.percentile(ec, 10, axis=1, keepdims=True))
    live = ((er > -50) | (ec > -50)) & (np.maximum(er, ec) > floor + 10)   # above the band's noise floor
    env = float((np.abs(er - ec) * live).sum(axis=1).dot(w) / max(live.sum(axis=1).dot(w), 1e-9))
    # pitch: each side's main partial, looked for in the other within +-3 semitones (an EQ can make
    # another partial the loudest; following the same partial keeps this chain-invariant)
    pitch = 0.5 * (_follow(fr, fc, n) + _follow(fc, fr, n))
    # tone after the chain
    eq = chain if chain is not None else chain_fit(fr.longterm_db, fc.longterm_db, fr.band_weight)
    tone_diff = np.abs(fr.longterm_db - (fc.longterm_db + eq))
    tone = float(np.average(np.minimum(tone_diff, 40), weights=fr.band_weight + 1e-6))
    total = env + pitch / 25.0 + tone          # 25 cents ~ 1 dB of envelope error
    if detail:
        return {"total": total, "env_db": env, "pitch_cents": pitch, "tone_db": tone}
    return total


# ------------------------------------------------------------------------------------- chain --
def estimate_chain(takes, length=1.0):
    """the recording chain's EQ and gain from takes whose knobs are documented, all from one session
    (the same gear): takes = [(ref array, machine, voice, knobs, extra), ...]. One smooth curve for
    them all, so no single voice's tone can hide in it."""
    num, den = np.zeros(len(CENTRES)), np.zeros(len(CENTRES))
    for ref, machine, voice, knobs, extra in takes:
        r = trim(ref, length)
        fr = Features(r)
        fc = Features(align(r, trim(render(machine, voice, knobs, extra, length + 0.05), length)))
        w = np.sqrt(fr.band_weight * fc.band_weight)
        num += w * (fr.longterm_db - fc.longterm_db)
        den += w
    diff = num / (den + 1e-12)
    x = np.log2(CENTRES / 1000.0)
    coef = np.polyfit(x, diff, 3, w=np.sqrt(den / den.max() + 1e-6))
    return np.clip(np.polyval(coef, x), -24.0, 24.0)


def apply_chain(x, chain):
    """send a render through the chain's EQ (a minimum-phase filter, as analogue gear is), so ref and
    candidate are compared through the same colouring: a low cut's tilt and delay then bias both
    the same (a fast pitch sweep's track, an attack's shape), not just the long-term spectrum"""
    n = 8192
    f = np.fft.rfftfreq(n, 1 / SR)
    lf = np.log2(np.maximum(f, 1.0) / 1000.0)
    db = np.interp(lf, np.log2(CENTRES / 1000.0), chain)       # flat beyond the end bands
    logmag = np.log(10 ** (db / 20))
    cep = np.fft.irfft(logmag, n)
    fold = np.zeros(n)
    fold[0], fold[n // 2] = cep[0], cep[n // 2]
    fold[1:n // 2] = 2 * cep[1:n // 2]
    h = np.fft.irfft(np.exp(np.fft.rfft(fold)), n)[: n // 2]
    return signal.fftconvolve(x, h)[: len(x)]


ZERO_CHAIN = np.zeros(len(CENTRES))


# ----------------------------------------------------------------------------------------- fit --
def parse_knobs(items):
    """KNOB=value fixed, KNOB=? estimated (0..127), KNOB=?lo:hi bounded; vel/note/... pass through"""
    fixed, free, extra = {}, {}, {}
    for it in items:
        k, v = it.split("=", 1)
        if k in ("vel", "note", "accent", "slide", "gate"):
            extra[k] = v
        elif v.startswith("?"):
            lo, hi = (v[1:].split(":") if ":" in v else ("0", "127"))
            free[k] = (float(lo), float(hi))
        else:
            fixed[k] = float(v)
    return fixed, free, extra


def fit(refs, machine, voice, fixed, free, extra, length=1.0, seed=1, maxiter=40, chain=None):
    """estimate the free knobs so the voice matches every reference take (a list of arrays, one
    knob setting); chain: the session's EQ (estimate_chain), else fitted per take, which leaves
    knobs that act like an EQ (a filter cutoff, a snare's noise level) poorly determined.
    Returns (knobs, distance detail)"""
    refx = [trim(r, length) for r in refs]
    feats = [Features(r) for r in refx]
    names = list(free)
    bounds = [free[k] for k in names]

    def cost(v):
        knobs = dict(fixed, **dict(zip(names, v)))
        c = render(machine, voice, knobs, extra, length + 0.05)
        if chain is not None:
            c = apply_chain(c, chain)
        c = trim(c, length)
        return float(np.mean([distance(fr, Features(align(rx, c)), None if chain is None else ZERO_CHAIN)
                              for fr, rx in zip(feats, refx)]))

    if names:
        r = optimize.differential_evolution(cost, bounds, seed=seed, maxiter=maxiter, popsize=10, tol=1e-3,
                                            polish=False, init="sobol")
        best = dict(fixed, **{k: round(float(v)) for k, v in zip(names, r.x)})
    else:
        best = dict(fixed)
    c = render(machine, voice, best, extra, length + 0.05)
    if chain is not None:
        c = apply_chain(c, chain)
    fc = Features(align(refx[0], trim(c, length)))
    return best, distance(feats[0], fc, None if chain is None else ZERO_CHAIN, detail=True)


def main(argv):
    if len(argv) < 5 or argv[0] not in ("score", "fit"):
        print(__doc__)
        return 2
    mode, ref, machine, voice, rest = argv[0], argv[1], argv[2], argv[3], argv[4:]
    length = 1.0
    fixed, free, extra = parse_knobs([a for a in rest if not a.startswith("len=")])
    for a in rest:
        if a.startswith("len="):
            length = float(a[4:])
    x = load_wav(ref)
    if mode == "score":
        if free:
            raise SystemExit("score takes fixed knobs only (use fit to estimate)")
        r = trim(x, length)
        d = distance(r, align(r, trim(render(machine, voice, fixed, extra, length + 0.05), length)), detail=True)
        print(json.dumps(d, indent=1))
    else:
        knobs, d = fit([x], machine, voice, fixed, free, extra, length)
        print(json.dumps({"knobs": knobs, "distance": d}, indent=1))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
