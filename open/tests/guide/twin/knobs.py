#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Every knob on every page of every part: one click changes that one setting and nothing else, and a click back brings it back.
   twin/knobs.py SIM.so IFACE"""
import ctypes, sys
import press
B = ["EDIT", "SEQ", "FX", "LFO", "ARP"]


def cells(a, b):
    """what differs, in words: group and byte"""
    return [f"{g}[{i}]" for g in a if g not in press.NAV for i, (x, y) in enumerate(zip(a[g], b[g])) if x != y]


def main():
    so, iface = sys.argv[1], int(sys.argv[2]); s = press.Hands(so); seen = 0; bad = {}
    for part in range(4):
        for view in B:
            def tour():
                s.boot(iface, 0, "HOME"); s.turn("ALGO", part, 150); s.tap(view); s.run(400); out = []; n = s.st()["pages"]
                for page in range(max(1, n)):
                    st = s.st()
                    for k in range(4):
                        name, val = st["knobs"][k]
                        if not name: continue
                        def one(d1, d2):
                            a = s.snap(); s.turn(f"K{k + 1}", d1, 150); s.run(700); b = s.snap(); v = s.st()["knobs"][k][1]
                            s.turn(f"K{k + 1}", d2, 150); s.run(700); return cells(a, b), cells(a, s.snap()), v
                        for d in (1, -1):
                            c, back, v = press.forked(lambda: one(d, -d)); out.append((st["part"], view, st["title"], name, d, val, v, c, back))
                    s.turn("SELECT", 1, 150); s.run(300)
                return out
            for r in press.forked(tour):
                seen += 1; p, vw, t, name, d, val, v, c, back = r
                if d == 1 and not c and (p, vw, t, name) not in bad: bad[(p, vw, t, name)] = r
                elif d == -1 and c and (p, vw, t, name) in bad: del bad[(p, vw, t, name)]
                if len(c) > 1 or back and v != val: print("MORE" if len(c) > 1 else "NOT BACK", r, flush=True)
    for r in bad.values(): print("NOTHING MOVES", r)
    print(iface, "knob turns", seen)


if __name__ == "__main__": main()
