#!/usr/bin/env python3
"""Black-box measurement of SSL-style bus compressor plugins.

Offline only: test signals are rendered through each plugin with pedalboard.
No audio device is opened and nothing is played. No plugin code is inspected.

Plugins measured (VST3, user scope):
  gbus  - Studio9 "G-Bus Compressor" 2.0.0
  glue  - Cytomic "The Glue" 1.9.3 (demo)

Outputs CSVs in measure/results/<plugin>/:
  static.csv          input level -> output level (1 kHz, steady state)
  attack_release.csv  gain envelope for a 20 dB step, every attack x release
  auto_release.csv    gain envelope for 50 ms / 200 ms / 1 s bursts, release AUTO
  sc_hpf.csv          steady-state gain reduction vs frequency per sidechain HPF
  thd.csv             harmonics 2..5 at 1 kHz, compressing and bypassed

Every CSV starts with '#' comment lines recording the plugin, its fixed
parameters and anything that could not be set.

Usage: measure/.venv/bin/python measure/bus_comp_measure.py [gbus|glue ...]
"""
import os
import re
import sys
from pathlib import Path

import numpy as np
import pedalboard as pb

SR = 44100
HERE = Path(__file__).resolve().parent
RESULTS = HERE / "results"
PLUG_DIR = Path.home() / "Library/Audio/Plug-Ins/VST3"


def db(x):
    return 20.0 * np.log10(np.maximum(np.abs(x), 1e-12))


def undb(d):
    return 10.0 ** (np.asarray(d, dtype=np.float64) / 20.0)


def rms(x):
    return float(np.sqrt(np.mean(np.square(x, dtype=np.float64))))


# --------------------------------------------------------------------------
# Plugin descriptions: how each one's controls map onto the common tests.
# --------------------------------------------------------------------------

def _num(s):
    m = re.search(r"-?\d+(\.\d+)?", str(s))
    return float(m.group()) if m else None


class Plug:
    def __init__(self, key, file, base, names):
        self.key = key
        self.path = PLUG_DIR / file
        self.p = pb.load_plugin(str(self.path))
        self.base = base          # fixed parameters for every test
        self.n = names            # logical name -> plugin parameter name
        self.failures = []
        self.lag = 0

    # ---- parameter helpers ------------------------------------------------
    def valid(self, logical):
        return list(self.p.parameters[self.n[logical]].valid_values)

    def set(self, name, value):
        """Set a raw plugin parameter; record a failure instead of raising."""
        try:
            setattr(self.p, name, value)
            got = getattr(self.p, name)
            if isinstance(value, float) and isinstance(got, float):
                ok = abs(got - value) < 1e-3 + 1e-3 * abs(value)
            else:
                ok = got == value
            if not ok:
                self.failures.append(f"{name}: asked {value!r}, got {got!r}")
            return got
        except Exception as e:  # noqa: BLE001
            self.failures.append(f"{name}: could not set {value!r} ({type(e).__name__}: {e})")
            return None

    def setl(self, logical, value):
        return self.set(self.n[logical], value)

    def nearest(self, logical, target):
        """Valid value of a stepped control nearest a numeric target (Off -> 0)."""
        vals = self.valid(logical)
        def key(v):
            x = 0.0 if str(v).strip().lower() == "off" else _num(v)
            return abs((x if x is not None else 1e9) - target)
        return min(vals, key=key)

    def apply(self, **logical):
        for k, v in self.base.items():
            self.set(k, v)
        for k, v in logical.items():
            self.setl(k, v)
        self.p.reset()

    def snapshot(self):
        return {k: getattr(self.p, k) for k in self.p.parameters}

    # ---- rendering --------------------------------------------------------
    def render(self, mono):
        x = np.stack([mono, mono]).astype(np.float32)
        pad = np.zeros((2, self.lag + 2048), dtype=np.float32)
        y = self.p.process(np.concatenate([x, pad], axis=1), SR, reset=True)
        y = y[:, self.lag:self.lag + x.shape[1]]
        return y.mean(axis=0).astype(np.float64)

    def find_lag(self):
        """Measure the plugin's delay with a quiet click (far below threshold)."""
        self.lag = 0
        self.apply(threshold=0.0)
        n = SR // 2
        x = np.zeros(n)
        x[1000] = undb(-40)
        y = self.render(x)
        self.lag = int(np.argmax(np.abs(y))) - 1000
        return self.lag


