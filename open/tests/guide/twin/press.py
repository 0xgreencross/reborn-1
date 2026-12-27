#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Does it matter how fast you press?  Every button with every key, knob and other button, on every page of every interface, playing
and stopped: pressed slowly, quickly, and with the button let go first. What each leaves behind (patterns, sounds, mutes, page ...)
has to be the same.   twin/press.py SIM.so OUT.jsonl IFACE PLAYING(0/1) [PAGE ...]"""
import ctypes, json, os, pickle, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.dirname(HERE)); sys.path.insert(0, HERE)
import run
from run import BTN
PAGES = {"HOME": ["HOME"], "PART": ["EDIT"], "SEQ": ["SEQ"], "FX": ["FX"], "MIX": ["LFO"], "PERFORM": ["ARP"], "303A": ["ALGO+2", "EDIT"], "303A SEQ": ["ALGO+2", "SEQ"],
         "808 SEQ": ["ALGO+1", "SEQ"], "GLO": ["GLO"], "SONG": ["SONG"]}
NAV = {"page", "part", "drum", "knob page", "steps shown", "bank", "mix part", "octave", "window"}      # where you are, not what you made
KEYS = [f"w{i}" for i in range(1, 17)] + [f"b{i}" for i in range(1, 12)]


class Hands(run.Sim):
    def boot(s, iface, playing, page):
        x = s.x; x.t_group.restype = ctypes.c_char_p; s.names = []
        while x.t_group(len(s.names)): s.names.append((x.t_group(len(s.names)).decode(), x.t_group_len(len(s.names))))
        s.size = sum(n for _, n in s.names); x.t_iface(iface); s.run(200)
        if playing: s.tap("PLAY"); s.run(200)
        for a in PAGES[page]:
            if a.startswith("ALGO"): s.turn("ALGO", int(a[5:]), 150)
            elif a == "SONG": s.tap("HOME"); s.run(200); s.tap("HOME")
            else: s.tap(a)
            s.run(400)
    def raw(s, c, on, ms):
        if c in BTN: s.b = s.b | 1 << BTN[c] if on else s.b & ~(1 << BTN[c]); s.x.web_buttons(s.b)
        else:
            i = (run.WHITE if c[0] == "w" else run.BLACK)[int(c[1:]) - 1]; s.k = s.k | 1 << i if on else s.k & ~(1 << i); s.x.web_keys(s.k)
        s.run(ms)
    def snap(s):
        b = ctypes.create_string_buffer(s.size); s.x.t_snap(b); o = 0; r = {}
        for n, l in s.names: r[n] = b.raw[o:o + l]; o += l
        return r


def forked(f):
    r, w = os.pipe(); p = os.fork()
    if p == 0:
        try:
            with os.fdopen(w, "wb") as h: h.write(pickle.dumps(f()))
        finally: os._exit(0)
    os.close(w)
    with os.fdopen(r, "rb") as h: d = h.read()
    os.waitpid(p, 0); return pickle.loads(d)


def ways(s, b, k):
    """name -> the presses; the first is the slow one the others are held against"""
    def chord(gap, last="b", hold=90):
        def f():
            s.raw(b, 1, gap)
            if k[0] == "K" or k in ("ALGO", "SELECT"): s.turn(k, 1, hold)
            else:
                s.raw(k, 1, hold)
                if last == "k": s.raw(b, 0, 60)
                s.raw(k, 0, 60)
            if last == "b": s.raw(b, 0, 0)
        return f
    turn = k[0] == "K" or k in ("ALGO", "SELECT")
    w = {"slow": chord(700), "40 ms": chord(40), "150 ms": chord(150), "320 ms": chord(320)}
    if not turn: w |= {"40 ms, button up first": chord(40, "k"), "150 ms, button up first": chord(150, "k"), "slow, button up first": chord(700, "k")}
    def then(gap):
        def f():
            s.raw(b, 1, 80); s.raw(b, 0, gap)
            if turn: s.turn(k, 1, 90)
            else: s.raw(k, 1, 90); s.raw(k, 0, 0)
        return f
    return w, {"one after the other, slowly": then(900), "20 ms after": then(20), "120 ms after": then(120)}


def main():
    so, out, iface, playing = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]); h = open(out, "a")
    for page in sys.argv[5:] or PAGES:
        s = Hands(so); s.boot(iface, playing, page); base = s.snap(); n = 0
        for b in BTN:
            for k in KEYS + [c for c in BTN if c != b] + ["K1", "SELECT", "ALGO"]:
                for group in ways(s, b, k):
                    seen = {}
                    for name, f in group.items():
                        def go(): f(); s.run(450 if not playing else 2300); return s.snap(), s.st()["title"]
                        seen[name] = forked(go); n += 1
                    ref = next(iter(seen)); r = seen[ref][0]
                    for name in seen:
                        d = [g for g in r if seen[name][0][g] != r[g]]
                        if d: h.write(json.dumps(dict(iface=iface, playing=playing, page=page, b=b, k=k, way=name, ref=ref, diff=d, slow=[g for g in r if r[g] != base[g]], this=[g for g in r if seen[name][0][g] != base[g]], title=[seen[ref][1], seen[name][1]])) + "\n")
        h.write(json.dumps(dict(done=page, iface=iface, playing=playing, n=n)) + "\n"); h.flush()


if __name__ == "__main__": main()
