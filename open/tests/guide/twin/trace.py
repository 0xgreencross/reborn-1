#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The guided bug test for a machine: plays the route in the simulator and writes down every press and turn with its time, and
what the firmware answers after each step, so that play.py can do the same on a real FM-1 and compare.py can hold the two
together.   twin/trace.py OUT_DIR [BACKUP.x0b: the project and settings to start from]
  -> trace.json, script.json (what to send, and when), sim_env.npy (each USB channel's lowest and highest sample, every 50 ms)

Turns are one click at a time, slow enough (75 ms) that the knob acceleration never starts: a click is then a click on both."""
import ctypes, json, os, shutil, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.dirname(HERE))
import run, cards
from common import bands
from run import BTN, ENC, WHITE, BLACK
RATE = 44100; BLOCK = RATE // 20
ROWS = [(t, v) for t, n in ((0, 12), (1, 12), (2, 2), (3, 1), (4, 16), (5, 16), (6, 2)) for v in range(n)]


class Twin(run.Sim):
    def __init__(s, so, objs=None):
        s.t = 0; s.ev = []; s.env = []; s.down = {}; s.beat = 0; s.out = []; s.so = so; s.wave = []; s.log = []; s.store = objs
        super().__init__(so)
        if objs:                                                    # started again from the project given
            s.x.web_store.restype = ctypes.POINTER(ctypes.c_uint8)
            for o, d in objs: ctypes.memmove(s.x.web_store(o), bytes(d), len(d)); s.x.web_store_set_len(o, len(d))
            s.restart()
        s.out = []; s.log = []; s.wave = []
        s.said = []; s.t = 0; s.env = []; s.beat = 0; s.hook()
    def boot(s, x):
        s.x = x; x.web_fb.restype = ctypes.POINTER(ctypes.c_uint16)
        x.web_out_l.restype = x.web_out_r.restype = ctypes.POINTER(ctypes.c_float)
        for f in ("t_state", "t_list", "t_ref"): getattr(x, f).restype = ctypes.c_char_p
        s.b = s.k = 0; s.hook(); x.web_master(4096); x.web_boot()
    def hook(s):
        x = s.x; x.web_peaks.restype = ctypes.POINTER(ctypes.c_float)
        for f in ("web_said_buf", "web_rack_buf", "web_sysex_in"): getattr(x, f).restype = ctypes.POINTER(ctypes.c_uint8)
        s.said = []; x.web_peaks_clear()
    def run(s, ms):
        s.frac += ms * 44.1; x = s.x
        while s.frac >= 1:
            n = min(1024, int(s.frac), BLOCK - s.t % BLOCK); x.web_render(n); s.frac -= n; s.t += n; s.wave.append((np.ctypeslib.as_array(x.web_out_l(), (n,)) + np.ctypeslib.as_array(x.web_out_r(), (n,))) / 2)
            if s.t % BLOCK == 0 and hasattr(s, "said"):
                s.env.append(np.ctypeslib.as_array(x.web_peaks(), (24,)).copy()); x.web_peaks_clear(); s.hear()
                if s.t - s.beat > 2 * RATE: s.beat = s.t; s.sysex([0x7D, 0x53, 0x52, 1])
    def restart(s):
        """switched off and on: a fresh copy of the firmware with what the old one had stored"""
        old = s.x; name = s.so + str(len(s.out)); shutil.copy(s.so, name); s.out.append([s.ms(), "restart"]); t, env, out, ev = s.t, s.env, s.out, s.ev
        x = ctypes.CDLL(name); x.web_nobj.restype = ctypes.c_uint32
        for y in (old, x): y.web_store.restype = ctypes.POINTER(ctypes.c_uint8)
        for o in range(x.web_nobj()):
            n = old.web_store_len(o)
            if n >= 0: ctypes.memmove(x.web_store(o), old.web_store(o), n)
            x.web_store_set_len(o, n)
        s.boot(x); s.t, s.env, s.out, s.ev = t, env, out, ev; s.run(3000); s.sysex([0x7D, 0x53, 0x52, 1]); s.beat = s.t; s.run(500)
    def ms(s): return round(s.t / 44.1)
    def sysex(s, b): s.out.append([s.ms(), b]); ctypes.memmove(s.x.web_sysex_in(), bytes(b), len(b)); s.x.web_sysex(len(b))
    def hear(s):
        n = s.x.web_said_len(); b = bytes(s.x.web_said_buf()[:n]); s.x.web_said_clear()
        for f in b.split(b"\xf0")[1:]:
            s.log.append([s.ms(), list(f[:-1])])
            if f[3] == 16: s.said.append([s.ms(), f[5:-1].decode("ascii", "replace")])
    def rack(s, *a, want=None, ms=20):
        x = s.x; s.out.append([s.ms(), [0x7D, 0x46, 0x4C, *a]]); x.web_rack_clear(); b = a; ctypes.memmove(x.web_sysex_in(), bytes(b), len(b)); x.web_rack(len(b)); s.run(ms)
        r = [list(f[:-1]) for f in bytes(x.web_rack_buf()[:x.web_rack_len()]).split(b"\xf0")[1:]]
        s.log += [[s.ms(), f] for f in r]; return [f[4:] for f in r if f[3] == (want or a[0])]
    def code(s, c): return BTN[c] if c in BTN else 32 + (WHITE if c[0] == "w" else BLACK)[int(c[1:]) - 1]
    def set(s, c, on):
        if on: s.down[c] = len(s.ev); s.ev.append([s.ms(), "press", s.code(c), 0])
        elif c in s.down: i = s.down.pop(c); s.ev[i][3] = s.ms() - s.ev[i][0]
        super().set(c, on)
    def turn(s, e, n, gap=130):
        d = 1 if n > 0 else -1
        if abs(n) == 60 and gap == 20:
            for _ in range(5): s.ev.append([s.ms(), "turn", 64 + ENC[e], d * 60]); s.x.web_enc(ENC[e], d * 60); s.run(100)
            return s.run(200)
        for _ in range(abs(n)): s.ev.append([s.ms(), "turn", 64 + ENC[e], d]); s.x.web_enc(ENC[e], d); s.run(max(gap, 75))
    def look(s):
        """what the runner asks after a step: the screen in words and the state (500 ms)"""
        a = s.ms(); s.run(150); s.hear(); said = s.said; s.said = []
        s.sysex([0x7D, 0x53, 0x52, 3]); s.run(100); s.hear(); scr = s.said[-1][1] if s.said else ""; s.said = []
        r = s.rack(51, 1, want=57, ms=80); s.rack(51, 0); state = r[0] if r else None
        s.run(500 - (s.ms() - a)); return dict(at=a, said=said, screen=scr, state=state)
    def dump(s, secs):
        a = s.ms(); p = {f"{t}.{v}": r[0][2:] for t, v in ROWS if (r := s.rack(42, t, v))}
        pats = [s.rack(47, q, s.ppat[q]) for q in range(4)]
        s.run(max(0, secs * 1000 - (s.ms() - a))); s.rack(61); return dict(at=a, params=p, patterns=[r[0] if r else None for r in pats])


def objs_of(path):
    sys.path.insert(0, os.path.join(run.OPEN, "tools")); import x0x_backup; return x0x_backup.parse(open(path, "rb").read())[1]


def extra(s, id, k):
    """what a person does by hand at a note, as far as a computer can"""
    midi = lambda *b: (s.out.append([s.ms(), ["midi", *b]]), s.x.t_midi(*(list(b) + [0, 0])[:3]))
    if id in ("power", "sv-power", "sv-iface"): s.run(9000); s.restart()
    elif id == "pc-notesin":
        for ch, n in ((9, 36), (10, 36), (1, 45), (2, 45), (3, 36)): midi(0x90 | ch, n, 100); s.run(300); midi(0x80 | ch, n, 0); s.run(900)
    elif id == "pc-midirec":
        for n in (36, 38, 42, 38): midi(0x99, n, 110); s.run(100); midi(0x89, n, 0); s.run(380)
        s.run(2000)
    elif id == "pc-clockin":
        midi(0xFA)
        for bpm in (100, 140):
            for i in range(24 * 12): midi(0xF8); s.run(60000 / bpm / 24)
            s.look()
        midi(0xFC); s.run(500)


def script_of(out, ev):
    """the commands and the presses as one list of [ms, bytes]"""
    script = list(out)
    for e in ev:
        if e[1] == "turn": script.append([e[0], [0x7D, 0x46, 0x4C, 62, e[2], 64 + e[3]]]); continue
        t, left = e[0], e[3]                                         # a press lasts 2.54 s at most: a longer one goes on in the other slot
        while left > 0: n = min(127, max(1, round(left / 20))); script.append([t, [0x7D, 0x46, 0x4C, 62, e[2], n]]); t += 2460; left = left - 2460 if left > 2540 else 0
    return sorted(script, key=lambda e: e[0])


def main():
    out = sys.argv[1]; os.makedirs(out, exist_ok=True); so = os.path.join(out, "sim.so"); run.build(so)
    s = Twin(so, objs_of(sys.argv[2]) if len(sys.argv) > 2 else None); p = run.Player(s); done = []; s.sysex([0x7D, 0x53, 0x52, 1]); s.run(1000)
    for sec in cards.SECTIONS:
        for c in sec["cards"]:
            o = dict(id=c["id"], title=c["title"], section=sec["name"], expect=c["expect"], t=s.ms(), steps=[])
            if c["pre"]: p.step(c["pre"]); s.run(1200)
            s.run(600); s.hear(); s.said = []; o["pre"] = s.ev; s.ev = []
            for t in c["steps"]:
                a = s.ms(); s.wave = []; d = p.step(t)
                if d.get("note"): extra(s, c["id"], len(o["steps"]))
                ev = s.ev; s.ev = []
                o["steps"].append(dict(say=d["say"], note=d.get("note", 0), listen=d.get("listen", 0), t=a, ev=ev, look=s.look(), play=s.st()["playing"], st=s.st(), midi=[s.x.t_midi_out(j) for j in range(3)], bands=bands(np.concatenate(s.wave))))
            st = o["steps"][-1]["look"]["state"]; s.ppat = st[4:9]; o["dump"] = s.dump(3)
            if c["id"].startswith("tb-") or c["id"] == "303b-line":  # lines made by chance: from here on both play the simulator's
                for q in (2, 3):
                    b = s.rack(47, q, s.ppat[q])[0][6:]
                    for i in range(16): s.rack(48, q, i, b[2 * i], b[2 * i + 1])
                s.run(500)
            o["end"] = s.ms(); done.append(o)
        print(sec["name"], len(sec["cards"]), round(s.ms() / 60000, 1), "min", flush=True)
    s.run(100); np.save(os.path.join(out, "sim_env.npy"), np.array(s.env, "float32")); json.dump(done, open(os.path.join(out, "trace.json"), "w"), separators=(",", ":"))
    json.dump(s.log, open(os.path.join(out, "sim_log.json"), "w"), separators=(",", ":")); script = script_of(s.out, [e for c in done for e in c["pre"] + [e for q in c["steps"] for e in q["ev"]]])
    json.dump(script, open(os.path.join(out, "script.json"), "w"), separators=(",", ":"))
    ev = [e for c in done for q in c["steps"] for e in q["ev"]]; hold = [e for e in ev if e[1] == "press"]
    print(len(done), "cards,", sum(len(c["steps"]) for c in done), "steps,", len(ev), "events; longest hold", max(e[3] for e in hold), "ms; over 2540:", sum(e[3] > 2540 for e in hold))
    top = 0
    for e in hold: top = max(top, sum(f[0] <= e[0] < f[0] + f[3] for f in hold[max(0, hold.index(e) - 8):hold.index(e) + 9]))
    print("most held at once", top)


if __name__ == "__main__": main()