def make_plugins():
    gbus = Plug(
        "gbus", "G-Bus Compressor.vst3",
        base=dict(makeup_db=0.0, drive=0.0, stereo_link=True, sc_hpf_hz="Off", bypass=False),
        names=dict(threshold="threshold_dbfs", ratio="ratio", attack="attack",
                   release="release", hpf="sc_hpf_hz", bypass="bypass"),
    )
    gbus.ratios = {2: "2:1", 4: "4:1", 10: "10:1"}
    gbus.slow_attack, gbus.fast_release, gbus.auto_release = "30ms", "0.1s", "AUTO"
    gbus.notes = ["threshold_dbfs is absolute (dBFS)", "no peak clipper or mix control"]

    glue = Plug(
        "glue", "The Glue.vst3",
        base=dict(power=True, compin=True, makeup=0.0, wetmix=100.0, range="Full",
                  peakclipin=False, sidechainhp="Off", extsidechainin=False,
                  dcblockio=False, bypass=False, stereolink=100.0),
        names=dict(threshold="threshold", ratio="ratio", attack="attack",
                   release="release", hpf="sidechainhp", bypass="compin"),
    )
    glue.ratios = {2: 2.0, 4: 4.0, 10: 10.0}
    glue.slow_attack, glue.fast_release, glue.auto_release = 30.0, "0.1 S", "Auto"
    glue.notes = ["threshold is in dB (plugin's own scale)", "demo version",
                  "'bypassed' THD row uses compin=False (compressor out, plugin running)"]
    return {"gbus": gbus, "glue": glue}


# --------------------------------------------------------------------------
# Signals and analysis
# --------------------------------------------------------------------------

def sine(freq, n, amp_env):
    t = np.arange(n) / SR
    return np.sin(2 * np.pi * freq * t) * amp_env


def envelope(x):
    """Magnitude of the analytic signal (FFT Hilbert transform)."""
    n = len(x)
    X = np.fft.rfft(x, n=2 * n)
    h = np.zeros(X.shape)
    h[0] = 1
    h[1:-1] = 2
    h[-1] = 1
    full = np.zeros(2 * n, dtype=complex)
    full[: len(X)] = X * h
    return np.abs(np.fft.ifft(full))[:n]


def gain_env_db(y, in_amp, win=SR // 1000):
    """Output/input level per 1 ms window, in dB (window = 44 samples)."""
    e = envelope(y)
    m = len(y) // win
    eo = e[: m * win].reshape(m, win).mean(axis=1)
    ei = in_amp[: m * win].reshape(m, win).mean(axis=1)
    return db(eo / np.maximum(ei, 1e-12))


def header(plug, test, fixed):
    lines = [f"# plugin={plug.key} file={plug.path.name} test={test} sr={SR} "
             f"lag_compensated_samples={plug.lag}"]
    lines.append("# fixed: " + ", ".join(f"{k}={v!r}" for k, v in plug.base.items()))
    for k, v in fixed.items():
        lines.append(f"# {k}: {v}")
    for n in plug.notes:
        lines.append(f"# note: {n}")
    return lines


def write_csv(path, head, cols, rows, fmt="{:.3f}"):
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "w") as f:
        for h in head:
            f.write(h + "\n")
        f.write(",".join(cols) + "\n")
        for r in rows:
            f.write(",".join(v if isinstance(v, str) else fmt.format(v) for v in r) + "\n")


# --------------------------------------------------------------------------
# Tests
# --------------------------------------------------------------------------

