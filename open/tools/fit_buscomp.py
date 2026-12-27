#!/usr/bin/env python3
"""Fit ReBorn-1's mix-bus compressor (firmware/src/dsp/mixer.c, a model of SSL's G-series side chain
with the circuit's own resistor and capacitor values) to black-box measurements of SSL G-series
bus-compressor emulations (tests/fixtures/buscomp/<plugin>, made by tools/bus_comp_measure.py with
offline renders through the plugins; nothing of the plugins themselves is used).

The target is The Glue ("glue"): its release times match the circuit's RC values within a few
percent (see --check-rc), G-Bus's ("gbus") follow the panel labels instead.

Builds mixer.c as a host library with its tuning constants writable (-DMX_TUNE), renders the same
test signals through it and fits the rectifier's scale and offset, the threshold offset and the
ratio scaling. Prints the constants and the error of each test.

    python3 tools/fit_buscomp.py [--target glue|gbus]           # report the current constants
    python3 tools/fit_buscomp.py --fit [--target glue|gbus]     # fit, then report
    python3 tools/fit_buscomp.py --check-rc                     # release times vs the circuit
"""
import ctypes, io, os, subprocess, sys, tempfile
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "firmware/src/dsp")
FIX = os.path.join(ROOT, "tests/fixtures/buscomp")
SR = 44100
DEFAULT = [16.325, 2.642, 0.2036, 1.884, 1.0194, 0.7294, 0.8786, 1.0, 15.505, 19.031]   # mixer.c's constants, MX_TUNE order
NAMES = "GC B2 K RHO2 RHO4 RHO10 TA TR B4 B10".split()
TARGET = sys.argv[sys.argv.index("--target") + 1] if "--target" in sys.argv else "glue"


def build():
    out = os.path.join(tempfile.mkdtemp(), "libmx.so")
    tune = ",".join(f"{v}f" for v in DEFAULT)
    subprocess.check_call(["cc", "-O2", "-ffp-contract=off", "-shared", "-fPIC", f"-DMX_TUNE={tune}",
                           "-I", SRC, "-o", out, os.path.join(SRC, "mixer.c")])
    lib = ctypes.CDLL(out)
    return lib, (ctypes.c_float * 10).in_dll(lib, "mx_tune")


LIB, TUNE = build()
FP = ctypes.POINTER(ctypes.c_float)


def load(name):
    lines = [l for l in open(os.path.join(FIX, name)) if not l.startswith("#")]
    return np.genfromtxt(io.StringIO("".join(lines)), delimiter=",", names=True, deletechars="")


def comp(thr, ratio_i, att_i=5, rel_i=0, sc=1):
    c = ctypes.create_string_buffer(1024)
    LIB.mx_buscomp_init(c)
    for i, v in [(0, 1), (1, round(-thr / 40 * 127)), (2, 0), (3, ratio_i), (4, att_i), (5, rel_i), (6, sc),
                 (7, 127), (8, 1)]:
        LIB.mx_buscomp_set(c, i, v)
    return c


def run(c, x):
    l = np.ascontiguousarray(x, dtype=np.float32)
    r = l.copy()
    for s in range(0, len(l), 128):
        LIB.mx_buscomp_process(c, l[s:].ctypes.data_as(FP), r[s:].ctypes.data_as(FP), min(128, len(l) - s))
    return l.astype(np.float64)


def sine(db, sec, f=1000.0):
    t = np.arange(int(sec * SR)) / SR
    return np.sqrt(2) * 10 ** (db / 20) * np.sin(2 * np.pi * f * t)


def rmsdb(x):
    return 20 * np.log10(np.sqrt(np.mean(x ** 2)))


def env_db(y, x, w=44):
    n = len(x) // w
    return 20 * np.log10(np.sqrt((y[:n * w].reshape(n, w) ** 2).mean(1)) / np.sqrt((x[:n * w].reshape(n, w) ** 2).mean(1)))


STATIC = load(f"{TARGET}/static.csv")
LEVELS = [lv for lv in range(-40, 1, 2)]
# our settings -> the target's column names
ATT_NAMES = {"gbus": ["0.1ms", "0.3ms", "1ms", "3ms", "10ms", "30ms"],
             "glue": ["0.1", "0.3", "1.0", "3.0", "10.0", "30.0"]}[TARGET]
REL_NAMES = {"gbus": ["0.1s", "0.3s", "0.6s", "1.2s"], "glue": ["0.1S", None, "0.6S", "1.2S"]}[TARGET]
AUTO_ATT = {"gbus": "30ms", "glue": "30.0"}[TARGET]


