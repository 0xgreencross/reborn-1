#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A step held and a knob turned: on a 303's SEQ page KNOB 1 is that step's note and OCT- / OCT+ its octave; on a drum machine's EDIT page
KNOB 1 locks TUNE for that step. Every step, both 303s and both drum machines, playing and stopped, quickly and slowly: that step
changes by as much as was turned, and nothing else does.   twin/holdstep.py SIM.so IFACE"""
import ctypes, sys
import press
NOTE = [45, 48, 52, 57, 40, 43, 47, 50, 45, 55, 38, 41, 45, 60, 36, 50]


class Held(press.Hands):
    def rack(s, *a):
        x = s.x; x.web_sysex_in.restype = ctypes.POINTER(ctypes.c_uint8); x.web_rack_clear(); ctypes.memmove(x.web_sysex_in(), bytes(a), len(a)); x.web_rack(len(a)); s.run(5)


def changed(a, b): return [(g, i, x[0], x[1]) for g in a if g not in press.NAV and g != "playing" for i, x in enumerate(zip(a[g], b[g])) if x[0] != x[1]]


def main():
    so, iface = sys.argv[1], int(sys.argv[2]); n = 0; bad = {}
    def fault(what, *d): bad.setdefault(what, []).append(d)
    for part in (2, 3, 0, 1):
        for playing in (0, 1):
            s = Held(so); s.boot(iface, 0, "HOME"); s.turn("ALGO", part, 150); s.tap("SEQ" if part > 1 else "EDIT"); s.run(400)
            if iface == 3 and part < 2: s.tap("HOME"); s.run(400)                  # (HOLD + PLAY: a button tapped keeps its keys open)
            for i in range(16):
                if i != 5: s.rack(48, part, i, *([NOTE[i], 1 + (4 if i % 3 == 0 else 0)] if part > 1 else [0, 1]))      # step 6 is empty
            if playing: s.tap("PLAY")
            s.run(1500)
            if part < 2: s.raw("w16", 1, 400); s.turn("K1", 2, 100); s.raw("w16", 0, 1500)                               # there is a lock already
            a = s.snap(); title = s.st()["title"]; base = 200 + 144 * (part - 2)
            for step in range(16):
                for wait in (40, 150, 400):
                    for what, by in (("K1", 1), ("K1", -1), ("K1", 4), ("OCT+", 12), ("OCT-", -12)) if part > 1 else (("K1", 1), ("K1", -3)):
                        def go():
                            k = f"w{step + 1}"; s.raw(k, 1, wait)
                            if what == "K1": s.turn("K1", by, 100)
                            else: s.tap(what)
                            s.run(100); say = s.st()["knobs"][0]; s.raw(k, 0, 500); return s.snap(), say
                        b, say = press.forked(go); n += 1; c = changed(a, b); at = (("303A", "303B", "909", "808")[part - 2 if part > 1 else part + 2], "playing" if playing else "stopped", f"step {step + 1}", f"{what} {by} after {wait} ms", say)
                        if part > 1:
                            w = base + 2 * step; note = [(x, y) for g, i, x, y in c if g == "patterns" and i == w]; rest = [q for q in c if not (q[0] == "patterns" and q[1] in ((w, w + 1) if step == 5 else (w,)))]
                            want = a["patterns"][w] + by
                            if rest: fault("something else changed too", *at, rest[:6])
                            if step != 5 and (not note or note[0][1] != want): fault("the note is not as turned", *at, note, "wanted", want)
                            if step == 5 and not (b["patterns"][w + 1] & 1): fault("the empty step stays empty", *at)
                        else:
                            rest = [q for q in c if q[0] != "song"]; lock = [q for q in c if q[0] == "song"]
                            if rest: fault("something else changed too", *at, rest[:6])
                            if len(lock) != 1: fault("not one lock written", *at, lock[:8])
            print(iface, part, "playing" if playing else "stopped", title, n, flush=True)
    for k, v in bad.items():
        print(f"{k}: {len(v)}")
        for d in v[:12]: print("   ", *d)


main()