def t_static(plug, out):
    levels = np.arange(-50, 1, 1)
    n = 2 * SR
    tail = SR // 2
    cols, data = ["input_dbfs"], {}
    for thr in (-10.0, -20.0, -30.0):
        for r, rv in plug.ratios.items():
            plug.apply(threshold=thr, ratio=rv, attack=plug.slow_attack, release=plug.fast_release)
            col = f"out_thr{int(thr)}_r{r}"
            cols.append(col)
            res = []
            for L in levels:
                amp = undb(L) * np.sqrt(2)  # sine peak for an RMS of L dBFS
                y = plug.render(sine(1000, n, amp))
                res.append(db(rms(y[-tail:])))
            data[col] = res
    rows = [[float(L)] + [data[c][i] for c in cols[1:]] for i, L in enumerate(levels)]
    head = header(plug, "static", {
        "signal": "1 kHz sine, 2 s per level, level = input RMS in dBFS",
        "measure": "output RMS dBFS over last 0.5 s",
        "attack/release": f"{plug.slow_attack!r} / {plug.fast_release!r}",
    })
    write_csv(out / "static.csv", head, cols, rows, "{:.2f}")


def step_signal(pre, hi, post, lo_db=-30.0, hi_db=-10.0):
    n = int((pre + hi + post) * SR)
    amp = np.full(n, undb(lo_db) * np.sqrt(2))
    a, b = int(pre * SR), int((pre + hi) * SR)
    amp[a:b] = undb(hi_db) * np.sqrt(2)
    return sine(1000, n, amp), amp, a, b


def t_attack_release(plug, out):
    x, amp, a, b = step_signal(0.5, 1.0, 1.5)
    cols, data = ["time_ms"], {}
    for at in plug.valid("attack"):
        for rel in plug.valid("release"):
            plug.apply(threshold=-20.0, ratio=plug.ratios[4], attack=at, release=rel)
            g = gain_env_db(plug.render(x), amp)
            col = f"atk_{str(at).replace(' ', '')}_rel_{str(rel).replace(' ', '')}"
            cols.append(col)
            data[col] = g
    m = len(next(iter(data.values())))
    t0 = a / SR * 1000
    rows = [[i - t0] + [data[c][i] for c in cols[1:]] for i in range(m)]
    head = header(plug, "attack_release", {
        "signal": "1 kHz sine, -30 dBFS RMS, step to -10 dBFS at t=0 for 1 s, back to -30 for 1.5 s (0.5 s pre-roll)",
        "settings": f"threshold=-20, ratio={plug.ratios[4]!r}",
        "measure": "gain in dB = output/input envelope, mean per 1 ms (44-sample) window; time relative to step-up",
    })
    write_csv(out / "attack_release.csv", head, cols, rows, "{:.2f}")


def t_auto_release(plug, out):
    total = 3.5
    cols, data, t0 = ["time_ms"], {}, None
    for burst in (0.05, 0.2, 1.0):
        x, amp, a, b = step_signal(0.5, burst, total - 0.5 - burst)
        t0 = a / SR * 1000
        for at in plug.valid("attack"):
            plug.apply(threshold=-20.0, ratio=plug.ratios[4], attack=at, release=plug.auto_release)
            g = gain_env_db(plug.render(x), amp)
            col = f"burst_{int(burst * 1000)}ms_atk_{str(at).replace(' ', '')}"
            cols.append(col)
            data[col] = g
    m = min(len(v) for v in data.values())
    rows = [[i - t0] + [data[c][i] for c in cols[1:]] for i in range(m)]
    head = header(plug, "auto_release", {
        "signal": "1 kHz sine, -30 dBFS RMS, burst to -10 dBFS at t=0 for 50 ms / 200 ms / 1 s (0.5 s pre-roll)",
        "settings": f"threshold=-20, ratio={plug.ratios[4]!r}, release={plug.auto_release!r}, every attack",
        "measure": "gain in dB = output/input envelope, mean per 1 ms window; time relative to burst start",
    })
    write_csv(out / "auto_release.csv", head, cols, rows, "{:.2f}")