def static_err(verbose=False):
    errs = []
    for thr in (-10, -20, -30):
        for ri, r in enumerate((2, 4, 10)):
            meas = dict(zip(STATIC["input_dbfs"], STATIC[f"out_thr{thr}_r{r}"]))
            row = []
            for lv in LEVELS:
                c = comp(thr, ri)
                got = rmsdb(run(c, sine(lv, 0.6))[-SR // 5:])
                errs.append(got - meas[float(lv)])
                row.append((lv, got, meas[float(lv)]))
            if verbose:
                print(f"  thr {thr} {r}:1  " + " ".join(f"{lv}:{g:.1f}/{m:.1f}" for lv, g, m in row if lv % 6 == 0))
    return float(np.sqrt(np.mean(np.square(errs))))


AUTO = load(f"{TARGET}/auto_release.csv")


def auto_err(verbose=False):
    t = AUTO["time_ms"]
    errs = []
    for b in (50, 200, 1000):
        x = np.concatenate([sine(-30, 0.5), sine(-10, b / 1000), sine(-30, 2.4 - b / 1000)])
        c = comp(-20, 1, att_i=5, rel_i=4)
        g = env_db(run(c, x), x)
        tt = np.arange(len(g)) - 500
        m = AUTO[f"burst_{b}ms_atk_{AUTO_ATT}"]
        sel = (t >= 0) & (t < 2400)
        errs.append(np.interp(t[sel], tt, g) - m[sel])
        if verbose:
            print(f"  burst {b} ms  " + " ".join(f"{p}:{-np.interp(p, tt, g):.1f}/{-np.interp(p, t, m):.1f}"
                                                 for p in (20, 60, 150, 250, 400, 600, 1000, 1050, 1200, 1400, 2000, 2399)))
    return float(np.sqrt(np.mean(np.square(np.concatenate(errs)))))


ATT = load(f"{TARGET}/attack_release.csv")


def ar_err(verbose=False, quick=False):
    t = ATT["time_ms"]
    x = np.concatenate([sine(-30, 0.5), sine(-10, 1.0), sine(-30, 1.5)])
    errs = []
    for ai, a in enumerate(ATT_NAMES):
        if quick and ai not in (2, 5):
            continue
        for ri, r in enumerate(REL_NAMES):
            if r is None or (quick and ri not in (0, 3)):
                continue
            g = env_db(run(comp(-20, 1, att_i=ai, rel_i=ri), x), x)
            tt = np.arange(len(g)) - 500
            m = ATT[f"atk_{a}_rel_{r}"]
            sel = (t >= 0) & (t < 2400)
            errs.append(np.interp(t[sel], tt, g) - m[sel])
            if verbose and ai in (2, 5) and ri in (0, 3):
                print(f"  atk {a} rel {r}  " + " ".join(f"{p}:{-np.interp(p, tt, g):.1f}/{-np.interp(p, t, m):.1f}"
                                                       for p in (2, 5, 10, 20, 30, 60, 1010, 1030, 1100, 1300, 1600, 2400)))
    return float(np.sqrt(np.mean(np.square(np.concatenate(errs)))))


def check_rc():
    """the release times each target shows (1/e after the level drops) against the circuit's RC"""
    circ = {"0.1": 180e3, "0.3": 270e3, "0.6": 560e3, "1.2": 1.2e6}
    for tgt, names in (("gbus", {"0.1": "0.1s", "0.3": "0.3s", "0.6": "0.6s", "1.2": "1.2s"}),
                       ("glue", {"0.1": "0.1S", "0.6": "0.6S", "1.2": "1.2S"})):
        d = load(f"{tgt}/attack_release.csv")
        t = d["time_ms"]
        att = "30ms" if tgt == "gbus" else "30.0"
        for lab, col in names.items():
            g = -d[f"atk_{att}_rel_{col}"]
            g0 = g[np.argmin(abs(t - 990))]
            i = np.argmax((t > 1000) & (g < g0 / np.e))
            rc = 1 / (1 / circ[lab] + 1 / 3.3e6) * 0.47e-6 * 1000
            print(f"  {tgt} release {lab} s: {t[i] - 1000:.0f} ms (circuit RC {rc:.0f} ms)")


def nelder_mead(f, x0, it=60, step=0.25):
    n = len(x0)
    S = [np.array(x0, float)]
    for i in range(n):
        x = np.array(x0, float)
        x[i] *= 1 + step
        S.append(x)
    F = [f(x) for x in S]
    for _ in range(it):
        o = np.argsort(F)
        S, F = [S[i] for i in o], [F[i] for i in o]
        c = np.mean(S[:-1], 0)
        xr = c + (c - S[-1]); fr = f(xr)
        if fr < F[0]:
            xe = c + 2 * (c - S[-1]); fe = f(xe)
            S[-1], F[-1] = (xe, fe) if fe < fr else (xr, fr)
        elif fr < F[-2]:
            S[-1], F[-1] = xr, fr
        else:
            xc = c + 0.5 * (S[-1] - c); fc = f(xc)
            if fc < F[-1]:
                S[-1], F[-1] = xc, fc
            else:
                S = [S[0] + 0.5 * (x - S[0]) for x in S]
                F = [f(x) for x in S]
    return S[0], F[0]


def setp(idx, vals):
    for i, v in zip(idx, vals):
        TUNE[i] = float(v)


def main():
    if "--check-rc" in sys.argv:
        check_rc()
        return
    if "--fit" in sys.argv:
        idx = (0, 1, 2, 3, 4, 5, 6, 8, 9)

        def f(p):
            if p[0] <= 0 or min(p[3:6]) <= 0.5 or p[6] <= 0.05:
                return 1e9
            setp(idx, p)
            return static_err() ** 2 + ar_err() ** 2 + auto_err() ** 2
        p = [TUNE[i] for i in idx]
        for _ in range(3):
            p, e = nelder_mead(f, p, it=150)
        setp(idx, p)
        print("fit:", {NAMES[i]: round(float(v), 4) for i, v in zip(idx, p)}, f"{np.sqrt(e):.3f}")
    print(f"target: {TARGET}")
    print("constants:", dict(zip(NAMES, [round(TUNE[i], 4) for i in range(10)])))
    print(f"static: {static_err(True):.3f} dB rms")
    print(f"attack/release (every attack x timed release): {ar_err(True):.3f} dB rms")
    print(f"AUTO release bursts: {auto_err(True):.3f} dB rms")


if __name__ == "__main__":
    main()