def t_sc_hpf(plug, out):
    freqs = [20, 30, 50, 70, 100, 150, 200, 300, 500, 1000]
    targets = [0, 20, 40, 60, 80, 100, 120, 160]
    settings = []
    for t in targets:
        v = plug.nearest("hpf", t)
        if v not in settings:
            settings.append(v)
    n = 2 * SR
    cols = ["freq_hz"] + [f"gr_db_hpf_{str(s).replace(' ', '')}" for s in settings]
    rows = []
    for f in freqs:
        row = [float(f)]
        for s in settings:
            plug.apply(threshold=-20.0, ratio=plug.ratios[4], attack=plug.slow_attack,
                       release=plug.fast_release, hpf=s)
            x = sine(f, n, undb(-10) * np.sqrt(2))
            y = plug.render(x)
            tail = SR // 2
            row.append(db(rms(y[-tail:]) / rms(x[-tail:])))
        rows.append(row)
    head = header(plug, "sc_hpf", {
        "signal": "sine at -10 dBFS RMS, 2 s per point",
        "settings": f"threshold=-20, ratio={plug.ratios[4]!r}, attack={plug.slow_attack!r}, release={plug.fast_release!r}",
        "measure": "gain in dB (output/input RMS, last 0.5 s); 0 = no gain reduction",
        "hpf settings": f"nearest valid values to {targets} Hz: {settings}",
    })
    write_csv(out / "sc_hpf.csv", head, cols, rows, "{:.2f}")


def t_thd(plug, out):
    n = 3 * SR
    x = sine(1000, n, undb(-10) * np.sqrt(2))
    rows = []
    for label, byp in (("compressing", False), ("compressor_out", True)):
        plug.apply(threshold=-20.0, ratio=plug.ratios[4], attack=plug.slow_attack,
                   release=plug.fast_release)
        if byp:
            if plug.key == "glue":
                plug.set("compin", False)
            else:
                plug.set("bypass", True)
        y = plug.render(x)[-SR:]  # last 1 s = exactly 1000 cycles: no window needed
        S = np.abs(np.fft.rfft(y)) / (SR / 2)
        fund = S[1000]
        h = [db(S[1000 * k] / fund) for k in range(2, 6)]
        thd = db(np.sqrt(sum(S[1000 * k] ** 2 for k in range(2, 6))) / fund)
        rows.append([label, db(fund / np.sqrt(2))] + h + [thd])
    head = header(plug, "thd", {
        "signal": "1 kHz sine, -10 dBFS RMS, 3 s; analysed last 1 s (rectangular, bin-exact)",
        "settings": f"threshold=-20, ratio={plug.ratios[4]!r}, attack={plug.slow_attack!r}, release={plug.fast_release!r}",
        "measure": "fundamental output RMS dBFS; harmonics H2..H5 and THD(2..5) in dB re fundamental",
    })
    write_csv(out / "thd.csv", head,
              ["state", "fund_dbfs", "h2_db", "h3_db", "h4_db", "h5_db", "thd_db"], rows, "{:.2f}")


def main(keys):
    plugs = make_plugins()
    report = []
    for key in keys:
        plug = plugs[key]
        out = RESULTS / key
        lag = plug.find_lag()
        print(f"[{key}] lag {lag} samples (plugin reports {plug.p.reported_latency_samples})", flush=True)
        for t in (t_static, t_attack_release, t_auto_release, t_sc_hpf, t_thd):
            print(f"[{key}] {t.__name__[2:]}", flush=True)
            t(plug, out)
        fails = sorted(set(plug.failures))
        report.append((key, lag, fails))
        with open(out / "failures.txt", "w") as f:
            f.write("\n".join(fails) + ("\n" if fails else "none\n"))
    for key, lag, fails in report:
        print(f"{key}: lag={lag}, parameter failures={len(fails)}")
        for x in fails:
            print("   ", x)


if __name__ == "__main__":
    main(sys.argv[1:] or ["gbus", "glue"])
